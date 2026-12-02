#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

struct fbuf {
	char *b;
	size_t n;
	size_t cap;
	int have;
};

struct xctx {
	struct state *st;
	struct strv *out;
	int split;
	struct fbuf f;
};

static void fb_put(struct fbuf *f, const char *s, size_t n)
{
	if (f->n + n + 1 > f->cap) {
		while (f->n + n + 1 > f->cap)
			f->cap = f->cap ? f->cap * 2 : 64;
		f->b = xrealloc(f->b, f->cap);
	}
	if (n)
		memcpy(f->b + f->n, s, n);
	f->n += n;
	f->b[f->n] = '\0';
}

static void field_push(struct xctx *x)
{
	strv_push(x->out, xstrndup(x->f.b ? x->f.b : "", x->f.n));
	x->f.n = 0;
	if (x->f.b)
		x->f.b[0] = '\0';
	x->f.have = 0;
}

static void emit_n(struct xctx *x, const char *s, size_t n, int quoted)
{
	size_t i;

	if (quoted || !x->split) {
		fb_put(&x->f, s, n);
		x->f.have = 1;
		return;
	}
	for (i = 0; i < n; i++) {
		if (s[i] == ' ' || s[i] == '\t' || s[i] == '\n') {
			if (x->f.have)
				field_push(x);
		} else {
			fb_put(&x->f, &s[i], 1);
			x->f.have = 1;
		}
	}
}

static char *join_pos(struct state *st)
{
	int n = pos_count(st);
	size_t len = 1;
	char *out;
	char *w;
	int i;

	for (i = 1; i <= n; i++) {
		const char *s = pos_get(st, i);

		len += (s ? strlen(s) : 0) + 1;
	}
	out = xmalloc(len);
	w = out;
	for (i = 1; i <= n; i++) {
		const char *s = pos_get(st, i);
		size_t k = s ? strlen(s) : 0;

		if (i > 1)
			*w++ = ' ';
		if (k)
			memcpy(w, s, k);
		w += k;
	}
	*w = '\0';
	return out;
}

static int all_digits(const char *s)
{
	if (!*s)
		return 0;
	for (; *s; s++) {
		if (*s < '0' || *s > '9')
			return 0;
	}
	return 1;
}

static int bad_subst(const char *s, size_t n)
{
	char *t = xstrndup(s, n);

	say(stderr, M_ERR_SUBST, t);
	free(t);
	return -1;
}

static int dollar(struct xctx *x, const char **pp, int inq, int *saw_at, int *other)
{
	struct state *st = x->st;
	const char *s = *pp;
	const char *p = s + 1;
	const char *end;
	char *key;
	char num[32];
	const char *val = NULL;
	char sel = 0;

	if (*p == '{') {
		const char *e = strchr(p, '}');

		if (!e)
			return bad_subst(s, strcspn(s, " \t\n\"'"));
		key = xstrndup(p + 1, (size_t)(e - (p + 1)));
		end = e + 1;
	} else if (name_len(p) > 0) {
		size_t k = name_len(p);

		key = xstrndup(p, k);
		end = p + k;
	} else if ((*p >= '0' && *p <= '9') || (*p && strchr("?#$@*", *p))) {
		key = xstrndup(p, 1);
		end = p + 1;
	} else {
		emit_n(x, "$", 1, 1);
		if (other)
			*other = 1;
		*pp = s + 1;
		return 0;
	}
	if (name_valid(key)) {
		val = var_get(st, key);
	} else if (all_digits(key)) {
		val = strlen(key) <= 6 ? pos_get(st, atoi(key)) : NULL;
	} else if (key[1] == '\0' && strchr("?#$@*", key[0])) {
		sel = key[0];
	} else {
		int rc = bad_subst(s, (size_t)(end - s));

		free(key);
		return rc;
	}
	free(key);
	if (sel == '?') {
		snprintf(num, sizeof(num), "%d", st->status);
		val = num;
	} else if (sel == '$') {
		snprintf(num, sizeof(num), "%ld", (long)getpid());
		val = num;
	} else if (sel == '#') {
		snprintf(num, sizeof(num), "%d", pos_count(st));
		val = num;
	}
	if (sel == '@' && inq && x->split) {
		int n = pos_count(st);
		int i;

		if (saw_at)
			*saw_at = 1;
		for (i = 1; i <= n; i++) {
			const char *a = pos_get(st, i);

			if (i > 1)
				field_push(x);
			emit_n(x, a ? a : "", a ? strlen(a) : 0, 1);
		}
	} else if (sel == '@' || sel == '*') {
		char *j = join_pos(st);

		if (sel == '@' && saw_at)
			*saw_at = 1;
		else if (other)
			*other = 1;
		emit_n(x, j, strlen(j), inq);
		free(j);
	} else {
		if (other)
			*other = 1;
		emit_n(x, val ? val : "", val ? strlen(val) : 0, inq);
	}
	*pp = end;
	return 0;
}

static int expand_core(struct state *st, const char *raw, struct strv *out, int split)
{
	struct xctx x;
	const char *p = raw;

	memset(&x, 0, sizeof(x));
	x.st = st;
	x.out = out;
	x.split = split;
	if (*p == '~' && (p[1] == '/' || p[1] == '\0')) {
		const char *h = var_get(st, "HOME");

		if (!h || !*h)
			h = home_dir();
		if (h && *h) {
			emit_n(&x, h, strlen(h), 1);
			p++;
		}
	}
	while (*p) {
		if (*p == '\'') {
			const char *q = strchr(p + 1, '\'');

			if (!q) {
				emit_n(&x, p, strlen(p), 1);
				break;
			}
			emit_n(&x, p + 1, (size_t)(q - (p + 1)), 1);
			p = q + 1;
		} else if (*p == '"') {
			int saw_at = 0;
			int other = 0;

			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1] && strchr("$\"\\`", p[1])) {
					emit_n(&x, p + 1, 1, 1);
					other = 1;
					p += 2;
				} else if (*p == '$') {
					if (dollar(&x, &p, 1, &saw_at, &other) < 0)
						goto fail;
				} else {
					emit_n(&x, p, 1, 1);
					other = 1;
					p++;
				}
			}
			if (*p == '"')
				p++;
			if (!saw_at || other)
				x.f.have = 1;
		} else if (*p == '\\') {
			if (p[1] == '\n') {
				p += 2;
			} else if (p[1]) {
				emit_n(&x, p + 1, 1, 1);
				p += 2;
			} else {
				emit_n(&x, p, 1, 1);
				p++;
			}
		} else if (*p == '$') {
			if (dollar(&x, &p, 0, NULL, NULL) < 0)
				goto fail;
		} else {
			emit_n(&x, p, 1, 1);
			p++;
		}
	}
	if (!split || x.f.have)
		field_push(&x);
	free(x.f.b);
	return 0;

fail:
	free(x.f.b);
	return -1;
}

int expand_fields(struct state *st, const char *raw, struct strv *out)
{
	return expand_core(st, raw, out, 1);
}

char *expand_assign(struct state *st, const char *raw)
{
	struct strv tmp = { NULL, 0, 0 };
	char *res;

	if (expand_core(st, raw, &tmp, 0) < 0) {
		strv_free(&tmp);
		return NULL;
	}
	res = tmp.v[0];
	free(tmp.v);
	return res;
}
