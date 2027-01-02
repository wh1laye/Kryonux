#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

struct builtin {
	const char *name;
	builtin_fn fn;
};

static int bi_exit(struct state *st, int argc, char **argv)
{
	if (argc > 2) {
		say(stderr, M_ERR_ARGS, "exit");
		return 1;
	}
	if (argc == 2) {
		char *end;
		long v;

		errno = 0;
		v = strtol(argv[1], &end, 10);
		if (errno || end == argv[1] || *end) {
			say(stderr, M_ERR_EXIT_NUM, argv[1]);
			st->status = 2;
			st->quit = 1;
			return 2;
		}
		st->status = (int)(v & 0xff);
	}
	st->quit = 1;
	return st->status;
}

static void set_pwd(const char *old)
{
	char cwd[PATH_MAX];

	if (old)
		setenv("OLDPWD", old, 1);
	if (getcwd(cwd, sizeof(cwd)))
		setenv("PWD", cwd, 1);
}

static int bi_cd(struct state *st, int argc, char **argv)
{
	const char *target;
	char old[PATH_MAX];
	int have_old = getcwd(old, sizeof(old)) != NULL;
	int back = 0;

	if (argc > 2) {
		say(stderr, M_ERR_ARGS, "cd");
		return 1;
	}
	if (argc == 1) {
		target = getenv("HOME");
		if (!target || !*target) {
			say(stderr, M_ERR_CD_NOHOME, NULL);
			return 1;
		}
	} else if (strcmp(argv[1], "-") == 0) {
		target = getenv("OLDPWD");
		if (!target || !*target) {
			say(stderr, M_ERR_CD_NOOLD, NULL);
			return 1;
		}
		back = 1;
	} else {
		target = argv[1];
	}
	if (chdir(target) != 0) {
		int e = errno;

		err_with(M_ERR_CD, target, e);
		recovery_path_fail(st, target, e, PU_CD);
		return 1;
	}
	set_pwd(have_old ? old : NULL);
	if (back) {
		char cwd[PATH_MAX];

		if (getcwd(cwd, sizeof(cwd)))
			printf("%s\n", cwd);
	}
	context_auto(st);
	return 0;
}

static int bi_pwd(struct state *st, int argc, char **argv)
{
	char cwd[PATH_MAX];

	(void)st;
	(void)argc;
	(void)argv;
	if (!getcwd(cwd, sizeof(cwd))) {
		say(stderr, M_ERR_PWD, strerror(errno));
		return 1;
	}
	printf("%s\n", cwd);
	return 0;
}

static int bi_export(struct state *st, int argc, char **argv)
{
	int i = 1;
	int rc = 0;

	if (argc == 1 || (argc == 2 && strcmp(argv[1], "-p") == 0)) {
		export_print(st);
		return 0;
	}
	if (strcmp(argv[1], "--") == 0)
		i++;
	for (; i < argc; i++) {
		const char *a = argv[i];
		const char *eq = strchr(a, '=');
		char *name;
		char label[PATH_MAX + 32];

		if (a[0] == '-' && a[1]) {
			snprintf(label, sizeof(label), "export %s", a);
			say(stderr, M_ERR_BADOPT, label);
			return 2;
		}
		name = xstrndup(a, eq ? (size_t)(eq - a) : strlen(a));
		if (!name_valid(name)) {
			snprintf(label, sizeof(label), "export: '%s'", a);
			say(stderr, M_ERR_IDENT, label);
			rc = 1;
		} else {
			var_export(st, name, eq ? eq + 1 : NULL);
		}
		free(name);
	}
	return rc;
}

static int bi_unset(struct state *st, int argc, char **argv)
{
	int i = 1;
	int rc = 0;
	int funcs = 0;

	for (; i < argc; i++) {
		if (strcmp(argv[i], "-v") == 0) {
			funcs = 0;
		} else if (strcmp(argv[i], "-f") == 0) {
			funcs = 1;
		} else {
			break;
		}
	}
	if (i < argc && strcmp(argv[i], "--") == 0)
		i++;
	for (; i < argc; i++) {
		char label[PATH_MAX + 32];

		if (argv[i][0] == '-' && argv[i][1]) {
			snprintf(label, sizeof(label), "unset %s", argv[i]);
			say(stderr, M_ERR_BADOPT, label);
			return 2;
		}
		if (funcs) {
			func_remove(st, argv[i]);
			continue;
		}
		if (!name_valid(argv[i])) {
			snprintf(label, sizeof(label), "unset: '%s'", argv[i]);
			say(stderr, M_ERR_IDENT, label);
			rc = 1;
			continue;
		}
		var_unset(st, argv[i]);
	}
	return rc;
}

