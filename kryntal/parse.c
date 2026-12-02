#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

struct pctx {
	struct list *l;
	struct pipeline pl;
	struct simple cur;
	enum conn conn;
	int have;
	int need;
	char *tok;
	size_t toksz;
};

static int is_blank(char c)
{
	return c == ' ' || c == '\t' || c == '\r';
}

static int is_op(char c)
{
	return c == '|' || c == '&' || c == ';' || c == '<' || c == '>' || c == '(' ||
	       c == ')' || c == '\n';
}

static int word_break(char c)
{
	return c == '\0' || is_blank(c) || is_op(c);
}

static size_t op_len(const char *p)
{
	if ((p[0] == '|' || p[0] == '&' || p[0] == ';' || p[0] == '<' || p[0] == '>') &&
	    p[1] == p[0])
		return 2;
	return 1;
}

static const char *scan_word(const char *p, int *err)
{
	while (!word_break(*p)) {
		if (*p == '\\' && p[1]) {
			p += 2;
		} else if (*p == '\'') {
			const char *q = strchr(p + 1, '\'');

			if (!q) {
				*err = 1;
				return p;
			}
			p = q + 1;
		} else if (*p == '"') {
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1])
					p++;
				p++;
			}
			if (!*p) {
				*err = 1;
				return p;
			}
			p++;
		} else {
			p++;
		}
	}
	return p;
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

static void pipeline_free(struct pipeline *pl)
{
	int i;

	for (i = 0; i < pl->ncmds; i++)
		simple_free(&pl->cmds[i]);
	free(pl->cmds);
	memset(pl, 0, sizeof(*pl));
}

void list_free(struct list *l)
{
	int i;

	for (i = 0; i < l->n; i++)
		pipeline_free(&l->items[i].pl);
	free(l->items);
	memset(l, 0, sizeof(*l));
}

static int pfail(struct pctx *c, int rc, const char *tok, size_t n)
{
	if (c->tok && c->toksz > 0) {
		size_t k = n < c->toksz - 1 ? n : c->toksz - 1;

		if (tok && k)
			memcpy(c->tok, tok, k);
		c->tok[k] = '\0';
	}
	simple_free(&c->cur);
	pipeline_free(&c->pl);
	list_free(c->l);
	return rc;
}

static int end_cmd(struct pctx *c)
{
	struct pipeline *pl = &c->pl;

	if (pl->ncmds >= PIPE_MAX)
		return PARSE_TOO_MANY;
	if (pl->ncmds == pl->ccap) {
		pl->ccap = pl->ccap ? pl->ccap * 2 : 4;
		pl->cmds = xrealloc(pl->cmds, (size_t)pl->ccap * sizeof(*pl->cmds));
	}
	pl->cmds[pl->ncmds++] = c->cur;
	memset(&c->cur, 0, sizeof(c->cur));
	c->have = 0;
	return PARSE_OK;
}

static int end_pipeline(struct pctx *c)
{
	struct list *l = c->l;

	if (l->n == l->cap) {
		l->cap = l->cap ? l->cap * 2 : 4;
		l->items = xrealloc(l->items, (size_t)l->cap * sizeof(*l->items));
	}
	l->items[l->n].pl = c->pl;
	l->items[l->n].conn = c->conn;
	l->n++;
	memset(&c->pl, 0, sizeof(c->pl));
	return PARSE_OK;
}

static int finish(struct pctx *c)
{
	int rc = end_cmd(c);

	if (rc == PARSE_OK)
		rc = end_pipeline(c);
	return rc;
}

static int tok_sep(struct pctx *c, const char **pp)
{
	const char *p = *pp;
	int rc;

	if (c->have) {
		rc = finish(c);
		if (rc != PARSE_OK)
			return pfail(c, rc, NULL, 0);
		c->conn = CONN_SEQ;
		c->need = 0;
		*pp = p + 1;
		return PARSE_OK;
	}
	if (*p == '\n') {
		if (c->need)
			return pfail(c, PARSE_EOL, NULL, 0);
		*pp = p + 1;
		return PARSE_OK;
	}
	return pfail(c, PARSE_TOKEN, p, op_len(p));
}

static int tok_pipe(struct pctx *c, const char **pp)
{
	const char *p = *pp;
	int two = p[1] == '|';
	int rc;

	if (!c->have)
		return pfail(c, PARSE_TOKEN, p, two ? 2 : 1);
	rc = end_cmd(c);
	if (rc == PARSE_OK && two)
		rc = end_pipeline(c);
	if (rc != PARSE_OK)
		return pfail(c, rc, NULL, 0);
	if (two)
		c->conn = CONN_OR;
	c->need = 1;
	*pp = p + (two ? 2 : 1);
	return PARSE_OK;
}

static int tok_amp(struct pctx *c, const char **pp)
{
	const char *p = *pp;
	int rc;

	if (p[1] != '&')
		return pfail(c, PARSE_TOKEN, p, 1);
	if (!c->have)
		return pfail(c, PARSE_TOKEN, p, 2);
	rc = finish(c);
	if (rc != PARSE_OK)
		return pfail(c, rc, NULL, 0);
	c->conn = CONN_AND;
	c->need = 1;
	*pp = p + 2;
	return PARSE_OK;
}

