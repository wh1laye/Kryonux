#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

#define GIT_HEAD_MAX 1024
#define GIT_LINE_MAX 512

static int pjoin(char *out, size_t n, const char *a, const char *b)
{
	int r = snprintf(out, n, "%s%s", a, b);

	return (r < 0 || (size_t)r >= n) ? -1 : 0;
}

static int read_small(const char *path, char *buf, size_t n)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t r;

	if (fd < 0)
		return -1;
	r = read(fd, buf, n - 1);
	close(fd);
	if (r < 0)
		return -1;
	buf[r] = '\0';
	return 0;
}

static size_t rtrim_len(char *v)
{
	size_t l = strlen(v);

	while (l > 0 && (v[l - 1] == '\n' || v[l - 1] == '\r' || v[l - 1] == ' ' || v[l - 1] == '\t'))
		v[--l] = '\0';
	return l;
}

static int locate(struct gitinfo *g, char *gitdir, size_t gn)
{
	char dir[PATH_MAX];
	char dot[PATH_MAX + 8];
	int depth;

	if (!getcwd(dir, sizeof(dir)))
		return -1;
	for (depth = 0; depth < 256; depth++) {
		struct stat sb;
		char *slash;

		if (pjoin(dot, sizeof(dot), dir, "/.git") < 0)
			return -1;
		if (lstat(dot, &sb) == 0) {
			if (S_ISDIR(sb.st_mode)) {
				if (pjoin(gitdir, gn, dot, "") < 0 || pjoin(g->root, sizeof(g->root), dir, "") < 0)
					return -1;
				return 0;
			}
			if (S_ISREG(sb.st_mode)) {
				char txt[PATH_MAX + 16];
				char *v = txt;
				int r;

				if (read_small(dot, txt, sizeof(txt)) < 0 || strncmp(v, "gitdir:", 7) != 0)
					return -1;
				v += 7;
				while (*v == ' ')
					v++;
				if (rtrim_len(v) == 0)
					return -1;
				if (v[0] == '/')
					r = snprintf(gitdir, gn, "%s", v);
				else
					r = snprintf(gitdir, gn, "%s/%s", dir, v);
				if (r < 0 || (size_t)r >= gn || pjoin(g->root, sizeof(g->root), dir, "") < 0)
					return -1;
				return 0;
			}
		}
		slash = strrchr(dir, '/');
		if (!slash)
			return -1;
		if (slash == dir) {
			if (dir[1] == '\0')
				return -1;
			dir[1] = '\0';
		} else {
			*slash = '\0';
		}
	}
	return -1;
}

