#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

static int is_blank(char ch)
{
	return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}

void cmd_free(struct cmd *c)
{
	int i;

	for (i = 0; i < c->argc; i++)
		free(c->argv[i]);
	c->argc = 0;
	c->argv[0] = NULL;
}

int cmd_parse(const char *line, struct cmd *c)
{
	const char *p = line;
	char *w;
	size_t len = strlen(line);

	c->argc = 0;
	c->argv[0] = NULL;
	for (;;) {
		char quote = 0;

		while (is_blank(*p))
			p++;
		if (!*p || *p == '#')
			return 0;
		if (c->argc >= ARGS_MAX) {
			cmd_free(c);
			return -2;
		}
		w = xmalloc(len + 1);
		c->argv[c->argc] = w;
		c->argc++;
		c->argv[c->argc] = NULL;
		while (*p) {
			if (quote == '\'') {
				if (*p == '\'')
					quote = 0;
				else
					*w++ = *p;
			} else if (quote == '"') {
				if (*p == '"')
					quote = 0;
				else if (*p == '\\' && (p[1] == '"' || p[1] == '\\'))
					*w++ = *++p;
				else
					*w++ = *p;
			} else if (*p == '\'' || *p == '"') {
				quote = *p;
			} else if (*p == '\\' && p[1]) {
				*w++ = *++p;
			} else if (is_blank(*p)) {
				break;
			} else {
				*w++ = *p;
			}
			p++;
		}
		*w = '\0';
		if (quote) {
			cmd_free(c);
			return -1;
		}
	}
}
