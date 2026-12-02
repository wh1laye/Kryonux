#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

struct view {
	struct hentry *e;
	int n;
	int cap;
	int owned;
};

static void entries_free(struct hentry *e, int n)
{
	int i;

	for (i = 0; i < n; i++)
		free(e[i].cmd);
	free(e);
}

static char *esc_cmd(const char *s)
{
	size_t i;
	size_t j = 0;
	char *o = xmalloc(strlen(s) * 2 + 1);

	for (i = 0; s[i]; i++) {
		switch (s[i]) {
		case '\\':
			o[j++] = '\\';
			o[j++] = '\\';
			break;
		case '\n':
			o[j++] = '\\';
			o[j++] = 'n';
			break;
		case '\t':
			o[j++] = '\\';
			o[j++] = 't';
			break;
		case '\r':
			o[j++] = '\\';
			o[j++] = 'r';
			break;
		default:
			o[j++] = s[i];
			break;
		}
	}
	o[j] = '\0';
	return o;
}

static char *unesc_cmd(const char *s)
{
	size_t i;
	size_t j = 0;
	char *o = xmalloc(strlen(s) + 1);

	for (i = 0; s[i]; i++) {
		if (s[i] == '\\' && s[i + 1]) {
			i++;
			switch (s[i]) {
			case 'n':
				o[j++] = '\n';
				break;
			case 't':
				o[j++] = '\t';
				break;
			case 'r':
				o[j++] = '\r';
				break;
			case '\\':
				o[j++] = '\\';
				break;
			default:
				o[j++] = '\\';
				o[j++] = s[i];
				break;
			}
		} else {
			o[j++] = s[i];
		}
	}
	o[j] = '\0';
	return o;
}

static int take_num(char **p, long *out)
{
	char *end;
	long v;

	errno = 0;
	v = strtol(*p, &end, 10);
	if (errno || end == *p || *end != '\t')
		return 0;
	*out = v;
	*p = end + 1;
	return 1;
}

static int parse_entry(char *line, struct hentry *out)
{
	char *p = line;
	long a;
	long b;
	long c;

	if (!take_num(&p, &a) || !take_num(&p, &b) || !take_num(&p, &c))
		return 0;
	if (!*p || c < INT_MIN || c > INT_MAX)
		return 0;
	out->start = a;
	out->ms = b < 0 ? 0 : b;
	out->status = (int)c;
	out->cmd = unesc_cmd(p);
	return 1;
}

static void ensure_dir(const char *path)
{
	char *d = xstrdup(path);
	char *s;

	for (s = d + 1; *s; s++) {
		if (*s == '/') {
			*s = '\0';
			if (mkdir(d, 0700) != 0 && errno != EEXIST)
				break;
			*s = '/';
		}
	}
	free(d);
}

static void rewrite_file(const char *path, const struct hentry *e, int n)
{
	char tmp[PATH_MAX + 8];
	FILE *f;
	int fd;
	int i;
	int ok = 1;

	if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
		return;
	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0)
		return;
	f = fdopen(fd, "w");
	if (!f) {
		close(fd);
		unlink(tmp);
		return;
	}
	for (i = 0; i < n; i++) {
		char *esc = esc_cmd(e[i].cmd);

		if (fprintf(f, "%ld\t%ld\t%d\t%s\n", e[i].start, e[i].ms, e[i].status, esc) < 0)
			ok = 0;
		free(esc);
	}
	if (fclose(f) != 0)
		ok = 0;
	if (!ok || rename(tmp, path) != 0)
		unlink(tmp);
}

