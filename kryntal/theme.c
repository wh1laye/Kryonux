#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#ifndef THEMES_SYSDIR
#define THEMES_SYSDIR "/usr/local/share/kryntal/themes"
#endif

#define THEME_EXT ".theme"
#define THEME_LINE_MAX 4096
#define THEME_LINES_MAX 1024

enum { TS_BUILTIN, TS_SYSTEM, TS_USER };

struct tent {
	char name[THEME_NAME_MAX];
	int src;
};

struct tlist {
	struct tent *v;
	int n;
	int cap;
};

int theme_name_valid(const char *name)
{
	size_t i;
	size_t n;

	if (!name)
		return 0;
	n = strlen(name);
	if (n == 0 || n >= THEME_NAME_MAX || name[0] == '.')
		return 0;
	for (i = 0; i < n; i++) {
		char c = name[i];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
		      c == '-' || c == '_' || c == '.'))
			return 0;
	}
	return 1;
}

void theme_clear(struct promptcfg *p)
{
	memset(&p->td, 0, sizeof(p->td));
}

static int user_dir(char *buf, size_t n)
{
	const char *e = getenv("KRYNTAL_THEMES");
	const char *x;
	const char *h;
	int r;

	if (e && *e)
		r = snprintf(buf, n, "%s", e);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		r = snprintf(buf, n, "%s/kryntal/themes", x);
	else if ((h = home_dir()) && *h)
		r = snprintf(buf, n, "%s/.config/kryntal/themes", h);
	else
		return -1;
	return (r < 0 || (size_t)r >= n) ? -1 : 0;
}

static int find_file(const char *dir, const char *name, char *path, size_t n)
{
	struct stat sb;
	int r = snprintf(path, n, "%s/%s%s", dir, name, THEME_EXT);

	if (r < 0 || (size_t)r >= n)
		return -1;
	if (stat(path, &sb) != 0 || !S_ISREG(sb.st_mode))
		return -1;
	return 0;
}

static char *unq(char *v)
{
	size_t n = strlen(v);

	if (n >= 2 && ((v[0] == '"' && v[n - 1] == '"') || (v[0] == '\'' && v[n - 1] == '\''))) {
		v[n - 1] = '\0';
		return v + 1;
	}
	return v;
}

static int load_file(struct config *c, struct themedata *t, const char *path)
{
	FILE *f = fopen(path, "r");
	char *line = NULL;
	size_t cap = 0;
	ssize_t len;
	int lineno = 0;
	int r;

	if (!f) {
		config_add_issue(c, M_WARN_THEME_READ, c->pc.theme_line, 0);
		return -2;
	}
	r = snprintf(t->path, sizeof(t->path), "%s", path);
	(void)r;
	r = snprintf(t->name, sizeof(t->name), "%s", c->pc.theme);
	(void)r;
	while ((len = getline(&line, &cap, f)) >= 0) {
		char *s;
		char *eq;
		char *key;
		int rc;

		if (++lineno > THEME_LINES_MAX)
			break;
		if (len > THEME_LINE_MAX) {
			config_add_issue(c, M_WARN_CFG_SYNTAX, lineno, 1);
			continue;
		}
		s = trim(line);
		if (*s == '\0' || *s == '#' || *s == ';')
			continue;
		eq = strchr(s, '=');
		if (!eq) {
			config_add_issue(c, M_WARN_CFG_SYNTAX, lineno, 1);
			continue;
		}
		*eq = '\0';
		key = trim(s);
		if (*key == '\0') {
			config_add_issue(c, M_WARN_CFG_SYNTAX, lineno, 1);
			continue;
		}
		rc = prompt_theme_key(t, key, unq(trim(eq + 1)));
		if (rc < 0)
			config_add_issue(c, M_WARN_CFG_KEY, lineno, 1);
		else if (rc > 0)
			config_add_issue(c, M_WARN_CFG_VALUE, lineno, 1);
	}
	free(line);
	fclose(f);
	c->pc.td = *t;
	return 0;
}

