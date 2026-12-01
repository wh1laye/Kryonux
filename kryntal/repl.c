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

int run_line_plain(struct state *st, const char *line)
{
	struct list l;
	char tok[64];
	int rc = list_parse(line, &l, tok, sizeof(tok));

	switch (rc) {
	case PARSE_OK:
		run_list(st, &l);
		list_free(&l);
		return st->status;
	case PARSE_QUOTE:
		say(stderr, M_ERR_QUOTE, NULL);
		break;
	case PARSE_TOO_MANY:
		say(stderr, M_ERR_TOO_MANY, NULL);
		break;
	case PARSE_TOKEN:
		say(stderr, M_ERR_TOKEN, tok);
		break;
	case PARSE_FD:
		say(stderr, M_ERR_BADFD, tok);
		break;
	default:
		say(stderr, M_ERR_EOL, NULL);
		break;
	}
	st->status = 2;
	return st->status;
}

int run_line(struct state *st, const char *line)
{
	char *exp = alias_expand_line(st, line);

	run_line_plain(st, exp);
	free(exp);
	return st->status;
}

int repl_run(struct state *st)
{
	char *line = NULL;
	size_t cap = 0;
	struct feed fd = { NULL, 0, 0 };

	if (st->interactive)
		install_signals();
	while (!st->quit) {
		ssize_t n;

		if (st->interactive) {
			fputs(fd.len > 0 ? CONT_PROMPT : st->cfg.prompt, stdout);
			fflush(stdout);
		}
		got_int = 0;
		errno = 0;
		n = getline(&line, &cap, stdin);
		if (n < 0) {
			if (errno == EINTR && got_int) {
				clearerr(stdin);
				feed_reset(&fd);
				if (st->interactive)
					fputc('\n', stdout);
				continue;
			}
			if (st->interactive)
				fputc('\n', stdout);
			feed_end(st, &fd);
			break;
		}
		if (n > 0 && line[n - 1] == '\n')
			line[n - 1] = '\0';
		feed_line(st, &fd, line);
		fflush(stdout);
	}
	feed_free(&fd);
	free(line);
	return st->status;
}
