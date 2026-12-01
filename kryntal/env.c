#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

extern char **environ;

static int id_start(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int id_char(char c)
{
	return id_start(c) || (c >= '0' && c <= '9');
}

size_t name_len(const char *s)
{
	size_t n = 0;

	if (!id_start(s[0]))
		return 0;
	while (id_char(s[n]))
		n++;
	return n;
}

int name_valid(const char *s)
{
	size_t n = name_len(s);

	return n > 0 && s[n] == '\0';
}

static void xsetenv(const char *name, const char *value)
{
	if (setenv(name, value, 1) != 0)
		die_nomem();
}

static struct var *var_find(struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->nvars; i++) {
		if (strcmp(st->vars[i].name, name) == 0)
			return &st->vars[i];
	}
	return NULL;
}

static struct var *var_add(struct state *st, const char *name)
{
	struct var *e;

	if (st->nvars == st->vcap) {
		st->vcap = st->vcap ? st->vcap * 2 : 16;
		st->vars = xrealloc(st->vars, (size_t)st->vcap * sizeof(*st->vars));
	}
	e = &st->vars[st->nvars++];
	e->name = xstrdup(name);
	e->value = NULL;
	e->exported = 0;
	return e;
}

const char *var_get(struct state *st, const char *name)
{
	const char *v = getenv(name);
	struct var *e;

	if (v)
		return v;
	e = var_find(st, name);
	return e ? e->value : NULL;
}

void var_assign(struct state *st, const char *name, const char *value)
{
	struct var *e = var_find(st, name);

	if (getenv(name) || (e && e->exported)) {
		xsetenv(name, value);
		if (e) {
			free(e->value);
			e->value = NULL;
		}
		return;
	}
	if (!e)
		e = var_add(st, name);
	free(e->value);
	e->value = xstrdup(value);
}

void var_export(struct state *st, const char *name, const char *value)
{
	struct var *e = var_find(st, name);

	if (value) {
		xsetenv(name, value);
		if (e) {
			free(e->value);
			e->value = NULL;
			e->exported = 1;
		}
		return;
	}
	if (e && e->value) {
		xsetenv(name, e->value);
		free(e->value);
		e->value = NULL;
		e->exported = 1;
		return;
	}
	if (getenv(name))
		return;
	if (!e)
		e = var_add(st, name);
	e->exported = 1;
}

void var_unset(struct state *st, const char *name)
{
	struct var *e = var_find(st, name);

	unsetenv(name);
	if (!e)
		return;
	free(e->name);
	free(e->value);
	st->nvars--;
	memmove(e, e + 1, (size_t)(st->vars + st->nvars - e) * sizeof(*e));
}

void vars_free(struct state *st)
{
	int i;

	for (i = 0; i < st->nvars; i++) {
		free(st->vars[i].name);
		free(st->vars[i].value);
	}
	free(st->vars);
	st->vars = NULL;
	st->nvars = 0;
	st->vcap = 0;
}

void env_print(void)
{
	char **e;

	for (e = environ; e && *e; e++) {
		if (strchr(*e, '='))
			puts(*e);
	}
}

static int cmp_line(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static char *quote_entry(const char *entry)
{
	const char *eq = strchr(entry, '=');
	size_t nlen = (size_t)(eq - entry);
	size_t vlen = strlen(eq + 1);
	char *out = xmalloc(nlen + vlen * 2 + 4);
	char *w = out;
	const char *p;

	memcpy(w, entry, nlen);
	w += nlen;
	*w++ = '=';
	*w++ = '"';
	for (p = eq + 1; *p; p++) {
		if (*p == '"' || *p == '\\' || *p == '$' || *p == '`')
			*w++ = '\\';
		*w++ = *p;
	}
	*w++ = '"';
	*w = '\0';
	return out;
}

void export_print(struct state *st)
{
	char **lines;
	int n = 0;
	int cap = st->nvars + 1;
	int i;
	char **e;

	for (e = environ; e && *e; e++)
		cap++;
	lines = xmalloc((size_t)cap * sizeof(*lines));
	for (e = environ; e && *e; e++) {
		if (strchr(*e, '='))
			lines[n++] = quote_entry(*e);
	}
	for (i = 0; i < st->nvars; i++) {
		if (st->vars[i].exported && !st->vars[i].value)
			lines[n++] = xstrdup(st->vars[i].name);
	}
	qsort(lines, (size_t)n, sizeof(*lines), cmp_line);
	for (i = 0; i < n; i++) {
		printf("export %s\n", lines[i]);
		free(lines[i]);
	}
	free(lines);
}