static int is_hex(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int read_head(struct gitinfo *g, const char *gitdir)
{
	char path[PATH_MAX + 16];
	char txt[GIT_HEAD_MAX];
	char *v = txt;
	size_t l;
	size_t i;

	if (pjoin(path, sizeof(path), gitdir, "/HEAD") < 0 || read_small(path, txt, sizeof(txt)) < 0)
		return -1;
	l = rtrim_len(v);
	if (strncmp(v, "ref:", 4) == 0) {
		v += 4;
		while (*v == ' ')
			v++;
		if (strncmp(v, "refs/heads/", 11) == 0)
			v += 11;
		else if (strncmp(v, "refs/", 5) == 0)
			v += 5;
		if (!*v)
			return -1;
		l = strnlen(v, sizeof(g->branch) - 1);
		memcpy(g->branch, v, l);
		g->branch[l] = '\0';
		g->detached = 0;
		return 0;
	}
	if (l < 7)
		return -1;
	for (i = 0; i < 7; i++) {
		if (!is_hex(v[i]))
			return -1;
	}
	g->branch[0] = '@';
	memcpy(g->branch + 1, v, 7);
	g->branch[8] = '\0';
	g->detached = 1;
	return 0;
}

static void classify(struct gitinfo *g, const char *line, size_t n)
{
	if (n < 2)
		return;
	if (line[0] == '?') {
		g->untracked = 1;
	} else if (line[0] == 'u') {
		g->dirty = 1;
	} else if ((line[0] == '1' || line[0] == '2') && line[1] == ' ' && n >= 4) {
		if (line[2] != '.')
			g->staged = 1;
		if (line[3] != '.')
			g->dirty = 1;
	}
}

static long elapsed_ms(const struct timespec *t0)
{
	struct timespec t1;

	clock_gettime(CLOCK_MONOTONIC, &t1);
	return (long)(t1.tv_sec - t0->tv_sec) * 1000L + (long)((t1.tv_nsec - t0->tv_nsec) / 1000000L);
}

static int run_status(const struct promptcfg *p, struct gitinfo *g)
{
	int want_untracked = p->git_untracked[0] != '\0';
	char *argv[12];
	int pfd[2];
	pid_t pid;
	struct timespec t0;
	char chunk[4096];
	char line[GIT_LINE_MAX];
	size_t ll = 0;
	int timed = 0;
	int bad = 0;
	int early = 0;
	int ws = 0;
	int i = 0;

	argv[i++] = "git";
	argv[i++] = "--no-optional-locks";
	argv[i++] = "-c";
	argv[i++] = "core.fsmonitor=false";
	argv[i++] = "-c";
	argv[i++] = "core.hooksPath=/dev/null";
	argv[i++] = "status";
	argv[i++] = "--porcelain=v2";
	argv[i++] = "--no-renames";
	argv[i++] = want_untracked ? "--untracked-files=normal" : "--untracked-files=no";
	argv[i] = NULL;
	if (pipe2(pfd, O_CLOEXEC) < 0)
		return -1;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	pid = fork();
	if (pid < 0) {
		close(pfd[0]);
		close(pfd[1]);
		return -1;
	}
	if (pid == 0) {
		int nul = open("/dev/null", O_RDWR);

		if (nul < 0)
			_exit(127);
		dup2(nul, 0);
		dup2(pfd[1], 1);
		dup2(nul, 2);
		setenv("GIT_OPTIONAL_LOCKS", "0", 1);
		setenv("GIT_TERMINAL_PROMPT", "0", 1);
		setenv("LC_ALL", "C", 1);
		execvp("git", argv);
		_exit(127);
	}
	close(pfd[1]);
	for (;;) {
		struct pollfd pf;
		long left = p->git_timeout - elapsed_ms(&t0);
		ssize_t r;
		ssize_t k;
		int pr;

		if (left <= 0) {
			timed = 1;
			break;
		}
		pf.fd = pfd[0];
		pf.events = POLLIN;
		pf.revents = 0;
		pr = poll(&pf, 1, (int)left);
		if (pr < 0) {
			if (errno == EINTR)
				continue;
			bad = 1;
			break;
		}
		if (pr == 0) {
			timed = 1;
			break;
		}
		r = read(pfd[0], chunk, sizeof(chunk));
		if (r < 0) {
			if (errno == EINTR)
				continue;
			bad = 1;
			break;
		}
		if (r == 0)
			break;
		for (k = 0; k < r; k++) {
			if (chunk[k] == '\n') {
				classify(g, line, ll);
				ll = 0;
			} else if (ll < sizeof(line)) {
				line[ll++] = chunk[k];
			}
		}
		if (g->staged && g->dirty && (g->untracked || !want_untracked)) {
			early = 1;
			break;
		}
	}
	if (!early && !timed && !bad && ll > 0)
		classify(g, line, ll);
	close(pfd[0]);
	if (timed || bad || early)
		kill(pid, SIGKILL);
	while (waitpid(pid, &ws, 0) < 0 && errno == EINTR)
		;
	if (timed || bad)
		return -1;
	if (early)
		return 0;
	return (WIFEXITED(ws) && WEXITSTATUS(ws) == 0) ? 0 : -1;
}

int git_info(const struct promptcfg *p, struct gitinfo *g)
{
	char gitdir[PATH_MAX + 16];

	memset(g, 0, sizeof(*g));
	if (!p->git)
		return 0;
	if (locate(g, gitdir, sizeof(gitdir)) < 0)
		return 0;
	if (read_head(g, gitdir) < 0) {
		g->root[0] = '\0';
		return 0;
	}
	g->found = 1;
	if (run_status(p, g) == 0) {
		g->status_ok = 1;
	} else {
		g->staged = 0;
		g->dirty = 0;
		g->untracked = 0;
	}
	return 1;
}
