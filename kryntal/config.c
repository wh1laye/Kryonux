#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "kryntal.h"

static void add_issue(struct config *c, enum msg id, int line)
{
	if (c->nissues < ISSUES_MAX) {
		c->issues[c->nissues].id = id;
		c->issues[c->nissues].line = line;
		c->nissues++;
	}
}

static const char *home_dir(void)
{
	const char *h = getenv("HOME");
	struct passwd *pw;

	if (h && *h)
		return h;
	pw = getpwuid(getuid());
	return pw && pw->pw_dir && *pw->pw_dir ? pw->pw_dir : NULL;
}

static int default_path(char *buf, size_t n)
{
	const char *p = getenv("KRYNTAL_CONFIG");
	const char *x;
	const char *h;
	int len;

	if (p && *p)
		len = snprintf(buf, n, "%s", p);
	else if ((x = getenv("XDG_CONFIG_HOME")) && *x == '/')
		len = snprintf(buf, n, "%s/kryntal/config", x);
	else if ((h = home_dir()))
		len = snprintf(buf, n, "%s/.config/kryntal/config", h);
	else
		return -1;
	return len < 0 || (size_t)len >= n ? -1 : 0;
}

static char *unquote(char *v)
{
	size_t n = strlen(v);

	if (n >= 2 && (v[0] == '"' || v[0] == '\'') && v[n - 1] == v[0]) {
		v[n - 1] = '\0';
		return v + 1;
	}
	return v;
}

static void apply(struct config *c, char *key, char *val, int line)
{
	enum lang l;

	val = unquote(val);
	if (strcasecmp(key, "lang") == 0) {
		if (lang_parse(val, &l) == 0) {
			c->lang = l;
			c->has_lang = 1;
		} else {
			add_issue(c, M_WARN_CFG_VALUE, line);
		}
	} else if (strcasecmp(key, "prompt") == 0) {
		if (*val && strlen(val) < sizeof(c->prompt))
			snprintf(c->prompt, sizeof(c->prompt), "%s", val);
		else
			add_issue(c, M_WARN_CFG_VALUE, line);
	} else {
		add_issue(c, M_WARN_CFG_KEY, line);
	}
}

void config_init(struct config *c)
{
	memset(c, 0, sizeof(*c));
	c->lang = LANG_EN;
	snprintf(c->prompt, sizeof(c->prompt), "%s", DEFAULT_PROMPT);
}

void config_load(struct config *c)
{
	FILE *f;
	char *buf = NULL;
	size_t cap = 0;
	int line = 0;

	config_init(c);
	if (default_path(c->path, sizeof(c->path)) != 0) {
		c->path[0] = '\0';
		return;
	}
	f = fopen(c->path, "r");
	if (!f) {
		if (errno != ENOENT && errno != ENOTDIR)
			add_issue(c, M_WARN_CFG_READ, 0);
		return;
	}
	c->found = 1;
	while (getline(&buf, &cap, f) != -1) {
		char *s = trim(buf);
		char *eq;
		char *key;

		line++;
		if (!*s || *s == '#' || *s == ';')
			continue;
		eq = strchr(s, '=');
		if (!eq) {
			add_issue(c, M_WARN_CFG_SYNTAX, line);
			continue;
		}
		*eq = '\0';
		key = trim(s);
		if (!*key) {
			add_issue(c, M_WARN_CFG_SYNTAX, line);
			continue;
		}
		apply(c, key, trim(eq + 1), line);
	}
	free(buf);
	fclose(f);
}

void config_report(const struct config *c)
{
	char where[PATH_MAX + 16];
	int i;

	for (i = 0; i < c->nissues; i++) {
		if (c->issues[i].line > 0)
			snprintf(where, sizeof(where), "%s:%d", c->path,
				 c->issues[i].line);
		else
			snprintf(where, sizeof(where), "%s", c->path);
		say(stderr, c->issues[i].id, where);
	}
}
