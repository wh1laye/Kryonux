#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#define C_RESET "\033[0m"
#define C_UL "\033[4m"
#define C_BUILTIN "\033[1;32m"
#define C_EXT "\033[32m"
#define C_ALIAS "\033[1;36m"
#define C_FUNC "\033[1;35m"
#define C_BAD "\033[31m"
#define C_FLAG "\033[36m"
#define C_STR "\033[33m"
#define C_VAR "\033[34m"
#define C_OP "\033[35m"
#define C_COMMENT "\033[90m"

#define CACHE_MAX 512

struct sb {
	char *b;
	size_t n;
	size_t cap;
};

struct cache_ent {
	char *name;
	enum cmd_kind kind;
};

static struct cache_ent cache[CACHE_MAX];
static int ncache;

static void sb_put(struct sb *o, const char *s, size_t n)
{
	if (o->n + n + 1 > o->cap) {
		size_t c = o->cap ? o->cap : 256;

		while (c < o->n + n + 1)
			c *= 2;
		o->b = xrealloc(o->b, c);
		o->cap = c;
	}
	memcpy(o->b + o->n, s, n);
	o->n += n;
	o->b[o->n] = '\0';
}

static void sb_str(struct sb *o, const char *s)
{
	sb_put(o, s, strlen(s));
}

