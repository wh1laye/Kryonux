#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#define DIST_LEN 64
#define SUGG_MAX 3

struct cand {
	char name[NAME_LIMIT + 1];
	int score;
};

struct cands {
	struct cand v[SUGG_MAX];
	int n;
};

enum btool {
	B_NONE, B_MAKE, B_NINJA, B_CMAKE, B_CC, B_RUSTC, B_CARGO, B_GO,
	B_NPM, B_MVN, B_GRADLE, B_CONFIGURE
};

static int active(const struct state *st)
{
	return st->interactive && st->cfg.recovery;
}

static int lc(int c)
{
	return tolower((unsigned char)c);
}

static const char *base_of(const char *p)
{
	const char *s = strrchr(p, '/');

	return s ? s + 1 : p;
}

static void emit(enum msg id, const char *a, const char *b)
{
	char *s = msg_fmt(id, a, b);
	const char *term = getenv("TERM");
	const char *nc = getenv("NO_COLOR");
	int dim = isatty(STDERR_FILENO) && !(nc && *nc) && !(term && strcmp(term, "dumb") == 0);

	fprintf(stderr, "%s%s%s\n", dim ? "\033[2m" : "", s, dim ? "\033[0m" : "");
	free(s);
}

static char *shq(const char *s)
{
	size_t n = strlen(s);
	size_t i;
	int plain = n > 0;
	char *out;
	char *w;

	for (i = 0; i < n && plain; i++) {
		unsigned char c = (unsigned char)s[i];

		if (!isalnum(c) && !strchr("_./@%+=:,-", c))
			plain = 0;
	}
	if (plain)
		return xstrdup(s);
	out = xmalloc(n * 4 + 3);
	w = out;
	*w++ = '\'';
	for (i = 0; i < n; i++) {
		if (s[i] == '\'') {
			memcpy(w, "'\\''", 4);
			w += 4;
		} else {
			*w++ = s[i];
		}
	}
	*w++ = '\'';
	*w = '\0';
	return out;
}

static void emit_q(enum msg id, const char *name)
{
	char *q = shq(name);

	emit(id, name, q);
	free(q);
}

int edit_distance(const char *a, const char *b)
{
	size_t la = strlen(a);
	size_t lb = strlen(b);
	int row[3][DIST_LEN + 1];
	int *p2 = row[0];
	int *p1 = row[1];
	int *cur = row[2];
	int *t;
	size_t i;
	size_t j;

	if (la > DIST_LEN || lb > DIST_LEN)
		return INT_MAX;
	for (j = 0; j <= lb; j++)
		p1[j] = (int)j;
	for (i = 1; i <= la; i++) {
		cur[0] = (int)i;
		for (j = 1; j <= lb; j++) {
			int cost = lc(a[i - 1]) == lc(b[j - 1]) ? 0 : 1;
			int v = p1[j] + 1;

			if (cur[j - 1] + 1 < v)
				v = cur[j - 1] + 1;
			if (p1[j - 1] + cost < v)
				v = p1[j - 1] + cost;
			if (i > 1 && j > 1 && lc(a[i - 1]) == lc(b[j - 2]) &&
			    lc(a[i - 2]) == lc(b[j - 1]) && p2[j - 2] + 1 < v)
				v = p2[j - 2] + 1;
			cur[j] = v;
		}
		t = p2;
		p2 = p1;
		p1 = cur;
		cur = t;
	}
	return p1[lb];
}

static int limit_for(size_t len)
{
	if (len <= 4)
		return 1;
	if (len <= 8)
		return 2;
	return 3;
}

static int same_letters(const char *a, const char *b)
{
	int cnt[256];
	size_t i;

	if (strlen(a) != strlen(b))
		return 0;
	memset(cnt, 0, sizeof(cnt));
	for (i = 0; a[i]; i++) {
		cnt[lc(a[i])]++;
		cnt[lc(b[i])]--;
	}
	for (i = 0; i < 256; i++) {
		if (cnt[i])
			return 0;
	}
	return 1;
}

static int cand_score(const char *name, const char *typed)
{
	size_t ln = strlen(name);
	size_t lt = strlen(typed);
	int lim = limit_for(lt);
	int d;
	int ana;

	if (ln == 0 || ln > NAME_LIMIT || strcmp(name, typed) == 0)
		return -1;
	if ((ln > lt ? ln - lt : lt - ln) > (size_t)lim)
		return -1;
	d = edit_distance(typed, name);
	if (d > lim)
		return -1;
	ana = same_letters(typed, name);
	if (lt <= 2 && d > 0 && !ana)
		return -1;
	return d * 4 + (lc(typed[0]) != lc(name[0]) ? 2 : 0) + (ana ? 0 : 3);
}

static void cands_insert(struct cands *cs, const char *name, int score)
{
	int pos;
	int i;

	for (i = 0; i < cs->n; i++) {
		if (strcmp(cs->v[i].name, name) == 0)
			return;
	}
	for (pos = 0; pos < cs->n; pos++) {
		if (score < cs->v[pos].score ||
		    (score == cs->v[pos].score && strcmp(name, cs->v[pos].name) < 0))
			break;
	}
	if (pos >= SUGG_MAX)
		return;
	if (cs->n < SUGG_MAX)
		cs->n++;
	for (i = cs->n - 1; i > pos; i--)
		cs->v[i] = cs->v[i - 1];
	snprintf(cs->v[pos].name, sizeof(cs->v[pos].name), "%s", name);
	cs->v[pos].score = score;
}

static void cands_try(struct cands *cs, const char *name, const char *typed)
{
	int sc = cand_score(name, typed);

	if (sc >= 0)
		cands_insert(cs, name, sc);
}

static int is_dir_at(DIR *d, const char *name)
{
	struct stat sb;

	return fstatat(dirfd(d), name, &sb, 0) == 0 && S_ISDIR(sb.st_mode);
}

static int is_exec_at(DIR *d, const char *name)
{
	struct stat sb;

	return fstatat(dirfd(d), name, &sb, 0) == 0 && S_ISREG(sb.st_mode) &&
	       faccessat(dirfd(d), name, X_OK, 0) == 0;
}

static void path_dirs_scan(const char *typed, struct cands *cs)
{
	const char *path = getenv("PATH");
	char *copy;
	char *save = NULL;
	char *dir;

	if (!path || !*path)
		path = "/usr/bin:/bin";
	copy = xstrdup(path);
	for (dir = strtok_r(copy, ":", &save); dir; dir = strtok_r(NULL, ":", &save)) {
		DIR *d = opendir(dir);
		struct dirent *e;

		if (!d)
			continue;
		while ((e = readdir(d)) != NULL) {
			int sc;

			if (e->d_name[0] == '.')
				continue;
			sc = cand_score(e->d_name, typed);
			if (sc < 0)
				continue;
			if (is_exec_at(d, e->d_name))
				cands_insert(cs, e->d_name, sc);
		}
		closedir(d);
	}
	free(copy);
}

