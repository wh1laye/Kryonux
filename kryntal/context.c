#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

#define CTX_NAMES_SHOWN 8

struct pvar {
	char *name;
	char *value;
	int literal;
	int prepend;
};

struct profile {
	char name[FLOW_NAME_MAX];
	char path[PATH_MAX];
	char *desc;
	char **match;
	int nmatch;
	struct pvar *vars;
	int nvars;
};

int profile_dir(char *buf, size_t n)
{
	const char *e = getenv("KRYNTAL_PROFILES");
	const char *x;
	const char *h;
	int len;

	if (e && *e)
		len = snprintf(buf, n, "%s", e);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(buf, n, "%s/kryntal/profiles", x);
	else if ((h = home_dir()))
		len = snprintf(buf, n, "%s/.config/kryntal/profiles", h);
	else
		return -1;
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static void profile_free(struct profile *p)
{
	int i;

	for (i = 0; i < p->nmatch; i++)
		free(p->match[i]);
	free(p->match);
	for (i = 0; i < p->nvars; i++) {
		free(p->vars[i].name);
		free(p->vars[i].value);
	}
	free(p->vars);
	free(p->desc);
	memset(p, 0, sizeof(*p));
}

static char *expand_value(struct state *st, const char *raw, int literal)
{
	char *tmp;
	char *res;
	const char *h;

	if (literal)
		return xstrdup(raw);
	h = home_dir();
	if (h && raw[0] == '~' && (raw[1] == '\0' || raw[1] == '/')) {
		size_t n = strlen(h) + strlen(raw);

		tmp = xmalloc(n + 1);
		snprintf(tmp, n + 1, "%s%s", h, raw + 1);
	} else {
		tmp = xstrdup(raw);
	}
	res = expand_assign(st, tmp);
	free(tmp);
	return res;
}

static char *clean_path(const char *p)
{
	char buf[PATH_MAX];
	char *r = realpath(p, buf);
	char *o = xstrdup(r ? r : p);
	size_t n = strlen(o);

	while (n > 1 && o[n - 1] == '/')
		o[--n] = '\0';
	return o;
}

static int profile_load(struct state *st, const char *name, const char *path, struct profile *p,
			int report)
{
	FILE *f = fopen(path, "re");
	char *line = NULL;
	size_t cap = 0;
	int ln = 0;

	memset(p, 0, sizeof(*p));
	snprintf(p->name, sizeof(p->name), "%s", name);
	snprintf(p->path, sizeof(p->path), "%s", path);
	if (!f)
		return errno ? errno : EIO;
	while (getline(&line, &cap, f) != -1) {
		char *s = trim(line);
		char *eq;
		char *key;
		char *val;
		char where[PATH_MAX + 16];
		size_t vl;
		int literal = 0;
		int prepend = 0;

		ln++;
		if (!*s || *s == '#' || *s == ';')
			continue;
		eq = strchr(s, '=');
		if (!eq) {
			if (report) {
				snprintf(where, sizeof(where), "%s:%d", path, ln);
				say(stderr, M_WARN_PROFILE_LINE, where);
			}
			continue;
		}
		*eq = '\0';
		key = trim(s);
		val = trim(eq + 1);
		vl = strlen(val);
		if (vl >= 2 && (val[0] == '"' || val[0] == '\'') && val[vl - 1] == val[0]) {
			literal = val[0] == '\'';
			val[vl - 1] = '\0';
			val++;
		}
		if (strcmp(key, "match") == 0) {
			char *m = expand_value(st, val, literal);

			if (m && *m) {
				p->match = xrealloc(p->match, (size_t)(p->nmatch + 1) * sizeof(*p->match));
				p->match[p->nmatch++] = clean_path(m);
			}
			free(m);
			continue;
		}
		if (strcmp(key, "description") == 0) {
			free(p->desc);
			p->desc = xstrdup(val);
			continue;
		}
		vl = strlen(key);
		if (vl > 0 && key[vl - 1] == '+') {
			prepend = 1;
			key[vl - 1] = '\0';
			key = trim(key);
		}
		if (!name_valid(key)) {
			if (report) {
				snprintf(where, sizeof(where), "%s:%d", path, ln);
				say(stderr, M_WARN_PROFILE_LINE, where);
			}
			continue;
		}
		p->vars = xrealloc(p->vars, (size_t)(p->nvars + 1) * sizeof(*p->vars));
		p->vars[p->nvars].name = xstrdup(key);
		p->vars[p->nvars].value = xstrdup(val);
		p->vars[p->nvars].literal = literal;
		p->vars[p->nvars].prepend = prepend;
		p->nvars++;
	}
	free(line);
	fclose(f);
	return 0;
}

static int cmp_str(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static void profile_names(struct strv *out)
{
	char dir[PATH_MAX];
	DIR *d;
	struct dirent *de;

	if (profile_dir(dir, sizeof(dir)) != 0)
		return;
	d = opendir(dir);
	if (!d)
		return;
	while ((de = readdir(d)) != NULL) {
		size_t len = strlen(de->d_name);
		char *nm;

		if (len < 9 || strcmp(de->d_name + len - 8, ".profile") != 0)
			continue;
		nm = xstrndup(de->d_name, len - 8);
		if (flow_name_valid(nm))
			strv_push(out, nm);
		else
			free(nm);
	}
	closedir(d);
	if (out->n > 1)
		qsort(out->v, (size_t)out->n, sizeof(*out->v), cmp_str);
}

static int profile_open(struct state *st, const char *name, struct profile *p, int report)
{
	char dir[PATH_MAX];
	char path[PATH_MAX];

	if (profile_dir(dir, sizeof(dir)) != 0)
		return ENOENT;
	if (snprintf(path, sizeof(path), "%s/%s.profile", dir, name) >= (int)sizeof(path))
		return ENAMETOOLONG;
	return profile_load(st, name, path, p, report);
}

static size_t match_len(const struct profile *p, const char *cwd)
{
	size_t best = 0;
	size_t cl = strlen(cwd);
	int i;

	for (i = 0; i < p->nmatch; i++) {
		size_t ml = strlen(p->match[i]);

		if (ml > cl || strncmp(cwd, p->match[i], ml) != 0)
			continue;
		if (ml > 1 && cwd[ml] != '\0' && cwd[ml] != '/')
			continue;
		if (ml == 1 && p->match[i][0] != '/')
			continue;
		if (ml > best)
			best = ml;
	}
	return best;
}

static char *profile_best(struct state *st, const char *cwd)
{
	struct strv names = { NULL, 0, 0 };
	char *best = NULL;
	size_t bl = 0;
	int i;

	profile_names(&names);
	for (i = 0; i < names.n; i++) {
		struct profile p;
		size_t ml;

		if (profile_open(st, names.v[i], &p, 0) != 0)
			continue;
		ml = match_len(&p, cwd);
		if (ml > bl) {
			bl = ml;
			free(best);
			best = xstrdup(names.v[i]);
		}
		profile_free(&p);
	}
	strv_free(&names);
	return best;
}

static void deactivate(struct state *st)
{
	struct ctxstate *c = &st->ctx;
	int i;

	for (i = c->nsaved - 1; i >= 0; i--) {
		struct ctxsaved *s = &c->saved[i];

		if (s->was_set)
			var_export(st, s->name, s->old);
		else
			var_unset(st, s->name);
		free(s->name);
		free(s->old);
	}
	free(c->saved);
	c->saved = NULL;
	c->nsaved = 0;
	c->scap = 0;
	free(c->active);
	free(c->desc);
	c->active = NULL;
	c->desc = NULL;
	c->nvars = 0;
}

static void announce(enum msg id, const char *name, int count)
{
	char buf[FLOW_NAME_MAX + 64];

	if (count >= 0)
		snprintf(buf, sizeof(buf), "%s, %s: %d", name, tr(M_CTX_UNIT), count);
	else
		snprintf(buf, sizeof(buf), "%s", name);
	say(stdout, id, buf);
}

static int activate(struct state *st, const char *name, int show)
{
	struct profile p;
	struct ctxstate *c = &st->ctx;
	int rc = profile_open(st, name, &p, 1);
	int i;

	if (rc != 0) {
		if (rc != ENOENT && rc != ENOTDIR) {
			char dir[PATH_MAX];

			profile_dir(dir, sizeof(dir));
			say(stderr, M_WARN_PROFILE_READ, dir);
		}
		return rc;
	}
	if (c->active) {
		if (show)
			announce(M_CTX_DEACTIVATED, c->active, -1);
		deactivate(st);
	}
	for (i = 0; i < p.nvars; i++) {
		const struct pvar *v = &p.vars[i];
		const char *old = var_get(st, v->name);
		char *val = expand_value(st, v->value, v->literal);
		char *final;
		struct ctxsaved *s;

		if (!val)
			val = xstrdup("");
		if (c->nsaved == c->scap) {
			c->scap = c->scap ? c->scap * 2 : 8;
			c->saved = xrealloc(c->saved, (size_t)c->scap * sizeof(*c->saved));
		}
		s = &c->saved[c->nsaved++];
		s->name = xstrdup(v->name);
		s->was_set = old != NULL;
		s->old = old ? xstrdup(old) : NULL;
		if (v->prepend && old && *old) {
			size_t n = strlen(val) + strlen(old) + 2;

			final = xmalloc(n);
			snprintf(final, n, "%s:%s", val, old);
			free(val);
		} else {
			final = val;
		}
		var_export(st, v->name, final);
		free(final);
	}
	c->active = xstrdup(name);
	c->desc = p.desc ? xstrdup(p.desc) : NULL;
	c->nvars = p.nvars;
	if (show)
		announce(M_CTX_ACTIVATED, name, p.nvars);
	profile_free(&p);
	return 0;
}

void context_auto(struct state *st)
{
	char cwd[PATH_MAX];
	char *best;
	struct ctxstate *c = &st->ctx;

	if (!st->cfg.context || c->pinned)
		return;
	if (!getcwd(cwd, sizeof(cwd)))
		return;
	best = profile_best(st, cwd);
	if (!best) {
		if (c->active) {
			if (st->interactive)
				announce(M_CTX_DEACTIVATED, c->active, -1);
			deactivate(st);
		}
		return;
	}
	if (!c->active || strcmp(c->active, best) != 0)
		activate(st, best, st->interactive);
	free(best);
}

void context_free(struct state *st)
{
	struct ctxstate *c = &st->ctx;
	int i;

	for (i = 0; i < c->nsaved; i++) {
		free(c->saved[i].name);
		free(c->saved[i].old);
	}
	free(c->saved);
	free(c->active);
	free(c->desc);
	memset(c, 0, sizeof(*c));
}

static int ctx_list(struct state *st)
{
	struct strv names = { NULL, 0, 0 };
	char dir[PATH_MAX];
	int i;
	int shown = 0;

	profile_names(&names);
	for (i = 0; i < names.n; i++) {
		struct profile p;
		char line[PATH_MAX * 2];
		size_t pos;
		int k;

		if (profile_open(st, names.v[i], &p, 0) != 0)
			continue;
		if (!shown++)
			say(stdout, M_CTX_LIST_HEAD, NULL);
		pos = (size_t)snprintf(line, sizeof(line), "%c %-20s %s: %d  %s:",
				       st->ctx.active && strcmp(st->ctx.active, p.name) == 0 ? '*' : ' ',
				       p.name, tr(M_CTX_UNIT), p.nvars, tr(M_CTX_MATCH));
		for (k = 0; k < p.nmatch && pos + 1 < sizeof(line); k++)
			pos += (size_t)snprintf(line + pos, sizeof(line) - pos, "%s%s", k ? ", " : " ",
						p.match[k]);
		say(stdout, M_LINE, line);
		profile_free(&p);
	}
	strv_free(&names);
	if (!shown) {
		if (profile_dir(dir, sizeof(dir)) != 0)
			snprintf(dir, sizeof(dir), "~/.config/kryntal/profiles");
		say(stdout, M_CTX_LIST_NONE, dir);
	}
	return 0;
}

static void ctx_git(struct state *st, int color, struct gitinfo *g, char *out, size_t n)
{
	struct promptcfg pc = st->cfg.pc;
	char tail[160] = "";
	size_t pos = 0;
	const char *on = color ? "\033[32m" : "";
	const char *warn = color ? "\033[33m" : "";
	const char *off = color ? "\033[0m" : "";
	char head[GIT_BRANCH_MAX + 64];

	pc.git = 1;
	snprintf(pc.git_dirty, sizeof(pc.git_dirty), "*");
	snprintf(pc.git_staged, sizeof(pc.git_staged), "+");
	snprintf(pc.git_untracked, sizeof(pc.git_untracked), "?");
	if (pc.git_timeout < 2000)
		pc.git_timeout = 2000;
	if (!git_info(&pc, g)) {
		snprintf(out, n, "%s", tr(M_CTX_NOREPO));
		return;
	}
	if (g->detached) {
		char fmt[GIT_BRANCH_MAX + 64];
		const char *t = tr(M_CTX_DETACHED);
		const char *ph = strstr(t, "{}");

		if (ph)
			snprintf(fmt, sizeof(fmt), "%.*s%s%s", (int)(ph - t), t, g->branch, ph + 2);
		else
			snprintf(fmt, sizeof(fmt), "%s", g->branch);
		snprintf(head, sizeof(head), "%s", fmt);
	} else {
		snprintf(head, sizeof(head), "%s", g->branch);
	}
	if (!g->status_ok) {
		snprintf(out, n, "%s  (%s)", head, tr(M_CTX_GIT_UNKNOWN));
		return;
	}
	if (!g->dirty && !g->staged && !g->untracked) {
		snprintf(out, n, "%s  %s%s%s", head, on, tr(M_CTX_CLEAN), off);
		return;
	}
	if (g->dirty)
		pos += (size_t)snprintf(tail + pos, sizeof(tail) - pos, "%s%s", pos ? ", " : "",
					tr(M_CTX_DIRTY));
	if (g->staged)
		pos += (size_t)snprintf(tail + pos, sizeof(tail) - pos, "%s%s", pos ? ", " : "",
					tr(M_CTX_STAGED));
	if (g->untracked)
		pos += (size_t)snprintf(tail + pos, sizeof(tail) - pos, "%s%s", pos ? ", " : "",
					tr(M_CTX_UNTRACKED));
	snprintf(out, n, "%s  %s%s%s", head, warn, tail, off);
}

static int ctx_show(struct state *st)
{
	struct gitinfo g;
	char cwd[PATH_MAX];
	char gitline[GIT_BRANCH_MAX + 256];
	char line[PATH_MAX * 2 + 64];
	const char *root;
	const char *base;
	int color = prompt_color_ok();
	struct ctxstate *c = &st->ctx;

	if (!getcwd(cwd, sizeof(cwd)))
		snprintf(cwd, sizeof(cwd), "?");
	ctx_git(st, color, &g, gitline, sizeof(gitline));
	root = g.found && g.root[0] ? g.root : cwd;
	base = strrchr(root, '/');
	base = base && base[1] ? base + 1 : root;
	snprintf(line, sizeof(line), "%s (%s)", base, root);
	say(stdout, M_CTX_PROJECT, line);
	say(stdout, M_CTX_DIR, cwd);
	say(stdout, M_CTX_GIT, gitline);
	if (c->active) {
		snprintf(line, sizeof(line), "%s (%s)%s%s", c->active,
			 tr(c->pinned ? M_CTX_MANUAL : M_CTX_AUTO), c->desc ? " - " : "",
			 c->desc ? c->desc : "");
		say(stdout, M_CTX_PROFILE, line);
		if (c->nsaved > 0) {
			size_t pos = 0;
			int i;

			line[0] = '\0';
			for (i = 0; i < c->nsaved && i < CTX_NAMES_SHOWN; i++)
				pos += (size_t)snprintf(line + pos, sizeof(line) - pos, "%s%s", i ? ", " : "",
							c->saved[i].name);
			if (c->nsaved > CTX_NAMES_SHOWN)
				snprintf(line + pos, sizeof(line) - pos, ", ...");
			say(stdout, M_CTX_VARS, line);
		}
	} else {
		snprintf(line, sizeof(line), "%s", tr(c->pinned || !st->cfg.context ? M_CTX_DISABLED : M_CTX_NONE));
		say(stdout, M_CTX_PROFILE, line);
	}
	say(stdout, M_CTX_RECENT, NULL);
	fflush(stdout);
	if (hist_print_recent(&st->hist, CTX_RECENT, "  ", color) == 0)
		printf("  %s\n", tr(M_CTX_NONE));
	return 0;
}

int context_builtin(struct state *st, int argc, char **argv)
{
	if (argc == 1)
		return ctx_show(st);
	if (argc == 2 && strcmp(argv[1], "list") == 0)
		return ctx_list(st);
	if (argc == 2 && strcmp(argv[1], "auto") == 0) {
		st->ctx.pinned = 0;
		st->cfg.context = 1;
		context_auto(st);
		say(stdout, M_CTX_AUTO_ON, NULL);
		return 0;
	}
	if (argc == 2 && strcmp(argv[1], "off") == 0) {
		if (st->ctx.active)
			announce(M_CTX_DEACTIVATED, st->ctx.active, -1);
		deactivate(st);
		st->ctx.pinned = 1;
		say(stdout, M_CTX_OFF_SET, NULL);
		return 0;
	}
	if (argc == 3 && strcmp(argv[1], "use") == 0) {
		int rc;

		if (!flow_name_valid(argv[2])) {
			say(stderr, M_ERR_CTX_NAME, argv[2]);
			return 2;
		}
		rc = activate(st, argv[2], 1);
		if (rc == ENOENT || rc == ENOTDIR) {
			say(stderr, M_ERR_CTX_NF, argv[2]);
			return 1;
		}
		if (rc != 0)
			return 1;
		st->ctx.pinned = 1;
		return 0;
	}
	say(stderr, M_ERR_CTX_USAGE, NULL);
	return 2;
}