static void view_load(const struct history *h, struct view *v, int *trimmed)
{
	FILE *f;
	char *line = NULL;
	size_t lcap = 0;
	ssize_t r;

	memset(v, 0, sizeof(*v));
	if (trimmed)
		*trimmed = 0;
	if (!h->has_path) {
		v->e = h->e;
		v->n = h->n;
		return;
	}
	f = fopen(h->path, "re");
	if (!f)
		return;
	v->owned = 1;
	while ((r = getline(&line, &lcap, f)) >= 0) {
		size_t l = (size_t)r;
		struct hentry en;

		if (l > 0 && line[l - 1] == '\n')
			line[--l] = '\0';
		if (l > HIST_LINE_MAX)
			continue;
		if (!parse_entry(line, &en))
			continue;
		if (v->n == v->cap) {
			v->cap = v->cap ? v->cap * 2 : 64;
			v->e = xrealloc(v->e, (size_t)v->cap * sizeof(*v->e));
		}
		v->e[v->n++] = en;
	}
	free(line);
	fclose(f);
	if (v->n > HIST_MAX) {
		int drop = v->n - HIST_MAX;
		int i;

		for (i = 0; i < drop; i++)
			free(v->e[i].cmd);
		memmove(v->e, v->e + drop, (size_t)HIST_MAX * sizeof(*v->e));
		v->n = HIST_MAX;
		if (trimmed)
			*trimmed = 1;
	}
}

static void view_free(struct view *v)
{
	if (v->owned)
		entries_free(v->e, v->n);
	memset(v, 0, sizeof(*v));
}

void hist_init(struct history *h)
{
	const char *env = getenv("KRYNTAL_HISTORY");
	const char *xdg = getenv("XDG_CONFIG_HOME");
	const char *home = home_dir();
	int k = -1;

	memset(h, 0, sizeof(*h));
	if (env && *env)
		k = snprintf(h->path, sizeof(h->path), "%s", env);
	else if (xdg && *xdg == '/')
		k = snprintf(h->path, sizeof(h->path), "%s/kryntal/history", xdg);
	else if (home && *home)
		k = snprintf(h->path, sizeof(h->path), "%s/.config/kryntal/history", home);
	if (k > 0 && (size_t)k < sizeof(h->path))
		h->has_path = 1;
	else
		h->path[0] = '\0';
}

void hist_load(struct history *h)
{
	struct view v;
	int trimmed;

	entries_free(h->e, h->n);
	h->e = NULL;
	h->n = 0;
	h->cap = 0;
	if (!h->has_path)
		return;
	view_load(h, &v, &trimmed);
	h->e = v.e;
	h->n = v.n;
	h->cap = v.cap;
	if (trimmed)
		rewrite_file(h->path, h->e, h->n);
}

