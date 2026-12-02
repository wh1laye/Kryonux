#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kryntal.h"

#define FLOW_DEPTH_MAX 8

struct flowdef {
	char name[FLOW_NAME_MAX];
	char src[PATH_MAX + 16];
	int from_config;
	char **steps;
	int n;
};

static int depth;

int flow_name_valid(const char *name)
{
	size_t i;
	size_t len = name ? strlen(name) : 0;

	if (len == 0 || len >= FLOW_NAME_MAX || !isalnum((unsigned char)name[0]))
		return 0;
	for (i = 1; i < len; i++) {
		unsigned char c = (unsigned char)name[i];

		if (!isalnum(c) && c != '_' && c != '-' && c != '.')
			return 0;
	}
	return 1;
}

int flow_dir(char *buf, size_t n)
{
	const char *e = getenv("KRYNTAL_FLOWS");
	const char *x;
	const char *h;
	int len;

	if (e && *e)
		len = snprintf(buf, n, "%s", e);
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
	const char *nl = strchr(text, '\n');
	size_t len = nl ? (size_t)(nl - text) : strlen(text);

	if (len == 0 || len >= n)
		return -1;
	memcpy(name, text, len);
	name[len] = '\0';
	return 0;
}

static void def_free(struct flowdef *d)
{
	int i;

	for (i = 0; i < d->n; i++)
		free(d->steps[i]);
	free(d->steps);
	d->steps = NULL;
	d->n = 0;
}

static int def_push(struct flowdef *d, const char *step)
{
	if (d->n >= FLOW_STEPS_MAX)
		return -1;
	d->steps = xrealloc(d->steps, (size_t)(d->n + 1) * sizeof(*d->steps));
	d->steps[d->n++] = xstrdup(step);
	return 0;
}

static int load_text(struct flowdef *d, const char *text)
{
	const char *p = strchr(text, '\n');

	while (p) {
		const char *s = p + 1;
		const char *e = strchr(s, '\n');
		char *line = e ? xstrndup(s, (size_t)(e - s)) : xstrdup(s);
		int rc = 0;

		if (*trim(line))
			rc = def_push(d, trim(line));
		free(line);
		if (rc != 0)
			return -1;
		p = e;
	}
	return 0;
}

static int load_file(struct flowdef *d, const char *path)
{
	FILE *f = fopen(path, "re");
	char *line = NULL;
	size_t cap = 0;
	int rc = 0;

	if (!f)
		return errno;
	while (getline(&line, &cap, f) != -1) {
		char *s = trim(line);

		if (!*s || *s == '#')
			continue;
		if (def_push(d, s) != 0) {
			rc = E2BIG;
			break;
		}
	}
	free(line);
	fclose(f);
	return rc;
}

static int flow_find(struct state *st, const char *name, struct flowdef *d)
{
	char dir[PATH_MAX];
	int i;
	int rc;

	memset(d, 0, sizeof(*d));
	snprintf(d->name, sizeof(d->name), "%s", name);
	for (i = st->cfg.ndefs - 1; i >= 0; i--) {
		const struct cfgdef *c = &st->cfg.defs[i];
		char nm[FLOW_NAME_MAX];

		if (c->kind != DEF_FLOW || flow_def_name(c->text, nm, sizeof(nm)) != 0 ||
		    strcmp(nm, name) != 0)
			continue;
		d->from_config = 1;
		snprintf(d->src, sizeof(d->src), "%s:%d", st->cfg.path, c->line);
		return load_text(d, c->text) == 0 ? 0 : E2BIG;
	}
	if (flow_dir(dir, sizeof(dir)) != 0)
		return ENOENT;
	if (snprintf(d->src, sizeof(d->src), "%s/%s.flow", dir, name) >= (int)sizeof(d->src))
		return ENAMETOOLONG;
	rc = load_file(d, d->src);
	if (rc != 0)
		def_free(d);
	return rc;
}