static int tok_word(struct pctx *c, const char **pp)
{
	const char *p = *pp;
	int err = 0;
	const char *e = scan_word(p, &err);
	struct simple *s = &c->cur;

	if (err)
		return pfail(c, PARSE_QUOTE, NULL, 0);
	if (s->nwords >= ARGS_MAX)
		return pfail(c, PARSE_TOO_MANY, NULL, 0);
	if (s->nwords == s->wcap) {
		s->wcap = s->wcap ? s->wcap * 2 : 8;
		s->words = xrealloc(s->words, (size_t)s->wcap * sizeof(*s->words));
	}
	s->words[s->nwords++] = xstrndup(p, (size_t)(e - p));
	c->have = 1;
	c->need = 0;
	*pp = e;
	return PARSE_OK;
}

static int redir_start(const char *p)
{
	const char *d = p;

	while (*d >= '0' && *d <= '9')
		d++;
	return *d == '<' || *d == '>';
}

static int fd_value(struct pctx *c, const char *p, size_t n, int *out)
{
	long v = 0;
	size_t k;

	for (k = 0; k < n && v <= FD_MAX; k++)
		v = v * 10 + (p[k] - '0');
	if (v > FD_MAX)
		return pfail(c, PARSE_FD, p, n);
	*out = (int)v;
	return PARSE_OK;
}

static int parse_redir(struct pctx *c, const char **pp)
{
	const char *p = *pp;
	const char *d = p;
	int fd = -1;
	int dupfd = -1;
	enum redir_kind kind;
	char op;
	char *target = NULL;
	struct redir *r;
	int rc;

	while (*d >= '0' && *d <= '9')
		d++;
	if (d > p) {
		rc = fd_value(c, p, (size_t)(d - p), &fd);
		if (rc != PARSE_OK)
			return rc;
		p = d;
	}
	op = *p++;
	if (op == '<' && *p == '<')
		return pfail(c, PARSE_TOKEN, "<<", 2);
	kind = op == '<' ? R_IN : R_OUT;
	if (op == '>' && *p == '>') {
		kind = R_APPEND;
		p++;
	}
	if (fd < 0)
		fd = op == '<' ? 0 : 1;
	if (*p == '&' && kind != R_APPEND) {
		const char *e;
		int err = 0;

		p++;
		e = p;
		while (*e >= '0' && *e <= '9')
			e++;
		if (e == p || !word_break(*e)) {
			const char *we;

			if (*p == '\0' || *p == '\n')
				return pfail(c, PARSE_EOL, NULL, 0);
			if (is_op(*p))
				return pfail(c, PARSE_TOKEN, p, op_len(p));
			we = scan_word(p, &err);
			if (err)
				return pfail(c, PARSE_QUOTE, NULL, 0);
			return pfail(c, PARSE_TOKEN, p, (size_t)(we - p));
		}
		rc = fd_value(c, p, (size_t)(e - p), &dupfd);
		if (rc != PARSE_OK)
			return rc;
		kind = R_DUP;
		p = e;
	} else {
		const char *e;
		int err = 0;

		while (is_blank(*p))
			p++;
		if (*p == '\0' || *p == '\n' || *p == '#')
			return pfail(c, PARSE_EOL, NULL, 0);
		if (is_op(*p))
			return pfail(c, PARSE_TOKEN, p, op_len(p));
		e = scan_word(p, &err);
		if (err)
			return pfail(c, PARSE_QUOTE, NULL, 0);
		target = xstrndup(p, (size_t)(e - p));
		p = e;
	}
	if (c->cur.nredirs >= ARGS_MAX) {
		free(target);
		return pfail(c, PARSE_TOO_MANY, NULL, 0);
	}
	if (c->cur.nredirs == c->cur.rcap) {
		c->cur.rcap = c->cur.rcap ? c->cur.rcap * 2 : 4;
		c->cur.redirs = xrealloc(c->cur.redirs, (size_t)c->cur.rcap * sizeof(*c->cur.redirs));
	}
	r = &c->cur.redirs[c->cur.nredirs++];
	r->kind = kind;
	r->fd = fd;
	r->dupfd = dupfd;
	r->target = target;
	c->have = 1;
	c->need = 0;
	*pp = p;
	return PARSE_OK;
}

int list_parse(const char *line, struct list *l, char *errtok, size_t errsz)
{
	struct pctx c;
	const char *p = line;
	int rc;

	memset(l, 0, sizeof(*l));
	memset(&c, 0, sizeof(c));
	c.l = l;
	c.conn = CONN_SEQ;
	c.tok = errtok;
	c.toksz = errsz;
	if (errtok && errsz > 0)
		errtok[0] = '\0';
	for (;;) {
		while (is_blank(*p))
			p++;
		if (!*p)
			break;
		if (*p == '#') {
			while (*p && *p != '\n')
				p++;
			continue;
		}
		if (*p == '\n' || *p == ';')
			rc = tok_sep(&c, &p);
		else if (*p == '|')
			rc = tok_pipe(&c, &p);
		else if (*p == '&')
			rc = tok_amp(&c, &p);
		else if (*p == '(' || *p == ')')
			rc = pfail(&c, PARSE_TOKEN, p, 1);
		else if (redir_start(p))
			rc = parse_redir(&c, &p);
		else
			rc = tok_word(&c, &p);
		if (rc != PARSE_OK)
			return rc;
	}
	if (c.have) {
		rc = finish(&c);
		if (rc != PARSE_OK)
			return pfail(&c, rc, NULL, 0);
	} else if (c.need) {
		return pfail(&c, PARSE_EOL, NULL, 0);
	}
	return PARSE_OK;
}
