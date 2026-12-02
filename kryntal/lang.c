#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "kryntal.h"

#define X_EN(id, en, ru) en,
#define X_RU(id, en, ru) ru,

static const char *const tab_en[M_COUNT] = { MESSAGES(X_EN) };
static const char *const tab_ru[M_COUNT] = { MESSAGES(X_RU) };

static enum lang current = LANG_EN;

const char *tr(enum msg id)
{
	if ((int)id < 0 || id >= M_COUNT)
		return "";
	return current == LANG_RU ? tab_ru[id] : tab_en[id];
}

char *msg_fmt(enum msg id, const char *a, const char *b)
{
	const char *s = tr(id);
	const char *p1 = a ? strstr(s, "{}") : NULL;
	const char *p2 = p1 && b ? strstr(p1 + 2, "{}") : NULL;
	size_t n = strlen(s) + (a ? strlen(a) : 0) + (b ? strlen(b) : 0) + 1;
	char *out = xmalloc(n);
	char *w = out;

	if (!p1) {
		strcpy(out, s);
		return out;
	}
	memcpy(w, s, (size_t)(p1 - s));
	w += p1 - s;
	strcpy(w, a);
	w += strlen(a);
	if (p2) {
		memcpy(w, p1 + 2, (size_t)(p2 - (p1 + 2)));
		w += p2 - (p1 + 2);
		strcpy(w, b);
		w += strlen(b);
		strcpy(w, p2 + 2);
	} else {
		strcpy(w, p1 + 2);
	}
	return out;
}

void say2(FILE *f, enum msg id, const char *a, const char *b)
{
	char *s = msg_fmt(id, a, b);

	fputs(s, f);
	fputc('\n', f);
	free(s);
}

void say(FILE *f, enum msg id, const char *arg)
{
	say2(f, id, arg, NULL);
}

void lang_set(enum lang l)
{
	if (l >= 0 && l < LANG_COUNT)
		current = l;
}

enum lang lang_get(void)
{
	return current;
}

int lang_parse(const char *s, enum lang *out)
{
	if (!s)
		return -1;
	if (strcasecmp(s, "en") == 0) {
		*out = LANG_EN;
		return 0;
	}
	if (strcasecmp(s, "ru") == 0) {
		*out = LANG_RU;
		return 0;
	}
	return -1;
}

const char *lang_name(enum lang l)
{
	return l == LANG_RU ? "ru" : "en";
}

const char *src_name(enum lang_src s)
{
	switch (s) {
	case SRC_CONFIG:
		return tr(M_SRC_CONFIG);
	case SRC_ENV:
		return tr(M_SRC_ENV);
	case SRC_CLI:
		return tr(M_SRC_CLI);
	case SRC_SESSION:
		return tr(M_SRC_SESSION);
	default:
		return tr(M_SRC_DEFAULT);
	}
}
