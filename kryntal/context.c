#include <dirent.h>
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
	c->active = NULL;
	c->desc = NULL;
	c->nvars = 0;
}

static void warn_line(const char *path, int line)
{
	char where[PATH_MAX + 16];

	snprintf(where, sizeof(where), "%s:%d", path, line);
	say(stderr, M_WARN_PROFILE_LINE, where);
}

static void ctx_apply(struct state *st, const struct prof *p, const char *path)
{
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

void context_auto(struct state *st)
{
	char *name;

	if (!st->cfg.context || st->ctx.pinned != PIN_AUTO)
		return;
	name = ctx_select();
	if (!name) {
		if (st->ctx.active)
			ctx_clear(st);
		return;
	}
	if (st->ctx.active && strcmp(st->ctx.active, name) == 0) {
		free(name);
		return;
	}
	if (ctx_activate(st, name) != 0) {
		ctx_clear(st);
		ctx_read_warn(name);
	}
	free(name);
}

void context_free(struct state *st)
{
	struct ctxstate *c = &st->ctx;

	ctx_free_saved(c);
	free(c->active);
	free(c->desc);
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

static int ctx_show(struct state *st)
{
	const struct ctxstate *c = &st->ctx;
	char cwd[PATH_MAX];
	char *text;
	size_t cap;
	int i;

	if (getcwd(cwd, sizeof(cwd)))
		say(stdout, M_CTX_DIR, cwd);
	if (c->pinned == PIN_OFF) {
		say(stdout, M_CTX_PROFILE, tr(M_CTX_DISABLED));
		return 0;
	}
	if (!c->active) {
		say(stdout, M_CTX_PROFILE, tr(M_CTX_NONE));
		return 0;
	}
	cap = strlen(c->active) + (c->desc ? strlen(c->desc) : 0) + 64;
	text = xmalloc(cap);
	snprintf(text, cap, "%s (%s)%s%s", c->active,
		 tr(c->pinned == PIN_MANUAL ? M_CTX_MANUAL : M_CTX_AUTO),
		 c->desc ? " - " : "", c->desc ? c->desc : "");
	say(stdout, M_CTX_PROFILE, text);
	free(text);
	if (c->nsaved == 0)
		return 0;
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
	return 0;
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
	say(stderr, M_ERR_CTX_USAGE, "");
	return 2;
}
