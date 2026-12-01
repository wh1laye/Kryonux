#ifndef KRYNTAL_H
#define KRYNTAL_H

#include <limits.h>
#include <stdio.h>

#include "messages.h"

#define KRYNTAL_VERSION "0.0.1"
#define DEFAULT_PROMPT "kryntal> "
#define PROMPT_MAX 128
#define ISSUES_MAX 16
#define ARGS_MAX 256

enum lang { LANG_EN, LANG_RU, LANG_COUNT };
enum lang_src { SRC_DEFAULT, SRC_CONFIG, SRC_ENV, SRC_CLI, SRC_SESSION };

#define X_ID(id, en, ru) id,
enum msg { MESSAGES(X_ID) M_COUNT };
#undef X_ID

struct issue {
	enum msg id;
	int line;
};

struct config {
	char path[PATH_MAX];
	int found;
	int has_lang;
	enum lang lang;
	char prompt[PROMPT_MAX];
	struct issue issues[ISSUES_MAX];
	int nissues;
};

struct state {
	struct config cfg;
	enum lang_src src;
	int status;
	int quit;
	int interactive;
};

struct cmd {
	char *argv[ARGS_MAX + 1];
	int argc;
};

const char *tr(enum msg id);
void say(FILE *f, enum msg id, const char *arg);
void lang_set(enum lang l);
enum lang lang_get(void);
int lang_parse(const char *s, enum lang *out);
const char *lang_name(enum lang l);
const char *src_name(enum lang_src s);

void config_init(struct config *c);
void config_load(struct config *c);
void config_report(const struct config *c);

int cmd_parse(const char *line, struct cmd *c);
void cmd_free(struct cmd *c);

int run_command(struct state *st, struct cmd *c);
int run_line(struct state *st, const char *line);
int repl_run(struct state *st);

char *trim(char *s);
void die_nomem(void);
void *xmalloc(size_t n);

#endif