int theme_resolve(struct config *c)
{
	struct promptcfg *p = &c->pc;
	struct themedata t;
	char dir[PATH_MAX];
	char path[PATH_MAX];
	const char *pal;
	int r;

	if (!theme_name_valid(p->theme))
		return -1;
	memset(&t, 0, sizeof(t));
	if (user_dir(dir, sizeof(dir)) == 0 && find_file(dir, p->theme, path, sizeof(path)) == 0)
		return load_file(c, &t, path);
	if (find_file(THEMES_SYSDIR, p->theme, path, sizeof(path)) == 0)
		return load_file(c, &t, path);
	pal = prompt_palette_name(p->theme);
	if (!pal)
		return -1;
	r = snprintf(t.name, sizeof(t.name), "%s", p->theme);
	(void)r;
	r = snprintf(t.palette, sizeof(t.palette), "%s", pal);
	(void)r;
	t.has_palette = 1;
	p->td = t;
	return 0;
}

static void tl_add(struct tlist *l, const char *name, int src)
{
	int i;

	for (i = 0; i < l->n; i++) {
		if (strcmp(l->v[i].name, name) == 0)
			return;
	}
	if (l->n == l->cap) {
		l->cap = l->cap ? l->cap * 2 : 32;
		l->v = xrealloc(l->v, (size_t)l->cap * sizeof(*l->v));
	}
	memset(&l->v[l->n], 0, sizeof(l->v[l->n]));
	memcpy(l->v[l->n].name, name, strlen(name));
	l->v[l->n].src = src;
	l->n++;
}

static void tl_scan(struct tlist *l, const char *dir, int src)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	size_t el = strlen(THEME_EXT);

	if (!d)
		return;
	while ((e = readdir(d)) != NULL) {
		size_t n = strlen(e->d_name);
		char name[THEME_NAME_MAX];
		char path[PATH_MAX];
		struct stat sb;
		int r;

		if (n <= el || n - el >= THEME_NAME_MAX || strcmp(e->d_name + n - el, THEME_EXT) != 0)
			continue;
		memcpy(name, e->d_name, n - el);
		name[n - el] = '\0';
		if (!theme_name_valid(name))
			continue;
		r = snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
		if (r < 0 || (size_t)r >= sizeof(path))
			continue;
		if (stat(path, &sb) != 0 || !S_ISREG(sb.st_mode))
			continue;
		tl_add(l, name, src);
	}
	closedir(d);
}

static int tl_cmp(const void *a, const void *b)
{
	return strcmp(((const struct tent *)a)->name, ((const struct tent *)b)->name);
}

static void tl_collect(struct tlist *l)
{
	char dir[PATH_MAX];
	size_t i;

	memset(l, 0, sizeof(*l));
	if (user_dir(dir, sizeof(dir)) == 0)
		tl_scan(l, dir, TS_USER);
	tl_scan(l, THEMES_SYSDIR, TS_SYSTEM);
	for (i = 0; i < prompt_palette_count(); i++)
		tl_add(l, prompt_palette_at(i), TS_BUILTIN);
	if (l->n > 1)
		qsort(l->v, (size_t)l->n, sizeof(*l->v), tl_cmp);
}

int theme_list(const struct config *c)
{
	struct tlist l;
	int i;

	tl_collect(&l);
	say(stdout, M_THEME_HEAD, NULL);
	for (i = 0; i < l.n; i++) {
		const struct tent *e = &l.v[i];
		enum msg lab = e->src == TS_USER ? M_THEME_SRC_USER :
			       e->src == TS_SYSTEM ? M_THEME_SRC_SYSTEM : M_THEME_SRC_BUILTIN;
		int active = c->pc.theme[0] && strcmp(c->pc.theme, e->name) == 0;
		char buf[THEME_NAME_MAX + 64];
		int r = snprintf(buf, sizeof(buf), "%c %-16s (%s)", active ? '*' : ' ', e->name, tr(lab));

		(void)r;
		say(stdout, M_CFG_LINE, buf);
	}
	free(l.v);
	return 0;
}

char *theme_names(void)
{
	struct tlist l;
	size_t total = 1;
	char *out;
	char *w;
	int i;

	tl_collect(&l);
	for (i = 0; i < l.n; i++)
		total += strlen(l.v[i].name) + 1;
	out = xmalloc(total);
	w = out;
	for (i = 0; i < l.n; i++) {
		size_t n = strlen(l.v[i].name);

		if (i > 0)
			*w++ = ' ';
		memcpy(w, l.v[i].name, n);
		w += n;
	}
	*w = '\0';
	free(l.v);
	return out;
}
