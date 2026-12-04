#include <errno.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

struct sb {
	char *p;
	size_t n;
	size_t cap;
};

struct palette {
	const char *name;
	const char *c[PC_COUNT];
};

struct rx {
	struct state *st;
	const struct promptcfg *p;
	int color;
	int failed;
	int open;
	char cur[128];
	struct sb b;
	struct gitinfo g;
	int gitgot;
};

static const char *const role_names[PC_COUNT] = {
	"dir", "ok", "err", "time", "user", "host", "sep", "dur",
	"git", "git_dirty", "git_staged", "git_untracked"
};

static const char *const base_colors[8] = {
	"black", "red", "green", "yellow", "blue", "magenta", "cyan", "white"
};

static const struct palette palettes[] = {
	{ "default", { "bold+cyan", "green", "bold+red", "gray", "green", "yellow", "gray", "yellow",
		       "blue", "red", "green", "yellow" } },
	{ "solarized", { "37", "64", "bold+160", "66", "64", "136", "66", "136",
			 "61", "166", "64", "37" } },
	{ "nord", { "#88c0d0", "#a3be8c", "bold+#bf616a", "#616e88", "#a3be8c", "#ebcb8b",
		    "#616e88", "#ebcb8b", "#b48ead", "#d08770", "#a3be8c", "#81a1c1" } },
	{ "dracula", { "#8be9fd", "#50fa7b", "bold+#ff5555", "#6272a4", "#50fa7b", "#f1fa8c",
		       "#6272a4", "#f1fa8c", "#bd93f9", "#ffb86c", "#50fa7b", "#ff79c6" } },
	{ "mono", { "bold", "none", "bold+underline", "dim", "none", "none", "dim", "dim",
		    "bold", "bold", "none", "dim" } },
	{ "none", { "none", "none", "none", "none", "none", "none", "none", "none",
		    "none", "none", "none", "none" } }
};

#define NPAL (sizeof(palettes) / sizeof(palettes[0]))

static void sb_put(struct sb *b, const char *s, size_t n)
{
	if (b->n + n + 1 > b->cap) {
		size_t c = b->cap ? b->cap : 128;

		while (c < b->n + n + 1)
			c *= 2;
		b->p = xrealloc(b->p, c);
		b->cap = c;
	}
	memcpy(b->p + b->n, s, n);
	b->n += n;
	b->p[b->n] = '\0';
}

static void sb_str(struct sb *b, const char *s)
{
	sb_put(b, s, strlen(s));
}

static void sb_chr(struct sb *b, char c)
{
	sb_put(b, &c, 1);
}

static size_t cols(const char *s)
{
	return str_width(s);
}

static size_t cut_bytes(const char *s, size_t c)
{
	size_t i = 0;
	size_t w = 0;
	size_t n = strlen(s);

	while (i < n) {
		size_t a;
		int cw = utf8_cwidth(utf8_decode(s + i, n - i, &a));

		if (w + (size_t)cw > c)
			break;
		w += (size_t)cw;
		i += a;
	}
	return i;
}

static const char *tail_cols(const char *s, size_t c)
{
	size_t total = cols(s);
	size_t n = strlen(s);

	while (total > c && *s) {
		size_t a;

		total -= (size_t)utf8_cwidth(utf8_decode(s, n, &a));
		s += a;
		n -= a;
	}
	return s;
}

static char *clean(const char *s)
{
	char *r = xstrdup(s);
	char *w;

	for (w = r; *w; w++) {
		if ((unsigned char)*w < 0x20 || (unsigned char)*w == 0x7f)
			*w = '?';
	}
	return r;
}

static int role_index(const char *name)
{
	int i;

	for (i = 0; i < PC_COUNT; i++) {
		if (strcmp(name, role_names[i]) == 0)
			return i;
	}
	return -1;
}