static int cmp_alias(const void *a, const void *b)
{
	const struct alias *x = a;
	const struct alias *y = b;

	return strcmp(x->name, y->name);
}

static void alias_print(const struct alias *a)
{
	const char *p;

	printf("alias %s='", a->name);
	for (p = a->value; *p; p++) {
		if (*p == '\'')
			fputs("'\\''", stdout);
		else
			fputc(*p, stdout);
	}
	puts("'");
}

static int bi_alias(struct state *st, int argc, char **argv)
{
	int i = 1;
	int rc = 0;

	if (i < argc && strcmp(argv[i], "-p") == 0)
		i++;
	if (i < argc && strcmp(argv[i], "--") == 0)
		i++;
	if (i >= argc) {
		struct alias *copy;
		int k;

		if (st->naliases == 0)
			return 0;
		copy = xmalloc((size_t)st->naliases * sizeof(*copy));
		memcpy(copy, st->aliases, (size_t)st->naliases * sizeof(*copy));
		qsort(copy, (size_t)st->naliases, sizeof(*copy), cmp_alias);
		for (k = 0; k < st->naliases; k++)
			alias_print(&copy[k]);
		free(copy);
		return 0;
	}
	for (; i < argc; i++) {
		const char *eq = strchr(argv[i], '=');

		if (eq) {
			char *name = xstrndup(argv[i], (size_t)(eq - argv[i]));

			if (alias_set(st, name, eq + 1) != 0) {
				say(stderr, M_ERR_ALIAS_NAME, name);
				rc = 1;
			}
			free(name);
		} else {
			const char *v = alias_get(st, argv[i]);

			if (v) {
				struct alias one;

				one.name = argv[i];
				one.value = (char *)v;
				alias_print(&one);
			} else {
				say(stderr, M_ERR_ALIAS_NF, argv[i]);
				rc = 1;
			}
		}
	}
	return rc;
}

static int bi_unalias(struct state *st, int argc, char **argv)
{
	int i = 1;
	int rc = 0;

	if (i < argc && strcmp(argv[i], "-a") == 0) {
		alias_clear(st);
		return 0;
	}
	if (i < argc && strcmp(argv[i], "--") == 0)
		i++;
	if (i >= argc) {
		say(stderr, M_ERR_UNALIAS_USAGE, NULL);
		return 2;
	}
	for (; i < argc; i++) {
		if (alias_remove(st, argv[i]) != 0) {
			say(stderr, M_ERR_UNALIAS_NF, argv[i]);
			rc = 1;
		}
	}
	return rc;
}

static int bi_return(struct state *st, int argc, char **argv)
{
	int code = st->status;

	if (argc > 2) {
		say(stderr, M_ERR_ARGS, "return");
		return 1;
	}
	if (st->nframes == 0) {
		say(stderr, M_ERR_RETURN, NULL);
		return 1;
	}
	if (argc == 2) {
		char *end;
		long v;

		errno = 0;
		v = strtol(argv[1], &end, 10);
		if (errno || end == argv[1] || *end) {
			say(stderr, M_ERR_RETURN_NUM, argv[1]);
			code = 2;
		} else {
			code = (int)(v & 0xff);
		}
	}
	st->status = code;
	st->returning = 1;
	return code;
}

static int bi_local(struct state *st, int argc, char **argv)
{
	int i;
	int rc = 0;

	if (st->nframes == 0) {
		say(stderr, M_ERR_LOCAL, NULL);
		return 1;
	}
	for (i = 1; i < argc; i++) {
		const char *eq = strchr(argv[i], '=');
		char *name = xstrndup(argv[i], eq ? (size_t)(eq - argv[i]) : strlen(argv[i]));

		if (!name_valid(name)) {
			char label[PATH_MAX + 32];

			snprintf(label, sizeof(label), "local: '%s'", argv[i]);
			say(stderr, M_ERR_IDENT, label);
			rc = 1;
		} else {
			local_declare(st, name, eq ? eq + 1 : NULL);
		}
		free(name);
	}
	return rc;
}

