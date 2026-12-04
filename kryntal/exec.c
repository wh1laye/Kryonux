#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "kryntal.h"

struct assign {
	char *name;
	char *value;
};

struct rredir {
	enum redir_kind kind;
	int fd;
	int dupfd;
	char *path;
};

struct rcmd {
	struct strv argv;
	struct assign *as;
	int nas;
	struct rredir *rd;
	int nrd;
	int bypass;
	int only_builtin;
};

struct saved {
	int fd;
	int backup;
};

struct envsave {
	char *name;
	char *old;
};

static int is_assign_word(const char *raw)
{
	size_t n = name_len(raw);

	return n > 0 && raw[n] == '=';
}

static void rcmd_free(struct rcmd *rc)
{
	int i;

	strv_free(&rc->argv);
	for (i = 0; i < rc->nas; i++) {
		free(rc->as[i].name);
		free(rc->as[i].value);
	}
	for (i = 0; i < rc->nrd; i++)
		free(rc->rd[i].path);
	free(rc->as);
	free(rc->rd);
	memset(rc, 0, sizeof(*rc));
}

static void restore_olds(struct state *st, const struct rcmd *rc, char **olds)
{
	int i;

	for (i = rc->nas - 1; i >= 0; i--) {
		var_restore(st, rc->as[i].name, olds[i]);
		free(olds[i]);
	}
	free(olds);
}

static int rcmd_expand(struct state *st, const struct simple *s, struct rcmd *rc)
{
	int i = 0;
	int declare;
	char **olds = NULL;

	memset(rc, 0, sizeof(*rc));
	rc->as = xmalloc((size_t)(s->nwords + 1) * sizeof(*rc->as));
	rc->rd = xmalloc((size_t)(s->nredirs + 1) * sizeof(*rc->rd));
	olds = xmalloc((size_t)(s->nwords + 1) * sizeof(*olds));
	while (i < s->nwords && is_assign_word(s->words[i])) {
		size_t n = name_len(s->words[i]);
		char *val = expand_assign(st, s->words[i] + n + 1);
		const char *cur;

		if (!val)
			goto fail;
		rc->as[rc->nas].name = xstrndup(s->words[i], n);
		rc->as[rc->nas].value = val;
		cur = var_get(st, rc->as[rc->nas].name);
		olds[rc->nas] = cur ? xstrdup(cur) : NULL;
		var_assign(st, rc->as[rc->nas].name, val);
		rc->nas++;
		i++;
	}
	restore_olds(st, rc, olds);
	olds = NULL;
	declare = i < s->nwords && (strcmp(s->words[i], "export") == 0 ||
				    strcmp(s->words[i], "local") == 0 ||
				    strcmp(s->words[i], "alias") == 0);
	for (; i < s->nwords; i++) {
		if (declare && rc->argv.n > 0 && is_assign_word(s->words[i])) {
			size_t n = name_len(s->words[i]);
			char *val = expand_assign(st, s->words[i] + n + 1);
			char *full;

			if (!val)
				goto fail;
			full = xmalloc(n + strlen(val) + 2);
			memcpy(full, s->words[i], n);
			full[n] = '=';
			strcpy(full + n + 1, val);
			free(val);
			strv_push(&rc->argv, full);
		} else if (expand_fields(st, s->words[i], &rc->argv) < 0) {
			goto fail;
		}
	}
	for (i = 0; i < s->nredirs; i++) {
		const struct redir *r = &s->redirs[i];
		struct rredir *o = &rc->rd[rc->nrd];

		o->kind = r->kind;
		o->fd = r->fd;
		o->dupfd = r->dupfd;
		o->path = NULL;
		if (r->kind != R_DUP) {
			struct strv tmp = { NULL, 0, 0 };

			if (expand_fields(st, r->target, &tmp) < 0) {
				strv_free(&tmp);
				goto fail;
			}
			if (tmp.n != 1) {
				say(stderr, M_ERR_AMBIG, r->target);
				strv_free(&tmp);
				goto fail;
			}
			o->path = tmp.v[0];
			tmp.v[0] = xstrdup("");
			strv_free(&tmp);
		}
		rc->nrd++;
	}
	while (rc->argv.n >= 2 && (strcmp(rc->argv.v[0], "command") == 0 ||
				   strcmp(rc->argv.v[0], "builtin") == 0)) {
		if (strcmp(rc->argv.v[0], "builtin") == 0)
			rc->only_builtin = 1;
		rc->bypass = 1;
		free(rc->argv.v[0]);
		memmove(rc->argv.v, rc->argv.v + 1, (size_t)rc->argv.n * sizeof(*rc->argv.v));
		rc->argv.n--;
		if (rc->only_builtin)
			break;
	}
	return 0;

fail:
	if (olds)
		restore_olds(st, rc, olds);
	rcmd_free(rc);
	return -1;
}

