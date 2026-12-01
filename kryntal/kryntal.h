#ifndef KRYNTAL_H
#define KRYNTAL_H

#include <limits.h>
#include <stddef.h>
#include <stdio.h>

#include "messages.h"

#define KRYNTAL_VERSION "0.0.1"
#define DEFAULT_PROMPT "kryntal> "
#define PROMPT_MAX 128
#define ISSUES_MAX 16
#define ARGS_MAX 256
#define PIPE_MAX 128
#define FD_MAX 255
#define FD_SAVE_BASE 256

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

struct var {
	char *name;
	char *value;
	int exported;
};

struct state {
	struct config cfg;
	enum lang_src src;
	int status;
	int quit;
	int interactive;
	struct var *vars;
	int nvars;
	int vcap;
};

struct strv {
	char **v;
	int n;
	int cap;
};

enum redir_kind { R_IN, R_OUT, R_APPEND, R_DUP };

struct redir {
	enum redir_kind kind;
	int fd;
	int dupfd;
	char *target;
};

struct simple {
	char **words;
	int nwords;
	int wcap;
	struct redir *redirs;
	int nredirs;
	int rcap;
};

struct pipeline {
	struct simple *cmds;
	int ncmds;
	int ccap;
};

enum conn { CONN_SEQ, CONN_AND, CONN_OR };

struct item {
	struct pipeline pl;
	enum conn conn;
};

struct list {
	struct item *items;
	int n;
	int cap;
};

enum parse_err {
	PARSE_OK = 0,
	PARSE_QUOTE,
	PARSE_TOO_MANY,
	PARSE_TOKEN,
	PARSE_EOL,
	PARSE_FD
};

typedef int (*builtin_fn)(struct state *, int, char **);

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

int list_parse(const char *line, struct list *l, char *errtok, size_t errsz);
void list_free(struct list *l);

int expand_fields(struct state *st, const char *raw, struct strv *out);
char *expand_assign(struct state *st, const char *raw);

size_t name_len(const char *s);
int name_valid(const char *s);
const char *var_get(struct state *st, const char *name);
void var_assign(struct state *st, const char *name, const char *value);
void var_export(struct state *st, const char *name, const char *value);
void var_unset(struct state *st, const char *name);
void vars_free(struct state *st);
void env_print(void);
void export_print(struct state *st);

builtin_fn builtin_find(const char *name, int argc);

int run_list(struct state *st, const struct list *l);
int run_line(struct state *st, const char *line);
int repl_run(struct state *st);

char *trim(char *s);
void die_nomem(void);
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
void strv_push(struct strv *s, char *str);
void strv_free(struct strv *s);
void err_with(enum msg id, const char *name, int err);

#endif
