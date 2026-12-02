#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

#define GIT_LINE_MAX 1024
#define GIT_HEAD_MAX 512
#define GIT_SHORT 7

static long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int is_hex(const char *s, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++)
		if (!isxdigit((unsigned char)s[i]))
			return 0;
	return 1;
}

static int read_small(const char *path, char *buf, size_t n)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t r;

	if (fd < 0)
		return -1;
	r = read(fd, buf, n - 1);
	close(fd);
	if (r <= 0)
		return -1;
	buf[r] = '\0';
	return 0;
}

static int head_exists(const char *gitdir)
{
	char path[PATH_MAX];
	struct stat sb;

	if (snprintf(path, sizeof(path), "%s/HEAD", gitdir) >= (int)sizeof(path))
		return 0;
	return stat(path, &sb) == 0 && S_ISREG(sb.st_mode);
}

static int resolve_gitfile(const char *dir, const char *file, char *out, size_t n)
{
	char buf[GIT_HEAD_MAX];
	char *p;
	char *nl;
	int w;

	if (read_small(file, buf, sizeof(buf)) != 0)
		return -1;
	if (strncmp(buf, "gitdir:", 7) != 0)
		return -1;
	p = buf + 7;
	while (*p == ' ' || *p == '\t')
		p++;
	nl = strpbrk(p, "\r\n");
	if (nl)
		*nl = '\0';
	if (!*p)
		return -1;
	if (*p == '/')
		w = snprintf(out, n, "%s", p);
	else
		w = snprintf(out, n, "%s/%s", dir, p);
	if (w < 0 || (size_t)w >= n)
		return -1;
	return head_exists(out) ? 0 : -1;
}

static int find_gitdir(char *out, size_t n, char *root, size_t rn)
{
	char dir[PATH_MAX];
	struct stat start;
	int have_start = 0;

	if (!getcwd(dir, sizeof(dir)))
		return -1;
	if (stat(dir, &start) == 0)
		have_start = 1;
	for (;;) {
		char cand[PATH_MAX];
		struct stat sb;
		char *slash;
		int w;

		w = snprintf(cand, sizeof(cand), "%s/.git", dir);
		if (w > 0 && (size_t)w < sizeof(cand) && lstat(cand, &sb) == 0) {
			if (S_ISDIR(sb.st_mode)) {
				if (head_exists(cand) && strlen(cand) < n) {
					memcpy(out, cand, strlen(cand) + 1);
					if (root)
						snprintf(root, rn, "%s", dir);
					return 0;
				}
			} else if (S_ISREG(sb.st_mode)) {
				if (resolve_gitfile(dir, cand, out, n) == 0) {
					if (root)
						snprintf(root, rn, "%s", dir);
					return 0;
				}
			}
		}
		if (strcmp(dir, "/") == 0 || !dir[0])
			return -1;
		slash = strrchr(dir, '/');
		if (!slash)
			return -1;
		if (slash == dir)
			dir[1] = '\0';
		else
			*slash = '\0';
		if (have_start && stat(dir, &sb) == 0 && sb.st_dev != start.st_dev)
			return -1;
	}
}

static void set_branch(struct gitinfo *g, const char *name, size_t n, int detached)
{
	if (n >= sizeof(g->branch))
		n = sizeof(g->branch) - 1;
	memcpy(g->branch, name, n);
	g->branch[n] = '\0';
	g->detached = detached;
}

static int read_head(const char *gitdir, struct gitinfo *g)
{
	char path[PATH_MAX];
	char buf[GIT_HEAD_MAX];
	char *p;
	char *nl;
	size_t len;

	if (snprintf(path, sizeof(path), "%s/HEAD", gitdir) >= (int)sizeof(path))
		return -1;
	if (read_small(path, buf, sizeof(buf)) != 0)
		return -1;
	nl = strpbrk(buf, "\r\n");
	if (nl)
		*nl = '\0';
	if (strncmp(buf, "ref:", 4) == 0) {
		p = buf + 4;
		while (*p == ' ' || *p == '\t')
			p++;
		if (strncmp(p, "refs/heads/", 11) == 0)
			p += 11;
		if (!*p || strcmp(p, ".invalid") == 0)
			return -1;
		set_branch(g, p, strlen(p), 0);
		return 0;
	}
	len = strlen(buf);
	if ((len == 40 || len == 64) && is_hex(buf, len)) {
		set_branch(g, buf, GIT_SHORT, 1);
		return 0;
	}
	return -1;
}

static void parse_line(const char *line, struct gitinfo *g, int *have_head, char *oid,
		       size_t oidsz)
{
	if (line[0] == '#') {
		if (strncmp(line, "# branch.head ", 14) == 0) {
			const char *v = line + 14;

			if (strcmp(v, "(detached)") == 0) {
				g->detached = 1;
			} else {
				set_branch(g, v, strlen(v), 0);
				*have_head = 1;
			}
		} else if (strncmp(line, "# branch.oid ", 13) == 0) {
			size_t n = strlen(line + 13);

			if (n >= oidsz)
				n = oidsz - 1;
			memcpy(oid, line + 13, n);
			oid[n] = '\0';
		}
		return;
	}
	if ((line[0] == '1' || line[0] == '2') && line[1] == ' ' && line[2] && line[3]) {
		if (line[2] != '.')
			g->staged = 1;
		if (line[3] != '.')
			g->dirty = 1;
	} else if (line[0] == 'u' && line[1] == ' ') {
		g->dirty = 1;
	} else if (line[0] == '?' && line[1] == ' ') {
		g->untracked = 1;
	}
}