static int resolve_cmd(struct state *st, const struct rcmd *rc, builtin_fn *fn,
		       const struct func **ff)
{
	*fn = NULL;
	*ff = NULL;
	if (rc->argv.n == 0)
		return 0;
	if (!rc->bypass)
		*ff = func_find(st, rc->argv.v[0]);
	if (!*ff)
		*fn = builtin_find(rc->argv.v[0], rc->argv.n);
	if (rc->only_builtin && !*fn) {
		say(stderr, M_ERR_NOT_BUILTIN, rc->argv.v[0]);
		return -1;
	}
	return 0;
}

static int save_fd(struct saved *sv, int *n, int fd)
{
	int j;
	int b;

	for (j = 0; j < *n; j++) {
		if (sv[j].fd == fd)
			return 0;
	}
	b = fcntl(fd, F_DUPFD_CLOEXEC, FD_SAVE_BASE);
	if (b < 0 && errno != EBADF)
		return -1;
	sv[*n].fd = fd;
	sv[*n].backup = b;
	(*n)++;
	return 0;
}

static void restore_fds(struct saved *sv, int n)
{
	int j;

	for (j = n - 1; j >= 0; j--) {
		if (sv[j].backup >= 0) {
			dup2(sv[j].backup, sv[j].fd);
			close(sv[j].backup);
		} else {
			close(sv[j].fd);
		}
	}
}

static int apply_redirs(struct state *st, const struct rcmd *rc, struct saved *sv, int *nsv)
{
	int i;

	for (i = 0; i < rc->nrd; i++) {
		const struct rredir *r = &rc->rd[i];
		int fd;
		int flags;
		char num[16];

		if (r->kind == R_DUP) {
			if (fcntl(r->dupfd, F_GETFD) < 0) {
				snprintf(num, sizeof(num), "%d", r->dupfd);
				say(stderr, M_ERR_BADFD, num);
				return -1;
			}
			if (r->dupfd == r->fd)
				continue;
			if (sv && save_fd(sv, nsv, r->fd) < 0) {
				err_with(M_ERR_REDIR, "fd", errno);
				return -1;
			}
			if (dup2(r->dupfd, r->fd) < 0) {
				err_with(M_ERR_REDIR, "fd", errno);
				return -1;
			}
			continue;
		}
		flags = r->kind == R_IN ? O_RDONLY :
			O_WRONLY | O_CREAT | (r->kind == R_APPEND ? O_APPEND : O_TRUNC);
		if (sv && save_fd(sv, nsv, r->fd) < 0) {
			err_with(M_ERR_REDIR, r->path, errno);
			return -1;
		}
		fd = open(r->path, flags, 0666);
		if (fd < 0) {
			int e = errno;

			err_with(M_ERR_REDIR, r->path, e);
			recovery_path_fail(st, r->path, e, r->kind == R_IN ? PU_READ : PU_WRITE);
			return -1;
		}
		if (fd == r->fd)
			continue;
		if (dup2(fd, r->fd) < 0) {
			err_with(M_ERR_REDIR, r->path, errno);
			close(fd);
			return -1;
		}
		close(fd);
	}
	return 0;
}

