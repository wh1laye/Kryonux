#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

void feed_add(struct feed *f, const char *line)
{
	size_t n = strlen(line);

	if (f->len + n + 2 > f->cap) {
		while (f->len + n + 2 > f->cap)
			f->cap = f->cap ? f->cap * 2 : 256;
		f->buf = xrealloc(f->buf, f->cap);
	}
	if (f->len > 0)
		f->buf[f->len++] = '\n';
	memcpy(f->buf + f->len, line, n);
	f->len += n;
	f->buf[f->len] = '\0';
}

void feed_reset(struct feed *f)
{
	f->len = 0;
	if (f->buf)
		f->buf[0] = '\0';
}

void feed_free(struct feed *f)
{
	free(f->buf);
	f->buf = NULL;
	f->len = 0;
	f->cap = 0;
}

static const char *next_sep(const char *p)
{
	const char *b = p;

	while (*p) {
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
		} else if (*p == '#' && (p == b || p[-1] == ' ' || p[-1] == '\t')) {
			return NULL;
		} else if (*p == ';') {
			return p + 1;
		} else {
			p++;
		}
	}
	return NULL;
}

static const char *def_start(const char *text, struct fn_info *fi, enum fn_scan *res)
{
	const char *p = text;

	for (;;) {
		enum fn_scan r;

		while (*p == ' ' || *p == '\t')
			p++;
		r = fn_scan(p, fi);
		if (r != FN_NONE) {
			*res = r;
			return p;
		}
		p = next_sep(p);
		if (!p)
			return NULL;
	}
}

void feed_line(struct state *st, struct feed *f, const char *line)
{
	struct fn_info fi;
	enum fn_scan res;
	const char *p;
	char *rest;

	feed_add(f, line);
	for (;;) {
		p = def_start(f->buf, &fi, &res);
		if (!p) {
			run_line(st, f->buf);
			feed_reset(f);
			return;
		}
		if (p == f->buf)
			break;
		fn_info_free(&fi);
		{
			char *pre = xstrndup(f->buf, (size_t)(p - f->buf));
			size_t keep = strlen(p);

			run_line(st, pre);
			free(pre);
			memmove(f->buf, p, keep + 1);
			f->len = keep;
		}
		if (st->quit || st->returning) {
			feed_reset(f);
			return;
		}
	}
	switch (res) {
	case FN_INCOMPLETE:
		return;
	case FN_DONE:
		func_define(st, fi.name, fi.body);
		st->status = 0;
		rest = xstrdup(fi.rest);
		fn_info_free(&fi);
		feed_reset(f);
		if (*rest == ';')
			memmove(rest, rest + 1, strlen(rest));
		run_text(st, rest);
		free(rest);
		return;
	default:
		say(stderr, M_ERR_TOKEN, fi.tok);
		st->status = 2;
		feed_reset(f);
		return;
	}
}

void feed_end(struct state *st, struct feed *f)
{
	if (f->len > 0) {
		say(stderr, M_ERR_EOL, NULL);
		st->status = 2;
	}
	feed_reset(f);
}

int run_text(struct state *st, const char *text)
{
	struct feed f = { NULL, 0, 0 };
	const char *p = text;

	while (*p && !st->quit && !st->returning) {
		const char *nl = strchr(p, '\n');
		size_t len = nl ? (size_t)(nl - p) : strlen(p);
		char *line = xstrndup(p, len);

		feed_line(st, &f, line);
		free(line);
		p += len;
		if (*p == '\n')
			p++;
	}
	if (!st->quit && !st->returning)
		feed_end(st, &f);
	feed_free(&f);
	return st->status;
}

static char *read_file(const char *path, size_t *len, int *err)
{
	FILE *fp = fopen(path, "r");
	struct stat sb;
	char *buf = NULL;
	size_t cap = 0;
	size_t n = 0;

	*err = 0;
	if (!fp) {
		*err = errno;
		return NULL;
	}
	if (fstat(fileno(fp), &sb) == 0 && S_ISDIR(sb.st_mode)) {
		*err = EISDIR;
		fclose(fp);
		return NULL;
	}
	for (;;) {
		size_t got;

		if (n + 4097 > cap) {
			cap = cap ? cap * 2 : 8192;
			buf = xrealloc(buf, cap);
		}
		got = fread(buf + n, 1, cap - n - 1, fp);
		if (got == 0) {
			if (ferror(fp))
				*err = errno ? errno : EIO;
			break;
		}
		n += got;
		if (n > SCRIPT_MAX) {
			*err = EFBIG;
			break;
		}
	}
	fclose(fp);
	if (*err) {
		free(buf);
		return NULL;
	}
	buf[n] = '\0';
	*len = n;
	return buf;
}

int run_script(struct state *st, const char *path, int argc, char **argv)
{
	size_t len = 0;
	int err;
	char *text = read_file(path, &len, &err);

	if (!text) {
		err_with(M_ERR_SCRIPT, path, err);
		return err == ENOENT || err == ENOTDIR ? 127 : 126;
	}
	if (memchr(text, '\0', len)) {
		say(stderr, M_ERR_BINARY, path);
		free(text);
		return 126;
	}
	free(st->arg0);
	st->arg0 = xstrdup(path);
	st->sargv = argv;
	st->sargc = argc;
	st->interactive = 0;
	run_text(st, text);
	free(text);
	return st->status;
}

