#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

#define FLOW_DEPTH_MAX 8
#define FLOW_EXT_FLOW ".flow"
#define FLOW_EXT_KRYNTAL ".kryntal"

struct flowdef {
	char name[FLOW_NAME_MAX];
	char where[PATH_MAX + 32];
	struct strv steps;
	int file;
	int over;
};

static int flow_depth;
static int flow_base;

int flow_name_valid(const char *name)
{
	size_t i;
	size_t n;

	if (!name)
		return 0;
	n = strlen(name);
	if (n == 0 || n >= FLOW_NAME_MAX)
		return 0;
	for (i = 0; i < n; i++) {
		unsigned char c = (unsigned char)name[i];
		int alnum = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
			    (c >= 'A' && c <= 'Z');

		if (alnum || c == '_')
			continue;
		if (i > 0 && (c == '-' || c == '.'))
			continue;
		return 0;
	}
	return 1;
}

int flow_dir(char *buf, size_t n)
{
	const char *p = getenv("KRYNTAL_FLOWS");
	const char *x;
	const char *h;
	int len;

	if (p && *p)
		len = snprintf(buf, n, "%s", p);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(buf, n, "%s/kryntal/flows", x);
	else if ((h = home_dir()))
		len = snprintf(buf, n, "%s/.config/kryntal/flows", h);
	else
		return -1;
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

int flow_def_name(const char *text, char *name, size_t n)
{
	size_t len = strcspn(text, "\n");

	if (len == 0 || len >= n)
		return -1;
	memcpy(name, text, len);
	name[len] = '\0';
	return 0;
}

char *flow_inline_def(const char *line)
{
	char *copy = xstrdup(line);
	char *s = trim(copy);
	char name[FLOW_NAME_MAX];
	char *out;
	size_t olen;
	size_t len;
	const char *p;
	const char *body;
	const char *end;
	const char *piece;
	int depth = 0;
	char quote = 0;

	if (strncmp(s, "flow", 4) != 0 || (s[4] != ' ' && s[4] != '\t'))
		goto fail;
	p = s + 4;
	while (*p == ' ' || *p == '\t')
		p++;
	len = strcspn(p, " \t{");
	if (len == 0 || len >= sizeof(name))
		goto fail;
	memcpy(name, p, len);
	name[len] = '\0';
	if (!flow_name_valid(name))
		goto fail;
	p += len;
	while (*p == ' ' || *p == '\t')
		p++;
	if (*p != '{')
		goto fail;
	body = p + 1;
	len = strlen(s);
	if (len == 0 || s[len - 1] != '}' || s + len - 1 < body)
		goto fail;
	end = s + len - 1;
	olen = strlen(name);
	out = xmalloc(olen + (size_t)(end - body) * 2 + 8);
	memcpy(out, name, olen);
	piece = body;
	for (p = body; p <= end; p++) {
		int split = 0;

		if (p == end) {
			split = 1;
		} else if (quote) {
			if (quote == '"' && *p == '\\' && p + 1 < end)
				p++;
			else if (*p == quote)
				quote = 0;
		} else if (*p == '\'' || *p == '"') {
			quote = *p;
		} else if (*p == '\\' && p + 1 < end) {
			p++;
		} else if (*p == '#' && (p == body || p[-1] == ' ' || p[-1] == '\t' || p[-1] == ';')) {
			while (p + 1 < end && p[1] != '\n')
				p++;
		} else if (*p == '{') {
			depth++;
		} else if (*p == '}') {
			if (--depth < 0) {
				free(out);
				goto fail;
			}
		} else if (*p == ';' && depth == 0) {
			split = 1;
		}
		if (split) {
			size_t pl = (size_t)(p - piece);
			char *tmp = xstrndup(piece, pl);
			char *t = trim(tmp);

			if (*t && *t != '#') {
				size_t tl = strlen(t);

				out[olen++] = '\n';
				memcpy(out + olen, t, tl);
				olen += tl;
			}
			free(tmp);
			piece = p + 1;
		}
	}
	if (quote || depth != 0) {
		free(out);
		goto fail;
	}
	out[olen] = '\0';
	free(copy);
	return out;
fail:
	free(copy);
	return NULL;
}

static void flow_free(struct flowdef *d)
{
	strv_free(&d->steps);
}

static int step_add(struct flowdef *d, const char *text)
{
	if (d->steps.n >= FLOW_STEPS_MAX) {
		d->over = 1;
		return -1;
	}
	strv_push(&d->steps, xstrdup(text));
	return 0;
}

static int fn_open(const char *text)
{
	struct fn_info fi;
	enum fn_scan r;

	memset(&fi, 0, sizeof(fi));
	r = fn_scan(text, &fi);
	if (r == FN_DONE)
		fn_info_free(&fi);
	return r == FN_INCOMPLETE;
}

static void parse_steps(struct flowdef *d, const char *text)
{
	const char *p = text;
	struct feed acc = { NULL, 0, 0 };

	while (*p && !d->over) {
		size_t len = strcspn(p, "\n");
		char *raw = xstrndup(p, len);
		char *t = trim(raw);

		p += len;
		if (*p == '\n')
			p++;
		if (acc.len == 0 && (!*t || *t == '#')) {
			free(raw);
			continue;
		}
		feed_add(&acc, t);
		free(raw);
		if (fn_open(acc.buf))
			continue;
		step_add(d, acc.buf);
		feed_reset(&acc);
	}
	if (acc.len > 0 && !d->over)
		step_add(d, acc.buf);
	feed_free(&acc);
}

static int read_all(const char *path, char **out)
{
	FILE *fp = fopen(path, "r");
	struct stat sb;
	char *buf = NULL;
	size_t cap = 0;
	size_t n = 0;
	int err = 0;

	if (!fp)
		return errno;
	if (fstat(fileno(fp), &sb) == 0 && S_ISDIR(sb.st_mode)) {
		fclose(fp);
		return EISDIR;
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
				err = errno ? errno : EIO;
			break;
		}
		n += got;
		if (n > SCRIPT_MAX) {
			err = EFBIG;
			break;
		}
	}
	fclose(fp);
	if (!err) {
		buf[n] = '\0';
		if (strlen(buf) != n)
			err = ENOEXEC;
	}
	if (err) {
		free(buf);
		return err;
	}
	*out = buf;
	return 0;
}

