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

static int bi_help(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argc;
	(void)argv;
	say(stdout, M_HELP_HEAD, NULL);
	say(stdout, M_HELP_HELP, NULL);
	say(stdout, M_HELP_EXIT, NULL);
	say(stdout, M_HELP_CD, NULL);
	say(stdout, M_HELP_PWD, NULL);
	say(stdout, M_HELP_EXPORT, NULL);
	say(stdout, M_HELP_UNSET, NULL);
	say(stdout, M_HELP_ENV, NULL);
	say(stdout, M_HELP_ECHO, NULL);
	say(stdout, M_HELP_LANG, NULL);
	say(stdout, M_HELP_CONFIG, NULL);
	say(stdout, M_HELP_VERSION, NULL);
	say(stdout, M_HELP_TAIL, NULL);
	say(stdout, M_HELP_SYNTAX, NULL);
	return 0;
}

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

	(void)st;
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
		err_with(M_ERR_CD, target, errno);
		return 1;
	}
	set_pwd(have_old ? old : NULL);
	if (back) {
		char cwd[PATH_MAX];

		if (getcwd(cwd, sizeof(cwd)))
			printf("%s\n", cwd);
	}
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

	if (i < argc && strcmp(argv[i], "-v") == 0)
		i++;
	if (i < argc && strcmp(argv[i], "--") == 0)
		i++;
	for (; i < argc; i++) {
		char label[PATH_MAX + 32];

		if (argv[i][0] == '-' && argv[i][1]) {
			snprintf(label, sizeof(label), "unset %s", argv[i]);
			say(stderr, M_ERR_BADOPT, label);
			return 2;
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

static const struct builtin builtins[] = {
	{ "help", bi_help },
	{ "exit", bi_exit },
	{ "cd", bi_cd },
	{ "pwd", bi_pwd },
	{ "export", bi_export },
	{ "unset", bi_unset },
	{ "env", bi_env },
	{ "echo", bi_echo },
	{ "lang", bi_lang },
	{ "config", bi_config },
	{ "version", bi_version },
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