static void reset_signals(void)
{
	signal(SIGINT, SIG_DFL);
	signal(SIGQUIT, SIG_DFL);
	signal(SIGTSTP, SIG_DFL);
	signal(SIGTTIN, SIG_DFL);
	signal(SIGTTOU, SIG_DFL);
}

static void apply_env(const struct rcmd *rc)
{
	int i;

	for (i = 0; i < rc->nas; i++) {
		if (setenv(rc->as[i].name, rc->as[i].value, 1) != 0)
			die_nomem();
	}
}

static void child_exec(struct state *st, struct rcmd *rc, int rep_w, int err_w) __attribute__((noreturn));

static void child_exec(struct state *st, struct rcmd *rc, int rep_w, int err_w)
{
	builtin_fn fn;
	const struct func *ff;
	int code;
	int e;

	reset_signals();
	if (rep_w >= 0) {
		st->report_on = 1;
		st->report_fd = rep_w;
	}
	if (err_w >= 0 && err_w != STDERR_FILENO) {
		dup2(err_w, STDERR_FILENO);
		close(err_w);
	}
	if (apply_redirs(st, rc, NULL, NULL) < 0)
		_exit(1);
	if (rc->argv.n == 0)
		_exit(0);
	apply_env(rc);
	if (resolve_cmd(st, rc, &fn, &ff) < 0)
		_exit(1);
	if (ff) {
		code = func_call(st, ff, rc->argv.n, rc->argv.v);
		fflush(NULL);
		_exit(code & 0xff);
	}
	if (fn) {
		code = fn(st, rc->argv.n, rc->argv.v);
		fflush(NULL);
		_exit(code & 0xff);
	}
	execvp(rc->argv.v[0], rc->argv.v);
	e = errno;
	if (e == ENOENT || e == ENOTDIR)
		say(stderr, M_ERR_NOT_FOUND, rc->argv.v[0]);
	else
		err_with(M_ERR_EXEC, rc->argv.v[0], e);
	recovery_exec_fail(st, rc->argv.v[0], e);
	_exit(e == ENOENT || e == ENOTDIR ? 127 : 126);
}

static int decode_status(int ws, int *interrupted);

static int wait_pid(pid_t pid, int *interrupted)
{
	int ws;

	while (waitpid(pid, &ws, 0) < 0) {
		if (errno != EINTR)
			return 1;
	}
	return decode_status(ws, interrupted);
}

static void forward_err(const char *buf, size_t n)
{
	size_t off = 0;

	while (off < n) {
		ssize_t w = write(STDERR_FILENO, buf + off, n - off);

		if (w < 0) {
			if (errno == EINTR)
				continue;
			return;
		}
		off += (size_t)w;
	}
}

static int wait_tee(struct state *st, pid_t pid, int fd, int *interrupted)
{
	char buf[4096];
	int ws = 0;
	int exited = 0;

	for (;;) {
		struct pollfd pf;
		int r;

		pf.fd = fd;
		pf.events = POLLIN;
		pf.revents = 0;
		r = poll(&pf, 1, exited ? 0 : 100);
		if (r > 0) {
			ssize_t n = read(fd, buf, sizeof(buf));

			if (n > 0) {
				forward_err(buf, (size_t)n);
				recovery_tail_add(st, buf, (size_t)n);
				continue;
			}
			if (n < 0 && (errno == EINTR || errno == EAGAIN))
				continue;
			break;
		}
		if (r < 0 && errno != EINTR)
			break;
		if (exited)
			break;
		if (r == 0 || r < 0) {
			pid_t w = waitpid(pid, &ws, WNOHANG);

			if (w == pid) {
				exited = 1;
			} else if (w < 0 && errno != EINTR) {
				close(fd);
				return 1;
			}
		}
	}
	close(fd);
	while (!exited) {
		if (waitpid(pid, &ws, 0) >= 0)
			break;
		if (errno != EINTR)
			return 1;
	}
	return decode_status(ws, interrupted);
}