static int id_start(int c)
{
	return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static int id_char(int c)
{
	return id_start(c) || (c >= '0' && c <= '9');
}

static int is_space(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static int add_tok(struct syn *s, size_t a, size_t b, enum syn_kind kind)
{
	struct syn_tok *t;

	if (s->n == s->cap) {
		s->cap = s->cap ? s->cap * 2 : 16;
		s->v = xrealloc(s->v, (size_t)s->cap * sizeof(*s->v));
	}
	t = &s->v[s->n];
	memset(t, 0, sizeof(*t));
	t->s = a;
	t->e = b;
	t->kind = kind;
	t->cmd = -1;
	return s->n++;
}

static size_t word_end(const char *t, size_t i, size_t len)
{
	while (i < len) {
		char c = t[i];

		if (is_space(c) || (c != '\0' && strchr("|&;<>()", c)))
			break;
		if (c == '\\') {
			i += (i + 1 < len) ? 2 : 1;
			continue;
		}
		if (c == '\'') {
			i++;
			while (i < len && t[i] != '\'')
				i++;
			if (i < len)
				i++;
			continue;
		}
		if (c == '"') {
			i++;
			while (i < len && t[i] != '"') {
				if (t[i] == '\\' && i + 1 < len)
					i++;
				i++;
			}
			if (i < len)
				i++;
			continue;
		}
		if (c == '$' && i + 1 < len && t[i + 1] == '{') {
			i += 2;
			while (i < len && t[i] != '}')
				i++;
			if (i < len)
				i++;
			continue;
		}
		i++;
	}
	return i;
}

static int ident_word(const char *t, size_t n)
{
	size_t i;

	if (n == 0 || !id_start((unsigned char)t[0]))
		return 0;
	for (i = 1; i < n; i++) {
		if (!id_char((unsigned char)t[i]))
			return 0;
	}
	return 1;
}

static int is_assign(const char *t, size_t a, size_t b)
{
	size_t i = a;

	if (i >= b || !id_start((unsigned char)t[i]))
		return 0;
	while (i < b && id_char((unsigned char)t[i]))
		i++;
	return i < b && t[i] == '=';
}

void syn_scan(const char *text, size_t len, struct syn *s)
{
	size_t i = 0;
	int chain = 0;
	int fnparen = 0;

	memset(s, 0, sizeof(*s));
	s->cur_cmd = -1;
	s->next_cmdpos = 1;
	while (i < len) {
		char c = text[i];
		size_t st = i;
		size_t j;
		int idx;
		struct syn_tok *t;
		char *w;

		if (is_space(c)) {
			i++;
			continue;
		}
		if (c == '#') {
			add_tok(s, i, len, SYN_COMMENT);
			i = len;
			continue;
		}
		if (c == '(') {
			int prev = s->n - 1;

			i++;
			fnparen = 0;
			if (prev >= 0 && s->v[prev].kind == SYN_WORD && s->v[prev].cmdpos &&
			    !s->v[prev].assign && !s->v[prev].kw && s->v[prev].e == st &&
			    ident_word(text + s->v[prev].s, s->v[prev].e - s->v[prev].s) &&
			    i < len && text[i] == ')') {
				s->v[prev].fndef = 1;
				fnparen = 1;
			}
			add_tok(s, st, i, SYN_OP);
			s->next_cmdpos = fnparen ? 0 : 1;
			s->cur_cmd = -1;
			s->next_target = 0;
			chain = 0;
			continue;
		}
		if (c == ')') {
			i++;
			add_tok(s, st, i, SYN_OP);
			s->next_cmdpos = fnparen ? 1 : 0;
			fnparen = 0;
			s->cur_cmd = -1;
			s->next_target = 0;
			chain = 0;
			continue;
		}
		if (c == '|' || c == '&' || c == ';') {
			i++;
			if ((c == '|' || c == '&') && i < len && text[i] == c)
				i++;
			add_tok(s, st, i, SYN_OP);
			s->next_cmdpos = 1;
			s->next_target = 0;
			s->next_fnhdr = 0;
			s->cur_cmd = -1;
			chain = 0;
			continue;
		}
		j = i;
		while (j < len && text[j] >= '0' && text[j] <= '9')
			j++;
		if (j < len && (text[j] == '<' || text[j] == '>')) {
			char r = text[j];
			int dup = 0;

			j++;
			if (r == '>' && j < len && text[j] == '>') {
				j++;
			} else if (j < len && text[j] == '&') {
				j++;
				dup = 1;
				while (j < len && ((text[j] >= '0' && text[j] <= '9') || text[j] == '-'))
					j++;
			}
			add_tok(s, st, j, SYN_REDIR);
			s->next_target = dup ? 0 : 1;
			i = j;
			continue;
		}
		i = word_end(text, i, len);
		if (i == st)
			i = st + 1;
		idx = add_tok(s, st, i, SYN_WORD);
		t = &s->v[idx];
		if (s->next_target) {
			t->target = 1;
			t->cmd = s->cur_cmd;
			s->next_target = 0;
			continue;
		}
		if (s->next_fnhdr) {
			t->fndef = 1;
			s->next_fnhdr = 0;
			s->next_cmdpos = 1;
			s->cur_cmd = -1;
			continue;
		}
		if (!s->next_cmdpos) {
			t->cmd = s->cur_cmd;
			continue;
		}
		if (chain && text[st] == '-' && i - st > 1) {
			t->cmd = s->cur_cmd;
			continue;
		}
		t->cmdpos = 1;
		if (is_assign(text, st, i)) {
			t->assign = 1;
			chain = 0;
			continue;
		}
		w = syn_unquote(text + st, i - st, NULL, NULL);
		if (strcmp(w, "fn") == 0 || strcmp(w, "function") == 0) {
			t->kw = 1;
			t->cmd = idx;
			s->cur_cmd = idx;
			s->next_cmdpos = 0;
			s->next_fnhdr = 1;
			chain = 0;
		} else if (strcmp(w, "{") == 0) {
			t->kw = 1;
			s->cur_cmd = -1;
			s->next_cmdpos = 1;
			chain = 0;
		} else if (strcmp(w, "}") == 0) {
			t->kw = 1;
			s->cur_cmd = -1;
			s->next_cmdpos = 0;
			chain = 0;
		} else {
			t->cmd = idx;
			s->cur_cmd = idx;
			if (strcmp(w, "command") == 0 || strcmp(w, "builtin") == 0) {
				chain = 1;
			} else {
				chain = 0;
				s->next_cmdpos = 0;
			}
		}
		free(w);
	}
}

void syn_free(struct syn *s)
{
	free(s->v);
	memset(s, 0, sizeof(*s));
}

char *syn_unquote(const char *raw, size_t n, int *dyn, int *quote)
{
	char *o = xmalloc(n + 1);
	size_t i = 0;
	size_t j = 0;
	int q = 0;
	int d = 0;

	while (i < n) {
		char c = raw[i];

		if (q == '\'') {
			if (c == '\'')
				q = 0;
			else
				o[j++] = c;
			i++;
			continue;
		}
		if (q == '"') {
			if (c == '"') {
				q = 0;
				i++;
				continue;
			}
			if (c == '\\' && i + 1 < n && raw[i + 1] != '\0' && strchr("$\"\\`", raw[i + 1])) {
				o[j++] = raw[i + 1];
				i += 2;
				continue;
			}
			if (c == '$' || c == '`')
				d = 1;
			o[j++] = c;
			i++;
			continue;
		}
		if (c == '\'' || c == '"') {
			q = c;
			i++;
			continue;
		}
		if (c == '\\') {
			if (i + 1 < n)
				o[j++] = raw[i + 1];
			i += (i + 1 < n) ? 2 : 1;
			continue;
		}
		if (c == '$' || c == '`')
			d = 1;
		o[j++] = c;
		i++;
	}
	o[j] = '\0';
	if (dyn)
		*dyn = d;
	if (quote)
		*quote = q;
	return o;
}

void syn_cache_reset(void)
{
	int i;

	for (i = 0; i < ncache; i++)
		free(cache[i].name);
	ncache = 0;
}

static int exec_file(const char *p)
{
	struct stat sb;

	return stat(p, &sb) == 0 && S_ISREG(sb.st_mode) && access(p, X_OK) == 0;
}

enum cmd_kind syn_cmd_kind(struct state *st, const char *name)
{
	enum cmd_kind k;
	int i;

	if (!name || !*name)
		return CK_BAD;
	if (strcmp(name, "fn") == 0 || strcmp(name, "function") == 0 ||
	    strcmp(name, "{") == 0 || strcmp(name, "}") == 0)
		return CK_BUILTIN;
	if (alias_valid(name) && alias_get(st, name))
		return CK_ALIAS;
	if (func_find(st, name))
		return CK_FUNC;
	if (builtin_find(name, 1))
		return CK_BUILTIN;
	if (strchr(name, '/')) {
		char buf[PATH_MAX];
		const char *home = home_dir();

		if (name[0] == '~' && (name[1] == '/' || name[1] == '\0') && home &&
		    snprintf(buf, sizeof(buf), "%s%s", home, name + 1) < (int)sizeof(buf))
			return exec_file(buf) ? CK_EXT : CK_BAD;
		return exec_file(name) ? CK_EXT : CK_BAD;
	}
	for (i = 0; i < ncache; i++) {
		if (strcmp(cache[i].name, name) == 0)
			return cache[i].kind;
	}
	k = path_find_exec(name, NULL, 0) ? CK_EXT : CK_BAD;
	if (ncache < CACHE_MAX) {
		cache[ncache].name = xstrdup(name);
		cache[ncache].kind = k;
		ncache++;
	}
	return k;
}

static size_t var_end(const char *t, size_t i, size_t b)
{
	size_t k = i + 1;

	if (k < b && t[k] == '{') {
		while (k < b && t[k] != '}')
			k++;
		return k < b ? k + 1 : k;
	}
	if (k < b && (strchr("?$#!@*", t[k]) || (t[k] >= '0' && t[k] <= '9')))
		return k + 1;
	while (k < b && id_char((unsigned char)t[k]))
		k++;
	return k;
}

static void seg(struct sb *o, const char *t, size_t a, size_t b, const char *col, int ul)
{
	if (a >= b)
		return;
	if (ul)
		sb_str(o, C_UL);
	if (col)
		sb_str(o, col);
	sb_put(o, t + a, b - a);
	if (ul || col)
		sb_str(o, C_RESET);
}

static void word_segments(struct sb *o, const char *t, size_t a, size_t b, const char *plain, int ul)
{
	size_t i = a;

	while (i < b) {
		size_t j;
		char c = t[i];

		if (c == '\'') {
			j = i + 1;
			while (j < b && t[j] != '\'')
				j++;
			if (j < b)
				j++;
			seg(o, t, i, j, C_STR, ul);
		} else if (c == '"') {
			size_t from = i;

			j = i + 1;
			while (j < b && t[j] != '"') {
				if (t[j] == '\\' && j + 1 < b) {
					j += 2;
				} else if (t[j] == '$') {
					size_t k = var_end(t, j, b);

					if (k > j + 1) {
						seg(o, t, from, j, C_STR, ul);
						seg(o, t, j, k, C_VAR, ul);
						from = k;
						j = k;
					} else {
						j++;
					}
				} else {
					j++;
				}
			}
			if (j < b)
				j++;
			seg(o, t, from, j, C_STR, ul);
		} else if (c == '\\') {
			j = i + ((i + 1 < b) ? 2 : 1);
			seg(o, t, i, j, plain, ul);
		} else if (c == '$' && var_end(t, i, b) > i + 1) {
			j = var_end(t, i, b);
			seg(o, t, i, j, C_VAR, ul);
		} else {
			j = i + 1;
			while (j < b && t[j] != '\0' && !strchr("'\"\\$", t[j]))
				j++;
			seg(o, t, i, j, plain, ul);
		}
		i = j;
	}
}

static int path_exists(const char *p)
{
	char buf[PATH_MAX];
	const char *home = home_dir();

	if (p[0] == '~' && (p[1] == '/' || p[1] == '\0') && home) {
		if (snprintf(buf, sizeof(buf), "%s%s", home, p + 1) >= (int)sizeof(buf))
			return 0;
		return access(buf, F_OK) == 0;
	}
	return access(p, F_OK) == 0;
}

static const char *kind_color(enum cmd_kind k)
{
	switch (k) {
	case CK_ALIAS:
		return C_ALIAS;
	case CK_FUNC:
		return C_FUNC;
	case CK_BUILTIN:
		return C_BUILTIN;
	case CK_EXT:
		return C_EXT;
	default:
		return C_BAD;
	}
}

char *syn_highlight(struct state *st, const char *text)
{
	struct syn s;
	struct sb o = { NULL, 0, 0 };
	size_t len = strlen(text);
	size_t pos = 0;
	int i;

	syn_scan(text, len, &s);
	for (i = 0; i < s.n; i++) {
		const struct syn_tok *k = &s.v[i];
		const char *base = NULL;
		const char *plain = NULL;
		int ul = 0;
		int dyn = 0;
		char *w;

		if (k->s > pos)
			sb_put(&o, text + pos, k->s - pos);
		pos = k->e;
		if (k->kind == SYN_OP || k->kind == SYN_REDIR) {
			seg(&o, text, k->s, k->e, C_OP, 0);
			continue;
		}
		if (k->kind == SYN_COMMENT) {
			seg(&o, text, k->s, k->e, C_COMMENT, 0);
			continue;
		}
		if (k->fndef) {
			base = C_FUNC;
		} else if (k->kw) {
			base = C_BUILTIN;
		} else if (k->cmdpos && !k->target && !k->assign) {
			w = syn_unquote(text + k->s, k->e - k->s, &dyn, NULL);
			if (!dyn && *w)
				base = kind_color(syn_cmd_kind(st, w));
			free(w);
		} else if (!k->assign) {
			if (!k->target && text[k->s] == '-' && k->e - k->s > 1) {
				plain = C_FLAG;
			} else {
				w = syn_unquote(text + k->s, k->e - k->s, &dyn, NULL);
				if (!dyn && *w && w[0] != '-' && path_exists(w))
					ul = 1;
				free(w);
			}
		}
		if (base)
			seg(&o, text, k->s, k->e, base, 0);
		else
			word_segments(&o, text, k->s, k->e, plain, ul);
	}
	if (pos < len)
		sb_put(&o, text + pos, len - pos);
	syn_free(&s);
	if (!o.b)
		return xstrdup("");
	return o.b;
}
