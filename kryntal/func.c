#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

static int is_fn_char(char c)
{
	return isalnum((unsigned char)c) || c == '_' || c == '.' || c == ':' || c == '-';
}

static int is_hblank(char c)
{
	return c == ' ' || c == '\t' || c == '\r';
}

static const char *skip_hblank(const char *p)
{
	while (is_hblank(*p))
		p++;
	return p;
}

static int name_ok(const char *s, size_t n)
{
	size_t i;

	if (n == 0 || n > 255)
		return 0;
	if (!(isalpha((unsigned char)s[0]) || s[0] == '_'))
		return 0;
	for (i = 1; i < n; i++) {
		if (!is_fn_char(s[i]))
			return 0;
	}
	return 1;
}

int func_name_valid(const char *name)
{
	return name_ok(name, strlen(name));
}

static int scan_block(const char *p, const char **bend, const char **after)
{
	int depth = 1;
	int cmdpos = 1;
	int fnfirst = 0;
	int prev_paren = 0;

	while (*p) {
		char c = *p;
		const char *start;
		size_t len;

		if (c == ' ' || c == '\t' || c == '\r') {
			p++;
			continue;
		}
		if (c == '\n' || c == ';' || c == '&' || c == '|') {
			cmdpos = 1;
			fnfirst = 0;
			prev_paren = 0;
			p++;
			continue;
		}
		if (c == '#') {
			while (*p && *p != '\n')
				p++;
			continue;
		}
		if (c == '(' || c == '<' || c == '>') {
			p++;
			continue;
		}
		if (c == ')') {
			prev_paren = 1;
			p++;
			continue;
		}
		start = p;
		while (*p && !strchr(" \t\r\n;&|()<>", *p)) {
			if (*p == '\'') {
				const char *q = strchr(p + 1, '\'');

				if (!q)
					return 0;
				p = q + 1;
			} else if (*p == '"') {
				p++;
				while (*p && *p != '"') {
					if (*p == '\\' && p[1])
						p++;
					p++;
				}
				if (!*p)
					return 0;
				p++;
			} else if (*p == '\\') {
				p += p[1] ? 2 : 1;
			} else if (*p == '$' && p[1] == '{') {
				const char *q = strchr(p + 2, '}');

				if (!q)
					return 0;
				p = q + 1;
			} else {
				p++;
			}
		}
		len = (size_t)(p - start);
		if (len == 1 && *start == '}' && cmdpos) {
			depth--;
			if (depth == 0) {
				*bend = start;
				*after = p;
				return 1;
			}
			cmdpos = 0;
		} else if (len == 1 && *start == '{' && (prev_paren || fnfirst)) {
			depth++;
			cmdpos = 1;
			fnfirst = 0;
		} else {
			if (cmdpos)
				fnfirst = (len == 2 && strncmp(start, "fn", 2) == 0) ||
					  (len == 8 && strncmp(start, "function", 8) == 0);
			cmdpos = 0;
		}
		prev_paren = 0;
	}
	return 0;
}

static void bad_token(struct fn_info *fi, const char *p)
{
	size_t n = 0;

	while (p[n] && !is_hblank(p[n]) && p[n] != '\n' && n < sizeof(fi->tok) - 1)
		n++;
	memcpy(fi->tok, p, n);
	fi->tok[n] = '\0';
}

enum fn_scan fn_scan(const char *text, struct fn_info *fi)
{
	const char *p = skip_hblank(text);
	const char *ns = p;
	const char *bend;
	const char *after;
	const char *q;
	size_t n;
	int keyword = 0;
	int parens = 0;

	memset(fi, 0, sizeof(*fi));
	while (is_fn_char(*p))
		p++;
	n = (size_t)(p - ns);
	if (n == 0)
		return FN_NONE;
	if (((n == 2 && strncmp(ns, "fn", 2) == 0) || (n == 8 && strncmp(ns, "function", 8) == 0)) &&
	    is_hblank(*p)) {
		const char *s = skip_hblank(p);
		const char *e = s;

		while (is_fn_char(*e))
			e++;
		if (e > s) {
			keyword = 1;
			ns = s;
			n = (size_t)(e - s);
			p = e;
		}
	}
	if (!name_ok(ns, n))
		return FN_NONE;
	p = skip_hblank(p);
	if (*p == '(') {
		p = skip_hblank(p + 1);
		if (*p != ')') {
			if (!keyword)
				return FN_NONE;
			bad_token(fi, p);
			return FN_BAD;
		}
		p++;
		parens = 1;
	} else if (!keyword) {
		return FN_NONE;
	}
	if (!parens) {
		p = skip_hblank(p);
		if (*p != '{')
			return FN_NONE;
	} else {
		for (;;) {
			p = skip_hblank(p);
			if (*p == '\n') {
				p++;
			} else if (*p == '#') {
				while (*p && *p != '\n')
					p++;
			} else {
				break;
			}
		}
		if (*p == '\0')
			return FN_INCOMPLETE;
	}
	if (*p != '{' || !(p[1] == '\0' || is_hblank(p[1]) || p[1] == '\n')) {
		bad_token(fi, p);
		return FN_BAD;
	}
	if (!scan_block(p + 1, &bend, &after))
		return FN_INCOMPLETE;
	q = skip_hblank(after);
	if (*q == ';') {
		q++;
	} else if (*q != '\0' && *q != '\n' && *q != '#') {
		bad_token(fi, q);
		return FN_BAD;
	}
	fi->name = xstrndup(ns, n);
	fi->body = xstrndup(p + 1, (size_t)(bend - (p + 1)));
	fi->rest = q;
	return FN_DONE;
}

