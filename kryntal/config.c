#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "kryntal.h"

void config_add_issue(struct config *c, enum msg id, int line, int theme)
{
	if (c->nissues < ISSUES_MAX) {
		c->issues[c->nissues].id = id;
		c->issues[c->nissues].line = line;
		c->issues[c->nissues].theme = theme;
		c->nissues++;
	}
}

static void add_issue(struct config *c, enum msg id, int line)
{
	config_add_issue(c, id, line, 0);
}

const char *home_dir(void)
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

static int parse_bool(const char *v, int *out)
{
	if (strcasecmp(v, "on") == 0 || strcasecmp(v, "yes") == 0 ||
	    strcasecmp(v, "true") == 0 || strcmp(v, "1") == 0) {
		*out = 1;
		return 0;
	}
	if (strcasecmp(v, "off") == 0 || strcasecmp(v, "no") == 0 ||
	    strcasecmp(v, "false") == 0 || strcmp(v, "0") == 0) {
		*out = 0;
		return 0;
	}
	return -1;
}

static void apply(struct config *c, char *key, char *val, int line)
{
	int b;

	enum lang l;

	val = unquote(val);
	if (strcasecmp(key, "lang") == 0) {
		if (lang_parse(val, &l) == 0) {
			c->lang = l;
			c->has_lang = 1;
		} else {
			add_issue(c, M_WARN_CFG_VALUE, line);
		}
	} else if (strcasecmp(key, "highlight") == 0) {
		if (parse_bool(val, &b) == 0)
			c->highlight = b;
		else
			add_issue(c, M_WARN_CFG_VALUE, line);
	} else if (strcasecmp(key, "theme") == 0) {
		if (theme_name_valid(val)) {
			snprintf(c->pc.theme, sizeof(c->pc.theme), "%s", val);
			c->pc.theme_line = line;
		} else {
			add_issue(c, M_WARN_CFG_VALUE, line);
		}
	} else if (strcasecmp(key, "context") == 0) {
		if (parse_bool(val, &b) == 0)
			c->context = b;
		else
			add_issue(c, M_WARN_CFG_VALUE, line);
	} else if (strcasecmp(key, "recovery") == 0) {
		if (parse_bool(val, &b) == 0)
			c->recovery = b;
		else
			add_issue(c, M_WARN_CFG_VALUE, line);
	} else if (strcasecmp(key, "suggest") == 0) {
		if (parse_bool(val, &b) == 0)
			c->suggest = b;
		else
			add_issue(c, M_WARN_CFG_VALUE, line);
	} else {
		int r = prompt_cfg_key(c, key, val);

		if (r < 0)
			add_issue(c, M_WARN_CFG_KEY, line);
		else if (r > 0)
			add_issue(c, M_WARN_CFG_VALUE, line);
	}
}

void config_init(struct config *c)
{
	memset(c, 0, sizeof(*c));
	c->lang = LANG_EN;
	c->highlight = 1;
	c->suggest = 1;
	c->context = 1;
	c->recovery = 1;
	prompt_cfg_init(c);
}

static void add_def(struct config *c, enum def_kind kind, int line, char *text)
{
	if (c->ndefs == c->dcap) {
		c->dcap = c->dcap ? c->dcap * 2 : 8;
		c->defs = xrealloc(c->defs, (size_t)c->dcap * sizeof(*c->defs));
	}
	c->defs[c->ndefs].kind = kind;
	c->defs[c->ndefs].line = line;
	c->defs[c->ndefs].text = text;
	c->ndefs++;
}

static int alias_split(const char *text, char **name, char **value)
{
	const char *eq = strchr(text, '=');
	char *n;
	char *v;
	char *tv;

	if (!eq)
		return -1;
	v = xstrndup(text, (size_t)(eq - text));
	n = xstrdup(trim(v));
	free(v);
	if (!alias_valid(n)) {
		free(n);
		return -1;
	}
	v = xstrdup(eq + 1);
	tv = unquote(trim(v));
	*value = xstrdup(tv);
	free(v);
	*name = n;
	return 0;
}

static int is_alias_line(const char *s)
{
	return strncmp(s, "alias", 5) == 0 && (s[5] == ' ' || s[5] == '\t');
}

static int is_flow_line(const char *s)
{
	return strncmp(s, "flow", 4) == 0 && (s[4] == ' ' || s[4] == '\t');
}

static int flow_header(const char *s, char *name, size_t n, int *bad)
{
	const char *p = s + 4;
	size_t len;

	while (*p == ' ' || *p == '\t')
		p++;
	len = strcspn(p, " \t{");
	*bad = 0;
	if (len == 0 || len >= n) {
		*bad = 1;
		name[0] = '\0';
	} else {
		memcpy(name, p, len);
		name[len] = '\0';
		if (!flow_name_valid(name))
			*bad = 1;
	}
	p += len;
	while (*p == ' ' || *p == '\t')
		p++;
	return p[0] == '{' && p[1] == '\0';
}

static void flow_append(char **buf, size_t *len, const char *s)
{
	size_t sl = strlen(s);

	*buf = xrealloc(*buf, *len + sl + 2);
	(*buf)[(*len)++] = '\n';
	memcpy(*buf + *len, s, sl + 1);
	*len += sl;
}

