#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

#define ALIAS_DEPTH_MAX 32

struct obuf {
	char *s;
	size_t len;
	size_t cap;
};

static void ob_mem(struct obuf *o, const char *s, size_t n)
{
	if (o->len + n + 1 > o->cap) {
		while (o->len + n + 1 > o->cap)
			o->cap = o->cap ? o->cap * 2 : 128;
		o->s = xrealloc(o->s, o->cap);
	}
	memcpy(o->s + o->len, s, n);
	o->len += n;
	o->s[o->len] = '\0';
}

static void ob_put(struct obuf *o, char c)
{
	ob_mem(o, &c, 1);
}

int alias_valid(const char *name)
{
	size_t n = strlen(name);

	if (n == 0 || n > 255)
		return 0;
	for (; *name; name++) {
		unsigned char c = (unsigned char)*name;

		if (c <= ' ' || c == 0x7f || strchr("|&;<>()$`\\\"'=/#~*?[]{}", c))
			return 0;
	}
	return 1;
}

static struct alias *alias_find(struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->naliases; i++) {
		if (strcmp(st->aliases[i].name, name) == 0)
			return &st->aliases[i];
	}
	return NULL;
}

int alias_set(struct state *st, const char *name, const char *value)
{
	struct alias *a;

	if (!alias_valid(name))
		return -1;
	a = alias_find(st, name);
	if (a) {
		free(a->value);
		a->value = xstrdup(value);
		return 0;
	}
	if (st->naliases == st->acap) {
		st->acap = st->acap ? st->acap * 2 : 8;
		st->aliases = xrealloc(st->aliases, (size_t)st->acap * sizeof(*st->aliases));
	}
	a = &st->aliases[st->naliases++];
	a->name = xstrdup(name);
	a->value = xstrdup(value);
	return 0;
}

const char *alias_get(struct state *st, const char *name)
{
	struct alias *a = alias_find(st, name);

	return a ? a->value : NULL;
}

int alias_remove(struct state *st, const char *name)
{
	struct alias *a = alias_find(st, name);

	if (!a)
		return -1;
	free(a->name);
	free(a->value);
	st->naliases--;
	memmove(a, a + 1, (size_t)(st->aliases + st->naliases - a) * sizeof(*a));
	return 0;
}

void alias_clear(struct state *st)
{
	int i;

	for (i = 0; i < st->naliases; i++) {
		free(st->aliases[i].name);
		free(st->aliases[i].value);
	}
	st->naliases = 0;
}

void aliases_free(struct state *st)
{
	alias_clear(st);
	free(st->aliases);
	st->aliases = NULL;
	st->acap = 0;
}

static int is_blank(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static int is_op(char c)
{
	return c == '|' || c == '&' || c == ';' || c == '<' || c == '>';
}

static const char *word_end(const char *p)
{
	while (*p && !is_blank(*p) && !is_op(*p)) {
		if (*p == '\'') {
			p = strchr(p + 1, '\'');
			if (!p)
				return NULL;
			p++;
		} else if (*p == '"') {
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1])
					p++;
				p++;
			}
			if (!*p)
				return NULL;
			p++;
		} else if (*p == '\\' && p[1]) {
			p += 2;
		} else {
			p++;
		}
	}
	return p;
}

static int is_assign(const char *w)
{
	size_t n = name_len(w);

	return n > 0 && w[n] == '=';
}

static int ends_command(const char *v)
{
	size_t n = strlen(v);

	if (n == 0)
		return 1;
	if (is_blank(v[n - 1]))
		return 1;
	return v[n - 1] == ';' || v[n - 1] == '|' || v[n - 1] == '&';
}

static char *expand_rec(struct state *st, const char *text, const char **active, int nactive)
{
	struct obuf o = { NULL, 0, 0 };
	const char *p = text;
	int cmdpos = 1;
	int skipword = 0;
	char prev = '\0';

	ob_mem(&o, "", 0);
	while (*p) {
		char c = *p;
		const char *end;
		char *word;
		struct alias *a;
		int asg;
		int i;
		int seen;

		if (is_blank(c)) {
			ob_put(&o, c);
			if (c == '\n')
				cmdpos = 1;
			p++;
			prev = c;
			continue;
		}
		if (c == '#') {
			ob_mem(&o, p, strlen(p));
			break;
		}
		if (c == ';' || c == '|' || (c == '&' && prev != '>' && prev != '<')) {
			ob_put(&o, c);
			p++;
			cmdpos = 1;
			skipword = 0;
			prev = c;
			continue;
		}
		if (c == '&') {
			ob_put(&o, c);
			p++;
			prev = c;
			continue;
		}
		if (c == '<' || c == '>') {
			ob_put(&o, c);
			p++;
			if (c == '>' && *p == '>') {
				ob_put(&o, '>');
				p++;
			}
			skipword = 1;
			prev = c;
			continue;
		}
		end = word_end(p);
		if (!end) {
			ob_mem(&o, p, strlen(p));
			break;
		}
		if (skipword) {
			ob_mem(&o, p, (size_t)(end - p));
			skipword = 0;
			p = end;
			prev = 'w';
			continue;
		}
		if (!cmdpos) {
			ob_mem(&o, p, (size_t)(end - p));
			p = end;
			prev = 'w';
			continue;
		}
		word = xstrndup(p, (size_t)(end - p));
		asg = is_assign(word);
		a = !asg && alias_valid(word) ? alias_find(st, word) : NULL;
		seen = 0;
		for (i = 0; a && i < nactive; i++) {
			if (strcmp(active[i], a->name) == 0)
				seen = 1;
		}
		if (a && !seen && nactive < ALIAS_DEPTH_MAX) {
			char *sub;

			active[nactive] = a->name;
			sub = expand_rec(st, a->value, active, nactive + 1);
			ob_mem(&o, sub, strlen(sub));
			free(sub);
			cmdpos = ends_command(a->value);
		} else {
			ob_mem(&o, p, (size_t)(end - p));
			cmdpos = asg;
		}
		free(word);
		p = end;
		prev = 'w';
	}
	return o.s;
}

char *alias_expand_line(struct state *st, const char *line)
{
	const char *active[ALIAS_DEPTH_MAX + 1];

	if (st->naliases == 0)
		return xstrdup(line);
	return expand_rec(st, line, active, 0);
}