int path_find_exec(const char *name, char *out, size_t n)
{
	const char *path = getenv("PATH");
	char *copy;
	char *save = NULL;
	char *dir;
	int found = 0;

	if (!name || !*name || strchr(name, '/'))
		return 0;
	if (!path || !*path)
		path = "/usr/bin:/bin";
	copy = xstrdup(path);
	for (dir = strtok_r(copy, ":", &save); dir && !found; dir = strtok_r(NULL, ":", &save)) {
		char full[PATH_MAX];
		struct stat sb;

		if (snprintf(full, sizeof(full), "%s/%s", dir, name) >= (int)sizeof(full))
			continue;
		if (stat(full, &sb) == 0 && S_ISREG(sb.st_mode) && access(full, X_OK) == 0) {
			if (out)
				snprintf(out, n, "%s", full);
			found = 1;
		}
	}
	free(copy);
	return found;
}

static int path_find_plain(const char *name, char *out, size_t n)
{
	const char *path = getenv("PATH");
	char *copy;
	char *save = NULL;
	char *dir;
	int found = 0;

	if (!path || !*path)
		path = "/usr/bin:/bin";
	copy = xstrdup(path);
	for (dir = strtok_r(copy, ":", &save); dir && !found; dir = strtok_r(NULL, ":", &save)) {
		char full[PATH_MAX];
		struct stat sb;

		if (snprintf(full, sizeof(full), "%s/%s", dir, name) >= (int)sizeof(full))
			continue;
		if (stat(full, &sb) == 0 && !S_ISDIR(sb.st_mode)) {
			snprintf(out, n, "%s", full);
			found = 1;
		}
	}
	free(copy);
	return found;
}

static void gather_cmds(struct state *st, const char *typed, struct cands *cs)
{
	size_t i;
	int k;

	for (i = 0; i < builtin_count(); i++)
		cands_try(cs, builtin_name(i), typed);
	for (k = 0; k < st->naliases; k++)
		cands_try(cs, st->aliases[k].name, typed);
	for (k = 0; k < st->nfuncs; k++)
		cands_try(cs, st->funcs[k].name, typed);
	path_dirs_scan(typed, cs);
}

static char *join_cands(const struct cands *cs)
{
	size_t n = 1;
	char *out;
	int i;

	for (i = 0; i < cs->n; i++)
		n += strlen(cs->v[i].name) + 4;
	out = xmalloc(n);
	out[0] = '\0';
	for (i = 0; i < cs->n; i++) {
		if (i)
			strcat(out, ", ");
		strcat(out, cs->v[i].name);
	}
	return out;
}

static int nearest_in_dir(const char *dir, const char *name, int want_dir, char *out, size_t n)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	struct cands cs;
	size_t nl = strlen(name);
	char pref[NAME_LIMIT + 1];
	int npref = 0;
	int found = 0;
	int i;

	if (!d)
		return 0;
	memset(&cs, 0, sizeof(cs));
	pref[0] = '\0';
	while ((e = readdir(d)) != NULL) {
		int sc;

		if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
			continue;
		if (e->d_name[0] == '.' && name[0] != '.')
			continue;
		if (nl >= 2 && strlen(e->d_name) > nl && strlen(e->d_name) <= NAME_LIMIT &&
		    strncasecmp(e->d_name, name, nl) == 0 &&
		    (!want_dir || is_dir_at(d, e->d_name))) {
			npref++;
			snprintf(pref, sizeof(pref), "%s", e->d_name);
		}
		sc = cand_score(e->d_name, name);
		if (sc < 0)
			continue;
		if (want_dir && !is_dir_at(d, e->d_name))
			continue;
		cands_insert(&cs, e->d_name, sc);
	}
	closedir(d);
	for (i = 0; i < cs.n && !found; i++) {
		snprintf(out, n, "%s", cs.v[i].name);
		found = 1;
	}
	if (!found && npref == 1) {
		snprintf(out, n, "%s", pref);
		found = 1;
	}
	return found;
}

static int suggest_path(const char *path, int want_dir_last, char *out, size_t n)
{
	char cur[PATH_MAX];
	size_t cl = 0;
	const char *p = path;

	cur[0] = '\0';
	if (*p == '/') {
		cur[0] = '/';
		cur[1] = '\0';
		cl = 1;
		while (*p == '/')
			p++;
	}
	while (*p) {
		const char *e = p;
		const char *after;
		char comp[PATH_MAX];
		char test[PATH_MAX];
		struct stat sb;
		size_t len;

		while (*e && *e != '/')
			e++;
		len = (size_t)(e - p);
		if (len == 0 || len >= sizeof(comp))
			return 0;
		memcpy(comp, p, len);
		comp[len] = '\0';
		if (snprintf(test, sizeof(test), "%s%s", cur, comp) >= (int)sizeof(test))
			return 0;
		after = e;
		while (*after == '/')
			after++;
		if (lstat(test, &sb) == 0) {
			if (cl + len + 2 >= sizeof(cur))
				return 0;
			memcpy(cur + cl, comp, len);
			cl += len;
			if (*after) {
				cur[cl++] = '/';
			}
			cur[cl] = '\0';
			p = after;
			continue;
		}
		{
			char best[NAME_LIMIT + 1];
			int want_dir = *after != '\0' || want_dir_last;

			if (!nearest_in_dir(cl ? cur : ".", comp, want_dir, best, sizeof(best)))
				return 0;
			if (snprintf(out, n, "%s%s%s", cur, best, e) >= (int)n)
				return 0;
			return 1;
		}
	}
	return 0;
}

static char *dir_of(const char *path)
{
	char *c = xstrdup(path);
	size_t n = strlen(c);
	char *s;

	while (n > 1 && c[n - 1] == '/')
		c[--n] = '\0';
	s = strrchr(c, '/');
	if (!s) {
		free(c);
		return xstrdup(".");
	}
	if (s == c) {
		c[1] = '\0';
		return c;
	}
	*s = '\0';
	return c;
}

static void hint_missing(const char *path, enum path_use use)
{
	char sug[PATH_MAX];

	if (suggest_path(path, use == PU_CD, sug, sizeof(sug))) {
		emit(M_REC_PATH_DID, path, sug);
		return;
	}
	if (use == PU_CD) {
		emit_q(M_REC_PATH_CREATE, path);
		return;
	}
	if (use == PU_WRITE) {
		char *dir = dir_of(path);
		struct stat sb;

		if (stat(dir, &sb) != 0) {
			char *q = shq(dir);

			emit(M_REC_PATH_CREATE, dir, q);
			free(q);
		} else {
			emit(M_REC_PATH_MISSING, path, NULL);
		}
		free(dir);
		return;
	}
	emit(M_REC_PATH_MISSING, path, NULL);
}