static int write_entry(const struct history *h, const char *cmd, long start, long ms, int status)
{
	char *esc = esc_cmd(cmd);
	size_t need = strlen(esc) + 80;
	char *ln = xmalloc(need);
	int k = snprintf(ln, need, "%ld\t%ld\t%d\t%s\n", start, ms, status, esc);
	size_t off = 0;
	size_t total;
	int fd;
	int ok = 1;

	free(esc);
	if (k < 0 || (size_t)k >= need) {
		free(ln);
		return 0;
	}
	total = (size_t)k;
	ensure_dir(h->path);
	fd = open(h->path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
	if (fd < 0) {
		free(ln);
		return 0;
	}
	while (off < total) {
		ssize_t w = write(fd, ln + off, total - off);

		if (w < 0) {
			if (errno == EINTR)
				continue;
			ok = 0;
			break;
		}
		off += (size_t)w;
	}
	if (close(fd) != 0)
		ok = 0;
	free(ln);
	return ok;
}

void hist_add(struct history *h, const char *cmd, long start, long ms, int status)
{
	const char *p;

	if (h->skip) {
		h->skip = 0;
		return;
	}
	for (p = cmd; *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'; p++)
		;
	if (!*p || strlen(cmd) > HIST_LINE_MAX)
		return;
	if (h->n >= HIST_MAX) {
		free(h->e[0].cmd);
		memmove(h->e, h->e + 1, (size_t)(h->n - 1) * sizeof(*h->e));
		h->n--;
	}
	if (h->n == h->cap) {
		h->cap = h->cap ? h->cap * 2 : 64;
		h->e = xrealloc(h->e, (size_t)h->cap * sizeof(*h->e));
	}
	h->e[h->n].start = start;
	h->e[h->n].ms = ms;
	h->e[h->n].status = status;
	h->e[h->n].cmd = xstrdup(cmd);
	h->n++;
	if (h->has_path && !write_entry(h, cmd, start, ms, status) && !h->warned) {
		h->warned = 1;
		say(stderr, M_WARN_HIST_WRITE, h->path);
	}
}

int hist_clear(struct history *h)
{
	int fd;

	entries_free(h->e, h->n);
	h->e = NULL;
	h->n = 0;
	h->cap = 0;
	h->skip = 1;
	if (!h->has_path)
		return 0;
	fd = open(h->path, O_WRONLY | O_TRUNC | O_CLOEXEC);
	if (fd < 0)
		return errno == ENOENT ? 0 : errno;
	if (close(fd) != 0)
		return errno;
	return 0;
}

void hist_fmt_duration(long ms, char *buf, size_t n)
{
	if (ms < 0)
		ms = 0;
	if (ms < 1000) {
		snprintf(buf, n, "%ldms", ms);
	} else if (ms < 60000) {
		snprintf(buf, n, "%ld.%lds", ms / 1000, (ms % 1000) / 100);
	} else if (ms < 3600000) {
		snprintf(buf, n, "%ldm%02lds", ms / 60000, (ms % 60000) / 1000);
	} else {
		snprintf(buf, n, "%ldh%02ldm", ms / 3600000, (ms % 3600000) / 60000);
	}
}

static void put_cmd(FILE *f, const char *s)
{
	for (; *s; s++) {
		switch (*s) {
		case '\n':
			fputs("\\n", f);
			break;
		case '\t':
			fputs("\\t", f);
			break;
		case '\r':
			fputs("\\r", f);
			break;
		default:
			fputc(*s, f);
			break;
		}
	}
}

static int fmt_time(long t, int full, char *buf, size_t n)
{
	time_t tt = (time_t)t;
	struct tm tm;

	buf[0] = '\0';
	if (!localtime_r(&tt, &tm))
		return 0;
	if (full)
		return strftime(buf, n, "%Y-%m-%d %H:%M:%S", &tm) > 0;
	return strftime(buf, n, "%H:%M:%S", &tm) > 0;
}

int hist_print(const struct history *h, int limit)
{
	struct view v;
	int i;

	view_load(h, &v, NULL);
	if (v.n == 0) {
		say(stdout, M_HISTORY_EMPTY, NULL);
		view_free(&v);
		return 0;
	}
	for (i = (limit > 0 && limit < v.n) ? v.n - limit : 0; i < v.n; i++) {
		char when[40];
		char dur[24];

		if (!fmt_time(v.e[i].start, 1, when, sizeof(when)))
			snprintf(when, sizeof(when), "%ld", v.e[i].start);
		hist_fmt_duration(v.e[i].ms, dur, sizeof(dur));
		printf("%5d  %s  rc=%d  %10s  ", i + 1, when, v.e[i].status, dur);
		put_cmd(stdout, v.e[i].cmd);
		fputc('\n', stdout);
	}
	view_free(&v);
	return 0;
}

int hist_print_recent(const struct history *h, int limit, const char *indent, int color)
{
	struct view v;
	int i;
	int first;

	view_load(h, &v, NULL);
	first = (limit > 0 && limit < v.n) ? v.n - limit : 0;
	if (limit <= 0)
		first = v.n;
	for (i = first; i < v.n; i++) {
		char when[40];

		if (!fmt_time(v.e[i].start, 0, when, sizeof(when)))
			snprintf(when, sizeof(when), "--:--:--");
		fputs(indent ? indent : "", stdout);
		if (color)
			printf("\033[90m%s\033[0m  %s", when, v.e[i].status == 0 ? "\033[32m" : "\033[31m");
		else
			printf("%s  ", when);
		printf("rc=%d", v.e[i].status);
		if (color)
			fputs("\033[0m", stdout);
		fputs("  ", stdout);
		put_cmd(stdout, v.e[i].cmd);
		fputc('\n', stdout);
	}
	i = v.n - first;
	view_free(&v);
	return i;
}

void hist_free(struct history *h)
{
	entries_free(h->e, h->n);
	h->e = NULL;
	h->n = 0;
	h->cap = 0;
}