static void child_exec(int wfd, int untracked)
{
	int nul;
	const char *argv[12];
	int n = 0;

	setpgid(0, 0);
	signal(SIGINT, SIG_DFL);
	signal(SIGQUIT, SIG_DFL);
	signal(SIGTSTP, SIG_DFL);
	signal(SIGTTIN, SIG_DFL);
	signal(SIGTTOU, SIG_DFL);
	signal(SIGPIPE, SIG_DFL);
	nul = open("/dev/null", O_RDWR);
	if (nul >= 0) {
		dup2(nul, STDIN_FILENO);
		dup2(nul, STDERR_FILENO);
		if (nul > STDERR_FILENO)
			close(nul);
	}
	if (wfd != STDOUT_FILENO) {
		dup2(wfd, STDOUT_FILENO);
		close(wfd);
	}
	setenv("GIT_OPTIONAL_LOCKS", "0", 1);
	setenv("GIT_TERMINAL_PROMPT", "0", 1);
	argv[n++] = "git";
	argv[n++] = "-c";
	argv[n++] = "core.fsmonitor=false";
	argv[n++] = "status";
	argv[n++] = "--porcelain=v2";
	argv[n++] = "--branch";
	argv[n++] = "--no-renames";
	argv[n++] = "--ignore-submodules=dirty";
	argv[n++] = untracked ? "--untracked-files=normal" : "--untracked-files=no";
	argv[n] = NULL;
	execvp("git", (char *const *)argv);
	_exit(127);
}

static void run_status(const struct promptcfg *p, struct gitinfo *g, int want_untracked)
{
	int fds[2];
	pid_t pid;
	char line[GIT_LINE_MAX];
	size_t ll = 0;
	int skip = 0;
	int have_head = 0;
	int eof = 0;
	int early = 0;
	int need_dirty = *p->git_dirty != '\0';
	int need_staged = *p->git_staged != '\0';
	long deadline = now_ms() + p->git_timeout;
	char oid[80];
	int ws;

	oid[0] = '\0';
	if (pipe2(fds, O_CLOEXEC) != 0)
		return;
	pid = fork();
	if (pid < 0) {
		close(fds[0]);
		close(fds[1]);
		return;
	}
	if (pid == 0) {
		close(fds[0]);
		child_exec(fds[1], want_untracked);
	}
	setpgid(pid, pid);
	close(fds[1]);
	while (!eof && !early) {
		char chunk[4096];
		struct pollfd pf;
		long left = deadline - now_ms();
		ssize_t r;
		ssize_t i;
		int pr;

		if (left <= 0)
			break;
		pf.fd = fds[0];
		pf.events = POLLIN;
		pf.revents = 0;
		pr = poll(&pf, 1, (int)left);
		if (pr < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (pr == 0)
			break;
		r = read(fds[0], chunk, sizeof(chunk));
		if (r < 0) {
			if (errno == EINTR || errno == EAGAIN)
				continue;
			break;
		}
		if (r == 0) {
			eof = 1;
			break;
		}
		for (i = 0; i < r; i++) {
			if (chunk[i] != '\n') {
				if (ll + 1 < sizeof(line))
					line[ll++] = chunk[i];
				else
					skip = 1;
				continue;
			}
			line[ll] = '\0';
			if (!skip)
				parse_line(line, g, &have_head, oid, sizeof(oid));
			ll = 0;
			skip = 0;
		}
		if ((!need_dirty || g->dirty) && (!need_staged || g->staged) &&
		    (!want_untracked || g->untracked) && (have_head || g->detached))
			early = 1;
	}
	close(fds[0]);
	if (!eof) {
		kill(-pid, SIGKILL);
		kill(pid, SIGKILL);
	}
	while (waitpid(pid, &ws, 0) < 0 && errno == EINTR)
		;
	if (eof && WIFEXITED(ws) && WEXITSTATUS(ws) == 0)
		g->status_ok = 1;
	else if (early)
		g->status_ok = 1;
	if (g->status_ok && g->detached && oid[0] && strcmp(oid, "(initial)") != 0 &&
	    strlen(oid) >= GIT_SHORT)
		set_branch(g, oid, GIT_SHORT, 1);
}

int git_info(const struct promptcfg *p, struct gitinfo *g)
{
	char gitdir[PATH_MAX];
	struct gitinfo st;
	int want_untracked;
	int need;
	int head_ok;

	memset(g, 0, sizeof(*g));
	if (!p->git)
		return 0;
	if (find_gitdir(gitdir, sizeof(gitdir), g->root, sizeof(g->root)) != 0)
		return 0;
	g->found = 1;
	head_ok = read_head(gitdir, g) == 0;
	want_untracked = *p->git_untracked != '\0';
	need = *p->git_dirty || *p->git_staged || want_untracked;
	if (need || !head_ok) {
		memset(&st, 0, sizeof(st));
		run_status(p, &st, want_untracked);
		if (st.status_ok) {
			if (st.branch[0] || head_ok == 0) {
				memcpy(g->branch, st.branch, sizeof(g->branch));
				g->detached = st.detached;
			}
			g->dirty = st.dirty;
			g->staged = st.staged;
			g->untracked = st.untracked;
			g->status_ok = 1;
		}
	}
	if (!g->branch[0]) {
		g->found = 0;
		return 0;
	}
	return 1;
}
