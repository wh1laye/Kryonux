#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "kryntal.h"

struct topic {
	const char *name;
	enum msg page;
};

static const struct topic topics[] = {
	{ "help", M_HP_HELP },
	{ "exit", M_HP_EXIT },
	{ "cd", M_HP_CD },
	{ "pwd", M_HP_PWD },
	{ "export", M_HP_EXPORT },
	{ "unset", M_HP_UNSET },
	{ "env", M_HP_ENV },
	{ "alias", M_HP_ALIAS },
	{ "unalias", M_HP_UNALIAS },
	{ "return", M_HP_RETURN },
	{ "local", M_HP_LOCAL },
	{ ":", M_HP_COLON },
	{ "echo", M_HP_ECHO },
	{ "lang", M_HP_LANG },
	{ "config", M_HP_CONFIG },
	{ "history", M_HP_HISTORY },
	{ "retry", M_HP_RETRY },
	{ "prompt", M_HP_PROMPT },
	{ "theme", M_HP_THEME },
	{ "flow", M_HP_FLOW },
	{ "context", M_HP_CONTEXT },
	{ "version", M_HP_VERSION },
	{ "syntax", M_HP_SYNTAX },
	{ "editing", M_HP_EDITING },
	{ "functions", M_HP_FUNCTIONS },
	{ "recovery", M_HP_RECOVERY }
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
	say(stdout, M_HELP_HEAD, NULL);
	say(stdout, M_HELP_HELP, NULL);
	say(stdout, M_HELP_EXIT, NULL);
	say(stdout, M_HELP_CD, NULL);
	say(stdout, M_HELP_PWD, NULL);
	say(stdout, M_HELP_EXPORT, NULL);
	say(stdout, M_HELP_UNSET, NULL);
	say(stdout, M_HELP_ENV, NULL);
	say(stdout, M_HELP_ALIAS, NULL);
	say(stdout, M_HELP_UNALIAS, NULL);
	say(stdout, M_HELP_RETURN, NULL);
	say(stdout, M_HELP_LOCAL, NULL);
	say(stdout, M_HELP_COLON, NULL);
	say(stdout, M_HELP_ECHO, NULL);
	say(stdout, M_HELP_LANG, NULL);
	say(stdout, M_HELP_CONFIG, NULL);
	say(stdout, M_HELP_HISTORY, NULL);
	say(stdout, M_HELP_RETRY, NULL);
	say(stdout, M_HELP_PROMPT, NULL);
	say(stdout, M_HELP_THEME, NULL);
	say(stdout, M_HELP_FLOW, NULL);
	say(stdout, M_HELP_CONTEXT, NULL);
	say(stdout, M_HELP_VERSION, NULL);
	say(stdout, M_HELP_TAIL, NULL);
	say(stdout, M_HELP_SYNTAX, NULL);
	say(stdout, M_HELP_EDIT, NULL);
	say(stdout, M_HELP_FUNC, NULL);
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