int run_source(struct state *st, const char *path, int argc, char **argv)
{
	size_t len = 0;
	int err;
	char *text = read_file(path, &len, &err);
	char **sargv = st->sargv;
	int sargc = st->sargc;

	if (!text) {
		err_with(M_ERR_SCRIPT, path, err);
		return 1;
	}
	if (memchr(text, '\0', len)) {
		say(stderr, M_ERR_BINARY, path);
		free(text);
		return 126;
	}
	if (argc > 0) {
		st->sargv = argv;
		st->sargc = argc;
	}
	st->status = 0;
	run_text(st, text);
	st->returning = 0;
	if (argc > 0) {
		st->sargv = sargv;
		st->sargc = sargc;
	}
	free(text);
	return st->status;
}

static int same_file(const char *a, const char *b)
{
	struct stat sa;
	struct stat sb;

	if (stat(a, &sa) != 0 || stat(b, &sb) != 0)
		return 0;
	return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

static const char *base_of(const char *p)
{
	const char *s = strrchr(p, '/');

	return s ? s + 1 : p;
}

static int names_kryntal(const char *interp, const char *arg)
{
	const char *p = arg;

	if (strcmp(base_of(interp), "kryntal") == 0)
		return 1;
	if (same_file(interp, "/proc/self/exe"))
		return 1;
	if (strcmp(base_of(interp), "env") != 0)
		return 0;
	for (;;) {
		const char *e;
		char *w;
		int hit;

		while (*p == ' ' || *p == '\t')
			p++;
		if (!*p)
			return 0;
		e = p;
		while (*e && *e != ' ' && *e != '\t')
			e++;
		w = xstrndup(p, (size_t)(e - p));
		p = e;
		if (w[0] == '-' || strchr(w, '=')) {
			free(w);
			continue;
		}
		hit = strcmp(base_of(w), "kryntal") == 0;
		free(w);
		return hit;
	}
}

static const char *ext_interp(const char *path)
{
	const char *b = base_of(path);
	const char *dot = strrchr(b, '.');

	if (!dot || dot == b)
		return NULL;
	if (strcmp(dot, ".sh") == 0)
		return "/bin/sh";
	if (strcmp(dot, ".bash") == 0) {
		if (access("/bin/bash", X_OK) == 0)
			return "/bin/bash";
		if (access("/usr/bin/bash", X_OK) == 0)
			return "/usr/bin/bash";
		return "/bin/bash";
	}
	return NULL;
}

int script_delegate(const char *path, char **args, int nargs, int *handled)
{
	char head[1024];
	char interp_buf[1024];
	const char *interp = NULL;
	const char *optarg_s = "";
	char *opt = NULL;
	char **av;
	FILE *fp;
	size_t n = 0;
	int ac = 0;
	int i;
	int err;

	*handled = 0;
	fp = fopen(path, "r");
	if (!fp)
		return 0;
	if (fgets(head, sizeof(head), fp))
		n = strlen(head);
	fclose(fp);
	while (n > 0 && (head[n - 1] == '\n' || head[n - 1] == '\r' ||
			 head[n - 1] == ' ' || head[n - 1] == '\t'))
		head[--n] = '\0';
	if (n >= 2 && head[0] == '#' && head[1] == '!') {
		const char *p = head + 2;
		size_t k = 0;

		while (*p == ' ' || *p == '\t')
			p++;
		while (p[k] && p[k] != ' ' && p[k] != '\t')
			k++;
		if (k == 0 || k >= sizeof(interp_buf))
			return 0;
		memcpy(interp_buf, p, k);
		interp_buf[k] = '\0';
		p += k;
		while (*p == ' ' || *p == '\t')
			p++;
		opt = xstrdup(p);
		optarg_s = opt;
		if (names_kryntal(interp_buf, optarg_s)) {
			free(opt);
			return 0;
		}
		interp = interp_buf;
	} else {
		interp = ext_interp(path);
		if (!interp)
			return 0;
	}
	*handled = 1;
	av = xmalloc((size_t)(nargs + 4) * sizeof(*av));
	av[ac++] = (char *)interp;
	if (*optarg_s)
		av[ac++] = (char *)optarg_s;
	if (path[0] == '-') {
		size_t pl = strlen(path);
		char *fixed = xmalloc(pl + 3);

		fixed[0] = '.';
		fixed[1] = '/';
		memcpy(fixed + 2, path, pl + 1);
		av[ac++] = fixed;
	} else {
		av[ac++] = (char *)path;
	}
	for (i = 0; i < nargs; i++)
		av[ac++] = args[i];
	av[ac] = NULL;
	fflush(NULL);
	if (interp[0] == '/')
		execv(interp, av);
	err = interp[0] == '/' ? errno : ENOENT;
	{
		char msg[PATH_MAX + 128];

		snprintf(msg, sizeof(msg), "%s: %s", interp, strerror(err));
		say(stderr, M_ERR_INTERP, msg);
	}
	free(opt);
	free(av);
	return err == ENOENT || err == ENOTDIR ? 127 : 126;
}

void state_free(struct state *st)
{
	hist_free(&st->hist);
	recovery_free(st);
	context_free(st);
	vars_free(st);
	aliases_free(st);
	funcs_free(st);
	free(st->frames);
	st->frames = NULL;
	st->nframes = 0;
	st->framecap = 0;
	free(st->arg0);
	st->arg0 = NULL;
	config_free(&st->cfg);
}
