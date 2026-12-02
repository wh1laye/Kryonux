#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

static const char *skip_blank(const char *p)
{
	while (*p == ' ' || *p == '\t')
		p++;
	return p;
}

static size_t fname_len(const char *p)
{
	size_t n = 0;

	while (p[n] && (unsigned char)p[n] > ' ' && (unsigned char)p[n] != 0x7f &&
	       !strchr("|&;<>()$`\\\"'=#~*?[]{}/", p[n]))
		n++;
	return n;
}

int func_name_valid(const char *name)
{
	size_t n = fname_len(name);

	return n > 0 && n <= NAME_LIMIT && name[n] == '\0';
}

static int is_kw(const char *p, size_t n)
{
	return (n == 2 && strncmp(p, "fn", 2) == 0) || (n == 8 && strncmp(p, "function", 8) == 0);
}

static void set_tok(struct fn_info *fi, const char *q)
{
	size_t n = strcspn(q, " \t\r\n;|&<>()");

	if (n == 0)
		n = 1;
	if (n >= sizeof(fi->tok))
		n = sizeof(fi->tok) - 1;
	memcpy(fi->tok, q, n);
	fi->tok[n] = '\0';
}

static int find_close(const char *b, const char **close)
{
	const char *p = b;
	int cmd = 1;

	while (*p) {
		char c = *p;
		char prev = p > b ? p[-1] : ' ';

		if (c == '\'') {
			const char *q = strchr(p + 1, '\'');

			if (!q)
				return 0;
			p = q + 1;
			cmd = 0;
			continue;
		}
		if (c == '"') {
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1])
					p++;
				p++;
			}
			if (!*p)
				return 0;
			p++;
			cmd = 0;
			continue;
		}
		if (c == '\\') {
			if (!p[1])
				return 0;
			p += 2;
			cmd = 0;
			continue;
		}
		if (c == '#' && strchr(" \t\n;|&", prev)) {
			while (*p && *p != '\n')
				p++;
			continue;
		}
		if (c == '\n' || c == ';' || c == '|' || c == '&') {
			cmd = 1;
			p++;
			continue;
		}
		if (c == ' ' || c == '\t') {
			p++;
			continue;
		}
		if (c == '}' && cmd) {
			char n = p[1];

			if (!n || n == ' ' || n == '\t' || n == '\n' || n == ';' || n == '&' ||
			    n == '|') {
				*close = p;
				return 1;
			}
		}
		cmd = 0;
		p++;
	}
	return 0;
}

enum fn_scan fn_scan(const char *text, struct fn_info *fi)
{
	const char *p = text;
	const char *name;
	const char *q;
	const char *close;
	const char *rest;
	size_t nl;
	size_t n;

	memset(fi, 0, sizeof(*fi));
	while (*p == ' ' || *p == '\t')
		p++;
	n = fname_len(p);
	if (n == 0)
		return FN_NONE;
	name = p;
	nl = n;
	q = skip_blank(p + n);
	if (is_kw(p, n) && q > p + n && fname_len(q) > 0) {
		name = q;
		nl = fname_len(q);
		q = skip_blank(q + nl);
		if (*q == '(') {
			const char *r = skip_blank(q + 1);

			if (*r != ')') {
				if (!*r)
					return FN_INCOMPLETE;
				set_tok(fi, r);
				return FN_BAD;
			}
			q = r + 1;
		}
	} else if (*q == '(') {
		const char *r = skip_blank(q + 1);

		if (*r != ')')
			return FN_NONE;
		q = r + 1;
	} else {
		return FN_NONE;
	}
	for (;;) {
		q = skip_blank(q);
		if (*q == '\n' || *q == '\r') {
			q++;
			continue;
		}
		if (*q == '#') {
			while (*q && *q != '\n')
				q++;
			continue;
		}
		break;
	}
	if (!*q)
		return FN_INCOMPLETE;
	if (*q != '{') {
		set_tok(fi, q);
		return FN_BAD;
	}
	q++;
	if (!find_close(q, &close))
		return FN_INCOMPLETE;
	rest = skip_blank(close + 1);
	if (*rest && *rest != '\n' && *rest != ';' && *rest != '#') {
		set_tok(fi, rest);
		return FN_BAD;
	}
	fi->name = xstrndup(name, nl);
	fi->body = xstrndup(q, (size_t)(close - q));
	fi->rest = rest;
	return FN_DONE;
}

void fn_info_free(struct fn_info *fi)
{
	free(fi->name);
	free(fi->body);
	fi->name = NULL;
	fi->body = NULL;
}

static int ffind(const struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->nfuncs; i++) {
		if (strcmp(st->funcs[i].name, name) == 0)
			return i;
	}
	return -1;
}

void func_define(struct state *st, const char *name, const char *body)
{
	int i = ffind(st, name);

	if (i >= 0) {
		free(st->funcs[i].body);
		st->funcs[i].body = xstrdup(body);
		return;
	}
	if (st->nfuncs == st->fcap) {
		st->fcap = st->fcap ? st->fcap * 2 : 16;
		st->funcs = xrealloc(st->funcs, (size_t)st->fcap * sizeof(*st->funcs));
	}
	st->funcs[st->nfuncs].name = xstrdup(name);
	st->funcs[st->nfuncs].body = xstrdup(body);
	st->nfuncs++;
}

struct func *func_find(struct state *st, const char *name)
{
	int i = ffind(st, name);

	return i >= 0 ? &st->funcs[i] : NULL;
}

int func_remove(struct state *st, const char *name)
{
	int i = ffind(st, name);

	if (i < 0)
		return -1;
	free(st->funcs[i].name);
	free(st->funcs[i].body);
	memmove(&st->funcs[i], &st->funcs[i + 1],
		(size_t)(st->nfuncs - i - 1) * sizeof(*st->funcs));
	st->nfuncs--;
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

int func_call(struct state *st, const struct func *f, int argc, char **argv)
{
	char *name = xstrdup(f->name);
	char *body = xstrdup(f->body);
	struct frame *fr;
	int code;
	int i;

	if (st->nframes >= FUNC_DEPTH_MAX) {
		say(stderr, M_ERR_FUNC_DEPTH, name);
		free(name);
		free(body);
		return 1;
	}
	if (st->nframes == st->framecap) {
		st->framecap = st->framecap ? st->framecap * 2 : 16;
		st->frames = xrealloc(st->frames, (size_t)st->framecap * sizeof(*st->frames));
	}
	fr = &st->frames[st->nframes++];
	memset(fr, 0, sizeof(*fr));
	fr->argv = xmalloc((size_t)(argc + 1) * sizeof(*fr->argv));
	for (i = 0; i < argc; i++)
		fr->argv[i] = xstrdup(argv[i]);
	fr->argv[argc] = NULL;
	fr->argc = argc;
	st->returning = 0;
	run_text(st, body);
	code = st->status;
	fr = &st->frames[st->nframes - 1];
	frame_release_locals(st, fr);
	for (i = 0; i < fr->argc; i++)
		free(fr->argv[i]);
	free(fr->argv);
	fr->argv = NULL;
	st->nframes--;
	st->returning = 0;
	free(name);
	free(body);
	return code;
}
