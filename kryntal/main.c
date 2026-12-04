#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

static void print_usage(void)
{
	fputs(tr(M_USAGE), stdout);
	fputc('\n', stdout);
}

int main(int argc, char **argv)
{
	struct state st;
	const char *cmd = NULL;
	const char *lang_cli = NULL;
	const char *script = NULL;
	const char *env_lang;
	char **rest = NULL;
	int nrest = 0;
	int want_help = 0;
	int want_version = 0;
	int status;
	int i = 1;
	enum lang l;

	while (i < argc) {
		const char *a = argv[i];

		if (strcmp(a, "--") == 0) {
			i++;
			if (i < argc && !cmd) {
				script = argv[i];
				rest = &argv[i + 1];
				nrest = argc - i - 1;
			} else if (cmd) {
				rest = &argv[i];
				nrest = argc - i;
			}
			break;
		}
		if (strcmp(a, "-c") == 0) {
			if (i + 1 >= argc) {
				say(stderr, M_ERR_OPT_ARG, "-c");
				return 2;
			}
			cmd = argv[i + 1];
			rest = &argv[i + 2];
			nrest = argc - i - 2;
			break;
		}
		if (strcmp(a, "--lang") == 0) {
			if (i + 1 >= argc) {
				say(stderr, M_ERR_OPT_ARG, "--lang");
				return 2;
			}
			lang_cli = argv[++i];
		} else if (strncmp(a, "--lang=", 7) == 0) {
			lang_cli = a + 7;
		} else if (strcmp(a, "-V") == 0 || strcmp(a, "--version") == 0) {
			want_version = 1;
		} else if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
			want_help = 1;
		} else if (a[0] == '-' && a[1] != '\0') {
			say(stderr, M_ERR_OPT, a);
			return 2;
		} else {
			script = a;
			rest = &argv[i + 1];
			nrest = argc - i - 1;
			break;
		}
		i++;
	}

	memset(&st, 0, sizeof(st));
	st.src = SRC_DEFAULT;
	lang_set(LANG_EN);
	env_lang = getenv("KRYNTAL_LANG");
	if (env_lang && *env_lang) {
		if (lang_parse(env_lang, &l) == 0) {
			lang_set(l);
			st.src = SRC_ENV;
		} else {
			say(stderr, M_WARN_ENV_LANG, env_lang);
		}
	}
	if (lang_cli) {
		if (lang_parse(lang_cli, &l) != 0) {
			say(stderr, M_ERR_LANG_UNKNOWN, lang_cli);
			return 2;
		}
		lang_set(l);
		st.src = SRC_CLI;
	}
	if (want_help) {
		print_usage();
		return 0;
	}
	if (want_version) {
		printf("Kryntal %s\n", KRYNTAL_VERSION);
		return 0;
	}
	if (script && !cmd) {
		int handled = 0;
		int code = script_delegate(script, rest, nrest, &handled);

		if (handled)
			return code;
	}

	config_init(&st.cfg);
	config_load(&st.cfg);
	if (st.cfg.has_lang && st.src == SRC_DEFAULT) {
		lang_set(st.cfg.lang);
		st.src = SRC_CONFIG;
	}
	config_report(&st.cfg);
	hist_init(&st.hist);
	st.arg0 = xstrdup("kryntal");
	st.interactive = !cmd && !script && isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
	if (!script || cmd)
		config_apply(&st);
	context_auto(&st);

	if (cmd) {
		if (nrest > 0) {
			free(st.arg0);
			st.arg0 = xstrdup(rest[0]);
			st.sargv = rest + 1;
			st.sargc = nrest - 1;
		}
		run_text(&st, cmd);
		status = st.status;
	} else if (script) {
		status = run_script(&st, script, nrest, rest);
	} else {
		repl_run(&st);
		status = st.status;
	}
	state_free(&st);
	return status & 0xff;
}