static void report_io(const char *path, int err)
{
	char msg[PATH_MAX + 128];

	snprintf(msg, sizeof(msg), "%s: %s", path, strerror(err));
	say(stderr, M_ERR_FLOW_IO, msg);
}

static int load_config(struct state *st, const char *name, struct flowdef *d)
{
	int i;

	for (i = st->cfg.ndefs - 1; i >= 0; i--) {
		const struct cfgdef *c = &st->cfg.defs[i];
		char nm[FLOW_NAME_MAX];
		const char *body;

		if (c->kind != DEF_FLOW || flow_def_name(c->text, nm, sizeof(nm)) != 0)
			continue;
		if (strcmp(nm, name) != 0)
			continue;
		memset(d, 0, sizeof(*d));
		snprintf(d->name, sizeof(d->name), "%s", name);
		if (st->cfg.path[0])
			snprintf(d->where, sizeof(d->where), "%s:%d", st->cfg.path, c->line);
		body = strchr(c->text, '\n');
		if (body)
			parse_steps(d, body + 1);
		return 1;
	}
	return 0;
}

static int load_file(const char *dir, const char *name, struct flowdef *d)
{
	static const char *const exts[] = { FLOW_EXT_FLOW, FLOW_EXT_KRYNTAL };
	size_t k;

	for (k = 0; k < sizeof(exts) / sizeof(exts[0]); k++) {
		char path[PATH_MAX];
		struct stat sb;
		char *text = NULL;
		int err;

		if (snprintf(path, sizeof(path), "%s/%s%s", dir, name, exts[k]) >=
		    (int)sizeof(path))
			continue;
		if (stat(path, &sb) != 0 || !S_ISREG(sb.st_mode))
			continue;
		err = read_all(path, &text);
		if (err) {
			report_io(path, err);
			return -1;
		}
		memset(d, 0, sizeof(*d));
		snprintf(d->name, sizeof(d->name), "%s", name);
		snprintf(d->where, sizeof(d->where), "%s", path);
		d->file = 1;
		parse_steps(d, text);
		free(text);
		return 1;
	}
	return 0;
}

static int flow_load(struct state *st, const char *name, struct flowdef *d)
{
	char dir[PATH_MAX];
	int r = load_config(st, name, d);

	if (r == 0 && flow_dir(dir, sizeof(dir)) == 0)
		r = load_file(dir, name, d);
	if (r > 0 && d->over) {
		say(stderr, M_ERR_FLOW_TOO_MANY, name);
		flow_free(d);
		return -1;
	}
	return r;
}