void config_load(struct config *c)
{
	char *flowbuf = NULL;
	size_t flowlen = 0;
	int inflow = 0;
	int flowline = 0;
	int flowbad = 0;

	FILE *f;
	char *buf = NULL;
	size_t cap = 0;
	struct feed acc = { NULL, 0, 0 };
	int accline = 0;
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
		char *raw = xstrdup(buf);
		size_t rl = strlen(raw);
		char *s;
		char *eq;
		char *key;
		struct fn_info fi;
		enum fn_scan fs;

		while (rl > 0 && (raw[rl - 1] == '\n' || raw[rl - 1] == '\r'))
			raw[--rl] = '\0';
		line++;
		if (inflow) {
			s = trim(buf);
			if (strcmp(s, "}") == 0) {
				if (flowbad)
					add_issue(c, M_WARN_CFG_SYNTAX, flowline);
				else
					add_def(c, DEF_FLOW, flowline, flowbuf);
				if (flowbad)
					free(flowbuf);
				flowbuf = NULL;
				flowlen = 0;
				inflow = 0;
			} else if (*s && *s != '#' && *s != ';' && !flowbad) {
				flow_append(&flowbuf, &flowlen, s);
			}
			free(raw);
			continue;
		}
		if (acc.len == 0) {
			s = trim(buf);
			if (!*s || *s == '#' || *s == ';') {
				free(raw);
				continue;
			}
			if (is_flow_line(s)) {
				char fname[FLOW_NAME_MAX];
				int bad;

				if (!flow_header(s, fname, sizeof(fname), &bad)) {
					char *one = flow_inline_def(s);

					if (one)
						add_def(c, DEF_FLOW, line, one);
					else
						add_issue(c, M_WARN_CFG_SYNTAX, line);
				} else {
					inflow = 1;
					flowline = line;
					flowbad = bad;
					flowlen = strlen(fname);
					flowbuf = xstrdup(fname);
				}
				free(raw);
				continue;
			}
			if (is_alias_line(s)) {
				char *an;
				char *av;

				if (alias_split(s + 5, &an, &av) != 0) {
					add_issue(c, M_WARN_CFG_SYNTAX, line);
				} else {
					add_def(c, DEF_ALIAS, line, xstrdup(s + 5));
					free(an);
					free(av);
				}
				free(raw);
				continue;
			}
		}
		if (acc.len == 0)
			accline = line;
		{
			size_t al = acc.len;
			size_t need = al + rl + 2;

			if (need > acc.cap) {
				acc.cap = need * 2;
				acc.buf = xrealloc(acc.buf, acc.cap);
			}
			if (al > 0)
				acc.buf[acc.len++] = '\n';
			memcpy(acc.buf + acc.len, raw, rl);
			acc.len += rl;
			acc.buf[acc.len] = '\0';
		}
		free(raw);
		fs = fn_scan(acc.buf, &fi);
		if (fs == FN_INCOMPLETE)
			continue;
		if (fs == FN_DONE) {
			const char *r = fi.rest;

			if (*r == ';')
				r++;
			while (*r == ' ' || *r == '\t')
				r++;
			if (*r && *r != '#')
				add_issue(c, M_WARN_CFG_SYNTAX, accline);
			else
				add_def(c, DEF_FUNC, accline, xstrdup(acc.buf));
			fn_info_free(&fi);
			feed_reset(&acc);
			continue;
		}
		if (fs == FN_BAD) {
			add_issue(c, M_WARN_CFG_SYNTAX, accline);
			feed_reset(&acc);
			continue;
		}
		s = xstrdup(trim(acc.buf));
		feed_reset(&acc);
		eq = strchr(s, '=');
		key = eq ? (*eq = '\0', trim(s)) : NULL;
		if (!key || !*key)
			add_issue(c, M_WARN_CFG_SYNTAX, line);
		else
			apply(c, key, trim(eq + 1), line);
		free(s);
	}
	if (inflow) {
		add_issue(c, M_WARN_CFG_SYNTAX, flowline);
		free(flowbuf);
	}
	if (acc.len > 0)
		add_issue(c, M_WARN_CFG_SYNTAX, accline);
	feed_free(&acc);
	free(buf);
	fclose(f);
	if (c->pc.theme[0]) {
		int rc = theme_resolve(c);

		if (rc != 0) {
			if (rc == -1)
				add_issue(c, M_WARN_THEME_MISSING, c->pc.theme_line);
			c->pc.theme[0] = '\0';
			theme_clear(&c->pc);
		}
	}
}

void config_free(struct config *c)
{
	int i;

	for (i = 0; i < c->ndefs; i++)
		free(c->defs[i].text);
	free(c->defs);
	c->defs = NULL;
	c->ndefs = 0;
	c->dcap = 0;
}

void config_apply(struct state *st)
{
	int i;

	for (i = 0; i < st->cfg.ndefs; i++) {
		const struct cfgdef *d = &st->cfg.defs[i];

		if (d->kind == DEF_ALIAS) {
			char *an;
			char *av;

			if (alias_split(d->text, &an, &av) == 0) {
				alias_set(st, an, av);
				free(an);
				free(av);
			}
		} else if (d->kind == DEF_FUNC) {
			struct fn_info fi;

			if (fn_scan(d->text, &fi) == FN_DONE) {
				func_define(st, fi.name, fi.body);
				fn_info_free(&fi);
			}
		}
	}
}

void config_report_from(const struct config *c, int first)
{
	char where[PATH_MAX + 16];
	int i;

	for (i = first; i < c->nissues; i++) {
		const char *path = c->issues[i].theme ? c->pc.td.path : c->path;

		if (c->issues[i].line > 0)
			snprintf(where, sizeof(where), "%s:%d", path, c->issues[i].line);
		else
			snprintf(where, sizeof(where), "%s", path);
		say(stderr, c->issues[i].id, where);
	}
}

void config_report(const struct config *c)
{
	config_report_from(c, 0);
}
