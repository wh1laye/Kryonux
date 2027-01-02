#ifndef KRYNTAL_H
#define KRYNTAL_H

#include <limits.h>
#include <stddef.h>
#include <stdio.h>

#include "messages.h"

#define KRYNTAL_VERSION "0.0.1"
#define DEFAULT_PROMPT "%{dir}%d%{/}%g%s%T %{state}%p%{/} "
#define CONT_PROMPT "> "
#define PROMPT_MAX 256
#define PROMPT_TEXT_MAX 32
#define PROMPT_COLOR_MAX 48
#define ISSUES_MAX 16
#define THEME_NAME_MAX 64
#define GIT_BRANCH_MAX 256
#define GIT_TIMEOUT_DEFAULT 500
#define ARGS_MAX 256
#define PIPE_MAX 128
#define FD_MAX 255
#define FD_SAVE_BASE 256
#define FUNC_DEPTH_MAX 200
#define SCRIPT_MAX (64 * 1024 * 1024)
#define HIST_MAX 10000
#define HIST_LINE_MAX 16384
#define EDIT_LINE_MAX 65536
#define EDIT_QUERY_MAX 256
#define FLOW_NAME_MAX 64
#define FLOW_STEPS_MAX 1024
#define CTX_RECENT 5
#define FAIL_ARGS_MAX 16
#define NAME_LIMIT 255

enum lang { LANG_EN, LANG_RU, LANG_COUNT };
enum lang_src { SRC_DEFAULT, SRC_CONFIG, SRC_ENV, SRC_CLI, SRC_SESSION };

#define X_ID(id, en, ru) id,
enum msg { MESSAGES(X_ID) M_COUNT };
#undef X_ID

struct issue {
	enum msg id;
	int line;
	int theme;
};

enum def_kind { DEF_ALIAS, DEF_FUNC, DEF_FLOW };

struct cfgdef {
	enum def_kind kind;
	int line;
	char *text;
};

enum pcolor {
	PC_DIR, PC_OK, PC_ERR, PC_TIME, PC_USER, PC_HOST, PC_SEP, PC_DUR,
	PC_GIT, PC_GIT_DIRTY, PC_GIT_STAGED, PC_GIT_UNTRACKED, PC_COUNT
};

struct themedata {
	char name[THEME_NAME_MAX];
	char path[PATH_MAX];
	char palette[PROMPT_TEXT_MAX];
	char color[PC_COUNT][PROMPT_COLOR_MAX];
	unsigned char colorset[PC_COUNT];
	int has_palette;
};

struct promptcfg {
	char cont[PROMPT_MAX];
	char palette[PROMPT_TEXT_MAX];
	char symbol[PROMPT_TEXT_MAX];
	char symbol_error[PROMPT_TEXT_MAX];
	char symbol_root[PROMPT_TEXT_MAX];
	char separator[PROMPT_TEXT_MAX];
	char status_ok[PROMPT_TEXT_MAX];
	char status_error[PROMPT_TEXT_MAX];
	char ellipsis[PROMPT_TEXT_MAX];
	char color[PC_COUNT][PROMPT_COLOR_MAX];
	unsigned char colorset[PC_COUNT];
	int palette_set;
	char theme[THEME_NAME_MAX];
	int theme_line;
	struct themedata td;
	int git;
	long git_timeout;
	int git_max;
	char git_prefix[PROMPT_TEXT_MAX];
	char git_dirty[PROMPT_TEXT_MAX];
	char git_staged[PROMPT_TEXT_MAX];
	char git_untracked[PROMPT_TEXT_MAX];
	char git_clean[PROMPT_TEXT_MAX];
	long duration_min;
	int dir_max;
	int dir_keep;
	int dir_fish;
};