static void fmt_ms(long ms, char *buf, size_t n)
{
	if (ms < 1000)
		snprintf(buf, n, "%ldms", ms);
	else if (ms < 60000)
		snprintf(buf, n, "%ld.%02lds", ms / 1000, (ms % 1000) / 10);
	else
		snprintf(buf, n, "%ldm%02lds", ms / 60000, (ms % 60000) / 1000);
}

static long now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long)t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void emit(FILE *f, int indent, const char *color, const char *text)
{
	if (f == stderr)
		fflush(stdout);
	if (color)
		fprintf(f, "%*s\033[%sm%s\033[0m\n", indent, "", color, text);
	else
		fprintf(f, "%*s%s\n", indent, "", text);
	fflush(f);
}

static void emit_msg(FILE *f, int indent, const char *color, enum msg id, const char *arg)
{
	char *s = msg_fmt(id, arg, NULL);

	emit(f, indent, color, s);
	free(s);
}

static char *flat(const char *step)
{
	char *s = xstrdup(step);
	char *p;

	for (p = s; *p; p++) {
		if (*p == '\n' || *p == '\r')
			*p = ' ';
	}
	return s;
}

static int frame_push(struct state *st, const char *name, int argc, char **argv)
{
	struct frame *fr;
	int i;

	if (st->nframes >= FUNC_DEPTH_MAX)
		return -1;
	if (st->nframes == st->framecap) {
		st->framecap = st->framecap ? st->framecap * 2 : 16;
		st->frames = xrealloc(st->frames, (size_t)st->framecap * sizeof(*st->frames));
	}
	fr = &st->frames[st->nframes++];
	memset(fr, 0, sizeof(*fr));
	fr->argv = xmalloc((size_t)(argc + 2) * sizeof(*fr->argv));
	fr->argv[0] = xstrdup(name);
	for (i = 0; i < argc; i++)
		fr->argv[i + 1] = xstrdup(argv[i]);
	fr->argv[argc + 1] = NULL;
	fr->argc = argc + 1;
	return 0;
}

static void frame_pop(struct state *st)
{
	struct frame *fr = &st->frames[st->nframes - 1];
	int i;

	frame_release_locals(st, fr);
	for (i = 0; i < fr->argc; i++)
		free(fr->argv[i]);
	free(fr->argv);
	fr->argv = NULL;
	st->nframes--;
}

static void summary(struct state *st, const struct flowdef *d, int indent, enum msg id,
		    const char *color, int step, int rc, long total)
{
	char tm[32];
	char arg[FLOW_NAME_MAX + 128];
	int n = d->steps.n;

	fmt_ms(total, tm, sizeof(tm));
	(void)st;
	if (id == M_FLOW_DONE)
		snprintf(arg, sizeof(arg), "%s, %s: %d/%d, %s", d->name, tr(M_FLOW_UNIT), step, n, tm);
	else
		snprintf(arg, sizeof(arg), "%s, %s %d/%d, rc=%d, %s", d->name,
			 tr(M_FLOW_STEP_WORD), step, n, rc, tm);
	emit_msg(id == M_FLOW_DONE ? stdout : stderr, indent, color, id, arg);
}