void fn_info_free(struct fn_info *fi)
{
	free(fi->name);
	free(fi->body);
	fi->name = NULL;
	fi->body = NULL;
}

struct func *func_find(struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->nfuncs; i++) {
		if (strcmp(st->funcs[i].name, name) == 0)
			return &st->funcs[i];
	}
	return NULL;
}

void func_define(struct state *st, const char *name, const char *body)
{
	struct func *f = func_find(st, name);

	if (f) {
		free(f->body);
		f->body = xstrdup(body);
		return;
	}
	if (st->nfuncs == st->fcap) {
		st->fcap = st->fcap ? st->fcap * 2 : 8;
		st->funcs = xrealloc(st->funcs, (size_t)st->fcap * sizeof(*st->funcs));
	}
	f = &st->funcs[st->nfuncs++];
	f->name = xstrdup(name);
	f->body = xstrdup(body);
}

int func_remove(struct state *st, const char *name)
{
	struct func *f = func_find(st, name);

	if (!f)
		return -1;
	free(f->name);
	free(f->body);
	st->nfuncs--;
	memmove(f, f + 1, (size_t)(st->funcs + st->nfuncs - f) * sizeof(*f));
	return 0;
}

void funcs_free(struct state *st)
{
	int i;

	for (i = 0; i < st->nfuncs; i++) {
		free(st->funcs[i].name);
		free(st->funcs[i].body);
	}
	free(st->funcs);
	st->funcs = NULL;
	st->nfuncs = 0;
	st->fcap = 0;
}

const char *pos_get(struct state *st, int n)
{
	char **v = st->sargv;
	int c = st->sargc;

	if (st->nframes > 0) {
		v = st->frames[st->nframes - 1].argv;
		c = st->frames[st->nframes - 1].argc;
	}
	if (n < 1 || n > c)
		return NULL;
	return v[n - 1];
}

int pos_count(struct state *st)
{
	if (st->nframes > 0)
		return st->frames[st->nframes - 1].argc;
	return st->sargc;
}

void local_declare(struct state *st, const char *name, const char *value)
{
	struct frame *f = &st->frames[st->nframes - 1];
	struct localvar *lv;
	const char *cur;
	int i;

	for (i = 0; i < f->nlocals; i++) {
		if (strcmp(f->locals[i].name, name) == 0)
			goto assign;
	}
	if (f->nlocals == f->lcap) {
		f->lcap = f->lcap ? f->lcap * 2 : 4;
		f->locals = xrealloc(f->locals, (size_t)f->lcap * sizeof(*f->locals));
	}
	lv = &f->locals[f->nlocals++];
	cur = var_get(st, name);
	lv->name = xstrdup(name);
	lv->was_set = cur != NULL;
	lv->old = cur ? xstrdup(cur) : NULL;
	lv->was_exported = getenv(name) != NULL;
assign:
	if (value)
		var_assign(st, name, value);
	else
		var_unset(st, name);
}

void frame_release_locals(struct state *st, struct frame *f)
{
	int i;

	for (i = f->nlocals - 1; i >= 0; i--) {
		struct localvar *lv = &f->locals[i];

		var_unset(st, lv->name);
		if (lv->was_set) {
			if (lv->was_exported)
				var_export(st, lv->name, lv->old);
			else
				var_assign(st, lv->name, lv->old);
		}
		free(lv->name);
		free(lv->old);
	}
	free(f->locals);
	f->locals = NULL;
	f->nlocals = 0;
	f->lcap = 0;
}

int func_call(struct state *st, const struct func *fn, int argc, char **argv)
{
	struct frame *f;
	char *body;
	int i;
	int rc;

	if (st->nframes >= FUNC_DEPTH_MAX) {
		say(stderr, M_ERR_FUNC_DEPTH, fn->name);
		return 1;
	}
	if (st->nframes == st->framecap) {
		st->framecap = st->framecap ? st->framecap * 2 : 8;
		st->frames = xrealloc(st->frames, (size_t)st->framecap * sizeof(*st->frames));
	}
	f = &st->frames[st->nframes++];
	memset(f, 0, sizeof(*f));
	f->argc = argc > 1 ? argc - 1 : 0;
	f->argv = xmalloc((size_t)(f->argc + 1) * sizeof(*f->argv));
	for (i = 0; i < f->argc; i++)
		f->argv[i] = xstrdup(argv[i + 1]);
	body = xstrdup(fn->body);
	st->returning = 0;
	run_text(st, body);
	rc = st->status;
	st->returning = 0;
	free(body);
	f = &st->frames[st->nframes - 1];
	frame_release_locals(st, f);
	for (i = 0; i < f->argc; i++)
		free(f->argv[i]);
	free(f->argv);
	st->nframes--;
	return rc;
}
