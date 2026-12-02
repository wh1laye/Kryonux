#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#ifndef THEMES_SYSDIR
#define THEMES_SYSDIR "/usr/local/share/kryntal/themes"
#endif

#define THEME_EXT ".theme"
#define THEME_LINES_MAX 512
#define THEME_MAX 512

enum theme_src { TS_BUILTIN, TS_SYSTEM, TS_USER };

struct theme_entry {
	char name[THEME_NAME_MAX];
	enum theme_src src;
};

int theme_name_valid(const char *name)
{
	size_t i;
	size_t n = strlen(name);

	if (n == 0 || n >= THEME_NAME_MAX - sizeof(THEME_EXT))
		return 0;
	if (name[0] == '.' || name[0] == '-')
		return 0;
	for (i = 0; i < n; i++) {
		char c = name[i];

		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
		      (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'))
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
	int len;

	if (e && *e)
		len = snprintf(buf, n, "%s", e);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(buf, n, "%s/kryntal/themes", x);
	else if ((h = home_dir()))
		len = snprintf(buf, n, "%s/.config/kryntal/themes", h);
	else
		return -1;
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static int sys_dir(char *buf, size_t n)
{
	int len = snprintf(buf, n, "%s", THEMES_SYSDIR);

	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static int theme_path(const char *dir, const char *name, char *buf, size_t n)
{
	struct stat sb;
	int len = snprintf(buf, n, "%s/%s%s", dir, name, THEME_EXT);

	if (len < 0 || (size_t)len >= n)
		return -1;
	if (stat(buf, &sb) != 0 || !S_ISREG(sb.st_mode))
		return -1;
	return 0;
}

static char *strip_quotes(char *v)
{
	size_t n = strlen(v);

	if (n >= 2 && (v[0] == '"' || v[0] == '\'') && v[n - 1] == v[0]) {
		v[n - 1] = '\0';
		return v + 1;
	}
	return v;
}

static void parse_file(struct config *c, FILE *f)
{
	char *buf = NULL;
	size_t cap = 0;
	int line = 0;

	while (line < THEME_LINES_MAX && getline(&buf, &cap, f) != -1) {
		char *s;
		char *eq;
		char *key;
		int r;

		line++;
		s = trim(buf);
		if (!*s || *s == '#' || *s == ';')
			continue;
		eq = strchr(s, '=');
		if (!eq) {
			config_add_issue(c, M_WARN_CFG_SYNTAX, line, 1);
			continue;
		}
		*eq = '\0';
		key = trim(s);
		if (!*key) {
			config_add_issue(c, M_WARN_CFG_SYNTAX, line, 1);
			continue;
		}
		r = prompt_theme_key(&c->pc.td, key, strip_quotes(trim(eq + 1)));
		if (r < 0)
			config_add_issue(c, M_WARN_CFG_KEY, line, 1);
		else if (r > 0)
			config_add_issue(c, M_WARN_CFG_VALUE, line, 1);
	}
	free(buf);
}

int theme_resolve(struct config *c)
{
	struct promptcfg *p = &c->pc;
	char dir[PATH_MAX];
	char path[PATH_MAX];
	const char *pal;
	FILE *f;
	int found = 0;

	theme_clear(p);
	if (!p->theme[0])
		return 0;
	if (user_dir(dir, sizeof(dir)) == 0 && theme_path(dir, p->theme, path, sizeof(path)) == 0)
		found = 1;
	else if (sys_dir(dir, sizeof(dir)) == 0 &&
		 theme_path(dir, p->theme, path, sizeof(path)) == 0)
		found = 1;
	if (found) {
		f = fopen(path, "r");
		if (!f) {
			config_add_issue(c, M_WARN_THEME_READ, p->theme_line, 0);
			return -2;
		}
		snprintf(p->td.name, sizeof(p->td.name), "%s", p->theme);
		snprintf(p->td.path, sizeof(p->td.path), "%s", path);
		parse_file(c, f);
		fclose(f);
		return 0;
	}
	pal = prompt_palette_name(p->theme);
	if (pal) {
		snprintf(p->td.name, sizeof(p->td.name), "%s", p->theme);
		snprintf(p->td.palette, sizeof(p->td.palette), "%s", pal);
		p->td.has_palette = 1;
		return 0;
	}
	return -1;
}

static int entry_cmp(const void *a, const void *b)
{
	const struct theme_entry *x = a;
	const struct theme_entry *y = b;
	int r = strcmp(x->name, y->name);

	if (r)
		return r;
	return (int)y->src - (int)x->src;
}

static void scan_dir(const char *dir, enum theme_src src, struct theme_entry *v, int *n)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d)
		return;
	while ((e = readdir(d)) != NULL && *n < THEME_MAX) {
		size_t len = strlen(e->d_name);
		size_t el = sizeof(THEME_EXT) - 1;
		char name[THEME_NAME_MAX];
		char path[PATH_MAX];

		if (len <= el || strcmp(e->d_name + len - el, THEME_EXT) != 0)
			continue;
		if (len - el >= sizeof(name))
			continue;
		memcpy(name, e->d_name, len - el);
		name[len - el] = '\0';
		if (!theme_name_valid(name))
			continue;
		if (theme_path(dir, name, path, sizeof(path)) != 0)
			continue;
		memcpy(v[*n].name, name, strlen(name) + 1);
		v[*n].src = src;
		(*n)++;
	}
	closedir(d);
}

static int collect(struct theme_entry *v)
{
	char dir[PATH_MAX];
	int n = 0;
	int i;
	int out = 0;
	size_t k;

	for (k = 0; k < prompt_palette_count() && n < THEME_MAX; k++) {
		snprintf(v[n].name, sizeof(v[n].name), "%s", prompt_palette_at(k));
		v[n].src = TS_BUILTIN;
		n++;
	}
	if (sys_dir(dir, sizeof(dir)) == 0)
		scan_dir(dir, TS_SYSTEM, v, &n);
	if (user_dir(dir, sizeof(dir)) == 0)
		scan_dir(dir, TS_USER, v, &n);
	qsort(v, (size_t)n, sizeof(*v), entry_cmp);
	for (i = 0; i < n; i++) {
		if (i > 0 && strcmp(v[i].name, v[i - 1].name) == 0)
			continue;
		v[out++] = v[i];
	}
	return out;
}

int theme_list(const struct config *c)
{
	struct theme_entry *v = xmalloc(sizeof(*v) * THEME_MAX);
	int n = collect(v);
	int i;

	say(stdout, M_THEME_HEAD, NULL);
	for (i = 0; i < n; i++) {
		char line[THEME_NAME_MAX + 64];
		enum msg label;

		label = v[i].src == TS_USER ? M_THEME_SRC_USER :
			v[i].src == TS_SYSTEM ? M_THEME_SRC_SYSTEM : M_THEME_SRC_BUILTIN;
		snprintf(line, sizeof(line), "%c %-16s %s",
			 strcmp(c->pc.theme, v[i].name) == 0 ? '*' : ' ', v[i].name, tr(label));
		say(stdout, M_CFG_LINE, line);
	}
	free(v);
	return 0;
}

char *theme_names(void)
{
	struct theme_entry *v = xmalloc(sizeof(*v) * THEME_MAX);
	int n = collect(v);
	size_t cap = 1;
	size_t len = 0;
	char *out;
	int i;

	for (i = 0; i < n; i++)
		cap += strlen(v[i].name) + 1;
	out = xmalloc(cap);
	out[0] = '\0';
	for (i = 0; i < n; i++)
		len += (size_t)snprintf(out + len, cap - len, "%s%s", len ? " " : "", v[i].name);
	free(v);
	return out;
}