static int run_flow(struct state *st, const struct flowdef *d, int argc, char **argv, int dry)
{
	int indent = flow_depth * 2;
	int color = prompt_color_ok();
	int n = d->steps.n;
	int i;
	int rc = 0;
	int ret = 0;
	int done_at = 0;
	long t0;

	if (n == 0) {
		say(stderr, M_ERR_FLOW_EMPTY, d->name);
		return 1;
	}
	if (!dry && (flow_depth >= FLOW_DEPTH_MAX || st->nframes >= FUNC_DEPTH_MAX)) {
		say(stderr, M_ERR_FLOW_DEPTH, NULL);
		return 1;
	}
	emit_msg(stdout, indent, NULL, M_FLOW_START, d->name);
	if (dry) {
		char tm[FLOW_NAME_MAX + 64];

		for (i = 0; i < n; i++) {
			char *f = flat(d->steps.v[i]);
			char line[1024];

			snprintf(line, sizeof(line), "[%d/%d] %s", i + 1, n, f);
			emit(stdout, indent, NULL, line);
			free(f);
		}
		snprintf(tm, sizeof(tm), "%s, %s: %d", d->name, tr(M_FLOW_UNIT), n);
		emit_msg(stdout, indent, color ? "32" : NULL, M_FLOW_DRY_DONE, tm);
		return 0;
	}
	if (flow_depth == 0)
		flow_base = st->nframes;
	if (frame_push(st, d->name, argc, argv) != 0) {
		say(stderr, M_ERR_FLOW_DEPTH, NULL);
		return 1;
	}
	flow_depth++;
	t0 = now_ms();
	for (i = 0; i < n; i++) {
		char *f = flat(d->steps.v[i]);
		char *step = xstrdup(d->steps.v[i]);
		char line[1200];
		char tm[32];
		long s0;
		long el;
		int fail;

		snprintf(line, sizeof(line), "[%d/%d] %s", i + 1, n, f);
		free(f);
		emit(stdout, indent, NULL, line);
		s0 = now_ms();
		st->status = 0;
		st->returning = 0;
		run_text(st, step);
		free(step);
		rc = st->status;
		ret = st->returning;
		st->returning = 0;
		fflush(NULL);
		el = now_ms() - s0;
		fmt_ms(el, tm, sizeof(tm));
		if (st->quit) {
			summary(st, d, indent, M_FLOW_STOPPED, color ? "33" : NULL, i + 1, rc,
				now_ms() - t0);
			break;
		}
		fail = rc != 0;
		if (!fail) {
			snprintf(line, sizeof(line), "[%d/%d] %s %s", i + 1, n, tr(M_FLOW_OK), tm);
			emit(stdout, indent, color ? "32" : NULL, line);
			if (ret) {
				done_at = i + 1;
				break;
			}
			continue;
		}
		if (rc == 130) {
			snprintf(line, sizeof(line), "[%d/%d] %s %s", i + 1, n,
				 tr(M_FLOW_INTERRUPTED), tm);
			emit(stderr, indent, color ? "33" : NULL, line);
			summary(st, d, indent, M_FLOW_STOPPED, color ? "33" : NULL, i + 1, rc,
				now_ms() - t0);
			break;
		}
		snprintf(line, sizeof(line), "[%d/%d] %s (rc=%d) %s", i + 1, n,
			 tr(M_FLOW_FAILED_STEP), rc, tm);
		emit(stderr, indent, color ? "31" : NULL, line);
		summary(st, d, indent, M_FLOW_FAIL, color ? "31" : NULL, i + 1, rc,
			now_ms() - t0);
		break;
	}
	if (i == n)
		summary(st, d, indent, M_FLOW_DONE, color ? "32" : NULL, n, 0, now_ms() - t0);
	else if (done_at)
		summary(st, d, indent, M_FLOW_DONE, color ? "32" : NULL, done_at, 0,
			now_ms() - t0);
	flow_depth--;
	frame_pop(st);
	st->returning = ret && !st->quit && flow_base > 0;
	st->status = rc;
	return rc;
}

static int run_named(struct state *st, const char *name, int argc, char **argv, int dry)
{
	struct flowdef d;
	int r;
	int rc;

	if (!flow_name_valid(name)) {
		say(stderr, M_ERR_FLOW_NAME, name);
		return 2;
	}
	r = flow_load(st, name, &d);
	if (r < 0)
		return 1;
	if (r == 0) {
		say(stderr, M_ERR_FLOW_NF, name);
		return 1;
	}
	rc = run_flow(st, &d, argc, argv, dry);
	flow_free(&d);
	return rc;
}

