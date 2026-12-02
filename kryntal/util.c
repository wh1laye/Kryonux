#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kryntal.h"

char *trim(char *s)
{
	size_t n;

	while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		s++;
	n = strlen(s);
	while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' ||
			 s[n - 1] == '\n'))
		n--;
	s[n] = '\0';
	return s;
}

void die_nomem(void)
{
	fputs(tr(M_ERR_NOMEM), stderr);
	fputc('\n', stderr);
	_exit(1);
}

void *xmalloc(size_t n)
{
	void *p = malloc(n ? n : 1);

	if (!p)
		die_nomem();
	return p;
}

void *xrealloc(void *p, size_t n)
{
	void *q = realloc(p, n ? n : 1);

	if (!q)
		die_nomem();
	return q;
}

char *xstrdup(const char *s)
{
	size_t n = strlen(s);
	char *p = xmalloc(n + 1);

	memcpy(p, s, n + 1);
	return p;
}

char *xstrndup(const char *s, size_t n)
{
	size_t len = 0;
	char *p;

	while (len < n && s[len])
		len++;
	p = xmalloc(len + 1);
	memcpy(p, s, len);
	p[len] = '\0';
	return p;
}

void strv_push(struct strv *s, char *str)
{
	if (s->n + 2 > s->cap) {
		s->cap = s->cap ? s->cap * 2 : 8;
		s->v = xrealloc(s->v, (size_t)s->cap * sizeof(*s->v));
	}
	s->v[s->n++] = str;
	s->v[s->n] = NULL;
}

void strv_free(struct strv *s)
{
	int i;

	for (i = 0; i < s->n; i++)
		free(s->v[i]);
	free(s->v);
	s->v = NULL;
	s->n = 0;
	s->cap = 0;
}

void err_with(enum msg id, const char *name, int err)
{
	const char *why = strerror(err);
	char *s;

	if (id == M_ERR_EXEC) {
		s = msg_fmt(id, name, NULL);
		fprintf(stderr, "%s: %s\n", s, why);
		free(s);
		return;
	}
	{
		size_t n = strlen(name) + strlen(why) + 3;
		char *a = xmalloc(n);

		snprintf(a, n, "%s: %s", name, why);
		say(stderr, id, a);
		free(a);
	}
}

unsigned utf8_decode(const char *s, size_t n, size_t *adv)
{
	unsigned char c = (unsigned char)s[0];
	unsigned cp;
	size_t len;
	size_t i;

	if (c < 0x80) {
		*adv = 1;
		return (unsigned)c;
	}
	if (c >= 0xc2 && c <= 0xdf) {
		len = 2;
		cp = (unsigned)c & 0x1fu;
	} else if (c >= 0xe0 && c <= 0xef) {
		len = 3;
		cp = (unsigned)c & 0x0fu;
	} else if (c >= 0xf0 && c <= 0xf4) {
		len = 4;
		cp = (unsigned)c & 0x07u;
	} else {
		*adv = 1;
		return 0xfffdu;
	}
	if (len > n) {
		*adv = 1;
		return 0xfffdu;
	}
	for (i = 1; i < len; i++) {
		unsigned char d = (unsigned char)s[i];

		if ((d & 0xc0) != 0x80) {
			*adv = 1;
			return 0xfffdu;
		}
		cp = (cp << 6) | ((unsigned)d & 0x3fu);
	}
	*adv = len;
	return cp;
}

int utf8_cwidth(unsigned cp)
{
	if (cp < 0x20 || (cp >= 0x7f && cp < 0xa0))
		return 0;
	if ((cp >= 0x300 && cp <= 0x36f) || (cp >= 0x1ab0 && cp <= 0x1aff) ||
	    (cp >= 0x1dc0 && cp <= 0x1dff) || (cp >= 0x200b && cp <= 0x200f) ||
	    (cp >= 0x20d0 && cp <= 0x20ff) || (cp >= 0xfe00 && cp <= 0xfe0f) ||
	    (cp >= 0xfe20 && cp <= 0xfe2f) || cp == 0xfeff)
		return 0;
	if ((cp >= 0x1100 && cp <= 0x115f) || (cp >= 0x2e80 && cp <= 0xa4cf) ||
	    (cp >= 0xac00 && cp <= 0xd7a3) || (cp >= 0xf900 && cp <= 0xfaff) ||
	    (cp >= 0xfe30 && cp <= 0xfe6f) || (cp >= 0xff00 && cp <= 0xff60) ||
	    (cp >= 0xffe0 && cp <= 0xffe6) || (cp >= 0x1f300 && cp <= 0x1f64f) ||
	    (cp >= 0x1f680 && cp <= 0x1f6ff) || (cp >= 0x1f900 && cp <= 0x1f9ff) ||
	    (cp >= 0x1fa70 && cp <= 0x1faff) || (cp >= 0x20000 && cp <= 0x3fffd))
		return 2;
	return 1;
}

size_t esc_len(const char *s, size_t n)
{
	size_t i = 1;

	if (n == 0 || s[0] != 0x1b)
		return 0;
	if (i < n && s[i] == '[') {
		i++;
		while (i < n && !((unsigned char)s[i] >= 0x40 && (unsigned char)s[i] <= 0x7e))
			i++;
		if (i < n)
			i++;
	} else if (i < n && s[i] == ']') {
		i++;
		while (i < n && s[i] != '\a' && !(s[i] == 0x1b && i + 1 < n && s[i + 1] == '\\'))
			i++;
		if (i < n)
			i += (s[i] == '\a') ? 1 : 2;
	} else if (i < n) {
		i++;
	}
	return i;
}

size_t str_width_n(const char *s, size_t n)
{
	size_t i = 0;
	size_t w = 0;

	while (i < n) {
		size_t a;
		unsigned cp;

		if ((unsigned char)s[i] == 0x1b) {
			i += esc_len(s + i, n - i);
			continue;
		}
		cp = utf8_decode(s + i, n - i, &a);
		i += a;
		w += (size_t)utf8_cwidth(cp);
	}
	return w;
}

size_t str_width(const char *s)
{
	return str_width_n(s, strlen(s));
}