static void path_fail_hint(struct state *st, const char *path, int err, enum path_use use)
{
	struct stat sb;

	if (!active(st) || !path || !*path)
		return;
	switch (err) {
	case ENOENT:
		hint_missing(path, use);
		break;
	case ENOTDIR:
		if (use == PU_CD && stat(path, &sb) == 0 && !S_ISDIR(sb.st_mode)) {
			char *dir = dir_of(path);

			if (strcmp(dir, ".") == 0) {
				emit_q(M_REC_PATH_ISFILE, path);
			} else {
				char *q = shq(dir);

				emit(M_REC_PATH_FILE_CD, path, q);
				free(q);
			}
			free(dir);
		} else {
			emit(M_REC_PATH_NOTDIR, path, NULL);
		}
		break;
	case EACCES:
	case EPERM:
		if (use == PU_WRITE)
			emit(M_REC_WRITE_DENIED, path, NULL);
		else if (use == PU_READ)
			emit_q(M_REC_READ_DENIED, path);
		else
			emit_q(M_REC_PATH_DENIED, path);
		break;
	case EISDIR:
		emit(M_REC_IS_DIR_W, path, path);
		break;
	case EROFS:
		emit(M_REC_ROFS, path, NULL);
		break;
	case ELOOP:
		emit(M_REC_LOOP, path, NULL);
		break;
	case ENAMETOOLONG:
		emit(M_REC_NAMELONG, path, NULL);
		break;
	default:
		break;
	}
}

static int known_cmd(struct state *st, const char *name)
{
	return syn_cmd_kind(st, name) != CK_BAD;
}

static int hint_split(struct state *st, const char *cmd)
{
	size_t len = strlen(cmd);
	size_t i;

	for (i = 2; i + 1 < len; i++) {
		char head[NAME_LIMIT + 1];
		char rest = cmd[i];
		char *sug;

		if (rest != '.' && rest != '/' && rest != '-' && rest != '~')
			continue;
		if (i > NAME_LIMIT)
			return 0;
		memcpy(head, cmd, i);
		head[i] = '\0';
		if (!known_cmd(st, head))
			continue;
		sug = xmalloc(len + 2);
		snprintf(sug, len + 2, "%s %s", head, cmd + i);
		emit(M_REC_SPLIT, sug, NULL);
		free(sug);
		return 1;
	}
	return 0;
}

static void hint_not_found(struct state *st, const char *cmd)
{
	struct stat sb;
	struct cands cs;

	if (strchr(cmd, '/')) {
		if (stat(cmd, &sb) == 0)
			emit(M_REC_NO_INTERP, cmd, NULL);
		else
			hint_missing(cmd, PU_READ);
		return;
	}
	if (stat(cmd, &sb) == 0) {
		if (S_ISDIR(sb.st_mode))
			emit_q(M_REC_IS_DIR_CD, cmd);
		else if ((sb.st_mode & 0111) && access(cmd, X_OK) == 0)
			emit(M_REC_USE_DOT, cmd, cmd);
		else
			emit_q(M_REC_DOT_CHMOD, cmd);
		return;
	}
	if (path_find_exec(cmd, NULL, 0)) {
		emit(M_REC_NO_INTERP, cmd, NULL);
		return;
	}
	if (hint_split(st, cmd))
		return;
	memset(&cs, 0, sizeof(cs));
	gather_cmds(st, cmd, &cs);
	if (cs.n == 1) {
		emit(M_REC_DID_YOU, cs.v[0].name, NULL);
	} else if (cs.n > 1) {
		char *list = join_cands(&cs);

		emit(M_REC_DID_ANY, list, NULL);
		free(list);
	} else {
		emit(M_REC_INSTALL, cmd, cmd);
	}
}

static void hint_denied(struct state *st, const char *cmd)
{
	char full[PATH_MAX];
	struct stat sb;

	if (strchr(cmd, '/')) {
		snprintf(full, sizeof(full), "%s", cmd);
	} else if (!path_find_plain(cmd, full, sizeof(full))) {
		hint_not_found(st, cmd);
		return;
	}
	if (stat(full, &sb) == 0) {
		if (S_ISDIR(sb.st_mode)) {
			emit_q(M_REC_IS_DIR_CD, full);
			return;
		}
		if (S_ISREG(sb.st_mode) && !(sb.st_mode & 0111)) {
			emit_q(M_REC_NOT_EXEC, full);
			return;
		}
		if (S_ISREG(sb.st_mode) && access(full, X_OK) == 0) {
			emit_q(M_REC_NOEXEC_FS, full);
			return;
		}
	}
	emit_q(M_REC_DENIED_GEN, full);
}

static void exec_fail_hint(struct state *st, const char *cmd, int err)
{
	if (!active(st) || !cmd || !*cmd)
		return;
	switch (err) {
	case ENOENT:
	case ENOTDIR:
		hint_not_found(st, cmd);
		break;
	case EACCES:
		hint_denied(st, cmd);
		break;
	case ENOEXEC:
		emit(M_REC_NOEXEC_FMT, cmd, NULL);
		break;
	case ETXTBSY:
		emit(M_REC_TXTBSY, cmd, NULL);
		break;
	case E2BIG:
		emit(M_REC_E2BIG, cmd, NULL);
		break;
	default:
		break;
	}
}

static void report_send(const struct state *st, const struct childrep *r)
{
	const char *p = (const char *)r;
	size_t left = sizeof(*r);

	while (left > 0) {
		ssize_t n = write(st->report_fd, p, left);

		if (n < 0) {
			if (errno == EINTR)
				continue;
			return;
		}
		p += n;
		left -= (size_t)n;
	}
}

void recovery_exec_fail(struct state *st, const char *cmd, int err)
{
	if (!active(st) || !cmd || !*cmd)
		return;
	if (st->report_on) {
		struct childrep r;

		memset(&r, 0, sizeof(r));
		r.kind = FK_EXEC;
		r.err = err;
		r.code = err == ENOENT || err == ENOTDIR ? 127 : 126;
		snprintf(r.path, sizeof(r.path), "%s", cmd);
		report_send(st, &r);
		return;
	}
	st->fail_kind = FK_EXEC;
	st->fail_err = err;
	exec_fail_hint(st, cmd, err);
}

void recovery_path_fail(struct state *st, const char *path, int err, enum path_use use)
{
	if (!active(st) || !path || !*path)
		return;
	if (st->report_on) {
		struct childrep r;

		memset(&r, 0, sizeof(r));
		r.kind = FK_PATH;
		r.err = err;
		r.code = 1;
		r.use = (int)use;
		snprintf(r.path, sizeof(r.path), "%s", path);
		report_send(st, &r);
		return;
	}
	st->fail_kind = FK_PATH;
	st->fail_err = err;
	path_fail_hint(st, path, err, use);
}

