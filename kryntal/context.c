#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#define PROFILE_SUFFIX ".profile"
#define PROFILE_SUFFIX_LEN 8
#define PIN_AUTO 0
#define PIN_MANUAL 1
#define PIN_OFF 2

struct pvar {
	char *name;
	char *raw;
	int append;
	int line;
};

struct prof {
	char *name;
	char *desc;
	char **match;
	int nmatch;
	int mcap;
	struct pvar *vars;
	int nvars;
	int vcap;
	int *bad;
	int nbad;
	int bcap;
};

struct plist {
	char **names;
	int n;
	int cap;
};

int profile_dir(char *buf, size_t n)
{
	const char *p = getenv("KRYNTAL_PROFILES");
	const char *x;
	const char *h;
	int len;

	if (p && *p)
		len = snprintf(buf, n, "%s", p);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(buf, n, "%s/kryntal/profiles", x);
	else if ((h = home_dir()))
		len = snprintf(buf, n, "%s/.config/kryntal/profiles", h);
	else
		return -1;
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static int profile_name_ok(const char *name)
{
	size_t i;
	size_t n = strlen(name);

	if (n == 0 || n >= FLOW_NAME_MAX || name[0] == '.')
		return 0;
	for (i = 0; i < n; i++) {
		char c = name[i];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
		      (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'))
			return 0;
	}
	return 1;
}

static int profile_path(char *buf, size_t n, const char *name)
{
	char dir[PATH_MAX];
	int len;

	if (profile_dir(dir, sizeof(dir)) != 0)
		return -1;
	len = snprintf(buf, n, "%s/%s%s", dir, name, PROFILE_SUFFIX);
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static void prof_bad(struct prof *p, int line)
{
	if (p->nbad == p->bcap) {
		p->bcap = p->bcap ? p->bcap * 2 : 4;
		p->bad = xrealloc(p->bad, (size_t)p->bcap * sizeof(*p->bad));
	}
	p->bad[p->nbad++] = line;
}

static void prof_add_match(struct prof *p, char *norm)
{
	if (p->nmatch == p->mcap) {
		p->mcap = p->mcap ? p->mcap * 2 : 4;
		p->match = xrealloc(p->match, (size_t)p->mcap * sizeof(*p->match));
	}
	p->match[p->nmatch++] = norm;
}

static void prof_add_var(struct prof *p, char *name, const char *raw, int append, int line)
{
	struct pvar *v;

	if (p->nvars == p->vcap) {
		p->vcap = p->vcap ? p->vcap * 2 : 8;
		p->vars = xrealloc(p->vars, (size_t)p->vcap * sizeof(*p->vars));
	}
	v = &p->vars[p->nvars++];
	v->name = name;
	v->raw = xstrdup(raw);
	v->append = append;
	v->line = line;
}

static void prof_free(struct prof *p)
{
	int i;

	free(p->name);
	free(p->desc);
	for (i = 0; i < p->nmatch; i++)
		free(p->match[i]);
	free(p->match);
	for (i = 0; i < p->nvars; i++) {
		free(p->vars[i].name);
		free(p->vars[i].raw);
	}
	free(p->vars);
	free(p->bad);
	memset(p, 0, sizeof(*p));
}

static char *match_norm(const char *raw)
{
	char *out;
	size_t n;
	size_t cap;
	const char *h;

	if (raw[0] == '~' && (raw[1] == '\0' || raw[1] == '/')) {
		h = home_dir();
		if (!h || *h != '/')
			return NULL;
		cap = strlen(h) + strlen(raw) + 1;
		out = xmalloc(cap);
		snprintf(out, cap, "%s%s", h, raw + 1);
	} else if (raw[0] == '/') {
		out = xstrdup(raw);
	} else {
		return NULL;
	}
	n = strlen(out);
	while (n > 1 && out[n - 1] == '/')
		out[--n] = '\0';
	return out;
}

static void prof_line(struct prof *p, char *line, int lineno)
{
	char *s = trim(line);
	char *rest;
	char *name;
	size_t n;
	int append = 0;

	if (*s == '\0' || *s == '#')
		return;
	n = name_len(s);
	if (n == 0) {
		prof_bad(p, lineno);
		return;
	}
	name = xstrndup(s, n);
	rest = s + n;
	while (*rest == ' ' || *rest == '\t')
		rest++;
	if (rest[0] == '+' && rest[1] == '=') {
		append = 1;
		rest += 2;
	} else if (rest[0] == '=') {
		rest++;
	} else {
		free(name);
		prof_bad(p, lineno);
		return;
	}
	rest = trim(rest);
	if (strcmp(name, "description") == 0 || strcmp(name, "match") == 0) {
		int is_match = name[0] == 'm';
		char *norm = NULL;

		if (append || (is_match && (*rest == '\0' || !(norm = match_norm(rest))))) {
			free(name);
			prof_bad(p, lineno);
			return;
		}
		if (is_match) {
			prof_add_match(p, norm);
		} else {
			free(p->desc);
			p->desc = *rest ? xstrdup(rest) : NULL;
		}
		free(name);
		return;
	}
	prof_add_var(p, name, rest, append, lineno);
}

static int prof_parse(struct prof *p, const char *name, const char *path)
{
	FILE *f = fopen(path, "r");
	char *line = NULL;
	size_t cap = 0;
	int lineno = 0;
	int e;

	memset(p, 0, sizeof(*p));
	if (!f)
		return errno ? errno : EIO;
	p->name = xstrdup(name);
	while (getline(&line, &cap, f) >= 0) {
		lineno++;
		prof_line(p, line, lineno);
	}
	e = ferror(f) ? EIO : 0;
	free(line);
	fclose(f);
	if (e)
		prof_free(p);
	return e;
}

static int cmp_names(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static void plist_push(struct plist *l, char *name)
{
	if (l->n == l->cap) {
		l->cap = l->cap ? l->cap * 2 : 8;
		l->names = xrealloc(l->names, (size_t)l->cap * sizeof(*l->names));
	}
	l->names[l->n++] = name;
}

static void plist_free(struct plist *l)
{
	int i;

	for (i = 0; i < l->n; i++)
		free(l->names[i]);
	free(l->names);
	memset(l, 0, sizeof(*l));
}

static int plist_load(struct plist *l, const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *de;

	memset(l, 0, sizeof(*l));
	if (!d)
		return -1;
	while ((de = readdir(d)) != NULL) {
		size_t len = strlen(de->d_name);
		char *base;
		char path[PATH_MAX];
		struct stat sb;

		if (len <= PROFILE_SUFFIX_LEN ||
		    strcmp(de->d_name + len - PROFILE_SUFFIX_LEN, PROFILE_SUFFIX) != 0)
			continue;
		base = xstrndup(de->d_name, len - PROFILE_SUFFIX_LEN);
		if (!profile_name_ok(base) ||
		    snprintf(path, sizeof(path), "%s/%s", dir, de->d_name) >= (int)sizeof(path) ||
		    stat(path, &sb) != 0 || !S_ISREG(sb.st_mode)) {
			free(base);
			continue;
		}
		plist_push(l, base);
	}
	closedir(d);
	if (l->n > 1)
		qsort(l->names, (size_t)l->n, sizeof(*l->names), cmp_names);
	return 0;
}

void context_names(struct strv *out)
{
	char dir[PATH_MAX];
	struct plist l;
	int i;

	if (profile_dir(dir, sizeof(dir)) != 0)
		return;
	if (plist_load(&l, dir) == 0) {
		for (i = 0; i < l.n; i++)
			strv_push(out, xstrdup(l.names[i]));
	}
	plist_free(&l);
}

static int path_within(const char *cwd, const char *m)
{
	size_t len = strlen(m);

	if (len == 1 && m[0] == '/')
		return 1;
	return strncmp(cwd, m, len) == 0 && (cwd[len] == '\0' || cwd[len] == '/');
}

static size_t match_score(const char *cwd, const char *m)
{
	char rp[PATH_MAX];
	size_t best = 0;

	if (path_within(cwd, m))
		best = strlen(m);
	if (realpath(m, rp) && path_within(cwd, rp) && strlen(rp) > best)
		best = strlen(rp);
	return best;
}

static char *ctx_select(void)
{
	char dir[PATH_MAX];
	char cwd[PATH_MAX];
	struct plist l;
	char *best = NULL;
	size_t bestlen = 0;
	int i;
	int j;

	if (!getcwd(cwd, sizeof(cwd)) || profile_dir(dir, sizeof(dir)) != 0)
		return NULL;
	if (plist_load(&l, dir) != 0)
		return NULL;
	for (i = 0; i < l.n; i++) {
		char path[PATH_MAX];
		struct prof p;

		if (profile_path(path, sizeof(path), l.names[i]) != 0 ||
		    prof_parse(&p, l.names[i], path) != 0)
			continue;
		for (j = 0; j < p.nmatch; j++) {
			size_t sc = match_score(cwd, p.match[j]);

			if (sc > bestlen) {
				bestlen = sc;
				free(best);
				best = xstrdup(l.names[i]);
			}
		}
		prof_free(&p);
	}
	plist_free(&l);
	return best;
}

static int var_exported_now(struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->nvars; i++) {
		if (strcmp(st->vars[i].name, name) == 0)
			return st->vars[i].exported;
	}
	return getenv(name) != NULL;
}

static void ctx_save(struct state *st, const char *name)
{
	struct ctxstate *c = &st->ctx;
	struct ctxsaved *s;
	const char *cur;
	int i;

	for (i = 0; i < c->nsaved; i++) {
		if (strcmp(c->saved[i].name, name) == 0)
			return;
	}
	if (c->nsaved == c->scap) {
		c->scap = c->scap ? c->scap * 2 : 8;
		c->saved = xrealloc(c->saved, (size_t)c->scap * sizeof(*c->saved));
	}
	cur = var_get(st, name);
	s = &c->saved[c->nsaved++];
	s->name = xstrdup(name);
	s->old = cur ? xstrdup(cur) : NULL;
	s->was_set = cur != NULL;
	s->was_exported = var_exported_now(st, name);
}

static void ctx_free_saved(struct ctxstate *c)
{
	int i;

	for (i = 0; i < c->nsaved; i++) {
		free(c->saved[i].name);
		free(c->saved[i].old);
	}
	free(c->saved);
	c->saved = NULL;
	c->nsaved = 0;
	c->scap = 0;
}

static void ctx_restore(struct state *st, const struct ctxsaved *s)
{
	var_unset(st, s->name);
	if (s->was_set) {
		if (s->was_exported)
			var_export(st, s->name, s->old);
		else
			var_assign(st, s->name, s->old);
	} else if (s->was_exported) {
		var_export(st, s->name, NULL);
	}
}

static void ctx_clear(struct state *st)
{
	struct ctxstate *c = &st->ctx;
	int i;

	for (i = c->nsaved - 1; i >= 0; i--)
		ctx_restore(st, &c->saved[i]);
	ctx_free_saved(c);
	free(c->active);
	free(c->desc);
	free(c->rule);
	c->active = NULL;
	c->desc = NULL;
	c->rule = NULL;
	c->nvars = 0;
}

static void warn_line(const char *path, int line)
{
	char where[PATH_MAX + 16];

	snprintf(where, sizeof(where), "%s:%d", path, line);
	say(stderr, M_WARN_PROFILE_LINE, where);
}

static char *best_rule(const struct prof *p, const char *cwd)
{
	char *best = NULL;
	size_t bl = 0;
	int j;

	for (j = 0; j < p->nmatch; j++) {
		size_t sc = match_score(cwd, p->match[j]);

		if (sc > bl) {
			bl = sc;
			free(best);
			best = xstrdup(p->match[j]);
		}
	}
	return best;
}

static void ctx_apply(struct state *st, const struct prof *p, const char *path)
{
	char cwd[PATH_MAX];
	int i;

	for (i = 0; i < p->nbad; i++)
		warn_line(path, p->bad[i]);
	for (i = 0; i < p->nvars; i++) {
		const struct pvar *v = &p->vars[i];
		char *val = expand_assign(st, v->raw);

		if (!val) {
			warn_line(path, v->line);
			continue;
		}
		ctx_save(st, v->name);
		if (v->append) {
			const char *cur = var_get(st, v->name);

			if (cur && *cur) {
				size_t cap = strlen(val) + strlen(cur) + 2;
				char *joined = xmalloc(cap);

				snprintf(joined, cap, "%s:%s", val, cur);
				free(val);
				val = joined;
			}
		}
		var_export(st, v->name, val);
		free(val);
	}
	st->ctx.active = xstrdup(p->name);
	st->ctx.desc = p->desc ? xstrdup(p->desc) : NULL;
	st->ctx.rule = getcwd(cwd, sizeof(cwd)) ? best_rule(p, cwd) : NULL;
	st->ctx.nvars = st->ctx.nsaved;
}

static int ctx_activate(struct state *st, const char *name)
{
	char path[PATH_MAX];
	struct prof p;
	int e;

	if (profile_path(path, sizeof(path), name) != 0)
		return ENAMETOOLONG;
	e = prof_parse(&p, name, path);
	if (e != 0)
		return e;
	ctx_clear(st);
	ctx_apply(st, &p, path);
	prof_free(&p);
	return 0;
}

static void ctx_read_warn(const char *name)
{
	char path[PATH_MAX];

	if (profile_path(path, sizeof(path), name) == 0)
		say(stderr, M_WARN_PROFILE_READ, path);
}

int context_pin(const struct state *st)
{
	return st->ctx.pinned;
}

void context_replay(struct state *st, const char *profile, int pin, const char *snap)
{
	const char *p = snap;

	if (profile && ctx_activate(st, profile) != 0) {
		ctx_clear(st);
		ctx_read_warn(profile);
	} else if (!profile) {
		ctx_clear(st);
	}
	st->ctx.pinned = pin;
	while (p && *p) {
		const char *nl = strchr(p, '\n');
		size_t ll = nl ? (size_t)(nl - p) : strlen(p);
		char *line = xstrndup(p, ll);
		char *eq = strchr(line, '=');

		if (eq)
			*eq = '\0';
		if (*line) {
			ctx_save(st, line);
			if (eq)
				var_export(st, line, eq + 1);
			else
				var_unset(st, line);
		}
		free(line);
		p = nl ? nl + 1 : p + ll;
	}
}

static void say_activated(const struct state *st);

void context_auto(struct state *st)
{
	char *name;
	char *old;

	if (!st->cfg.context || st->ctx.pinned != PIN_AUTO)
		return;
	name = ctx_select();
	if (name && st->ctx.active && strcmp(st->ctx.active, name) == 0) {
		free(name);
		return;
	}
	if (!name && !st->ctx.active)
		return;
	old = st->ctx.active ? xstrdup(st->ctx.active) : NULL;
	if (name && ctx_activate(st, name) != 0) {
		ctx_clear(st);
		ctx_read_warn(name);
	} else if (!name) {
		ctx_clear(st);
	}
	if (st->interactive) {
		if (old && (!st->ctx.active || strcmp(old, st->ctx.active) != 0))
			say(stdout, M_CTX_DEACTIVATED, old);
		if (st->ctx.active)
			say_activated(st);
	}
	free(old);
	free(name);
}

void context_free(struct state *st)
{
	struct ctxstate *c = &st->ctx;

	ctx_free_saved(c);
	free(c->active);
	free(c->desc);
	free(c->rule);
	memset(c, 0, sizeof(*c));
}

static void say_activated(const struct state *st)
{
	char num[32];
	size_t cap = strlen(st->ctx.active) + strlen(tr(M_CTX_UNIT)) + 40;
	char *text = xmalloc(cap);

	snprintf(num, sizeof(num), "%d", st->ctx.nvars);
	snprintf(text, cap, "%s, %s: %s", st->ctx.active, tr(M_CTX_UNIT), num);
	say(stdout, M_CTX_ACTIVATED, text);
	free(text);
}

static int ctx_use(struct state *st, const char *name)
{
	int e;

	if (!profile_name_ok(name)) {
		say(stderr, M_ERR_CTX_NAME, name);
		return 1;
	}
	e = ctx_activate(st, name);
	if (e == ENOENT || e == ENOTDIR) {
		say(stderr, M_ERR_CTX_NF, name);
		return 1;
	}
	if (e != 0) {
		ctx_read_warn(name);
		return 1;
	}
	st->ctx.pinned = PIN_MANUAL;
	say_activated(st);
	return 0;
}

static int ctx_auto_cmd(struct state *st)
{
	st->ctx.pinned = PIN_AUTO;
	context_auto(st);
	say(stdout, M_CTX_AUTO_ON, "");
	return 0;
}

static int ctx_off(struct state *st)
{
	if (st->ctx.active) {
		char *old = xstrdup(st->ctx.active);

		ctx_clear(st);
		say(stdout, M_CTX_DEACTIVATED, old);
		free(old);
	}
	st->ctx.pinned = PIN_OFF;
	say(stdout, M_CTX_OFF_SET, "");
	return 0;
}

static int ctx_refresh(struct state *st)
{
	if (st->ctx.pinned == PIN_OFF) {
		say(stdout, M_CTX_PROFILE, tr(M_CTX_DISABLED));
		return 0;
	}
	if (st->ctx.pinned == PIN_MANUAL && st->ctx.active) {
		char *name = xstrdup(st->ctx.active);
		int rc = ctx_use(st, name);

		if (rc != 0) {
			ctx_clear(st);
			st->ctx.pinned = PIN_AUTO;
		}
		free(name);
		return rc;
	}
	ctx_clear(st);
	st->ctx.pinned = PIN_AUTO;
	context_auto(st);
	if (st->ctx.active)
		say_activated(st);
	else
		say(stdout, M_CTX_PROFILE, tr(M_CTX_NONE));
	return 0;
}

static int ctx_list(struct state *st)
{
	char dir[PATH_MAX];
	struct plist l;
	int i;
	int j;

	if (profile_dir(dir, sizeof(dir)) != 0)
		snprintf(dir, sizeof(dir), "?");
	if (plist_load(&l, dir) != 0 || l.n == 0) {
		plist_free(&l);
		say(stdout, M_CTX_LIST_NONE, dir);
		return 0;
	}
	puts(tr(M_CTX_LIST_HEAD));
	for (i = 0; i < l.n; i++) {
		char path[PATH_MAX];
		struct prof p;
		int on = st->ctx.active && strcmp(st->ctx.active, l.names[i]) == 0;

		printf("%s %s", on ? "*" : " ", l.names[i]);
		if (profile_path(path, sizeof(path), l.names[i]) != 0 ||
		    prof_parse(&p, l.names[i], path) != 0) {
			putchar('\n');
			continue;
		}
		if (p.desc)
			printf(" - %s", p.desc);
		putchar('\n');
		if (p.nmatch > 0) {
			printf("    %s: ", tr(M_CTX_MATCH));
			for (j = 0; j < p.nmatch; j++)
				printf("%s%s", j ? ", " : "", p.match[j]);
			putchar('\n');
		}
		prof_free(&p);
	}
	plist_free(&l);
	return 0;
}

static char *join_strs(char *const *v, int n)
{
	size_t cap = 1;
	char *s;
	int i;

	for (i = 0; i < n; i++)
		cap += strlen(v[i]) + 2;
	s = xmalloc(cap);
	s[0] = '\0';
	for (i = 0; i < n; i++) {
		if (i)
			strcat(s, ", ");
		strcat(s, v[i]);
	}
	return s;
}

static void strv_add_unique(struct strv *s, const char *w)
{
	int i;

	for (i = 0; i < s->n; i++) {
		if (strcmp(s->v[i], w) == 0)
			return;
	}
	strv_push(s, xstrdup(w));
}

static int trust_path(char *buf, size_t n)
{
	const char *p = getenv("KRYNTAL_TRUSTED");
	const char *x;
	const char *h;
	int len;

	if (p && *p)
		len = snprintf(buf, n, "%s", p);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(buf, n, "%s/kryntal/trusted", x);
	else if ((h = home_dir()))
		len = snprintf(buf, n, "%s/.config/kryntal/trusted", h);
	else
		return -1;
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static void trust_read(struct strv *out)
{
	char path[PATH_MAX];
	char *line = NULL;
	size_t cap = 0;
	FILE *f;

	if (trust_path(path, sizeof(path)) != 0)
		return;
	f = fopen(path, "r");
	if (!f)
		return;
	while (getline(&line, &cap, f) >= 0) {
		char *s = trim(line);

		if (*s == '/')
			strv_add_unique(out, s);
	}
	free(line);
	fclose(f);
}

static int mkdir_parents(char *path)
{
	char *p;

	for (p = path + 1; *p; p++) {
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(path, 0700) != 0 && errno != EEXIST) {
			*p = '/';
			return -1;
		}
		*p = '/';
	}
	return 0;
}

static int trust_write(const struct strv *l)
{
	char path[PATH_MAX];
	char tmp[PATH_MAX + 8];
	FILE *f;
	int fd;
	int i;
	int bad = 0;

	if (trust_path(path, sizeof(path)) != 0) {
		errno = ENOENT;
		return -1;
	}
	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	if (mkdir_parents(tmp) != 0)
		return -1;
	fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0)
		return -1;
	f = fdopen(fd, "w");
	if (!f) {
		close(fd);
		return -1;
	}
	for (i = 0; i < l->n; i++) {
		if (fprintf(f, "%s\n", l->v[i]) < 0)
			bad = 1;
	}
	if (fclose(f) != 0)
		bad = 1;
	if (bad || rename(tmp, path) != 0) {
		int e = errno ? errno : EIO;

		unlink(tmp);
		errno = e;
		return -1;
	}
	return 0;
}

static int ctx_trusted(const char *root)
{
	struct strv l = { NULL, 0, 0 };
	char rp[PATH_MAX];
	const char *r = realpath(root, rp) ? rp : root;
	int i;
	int yes = 0;

	trust_read(&l);
	for (i = 0; i < l.n && !yes; i++)
		yes = path_within(r, l.v[i]);
	strv_free(&l);
	return yes;
}

static int ctx_trust(const char *arg, int add)
{
	char cwd[PATH_MAX];
	char rp[PATH_MAX];
	char file[PATH_MAX];
	struct strv l = { NULL, 0, 0 };
	struct stat sb;
	const char *d = arg;
	int i;
	int at = -1;
	int rc = 0;

	if (!d) {
		if (!getcwd(cwd, sizeof(cwd)))
			return 1;
		d = cwd;
	}
	if (!realpath(d, rp) || stat(rp, &sb) != 0 || !S_ISDIR(sb.st_mode)) {
		say(stderr, M_ERR_CTX_NODIR, d);
		return 1;
	}
	trust_read(&l);
	for (i = 0; i < l.n; i++) {
		if (strcmp(l.v[i], rp) == 0)
			at = i;
	}
	if (add && at >= 0) {
		say(stdout, M_CTX_TRUST_ALREADY, rp);
	} else if (!add && at < 0) {
		say(stderr, M_CTX_UNTRUST_NONE, rp);
		rc = 1;
	} else {
		if (add) {
			strv_push(&l, xstrdup(rp));
		} else {
			free(l.v[at]);
			memmove(&l.v[at], &l.v[at + 1], (size_t)(l.n - at - 1) * sizeof(*l.v));
			l.n--;
		}
		if (trust_write(&l) != 0) {
			int e = errno;

			if (trust_path(file, sizeof(file)) != 0)
				snprintf(file, sizeof(file), "trusted");
			say2(stderr, M_ERR_CTX_TRUSTFILE, file, strerror(e));
			rc = 1;
		} else {
			say(stdout, add ? M_CTX_TRUSTED : M_CTX_UNTRUSTED, rp);
		}
	}
	strv_free(&l);
	return rc;
}

struct marker {
	const char *file;
	const char *tools;
};

static const struct marker markers[] = {
	{ "Makefile", "make" },
	{ "makefile", "make" },
	{ "GNUmakefile", "make" },
	{ "CMakeLists.txt", "cmake ninja" },
	{ "meson.build", "meson ninja" },
	{ "Cargo.toml", "cargo rustc" },
	{ "package.json", "node npm" },
	{ "go.mod", "go" },
	{ "pyproject.toml", "python3" },
	{ "requirements.txt", "python3" },
	{ "setup.py", "python3" },
	{ ".git", "git" },
};

static void tools_collect(const char *root, struct strv *out)
{
	size_t i;

	for (i = 0; i < sizeof(markers) / sizeof(markers[0]); i++) {
		char p[PATH_MAX];
		char words[64];
		char *save = NULL;
		char *w;

		if (snprintf(p, sizeof(p), "%s/%s", root, markers[i].file) >= (int)sizeof(p) ||
		    access(p, F_OK) != 0)
			continue;
		snprintf(words, sizeof(words), "%s", markers[i].tools);
		for (w = strtok_r(words, " ", &save); w; w = strtok_r(NULL, " ", &save))
			strv_add_unique(out, w);
	}
}

static char *version_token(const char *line)
{
	const char *p = line;

	while (*p) {
		const char *s = p;
		const char *d;
		int dot = 0;
		int digit = 0;

		while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
			p++;
		for (d = s; d < p; d++) {
			if (*d == '.')
				dot = 1;
			if (*d >= '0' && *d <= '9')
				digit = 1;
		}
		if (dot && digit) {
			while (s < p && !(*s >= '0' && *s <= '9'))
				s++;
			d = s;
			while (d < p && ((*d >= '0' && *d <= '9') || *d == '.'))
				d++;
			if (d > s)
				return xstrndup(s, (size_t)(d - s));
		}
		while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
			p++;
	}
	return NULL;
}

static char *tool_version(const char *path, const char *flag)
{
	int fd[2];
	pid_t pid;
	char buf[256];
	size_t len = 0;
	char *ver;
	int rounds;

	if (pipe(fd) != 0)
		return NULL;
	pid = fork();
	if (pid < 0) {
		close(fd[0]);
		close(fd[1]);
		return NULL;
	}
	if (pid == 0) {
		int nul = open("/dev/null", O_RDONLY);

		if (nul >= 0)
			dup2(nul, STDIN_FILENO);
		dup2(fd[1], STDOUT_FILENO);
		dup2(fd[1], STDERR_FILENO);
		close(fd[0]);
		close(fd[1]);
		execl(path, path, flag, (char *)NULL);
		_exit(127);
	}
	close(fd[1]);
	for (rounds = 0; rounds < 8 && len < sizeof(buf) - 1; rounds++) {
		struct pollfd pf = { fd[0], POLLIN, 0 };
		ssize_t n;

		if (poll(&pf, 1, 1000) <= 0)
			break;
		n = read(fd[0], buf + len, sizeof(buf) - 1 - len);
		if (n <= 0)
			break;
		len += (size_t)n;
		if (memchr(buf, '\n', len))
			break;
	}
	buf[len] = '\0';
	close(fd[0]);
	kill(pid, SIGKILL);
	waitpid(pid, NULL, 0);
	ver = version_token(buf);
	return ver;
}

static void flows_collect(struct state *st, struct strv *out)
{
	char dir[PATH_MAX];
	DIR *d;
	struct dirent *de;
	int i;

	for (i = 0; i < st->cfg.ndefs; i++) {
		char nm[FLOW_NAME_MAX + 1];

		if (st->cfg.defs[i].kind == DEF_FLOW &&
		    flow_def_name(st->cfg.defs[i].text, nm, sizeof(nm)) == 0)
			strv_add_unique(out, nm);
	}
	if (flow_dir(dir, sizeof(dir)) != 0 || !(d = opendir(dir)))
		return;
	while ((de = readdir(d)) != NULL) {
		size_t len = strlen(de->d_name);
		size_t el = 0;
		char *base;

		if (len > 5 && strcmp(de->d_name + len - 5, ".flow") == 0)
			el = 5;
		else if (len > 8 && strcmp(de->d_name + len - 8, ".kryntal") == 0)
			el = 8;
		if (el == 0)
			continue;
		base = xstrndup(de->d_name, len - el);
		if (flow_name_valid(base))
			strv_add_unique(out, base);
		free(base);
	}
	closedir(d);
	if (out->n > 1)
		qsort(out->v, (size_t)out->n, sizeof(*out->v), cmp_names);
}

static char *git_text(const struct gitinfo *g)
{
	char parts[256];
	char *head;
	char *out;
	size_t cap;

	if (g->detached)
		head = msg_fmt(M_CTX_DETACHED, g->branch, NULL);
	else
		head = xstrdup(g->branch);
	parts[0] = '\0';
	if (!g->status_ok) {
		snprintf(parts, sizeof(parts), "%s", tr(M_CTX_GIT_UNKNOWN));
	} else {
		const char *v[3];
		int n = 0;
		int i;

		if (g->staged)
			v[n++] = tr(M_CTX_STAGED);
		if (g->dirty)
			v[n++] = tr(M_CTX_DIRTY);
		if (g->untracked)
			v[n++] = tr(M_CTX_UNTRACKED);
		if (n == 0)
			v[n++] = tr(M_CTX_CLEAN);
		for (i = 0; i < n; i++) {
			if (i)
				strncat(parts, ", ", sizeof(parts) - strlen(parts) - 1);
			strncat(parts, v[i], sizeof(parts) - strlen(parts) - 1);
		}
	}
	cap = strlen(head) + strlen(parts) + 3;
	out = xmalloc(cap);
	snprintf(out, cap, "%s, %s", head, parts);
	free(head);
	return out;
}

static const char *const root_markers[] = {
	".kryntal", "Makefile", "makefile", "GNUmakefile", "CMakeLists.txt",
	"meson.build", "Cargo.toml", "package.json", "go.mod", "pyproject.toml",
	"setup.py", "requirements.txt", "pom.xml", "build.gradle",
};

static int dir_has_marker(const char *dir)
{
	size_t i;

	for (i = 0; i < sizeof(root_markers) / sizeof(root_markers[0]); i++) {
		char p[PATH_MAX];

		if (snprintf(p, sizeof(p), "%s/%s", dir, root_markers[i]) < (int)sizeof(p) &&
		    access(p, F_OK) == 0)
			return 1;
	}
	return 0;
}

static int marker_root(const char *cwd, char *out, size_t n)
{
	char dir[PATH_MAX];
	char hp[PATH_MAX];
	const char *h = home_dir();
	const char *hr = h && realpath(h, hp) ? hp : NULL;
	char *slash;

	if (snprintf(dir, sizeof(dir), "%s", cwd) >= (int)sizeof(dir))
		return 0;
	while (dir[0] == '/' && dir[1]) {
		if (dir_has_marker(dir))
			return snprintf(out, n, "%s", dir) < (int)n;
		if (hr && strcmp(dir, hr) == 0)
			return 0;
		slash = strrchr(dir, '/');
		if (!slash || slash == dir)
			return 0;
		*slash = '\0';
	}
	return 0;
}

static int ctx_show(struct state *st)
{
	const struct ctxstate *c = &st->ctx;
	char cwd[PATH_MAX];
	char root[PATH_MAX];
	struct promptcfg pc = st->cfg.pc;
	struct gitinfo g;
	struct strv tools = { NULL, 0, 0 };
	struct strv items = { NULL, 0, 0 };
	struct strv flows = { NULL, 0, 0 };
	const char *base;
	char *text;
	size_t cap;
	int trusted;
	int i;

	if (!getcwd(cwd, sizeof(cwd)))
		snprintf(cwd, sizeof(cwd), "?");
	pc.git = 1;
	git_info(&pc, &g);
	if (g.found && g.root[0])
		snprintf(root, sizeof(root), "%s", g.root);
	else if (c->rule)
		snprintf(root, sizeof(root), "%s", c->rule);
	else if (!marker_root(cwd, root, sizeof(root)))
		snprintf(root, sizeof(root), "%s", cwd);
	base = strrchr(root, '/');
	base = base && base[1] ? base + 1 : root;
	cap = strlen(base) + strlen(root) + 8;
	text = xmalloc(cap);
	snprintf(text, cap, "%s (%s)", base, root);
	say(stdout, M_CTX_PROJECT, text);
	free(text);
	say(stdout, M_CTX_DIR, cwd);
	if (g.found) {
		text = git_text(&g);
		say(stdout, M_CTX_GIT, text);
		free(text);
	} else {
		say(stdout, M_CTX_GIT, tr(M_CTX_NOREPO));
	}
	if (c->pinned == PIN_OFF) {
		say(stdout, M_CTX_PROFILE, tr(M_CTX_DISABLED));
	} else if (!c->active) {
		say(stdout, M_CTX_PROFILE, tr(M_CTX_NONE));
	} else {
		cap = strlen(c->active) + (c->desc ? strlen(c->desc) : 0) + 64;
		text = xmalloc(cap);
		snprintf(text, cap, "%s (%s)%s%s", c->active,
			 tr(c->pinned == PIN_MANUAL ? M_CTX_MANUAL : M_CTX_AUTO),
			 c->desc ? " - " : "", c->desc ? c->desc : "");
		say(stdout, M_CTX_PROFILE, text);
		free(text);
		if (c->rule)
			say(stdout, M_CTX_RULE, c->rule);
		if (c->nsaved > 0) {
			cap = 1;
			for (i = 0; i < c->nsaved; i++)
				cap += strlen(c->saved[i].name) + 2;
			text = xmalloc(cap);
			text[0] = '\0';
			for (i = 0; i < c->nsaved; i++) {
				if (i)
					strcat(text, ", ");
				strcat(text, c->saved[i].name);
			}
			say(stdout, M_CTX_VARS, text);
			free(text);
		}
	}
	trusted = ctx_trusted(root);
	say(stdout, M_CTX_TRUST, tr(trusted ? M_CTX_TRUST_YES : M_CTX_TRUST_NO));
	tools_collect(root, &tools);
	for (i = 0; i < tools.n; i++) {
		char path[PATH_MAX];
		char *ver = NULL;

		if (!path_find_exec(tools.v[i], path, sizeof(path)))
			continue;
		if (trusted)
			ver = tool_version(path, strcmp(tools.v[i], "go") == 0 ? "version" : "--version");
		if (ver) {
			cap = strlen(tools.v[i]) + strlen(ver) + 2;
			text = xmalloc(cap);
			snprintf(text, cap, "%s %s", tools.v[i], ver);
			strv_push(&items, text);
			free(ver);
		} else {
			strv_push(&items, xstrdup(tools.v[i]));
		}
	}
	if (items.n > 0) {
		text = join_strs(items.v, items.n);
		say(stdout, M_CTX_TOOLS, text);
		free(text);
	}
	strv_free(&tools);
	strv_free(&items);
	flows_collect(st, &flows);
	if (flows.n > 0) {
		text = join_strs(flows.v, flows.n);
		say(stdout, M_CTX_FLOWS, text);
		free(text);
	}
	strv_free(&flows);
	puts(tr(M_CTX_RECENT));
	hist_print_recent(&st->hist, CTX_RECENT, "  ", isatty(STDOUT_FILENO) && prompt_color_ok());
	return 0;
}

static int risky_var(const char *name)
{
	static const char *const bad[] = { "LD_PRELOAD", "LD_LIBRARY_PATH", "LD_AUDIT", "BASH_ENV", "ENV", "IFS" };
	size_t i;

	for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		if (strcmp(name, bad[i]) == 0)
			return 1;
	}
	return 0;
}

static int dir_exists(const char *path)
{
	struct stat sb;

	return stat(path, &sb) == 0 && S_ISDIR(sb.st_mode);
}

static int ctx_doctor(struct state *st)
{
	char dir[PATH_MAX];
	struct plist l;
	struct strv sd = { NULL, 0, 0 };
	int errs = 0;
	int warns = 0;
	char num[32];
	char num2[32];
	int i;
	int j;
	int k;

	if (profile_dir(dir, sizeof(dir)) != 0)
		snprintf(dir, sizeof(dir), "?");
	if (plist_load(&l, dir) != 0 || l.n == 0) {
		plist_free(&l);
		say(stdout, M_CTX_LIST_NONE, dir);
		return 0;
	}
	say(stdout, M_CTX_DOC_HEAD, dir);
	for (i = 0; i < l.n; i++) {
		char path[PATH_MAX];
		char label[FLOW_NAME_MAX + 16];
		struct prof p;
		int before = errs + warns;

		snprintf(label, sizeof(label), "%s%s", l.names[i], PROFILE_SUFFIX);
		if (profile_path(path, sizeof(path), l.names[i]) != 0 ||
		    prof_parse(&p, l.names[i], path) != 0) {
			say(stdout, M_CTX_DOC_UNREAD, label);
			errs++;
			continue;
		}
		for (j = 0; j < p.nbad; j++) {
			snprintf(num, sizeof(num), "%d", p.bad[j]);
			say2(stdout, M_CTX_DOC_LINE, label, num);
			errs++;
		}
		if (p.nmatch == 0) {
			say(stdout, M_CTX_DOC_NOMATCH, label);
			warns++;
		}
		for (j = 0; j < p.nmatch; j++) {
			int seen = 0;

			if (!dir_exists(p.match[j])) {
				say2(stdout, M_CTX_DOC_NODIR, label, p.match[j]);
				warns++;
			}
			for (k = 0; k < sd.n; k++) {
				if (strcmp(sd.v[k], p.match[j]) == 0)
					seen = 1;
			}
			if (seen) {
				say2(stdout, M_CTX_DOC_SAME, label, p.match[j]);
				warns++;
			} else {
				strv_push(&sd, xstrdup(p.match[j]));
			}
		}
		for (j = 0; j < p.nvars; j++) {
			const struct pvar *v = &p.vars[j];
			char *val;

			if (risky_var(v->name)) {
				say2(stdout, M_CTX_DOC_RISKY, label, v->name);
				warns++;
			}
			for (k = 0; k < j; k++) {
				if (!v->append && !p.vars[k].append && strcmp(p.vars[k].name, v->name) == 0) {
					say2(stdout, M_CTX_DOC_DUP, label, v->name);
					warns++;
					break;
				}
			}
			val = expand_assign(st, v->raw);
			if (!val) {
				snprintf(num, sizeof(num), "%d", v->line);
				say2(stdout, M_CTX_DOC_LINE, label, num);
				errs++;
				continue;
			}
			if (v->append && strcmp(v->name, "PATH") == 0 && val[0] == '/' && !dir_exists(val)) {
				say2(stdout, M_CTX_DOC_PATHDIR, label, val);
				warns++;
			}
			free(val);
		}
		if (errs + warns == before)
			say(stdout, M_CTX_DOC_OK, label);
		prof_free(&p);
	}
	snprintf(num, sizeof(num), "%d", l.n);
	snprintf(num2, sizeof(num2), "%d", errs);
	say2(stdout, M_CTX_DOC_SUMMARY, num, num2);
	snprintf(num, sizeof(num), "%d", warns);
	say(stdout, M_CTX_DOC_WARNS, num);
	strv_free(&sd);
	plist_free(&l);
	return errs ? 1 : 0;
}

int context_builtin(struct state *st, int argc, char **argv)
{
	if (argc == 1)
		return ctx_show(st);
	if (argc == 2 && strcmp(argv[1], "list") == 0)
		return ctx_list(st);
	if (argc == 3 && strcmp(argv[1], "use") == 0)
		return ctx_use(st, argv[2]);
	if (argc == 2 && strcmp(argv[1], "auto") == 0)
		return ctx_auto_cmd(st);
	if (argc == 2 && strcmp(argv[1], "off") == 0)
		return ctx_off(st);
	if (argc == 2 && strcmp(argv[1], "refresh") == 0)
		return ctx_refresh(st);
	if (argc == 2 && strcmp(argv[1], "doctor") == 0)
		return ctx_doctor(st);
	if (argc <= 3 && strcmp(argv[1], "trust") == 0)
		return ctx_trust(argc == 3 ? argv[2] : NULL, 1);
	if (argc <= 3 && strcmp(argv[1], "untrust") == 0)
		return ctx_trust(argc == 3 ? argv[2] : NULL, 0);
	say(stderr, M_ERR_CTX_USAGE, "");
	return 2;
}
