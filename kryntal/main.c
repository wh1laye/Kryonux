#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

static void resolve_lang(struct state *st, const char *cli, int *bad_env)
{
	const char *env = getenv("KRYNTAL_LANG");
	enum lang l;

	*bad_env = 0;
	st->src = SRC_DEFAULT;
	lang_set(LANG_EN);
	if (st->cfg.has_lang) {
		lang_set(st->cfg.lang);
		st->src = SRC_CONFIG;
	}
	if (env && *env) {
		if (lang_parse(env, &l) == 0) {
			lang_set(l);
			st->src = SRC_ENV;
		} else {
			*bad_env = 1;
		}
	}
	if (cli && lang_parse(cli, &l) == 0) {
		lang_set(l);
		st->src = SRC_CLI;
	}
}

int main(int argc, char **argv)
{
	struct state st;
	const char *cli_lang = NULL;
	const char *command = NULL;
	const char *bad_opt = NULL;
	const char *missing_arg = NULL;
	const char *script = NULL;
	char **sargv = NULL;
	int sargc = 0;
	int want_help = 0;
	int want_version = 0;
	int bad_env;
	int rc_status;
	int i;

	memset(&st, 0, sizeof(st));
	hist_init(&st.hist);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
			want_help = 1;
		} else if (strcmp(argv[i], "-V") == 0 ||
			   strcmp(argv[i], "--version") == 0) {
			want_version = 1;
		} else if (strcmp(argv[i], "--lang") == 0 ||
			   strcmp(argv[i], "-c") == 0) {
			if (i + 1 >= argc) {
				missing_arg = argv[i];
				break;
			}
			if (argv[i][1] == 'c')
				command = argv[++i];
			else
				cli_lang = argv[++i];
		} else if (strncmp(argv[i], "--lang=", 7) == 0) {
			cli_lang = argv[i] + 7;
		} else if (strcmp(argv[i], "--") == 0) {
			if (i + 1 < argc) {
				i++;
				sargv = argv + i + 1;
				sargc = argc - i - 1;
				if (command)
					st.arg0 = xstrdup(argv[i]);
				else
					script = argv[i];
			}
			break;
		} else if (argv[i][0] == '-' && argv[i][1]) {
			bad_opt = argv[i];
			break;
		} else {
			sargv = argv + i + 1;
			sargc = argc - i - 1;
			if (command)
				st.arg0 = xstrdup(argv[i]);
			else
				script = argv[i];
			break;
		}
	}

	if (script && !want_help && !want_version && !bad_opt && !missing_arg) {
		int handled;
		int rc = script_delegate(script, sargv, sargc, &handled);

		if (handled) {
			state_free(&st);
			return rc;
		}
	}

	config_load(&st.cfg);
	resolve_lang(&st, cli_lang, &bad_env);
	if (bad_env)
		say(stderr, M_WARN_ENV_LANG, getenv("KRYNTAL_LANG"));
	config_report(&st.cfg);

	if (cli_lang) {
		enum lang l;

		if (lang_parse(cli_lang, &l) != 0) {
			say(stderr, M_ERR_LANG_UNKNOWN, cli_lang);
			return 2;
		}
	}
	if (missing_arg) {
		say(stderr, M_ERR_OPT_ARG, missing_arg);
		return 2;
	}
	if (bad_opt) {
		say(stderr, M_ERR_OPT, bad_opt);
		say(stderr, M_USAGE, NULL);
		return 2;
	}
	if (want_help) {
		say(stdout, M_USAGE, NULL);
		return 0;
	}
	if (want_version) {
		printf("Kryntal %s\n", KRYNTAL_VERSION);
		return 0;
	}
	if (script) {
		int rc;

		rc = run_script(&st, script, sargc, sargv);
		fflush(NULL);
		state_free(&st);
		return rc;
	}
	st.sargv = sargv;
	st.sargc = sargc;
	config_apply(&st);
	context_auto(&st);
	if (command) {
		run_text(&st, command);
		fflush(NULL);
		rc_status = st.status;
		state_free(&st);
		return rc_status;
	}

	st.interactive = isatty(STDIN_FILENO);
	if (st.interactive) {
		say(stdout, M_WELCOME, KRYNTAL_VERSION);
		fflush(stdout);
	}
	i = repl_run(&st);
	state_free(&st);
	return i;
}