static int cmp_str(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static int flow_list(struct state *st)
{
	struct strv names = { NULL, 0, 0 };
	char dir[PATH_MAX];
	int have_dir = flow_dir(dir, sizeof(dir)) == 0;
	int i;
	int shown = 0;

	for (i = 0; i < st->cfg.ndefs; i++) {
		char nm[FLOW_NAME_MAX];

		if (st->cfg.defs[i].kind == DEF_FLOW &&
		    flow_def_name(st->cfg.defs[i].text, nm, sizeof(nm)) == 0)
			strv_push(&names, xstrdup(nm));
	}
	if (have_dir) {
		DIR *d = opendir(dir);
		struct dirent *de;

		if (d) {
			while ((de = readdir(d)) != NULL) {
				size_t len = strlen(de->d_name);
				char *nm;

				if (len < 6 || strcmp(de->d_name + len - 5, ".flow") != 0)
					continue;
				nm = xstrndup(de->d_name, len - 5);
				if (flow_name_valid(nm))
					strv_push(&names, nm);
				else
					free(nm);
			}
			closedir(d);
		}
	}
	if (names.n > 1)
		qsort(names.v, (size_t)names.n, sizeof(*names.v), cmp_str);
	for (i = 0; i < names.n; i++) {
		struct flowdef d;
		char line[PATH_MAX + 128];

		if (i > 0 && strcmp(names.v[i], names.v[i - 1]) == 0)
			continue;
		if (flow_find(st, names.v[i], &d) != 0)
			continue;
		if (!shown++)
			say(stdout, M_FLOW_LIST_HEAD, NULL);
		snprintf(line, sizeof(line), "  %-24s %s: %-4d %s", d.name, tr(M_FLOW_UNIT), d.n,
			 d.from_config ? tr(M_FLOW_SRC_CONFIG) : tr(M_FLOW_SRC_FILE));
		say(stdout, M_LINE, line);
		def_free(&d);
	}
	strv_free(&names);
	if (!shown) {
		say(stdout, M_FLOW_NONE, NULL);
		if (have_dir)
			say(stdout, M_FLOW_HINT, dir);
	}
	return 0;
}

static int flow_load(struct state *st, const char *name, struct flowdef *d)
{
	int rc;

	if (!flow_name_valid(name)) {
		say(stderr, M_ERR_FLOW_NAME, name);
		return 2;
	}
	rc = flow_find(st, name, d);
	if (rc == ENOENT || rc == ENOTDIR) {
		say(stderr, M_ERR_FLOW_NF, name);
		return 1;
	}
	if (rc == E2BIG) {
		say(stderr, M_ERR_FLOW_TOO_MANY, name);
		def_free(d);
		return 1;
	}
	if (rc != 0) {
		err_with(M_ERR_FLOW_IO, d->src, rc);
		return 1;
	}
	if (d->n == 0) {
		say(stderr, M_ERR_FLOW_EMPTY, name);
		def_free(d);
		return 1;
	}
	return 0;
}

static int flow_show(struct state *st, const char *name)
{
	struct flowdef d;
	char line[PATH_MAX + 32];
	int i;
	int rc = flow_load(st, name, &d);

	if (rc != 0)
		return rc;
	say(stdout, M_FLOW_SHOW, d.name);
	say(stdout, M_FLOW_SOURCE, d.src);
	for (i = 0; i < d.n; i++) {
		snprintf(line, sizeof(line), "%3d  %s", i + 1, d.steps[i]);
		say(stdout, M_LINE, line);
	}
	def_free(&d);
	return 0;
}

static long elapsed_ms(const struct timespec *a, const struct timespec *b)
{
	long ms = ((long)b->tv_sec - (long)a->tv_sec) * 1000L + (b->tv_nsec - a->tv_nsec) / 1000000L;

	return ms < 0 ? 0 : ms;
}

static int flow_run(struct state *st, const char *name)
{
	struct flowdef d;
	struct timespec t0;
	struct timespec t1;
	struct timespec s0;
	char arg[PATH_MAX + 128];
	char dur[24];
	const char *on = "";
	const char *red = "";
	const char *off = "";
	int color = prompt_color_ok();
	int rc = flow_load(st, name, &d);
	int i;
	int done = 0;
	int stopped = 0;
	int code = 0;

	if (rc != 0)
		return rc;
	if (depth >= FLOW_DEPTH_MAX) {
		say(stderr, M_ERR_FLOW_DEPTH, NULL);
		def_free(&d);
		return 1;
	}
	if (color) {
		on = "\033[32m";
		red = "\033[31m";
		off = "\033[0m";
	}
	snprintf(arg, sizeof(arg), "%s (%s: %d)", d.name, tr(M_FLOW_UNIT), d.n);
	say(stdout, M_FLOW_START, arg);
	depth++;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	for (i = 0; i < d.n; i++) {
		long ms;

		printf("[%d/%d] %s\n", i + 1, d.n, d.steps[i]);
		fflush(stdout);
		clock_gettime(CLOCK_MONOTONIC, &s0);
		code = run_line(st, d.steps[i]);
		fflush(stdout);
		fflush(stderr);
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = elapsed_ms(&s0, &t1);
		hist_fmt_duration(ms, dur, sizeof(dur));
		if (code == 0) {
			printf("      %s%s%s  %s\n", on, tr(M_FLOW_OK), off, dur);
			done++;
			if (st->quit) {
				stopped = 1;
				break;
			}
			continue;
		}
		printf("      %s%s (rc=%d)%s  %s\n", red, tr(M_FLOW_FAILED_STEP), code, off, dur);
		break;
	}
	depth--;
	clock_gettime(CLOCK_MONOTONIC, &t1);
	hist_fmt_duration(elapsed_ms(&t0, &t1), dur, sizeof(dur));
	if (code == 0 && !stopped) {
		snprintf(arg, sizeof(arg), "%s, %s: %d/%d, %s", d.name, tr(M_FLOW_UNIT), done, d.n, dur);
		printf("%s", on);
		say(stdout, M_FLOW_DONE, arg);
		printf("%s", off);
	} else if (stopped) {
		snprintf(arg, sizeof(arg), "%s, %s %d/%d, %s", d.name, tr(M_FLOW_STEP_WORD), done, d.n, dur);
		say(stdout, M_FLOW_STOPPED, arg);
	} else {
		snprintf(arg, sizeof(arg), "%s, %s %d/%d, rc=%d, %s", d.name, tr(M_FLOW_STEP_WORD),
			 done + 1, d.n, code, dur);
		printf("%s", red);
		say(stdout, M_FLOW_FAIL, arg);
		printf("%s", off);
	}
	fflush(stdout);
	def_free(&d);
	return code;
}

int flow_builtin(struct state *st, int argc, char **argv)
{
	if (argc == 1 || (argc == 2 && strcmp(argv[1], "list") == 0))
		return flow_list(st);
	if (argc == 3 && strcmp(argv[1], "show") == 0)
		return flow_show(st, argv[2]);
	if (argc == 3 && strcmp(argv[1], "run") == 0)
		return flow_run(st, argv[2]);
	say(stderr, M_ERR_FLOW_USAGE, NULL);
	return 2;
}
