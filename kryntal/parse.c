#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

enum tok_type { T_WORD, T_PIPE, T_AND, T_OR, T_SEMI, T_REDIR };

struct tok {
	enum tok_type type;
	char *text;
	enum redir_kind kind;
	int fd;
	int dupfd;
};

struct toks {
	struct tok *v;
	int n;
	int cap;
};

static int is_blank(char ch)
{
	return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}

static int is_op(char ch)
{
	return ch == '|' || ch == '&' || ch == ';' || ch == '<' || ch == '>';
}

static void toks_add(struct toks *t, const struct tok *k)
{
	if (t->n == t->cap) {
		t->cap = t->cap ? t->cap * 2 : 16;
		t->v = xrealloc(t->v, (size_t)t->cap * sizeof(*t->v));
	}
	t->v[t->n++] = *k;
}

static void toks_free(struct toks *t)
{
	int i;

	for (i = 0; i < t->n; i++)
		free(t->v[i].text);
	free(t->v);
	t->v = NULL;
	t->n = 0;
	t->cap = 0;
}

static int scan_word(const char *p, const char **end)
{
	while (*p && !is_blank(*p) && !is_op(*p)) {
		if (*p == '\'') {
			p = strchr(p + 1, '\'');
			if (!p)
				return -1;
			p++;
		} else if (*p == '"') {
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1])
					p++;
				p++;
			}
			if (!*p)
				return -1;
			p++;
		} else if (*p == '\\' && p[1]) {
			p += 2;
		} else {
			p++;
		}
	}
	*end = p;
	return 0;
}

static int read_num(const char **pp)
{
	const char *p = *pp;
	long v = 0;

	while (isdigit((unsigned char)*p)) {
		if (v <= 100000)
			v = v * 10 + (*p - '0');
		p++;
	}
	*pp = p;
	return v > FD_MAX ? -1 : (int)v;
}

static int lex(const char *line, struct toks *t, char *errtok, size_t errsz)
{
	const char *p = line;

	for (;;) {
		struct tok k;
		const char *e;
		const char *q;

		memset(&k, 0, sizeof(k));
		k.fd = -1;
		k.dupfd = -1;
		while (is_blank(*p))
			p++;
		if (!*p || *p == '#')
			return PARSE_OK;
		if (isdigit((unsigned char)*p)) {
			q = p;
			k.fd = read_num(&q);
			if (*q == '<' || *q == '>') {
				if (k.fd < 0) {
					snprintf(errtok, errsz, "%.*s",
						 (int)(q - p), p);
					return PARSE_FD;
				}
				p = q;
			} else {
				k.fd = -1;
			}
		}
		switch (*p) {
		case '|':
			if (p[1] == '|') {
				k.type = T_OR;
				p += 2;
			} else {
				k.type = T_PIPE;
				p++;
			}
			break;
		case '&':
			if (p[1] != '&') {
				snprintf(errtok, errsz, "&");
				return PARSE_TOKEN;
			}
			k.type = T_AND;
			p += 2;
			break;
		case ';':
			k.type = T_SEMI;
			p++;
			break;
		case '<':
		case '>':
			k.type = T_REDIR;
			if (*p == '<') {
				if (p[1] == '<') {
					snprintf(errtok, errsz, "<<");
					return PARSE_TOKEN;
				}
				k.kind = R_IN;
				if (k.fd < 0)
					k.fd = 0;
				p++;
			} else {
				k.kind = p[1] == '>' ? R_APPEND : R_OUT;
				if (k.fd < 0)
					k.fd = 1;
				p += k.kind == R_APPEND ? 2 : 1;
			}
			if (k.kind != R_APPEND && *p == '&') {
				p++;
				if (!isdigit((unsigned char)*p)) {
					snprintf(errtok, errsz, "&");
					return PARSE_TOKEN;
				}
				q = p;
				k.dupfd = read_num(&p);
				if (k.dupfd < 0) {
					snprintf(errtok, errsz, "%.*s",
						 (int)(p - q), q);
					return PARSE_FD;
				}
				k.kind = R_DUP;
			}
			break;
		default:
			if (scan_word(p, &e) != 0)
				return PARSE_QUOTE;
			k.type = T_WORD;
			k.text = xstrndup(p, (size_t)(e - p));
			p = e;
			break;
		}
		toks_add(t, &k);
	}
}

static void simple_free(struct simple *s)
{
	int i;

	for (i = 0; i < s->nwords; i++)
		free(s->words[i]);
	for (i = 0; i < s->nredirs; i++)
		free(s->redirs[i].target);
	free(s->words);
	free(s->redirs);
	memset(s, 0, sizeof(*s));
}

static void pipeline_free(struct pipeline *p)
{
	int i;

	for (i = 0; i < p->ncmds; i++)
		simple_free(&p->cmds[i]);
	free(p->cmds);
	memset(p, 0, sizeof(*p));
}

void list_free(struct list *l)
{
	int i;

	for (i = 0; i < l->n; i++)
		pipeline_free(&l->items[i].pl);
	free(l->items);
	memset(l, 0, sizeof(*l));
}

