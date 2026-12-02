#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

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

static void submit(struct state *st, struct feed *fd, struct feed *acc, const char *text)
{
	struct timespec t0;
	struct timespec t1;
	long wall = 0;
	long ms;
	int rec = st->interactive;

	if (acc->len == 0) {
		if (!getcwd(st->cmd_cwd, sizeof(st->cmd_cwd)))
			st->cmd_cwd[0] = '\0';
		recovery_reset(st);
		recovery_tail_reset(st);
		st->line_runs = st->runs;
	}
	feed_add(acc, text);
	if (rec) {
		wall = (long)time(NULL);
		clock_gettime(CLOCK_MONOTONIC, &t0);
	}
	feed_line(st, fd, text);
	if (fd->len > 0)
		return;
	if (rec) {
		clock_gettime(CLOCK_MONOTONIC, &t1);
		ms = ((long)t1.tv_sec - (long)t0.tv_sec) * 1000L +
		     (t1.tv_nsec - t0.tv_nsec) / 1000000L;
		if (ms < 0)
			ms = 0;
		st->last_ms = ms;
	}
	recovery_status(st);
	recovery_line_done(st, acc->buf, st->runs != st->line_runs);
	if (rec)
		hist_add(&st->hist, acc->buf, wall, ms, st->status);
	feed_reset(acc);
}

int repl_run(struct state *st)
{
	char *line = NULL;
	size_t cap = 0;
	struct feed fd = { NULL, 0, 0 };
	struct feed acc = { NULL, 0, 0 };
	int use_edit = 0;
	int eof = 0;
	int color = 0;
	char *pbuf = NULL;

	if (st->interactive) {
		install_signals();
		hist_load(&st->hist);
		use_edit = edit_usable();
		color = prompt_color_ok();
	}
	while (!st->quit && !eof) {
		const char *prompt;
		ssize_t n;

		free(pbuf);
		pbuf = NULL;
		if (st->interactive)
			pbuf = prompt_render(st, fd.len > 0 ? st->cfg.pc.cont : st->cfg.prompt, color);
		prompt = pbuf ? pbuf : "";

		if (use_edit) {
			char *typed = NULL;

			fflush(stdout);
			switch (edit_readline(st, prompt, &typed)) {
			case EDIT_LINE:
				submit(st, &fd, &acc, typed);
				free(typed);
				fflush(stdout);
				continue;
			case EDIT_INTR:
				feed_reset(&fd);
				feed_reset(&acc);
				continue;
			case EDIT_EOF:
				feed_end(st, &fd);
				eof = 1;
				continue;
			default:
				use_edit = 0;
				break;
			}
		}
		if (st->interactive) {
			fputs(prompt, stdout);
			fflush(stdout);
		}
		got_int = 0;
		errno = 0;
		n = getline(&line, &cap, stdin);
		if (n < 0) {
			if (errno == EINTR && got_int) {
				clearerr(stdin);
				feed_reset(&fd);
				feed_reset(&acc);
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
		submit(st, &fd, &acc, line);
		fflush(stdout);
	}
	feed_free(&fd);
	feed_free(&acc);
	free(pbuf);
	free(line);
	return st->status;
}