static int cmp_name(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static void collect_names(struct state *st, const char *dir, int have_dir, struct strv *out)
{
	int i;
	DIR *dp;

	for (i = 0; i < st->cfg.ndefs; i++) {
		const struct cfgdef *c = &st->cfg.defs[i];
		char nm[FLOW_NAME_MAX];

		if (c->kind == DEF_FLOW && flow_def_name(c->text, nm, sizeof(nm)) == 0 &&
		    flow_name_valid(nm))
			strv_push(out, xstrdup(nm));
	}
	dp = have_dir ? opendir(dir) : NULL;
	if (dp) {
		struct dirent *de;

		while ((de = readdir(dp)) != NULL) {
			const char *fn = de->d_name;
			size_t len = strlen(fn);
			size_t el = 0;
			char *nm;

			if (len > strlen(FLOW_EXT_FLOW) &&
			    strcmp(fn + len - strlen(FLOW_EXT_FLOW), FLOW_EXT_FLOW) == 0)
				el = strlen(FLOW_EXT_FLOW);
			else if (len > strlen(FLOW_EXT_KRYNTAL) &&
				 strcmp(fn + len - strlen(FLOW_EXT_KRYNTAL), FLOW_EXT_KRYNTAL) == 0)
				el = strlen(FLOW_EXT_KRYNTAL);
			if (el == 0)
				continue;
			nm = xstrndup(fn, len - el);
			if (flow_name_valid(nm))
				strv_push(out, nm);
			else
				free(nm);
		}
		closedir(dp);
	}
	if (out->n > 1)
		qsort(out->v, (size_t)out->n, sizeof(*out->v), cmp_name);
}

void flow_names(struct state *st, struct strv *out)
{
	char dir[PATH_MAX];
	int have_dir = flow_dir(dir, sizeof(dir)) == 0;

	collect_names(st, dir, have_dir, out);
}

static size_t cols(const char *s)
{
	size_t n = 0;

	for (; *s; s++) {
		if (((unsigned char)*s & 0xC0) != 0x80)
			n++;
	}
	return n;
}

static void pad(size_t have, size_t want)
{
	while (have++ < want)
		fputc(' ', stdout);
}

static int flow_list(struct state *st)
{
	char dir[PATH_MAX];
	int have_dir = flow_dir(dir, sizeof(dir)) == 0;
	struct strv names = { NULL, 0, 0 };
	struct flowdef *defs;
	int nd = 0;
	int i;
	size_t wname = 0;
	size_t wsrc = 0;

	collect_names(st, dir, have_dir, &names);
	defs = xmalloc((size_t)(names.n + 1) * sizeof(*defs));
	for (i = 0; i < names.n; i++) {
		if (i > 0 && strcmp(names.v[i], names.v[i - 1]) == 0)
			continue;
		if (flow_load(st, names.v[i], &defs[nd]) > 0)
			nd++;
	}
	if (nd == 0) {
		say(stdout, M_FLOW_NONE, NULL);
		say(stdout, M_FLOW_HINT, have_dir ? dir : "~/.config/kryntal/flows");
		free(defs);
		strv_free(&names);
		return 0;
	}
	say(stdout, M_FLOW_LIST_HEAD, NULL);
	for (i = 0; i < nd; i++) {
		const char *src = tr(defs[i].file ? M_FLOW_SRC_FILE : M_FLOW_SRC_CONFIG);

		if (cols(defs[i].name) > wname)
			wname = cols(defs[i].name);
		if (cols(src) > wsrc)
			wsrc = cols(src);
	}
	for (i = 0; i < nd; i++) {
		const char *src = tr(defs[i].file ? M_FLOW_SRC_FILE : M_FLOW_SRC_CONFIG);

		printf("  %s", defs[i].name);
		pad(cols(defs[i].name), wname);
		printf("  %s", src);
		pad(cols(src), wsrc);
		printf("  %s: %d\n", tr(M_FLOW_UNIT), defs[i].steps.n);
		flow_free(&defs[i]);
	}
	free(defs);
	strv_free(&names);
	return 0;
}

static int flow_show(struct state *st, const char *name)
{
	struct flowdef d;
	char src[PATH_MAX + 64];
	int r;
	int i;
	int w = 1;

	if (!flow_name_valid(name)) {
		say(stderr, M_ERR_FLOW_NAME, name);
		return 2;
	}
	r = flow_load(st, name, &d);
	if (r < 0)
		return 1;
	if (r == 0) {
		say(stderr, M_ERR_FLOW_NF, name);
		return 1;
	}
	if (d.file)
		snprintf(src, sizeof(src), "%s", d.where);
	else if (d.where[0])
		snprintf(src, sizeof(src), "%s (%s)", tr(M_FLOW_SRC_CONFIG), d.where);
	else
		snprintf(src, sizeof(src), "%s", tr(M_FLOW_SRC_CONFIG));
	say(stdout, M_FLOW_SHOW, name);
	say(stdout, M_FLOW_SOURCE, src);
	while (d.steps.n >= 10 * w && w < 6)
		w++;
	for (i = 0; i < d.steps.n; i++) {
		char *f = flat(d.steps.v[i]);

		printf("  %*d  %s\n", w, i + 1, f);
		free(f);
	}
	flow_free(&d);
	return 0;
}

static int static_word(const char *w)
{
	if (!*w)
		return 0;
	for (; *w; w++) {
		if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-", *w))
			return 0;
	}
	return 1;
}

static const char *nested_target(const struct simple *c)
{
	int i = 1;

	if (c->nwords < 2 || strcmp(c->words[0], "flow") != 0)
		return NULL;
	if (strcmp(c->words[1], "list") == 0 || strcmp(c->words[1], "show") == 0 ||
	    strcmp(c->words[1], "check") == 0)
		return NULL;
	if (strcmp(c->words[1], "run") == 0) {
		i = 2;
		while (i < c->nwords && strcmp(c->words[i], "--dry-run") == 0)
			i++;
		if (i >= c->nwords)
			return NULL;
	}
	return static_word(c->words[i]) ? c->words[i] : NULL;
}

static void check_report(const char *flow, int step, const char *text, int *bad)
{
	char detail[256];

	snprintf(detail, sizeof(detail), "%s %d: %s", tr(M_FLOW_STEP_WORD), step, text);
	say2(stderr, M_ERR_FLOW_CHECK, flow, detail);
	(*bad)++;
}

struct lname {
	char *name;
	char *body;
	int checked;
	int step;
	char flow[FLOW_NAME_MAX];
};

struct chk {
	struct lname *v;
	int n;
	int cap;
	const char *visit[FUNC_DEPTH_MAX];
	int nvisit;
};

static void check_warn(const char *flow, int step, const char *text)
{
	char detail[256];

	snprintf(detail, sizeof(detail), "%s %d: %s", tr(M_FLOW_STEP_WORD), step, text);
	say2(stderr, M_ERR_FLOW_CHECK, flow, detail);
}

static int word_dynamic(const char *w)
{
	return strchr(w, '$') != NULL || strchr(w, '`') != NULL;
}

static void chk_add(struct chk *c, const char *name, const char *body, const char *flow,
		    int step)
{
	if (c->n == c->cap) {
		c->cap = c->cap ? c->cap * 2 : 8;
		c->v = xrealloc(c->v, (size_t)c->cap * sizeof(*c->v));
	}
	c->v[c->n].name = xstrdup(name);
	c->v[c->n].body = body ? xstrdup(body) : NULL;
	c->v[c->n].checked = 0;
	c->v[c->n].step = step;
	snprintf(c->v[c->n].flow, sizeof(c->v[c->n].flow), "%s", flow);
	c->n++;
}

static void chk_free(struct chk *c)
{
	int i;

	for (i = 0; i < c->n; i++) {
		free(c->v[i].name);
		free(c->v[i].body);
	}
	free(c->v);
	c->v = NULL;
	c->n = 0;
	c->cap = 0;
}

static struct lname *chk_local(const struct chk *c, const char *name)
{
	int i;

	for (i = c->n - 1; i >= 0; i--) {
		if (strcmp(c->v[i].name, name) == 0)
			return &c->v[i];
	}
	return NULL;
}

static int word_plain(const char *w)
{
	if (!*w)
		return 0;
	for (; *w; w++) {
		if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-+:@%", *w))
			return 0;
	}
	return 1;
}

static int is_assignment(const char *w)
{
	const char *p = w;

	if (!(isalpha((unsigned char)*p) || *p == '_'))
		return 0;
	while (isalnum((unsigned char)*p) || *p == '_')
		p++;
	return *p == '+' ? p[1] == '=' : *p == '=';
}

static void chk_body(struct state *st, struct chk *c, const char *body, const char *flow,
		     int step, const char *fname, int *bad);

static void chk_cmd(struct state *st, struct chk *c, const struct simple *cmd, const char *flow,
		    int step, const char *fname, int *bad)
{
	int i = 0;
	int bypass = 0;
	int builtin_only = 0;
	const char *w;
	struct lname *ln;
	const struct func *ff;
	const char *fbody = NULL;
	int found = 0;
	int k;

	while (i < cmd->nwords && is_assignment(cmd->words[i]))
		i++;
	if (i >= cmd->nwords)
		return;
	if (strcmp(cmd->words[i], "alias") == 0) {
		for (k = i + 1; k < cmd->nwords; k++) {
			const char *eq = strchr(cmd->words[k], '=');

			if (eq && eq > cmd->words[k]) {
				char *nm = xstrndup(cmd->words[k], (size_t)(eq - cmd->words[k]));

				chk_add(c, nm, NULL, flow, step);
				free(nm);
			}
		}
		return;
	}
	if (strcmp(cmd->words[i], "command") == 0 || strcmp(cmd->words[i], "builtin") == 0) {
		builtin_only = cmd->words[i][0] == 'b';
		bypass = 1;
		i++;
		while (i < cmd->nwords && cmd->words[i][0] == '-' && cmd->words[i][1])
			i++;
		if (i >= cmd->nwords)
			return;
	}
	w = cmd->words[i];
	if (!word_plain(w)) {
		if (word_dynamic(w)) {
			char *m = msg_fmt(M_FLOW_DYN_CMD, w, NULL);
			char text[FLOW_NAME_MAX + 160];

			snprintf(text, sizeof(text), "%s", m);
			free(m);
			check_warn(flow, step, text);
		}
		return;
	}
	if (builtin_only) {
		if (!builtin_find(w, 1)) {
			char text[FLOW_NAME_MAX + 160];
			char *m = fname ? msg_fmt(M_FLOW_BAD_FN_BUILTIN, w, fname) :
					  msg_fmt(M_FLOW_BAD_BUILTIN, w, NULL);

			snprintf(text, sizeof(text), "%s", m);
			free(m);
			check_report(flow, step, text, bad);
		}
		return;
	}
	ln = bypass ? NULL : chk_local(c, w);
	ff = bypass ? NULL : func_find(st, w);
	if (ln) {
		found = 1;
		fbody = ln->body;
		ln->checked = 1;
	} else if (ff) {
		found = 1;
		fbody = ff->body;
	} else if (!bypass && alias_get(st, w)) {
		found = 1;
	} else if (builtin_find(w, 1)) {
		found = 1;
	} else if (path_find_exec(w, NULL, 0)) {
		found = 1;
	}
	if (!found) {
		char text[FLOW_NAME_MAX + 160];
		char *m = fname ? msg_fmt(M_FLOW_BAD_FN_CMD, w, fname) : msg_fmt(M_FLOW_BAD_CMD, w, NULL);

		snprintf(text, sizeof(text), "%s", m);
		free(m);
		check_report(flow, step, text, bad);
		return;
	}
	if (fbody) {
		for (k = 0; k < c->nvisit; k++) {
			if (strcmp(c->visit[k], w) == 0)
				return;
		}
		if (c->nvisit >= FUNC_DEPTH_MAX)
			return;
		c->visit[c->nvisit++] = w;
		chk_body(st, c, fbody, flow, step, w, bad);
		c->nvisit--;
	}
}

static void chk_body(struct state *st, struct chk *c, const char *body, const char *flow,
		     int step, const char *fname, int *bad)
{
	struct list l;
	char tok[64];
	int j;
	int k;

	if (list_parse(body, &l, tok, sizeof(tok)) != PARSE_OK) {
		char text[FLOW_NAME_MAX + 160];
		char *m = msg_fmt(M_FLOW_BAD_FN_SYNTAX, fname ? fname : "", NULL);

		snprintf(text, sizeof(text), "%s", m);
		free(m);
		check_report(flow, step, text, bad);
		return;
	}
	for (j = 0; j < l.n; j++) {
		const struct pipeline *pl = &l.items[j].pl;

		for (k = 0; k < pl->ncmds; k++)
			chk_cmd(st, c, &pl->cmds[k], flow, step, fname, bad);
	}
	list_free(&l);
}

static void check_flow(struct state *st, struct chk *c, const struct flowdef *d,
		       const char **chain, int depth, int *bad)
{
	int i;

	chain[depth - 1] = d->name;
	for (i = 0; i < d->steps.n; i++) {
		const char *step = d->steps.v[i];
		struct fn_info fi;
		enum fn_scan fr;
		struct list l;
		char tok[64];
		int j;

		memset(&fi, 0, sizeof(fi));
		fr = fn_scan(step, &fi);
		if (fr == FN_DONE) {
			if (fi.name)
				chk_add(c, fi.name, fi.body ? fi.body : "", d->name, i + 1);
			fn_info_free(&fi);
			continue;
		}
		if (fr != FN_NONE) {
			check_report(d->name, i + 1, tr(M_FLOW_BAD_SYNTAX), bad);
			continue;
		}
		if (list_parse(step, &l, tok, sizeof(tok)) != PARSE_OK) {
			check_report(d->name, i + 1, tr(M_FLOW_BAD_SYNTAX), bad);
			continue;
		}
		for (j = 0; j < l.n; j++) {
			const struct pipeline *pl = &l.items[j].pl;
			const char *target;
			struct flowdef sub;
			char text[FLOW_NAME_MAX + 96];
			int r;
			int k;
			int m;

			for (m = 0; m < pl->ncmds; m++)
				chk_cmd(st, c, &pl->cmds[m], d->name, i + 1, NULL, bad);
			target = pl->ncmds == 1 ? nested_target(&pl->cmds[0]) : NULL;
			if (!target)
				continue;
			for (k = 0; k < depth; k++) {
				if (strcmp(chain[k], target) == 0)
					break;
			}
			if (k < depth) {
				check_report(d->name, i + 1, tr(M_FLOW_BAD_CYCLE), bad);
				continue;
			}
			if (depth >= FLOW_DEPTH_MAX) {
				check_report(d->name, i + 1, tr(M_FLOW_BAD_DEPTH), bad);
				continue;
			}
			r = flow_name_valid(target) ? flow_load(st, target, &sub) : 0;
			if (r <= 0) {
				char *m = msg_fmt(M_FLOW_BAD_NESTED, target, NULL);

				snprintf(text, sizeof(text), "%s", m);
				free(m);
				check_report(d->name, i + 1, text, bad);
				continue;
			}
			check_flow(st, c, &sub, chain, depth + 1, bad);
			flow_free(&sub);
		}
		list_free(&l);
	}
}

static void chk_unused(struct state *st, struct chk *c, int *bad)
{
	int i;

	for (i = 0; i < c->n; i++) {
		char flow[FLOW_NAME_MAX];
		char *name;
		int step;

		if (!c->v[i].body || c->v[i].checked)
			continue;
		c->v[i].checked = 1;
		snprintf(flow, sizeof(flow), "%s", c->v[i].flow);
		step = c->v[i].step;
		name = xstrdup(c->v[i].name);
		c->visit[0] = name;
		c->nvisit = 1;
		chk_body(st, c, c->v[i].body, flow, step, name, bad);
		c->nvisit = 0;
		free(name);
	}
}

static int flow_check(struct state *st, const char *name)
{
	struct flowdef d;
	const char *chain[FLOW_DEPTH_MAX + 1];
	struct chk c;
	char count[16];
	int bad = 0;
	int r;

	if (!flow_name_valid(name)) {
		say(stderr, M_ERR_FLOW_NAME, name);
		return 2;
	}
	r = flow_load(st, name, &d);
	if (r < 0)
		return 1;
	if (r == 0) {
		say(stderr, M_ERR_FLOW_NF, name);
		return 1;
	}
	if (d.steps.n == 0) {
		say(stderr, M_ERR_FLOW_EMPTY, name);
		flow_free(&d);
		return 1;
	}
	memset(&c, 0, sizeof(c));
	check_flow(st, &c, &d, chain, 1, &bad);
	chk_unused(st, &c, &bad);
	chk_free(&c);
	snprintf(count, sizeof(count), "%d", d.steps.n);
	if (!bad)
		say2(stdout, M_FLOW_CHECK_OK, name, count);
	flow_free(&d);
	return bad ? 1 : 0;
}

static int run_args(struct state *st, const char *name, int argc, char **argv, int dry)
{
	int i = 0;

	if (i < argc && strcmp(argv[i], "--dry-run") == 0) {
		dry = 1;
		i++;
	} else if (i < argc && strcmp(argv[i], "--") == 0) {
		i++;
	}
	return run_named(st, name, argc - i, argv + i, dry);
}

static int flow_run_cmd(struct state *st, int argc, char **argv)
{
	int i = 2;
	int dry = 0;

	while (i < argc && argv[i][0] == '-' && argv[i][1]) {
		if (strcmp(argv[i], "--dry-run") == 0) {
			dry = 1;
			i++;
		} else if (strcmp(argv[i], "--") == 0) {
			i++;
			break;
		} else {
			say(stderr, M_ERR_FLOW_OPT, argv[i]);
			return 2;
		}
	}
	if (i >= argc) {
		say(stderr, M_ERR_FLOW_USAGE, NULL);
		return 2;
	}
	return run_args(st, argv[i], argc - i - 1, argv + i + 1, dry);
}

int flow_builtin(struct state *st, int argc, char **argv)
{
	const char *sub;
	struct flowdef d;
	int r;
	int rc;

	if (argc == 1)
		return flow_list(st);
	sub = argv[1];
	if (strcmp(sub, "list") == 0) {
		if (argc != 2) {
			say(stderr, M_ERR_FLOW_USAGE, NULL);
			return 2;
		}
		return flow_list(st);
	}
	if (strcmp(sub, "show") == 0 || strcmp(sub, "check") == 0) {
		if (argc != 3) {
			say(stderr, M_ERR_FLOW_USAGE, NULL);
			return 2;
		}
		return strcmp(sub, "show") == 0 ? flow_show(st, argv[2]) : flow_check(st, argv[2]);
	}
	if (strcmp(sub, "run") == 0)
		return flow_run_cmd(st, argc, argv);
	if (!flow_name_valid(sub)) {
		say(stderr, M_ERR_FLOW_USAGE, NULL);
		return 2;
	}
	r = flow_load(st, sub, &d);
	if (r < 0)
		return 1;
	if (r == 0) {
		say(stderr, M_ERR_FLOW_NOTFOUND, sub);
		return 1;
	}
	flow_free(&d);
	rc = run_args(st, sub, argc - 2, argv + 2, 0);
	return rc;
}
