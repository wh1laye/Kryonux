#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "kryntal.h"

struct builtin {
	const char *name;
	int (*fn)(struct state *, int, char **);
};

static void err_with(enum msg id, const char *name, int err)
{
	char buf[PATH_MAX + 128];

	snprintf(buf, sizeof(buf), "%s: %s", name, strerror(err));
	say(stderr, id, buf);
}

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
	say(stdout, M_HELP_ECHO, NULL);
	say(stdout, M_HELP_LANG, NULL);
	say(stdout, M_HELP_CONFIG, NULL);
	say(stdout, M_HELP_VERSION, NULL);
	say(stdout, M_HELP_TAIL, NULL);
	return 0;
}

static int bi_exit(struct state *st, int argc, char **argv)
{
	if (argc > 2) {
		say(stderr, M_ERR_EXIT_ARGS, NULL);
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
		say(stderr, M_ERR_EXIT_ARGS, NULL);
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
		say(stderr, M_ERR_EXIT_ARGS, NULL);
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
	{ "echo", bi_echo },
	{ "lang", bi_lang },
	{ "config", bi_config },
	{ "version", bi_version },
};

static int run_external(struct cmd *c)
{
	pid_t pid;
	int ws;

	fflush(NULL);
	pid = fork();
	if (pid < 0) {
		say(stderr, M_ERR_FORK, strerror(errno));
		return 1;
	}
	if (pid == 0) {
		signal(SIGINT, SIG_DFL);
		signal(SIGQUIT, SIG_DFL);
		signal(SIGTSTP, SIG_DFL);
		signal(SIGTTIN, SIG_DFL);
		signal(SIGTTOU, SIG_DFL);
		execvp(c->argv[0], c->argv);
		if (errno == ENOENT || errno == ENOTDIR)
			say(stderr, M_ERR_NOT_FOUND, c->argv[0]);
		else
			err_with(M_ERR_EXEC, c->argv[0], errno);
		_exit(errno == ENOENT || errno == ENOTDIR ? 127 : 126);
	}
	while (waitpid(pid, &ws, 0) < 0) {
		if (errno != EINTR)
			return 1;
	}
	if (WIFEXITED(ws))
		return WEXITSTATUS(ws);
	if (WIFSIGNALED(ws)) {
		if (WTERMSIG(ws) == SIGINT)
			fputc('\n', stdout);
		return 128 + WTERMSIG(ws);
	}
	return 1;
}

int run_command(struct state *st, struct cmd *c)
{
	size_t i;

	if (c->argc == 0)
		return st->status;
	for (i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++) {
		if (strcmp(c->argv[0], builtins[i].name) == 0) {
			st->status = builtins[i].fn(st, c->argc, c->argv);
			fflush(NULL);
			return st->status;
		}
	}
	st->status = run_external(c);
	return st->status;
}
