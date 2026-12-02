#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

static int path_make(struct history *h)
{
	const char *p = getenv("KRYNTAL_HISTORY");
	const char *x;
	const char *home;
	int len;

	if (p && *p)
		len = snprintf(h->path, sizeof(h->path), "%s", p);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(h->path, sizeof(h->path), "%s/kryntal/history", x);
	else if ((home = home_dir()))
		len = snprintf(h->path, sizeof(h->path), "%s/.config/kryntal/history", home);
	else
		return -1;
	return len < 0 || (size_t)len >= sizeof(h->path) ? -1 : 0;
}

void hist_init(struct history *h)
{
	memset(h, 0, sizeof(*h));
	h->has_path = path_make(h) == 0;
}

static void make_parents(const char *path)
{
	char buf[PATH_MAX];
	char *s;

	snprintf(buf, sizeof(buf), "%s", path);
	for (s = buf + 1; *s; s++) {
		if (*s != '/')
			continue;
		*s = '\0';
		(void)mkdir(buf, 0700);
		*s = '/';
	}
}

static char *esc(const char *s)
{
	char *o = xmalloc(strlen(s) * 2 + 1);
	char *q = o;

	for (; *s; s++) {
		switch (*s) {
		case '\\':
			*q++ = '\\';
			*q++ = '\\';
			break;
		case '\n':
			*q++ = '\\';
			*q++ = 'n';
			break;
		case '\t':
			*q++ = '\\';
			*q++ = 't';
			break;
		case '\r':
			*q++ = '\\';
			*q++ = 'r';
			break;
		default:
			*q++ = *s;
		}
	}
	*q = '\0';
	return o;
}

static char *unesc(const char *s)
{
	char *o = xmalloc(strlen(s) + 1);
	char *q = o;

	while (*s) {
		if (*s == '\\' && s[1]) {
			switch (s[1]) {
			case '\\':
				*q++ = '\\';
				s += 2;
				continue;
			case 'n':
				*q++ = '\n';
				s += 2;
				continue;
			case 't':
				*q++ = '\t';
				s += 2;
				continue;
			case 'r':
				*q++ = '\r';
				s += 2;
				continue;
			default:
				break;
			}
		}
		*q++ = *s++;
	}
	*q = '\0';
	return o;
}

static void push(struct history *h, long start, long ms, int status, char *cmd)
{
	if (h->n >= h->cap) {
		h->cap = h->cap ? h->cap * 2 : 64;
		h->e = xrealloc(h->e, (size_t)h->cap * sizeof(*h->e));
	}
	h->e[h->n].start = start;
	h->e[h->n].ms = ms;
	h->e[h->n].status = status;
	h->e[h->n].cmd = cmd;
	h->n++;
}

static char *record_line(const struct hentry *e, size_t *len)
{
	char *c = esc(e->cmd);
	int n = snprintf(NULL, 0, "%ld\t%ld\t%d\t%s\n", e->start, e->ms, e->status, c);
	char *line;

	if (n < 0)
		die_nomem();
	line = xmalloc((size_t)n + 1);
	snprintf(line, (size_t)n + 1, "%ld\t%ld\t%d\t%s\n", e->start, e->ms, e->status, c);
	free(c);
	*len = (size_t)n;
	return line;
}

