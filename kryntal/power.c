#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "kryntal.h"

static int power_spawn(char **av)
{
	pid_t pid;
	int status = 0;

	fflush(NULL);
	pid = fork();
	if (pid < 0)
		return 1;
	if (pid == 0) {
		signal(SIGINT, SIG_DFL);
		signal(SIGQUIT, SIG_DFL);
		signal(SIGTSTP, SIG_DFL);
		execv(av[0], av);
		_exit(127);
	}
	while (waitpid(pid, &status, 0) < 0)
		if (errno != EINTR)
			return 1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

static int locate(const char *name, char *out, size_t n)
{
	static const char *const dirs[] = { "/usr/sbin", "/sbin", "/usr/bin", "/bin" };
	size_t i;

	if (path_find_exec(name, out, n))
		return 1;
	for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
		snprintf(out, n, "%s/%s", dirs[i], name);
		if (access(out, X_OK) == 0)
			return 1;
	}
	return 0;
}

static int power_run(const char *name, const char *rc_flag, const char *ctl, const char *state)
{
	char tool[4096];
	char root[4096];
	char script[64];
	char *av[8];
	const char *dry = getenv("KRYNTAL_POWER_DRYRUN");
	int n = 0;
	int i;

	if (geteuid() != 0) {
		if (locate("doas", root, sizeof(root)) || locate("sudo", root, sizeof(root)))
			av[n++] = root;
	}
	if (rc_flag && locate("openrc-shutdown", tool, sizeof(tool))) {
		av[n++] = tool;
		av[n++] = (char *)rc_flag;
		av[n++] = (char *)"now";
	} else if (locate("loginctl", tool, sizeof(tool))) {
		av[n++] = tool;
		av[n++] = (char *)ctl;
	} else if (state) {
		snprintf(script, sizeof(script), "echo %s > /sys/power/state", state);
		av[n++] = (char *)"/bin/sh";
		av[n++] = (char *)"-c";
		av[n++] = script;
	} else if (locate(name, tool, sizeof(tool))) {
		av[n++] = tool;
	} else {
		say(stderr, M_ERR_POWER, name);
		return 127;
	}
	av[n] = NULL;
	if (dry && *dry) {
		for (i = 0; i < n; i++) {
			const char *base = strrchr(av[i], '/');

			printf("%s%s", i ? " " : "", base && i + 1 < n && av[i][0] == '/' ? base + 1 : av[i]);
		}
		putchar('\n');
		return 0;
	}
	sync();
	return power_spawn(av);
}

static int no_args(int argc, const char *name)
{
	if (argc == 1)
		return 1;
	say(stderr, M_ERR_ARGS, name);
	return 0;
}

int bi_reboot(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argv;
	return no_args(argc, "reboot") ? power_run("reboot", "-r", "reboot", NULL) : 2;
}

int bi_poweroff(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argv;
	return no_args(argc, "poweroff") ? power_run("poweroff", "-p", "poweroff", NULL) : 2;
}

int bi_halt(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argv;
	return no_args(argc, "halt") ? power_run("halt", "-H", "halt", NULL) : 2;
}

int bi_suspend(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argv;
	return no_args(argc, "suspend") ? power_run("suspend", NULL, "suspend", "mem") : 2;
}

int bi_hibernate(struct state *st, int argc, char **argv)
{
	(void)st;
	(void)argv;
	return no_args(argc, "hibernate") ? power_run("hibernate", NULL, "hibernate", "disk") : 2;
}
