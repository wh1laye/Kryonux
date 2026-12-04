#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

extern char **environ;

struct exrow {
	char *name;
	char *val;
};

static int name_first(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int name_rest(char c)
{
	return name_first(c) || (c >= '0' && c <= '9');
}

size_t name_len(const char *s)
{
	size_t n = 0;

	if (!name_first(s[0]))
		return 0;
	while (name_rest(s[n]))
		n++;
	return n;
}

int name_valid(const char *s)
{
	size_t n = name_len(s);

	return n > 0 && s[n] == '\0';
}

static int vfind(const struct state *st, const char *name)
{
	int i;

	for (i = 0; i < st->nvars; i++) {
		if (strcmp(st->vars[i].name, name) == 0)
			return i;
	}
	return -1;
}

static void vadd(struct state *st, const char *name, const char *value, int exported)
{
	struct var *v;

	if (st->nvars == st->vcap) {
		st->vcap = st->vcap ? st->vcap * 2 : 16;
		st->vars = xrealloc(st->vars, (size_t)st->vcap * sizeof(*st->vars));
	}
	v = &st->vars[st->nvars++];
	v->name = xstrdup(name);
	v->value = value ? xstrdup(value) : NULL;
	v->exported = exported;
}

static void put_env(const char *name, const char *value)
{
	if (setenv(name, value, 1) != 0)
		die_nomem();
}

const char *var_get(struct state *st, const char *name)
{
	int i = vfind(st, name);

	if (i >= 0 && !st->vars[i].exported)
		return st->vars[i].value;
	return getenv(name);
}

void var_assign(struct state *st, const char *name, const char *value)
{
	int i = vfind(st, name);

	if (i >= 0) {
		if (st->vars[i].exported) {
			put_env(name, value);
		} else {
			free(st->vars[i].value);
			st->vars[i].value = xstrdup(value);
		}
		return;
	}
	if (getenv(name)) {
		put_env(name, value);
		return;
	}
	vadd(st, name, value, 0);
}

void var_restore(struct state *st, const char *name, const char *old)
{
	int i = vfind(st, name);

	if (old) {
		var_assign(st, name, old);
		return;
	}
	if (i >= 0 && st->vars[i].exported)
		unsetenv(name);
	else
		var_unset(st, name);
}

void var_export(struct state *st, const char *name, const char *value)
{
	int i = vfind(st, name);

	if (value) {
		put_env(name, value);
		if (i >= 0) {
			free(st->vars[i].value);
			st->vars[i].value = NULL;
			st->vars[i].exported = 1;
		}
		return;
	}
	if (i >= 0) {
		if (!st->vars[i].exported) {
			if (st->vars[i].value)
				put_env(name, st->vars[i].value);
			free(st->vars[i].value);
			st->vars[i].value = NULL;
			st->vars[i].exported = 1;
		}
		return;
	}
	if (!getenv(name))
		vadd(st, name, NULL, 1);
}

void var_unset(struct state *st, const char *name)
{
	int i = vfind(st, name);

	if (i >= 0) {
		free(st->vars[i].name);
		free(st->vars[i].value);
		memmove(&st->vars[i], &st->vars[i + 1],
			(size_t)(st->nvars - i - 1) * sizeof(*st->vars));
		st->nvars--;
	}
	unsetenv(name);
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

	for (e = environ; e && *e; e++)
		puts(*e);
}

static int cmp_row(const void *a, const void *b)
{
	const struct exrow *x = a;
	const struct exrow *y = b;

	return strcmp(x->name, y->name);
}

static void row_add(struct exrow **rows, int *n, int *cap, char *name, char *val)
{
	if (*n == *cap) {
		*cap = *cap ? *cap * 2 : 64;
		*rows = xrealloc(*rows, (size_t)*cap * sizeof(**rows));
	}
	(*rows)[*n].name = name;
	(*rows)[*n].val = val;
	(*n)++;
}

void export_print(struct state *st)
{
	struct exrow *rows = NULL;
	int n = 0;
	int cap = 0;
	int i;
	char **e;

	for (e = environ; e && *e; e++) {
		const char *eq = strchr(*e, '=');
		size_t nl;

		if (!eq)
			continue;
		nl = (size_t)(eq - *e);
		if (nl == 0 || name_len(*e) != nl)
			continue;
		row_add(&rows, &n, &cap, xstrndup(*e, nl), (char *)(eq + 1));
	}
	for (i = 0; i < st->nvars; i++) {
		if (st->vars[i].exported && !getenv(st->vars[i].name))
			row_add(&rows, &n, &cap, xstrdup(st->vars[i].name), NULL);
	}
	if (n > 1)
		qsort(rows, (size_t)n, sizeof(*rows), cmp_row);
	for (i = 0; i < n; i++) {
		const char *p;

		if (!rows[i].val) {
			printf("export %s\n", rows[i].name);
		} else {
			printf("export %s=\"", rows[i].name);
			for (p = rows[i].val; *p; p++) {
				if (*p == '"' || *p == '\\' || *p == '$' || *p == '`')
					fputc('\\', stdout);
				fputc(*p, stdout);
			}
			puts("\"");
		}
		free(rows[i].name);
	}
	free(rows);
}

void local_declare(struct state *st, const char *name, const char *value)
{
	struct frame *f;
	int i;
	int fresh;

	if (st->nframes == 0)
		return;
	f = &st->frames[st->nframes - 1];
	for (i = 0; i < f->nlocals; i++) {
		if (strcmp(f->locals[i].name, name) == 0)
			break;
	}
	fresh = i == f->nlocals;
	if (fresh) {
		const char *cur = var_get(st, name);
		int vi = vfind(st, name);
		struct localvar *lv;

		if (f->nlocals == f->lcap) {
			f->lcap = f->lcap ? f->lcap * 2 : 4;
			f->locals = xrealloc(f->locals, (size_t)f->lcap * sizeof(*f->locals));
		}
		lv = &f->locals[f->nlocals++];
		lv->name = xstrdup(name);
		lv->old = cur ? xstrdup(cur) : NULL;
		lv->was_set = cur != NULL;
		lv->was_exported = vi >= 0 ? st->vars[vi].exported : getenv(name) != NULL;
	}
	if (value)
		var_assign(st, name, value);
	else if (fresh)
		var_unset(st, name);
}

void frame_release_locals(struct state *st, struct frame *f)
{
	int i;

	for (i = f->nlocals - 1; i >= 0; i--) {
		struct localvar *lv = &f->locals[i];

		var_unset(st, lv->name);
		if (lv->was_set) {
			if (lv->was_exported)
				var_export(st, lv->name, lv->old);
			else
				var_assign(st, lv->name, lv->old);
		}
		free(lv->name);
		free(lv->old);
	}
	free(f->locals);
	f->locals = NULL;
	f->nlocals = 0;
	f->lcap = 0;
}

const char *pos_get(struct state *st, int n)
{
	if (n == 0)
		return st->arg0 ? st->arg0 : "kryntal";
	if (n < 0)
		return NULL;
	if (st->nframes > 0) {
		const struct frame *f = &st->frames[st->nframes - 1];

		return n < f->argc ? f->argv[n] : NULL;
	}
	return n <= st->sargc ? st->sargv[n - 1] : NULL;
}

int pos_count(struct state *st)
{
	if (st->nframes > 0)
		return st->frames[st->nframes - 1].argc - 1;
	return st->sargc;
}
