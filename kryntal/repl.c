#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "kryntal.h"

static volatile sig_atomic_t got_int;

static void on_int(int sig)
{
	(void)sig;
	got_int = 1;
}

static void install_signals(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof(sa));
	sigemptyset(&sa.sa_mask);
	sa.sa_handler = on_int;
	sigaction(SIGINT, &sa, NULL);
	signal(SIGQUIT, SIG_IGN);
	signal(SIGTSTP, SIG_IGN);
	signal(SIGTTIN, SIG_IGN);
	signal(SIGTTOU, SIG_IGN);
}

int run_line(struct state *st, const char *line)
{
	struct cmd c;
	int rc = cmd_parse(line, &c);

	if (rc == -1) {
		say(stderr, M_ERR_QUOTE, NULL);
		st->status = 2;
		return st->status;
	}
	if (rc == -2) {
		say(stderr, M_ERR_TOO_MANY, NULL);
		st->status = 2;
		return st->status;
	}
	run_command(st, &c);
	cmd_free(&c);
	return st->status;
}

int repl_run(struct state *st)
{
	char *line = NULL;
	size_t cap = 0;

	if (st->interactive)
		install_signals();
	while (!st->quit) {
		ssize_t n;

		if (st->interactive) {
			fputs(st->cfg.prompt, stdout);
			fflush(stdout);
		}
		got_int = 0;
		errno = 0;
		n = getline(&line, &cap, stdin);
		if (n < 0) {
			if (errno == EINTR && got_int) {
				clearerr(stdin);
				if (st->interactive)
					fputc('\n', stdout);
				continue;
			}
			if (st->interactive)
				fputc('\n', stdout);
			break;
		}
		if (n > 0 && line[n - 1] == '\n')
			line[n - 1] = '\0';
		run_line(st, line);
		fflush(stdout);
	}
	free(line);
	return st->status;
}