struct config {
	char path[PATH_MAX];
	int found;
	int has_lang;
	enum lang lang;
	char prompt[PROMPT_MAX];
	struct promptcfg pc;
	int highlight;
	int suggest;
	int context;
	int recovery;
	struct issue issues[ISSUES_MAX];
	int nissues;
	struct cfgdef *defs;
	int ndefs;
	int dcap;
};

struct gitinfo {
	int found;
	int status_ok;
	int detached;
	int dirty;
	int staged;
	int untracked;
	char branch[GIT_BRANCH_MAX];
	char root[PATH_MAX];
};

struct var {
	char *name;
	char *value;
	int exported;
};

struct alias {
	char *name;
	char *value;
};

struct func {
	char *name;
	char *body;
};

struct localvar {
	char *name;
	char *old;
	int was_set;
	int was_exported;
};

struct frame {
	char **argv;
	int argc;
	struct localvar *locals;
	int nlocals;
	int lcap;
};

struct hentry {
	long start;
	long ms;
	int status;
	char *cmd;
};

struct history {
	char path[PATH_MAX];
	int has_path;
	int warned;
	int skip;
	struct hentry *e;
	int n;
	int cap;
};

enum edit_rc { EDIT_LINE, EDIT_EOF, EDIT_INTR, EDIT_ERR };

enum syn_kind { SYN_WORD, SYN_OP, SYN_REDIR, SYN_COMMENT };

struct syn_tok {
	size_t s;
	size_t e;
	enum syn_kind kind;
	int cmdpos;
	int target;
	int cmd;
	int kw;
	int fndef;
	int assign;
};

struct syn {
	struct syn_tok *v;
	int n;
	int cap;
	int next_cmdpos;
	int next_target;
	int next_fnhdr;
	int cur_cmd;
};

enum cmd_kind { CK_ALIAS, CK_FUNC, CK_BUILTIN, CK_EXT, CK_BAD };

enum comp_kind { COMP_NONE, COMP_CMD, COMP_FLAG, COMP_PATH, COMP_VAR, COMP_ARG };

struct comp_item {
	char *word;
	int dir;
};

struct comp {
	enum comp_kind kind;
	size_t from;
	char *prefix;
	int quote;
	int tilde;
	int brace;
	int nospace;
	struct comp_item *items;
	int n;
	int cap;
};

enum fail_kind { FK_NONE, FK_EXEC, FK_PATH };

struct childrep {
	int kind;
	int err;
	int code;
	int use;
	char path[PATH_MAX];
};

struct ctxsaved {
	char *name;
	char *old;
	int was_set;
	int was_exported;
};

struct ctxstate {
	char *active;
	char *desc;
	char *rule;
	int pinned;
	int nvars;
	struct ctxsaved *saved;
	int nsaved;
	int scap;
};

struct kv {
	char *name;
	char *value;
};

struct state {
	struct config cfg;
	struct ctxstate ctx;
	struct history hist;
	enum lang_src src;
	int status;
	long last_ms;
	int quit;
	int interactive;
	struct var *vars;
	int nvars;
	int vcap;
	struct alias *aliases;
	int naliases;
	int acap;
	struct func *funcs;
	int nfuncs;
	int fcap;
	struct frame *frames;
	int nframes;
	int framecap;
	int returning;
	char *arg0;
	char **sargv;
	int sargc;
	unsigned long runs;
	unsigned long line_runs;
	char **fail_argv;
	int fail_argc;
	int fail_status;
	char *retry_line;
	char retry_cwd[PATH_MAX];
	int retry_status;
	int retry_skip;
	char cmd_cwd[PATH_MAX];
	int report_on;
	int report_fd;
	enum fail_kind fail_kind;
	int fail_err;
	char *retry_profile;
	char *retry_env;
	int retry_pin;
	enum fail_kind retry_kind;
	int retry_err;
	char *tail;
	size_t tail_len;
};

enum path_use { PU_CD, PU_WRITE, PU_READ };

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

enum fn_scan { FN_NONE, FN_INCOMPLETE, FN_DONE, FN_BAD };