static int bi_colon(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argc;
	(void)argv;
	return 0;
}

static int bi_env(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argc;
	(void)argv;
	env_print();
	return 0;
}

static int bi_echo(struct state *st, int argc, char **argv)
{
	int i = 1;
	int newline = 1;

	(void)st;
	if (i < argc && strcmp(argv[i], "-n") == 0) {
		newline = 0;
		i++;
	}
	for (; i < argc; i++) {
		fputs(argv[i], stdout);
		if (i + 1 < argc)
			fputc(' ', stdout);
	}
	if (newline)
		fputc('\n', stdout);
	return 0;
}

static int bi_lang(struct state *st, int argc, char **argv)
{
	enum lang l;

	if (argc > 2) {
		say(stderr, M_ERR_ARGS, "lang");
		return 1;
	}
	if (argc == 1) {
		say(stdout, M_LANG_CURRENT, lang_name(lang_get()));
		return 0;
	}
	if (lang_parse(argv[1], &l) != 0) {
		say(stderr, M_ERR_LANG_UNKNOWN, argv[1]);
		return 1;
	}
	lang_set(l);
	st->src = SRC_SESSION;
	say(stdout, M_LANG_SET, lang_name(l));
	return 0;
}

static int bi_config(struct state *st, int argc, char **argv)
{
	(void)argc;
	(void)argv;
	if (st->cfg.path[0])
		say(stdout, M_CFG_PATH, st->cfg.path);
	if (!st->cfg.found)
		say(stdout, M_CFG_MISSING, NULL);
	say(stdout, M_CFG_LANG, lang_name(lang_get()));
	say(stdout, M_CFG_SRC, src_name(st->src));
	say(stdout, M_CFG_PROMPT, st->cfg.prompt);
	prompt_config_print(&st->cfg);
	say(stdout, M_CFG_HIGHLIGHT, st->cfg.highlight ? "on" : "off");
	say(stdout, M_CFG_SUGGEST, st->cfg.suggest ? "on" : "off");
	say(stdout, M_CFG_CONTEXT, st->cfg.context ? "on" : "off");
	say(stdout, M_CFG_RECOVERY, st->cfg.recovery ? "on" : "off");
	if (st->hist.has_path)
		say(stdout, M_CFG_HISTORY, st->hist.path);
	{
		char num[16];

		snprintf(num, sizeof(num), "%d", st->naliases);
		say(stdout, M_CFG_ALIASES, num);
		snprintf(num, sizeof(num), "%d", st->nfuncs);
		say(stdout, M_CFG_FUNCS, num);
	}
	return 0;
}

static int bi_history(struct state *st, int argc, char **argv)
{
	int limit = 0;

	if (argc > 2) {
		say(stderr, M_ERR_HISTORY_USAGE, NULL);
		return 2;
	}
	if (argc == 2 && strcmp(argv[1], "clear") == 0) {
		int err = hist_clear(&st->hist);

		if (err) {
			err_with(M_ERR_HISTORY_IO, st->hist.path, err);
			return 1;
		}
		return 0;
	}
	if (argc == 2) {
		char *end;
		long v;

		errno = 0;
		v = strtol(argv[1], &end, 10);
		if (errno || end == argv[1] || *end || v < 1 || v > INT_MAX) {
			say(stderr, M_ERR_HISTORY_USAGE, NULL);
			return 2;
		}
		limit = (int)v;
	}
	return hist_print(&st->hist, limit);
}

static int bi_prompt(struct state *st, int argc, char **argv)
{
	int color = 0;
	char *text;

	if (argc > 2 || (argc == 2 && strcmp(argv[1], "-c") != 0)) {
		say(stderr, M_ERR_PROMPT_USAGE, NULL);
		return 2;
	}
	if (argc == 2)
		color = 1;
	else
		color = prompt_color_ok();
	text = prompt_render(st, st->cfg.prompt, color);
	fputs(text, stdout);
	fputc('\n', stdout);
	free(text);
	return 0;
}

