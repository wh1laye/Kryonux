#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "kryntal.h"

#define NO_LINE ((enum msg)-1)

enum doc_kind { DOC_COMMAND, DOC_TOPIC };

struct topic {
	const char *name;
	enum doc_kind kind;
	enum msg line;
	enum msg page;
};

static const struct topic topics[] = {
	{ "help", DOC_COMMAND, M_HELP_HELP, M_HP_HELP },
	{ "exit", DOC_COMMAND, M_HELP_EXIT, M_HP_EXIT },
	{ "cd", DOC_COMMAND, M_HELP_CD, M_HP_CD },
	{ "pwd", DOC_COMMAND, M_HELP_PWD, M_HP_PWD },
	{ "export", DOC_COMMAND, M_HELP_EXPORT, M_HP_EXPORT },
	{ "unset", DOC_COMMAND, M_HELP_UNSET, M_HP_UNSET },
	{ "env", DOC_COMMAND, M_HELP_ENV, M_HP_ENV },
	{ "alias", DOC_COMMAND, M_HELP_ALIAS, M_HP_ALIAS },
	{ "unalias", DOC_COMMAND, M_HELP_UNALIAS, M_HP_UNALIAS },
	{ "return", DOC_COMMAND, M_HELP_RETURN, M_HP_RETURN },
	{ "local", DOC_COMMAND, M_HELP_LOCAL, M_HP_LOCAL },
	{ ":", DOC_COMMAND, M_HELP_COLON, M_HP_COLON },
	{ "echo", DOC_COMMAND, M_HELP_ECHO, M_HP_ECHO },
	{ "lang", DOC_COMMAND, M_HELP_LANG, M_HP_LANG },
	{ "config", DOC_COMMAND, M_HELP_CONFIG, M_HP_CONFIG },
	{ "history", DOC_COMMAND, M_HELP_HISTORY, M_HP_HISTORY },
	{ "retry", DOC_COMMAND, M_HELP_RETRY, M_HP_RETRY },
	{ "prompt", DOC_COMMAND, M_HELP_PROMPT, M_HP_PROMPT },
	{ "theme", DOC_COMMAND, M_HELP_THEME, M_HP_THEME },
	{ "flow", DOC_COMMAND, M_HELP_FLOW, M_HP_FLOW },
	{ "context", DOC_COMMAND, M_HELP_CONTEXT, M_HP_CONTEXT },
	{ "version", DOC_COMMAND, M_HELP_VERSION, M_HP_VERSION },
	{ "type", DOC_COMMAND, M_HELP_TYPE, M_HP_TYPE },
	{ "reboot", DOC_COMMAND, M_HELP_REBOOT, M_HP_REBOOT },
	{ "poweroff", DOC_COMMAND, M_HELP_POWEROFF, M_HP_POWEROFF },
	{ "halt", DOC_COMMAND, M_HELP_HALT, M_HP_HALT },
	{ "suspend", DOC_COMMAND, M_HELP_SUSPEND, M_HP_SUSPEND },
	{ "hibernate", DOC_COMMAND, M_HELP_HIBERNATE, M_HP_HIBERNATE },
	{ "logout", DOC_COMMAND, M_HELP_LOGOUT, M_HP_LOGOUT },
	{ "source", DOC_COMMAND, M_HELP_SOURCE, M_HP_SOURCE },
	{ "syntax", DOC_TOPIC, M_HELP_SYNTAX, M_HP_SYNTAX },
	{ "editing", DOC_TOPIC, M_HELP_EDIT, M_HP_EDITING },
	{ "functions", DOC_TOPIC, M_HELP_FUNC, M_HP_FUNCTIONS },
	{ "recovery", DOC_TOPIC, NO_LINE, M_HP_RECOVERY }
};

size_t help_topic_count(void)
{
	return sizeof(topics) / sizeof(topics[0]);
}

const char *help_topic_name(size_t i)
{
	return i < help_topic_count() ? topics[i].name : NULL;
}

static void overview(void)
{
	size_t i;

	say(stdout, M_HELP_HEAD, NULL);
	for (i = 0; i < help_topic_count(); i++) {
		if (topics[i].kind == DOC_COMMAND)
			say(stdout, topics[i].line, NULL);
	}
	say(stdout, M_HELP_TAIL, NULL);
	for (i = 0; i < help_topic_count(); i++) {
		if (topics[i].kind == DOC_TOPIC && topics[i].line != NO_LINE)
			say(stdout, topics[i].line, NULL);
	}
	say(stdout, M_HELP_FLOWS, NULL);
	say(stdout, M_HELP_MORE, NULL);
}

static const struct topic *topic_find(const char *name)
{
	size_t i;

	for (i = 0; i < help_topic_count(); i++) {
		if (strcasecmp(name, topics[i].name) == 0)
			return &topics[i];
	}
	return NULL;
}

static const char *topic_near(const char *name)
{
	const char *best = NULL;
	int best_d = 1000;
	size_t len = strlen(name);
	int lim = len <= 4 ? 1 : (len <= 8 ? 2 : 3);
	size_t i;

	for (i = 0; i < help_topic_count(); i++) {
		int d = edit_distance(name, topics[i].name);

		if (d <= lim && d < best_d) {
			best_d = d;
			best = topics[i].name;
		}
	}
	return best;
}

static int show_topic(struct state *st, const char *name)
{
	const struct topic *t;
	const char *near;
	const char *val;
	char full[PATH_MAX];

	if (strcmp(name, "-h") == 0 || strcmp(name, "--help") == 0)
		name = "help";
	t = topic_find(name);
	if (t) {
		say(stdout, t->page, NULL);
		return 0;
	}
	val = alias_get(st, name);
	if (val) {
		say2(stdout, M_HELP_IS_ALIAS, name, val);
		return 0;
	}
	if (func_find(st, name)) {
		say(stdout, M_HELP_IS_FUNC, name);
		return 0;
	}
	if (path_find_exec(name, full, sizeof(full))) {
		say2(stdout, M_HELP_IS_EXT, name, full);
		say2(stdout, M_HELP_EXT_TRY, name, name);
		return 0;
	}
	near = topic_near(name);
	if (near)
		say2(stderr, M_ERR_HELP_DID, name, near);
	else
		say(stderr, M_ERR_HELP_NONE, name);
	return 1;
}

int help_builtin(struct state *st, int argc, char **argv)
{
	int rc = 0;
	int i;

	if (argc == 1) {
		overview();
		return 0;
	}
	for (i = 1; i < argc; i++) {
		if (i > 1)
			fputc('\n', stdout);
		if (show_topic(st, argv[i]) != 0)
			rc = 1;
	}
	return rc;
}