static int hexv(int c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static int fin(int r, size_t on)
{
	return (r < 0 || (size_t)r >= on) ? -1 : 0;
}

static int token_codes(const char *t, size_t n, char *out, size_t on)
{
	static const struct {
		const char *name;
		const char *code;
	} attrs[] = {
		{ "bold", "1" }, { "dim", "2" }, { "italic", "3" }, { "underline", "4" }, { "reverse", "7" }
	};
	char w[40];
	const char *s;
	int bg = 0;
	int bright = 0;
	size_t i;

	out[0] = '\0';
	if (n == 0 || n >= sizeof(w))
		return -1;
	memcpy(w, t, n);
	w[n] = '\0';
	s = w;
	if (strcmp(s, "none") == 0)
		return 0;
	for (i = 0; i < sizeof(attrs) / sizeof(attrs[0]); i++) {
		if (strcmp(s, attrs[i].name) == 0)
			return fin(snprintf(out, on, "%s", attrs[i].code), on);
	}
	if (strncmp(s, "on_", 3) == 0) {
		bg = 1;
		s += 3;
	}
	if (s[0] == '#') {
		int v[6];

		if (strlen(s) != 7)
			return -1;
		for (i = 0; i < 6; i++) {
			v[i] = hexv((unsigned char)s[i + 1]);
			if (v[i] < 0)
				return -1;
		}
		return fin(snprintf(out, on, "%d;2;%d;%d;%d", bg ? 48 : 38, v[0] * 16 + v[1],
				    v[2] * 16 + v[3], v[4] * 16 + v[5]), on);
	}
	if (s[0] >= '0' && s[0] <= '9') {
		size_t l = strlen(s);
		long v = 0;

		if (l > 3)
			return -1;
		for (i = 0; i < l; i++) {
			if (s[i] < '0' || s[i] > '9')
				return -1;
			v = v * 10 + (s[i] - '0');
		}
		if (v > 255)
			return -1;
		return fin(snprintf(out, on, "%d;5;%ld", bg ? 48 : 38, v), on);
	}
	if (strncmp(s, "bright_", 7) == 0) {
		bright = 1;
		s += 7;
	}
	if (!bright && (strcmp(s, "gray") == 0 || strcmp(s, "grey") == 0))
		return fin(snprintf(out, on, "%d", bg ? 100 : 90), on);
	for (i = 0; i < 8; i++) {
		if (strcmp(s, base_colors[i]) == 0)
			return fin(snprintf(out, on, "%d", (bg ? 40 : 30) + (int)i + (bright ? 60 : 0)), on);
	}
	return -1;
}

static int app(char *out, size_t on, const char *codes)
{
	size_t l = strlen(out);
	size_t c = strlen(codes);

	if (c == 0)
		return 0;
	if (l + c + (l ? 1 : 0) + 1 > on)
		return -1;
	if (l)
		out[l++] = ';';
	memcpy(out + l, codes, c + 1);
	return 0;
}

static const char *palette_spec(const char *name, int role)
{
	size_t i;

	for (i = 0; i < NPAL; i++) {
		if (strcasecmp(palettes[i].name, name) == 0)
			return palettes[i].c[role];
	}
	return palettes[0].c[role];
}

static const char *role_spec(const struct promptcfg *p, int role)
{
	const char *pal;

	if (p->colorset[role])
		return p->color[role];
	if (p->td.colorset[role])
		return p->td.color[role];
	pal = p->palette_set ? p->palette : (p->td.has_palette ? p->td.palette : "default");
	return palette_spec(pal, role);
}

static int sgr_spec(const struct promptcfg *p, int failed, const char *s, size_t n, int roles,
		    char *out, size_t on);

static int sgr_tok(const struct promptcfg *p, int failed, const char *t, size_t n, int roles,
		   char *codes, size_t cn)
{
	char name[24];

	codes[0] = '\0';
	if (roles && n > 0 && n < sizeof(name)) {
		int r;

		memcpy(name, t, n);
		name[n] = '\0';
		r = strcmp(name, "state") == 0 ? (failed ? PC_ERR : PC_OK) : role_index(name);
		if (r >= 0) {
			const char *sp;

			if (!p)
				return 0;
			sp = role_spec(p, r);
			return sgr_spec(p, failed, sp, strlen(sp), 0, codes, cn);
		}
	}
	return token_codes(t, n, codes, cn);
}

static int sgr_spec(const struct promptcfg *p, int failed, const char *s, size_t n, int roles,
		    char *out, size_t on)
{
	size_t i = 0;

	out[0] = '\0';
	for (;;) {
		char codes[96];
		size_t j = i;

		while (j < n && s[j] != '+')
			j++;
		if (sgr_tok(p, failed, s + i, j - i, roles, codes, sizeof(codes)) < 0 || app(out, on, codes) < 0)
			return -1;
		if (j >= n)
			break;
		i = j + 1;
	}
	return 0;
}

static void sb_sgr(struct rx *x, const char *sgr)
{
	sb_str(&x->b, "\033[");
	sb_str(&x->b, sgr);
	sb_chr(&x->b, 'm');
}

static void emit(struct rx *x, int role, const char *text)
{
	char sgr[128];
	const char *sp;

	if (!*text)
		return;
	sp = role_spec(x->p, role);
	if (x->color && sgr_spec(x->p, x->failed, sp, strlen(sp), 0, sgr, sizeof(sgr)) == 0 && sgr[0]) {
		sb_sgr(x, sgr);
		sb_str(&x->b, text);
		sb_str(&x->b, "\033[0m");
		if (x->open)
			sb_sgr(x, x->cur);
	} else {
		sb_str(&x->b, text);
	}
}

static void emit_sep(struct rx *x, const char *text)
{
	const char *c;

	for (c = text; *c; c++) {
		if (*c != ' ' && *c != '\t') {
			emit(x, PC_SEP, text);
			return;
		}
	}
	sb_str(&x->b, text);
}

static void color_open(struct rx *x, const char *s, size_t n)
{
	char sgr[128];

	if (!x->color)
		return;
	if ((n == 1 && s[0] == '/') || (n == 5 && strncmp(s, "reset", 5) == 0)) {
		if (x->open) {
			sb_str(&x->b, "\033[0m");
			x->open = 0;
		}
		return;
	}
	if (sgr_spec(x->p, x->failed, s, n, 1, sgr, sizeof(sgr)) < 0 || !sgr[0])
		return;
	sb_sgr(x, sgr);
	memcpy(x->cur, sgr, strlen(sgr) + 1);
	x->open = 1;
}

static int set_color(char *dst, size_t dn, unsigned char *flag, const char *val)
{
	char tmp[128];
	size_t n = strlen(val);

	if (n >= dn)
		return 1;
	if (n == 0)
		val = "none";
	if (sgr_spec(NULL, 0, val, strlen(val), 0, tmp, sizeof(tmp)) < 0)
		return 1;
	memcpy(dst, val, strlen(val) + 1);
	*flag = 1;
	return 0;
}

static int set_text(char *dst, size_t dn, const char *val)
{
	size_t i;
	size_t n = strlen(val);

	if (n >= dn)
		return 1;
	for (i = 0; i < n; i++) {
		if ((unsigned char)val[i] < 0x20 || (unsigned char)val[i] == 0x7f)
			return 1;
	}
	memcpy(dst, val, n + 1);
	return 0;
}

static int set_num(const char *val, long lo, long hi, long *out)
{
	char *end;
	long v;

	if (!*val || *val < '0' || *val > '9')
		return 1;
	errno = 0;
	v = strtol(val, &end, 10);
	if (errno || *end || v < lo || v > hi)
		return 1;
	*out = v;
	return 0;
}

static int set_bool(const char *v, int *out)
{
	if (strcasecmp(v, "on") == 0 || strcasecmp(v, "yes") == 0 || strcasecmp(v, "true") == 0 ||
	    strcmp(v, "1") == 0) {
		*out = 1;
		return 0;
	}
	if (strcasecmp(v, "off") == 0 || strcasecmp(v, "no") == 0 || strcasecmp(v, "false") == 0 ||
	    strcmp(v, "0") == 0) {
		*out = 0;
		return 0;
	}
	return 1;
}

int prompt_fmt_valid(const char *fmt)
{
	const char *s;
	char tmp[128];

	for (s = fmt; *s; s++) {
		if (*s != '%')
			continue;
		s++;
		switch (*s) {
		case 'd': case 'D': case 'u': case 'h': case 't': case 's': case 'T':
		case 'e': case 'r': case 'g': case 'G': case 'b': case 'p': case '|': case '%':
			break;
		case '{': {
			const char *e = strchr(s + 1, '}');
			size_t n;

			if (!e)
				return 0;
			n = (size_t)(e - (s + 1));
			if (!((n == 1 && s[1] == '/') || (n == 5 && strncmp(s + 1, "reset", 5) == 0)) &&
			    sgr_spec(NULL, 0, s + 1, n, 1, tmp, sizeof(tmp)) < 0)
				return 0;
			s = e;
			break;
		}
		default:
			return 0;
		}
	}
	return 1;
}

void prompt_cfg_init(struct config *c)
{
	struct promptcfg *p = &c->pc;

	snprintf(c->prompt, sizeof(c->prompt), "%s", DEFAULT_PROMPT);
	snprintf(p->cont, sizeof(p->cont), "%s", CONT_PROMPT);
	snprintf(p->palette, sizeof(p->palette), "%s", "default");
	snprintf(p->symbol, sizeof(p->symbol), "%s", ">");
	snprintf(p->symbol_root, sizeof(p->symbol_root), "%s", "#");
	snprintf(p->separator, sizeof(p->separator), "%s", " ");
	snprintf(p->status_error, sizeof(p->status_error), "%s", "rc=");
	snprintf(p->ellipsis, sizeof(p->ellipsis), "%s", "...");
	snprintf(p->git_dirty, sizeof(p->git_dirty), "%s", "*");
	snprintf(p->git_staged, sizeof(p->git_staged), "%s", "+");
	snprintf(p->git_untracked, sizeof(p->git_untracked), "%s", "?");
	p->git = 1;
	p->git_timeout = GIT_TIMEOUT_DEFAULT;
	p->git_max = 24;
	p->duration_min = 1000;
	p->dir_max = 40;
	p->dir_keep = 2;
	p->dir_fish = 0;
}

int prompt_cfg_key(struct config *c, const char *key, const char *val)
{
	struct promptcfg *p = &c->pc;
	long n;
	int b;

	if (strncasecmp(key, "color_", 6) == 0) {
		char lk[24];
		int r;
		size_t i;

		if (strlen(key + 6) >= sizeof(lk))
			return -1;
		for (i = 0; key[6 + i]; i++)
			lk[i] = (char)((key[6 + i] >= 'A' && key[6 + i] <= 'Z') ? key[6 + i] + 32 : key[6 + i]);
		lk[i] = '\0';
		r = role_index(lk);
		if (r < 0)
			return -1;
		return set_color(p->color[r], sizeof(p->color[r]), &p->colorset[r], val);
	}
	if (strcasecmp(key, "prompt") == 0) {
		if (strlen(val) >= sizeof(c->prompt) || !prompt_fmt_valid(val))
			return 1;
		memcpy(c->prompt, val, strlen(val) + 1);
		return 0;
	}
	if (strcasecmp(key, "prompt_cont") == 0) {
		if (strlen(val) >= sizeof(p->cont) || !prompt_fmt_valid(val))
			return 1;
		memcpy(p->cont, val, strlen(val) + 1);
		return 0;
	}
	if (strcasecmp(key, "palette") == 0) {
		const char *name = prompt_palette_name(val);

		if (!name)
			return 1;
		snprintf(p->palette, sizeof(p->palette), "%s", name);
		p->palette_set = 1;
		return 0;
	}
	if (strcasecmp(key, "symbol") == 0) {
		if (!val[0])
			return 1;
		return set_text(p->symbol, sizeof(p->symbol), val);
	}
	if (strcasecmp(key, "symbol_error") == 0)
		return set_text(p->symbol_error, sizeof(p->symbol_error), val);
	if (strcasecmp(key, "symbol_root") == 0)
		return set_text(p->symbol_root, sizeof(p->symbol_root), val);
	if (strcasecmp(key, "separator") == 0)
		return set_text(p->separator, sizeof(p->separator), val);
	if (strcasecmp(key, "status_ok") == 0)
		return set_text(p->status_ok, sizeof(p->status_ok), val);
	if (strcasecmp(key, "status_error") == 0)
		return set_text(p->status_error, sizeof(p->status_error), val);
	if (strcasecmp(key, "dir_ellipsis") == 0)
		return set_text(p->ellipsis, sizeof(p->ellipsis), val);
	if (strcasecmp(key, "git_prefix") == 0)
		return set_text(p->git_prefix, sizeof(p->git_prefix), val);
	if (strcasecmp(key, "git_dirty") == 0)
		return set_text(p->git_dirty, sizeof(p->git_dirty), val);
	if (strcasecmp(key, "git_staged") == 0)
		return set_text(p->git_staged, sizeof(p->git_staged), val);
	if (strcasecmp(key, "git_untracked") == 0)
		return set_text(p->git_untracked, sizeof(p->git_untracked), val);
	if (strcasecmp(key, "git_clean") == 0)
		return set_text(p->git_clean, sizeof(p->git_clean), val);
	if (strcasecmp(key, "git") == 0) {
		if (set_bool(val, &b))
			return 1;
		p->git = b;
		return 0;
	}
	if (strcasecmp(key, "git_timeout") == 0) {
		if (set_num(val, 20, 10000, &n))
			return 1;
		p->git_timeout = n;
		return 0;
	}
	if (strcasecmp(key, "git_max") == 0) {
		if (set_num(val, 0, 256, &n) || (n != 0 && n < 4))
			return 1;
		p->git_max = (int)n;
		return 0;
	}
	if (strcasecmp(key, "duration_min") == 0) {
		if (set_num(val, 0, 86400000L, &n))
			return 1;
		p->duration_min = n;
		return 0;
	}
	if (strcasecmp(key, "dir_max") == 0) {
		if (set_num(val, 0, 1000, &n) || (n != 0 && n < 8))
			return 1;
		p->dir_max = (int)n;
		return 0;
	}
	if (strcasecmp(key, "dir_keep") == 0) {
		if (set_num(val, 1, 16, &n))
			return 1;
		p->dir_keep = (int)n;
		return 0;
	}
	if (strcasecmp(key, "dir_style") == 0) {
		if (strcasecmp(val, "truncate") == 0)
			p->dir_fish = 0;
		else if (strcasecmp(val, "fish") == 0)
			p->dir_fish = 1;
		else
			return 1;
		return 0;
	}
	return -1;
}

int prompt_theme_key(struct themedata *t, const char *key, const char *val)
{
	if (strcasecmp(key, "palette") == 0) {
		const char *name = prompt_palette_name(val);

		if (!name)
			return 1;
		snprintf(t->palette, sizeof(t->palette), "%s", name);
		t->has_palette = 1;
		return 0;
	}
	if (strncasecmp(key, "color_", 6) == 0) {
		char lk[24];
		int r;
		size_t i;

		if (strlen(key + 6) >= sizeof(lk))
			return -1;
		for (i = 0; key[6 + i]; i++)
			lk[i] = (char)((key[6 + i] >= 'A' && key[6 + i] <= 'Z') ? key[6 + i] + 32 : key[6 + i]);
		lk[i] = '\0';
		r = role_index(lk);
		if (r < 0)
			return -1;
		return set_color(t->color[r], sizeof(t->color[r]), &t->colorset[r], val);
	}
	return -1;
}

const char *prompt_palette_name(const char *name)
{
	size_t i;

	for (i = 0; i < NPAL; i++) {
		if (strcasecmp(palettes[i].name, name) == 0)
			return palettes[i].name;
	}
	return NULL;
}

size_t prompt_palette_count(void)
{
	return NPAL;
}

const char *prompt_palette_at(size_t i)
{
	return i < NPAL ? palettes[i].name : NULL;
}

int prompt_color_ok(void)
{
	const char *nc = getenv("NO_COLOR");
	const char *term = getenv("TERM");

	if (nc && *nc)
		return 0;
	if (!term || !*term || strcmp(term, "dumb") == 0)
		return 0;
	return isatty(STDOUT_FILENO);
}

char *prompt_duration(long ms)
{
	char buf[40];
	long s;
	int r;

	if (ms < 0)
		ms = 0;
	if (ms < 1000) {
		r = snprintf(buf, sizeof(buf), "%ldms", ms);
	} else if (ms < 10000) {
		r = snprintf(buf, sizeof(buf), "%ld.%lds", ms / 1000, (ms % 1000) / 100);
	} else {
		s = ms / 1000;
		if (s < 60)
			r = snprintf(buf, sizeof(buf), "%lds", s);
		else if (s < 3600)
			r = snprintf(buf, sizeof(buf), "%ldm%02lds", s / 60, s % 60);
		else if (s < 86400)
			r = snprintf(buf, sizeof(buf), "%ldh%02ldm", s / 3600, (s % 3600) / 60);
		else
			r = snprintf(buf, sizeof(buf), "%ldd%02ldh", s / 86400, (s % 86400) / 3600);
	}
	(void)r;
	return xstrdup(buf);
}

char *prompt_short_path(const char *path, size_t max, int keep, const char *ellipsis, int fish)
{
	const char *pre = "";
	const char *p = path;
	char *w;
	char **cv;
	size_t n = 0;
	size_t kp;
	size_t i;
	size_t k;
	size_t ec;
	char *tok;
	const char *last;
	struct sb b;
	char *res;

	if (max == 0 || cols(path) <= max)
		return xstrdup(path);
	if (p[0] == '~' && (p[1] == '/' || p[1] == '\0')) {
		pre = "~";
		p++;
	} else if (p[0] == '/') {
		pre = "/";
	}
	w = xstrdup(p);
	cv = xmalloc(sizeof(char *) * (strlen(p) / 2 + 2));
	for (tok = w; *tok;) {
		while (*tok == '/')
			tok++;
		if (!*tok)
			break;
		cv[n++] = tok;
		while (*tok && *tok != '/')
			tok++;
		if (*tok)
			*tok++ = '\0';
	}
	if (n == 0) {
		free(w);
		free(cv);
		return xstrdup(path);
	}
	kp = keep < 1 ? 1 : (size_t)keep;
	if (kp > n)
		kp = n;
	if (fish) {
		memset(&b, 0, sizeof(b));
		sb_str(&b, pre);
		for (i = 0; i < n; i++) {
			if (b.n && b.p[b.n - 1] != '/')
				sb_chr(&b, '/');
			if (i < n - kp)
				sb_put(&b, cv[i], cut_bytes(cv[i], cv[i][0] == '.' ? 2 : 1));
			else
				sb_str(&b, cv[i]);
		}
		if (cols(b.p) <= max) {
			free(w);
			free(cv);
			return b.p;
		}
		free(b.p);
	}
	for (k = (kp < n ? kp : n - 1); k >= 1; k--) {
		memset(&b, 0, sizeof(b));
		sb_str(&b, pre);
		if (b.n && b.p[b.n - 1] != '/')
			sb_chr(&b, '/');
		sb_str(&b, ellipsis);
		for (i = n - k; i < n; i++) {
			sb_chr(&b, '/');
			sb_str(&b, cv[i]);
		}
		if (cols(b.p) <= max) {
			free(w);
			free(cv);
			return b.p;
		}
		free(b.p);
	}
	last = cv[n - 1];
	ec = cols(ellipsis);
	memset(&b, 0, sizeof(b));
	if (ec + 1 + cols(last) <= max) {
		sb_str(&b, ellipsis);
		sb_chr(&b, '/');
		sb_str(&b, last);
	} else if (cols(last) <= max) {
		sb_str(&b, last);
	} else if (ec < max) {
		sb_str(&b, ellipsis);
		sb_str(&b, tail_cols(last, max - ec));
	} else {
		sb_str(&b, tail_cols(last, max));
	}
	res = b.p;
	free(w);
	free(cv);
	return res;
}

static char *clip(const char *s, int max, const char *ell)
{
	char *c = clean(s);
	size_t mc = (size_t)max;
	size_t ec;
	size_t cut;
	char *r;

	if (max <= 0 || cols(c) <= mc)
		return c;
	ec = cols(ell);
	if (ec >= mc) {
		c[cut_bytes(c, mc)] = '\0';
		return c;
	}
	cut = cut_bytes(c, mc - ec);
	r = xmalloc(cut + strlen(ell) + 1);
	memcpy(r, c, cut);
	memcpy(r + cut, ell, strlen(ell) + 1);
	free(c);
	return r;
}

static char *dir_text(struct rx *x, int full)
{
	char cwd[PATH_MAX];
	char tmp[PATH_MAX + 2];
	const char *home;
	size_t hl;
	char *c;

	if (!getcwd(cwd, sizeof(cwd))) {
		cwd[0] = '?';
		cwd[1] = '\0';
	}
	home = home_dir();
	hl = home ? strlen(home) : 0;
	if (hl > 1 && strncmp(cwd, home, hl) == 0 && (cwd[hl] == '/' || cwd[hl] == '\0')) {
		tmp[0] = '~';
		memcpy(tmp + 1, cwd + hl, strlen(cwd + hl) + 1);
	} else {
		memcpy(tmp, cwd, strlen(cwd) + 1);
	}
	c = clean(tmp);
	if (!full && x->p->dir_max > 0) {
		char *s = prompt_short_path(c, (size_t)x->p->dir_max, x->p->dir_keep, x->p->ellipsis,
					    x->p->dir_fish);

		free(c);
		c = s;
	}
	return c;
}

static void git_get(struct rx *x)
{
	if (!x->gitgot) {
		git_info(x->p, &x->g);
		x->gitgot = 1;
	}
}

static int git_marks(struct rx *x, int lead)
{
	const struct promptcfg *p = x->p;
	const struct gitinfo *g = &x->g;
	int count = 0;

	if (!g->status_ok)
		return 0;
	if (g->staged && p->git_staged[0]) {
		if (lead && !count)
			sb_chr(&x->b, ' ');
		emit(x, PC_GIT_STAGED, p->git_staged);
		count++;
	}
	if (g->dirty && p->git_dirty[0]) {
		if (lead && !count)
			sb_chr(&x->b, ' ');
		emit(x, PC_GIT_DIRTY, p->git_dirty);
		count++;
	}
	if (g->untracked && p->git_untracked[0]) {
		if (lead && !count)
			sb_chr(&x->b, ' ');
		emit(x, PC_GIT_UNTRACKED, p->git_untracked);
		count++;
	}
	if (!g->staged && !g->dirty && !g->untracked && p->git_clean[0]) {
		if (lead)
			sb_chr(&x->b, ' ');
		emit(x, PC_OK, p->git_clean);
		count++;
	}
	return count;
}

static void tok_status(struct rx *x)
{
	const struct promptcfg *p = x->p;
	char text[PROMPT_TEXT_MAX + 16];
	int r;

	if (x->st->status != 0) {
		emit_sep(x, p->separator);
		r = snprintf(text, sizeof(text), "%s%d", p->status_error, x->st->status);
		(void)r;
		emit(x, PC_ERR, text);
	} else if (p->status_ok[0]) {
		emit_sep(x, p->separator);
		emit(x, PC_OK, p->status_ok);
	}
}

static void tok_duration(struct rx *x)
{
	if (x->st->last_ms > 0 && x->st->last_ms >= x->p->duration_min) {
		char *d = prompt_duration(x->st->last_ms);

		emit_sep(x, x->p->separator);
		emit(x, PC_DUR, d);
		free(d);
	}
}

static void tok_git(struct rx *x)
{
	const struct promptcfg *p = x->p;
	char *br;
	char *text;
	size_t n;

	git_get(x);
	if (!x->g.found)
		return;
	br = clip(x->g.branch, p->git_max, p->ellipsis);
	n = strlen(p->git_prefix) + strlen(br) + 1;
	text = xmalloc(n);
	snprintf(text, n, "%s%s", p->git_prefix, br);
	emit_sep(x, p->separator);
	emit(x, PC_GIT, text);
	free(text);
	free(br);
	git_marks(x, 1);
}

static void tok_user(struct rx *x)
{
	const struct passwd *pw = getpwuid(geteuid());
	const char *u = pw && pw->pw_name ? pw->pw_name : getenv("USER");
	char *c = clean(u && *u ? u : "?");

	emit(x, PC_USER, c);
	free(c);
}

static void tok_host(struct rx *x)
{
	char h[256];
	char *dot;
	char *c;

	if (gethostname(h, sizeof(h)) != 0)
		memcpy(h, "?", 2);
	h[sizeof(h) - 1] = '\0';
	dot = strchr(h, '.');
	if (dot)
		*dot = '\0';
	c = clean(h);
	emit(x, PC_HOST, c);
	free(c);
}

static void tok_time(struct rx *x)
{
	char buf[16];
	time_t t = time(NULL);
	struct tm tmv;

	if (localtime_r(&t, &tmv) && strftime(buf, sizeof(buf), "%H:%M", &tmv) > 0)
		emit(x, PC_TIME, buf);
}

static void tok_symbol(struct rx *x)
{
	const struct promptcfg *p = x->p;
	const char *s = p->symbol;

	if (geteuid() == 0 && p->symbol_root[0])
		s = p->symbol_root;
	else if (x->failed && p->symbol_error[0])
		s = p->symbol_error;
	sb_str(&x->b, s);
}

char *prompt_render(struct state *st, const char *fmt, int color)
{
	struct rx x;
	const char *s = fmt;

	memset(&x, 0, sizeof(x));
	x.st = st;
	x.p = &st->cfg.pc;
	x.color = color;
	x.failed = st->status != 0;
	while (*s) {
		if (*s != '%') {
			const char *e = s;

			while (*e && *e != '%')
				e++;
			sb_put(&x.b, s, (size_t)(e - s));
			s = e;
			continue;
		}
		s++;
		switch (*s) {
		case 'd':
		case 'D': {
			char *d = dir_text(&x, *s == 'D');

			sb_str(&x.b, d);
			free(d);
			break;
		}
		case 'u':
			tok_user(&x);
			break;
		case 'h':
			tok_host(&x);
			break;
		case 't':
			tok_time(&x);
			break;
		case 's':
			tok_status(&x);
			break;
		case 'T':
			tok_duration(&x);
			break;
		case 'e': {
			char num[16];
			int r = snprintf(num, sizeof(num), "%d", st->status);

			(void)r;
			sb_str(&x.b, num);
			break;
		}
		case 'r': {
			char *d = prompt_duration(st->last_ms);

			sb_str(&x.b, d);
			free(d);
			break;
		}
		case 'g':
			tok_git(&x);
			break;
		case 'G':
			git_get(&x);
			if (x.g.found)
				git_marks(&x, 0);
			break;
		case 'b':
			git_get(&x);
			if (x.g.found) {
				char *br = clip(x.g.branch, x.p->git_max, x.p->ellipsis);

				sb_str(&x.b, br);
				free(br);
			}
			break;
		case 'p':
			tok_symbol(&x);
			break;
		case '|':
			emit(&x, PC_SEP, x.p->separator);
			break;
		case '%':
			sb_chr(&x.b, '%');
			break;
		case '{': {
			const char *e = strchr(s + 1, '}');

			if (!e) {
				sb_str(&x.b, "%{");
				break;
			}
			color_open(&x, s + 1, (size_t)(e - (s + 1)));
			s = e;
			break;
		}
		case '\0':
			sb_chr(&x.b, '%');
			continue;
		default:
			sb_chr(&x.b, '%');
			sb_chr(&x.b, *s);
			break;
		}
		s++;
	}
	if (x.open)
		sb_str(&x.b, "\033[0m");
	if (!x.b.p)
		return xstrdup("");
	return x.b.p;
}

static void pline(const char *key, const char *val, int quote)
{
	char buf[PROMPT_MAX + 96];
	int r;

	if (quote)
		r = snprintf(buf, sizeof(buf), "%s = \"%s\"", key, val);
	else
		r = snprintf(buf, sizeof(buf), "%s = %s", key, val);
	(void)r;
	say(stdout, M_CFG_LINE, buf);
}

static void pnum(const char *key, long v)
{
	char num[32];
	int r = snprintf(num, sizeof(num), "%ld", v);

	(void)r;
	pline(key, num, 0);
}

void prompt_config_print(const struct config *c)
{
	const struct promptcfg *p = &c->pc;
	char key[40];
	int i;

	pline("palette", p->palette_set ? p->palette : (p->td.has_palette ? p->td.palette : "default"), 0);
	pline("theme", p->theme, 0);
	for (i = 0; i < PC_COUNT; i++) {
		int r = snprintf(key, sizeof(key), "color_%s", role_names[i]);

		(void)r;
		pline(key, role_spec(p, i), 1);
	}
	pline("prompt_cont", p->cont, 1);
	pline("symbol", p->symbol, 1);
	pline("symbol_error", p->symbol_error, 1);
	pline("symbol_root", p->symbol_root, 1);
	pline("separator", p->separator, 1);
	pline("status_ok", p->status_ok, 1);
	pline("status_error", p->status_error, 1);
	pnum("duration_min", p->duration_min);
	pnum("dir_max", p->dir_max);
	pnum("dir_keep", p->dir_keep);
	pline("dir_style", p->dir_fish ? "fish" : "truncate", 0);
	pline("dir_ellipsis", p->ellipsis, 1);
	pline("git", p->git ? "on" : "off", 0);
	pnum("git_timeout", p->git_timeout);
	pnum("git_max", p->git_max);
	pline("git_prefix", p->git_prefix, 1);
	pline("git_staged", p->git_staged, 0);
	pline("git_dirty", p->git_dirty, 0);
	pline("git_untracked", p->git_untracked, 0);
	pline("git_clean", p->git_clean, 1);
}