static int decode_status(int ws, int *interrupted)
{
	if (WIFEXITED(ws))
		return WEXITSTATUS(ws);
	if (WIFSIGNALED(ws)) {
		if (WTERMSIG(ws) == SIGINT)
			*interrupted = 1;
		return 128 + WTERMSIG(ws);
	}
	return 1;
}

static int run_single(struct state *st, struct rcmd *rc, int *interrupted)
{
	builtin_fn fn = NULL;
	const struct func *ff = NULL;
	struct saved *sv;
	int nsv = 0;
	int code;
	pid_t pid;

	fflush(NULL);
	if (resolve_cmd(st, rc, &fn, &ff) < 0)
		return 1;
	if (rc->argv.n == 0 || fn || ff) {
		struct envsave *es = NULL;
		int i;

		sv = xmalloc((size_t)(rc->nrd + 1) * sizeof(*sv));
		if (apply_redirs(st, rc, sv, &nsv) < 0) {
			restore_fds(sv, nsv);
			free(sv);
			return 1;
		}
		if (rc->argv.n == 0) {
			for (i = 0; i < rc->nas; i++)
				var_assign(st, rc->as[i].name, rc->as[i].value);
			restore_fds(sv, nsv);
			free(sv);
			return 0;
		}
		es = xmalloc((size_t)(rc->nas + 1) * sizeof(*es));
		for (i = 0; i < rc->nas; i++) {
			const char *old = getenv(rc->as[i].name);

			es[i].name = rc->as[i].name;
			es[i].old = old ? xstrdup(old) : NULL;
		}
		apply_env(rc);
		if (ff)
			code = func_call(st, ff, rc->argv.n, rc->argv.v);
		else
			code = fn(st, rc->argv.n, rc->argv.v);
		fflush(NULL);
		for (i = 0; i < rc->nas; i++) {
			if (es[i].old)
				setenv(es[i].name, es[i].old, 1);
			else
				unsetenv(es[i].name);
			free(es[i].old);
		}
		free(es);
		restore_fds(sv, nsv);
		free(sv);
		return code;
	}
	{
		int rep[2] = { -1, -1 };
		int tl[2] = { -1, -1 };
		int status;

		if (recovery_report_open(st, rep) != 0)
			rep[0] = rep[1] = -1;
		if (rep[0] >= 0 && recovery_wants_tail(st, rc->argv.v, rc->argv.n) &&
		    pipe(tl) == 0) {
			if (fcntl(tl[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(tl[1], F_SETFD, FD_CLOEXEC) != 0) {
				close(tl[0]);
				close(tl[1]);
				tl[0] = tl[1] = -1;
			}
		} else {
			tl[0] = tl[1] = -1;
		}
		pid = fork();
		if (pid < 0) {
			say(stderr, M_ERR_FORK, strerror(errno));
			if (rep[0] >= 0) {
				close(rep[0]);
				close(rep[1]);
			}
			if (tl[0] >= 0) {
				close(tl[0]);
				close(tl[1]);
			}
			return 1;
		}
		if (pid == 0) {
			if (rep[0] >= 0)
				close(rep[0]);
			if (tl[0] >= 0)
				close(tl[0]);
			child_exec(st, rc, rep[1], tl[1]);
		}
		if (rep[1] >= 0)
			close(rep[1]);
		if (tl[1] >= 0)
			close(tl[1]);
		status = tl[0] >= 0 ? wait_tee(st, pid, tl[0], interrupted) : wait_pid(pid, interrupted);
		recovery_report_collect(st, rep[0]);
		return status;
	}
}

static int run_multi(struct state *st, struct rcmd *rcs, int n, int *interrupted)
{
	pid_t *pids = xmalloc((size_t)n * sizeof(*pids));
	int *reps = xmalloc((size_t)n * sizeof(*reps));
	int started = 0;
	int prev = -1;
	int failed = 0;
	int status = 1;
	int i;

	fflush(NULL);
	for (i = 0; i < n; i++) {
		int p[2] = { -1, -1 };
		int rp[2] = { -1, -1 };
		pid_t pid;

		if (i < n - 1 && pipe(p) < 0) {
			say(stderr, M_ERR_PIPE, strerror(errno));
			failed = 1;
			break;
		}
		if (recovery_report_open(st, rp) != 0)
			rp[0] = rp[1] = -1;
		pid = fork();
		if (pid < 0) {
			say(stderr, M_ERR_FORK, strerror(errno));
			if (p[0] >= 0)
				close(p[0]);
			if (p[1] >= 0)
				close(p[1]);
			if (rp[0] >= 0)
				close(rp[0]);
			if (rp[1] >= 0)
				close(rp[1]);
			failed = 1;
			break;
		}
		if (pid == 0) {
			if (rp[0] >= 0)
				close(rp[0]);
			if (prev >= 0 && prev != 0) {
				dup2(prev, 0);
				close(prev);
			}
			if (p[0] >= 0 && p[0] != 0)
				close(p[0]);
			if (p[1] >= 0 && p[1] != 1) {
				dup2(p[1], 1);
				close(p[1]);
			}
			child_exec(st, &rcs[i], rp[1], -1);
		}
		if (rp[1] >= 0)
			close(rp[1]);
		if (prev >= 0)
			close(prev);
		if (p[1] >= 0)
			close(p[1]);
		prev = p[0];
		reps[started] = rp[0];
		pids[started++] = pid;
	}
	if (prev >= 0)
		close(prev);
	for (i = 0; i < started; i++) {
		int code = wait_pid(pids[i], interrupted);

		if (i == started - 1)
			status = code;
	}
	for (i = 0; i < started; i++)
		recovery_report_collect(st, reps[i]);
	free(pids);
	free(reps);
	return failed ? 1 : status;
}

static int run_pipeline(struct state *st, const struct pipeline *pl, int *interrupted)
{
	struct rcmd *rcs = xmalloc((size_t)pl->ncmds * sizeof(*rcs));
	int done = 0;
	int status;
	int i;

	st->runs++;
	recovery_tail_reset(st);
	for (i = 0; i < pl->ncmds; i++) {
		if (rcmd_expand(st, &pl->cmds[i], &rcs[i]) < 0) {
			status = 1;
			goto out;
		}
		done++;
	}
	if (pl->ncmds == 1)
		status = run_single(st, &rcs[0], interrupted);
	else
		status = run_multi(st, rcs, pl->ncmds, interrupted);
	if (status != 0) {
		const struct rcmd *last = &rcs[pl->ncmds - 1];

		if (last->argv.n > 0)
			recovery_record(st, last->argv.n, last->argv.v, status,
					!last->bypass && func_find(st, last->argv.v[0]) != NULL);
	}
	if (*interrupted) {
		fputc('\n', stdout);
		fflush(stdout);
	}
out:
	for (i = 0; i < done; i++)
		rcmd_free(&rcs[i]);
	free(rcs);
	return status;
}

int run_list(struct state *st, const struct list *l)
{
	int i;

	for (i = 0; i < l->n; i++) {
		const struct item *it = &l->items[i];
		int interrupted = 0;

		if (i > 0) {
			if (it->conn == CONN_AND && st->status != 0)
				continue;
			if (it->conn == CONN_OR && st->status == 0)
				continue;
		}
		st->status = run_pipeline(st, &it->pl, &interrupted);
		fflush(NULL);
		if (st->quit || st->returning || interrupted)
			break;
	}
	return st->status;
}
