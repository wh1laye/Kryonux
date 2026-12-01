#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#define ST_BUILTIN "1;32"
#define ST_EXT "32"
#define ST_ALIAS "1;36"
#define ST_FUNC "1;35"
#define ST_BAD "31"
#define ST_FLAG "36"
#define ST_STR "33"
#define ST_VAR "34"
#define ST_PATH "4"
#define ST_OP "35"
#define ST_COMMENT "90"
#define CACHE_MAX 16

struct sb {
	char *b;
	size_t n;
	size_t cap;
};

struct sty {
	const char *base;
	const char *over;
};

static char *cache_name[CACHE_MAX];
static int cache_ok[CACHE_MAX];
static int cache_n;
static int cache_next;

static int is_blank(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static int is_op(char c)
{
	return c != '\0' && strchr("|&;<>", c) != NULL;
}

static int id_start(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int id_char(char c)
{
	return id_start(c) || (c >= '0' && c <= '9');
}

static size_t cp_len(char c)
{
	unsigned char u = (unsigned char)c;

	if (u >= 0xf0)
		return 4;
	if (u >= 0xe0)
		return 3;
	if (u >= 0xc0)
		return 2;
	return 1;
}

static void sb_put(struct sb *o, const char *s, size_t n)
{
	if (o->n + n + 1 > o->cap) {
		while (o->n + n + 1 > o->cap)
			o->cap = o->cap ? o->cap * 2 : 256;
		o->b = xrealloc(o->b, o->cap);
	}
	memcpy(o->b + o->n, s, n);
	o->n += n;
	o->b[o->n] = '\0';
}

static void sb_str(struct sb *o, const char *s)
{
	sb_put(o, s, strlen(s));
}

static void sty_set(struct sb *o, struct sty *cur, const char *base, const char *over)
{
	if (strcmp(cur->base, base) == 0 && strcmp(cur->over, over) == 0)
		return;
	if (*cur->base || *cur->over)
		sb_str(o, "\x1b[0m");
	if (*base || *over) {
		sb_str(o, "\x1b[");
		sb_str(o, base);
		if (*base && *over)
			sb_str(o, ";");
		sb_str(o, over);
		sb_str(o, "m");
	}
	cur->base = base;
	cur->over = over;
}

static void syn_push(struct syn *s, const struct syn_tok *t)
{
	if (s->n == s->cap) {
		s->cap = s->cap ? s->cap * 2 : 16;
		s->v = xrealloc(s->v, (size_t)s->cap * sizeof(*s->v));
	}
	s->v[s->n++] = *t;
}

void syn_free(struct syn *s)
{
	free(s->v);
	memset(s, 0, sizeof(*s));
}

static size_t word_end(const char *t, size_t len, size_t p)
{
	while (p < len && !is_blank(t[p]) && !is_op(t[p])) {
		if (t[p] == '\'') {
			p++;
			while (p < len && t[p] != '\'')
				p++;
			if (p < len)
				p++;
		} else if (t[p] == '"') {
			p++;
			while (p < len && t[p] != '"') {
				if (t[p] == '\\' && p + 1 < len)
					p++;
				p++;
			}
			if (p < len)
				p++;
		} else if (t[p] == '\\' && p + 1 < len) {
			p += 2;
		} else {
			p++;
		}
	}
	return p;
}

static size_t op_end(const char *t, size_t len, size_t q, int *redir, int *dup)
{
	*redir = 0;
	*dup = 0;
	if (t[q] == '|') {
		return q + 1 < len && t[q + 1] == '|' ? q + 2 : q + 1;
	}
	if (t[q] == '&') {
		return q + 1 < len && t[q + 1] == '&' ? q + 2 : q + 1;
	}
	if (t[q] == ';')
		return q + 1;
	*redir = 1;
	if (t[q] == '<') {
		q++;
		if (q < len && t[q] == '<')
			q++;
	} else {
		q++;
		if (q < len && t[q] == '>')
			return q + 1;
	}
	if (q < len && t[q] == '&') {
		q++;
		*dup = 1;
		while (q < len && isdigit((unsigned char)t[q]))
			q++;
	}
	return q;
}

static int has_fn_suffix(const char *w, size_t n)
{
	char *name;
	int ok;

	if (n < 3 || w[n - 2] != '(' || w[n - 1] != ')')
		return 0;
	name = xstrndup(w, n - 2);
	ok = func_name_valid(name);
	free(name);
	return ok;
}

static int is_assign(const char *w, size_t n)
{
	char *tmp = xstrndup(w, n);
	size_t nl = name_len(tmp);
	int ok = nl > 0 && tmp[nl] == '=';

	free(tmp);
	return ok;
}

void syn_scan(const char *t, size_t len, struct syn *s)
{
	size_t p = 0;
	int cmdpos = 1;
	int target = 0;
	int fnhdr = 0;
	int cur_cmd = -1;

	memset(s, 0, sizeof(*s));
	while (p < len) {
		struct syn_tok k;
		size_t q;
		size_t e;
		int redir;
		int dup;

		if (is_blank(t[p])) {
			p++;
			continue;
		}
		memset(&k, 0, sizeof(k));
		k.cmd = -1;
		k.s = p;
		if (t[p] == '#') {
			k.kind = SYN_COMMENT;
			k.e = len;
			syn_push(s, &k);
			break;
		}
		q = p;
		while (q < len && isdigit((unsigned char)t[q]))
			q++;
		if (!(q < len && (t[q] == '<' || t[q] == '>')))
			q = p;
		if (q < len && is_op(t[q])) {
			e = op_end(t, len, q, &redir, &dup);
			k.e = e;
			if (redir) {
				k.kind = SYN_REDIR;
				target = !dup && t[e - 1] != '&';
			} else {
				k.kind = SYN_OP;
				cmdpos = 1;
				target = 0;
				fnhdr = 0;
				cur_cmd = -1;
			}
			syn_push(s, &k);
			p = e;
			continue;
		}
		e = word_end(t, len, p);
		k.e = e;
		k.kind = SYN_WORD;
		if (target) {
			k.target = 1;
			k.cmd = cur_cmd;
			target = 0;
		} else if (fnhdr == 1) {
			k.fndef = 1;
			k.cmdpos = 1;
			fnhdr = 2;
		} else {
			size_t n = e - p;
			const char *w = t + p;

			if (fnhdr == 2) {
				if (n == 2 && strncmp(w, "()", 2) == 0) {
					k.kw = 1;
					syn_push(s, &k);
					p = e;
					continue;
				}
				fnhdr = 0;
				if (n == 1 && w[0] == '{') {
					k.kw = 1;
					k.cmdpos = 1;
					cmdpos = 1;
					syn_push(s, &k);
					p = e;
					continue;
				}
			}
			if (cmdpos) {
				k.cmdpos = 1;
				if (n == 1 && (w[0] == '{' || w[0] == '}')) {
					k.kw = 1;
					cmdpos = w[0] == '{';
				} else if ((n == 2 && strncmp(w, "fn", 2) == 0) ||
					   (n == 8 && strncmp(w, "function", 8) == 0)) {
					k.kw = 1;
					fnhdr = 1;
					cmdpos = 0;
				} else if (has_fn_suffix(w, n)) {
					k.fndef = 1;
					fnhdr = 2;
					cmdpos = 0;
				} else if (is_assign(w, n)) {
					k.assign = 1;
				} else {
					int idx = s->n;

					k.cmd = idx;
					cur_cmd = idx;
					if (!((n == 7 && strncmp(w, "command", 7) == 0) ||
					      (n == 7 && strncmp(w, "builtin", 7) == 0)))
						cmdpos = 0;
				}
			} else {
				k.cmd = cur_cmd;
				if (n == 2 && strncmp(w, "()", 2) == 0 && s->n > 0 &&
				    s->v[s->n - 1].kind == SYN_WORD && s->v[s->n - 1].cmdpos &&
				    s->v[s->n - 1].cmd == s->n - 1) {
					s->v[s->n - 1].fndef = 1;
					s->v[s->n - 1].cmd = -1;
					k.cmd = -1;
					k.kw = 1;
					fnhdr = 2;
					cur_cmd = -1;
				}
			}
		}
		syn_push(s, &k);
		p = e;
	}
	s->next_cmdpos = cmdpos && !target && fnhdr == 0;
	s->next_target = target;
	s->next_fnhdr = fnhdr;
	s->cur_cmd = cur_cmd;
}

char *syn_unquote(const char *raw, size_t n, int *dyn, int *quote)
{
	char *out = xmalloc(n + 1);
	size_t w = 0;
	size_t i = 0;
	int q = 0;

	if (dyn)
		*dyn = 0;
	while (i < n) {
		char c = raw[i];

		if (q == '\'') {
			if (c == '\'')
				q = 0;
			else
				out[w++] = c;
			i++;
		} else if (q == '"') {
			if (c == '"') {
				q = 0;
				i++;
			} else if (c == '\\' && i + 1 < n && strchr("$\"\\`", raw[i + 1])) {
				out[w++] = raw[i + 1];
				i += 2;
			} else {
				if (c == '$' && dyn)
					*dyn = 1;
				out[w++] = c;
				i++;
			}
		} else if (c == '\'' || c == '"') {
			q = c;
			i++;
		} else if (c == '\\' && i + 1 < n) {
			out[w++] = raw[i + 1];
			i += 2;
		} else {
			if (c == '$' && dyn)
				*dyn = 1;
			out[w++] = c;
			i++;
		}
	}
	out[w] = '\0';
	if (quote)
		*quote = q;
	return out;
}

void syn_cache_reset(void)
{
	int i;

	for (i = 0; i < cache_n; i++) {
		free(cache_name[i]);
		cache_name[i] = NULL;
	}
	cache_n = 0;
	cache_next = 0;
}

static char *tilde_path(const char *name)
{
	const char *home = getenv("HOME");
	size_t hl;
	char *out;

	if (name[0] != '~' || (name[1] != '\0' && name[1] != '/') || !home || !*home)
		return xstrdup(name);
	hl = strlen(home);
	out = xmalloc(hl + strlen(name));
	memcpy(out, home, hl);
	strcpy(out + hl, name + 1);
	return out;
}

static int exec_file(const char *path)
{
	struct stat sb;

	return stat(path, &sb) == 0 && S_ISREG(sb.st_mode) && access(path, X_OK) == 0;
}

static int find_exec(struct state *st, const char *name)
{
	const char *path;
	const char *p;
	char *full;
	size_t nl;
	int found = 0;

	if (strchr(name, '/')) {
		char *t = tilde_path(name);

		found = exec_file(t);
		free(t);
		return found;
	}
	path = var_get(st, "PATH");
	if (!path)
		path = "/usr/local/bin:/usr/bin:/bin";
	nl = strlen(name);
	full = xmalloc(strlen(path) + nl + 3);
	for (p = path; !found;) {
		const char *c = strchr(p, ':');
		size_t dl = c ? (size_t)(c - p) : strlen(p);

		if (dl == 0) {
			full[0] = '.';
			dl = 1;
		} else {
			memcpy(full, p, dl);
		}
		full[dl] = '/';
		memcpy(full + dl + 1, name, nl + 1);
		if (exec_file(full))
			found = 1;
		if (!c)
			break;
		p = c + 1;
	}
	free(full);
	return found;
}

enum cmd_kind syn_cmd_kind(struct state *st, const char *name)
{
	int i;
	int ok;

	if (!*name)
		return CK_BAD;
	if (alias_valid(name) && alias_get(st, name))
		return CK_ALIAS;
	if (func_find(st, name))
		return CK_FUNC;
	if (builtin_find(name, 1) || strcmp(name, "command") == 0 ||
	    strcmp(name, "builtin") == 0)
		return CK_BUILTIN;
	for (i = 0; i < cache_n; i++) {
		if (strcmp(cache_name[i], name) == 0)
			return cache_ok[i] ? CK_EXT : CK_BAD;
	}
	ok = find_exec(st, name);
	if (cache_n < CACHE_MAX) {
		i = cache_n++;
	} else {
		i = cache_next;
		cache_next = (cache_next + 1) % CACHE_MAX;
		free(cache_name[i]);
	}
	cache_name[i] = xstrdup(name);
	cache_ok[i] = ok;
	return ok ? CK_EXT : CK_BAD;
}

static size_t var_span(const char *s, size_t n)
{
	size_t i;

	if (n < 2)
		return 0;
	if (s[1] == '{') {
		for (i = 2; i < n; i++) {
			if (s[i] == '}')
				return i + 1;
		}
		return n;
	}
	if (strchr("?$#@*", s[1]) || isdigit((unsigned char)s[1]))
		return 2;
	if (!id_start(s[1]))
		return 0;
	for (i = 2; i < n && id_char(s[i]); i++)
		;
	return i;
}

static void render_word(struct sb *o, struct sty *cur, const char *w, size_t n,
			const char *base, int overlay)
{
	size_t i = 0;
	int q = 0;

	while (i < n) {
		const char *over = "";
		size_t step = 1;
		char c = w[i];

		if (!overlay) {
			step = cp_len(c);
		} else if (q == '\'') {
			over = ST_STR;
			if (c == '\'')
				q = 0;
			else
				step = cp_len(c);
		} else if (q == '"') {
			over = ST_STR;
			if (c == '\\' && i + 1 < n) {
				step = 1 + cp_len(w[i + 1]);
			} else if (c == '"') {
				q = 0;
			} else if (c == '$') {
				size_t v = var_span(w + i, n - i);

				if (v) {
					over = ST_VAR;
					step = v;
				}
			} else {
				step = cp_len(c);
			}
		} else if (c == '\'' || c == '"') {
			q = c;
			over = ST_STR;
		} else if (c == '\\' && i + 1 < n) {
			step = 1 + cp_len(w[i + 1]);
		} else if (c == '$') {
			size_t v = var_span(w + i, n - i);

			if (v) {
				over = ST_VAR;
				step = v;
			}
		} else {
			step = cp_len(c);
		}
		if (i + step > n)
			step = n - i;
		sty_set(o, cur, base, over);
		sb_put(o, w + i, step);
		i += step;
	}
}

static int path_exists(const char *dq)
{
	char *t;
	int ok;

	if (!*dq || strlen(dq) >= PATH_MAX)
		return 0;
	t = tilde_path(dq);
	ok = access(t, F_OK) == 0;
	free(t);
	return ok;
}

static void render_tok(struct state *st, struct sb *o, struct sty *cur, const char *text,
		       const struct syn_tok *k)
{
	const char *w = text + k->s;
	size_t n = k->e - k->s;
	const char *base = "";
	int overlay = 1;
	int dyn = 0;

	if (k->kind == SYN_COMMENT) {
		sty_set(o, cur, ST_COMMENT, "");
		sb_put(o, w, n);
		return;
	}
	if (k->kind != SYN_WORD) {
		sty_set(o, cur, ST_OP, "");
		sb_put(o, w, n);
		return;
	}
	if (k->fndef) {
		base = ST_FUNC;
		overlay = 0;
	} else if (k->kw) {
		base = ST_BUILTIN;
		overlay = 0;
	} else if (k->assign) {
		base = "";
	} else if (k->cmdpos) {
		char *dq = syn_unquote(w, n, &dyn, NULL);

		overlay = 0;
		if (dyn) {
			overlay = 1;
		} else {
			switch (syn_cmd_kind(st, dq)) {
			case CK_ALIAS:
				base = ST_ALIAS;
				break;
			case CK_FUNC:
				base = ST_FUNC;
				break;
			case CK_BUILTIN:
				base = ST_BUILTIN;
				break;
			case CK_EXT:
				base = ST_EXT;
				break;
			default:
				base = ST_BAD;
				break;
			}
		}
		free(dq);
	} else if (!k->target && n >= 2 && w[0] == '-') {
		base = ST_FLAG;
	} else {
		char *dq = syn_unquote(w, n, &dyn, NULL);

		if (!dyn && path_exists(dq))
			base = ST_PATH;
		free(dq);
	}
	render_word(o, cur, w, n, base, overlay);
}

char *syn_highlight(struct state *st, const char *text)
{
	struct syn s;
	struct sb o = { NULL, 0, 0 };
	struct sty cur = { "", "" };
	size_t len = strlen(text);
	size_t pos = 0;
	int i;

	syn_scan(text, len, &s);
	for (i = 0; i < s.n; i++) {
		sty_set(&o, &cur, "", "");
		if (s.v[i].s > pos)
			sb_put(&o, text + pos, s.v[i].s - pos);
		render_tok(st, &o, &cur, text, &s.v[i]);
		pos = s.v[i].e;
	}
	sty_set(&o, &cur, "", "");
	if (pos < len)
		sb_put(&o, text + pos, len - pos);
	syn_free(&s);
	if (!o.b)
		return xstrdup("");
	return o.b;
}