static int bi_theme(struct state *st, int argc, char **argv)
{
	struct promptcfg *p = &st->cfg.pc;
	struct themedata old;
	char old_name[THEME_NAME_MAX];
	int old_line;
	int first;
	int rc;

	if (argc > 2) {
		say(stderr, M_ERR_THEME_USAGE, NULL);
		return 2;
	}
	if (argc == 1)
		return theme_list(&st->cfg);
	if (!theme_name_valid(argv[1])) {
		say(stderr, M_ERR_THEME_UNKNOWN, argv[1]);
		return 1;
	}
	old = p->td;
	snprintf(old_name, sizeof(old_name), "%s", p->theme);
	old_line = p->theme_line;
	first = st->cfg.nissues;
	snprintf(p->theme, sizeof(p->theme), "%s", argv[1]);
	p->theme_line = 0;
	rc = theme_resolve(&st->cfg);
	if (rc != 0) {
		p->td = old;
		snprintf(p->theme, sizeof(p->theme), "%s", old_name);
		p->theme_line = old_line;
		st->cfg.nissues = first;
		say(stderr, M_ERR_THEME_UNKNOWN, argv[1]);
		return 1;
	}
	config_report_from(&st->cfg, first);
	st->cfg.nissues = first;
	say(stdout, M_THEME_SET, argv[1]);
	return 0;
}

static int bi_version(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argc;
	(void)argv;
	printf("Kryntal %s\n", KRYNTAL_VERSION);
	return 0;
}

static int bi_type(struct state *st, int argc, char **argv)
{
	char full[PATH_MAX];
	const char *val;
	int rc = 0;
	int i;

	for (i = 1; i < argc; i++) {
		const char *n = argv[i];

		if ((val = alias_get(st, n)) != NULL) {
			say2(stdout, M_HELP_IS_ALIAS, n, val);
		} else if (func_find(st, n)) {
			say(stdout, M_HELP_IS_FUNC, n);
		} else if (builtin_find(n, 1)) {
			say(stdout, M_TYPE_BUILTIN, n);
		} else if (path_find_exec(n, full, sizeof(full))) {
			say2(stdout, M_HELP_IS_EXT, n, full);
		} else {
			say(stderr, M_TYPE_NONE, n);
			rc = 1;
		}
	}
	return rc;
}

static int bi_source(struct state *st, int argc, char **argv)
{
	if (argc < 2) {
		say(stderr, M_HP_SOURCE, NULL);
		return 2;
	}
	return run_source(st, argv[1], argc - 2, argv + 2);
}

static const struct builtin builtins[] = {
	{ "help", help_builtin },
	{ "exit", bi_exit },
	{ "cd", bi_cd },
	{ "pwd", bi_pwd },
	{ "export", bi_export },
	{ "unset", bi_unset },
	{ "env", bi_env },
	{ "alias", bi_alias },
	{ "unalias", bi_unalias },
	{ "return", bi_return },
	{ "local", bi_local },
	{ ":", bi_colon },
	{ "echo", bi_echo },
	{ "lang", bi_lang },
	{ "config", bi_config },
	{ "history", bi_history },
	{ "retry", retry_builtin },
	{ "prompt", bi_prompt },
	{ "theme", bi_theme },
	{ "flow", flow_builtin },
	{ "context", context_builtin },
	{ "version", bi_version },
	{ "type", bi_type },
	{ "reboot", bi_reboot },
	{ "poweroff", bi_poweroff },
	{ "halt", bi_halt },
	{ "suspend", bi_suspend },
	{ "hibernate", bi_hibernate },
	{ "logout", bi_exit },
	{ "source", bi_source },
};

builtin_fn builtin_find(const char *name, int argc)
{
	size_t i;

	for (i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++) {
		if (strcmp(name, builtins[i].name) != 0)
			continue;
		if (strcmp(name, "env") == 0 && argc != 1)
			return NULL;
		return builtins[i].fn;
	}
	return NULL;
}

size_t builtin_count(void)
{
	return sizeof(builtins) / sizeof(builtins[0]);
}

const char *builtin_name(size_t i)
{
	return i < sizeof(builtins) / sizeof(builtins[0]) ? builtins[i].name : NULL;
}