static int write_all(int fd, const char *b, size_t n)
{
	while (n > 0) {
		ssize_t w = write(fd, b, n);

		if (w < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		b += w;
		n -= (size_t)w;
	}
	return 0;
}

static int parse_file(const char *path, struct history *out)
{
	FILE *f = fopen(path, "re");
	char *line = NULL;
	size_t cap = 0;
	ssize_t n;

	if (!f)
		return errno;
	while ((n = getline(&line, &cap, f)) >= 0) {
		char *p = line;
		char *end;
		long start;
		long ms;
		long st;

		if (n > 0 && line[n - 1] == '\n')
			line[n - 1] = '\0';
		start = strtol(p, &end, 10);
		if (end == p || *end != '\t')
			continue;
		p = end + 1;
		ms = strtol(p, &end, 10);
		if (end == p || *end != '\t')
			continue;
		p = end + 1;
		st = strtol(p, &end, 10);
		if (end == p || *end != '\t' || !end[1])
			continue;
		if (ms < 0 || st < 0 || st > 255)
			continue;
		push(out, start, ms, (int)st, unesc(end + 1));
	}
	free(line);
	fclose(f);
	return 0;
}

static void free_entries(struct history *h)
{
	int i;

	for (i = 0; i < h->n; i++)
		free(h->e[i].cmd);
	free(h->e);
	h->e = NULL;
	h->n = 0;
	h->cap = 0;
}

static void rewrite(struct history *h)
{
	char tmp[PATH_MAX + 32];
	int fd;
	int i;
	int ok = 1;

	if (snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", h->path, (long)getpid()) >= (int)sizeof(tmp))
		return;
	fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	if (fd < 0)
		return;
	for (i = 0; i < h->n && ok; i++) {
		size_t len;
		char *line = record_line(&h->e[i], &len);

		ok = write_all(fd, line, len) == 0;
		free(line);
	}
	if (close(fd) != 0)
		ok = 0;
	if (!ok || rename(tmp, h->path) != 0)
		unlink(tmp);
}

void hist_load(struct history *h)
{
	free_entries(h);
	if (!h->has_path)
		return;
	if (parse_file(h->path, h) != 0)
		return;
	if (h->n > HIST_MAX) {
		int drop = h->n - HIST_MAX;
		int i;

		for (i = 0; i < drop; i++)
			free(h->e[i].cmd);
		memmove(h->e, h->e + drop, (size_t)HIST_MAX * sizeof(*h->e));
		h->n = HIST_MAX;
		rewrite(h);
	}
}

void hist_add(struct history *h, const char *cmd, long start, long ms, int status)
{
	const char *p = cmd;
	struct hentry e;
	char *line;
	size_t len;
	int fd;

	while (*p && isspace((unsigned char)*p))
		p++;
	if (!*p)
		return;
	if (h->skip) {
		h->skip = 0;
		return;
	}
	if (strlen(cmd) > HIST_LINE_MAX)
		return;
	push(h, start, ms, status, xstrdup(cmd));
	if (!h->has_path)
		return;
	e = h->e[h->n - 1];
	line = record_line(&e, &len);
	make_parents(h->path);
	fd = open(h->path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
	if (fd < 0 || write_all(fd, line, len) != 0) {
		if (!h->warned) {
			h->warned = 1;
			say(stderr, M_WARN_HIST_WRITE, h->path);
		}
	}
	if (fd >= 0)
		close(fd);
	free(line);
}

int hist_clear(struct history *h)
{
	int fd;

	free_entries(h);
	h->skip = 1;
	if (!h->has_path)
		return 0;
	fd = open(h->path, O_WRONLY | O_TRUNC | O_CLOEXEC);
	if (fd < 0)
		return errno == ENOENT ? 0 : errno;
	close(fd);
	return 0;
}

void hist_fmt_duration(long ms, char *buf, size_t n)
{
	if (ms < 1000)
		snprintf(buf, n, "%ldms", ms);
	else if (ms < 60000)
		snprintf(buf, n, "%ld.%lds", ms / 1000, (ms % 1000) / 100);
	else if (ms < 3600000)
		snprintf(buf, n, "%ldm%02lds", ms / 60000, (ms / 1000) % 60);
	else
		snprintf(buf, n, "%ldh%02ldm", ms / 3600000, (ms / 60000) % 60);
}

static void print_cmd(const char *s)
{
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;

		if (c == '\n')
			fputs("\\n", stdout);
		else if (c < 0x20 || c == 0x7f)
			fputc('?', stdout);
		else
			fputc(c, stdout);
	}
	fputc('\n', stdout);
}

int hist_print(const struct history *h, int limit)
{
	struct history t;
	int err = 0;
	int first;
	int i;

	memset(&t, 0, sizeof(t));
	if (h->has_path)
		err = parse_file(h->path, &t);
	if (err && err != ENOENT) {
		err_with(M_ERR_HISTORY_IO, h->path, err);
		return 1;
	}
	if (t.n == 0) {
		say(stdout, M_HISTORY_EMPTY, NULL);
		free_entries(&t);
		return 0;
	}
	first = limit > 0 && limit < t.n ? t.n - limit : 0;
	for (i = first; i < t.n; i++) {
		char ts[32];
		char dur[24];
		time_t when = (time_t)t.e[i].start;
		struct tm tm;

		if (!localtime_r(&when, &tm) ||
		    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tm) == 0)
			snprintf(ts, sizeof(ts), "%ld", t.e[i].start);
		hist_fmt_duration(t.e[i].ms, dur, sizeof(dur));
		printf("%5d  %s  rc=%-3d  %8s  ", i + 1, ts, t.e[i].status, dur);
		print_cmd(t.e[i].cmd);
	}
	free_entries(&t);
	return 0;
}

int hist_print_recent(const struct history *h, int limit, const char *indent, int color)
{
	struct history t;
	int first;
	int i;
	int shown = 0;

	memset(&t, 0, sizeof(t));
	if (!h->has_path || parse_file(h->path, &t) != 0 || t.n == 0) {
		free_entries(&t);
		return 0;
	}
	first = limit > 0 && limit < t.n ? t.n - limit : 0;
	for (i = t.n - 1; i >= first; i--) {
		char dur[24];
		char lab[16];
		int ok = t.e[i].status == 0;

		hist_fmt_duration(t.e[i].ms, dur, sizeof(dur));
		if (ok)
			snprintf(lab, sizeof(lab), "ok");
		else
			snprintf(lab, sizeof(lab), "rc=%d", t.e[i].status);
		printf("%s%s%-6s%s %8s  ", indent, color ? (ok ? "\033[32m" : "\033[31m") : "", lab,
		       color ? "\033[0m" : "", dur);
		print_cmd(t.e[i].cmd);
		shown++;
	}
	free_entries(&t);
	return shown;
}

void hist_free(struct history *h)
{
	free_entries(h);
}