struct fn_info {
	char *name;
	char *body;
	const char *rest;
	char tok[64];
};

struct feed {
	char *buf;
	size_t len;
	size_t cap;
};

typedef int (*builtin_fn)(struct state *, int, char **);

const char *tr(enum msg id);
void say(FILE *f, enum msg id, const char *arg);
void say2(FILE *f, enum msg id, const char *a, const char *b);
char *msg_fmt(enum msg id, const char *a, const char *b);
void lang_set(enum lang l);
enum lang lang_get(void);
int lang_parse(const char *s, enum lang *out);
const char *lang_name(enum lang l);
const char *src_name(enum lang_src s);

const char *home_dir(void);

void config_init(struct config *c);
void config_load(struct config *c);
void config_report(const struct config *c);
void config_free(struct config *c);
void config_apply(struct state *st);
void config_add_issue(struct config *c, enum msg id, int line, int theme);
void config_report_from(const struct config *c, int first);

void prompt_cfg_init(struct config *c);
int prompt_cfg_key(struct config *c, const char *key, const char *val);
int prompt_fmt_valid(const char *fmt);
int prompt_color_ok(void);
char *prompt_render(struct state *st, const char *fmt, int color);
void prompt_config_print(const struct config *c);
char *prompt_short_path(const char *path, size_t max, int keep, const char *ellipsis, int fish);
char *prompt_duration(long ms);
int prompt_theme_key(struct themedata *t, const char *key, const char *val);
const char *prompt_palette_name(const char *name);
size_t prompt_palette_count(void);
const char *prompt_palette_at(size_t i);

int git_info(const struct promptcfg *p, struct gitinfo *g);

int flow_name_valid(const char *name);
int flow_dir(char *buf, size_t n);
int flow_builtin(struct state *st, int argc, char **argv);
void flow_names(struct state *st, struct strv *out);
int flow_def_name(const char *text, char *name, size_t n);
char *flow_inline_def(const char *line);

int context_builtin(struct state *st, int argc, char **argv);
void context_auto(struct state *st);
void context_names(struct strv *out);
int context_pin(const struct state *st);
void context_replay(struct state *st, const char *profile, int pin, const char *snap);
void context_free(struct state *st);
int profile_dir(char *buf, size_t n);

int theme_name_valid(const char *name);
void theme_clear(struct promptcfg *p);
int theme_resolve(struct config *c);
int theme_list(const struct config *c);
char *theme_names(void);

int list_parse(const char *line, struct list *l, char *errtok, size_t errsz);
void list_free(struct list *l);

int expand_fields(struct state *st, const char *raw, struct strv *out);
char *expand_assign(struct state *st, const char *raw);
void expand_overlay(const struct kv *kv, int n);

size_t name_len(const char *s);
int name_valid(const char *s);
const char *var_get(struct state *st, const char *name);
void var_assign(struct state *st, const char *name, const char *value);
void var_export(struct state *st, const char *name, const char *value);
void var_restore(struct state *st, const char *name, const char *old);
void var_unset(struct state *st, const char *name);
void vars_free(struct state *st);
void env_print(void);
void export_print(struct state *st);
void local_declare(struct state *st, const char *name, const char *value);
void frame_release_locals(struct state *st, struct frame *f);
const char *pos_get(struct state *st, int n);
int pos_count(struct state *st);

int alias_valid(const char *name);
int alias_set(struct state *st, const char *name, const char *value);
const char *alias_get(struct state *st, const char *name);
int alias_remove(struct state *st, const char *name);
void alias_clear(struct state *st);
char *alias_expand_line(struct state *st, const char *line);
void aliases_free(struct state *st);

int func_name_valid(const char *name);
enum fn_scan fn_scan(const char *text, struct fn_info *fi);
void fn_info_free(struct fn_info *fi);
void func_define(struct state *st, const char *name, const char *body);
struct func *func_find(struct state *st, const char *name);
int func_remove(struct state *st, const char *name);
int func_call(struct state *st, const struct func *f, int argc, char **argv);
void funcs_free(struct state *st);