int recovery_report_open(const struct state *st, int fds[2])
{
	if (!active(st))
		return -1;
	if (pipe(fds) != 0)
		return -1;
	if (fcntl(fds[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(fds[1], F_SETFD, FD_CLOEXEC) != 0) {
		close(fds[0]);
		close(fds[1]);
		return -1;
	}
	return 0;
}

void recovery_report_collect(struct state *st, int fd)
{
	struct childrep r;
	char *p = (char *)&r;
	size_t got = 0;

	if (fd < 0)
		return;
	while (got < sizeof(r)) {
		ssize_t n = read(fd, p + got, sizeof(r) - got);

		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			break;
		got += (size_t)n;
	}
	close(fd);
	if (got != sizeof(r))
		return;
	r.path[sizeof(r.path) - 1] = '\0';
	if (r.kind == FK_EXEC)
		recovery_exec_fail(st, r.path, r.err);
	else if (r.kind == FK_PATH && (r.use == PU_CD || r.use == PU_WRITE || r.use == PU_READ))
		recovery_path_fail(st, r.path, r.err, (enum path_use)r.use);
}

#define TAIL_MAX 16384

void recovery_tail_reset(struct state *st)
{
	free(st->tail);
	st->tail = NULL;
	st->tail_len = 0;
}

void recovery_tail_add(struct state *st, const char *buf, size_t n)
{
	size_t i = 0;

	if (!st->tail) {
		st->tail = xmalloc(TAIL_MAX + 1);
		st->tail_len = 0;
	}
	while (i < n) {
		unsigned char c = (unsigned char)buf[i];

		if (c == 0x1b) {
			i++;
			if (i < n && buf[i] == '[') {
				i++;
				while (i < n && !((buf[i] >= '@' && buf[i] <= '~')))
					i++;
				if (i < n)
					i++;
			}
			continue;
		}
		if (c == 0 || c == '\r')
			c = c == 0 ? ' ' : '\n';
		if (st->tail_len == TAIL_MAX) {
			memmove(st->tail, st->tail + 1, TAIL_MAX - 1);
			st->tail_len--;
		}
		st->tail[st->tail_len++] = (char)c;
		i++;
	}
	st->tail[st->tail_len] = '\0';
}

void recovery_reset(struct state *st)
{
	int i;

	for (i = 0; i < st->fail_argc; i++)
		free(st->fail_argv[i]);
	free(st->fail_argv);
	st->fail_argv = NULL;
	st->fail_argc = 0;
	st->fail_status = 0;
	st->fail_kind = FK_NONE;
	st->fail_err = 0;
}

static void fail_clear_argv(struct state *st)
{
	int i;

	for (i = 0; i < st->fail_argc; i++)
		free(st->fail_argv[i]);
	free(st->fail_argv);
	st->fail_argv = NULL;
	st->fail_argc = 0;
	st->fail_status = 0;
}

static void retry_clear(struct state *st)
{
	free(st->retry_line);
	st->retry_line = NULL;
	free(st->retry_profile);
	st->retry_profile = NULL;
	free(st->retry_env);
	st->retry_env = NULL;
	st->retry_pin = 0;
	st->retry_kind = FK_NONE;
	st->retry_err = 0;
}

void recovery_free(struct state *st)
{
	recovery_reset(st);
	recovery_tail_reset(st);
	retry_clear(st);
}

void recovery_record(struct state *st, int argc, char **argv, int status, int is_func)
{
	int n;
	int i;

	if (argc <= 0)
		return;
	if ((is_func || strcmp(argv[0], "retry") == 0) && st->fail_argc > 0)
		return;
	fail_clear_argv(st);
	n = argc < FAIL_ARGS_MAX ? argc : FAIL_ARGS_MAX;
	st->fail_argv = xmalloc((size_t)n * sizeof(*st->fail_argv));
	for (i = 0; i < n; i++)
		st->fail_argv[i] = xstrdup(argv[i]);
	st->fail_argc = n;
	st->fail_status = status;
}

static int is_wrapper(const char *b)
{
	static const char *const w[] = { "sudo", "doas", "env", "time", "nice", "nohup", "command", "exec" };
	size_t i;

	for (i = 0; i < sizeof(w) / sizeof(w[0]); i++) {
		if (strcmp(b, w[i]) == 0)
			return 1;
	}
	return 0;
}

static const char *wrapper_short_args(const char *w)
{
	if (strcmp(w, "sudo") == 0)
		return "ughpCDRTUrtc";
	if (strcmp(w, "doas") == 0)
		return "uC";
	if (strcmp(w, "env") == 0)
		return "uCS";
	if (strcmp(w, "nice") == 0)
		return "n";
	if (strcmp(w, "time") == 0)
		return "fo";
	if (strcmp(w, "exec") == 0)
		return "a";
	return "";
}

static const char *wrapper_long_args(const char *w)
{
	if (strcmp(w, "sudo") == 0)
		return " user group host prompt close-from chdir chroot command-timeout other-user role type login-class ";
	if (strcmp(w, "env") == 0)
		return " unset chdir split-string ";
	if (strcmp(w, "nice") == 0)
		return " adjustment ";
	if (strcmp(w, "time") == 0)
		return " format output ";
	return "";
}

static int long_takes_arg(const char *w, const char *opt)
{
	char key[40];
	size_t n = strcspn(opt, "=");

	if (n == 0 || n + 3 > sizeof(key) || opt[n] == '=')
		return 0;
	key[0] = ' ';
	memcpy(key + 1, opt, n);
	key[n + 1] = ' ';
	key[n + 2] = '\0';
	return strstr(wrapper_long_args(w), key) != NULL;
}

static int skip_wrapper(const char *w, char *const *argv, int argc, int idx)
{
	const char *shorts = wrapper_short_args(w);

	while (idx < argc) {
		const char *a = argv[idx];

		if (strcmp(a, "--") == 0) {
			idx++;
			break;
		}
		if (a[0] == '-' && a[1] == '-') {
			idx++;
			if (long_takes_arg(w, a + 2) && idx < argc)
				idx++;
			continue;
		}
		if (a[0] == '-' && a[1] != '\0') {
			size_t i;

			idx++;
			for (i = 1; a[i] != '\0'; i++) {
				if (strchr(shorts, a[i]) != NULL) {
					if (a[i + 1] == '\0' && idx < argc)
						idx++;
					break;
				}
			}
			continue;
		}
		if (a[0] != '=' && strchr(a, '=') != NULL) {
			idx++;
			continue;
		}
		break;
	}
	return idx;
}

static int head_of(char *const *argv, int argc)
{
	int idx = 0;

	while (idx < argc && is_wrapper(base_of(argv[idx]))) {
		const char *w = base_of(argv[idx]);

		idx = skip_wrapper(w, argv, argc, idx + 1);
	}
	return idx < argc ? idx : 0;
}

static int head_index(const struct state *st)
{
	return head_of(st->fail_argv, st->fail_argc);
}

static enum btool tool_of(const char *b)
{
	static const struct {
		const char *name;
		enum btool tool;
	} t[] = {
		{ "make", B_MAKE }, { "gmake", B_MAKE }, { "ninja", B_NINJA },
		{ "samu", B_NINJA }, { "cmake", B_CMAKE }, { "gcc", B_CC },
		{ "cc", B_CC }, { "g++", B_CC }, { "c++", B_CC }, { "clang", B_CC },
		{ "clang++", B_CC }, { "rustc", B_RUSTC }, { "cargo", B_CARGO },
		{ "go", B_GO }, { "npm", B_NPM }, { "yarn", B_NPM }, { "pnpm", B_NPM },
		{ "mvn", B_MVN }, { "gradle", B_GRADLE }, { "configure", B_CONFIGURE }
	};
	size_t i;

	for (i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
		if (strcmp(b, t[i].name) == 0)
			return t[i].tool;
	}
	return B_NONE;
}

int recovery_wants_tail(const struct state *st, char *const *argv, int argc)
{
	if (!active(st) || argc <= 0)
		return 0;
	return tool_of(base_of(argv[head_of(argv, argc)])) != B_NONE;
}

static int has_arg(char **argv, int argc, int from, const char *a)
{
	int i;

	for (i = from; i < argc; i++) {
		if (strcmp(argv[i], a) == 0)
			return 1;
	}
	return 0;
}

static int has_arg_prefix(char **argv, int argc, int from, const char *p)
{
	int i;

	for (i = from; i < argc; i++) {
		if (strncmp(argv[i], p, strlen(p)) == 0)
			return 1;
	}
	return 0;
}

static int sub_is(const char *sub, const char *const *list)
{
	size_t i;

	if (!sub)
		return 0;
	for (i = 0; list[i]; i++) {
		if (strcmp(sub, list[i]) == 0)
			return 1;
	}
	return 0;
}

static int exists(const char *p)
{
	return access(p, F_OK) == 0;
}

#define HAS(p, lit) (strncmp((p), (lit), sizeof(lit) - 1) == 0)

static const char *skip_quote(const char *p)
{
	if ((unsigned char)p[0] == 0xe2 && (unsigned char)p[1] == 0x80 &&
	    ((unsigned char)p[2] == 0x98 || (unsigned char)p[2] == 0x99))
		return p + 3;
	if ((unsigned char)p[0] == 0xc2 && ((unsigned char)p[1] == 0xab || (unsigned char)p[1] == 0xbb))
		return p + 2;
	if (*p == '`' || *p == '\'' || *p == '"')
		return p + 1;
	return p;
}

static int grab(const char *p, const char *stop, char *out, size_t n)
{
	size_t i = 0;

	while (*p && (unsigned char)*p >= 0x20 && !strchr(stop, *p) && i + 1 < n)
		out[i++] = *p++;
	out[i] = '\0';
	return i > 0;
}

static int grab_quoted(const char *p, char *out, size_t n)
{
	return grab(skip_quote(p), "'\"`\xe2\xc2 ,;()", out, n);
}

static int ends_with(const char *s, size_t len, const char *suffix)
{
	size_t sl = strlen(suffix);

	return len >= sl && strncmp(s + len - sl, suffix, sl) == 0;
}

static int compiler_prefix(const char *s, size_t len)
{
	static const char *const names[] = { "gcc", "g++", "clang", "clang++", "cc", "c++" };
	size_t i;

	for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		if (ends_with(s, len, names[i]))
			return 1;
	}
	return 0;
}

static const char *norule_text(const char *t)
{
	static const char *const lits[] = {
		"No rule to make target ",
		"\xd0\x9d\xd0\xb5\xd1\x82 \xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xb8\xd0\xbb\xd0\xb0 \xd0\xb4\xd0\xbb\xd1\x8f \xd1\x81\xd0\xb1\xd0\xbe\xd1\x80\xd0\xba\xd0\xb8 \xd1\x86\xd0\xb5\xd0\xbb\xd0\xb8 ",
		"don't know how to make ",
		"Don't know how to make ",
	};
	size_t i;

	for (i = 0; i < sizeof(lits) / sizeof(lits[0]); i++) {
		const char *p = strstr(t, lits[i]);

		if (p)
			return p + strlen(lits[i]);
	}
	return NULL;
}

static int diag_nosrc(const char *t)
{
	const char *p;

	for (p = t; (p = strstr(p, ": No such file or directory")) != NULL; p++) {
		const char *ls = p;
		const char *e;
		char name[128];
		size_t n;

		while (ls > t && ls[-1] != '\n')
			ls--;
		e = strstr(ls, ": error: ");
		if (!e || e >= p || !compiler_prefix(ls, (size_t)(e - ls)))
			continue;
		n = (size_t)(p - (e + 9));
		if (n == 0 || n >= sizeof(name))
			continue;
		memcpy(name, e + 9, n);
		name[n] = '\0';
		if (strchr(name, ' '))
			continue;
		emit(M_REC_BE_NOSRC, name, NULL);
		return 1;
	}
	return 0;
}

static int diag_notfound(const char *t)
{
	static const char *const marks[] = { ": command not found", ": not found" };
	size_t i;

	for (i = 0; i < sizeof(marks) / sizeof(marks[0]); i++) {
		const char *p = strstr(t, marks[i]);
		const char *b;
		char name[128];

		if (!p)
			continue;
		b = p;
		while (b > t && b[-1] != ' ' && b[-1] != ':' && b[-1] != '\n')
			b--;
		if (b == p || (size_t)(p - b) >= sizeof(name))
			continue;
		memcpy(name, b, (size_t)(p - b));
		name[p - b] = '\0';
		emit(M_REC_BE_NOTFOUND, name, NULL);
		return 1;
	}
	return 0;
}

static int diag_undeclared(const char *t)
{
	const char *p = strstr(t, "undeclared");
	const char *e;
	const char *b;
	char name[128];

	if (!p)
		return 0;
	e = p;
	while (e > t && e[-1] == ' ')
		e--;
	if (e - t >= 3 && memcmp(e - 3, "\xe2\x80\x99", 3) == 0)
		e -= 3;
	else if (e > t && (e[-1] == '\'' || e[-1] == '`' || e[-1] == '"'))
		e--;
	else
		return 0;
	b = e;
	while (b > t && (isalnum((unsigned char)b[-1]) || b[-1] == '_'))
		b--;
	if (b == e || (size_t)(e - b) >= sizeof(name))
		return 0;
	memcpy(name, b, (size_t)(e - b));
	name[e - b] = '\0';
	emit(M_REC_BE_UNDECL, name, NULL);
	return 1;
}

static int tail_match(const struct state *st)
{
	const char *t = st->tail;
	const char *p;
	char name[128];

	if (!t || !*t)
		return 0;
	p = strstr(t, "fatal error: ");
	if (p && grab(p + 13, ":\n", name, sizeof(name)) &&
	    HAS(p + 13 + strlen(name), ": No such file or directory")) {
		emit(M_REC_BE_HEADER, name, NULL);
		return 1;
	}
	if ((p = strstr(t, "internal compiler error")) != NULL) {
		emit(M_REC_BE_ICE, NULL, NULL);
		return 1;
	}
	if ((p = strstr(t, "undefined reference to ")) != NULL && grab_quoted(p + 23, name, sizeof(name))) {
		emit(M_REC_BE_UNDEF, name, NULL);
		return 1;
	}
	if ((p = strstr(t, "cannot find -l")) != NULL && grab(p + 14, " \n:'\"", name, sizeof(name))) {
		emit(M_REC_BE_NOLIB, name, name);
		return 1;
	}
	if ((p = norule_text(t)) != NULL && grab_quoted(p, name, sizeof(name))) {
		size_t nl = strlen(name);

		while (nl > 1 && (name[nl - 1] == '.' || name[nl - 1] == ':'))
			name[--nl] = '\0';
		emit(M_REC_BE_NORULE, name, NULL);
		return 1;
	}
	if (strstr(t, "missing separator")) {
		emit(M_REC_BE_SEP, NULL, NULL);
		return 1;
	}
	if ((p = strstr(t, "[-Werror=")) != NULL && grab(p + 9, "]\n ", name, sizeof(name))) {
		emit(M_REC_BE_WERROR, name, NULL);
		return 1;
	}
	if ((p = strstr(t, "implicit declaration of function ")) != NULL &&
	    grab_quoted(p + 33, name, sizeof(name))) {
		emit(M_REC_BE_IMPLICIT, name, NULL);
		return 1;
	}
	if (diag_undeclared(t))
		return 1;
	if (strstr(t, "No space left on device")) {
		emit(M_REC_BE_DISK, NULL, NULL);
		return 1;
	}
	if (strstr(t, "Cannot allocate memory") || strstr(t, "virtual memory exhausted")) {
		emit(M_REC_BE_MEM, NULL, NULL);
		return 1;
	}
	if ((p = strstr(t, "No package '")) != NULL && grab(p + 12, "'\n", name, sizeof(name))) {
		emit(M_REC_BE_PKG, name, NULL);
		return 1;
	}
	if ((p = strstr(t, "Could NOT find ")) != NULL && grab(p + 15, " \n(", name, sizeof(name))) {
		emit(M_REC_BE_CMAKEDEP, name, NULL);
		return 1;
	}
	if (strstr(t, "C compiler cannot create executables") || strstr(t, "no acceptable C compiler found") ||
	    strstr(t, "no acceptable cc found") || strstr(t, "linker `cc` not found")) {
		emit(M_REC_BE_NOCC, NULL, NULL);
		return 1;
	}
	if ((p = strstr(t, "clang: error: no such file or directory: ")) != NULL &&
	    grab_quoted(p + 41, name, sizeof(name))) {
		emit(M_REC_BE_NOSRC, name, NULL);
		return 1;
	}
	if (diag_nosrc(t))
		return 1;
	if (diag_notfound(t))
		return 1;
	if (strstr(t, "ERESOLVE")) {
		emit(M_REC_BE_NPMDEPS, NULL, NULL);
		return 1;
	}
	if (strstr(t, "Permission denied") || strstr(t, "EACCES")) {
		emit(M_REC_BE_PERM, NULL, NULL);
		return 1;
	}
	if (strstr(t, "Could not resolve host") || strstr(t, "Temporary failure in name resolution") ||
	    strstr(t, "Network is unreachable")) {
		emit(M_REC_BE_NET, NULL, NULL);
		return 1;
	}
	return 0;
}

static void hint_noproject(const char *file)
{
	emit(M_REC_BUILD_NOPROJECT, file, NULL);
}

static void hint_build(const struct state *st, int idx, int status)
{
	char **argv = st->fail_argv + idx;
	int argc = st->fail_argc - idx;
	const char *head = base_of(argv[0]);
	const char *sub = argc > 1 ? argv[1] : NULL;
	enum btool t = tool_of(head);
	char num[16];

	snprintf(num, sizeof(num), "%d", status);
	if (t != B_NONE && tail_match(st))
		return;
	switch (t) {
	case B_MAKE:
		if (!has_arg(argv, argc, 1, "-f") && !has_arg(argv, argc, 1, "-C") &&
		    !has_arg(argv, argc, 1, "--file") && !has_arg(argv, argc, 1, "--directory") &&
		    !exists("Makefile") && !exists("makefile") && !exists("GNUmakefile")) {
			if (exists("CMakeLists.txt"))
				emit(M_REC_BUILD_CMAKE, NULL, NULL);
			else if (exists("configure"))
				emit(M_REC_BUILD_CONFIGURE, NULL, NULL);
			else if (exists("autogen.sh") || exists("bootstrap") || exists("configure.ac"))
				emit(M_REC_BUILD_AUTOGEN, NULL, NULL);
			else if (exists("meson.build"))
				emit(M_REC_BUILD_MESON, NULL, NULL);
			else
				emit(M_REC_BUILD_NOMAKE, NULL, NULL);
			return;
		}
		if ((has_arg_prefix(argv, argc, 1, "-j") && !has_arg(argv, argc, 1, "-j1")) ||
		    has_arg_prefix(argv, argc, 1, "--jobs"))
			emit(M_REC_BUILD_JOBS, num, NULL);
		else
			emit(M_REC_BUILD_FAILED, num, NULL);
		return;
	case B_NINJA:
		if (!has_arg(argv, argc, 1, "-C") && !has_arg(argv, argc, 1, "-f") && !exists("build.ninja"))
			emit(M_REC_BUILD_NONINJA, NULL, NULL);
		else
			emit(M_REC_BUILD_FAILED, num, NULL);
		return;
	case B_CMAKE: {
		int i;
		int path_given = 0;

		for (i = 1; i < argc; i++) {
			if (argv[i][0] != '-')
				path_given = 1;
		}
		if (!path_given && !exists("CMakeLists.txt") && !has_arg(argv, argc, 1, "-S") &&
		    !has_arg(argv, argc, 1, "-B") && !has_arg(argv, argc, 1, "--build") &&
		    !has_arg(argv, argc, 1, "-E") && !has_arg(argv, argc, 1, "-P"))
			emit(M_REC_BUILD_NOCMAKE, NULL, NULL);
		else
			emit(M_REC_BUILD_CMAKEFAIL, NULL, NULL);
		return;
	}
	case B_CC:
		emit(M_REC_BUILD_CC, num, NULL);
		return;
	case B_RUSTC:
		emit(M_REC_BUILD_FAILED, num, NULL);
		return;
	case B_CARGO: {
		static const char *const subs[] = { "build", "b", "check", "c", "test", "t", "run", "r",
						    "clippy", "bench", "doc", NULL };

		if (sub_is(sub, subs) && !exists("Cargo.toml") && !has_arg(argv, argc, 1, "--manifest-path"))
			hint_noproject("Cargo.toml");
		else
			emit(M_REC_BUILD_CARGO, num, NULL);
		return;
	}
	case B_GO: {
		static const char *const subs[] = { "build", "test", "vet", "install", NULL };
		int i;
		int gofile = 0;

		for (i = 1; i < argc; i++) {
			size_t n = strlen(argv[i]);

			if (n > 3 && strcmp(argv[i] + n - 3, ".go") == 0)
				gofile = 1;
		}
		if (sub_is(sub, subs) && !gofile && !exists("go.mod"))
			hint_noproject("go.mod");
		else
			emit(M_REC_BUILD_FAILED, num, NULL);
		return;
	}
	case B_NPM: {
		static const char *const need[] = { "run", "run-script", "test", "t", "build", "start", "ci", NULL };
		static const char *const known[] = { "install", "i", "add", NULL };

		if (sub_is(sub, need) && !exists("package.json"))
			hint_noproject("package.json");
		else if (sub_is(sub, need) || sub_is(sub, known))
			emit(M_REC_BUILD_NPM, head, num);
		return;
	}
	case B_MVN:
		if (!has_arg(argv, argc, 1, "-f") && !exists("pom.xml"))
			hint_noproject("pom.xml");
		else
			emit(M_REC_BUILD_FAILED, num, NULL);
		return;
	case B_GRADLE:
		if (!exists("build.gradle") && !exists("build.gradle.kts") &&
		    !exists("settings.gradle") && !exists("settings.gradle.kts"))
			hint_noproject("build.gradle");
		else
			emit(M_REC_BUILD_FAILED, num, NULL);
		return;
	case B_CONFIGURE:
		emit(M_REC_BUILD_CONFIGFAIL, NULL, NULL);
		return;
	default:
		return;
	}
}

static int hint_args(const struct state *st, int idx)
{
	int shown = 0;
	int i;

	for (i = idx + 1; i < st->fail_argc && shown < 2; i++) {
		const char *a = st->fail_argv[i];
		const char *prev = st->fail_argv[i - 1];
		struct stat sb;
		char sug[PATH_MAX];
		int pathlike;

		if (!*a || a[0] == '-' || strstr(a, "://") || strchr(a, ':') ||
		    strchr(a, '=') || strchr(a, '*') || strchr(a, '?'))
			continue;
		if (stat(a, &sb) == 0) {
			int bad = S_ISDIR(sb.st_mode) ? access(a, R_OK | X_OK) != 0 : access(a, R_OK) != 0;

			if (bad) {
				emit_q(M_REC_READ_DENIED, a);
				shown++;
			}
			continue;
		}
		if (errno == EACCES) {
			emit_q(M_REC_PATH_DENIED, a);
			shown++;
			continue;
		}
		if (errno != ENOENT)
			continue;
		pathlike = strncmp(a, "/", 1) == 0 || strncmp(a, "./", 2) == 0 || strncmp(a, "../", 3) == 0;
		if (suggest_path(a, 0, sug, sizeof(sug))) {
			emit(M_REC_PATH_DID, a, sug);
			shown++;
		} else if (pathlike && prev[0] != '-') {
			emit(M_REC_PATH_MISSING, a, NULL);
			shown++;
		}
	}
	return shown;
}

void recovery_status(struct state *st)
{
	int status = st->fail_status;
	int idx;

	if (!active(st) || st->fail_argc <= 0 || st->runs == st->line_runs || st->status == 0)
		return;
	if (status == 126 || status == 127 || status == 130 || status == 141 || status == 143)
		return;
	idx = head_index(st);
	if (status > 128 && status < 160) {
		int sig = status - 128;
		const char *name = base_of(st->fail_argv[idx]);

		if (sig == SIGKILL) {
			emit(M_REC_KILLED, name, NULL);
		} else if (sig == SIGSEGV || sig == SIGABRT || sig == SIGBUS || sig == SIGFPE || sig == SIGILL) {
			const char *what = strsignal(sig);

			emit(M_REC_SIGNAL, name, what ? what : "signal");
		}
		return;
	}
	if (builtin_find(st->fail_argv[idx], st->fail_argc - idx) != NULL)
		return;
	hint_args(st, idx);
	hint_build(st, idx, status);
}

static int secret_name(const char *name)
{
	static const char *const keys[] = { "KEY", "TOKEN", "SECRET", "PASS", "AUTH", "CRED" };
	size_t i;
	size_t j;

	for (i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
		size_t kl = strlen(keys[i]);

		for (j = 0; name[j]; j++) {
			if (strncasecmp(name + j, keys[i], kl) == 0)
				return 1;
		}
	}
	return 0;
}

#define ENV_SNAP_MAX 2048

static char *env_snapshot(const struct state *st)
{
	char *buf = NULL;
	size_t len = 0;
	int i;

	for (i = 0; i < st->ctx.nsaved; i++) {
		const char *name = st->ctx.saved[i].name;
		const char *v;
		size_t need;

		if (!name || !*name || strchr(name, '=') || strchr(name, '\n'))
			continue;
		v = getenv(name);
		if (v && strchr(v, '\n'))
			continue;
		need = strlen(name) + (v ? strlen(v) + 1 : 0) + 1;
		if (len + need > ENV_SNAP_MAX)
			break;
		buf = xrealloc(buf, len + need + 1);
		if (v)
			len += (size_t)snprintf(buf + len, need + 1, "%s=%s\n", name, v);
		else
			len += (size_t)snprintf(buf + len, need + 1, "%s\n", name);
	}
	return buf;
}

static char *env_display(const char *snap)
{
	char *out = xstrdup("");
	const char *p = snap;

	while (p && *p) {
		const char *nl = strchr(p, '\n');
		size_t ll = nl ? (size_t)(nl - p) : strlen(p);
		char *line = xstrndup(p, ll);
		char *eq = strchr(line, '=');
		size_t need;
		char *next;

		if (eq && secret_name(line))
			snprintf(eq + 1, strlen(eq + 1) + 1, "%s", strlen(eq + 1) >= 3 ? "***" : "*");
		need = strlen(out) + strlen(line) + 3;
		next = xmalloc(need);
		snprintf(next, need, "%s%s%s", out, *out ? ", " : "", line);
		free(out);
		free(line);
		out = next;
		p = nl ? nl + 1 : p + ll;
	}
	return out;
}

static char *env_drift(const char *snap)
{
	char *out = NULL;
	const char *p = snap;

	while (p && *p) {
		const char *nl = strchr(p, '\n');
		size_t ll = nl ? (size_t)(nl - p) : strlen(p);
		char *line = xstrndup(p, ll);
		char *eq = strchr(line, '=');
		const char *cur;
		int differs;

		if (eq)
			*eq = '\0';
		cur = getenv(line);
		differs = eq ? (!cur || strcmp(cur, eq + 1) != 0) : cur != NULL;
		if (differs) {
			size_t need = (out ? strlen(out) : 0) + strlen(line) + 3;
			char *next = xmalloc(need);

			snprintf(next, need, "%s%s%s", out ? out : "", out ? ", " : "", line);
			free(out);
			out = next;
		}
		free(line);
		p = nl ? nl + 1 : p + ll;
	}
	return out;
}

void recovery_line_done(struct state *st, const char *text, int ran)
{
	size_t n;

	if (st->retry_skip) {
		st->retry_skip = 0;
		return;
	}
	if (!ran || st->status == 0 || st->quit || !text)
		return;
	n = strlen(text);
	while (n > 0 && isspace((unsigned char)text[n - 1]))
		n--;
	if (n == 0)
		return;
	retry_clear(st);
	st->retry_line = xstrndup(text, n);
	snprintf(st->retry_cwd, sizeof(st->retry_cwd), "%s", st->cmd_cwd);
	st->retry_status = st->status;
	st->retry_profile = st->ctx.active ? xstrdup(st->ctx.active) : NULL;
	st->retry_env = env_snapshot(st);
	st->retry_pin = context_pin(st);
	st->retry_kind = st->fail_kind;
	st->retry_err = st->fail_err;
}

static void enter_dir(struct state *st)
{
	char cwd[PATH_MAX];

	(void)st;
	if (getcwd(cwd, sizeof(cwd)))
		setenv("PWD", cwd, 1);
}

static void retry_show(const struct state *st)
{
	char num[16];
	const char *now = st->ctx.active;

	snprintf(num, sizeof(num), "%d", st->retry_status);
	say(stdout, M_RETRY_SHOW, st->retry_line);
	say2(stdout, M_RETRY_SHOW_CTX, num, st->retry_cwd[0] ? st->retry_cwd : "?");
	say(stdout, M_RETRY_PROFILE, st->retry_profile ? st->retry_profile : tr(M_RETRY_NOPROFILE));
	if (st->retry_kind != FK_NONE && st->retry_err != 0)
		say(stdout, M_RETRY_REASON, strerror(st->retry_err));
	if (st->retry_env && *st->retry_env) {
		char *disp = env_display(st->retry_env);

		say(stdout, M_RETRY_ENV, disp);
		free(disp);
	}
	if ((st->retry_profile != NULL) != (now != NULL) ||
	    (st->retry_profile && now && strcmp(st->retry_profile, now) != 0))
		say2(stdout, M_RETRY_DRIFT_PROFILE, st->retry_profile ? st->retry_profile : tr(M_RETRY_NOPROFILE),
		     now ? now : tr(M_RETRY_NOPROFILE));
	if (st->retry_env) {
		char *drift = env_drift(st->retry_env);

		if (drift) {
			say(stdout, M_RETRY_DRIFT_ENV, drift);
			free(drift);
		}
	}
}

static int answer_yes(const char *a)
{
	if (strcasecmp(a, "y") == 0 || strcasecmp(a, "yes") == 0)
		return 1;
	if (lang_get() == LANG_RU && (strcmp(a, "д") == 0 || strcmp(a, "Д") == 0 ||
				      strcmp(a, "да") == 0 || strcmp(a, "Да") == 0 || strcmp(a, "ДА") == 0))
		return 1;
	return 0;
}

static int retry_confirm(void)
{
	char ans[64];
	size_t n = 0;
	int tty = isatty(STDIN_FILENO);
	int hit_eof = 0;

	fputs(tr(M_RETRY_ASK), stderr);
	fflush(stderr);
	fflush(stdout);
	if (tty) {
		char ch;

		for (;;) {
			ssize_t r = read(STDIN_FILENO, &ch, 1);

			if (r < 0 && errno == EINTR)
				continue;
			if (r <= 0) {
				hit_eof = 1;
				break;
			}
			if (ch == '\n')
				break;
			if (n + 1 < sizeof(ans))
				ans[n++] = ch;
		}
	} else {
		int c;

		while ((c = getchar()) != EOF && c != '\n') {
			if (n + 1 < sizeof(ans))
				ans[n++] = (char)c;
		}
		hit_eof = c == EOF;
		fputc('\n', stderr);
	}
	ans[n] = '\0';
	if (hit_eof && n == 0)
		return 0;
	while (n > 0 && isspace((unsigned char)ans[n - 1]))
		ans[--n] = '\0';
	n = 0;
	while (isspace((unsigned char)ans[n]))
		n++;
	return answer_yes(ans + n);
}

int retry_builtin(struct state *st, int argc, char **argv)
{
	char here[PATH_MAX];
	char now[PATH_MAX];
	char *line;
	char *dir;
	char *prev_profile;
	char *prev_env;
	char *applied;
	int prev_pin;
	int applied_pin;
	int have_here;
	int moved = 0;
	int show = 0;
	int yes = 0;
	int rc;
	int i;

	st->retry_skip = 1;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--show") == 0)
			show = 1;
		else if (strcmp(argv[i], "-y") == 0 || strcmp(argv[i], "--yes") == 0)
			yes = 1;
		else
			show = yes = 1;
	}
	if (argc > 3 || (show && yes)) {
		say(stderr, M_ERR_RETRY_USAGE, NULL);
		return 2;
	}
	if (!st->retry_line) {
		say(stderr, M_ERR_RETRY_NONE, NULL);
		return 1;
	}
	retry_show(st);
	if (show)
		return 0;
	if (!yes && !retry_confirm()) {
		say(stderr, M_RETRY_CANCEL, NULL);
		return 1;
	}
	line = xstrdup(st->retry_line);
	dir = xstrdup(st->retry_cwd);
	have_here = getcwd(here, sizeof(here)) != NULL;
	if (dir[0] && (!have_here || strcmp(here, dir) != 0)) {
		if (chdir(dir) != 0) {
			int e = errno;

			err_with(M_ERR_RETRY_CD, dir, e);
			recovery_path_fail(st, dir, e, PU_CD);
			free(line);
			free(dir);
			return 1;
		}
		moved = 1;
		enter_dir(st);
		say(stderr, M_RETRY_IN_DIR, dir);
	}
	prev_profile = st->ctx.active ? xstrdup(st->ctx.active) : NULL;
	prev_pin = context_pin(st);
	prev_env = env_snapshot(st);
	context_replay(st, st->retry_profile, st->retry_pin, st->retry_env);
	applied = st->ctx.active ? xstrdup(st->ctx.active) : NULL;
	applied_pin = context_pin(st);
	say(stderr, M_RETRY_RUN, line);
	run_text(st, line);
	rc = st->status;
	recovery_status(st);
	recovery_reset(st);
	if (moved && have_here && getcwd(now, sizeof(now)) && strcmp(now, dir) == 0 && chdir(here) == 0)
		enter_dir(st);
	if (applied_pin == context_pin(st) &&
	    (applied != NULL) == (st->ctx.active != NULL) &&
	    (!applied || strcmp(applied, st->ctx.active) == 0))
		context_replay(st, prev_profile, prev_pin, prev_env);
	free(applied);
	free(prev_profile);
	free(prev_env);
	if (rc != 0)
		st->retry_status = rc;
	else
		retry_clear(st);
	free(line);
	free(dir);
	return rc;
}
