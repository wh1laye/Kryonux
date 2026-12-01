#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

struct fbuf {
	char *s;
	size_t len;
	size_t cap;
	int have;
};

static void fb_put(struct fbuf *b, char c)
{
	if (b->len + 1 >= b->cap) {
		b->cap = b->cap ? b->cap * 2 : 64;
		b->s = xrealloc(b->s, b->cap);
	}
	b->s[b->len++] = c;
	b->have = 1;
}

static void fb_str(struct fbuf *b, const char *s)
{
	b->have = 1;
	while (*s)
		fb_put(b, *s++);
}

static void fb_flush(struct fbuf *b, struct strv *out)
{
	if (b->have)
		strv_push(out, xstrndup(b->s ? b->s : "", b->len));
	b->len = 0;
	b->have = 0;
}

static int is_ifs(char c)
{
	return c == ' ' || c == '\t' || c == '\n';
}

static const char *resolve(struct state *st, const char *name, char *num, size_t sz)
{
	static char *joined;
	const char *v;

	if (strcmp(name, "?") == 0) {
		snprintf(num, sz, "%d", st->status);
		return num;
	}
	if (strcmp(name, "$") == 0) {
		snprintf(num, sz, "%ld", (long)getpid());
		return num;
	}
	if (strcmp(name, "#") == 0) {
		snprintf(num, sz, "%d", pos_count(st));
		return num;
	}
	if (strcmp(name, "@") == 0 || strcmp(name, "*") == 0) {
		int n = pos_count(st);
		int i;
		size_t len = 1;

		for (i = 1; i <= n; i++)
			len += strlen(pos_get(st, i)) + 1;
		free(joined);
		joined = xmalloc(len);
		joined[0] = '\0';
		for (i = 1; i <= n; i++) {
			if (i > 1)
				strcat(joined, " ");
			strcat(joined, pos_get(st, i));
		}
		return joined;
	}
	if (isdigit((unsigned char)name[0])) {
		char *end;
		long k = strtol(name, &end, 10);

		if (k == 0)
			return st->arg0 ? st->arg0 : "kryntal";
		v = k > 0 && k <= pos_count(st) ? pos_get(st, (int)k) : NULL;
		return v ? v : "";
	}
	v = var_get(st, name);
	return v ? v : "";
}

static int special_name(const char *name)
{
	size_t i;

	if (strlen(name) == 1 && strchr("?$#@*", name[0]))
		return 1;
	if (!*name)
		return 0;
	for (i = 0; name[i]; i++) {
		if (!isdigit((unsigned char)name[i]))
			return 0;
	}
	return 1;
}

static int dollar(struct state *st, const char **pp, const char **val, char *num, size_t sz)
{
	const char *p = *pp;

	if (*p == '{') {
		const char *q = strchr(p + 1, '}');
		char *name;

		if (!q)
			return -1;
		name = xstrndup(p + 1, (size_t)(q - p - 1));
		if (!special_name(name) && !name_valid(name)) {
			free(name);
			return -1;
		}
		*val = resolve(st, name, num, sz);
		free(name);
		*pp = q + 1;
		return 1;
	}
	if (*p && strchr("?$#@*", *p)) {
		char name[2] = { *p, '\0' };

		*val = resolve(st, name, num, sz);
		*pp = p + 1;
		return 1;
	}
	if (isdigit((unsigned char)*p)) {
		char name[2] = { *p, '\0' };

		*val = resolve(st, name, num, sz);
		*pp = p + 1;
		return 1;
	}
	if (name_len(p) > 0) {
		size_t n = name_len(p);
		char *name = xstrndup(p, n);

		*val = resolve(st, name, num, sz);
		free(name);
		*pp = p + n;
		return 1;
	}
	return 0;
}

static int expand_core(struct state *st, const char *raw, int split, struct strv *out)
{
	struct fbuf b = { NULL, 0, 0, 0 };
	const char *p = raw;
	const char *val;
	char num[32];
	int r;
	int rc = 0;

	if (split && p[0] == '~' && (p[1] == '\0' || p[1] == '/')) {
		const char *home = getenv("HOME");

		if (home && *home) {
			fb_str(&b, home);
			p++;
		}
	}
	while (*p) {
		if (*p == '\'') {
			b.have = 1;
			p++;
			while (*p && *p != '\'')
				fb_put(&b, *p++);
			if (*p)
				p++;
		} else if (split && (strncmp(p, "\"$@\"", 4) == 0 ||
				     strncmp(p, "\"${@}\"", 6) == 0)) {
			int n = pos_count(st);
			int k;

			p += p[2] == '@' ? 4 : 6;
			for (k = 1; k <= n; k++) {
				fb_str(&b, pos_get(st, k));
				if (k < n)
					fb_flush(&b, out);
			}
		} else if (*p == '"') {
			b.have = 1;
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1] && strchr("$\"\\`", p[1])) {
					fb_put(&b, p[1]);
					p += 2;
				} else if (*p == '$') {
					p++;
					r = dollar(st, &p, &val, num, sizeof(num));
					if (r < 0) {
						rc = -1;
						goto done;
					}
					if (r == 1)
						fb_str(&b, val);
					else
						fb_put(&b, '$');
				} else {
					fb_put(&b, *p++);
				}
			}
			if (*p)
				p++;
		} else if (*p == '\\') {
			p++;
			if (*p)
				fb_put(&b, *p++);
			else
				fb_put(&b, '\\');
		} else if (*p == '$') {
			p++;
			r = dollar(st, &p, &val, num, sizeof(num));
			if (r < 0) {
				rc = -1;
				goto done;
			}
			if (r == 0) {
				fb_put(&b, '$');
			} else if (split) {
				for (; *val; val++) {
					if (is_ifs(*val))
						fb_flush(&b, out);
					else
						fb_put(&b, *val);
				}
			} else {
				fb_str(&b, val);
			}
		} else {
			fb_put(&b, *p++);
		}
	}
	if (!split)
		b.have = 1;
	fb_flush(&b, out);
done:
	free(b.s);
	return rc;
}

int expand_fields(struct state *st, const char *raw, struct strv *out)
{
	int rc = expand_core(st, raw, 1, out);

	if (rc < 0)
		say(stderr, M_ERR_SUBST, raw);
	return rc;
}

char *expand_assign(struct state *st, const char *raw)
{
	struct strv tmp = { NULL, 0, 0 };
	char *res;

	if (expand_core(st, raw, 0, &tmp) < 0) {
		say(stderr, M_ERR_SUBST, raw);
		strv_free(&tmp);
		return NULL;
	}
	res = tmp.v[0];
	tmp.v[0] = xstrdup("");
	strv_free(&tmp);
	return res;
}