void feed_add(struct feed *f, const char *line);
void feed_line(struct state *st, struct feed *f, const char *line);
void feed_end(struct state *st, struct feed *f);
void feed_reset(struct feed *f);
void feed_free(struct feed *f);
void state_free(struct state *st);
int run_text(struct state *st, const char *text);
int run_script(struct state *st, const char *path, int argc, char **argv);
int script_delegate(const char *path, char **args, int nargs, int *handled);

builtin_fn builtin_find(const char *name, int argc);
size_t builtin_count(void);
const char *builtin_name(size_t i);

int run_list(struct state *st, const struct list *l);
int run_line(struct state *st, const char *line);
int run_line_plain(struct state *st, const char *line);
int repl_run(struct state *st);

void hist_init(struct history *h);
void hist_load(struct history *h);
void hist_add(struct history *h, const char *cmd, long start, long ms, int status);
int hist_clear(struct history *h);
int hist_print(const struct history *h, int limit);
int hist_print_recent(const struct history *h, int limit, const char *indent, int color);
void hist_fmt_duration(long ms, char *buf, size_t n);
void hist_free(struct history *h);

int edit_usable(void);
int edit_readline(struct state *st, const char *prompt, char **out);

void syn_scan(const char *text, size_t len, struct syn *s);
void syn_free(struct syn *s);
char *syn_unquote(const char *raw, size_t n, int *dyn, int *quote);
enum cmd_kind syn_cmd_kind(struct state *st, const char *name);
void syn_cache_reset(void);
char *syn_highlight(struct state *st, const char *text);

int comp_run(struct state *st, const char *text, size_t cur, struct comp *c);
char *comp_replacement(const struct comp *c);
char *comp_label(const struct comp *c, int i);
void comp_free(struct comp *c);
const char *sug_find(const struct history *h, const char *buf);
size_t sug_word(const char *s);

char *trim(char *s);
unsigned utf8_decode(const char *s, size_t n, size_t *adv);
int utf8_cwidth(unsigned cp);
size_t esc_len(const char *s, size_t n);
size_t str_width_n(const char *s, size_t n);
size_t str_width(const char *s);
void die_nomem(void);
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
void strv_push(struct strv *s, char *str);
void strv_free(struct strv *s);
void err_with(enum msg id, const char *name, int err);

void recovery_reset(struct state *st);
void recovery_free(struct state *st);
void recovery_record(struct state *st, int argc, char **argv, int status, int is_func);
void recovery_exec_fail(struct state *st, const char *cmd, int err);
void recovery_path_fail(struct state *st, const char *path, int err, enum path_use use);
void recovery_status(struct state *st);
int recovery_report_open(const struct state *st, int fds[2]);
void recovery_report_collect(struct state *st, int fd);
void recovery_tail_reset(struct state *st);
void recovery_tail_add(struct state *st, const char *buf, size_t n);
int recovery_wants_tail(const struct state *st, char *const *argv, int argc);
void recovery_line_done(struct state *st, const char *text, int ran);
int retry_builtin(struct state *st, int argc, char **argv);
int help_builtin(struct state *st, int argc, char **argv);
size_t help_topic_count(void);
const char *help_topic_name(size_t i);
int edit_distance(const char *a, const char *b);
int bi_reboot(struct state *st, int argc, char **argv);
int bi_poweroff(struct state *st, int argc, char **argv);
int bi_halt(struct state *st, int argc, char **argv);
int bi_suspend(struct state *st, int argc, char **argv);
int bi_hibernate(struct state *st, int argc, char **argv);
int run_source(struct state *st, const char *path, int argc, char **argv);
int path_find_exec(const char *name, char *out, size_t n);

#endif
