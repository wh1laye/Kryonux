#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "kryntal.h"

char *trim(char *s)
{
	char *e;

	while (*s && isspace((unsigned char)*s))
		s++;
	e = s + strlen(s);
	while (e > s && isspace((unsigned char)e[-1]))
		e--;
	*e = '\0';
	return s;
}

void die_nomem(void)
{
	say(stderr, M_ERR_NOMEM, NULL);
	exit(1);
}

void *xmalloc(size_t n)
{
	void *p = malloc(n ? n : 1);

	if (!p)
		die_nomem();
	return p;
}