static int simple_empty(const struct simple *s)
{
	return s->nwords == 0 && s->nredirs == 0;
}

static void simple_word(struct simple *s, char *text)
{
	if (s->nwords == s->wcap) {
		s->wcap = s->wcap ? s->wcap * 2 : 8;
		s->words = xrealloc(s->words, (size_t)s->wcap * sizeof(*s->words));
	}
	s->words[s->nwords++] = text;
}

static void simple_redir(struct simple *s, const struct tok *k, char *target)
{
	struct redir *r;

	if (s->nredirs == s->rcap) {
		s->rcap = s->rcap ? s->rcap * 2 : 4;
		s->redirs = xrealloc(s->redirs, (size_t)s->rcap * sizeof(*s->redirs));
	}
	r = &s->redirs[s->nredirs++];
	r->kind = k->kind;
	r->fd = k->fd;
	r->dupfd = k->dupfd;
	r->target = target;
}

static void pipeline_cmd(struct pipeline *p, struct simple *s)
{
	if (p->ncmds == p->ccap) {
		p->ccap = p->ccap ? p->ccap * 2 : 4;
		p->cmds = xrealloc(p->cmds, (size_t)p->ccap * sizeof(*p->cmds));
	}
	p->cmds[p->ncmds++] = *s;
	memset(s, 0, sizeof(*s));
}

static void list_item(struct list *l, struct pipeline *p, enum conn c)
{
	if (l->n == l->cap) {
		l->cap = l->cap ? l->cap * 2 : 4;
		l->items = xrealloc(l->items, (size_t)l->cap * sizeof(*l->items));
	}
	l->items[l->n].pl = *p;
	l->items[l->n].conn = c;
	l->n++;
	memset(p, 0, sizeof(*p));
}

static void tok_name(const struct tok *k, char *buf, size_t sz)
{
	switch (k->type) {
	case T_PIPE:
		snprintf(buf, sz, "|");
		break;
	case T_AND:
		snprintf(buf, sz, "&&");
		break;
	case T_OR:
		snprintf(buf, sz, "||");
		break;
	case T_SEMI:
		snprintf(buf, sz, ";");
		break;
	case T_REDIR:
		snprintf(buf, sz, "%s",
			 k->kind == R_IN ? "<" : k->kind == R_APPEND ? ">>" : ">");
		break;
	default:
		snprintf(buf, sz, "%s", k->text ? k->text : "");
		break;
	}
}

int list_parse(const char *line, struct list *l, char *errtok, size_t errsz)
{
	struct toks t;
	struct pipeline pl;
	struct simple cur;
	enum conn pending = CONN_SEQ;
	int rc;
	int i;

	memset(l, 0, sizeof(*l));
	memset(&t, 0, sizeof(t));
	memset(&pl, 0, sizeof(pl));
	memset(&cur, 0, sizeof(cur));
	errtok[0] = '\0';
	rc = lex(line, &t, errtok, errsz);
	if (rc != PARSE_OK)
		goto fail;
	for (i = 0; i < t.n; i++) {
		struct tok *k = &t.v[i];

		switch (k->type) {
		case T_WORD:
			if (cur.nwords >= ARGS_MAX) {
				rc = PARSE_TOO_MANY;
				goto fail;
			}
			simple_word(&cur, k->text);
			k->text = NULL;
			break;
		case T_REDIR:
			if (k->kind == R_DUP) {
				simple_redir(&cur, k, NULL);
				break;
			}
			if (i + 1 >= t.n) {
				rc = PARSE_EOL;
				goto fail;
			}
			if (t.v[i + 1].type != T_WORD) {
				tok_name(&t.v[i + 1], errtok, errsz);
				rc = PARSE_TOKEN;
				goto fail;
			}
			simple_redir(&cur, k, t.v[i + 1].text);
			t.v[i + 1].text = NULL;
			i++;
			break;
		case T_PIPE:
			if (simple_empty(&cur)) {
				tok_name(k, errtok, errsz);
				rc = PARSE_TOKEN;
				goto fail;
			}
			if (pl.ncmds + 1 >= PIPE_MAX) {
				rc = PARSE_TOO_MANY;
				goto fail;
			}
			pipeline_cmd(&pl, &cur);
			break;
		default:
			if (simple_empty(&cur)) {
				tok_name(k, errtok, errsz);
				rc = PARSE_TOKEN;
				goto fail;
			}
			pipeline_cmd(&pl, &cur);
			list_item(l, &pl, pending);
			pending = k->type == T_AND ? CONN_AND :
				  k->type == T_OR ? CONN_OR : CONN_SEQ;
			break;
		}
	}
	if (simple_empty(&cur)) {
		if (pl.ncmds > 0 || pending != CONN_SEQ) {
			rc = PARSE_EOL;
			goto fail;
		}
	} else {
		pipeline_cmd(&pl, &cur);
		list_item(l, &pl, pending);
	}
	toks_free(&t);
	return PARSE_OK;

fail:
	simple_free(&cur);
	pipeline_free(&pl);
	list_free(l);
	toks_free(&t);
	return rc;
}
