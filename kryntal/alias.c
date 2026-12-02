#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

#define ALIAS_DEPTH 64

struct aout {
	char *b;
	size_t n;
	size_t cap;
};

int alias_valid(const char *name)
{
	size_t n = strlen(name);
	size_t i;

	if (n == 0 || n > NAME_LIMIT)
		return 0;
	for (i = 0; i < n; i++) {
		unsigned char c = (unsigned char)name[i];

		if (c <= ' ' || c == 0x7f || strchr("|&;<>()$`\\=/#~*?[]{}'\"", c))
			return 0;
	}
	return 1;
}

static int afind(const struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->naliases; i++) {
		if (strcmp(st->aliases[i].name, name) == 0)
			return i;
	}
	return -1;
}

int alias_set(struct state *st, const char *name, const char *value)
{
	int i;

	if (!alias_valid(name))
		return -1;
	i = afind(st, name);
	if (i >= 0) {
		free(st->aliases[i].value);
		st->aliases[i].value = xstrdup(value);
		return 0;
	}
	if (st->naliases == st->acap) {
		st->acap = st->acap ? st->acap * 2 : 16;
		st->aliases = xrealloc(st->aliases, (size_t)st->acap * sizeof(*st->aliases));
	}
	st->aliases[st->naliases].name = xstrdup(name);
	st->aliases[st->naliases].value = xstrdup(value);
	st->naliases++;
	return 0;
}

const char *alias_get(struct state *st, const char *name)
{
	int i = afind(st, name);

	return i >= 0 ? st->aliases[i].value : NULL;
}

int alias_remove(struct state *st, const char *name)
{
	int i = afind(st, name);

	if (i < 0)
		return -1;
	free(st->aliases[i].name);
	free(st->aliases[i].value);
	memmove(&st->aliases[i], &st->aliases[i + 1],
		(size_t)(st->naliases - i - 1) * sizeof(*st->aliases));
	st->naliases--;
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

static void ao_add(struct aout *o, const char *s, size_t n)
{
	if (o->n + n + 1 > o->cap) {
		while (o->n + n + 1 > o->cap)
			o->cap = o->cap ? o->cap * 2 : 128;
		o->b = xrealloc(o->b, o->cap);
	}
	memcpy(o->b + o->n, s, n);
	o->n += n;
	o->b[o->n] = '\0';
}

static void ao_ch(struct aout *o, char c)
{
	ao_add(o, &c, 1);
}

static int brk(char c)
{
	return c == '\0' || c == ' ' || c == '\t' || c == '\n' || c == '|' || c == '&' ||
	       c == ';' || c == '<' || c == '>' || c == '(' || c == ')';
}

static const char *word_end(const char *p)
{
	while (!brk(*p)) {
		if (*p == '\\' && p[1]) {
			p += 2;
		} else if (*p == '\'') {
			const char *q = strchr(p + 1, '\'');

			if (!q)
				return p + strlen(p);
			p = q + 1;
		} else if (*p == '"') {
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1])
					p++;
				p++;
			}
			if (*p)
				p++;
		} else {
			p++;
		}
	}
	return p;
}

static const char *copy_redir(struct aout *o, const char *p)
{
	char c = *p;

	ao_ch(o, *p++);
	if (c == '>' && *p == '>')
		ao_ch(o, *p++);
	if (*p == '&') {
		ao_ch(o, *p++);
		while (*p >= '0' && *p <= '9')
			ao_ch(o, *p++);
		return p;
	}
	while (*p == ' ' || *p == '\t')
		ao_ch(o, *p++);
	if (*p && !brk(*p)) {
		const char *e = word_end(p);

		ao_add(o, p, (size_t)(e - p));
		return e;
	}
	return p;
}

static int is_active(const char **act, int nact, const char *name)
{
	int i;

	for (i = 0; i < nact; i++) {
		if (strcmp(act[i], name) == 0)
			return 1;
	}
	return 0;
}

static char *expand_text(struct state *st, const char *text, const char **act, int nact,
			 int *endcmd)
{
	struct aout o = { NULL, 0, 0 };
	const char *p = text;
	int cmd = 1;

	while (*p) {
		const char *d;
		const char *e;
		char *w;

		if (*p == ' ' || *p == '\t') {
			ao_ch(&o, *p++);
			continue;
		}
		if (*p == '#') {
			size_t n = strlen(p);

			ao_add(&o, p, n);
			p += n;
			break;
		}
		if (*p == '\n' || *p == ';') {
			ao_ch(&o, *p++);
			cmd = 1;
			continue;
		}
		if (*p == '|' || *p == '&') {
			char c = *p;

			ao_ch(&o, *p++);
			if (*p == c)
				ao_ch(&o, *p++);
			cmd = 1;
			continue;
		}
		if (*p == '(' || *p == ')') {
			ao_ch(&o, *p++);
			continue;
		}
		if (*p == '<' || *p == '>') {
			p = copy_redir(&o, p);
			continue;
		}
		d = p;
		while (*d >= '0' && *d <= '9')
			d++;
		if (d > p && (*d == '<' || *d == '>')) {
			ao_add(&o, p, (size_t)(d - p));
			p = d;
			continue;
		}
		e = word_end(p);
		w = xstrndup(p, (size_t)(e - p));
		if (cmd) {
			const char *v = NULL;

			if (nact < ALIAS_DEPTH && alias_valid(w) && !is_active(act, nact, w))
				v = alias_get(st, w);
			if (v) {
				const char *act2[ALIAS_DEPTH + 1];
				size_t vl = strlen(v);
				char *sub;
				int subcmd;

				if (nact > 0)
					memcpy(act2, act, (size_t)nact * sizeof(*act2));
				act2[nact] = w;
				sub = expand_text(st, v, act2, nact + 1, &subcmd);
				ao_add(&o, sub, strlen(sub));
				free(sub);
				cmd = vl > 0 && (v[vl - 1] == ' ' || v[vl - 1] == '\t') ? 1 : subcmd;
			} else {
				ao_add(&o, w, strlen(w));
				cmd = name_len(w) > 0 && w[name_len(w)] == '=' ? 1 : 0;
			}
		} else {
			ao_add(&o, w, strlen(w));
		}
		free(w);
		p = e;
	}
	if (!o.b)
		o.b = xstrdup("");
	*endcmd = cmd;
	return o.b;
}

char *alias_expand_line(struct state *st, const char *line)
{
	int endcmd;

	if (st->naliases == 0)
		return xstrdup(line);
	return expand_text(st, line, NULL, 0, &endcmd);
}
