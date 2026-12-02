#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "kryntal.h"

struct sb {
	char *b;
	size_t n;
	size_t cap;
};

struct palette {
	const char *name;
	const char *c[PC_COUNT];
};

static const char *const role_names[PC_COUNT] = {
	"dir", "ok", "err", "time", "user", "host", "sep", "dur",
	"git", "git_dirty", "git_staged", "git_untracked"
};

static const struct palette palettes[] = {
	{ "default", { "1;36", "32", "1;31", "90", "33", "35", "90", "33",
		       "34", "31", "32", "33" } },
	{ "solarized", { "38;5;37", "38;5;64", "38;5;160", "38;5;245", "38;5;136",
			 "38;5;125", "38;5;240", "38;5;166",
			 "38;5;33", "38;5;160", "38;5;64", "38;5;136" } },
	{ "nord", { "38;2;136;192;208", "38;2;163;190;140", "38;2;191;97;106",
		    "38;2;76;86;106", "38;2;235;203;139", "38;2;180;142;173",
		    "38;2;76;86;106", "38;2;208;135;112",
		    "38;2;129;161;193", "38;2;191;97;106", "38;2;163;190;140",
		    "38;2;235;203;139" } },
	{ "dracula", { "38;2;139;233;253", "38;2;80;250;123", "38;2;255;85;85",
		       "38;2;98;114;164", "38;2;241;250;140", "38;2;189;147;249",
		       "38;2;98;114;164", "38;2;255;184;108",
		       "38;2;255;121;198", "38;2;255;85;85", "38;2;80;250;123",
		       "38;2;241;250;140" } },
	{ "mono", { "1", "", "1", "2", "", "", "2", "2", "1", "1", "", "2" } },
	{ "none", { "", "", "", "", "", "", "", "", "", "", "", "" } },
};

#define NPALETTES (sizeof(palettes) / sizeof(palettes[0]))

static const char *const color_names[] = {
	"black", "red", "green", "yellow", "blue", "magenta", "cyan", "white"
};

static void sb_put(struct sb *s, const char *p, size_t n)
{
	if (s->n + n + 1 > s->cap) {
		s->cap = (s->n + n + 1) * 2;
		s->b = xrealloc(s->b, s->cap);
	}
	memcpy(s->b + s->n, p, n);
	s->n += n;
	s->b[s->n] = '\0';
}

static void sb_str(struct sb *s, const char *p)
{
	sb_put(s, p, strlen(p));
}

static const struct palette *palette_find(const char *name)
{
	size_t i;

	for (i = 0; i < NPALETTES; i++)
		if (strcasecmp(palettes[i].name, name) == 0)
			return &palettes[i];
	return NULL;
}

const char *prompt_palette_name(const char *name)
{
	const struct palette *pal = palette_find(name);

	return pal ? pal->name : NULL;
}

size_t prompt_palette_count(void)
{
	return NPALETTES;
}

const char *prompt_palette_at(size_t i)
{
	return i < NPALETTES ? palettes[i].name : "";
}

static int sgr_add(char *out, size_t n, const char *part)
{
	size_t len = strlen(out);
	int w;

	w = snprintf(out + len, n - len, "%s%s", len ? ";" : "", part);
	return w < 0 || (size_t)w >= n - len ? -1 : 0;
}

static int hex_digit(int c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static int color_value(const char *t, int bg, char *out, size_t n)
{
	char part[32];
	size_t i;

	if (t[0] == '#' && strlen(t) == 7) {
		int v[6];

		for (i = 0; i < 6; i++) {
			v[i] = hex_digit(t[i + 1]);
			if (v[i] < 0)
				return -1;
		}
		snprintf(part, sizeof(part), "%d;2;%d;%d;%d", bg ? 48 : 38,
			 v[0] * 16 + v[1], v[2] * 16 + v[3], v[4] * 16 + v[5]);
		return sgr_add(out, n, part);
	}
	if (isdigit((unsigned char)t[0])) {
		char *end;
		long v = strtol(t, &end, 10);

		if (*end || v < 0 || v > 255)
			return -1;
		snprintf(part, sizeof(part), "%d;5;%ld", bg ? 48 : 38, v);
		return sgr_add(out, n, part);
	}
	for (i = 0; i < 8; i++) {
		if (strcmp(t, color_names[i]) == 0) {
			snprintf(part, sizeof(part), "%d", (bg ? 40 : 30) + (int)i);
			return sgr_add(out, n, part);
		}
		if (strncmp(t, "bright_", 7) == 0 && strcmp(t + 7, color_names[i]) == 0) {
			snprintf(part, sizeof(part), "%d", (bg ? 100 : 90) + (int)i);
			return sgr_add(out, n, part);
		}
	}
	if (strcmp(t, "gray") == 0 || strcmp(t, "grey") == 0) {
		snprintf(part, sizeof(part), "%d", bg ? 100 : 90);
		return sgr_add(out, n, part);
	}
	return -1;
}

static int sgr_parse(const char *spec, char *out, size_t n)
{
	char buf[PROMPT_COLOR_MAX * 2];
	char *tok;
	char *save = NULL;
	int count = 0;

	out[0] = '\0';
	if (!*spec || strlen(spec) >= sizeof(buf))
		return -1;
	snprintf(buf, sizeof(buf), "%s", spec);
	for (tok = strtok_r(buf, "+, ", &save); tok; tok = strtok_r(NULL, "+, ", &save)) {
		char low[40];
		size_t i;

		if (strlen(tok) >= sizeof(low))
			return -1;
		for (i = 0; tok[i]; i++)
			low[i] = tok[i] == '-' ? '_' : (char)tolower((unsigned char)tok[i]);
		low[i] = '\0';
		count++;
		if (strcmp(low, "none") == 0)
			continue;
		if (strcmp(low, "bold") == 0) {
			if (sgr_add(out, n, "1") != 0)
				return -1;
		} else if (strcmp(low, "dim") == 0) {
			if (sgr_add(out, n, "2") != 0)
				return -1;
		} else if (strcmp(low, "italic") == 0) {
			if (sgr_add(out, n, "3") != 0)
				return -1;
		} else if (strcmp(low, "underline") == 0) {
			if (sgr_add(out, n, "4") != 0)
				return -1;
		} else if (strcmp(low, "reverse") == 0) {
			if (sgr_add(out, n, "7") != 0)
				return -1;
		} else if (strncmp(low, "on_", 3) == 0) {
			if (color_value(low + 3, 1, out, n) != 0)
				return -1;
		} else if (color_value(low, 0, out, n) != 0) {
			return -1;
		}
	}
	return count > 0 ? 0 : -1;
}

static int role_find(const char *name)
{
	int i;

	for (i = 0; i < PC_COUNT; i++)
		if (strcmp(name, role_names[i]) == 0)
			return i;
	return -1;
}

static const char *role_sgr(const struct promptcfg *p, int role)
{
	const struct palette *pal;
	const char *base = p->palette;

	if (p->colorset[role])
		return p->color[role];
	if (p->td.colorset[role])
		return p->td.color[role];
	if (!p->palette_set && p->td.has_palette)
		base = p->td.palette;
	pal = palette_find(base);
	return pal ? pal->c[role] : "";
}

static void emit_sgr(struct sb *s, const char *sgr, int color)
{
	if (!color || !*sgr)
		return;
	sb_str(s, "\x1b[");
	sb_str(s, sgr);
	sb_str(s, "m");
}

static void emit_reset(struct sb *s, int color)
{
	if (color)
		sb_str(s, "\x1b[0m");
}

static int brace_end(const char *f, size_t *len)
{
	const char *e = strchr(f, '}');

	if (!e || e == f || (size_t)(e - f) >= PROMPT_COLOR_MAX)
		return -1;
	*len = (size_t)(e - f);
	return 0;
}

static int brace_valid(const char *name)
{
	char tmp[PROMPT_COLOR_MAX * 2];

	if (strcmp(name, "/") == 0 || strcmp(name, "reset") == 0 ||
	    strcmp(name, "state") == 0 || role_find(name) >= 0)
		return 1;
	return sgr_parse(name, tmp, sizeof(tmp)) == 0;
}

int prompt_fmt_valid(const char *fmt)
{
	const char *p;

	if (!*fmt)
		return 0;
	for (p = fmt; *p; p++) {
		if (*p != '%')
			continue;
		p++;
		if (*p == '{') {
			char name[PROMPT_COLOR_MAX];
			size_t len;

			if (brace_end(p + 1, &len) != 0)
				return 0;
			memcpy(name, p + 1, len);
			name[len] = '\0';
			if (!brace_valid(name))
				return 0;
			p += len + 1;
		} else if (!*p || !strchr("dDuhterTsp|%gGb", *p)) {
			return 0;
		}
	}
	return 1;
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

static size_t u8_len(const char *s)
{
	size_t n = 0;

	for (; *s; s++)
		if (((unsigned char)*s & 0xc0) != 0x80)
			n++;
	return n;
}

static size_t u8_step(const char *s)
{
	size_t n = 1;

	while (((unsigned char)s[n] & 0xc0) == 0x80)
		n++;
	return n;
}

static const char *u8_skip(const char *s, size_t cps)
{
	while (cps > 0 && *s) {
		s += u8_step(s);
		cps--;
	}
	return s;
}

static char *join_path(const char *prefix, const char *ell, const char *const *comp,
		       const size_t *clen, int from, int to, int fish_upto)
{
	struct sb s = { NULL, 0, 0 };
	int i;

	sb_str(&s, prefix);
	if (ell) {
		sb_str(&s, ell);
		if (from < to)
			sb_str(&s, "/");
	}
	for (i = from; i < to; i++) {
		if (i > from)
			sb_str(&s, "/");
		if (i < fish_upto) {
			size_t k = u8_step(comp[i]);

			if (comp[i][0] == '.' && clen[i] > 1)
				k += u8_step(comp[i] + 1);
			sb_put(&s, comp[i], k < clen[i] ? k : clen[i]);
		} else {
			sb_put(&s, comp[i], clen[i]);
		}
	}
	if (!s.b)
		s.b = xstrdup("");
	return s.b;
}

char *prompt_short_path(const char *path, size_t max, int keep, const char *ellipsis, int fish)
{
	const char *rest;
	const char *p;
	const char *comp[PATH_MAX / 2];
	size_t clen[PATH_MAX / 2];
	char prefix[3];
	int n = 0;
	int k;
	int top;
	char *res;

	if (max == 0 || u8_len(path) <= max)
		return xstrdup(path);
	if (path[0] == '~') {
		snprintf(prefix, sizeof(prefix), "~/");
		rest = path[1] == '/' ? path + 2 : path + 1;
	} else if (path[0] == '/') {
		snprintf(prefix, sizeof(prefix), "/");
		rest = path + 1;
	} else {
		prefix[0] = '\0';
		rest = path;
	}
	for (p = rest; *p && n < (int)(sizeof(comp) / sizeof(comp[0]));) {
		const char *e = strchr(p, '/');

		if (!e)
			e = p + strlen(p);
		if (e > p) {
			comp[n] = p;
			clen[n] = (size_t)(e - p);
			n++;
		}
		p = *e ? e + 1 : e;
	}
	if (n == 0)
		return xstrdup(path);
	if (keep < 1)
		keep = 1;
	if (keep > n)
		keep = n;
	if (fish && n > keep) {
		res = join_path(prefix, NULL, comp, clen, 0, n, n - keep);
		if (u8_len(res) <= max)
			return res;
		free(res);
	}
	top = keep < n ? keep : n - 1;
	for (k = top; k >= 1; k--) {
		res = join_path(prefix, ellipsis, comp, clen, n - k, n, 0);
		if (u8_len(res) <= max)
			return res;
		free(res);
	}
	{
		size_t el = u8_len(ellipsis);
		size_t cl;
		struct sb s = { NULL, 0, 0 };
		char *last = xstrndup(comp[n - 1], clen[n - 1]);

		cl = u8_len(last);
		sb_str(&s, ellipsis);
		if (max > el + 1 && cl > max - el)
			sb_str(&s, u8_skip(last, cl - (max - el)));
		else if (max > el + 1)
			sb_str(&s, last);
		else
			sb_str(&s, u8_skip(last, cl > 0 ? cl - 1 : 0));
		free(last);
		return s.b;
	}
}

char *prompt_duration(long ms)
{
	char buf[48];

	if (ms < 0)
		ms = 0;
	if (ms < 1000)
		snprintf(buf, sizeof(buf), "%ldms", ms);
	else if (ms < 10000)
		snprintf(buf, sizeof(buf), "%ld.%lds", ms / 1000, (ms % 1000) / 100);
	else if (ms < 60000)
		snprintf(buf, sizeof(buf), "%lds", ms / 1000);
	else if (ms < 3600000L)
		snprintf(buf, sizeof(buf), "%ldm%02lds", ms / 60000, (ms % 60000) / 1000);
	else if (ms < 86400000L)
		snprintf(buf, sizeof(buf), "%ldh%02ldm", ms / 3600000L, (ms % 3600000L) / 60000);
	else
		snprintf(buf, sizeof(buf), "%ldd%02ldh", ms / 86400000L, (ms % 86400000L) / 3600000L);
	return xstrdup(buf);
}

static void clean(char *s)
{
	for (; *s; s++)
		if ((unsigned char)*s < 0x20 || *s == 0x7f)
			*s = '?';
}

static char *current_dir(const struct promptcfg *p, int full)
{
	char cwd[PATH_MAX];
	const char *home = home_dir();
	char *shown;
	char *res;

	if (!getcwd(cwd, sizeof(cwd)))
		return xstrdup("?");
	if (home && home[0] == '/' && home[1] && strncmp(cwd, home, strlen(home)) == 0 &&
	    (cwd[strlen(home)] == '/' || cwd[strlen(home)] == '\0')) {
		size_t hl = strlen(home);
		size_t need = strlen(cwd) - hl + 2;

		shown = xmalloc(need);
		snprintf(shown, need, "~%s", cwd + hl);
	} else {
		shown = xstrdup(cwd);
	}
	clean(shown);
	if (full)
		return shown;
	res = prompt_short_path(shown, (size_t)p->dir_max, p->dir_keep, p->ellipsis, p->dir_fish);
	free(shown);
	return res;
}

static char *user_name(void)
{
	struct passwd *pw = getpwuid(geteuid());
	const char *u = pw && pw->pw_name ? pw->pw_name : getenv("USER");
	char *r = xstrdup(u && *u ? u : "?");

	clean(r);
	return r;
}

static char *host_name(void)
{
	char h[256];
	char *dot;

	if (gethostname(h, sizeof(h)) != 0)
		return xstrdup("?");
	h[sizeof(h) - 1] = '\0';
	dot = strchr(h, '.');
	if (dot)
		*dot = '\0';
	clean(h);
	return xstrdup(h);
}

static void put_colored(struct sb *s, const struct promptcfg *p, int role, const char *text,
			int color)
{
	const char *sgr = role_sgr(p, role);

	emit_sgr(s, sgr, color);
	sb_str(s, text);
	if (color && *sgr)
		emit_reset(s, 1);
}

static void put_sep(struct sb *s, const struct promptcfg *p, int color)
{
	if (!*p->separator)
		return;
	if (p->separator[strspn(p->separator, " ")] == '\0')
		sb_str(s, p->separator);
	else
		put_colored(s, p, PC_SEP, p->separator, color);
}

static void put_status(struct sb *s, const struct state *st, int color)
{
	const struct promptcfg *p = &st->cfg.pc;
	char num[24];
	char text[PROMPT_TEXT_MAX + 24];

	if (st->status != 0) {
		snprintf(num, sizeof(num), "%d", st->status);
		snprintf(text, sizeof(text), "%s%s", p->status_error, num);
		put_sep(s, p, color);
		put_colored(s, p, PC_ERR, text, color);
	} else if (*p->status_ok) {
		put_sep(s, p, color);
		put_colored(s, p, PC_OK, p->status_ok, color);
	}
}

static void put_symbol(struct sb *s, const struct state *st)
{
	const struct promptcfg *p = &st->cfg.pc;

	if (geteuid() == 0 && *p->symbol_root)
		sb_str(s, p->symbol_root);
	else if (st->status != 0 && *p->symbol_error)
		sb_str(s, p->symbol_error);
	else
		sb_str(s, p->symbol);
}

static char *git_label(const struct promptcfg *p, const struct gitinfo *g)
{
	char shown[GIT_BRANCH_MAX + 2];
	size_t len;
	size_t el;
	char *res;

	snprintf(shown, sizeof(shown), "%s%s", g->detached ? "@" : "", g->branch);
	clean(shown);
	len = u8_len(shown);
	if (p->git_max > 0 && len > (size_t)p->git_max) {
		size_t max = (size_t)p->git_max;
		size_t keep;
		struct sb b = { NULL, 0, 0 };
		const char *cut;

		el = u8_len(p->ellipsis);
		keep = max > el ? max - el : max;
		cut = u8_skip(shown, keep);
		sb_put(&b, shown, (size_t)(cut - shown));
		if (max > el)
			sb_str(&b, p->ellipsis);
		res = b.b;
		return res ? res : xstrdup("");
	}
	return xstrdup(shown);
}

static void put_git_marks(struct sb *s, const struct promptcfg *p, const struct gitinfo *g,
			  int color)
{
	if (!g->status_ok)
		return;
	if (g->staged && *p->git_staged)
		put_colored(s, p, PC_GIT_STAGED, p->git_staged, color);
	if (g->dirty && *p->git_dirty)
		put_colored(s, p, PC_GIT_DIRTY, p->git_dirty, color);
	if (g->untracked && *p->git_untracked)
		put_colored(s, p, PC_GIT_UNTRACKED, p->git_untracked, color);
	if (!g->staged && !g->dirty && !g->untracked && *p->git_clean)
		put_colored(s, p, PC_OK, p->git_clean, color);
}

static const struct gitinfo *git_get(const struct promptcfg *p, struct gitinfo *g, int *done)
{
	if (!*done) {
		git_info(p, g);
		*done = 1;
	}
	return g->found ? g : NULL;
}

char *prompt_render(struct state *st, const char *fmt, int color)
{
	const struct promptcfg *p = &st->cfg.pc;
	struct sb s = { NULL, 0, 0 };
	struct gitinfo gi;
	int gdone = 0;
	const char *f;
	int open = 0;

	for (f = fmt; *f; f++) {
		if (*f != '%') {
			sb_put(&s, f, 1);
			continue;
		}
		f++;
		switch (*f) {
		case 'd':
		case 'D': {
			char *d = current_dir(p, *f == 'D');

			sb_str(&s, d);
			free(d);
			break;
		}
		case 'u': {
			char *u = user_name();

			put_colored(&s, p, PC_USER, u, color);
			free(u);
			break;
		}
		case 'h': {
			char *h = host_name();

			put_colored(&s, p, PC_HOST, h, color);
			free(h);
			break;
		}
		case 't': {
			time_t now = time(NULL);
			struct tm tmv;
			char buf[16];

			if (localtime_r(&now, &tmv) && strftime(buf, sizeof(buf), "%H:%M", &tmv) > 0)
				put_colored(&s, p, PC_TIME, buf, color);
			break;
		}
		case 'e': {
			char num[16];

			snprintf(num, sizeof(num), "%d", st->status);
			sb_str(&s, num);
			break;
		}
		case 'r': {
			char *d = prompt_duration(st->last_ms);

			sb_str(&s, d);
			free(d);
			break;
		}
		case 's':
			put_status(&s, st, color);
			break;
		case 'T':
			if (st->last_ms >= p->duration_min && st->last_ms > 0) {
				char *d = prompt_duration(st->last_ms);

				put_sep(&s, p, color);
				put_colored(&s, p, PC_DUR, d, color);
				free(d);
			}
			break;
		case 'p':
			put_symbol(&s, st);
			break;
		case 'g':
		case 'G':
		case 'b': {
			const struct gitinfo *g = git_get(p, &gi, &gdone);

			if (!g)
				break;
			if (*f == 'b') {
				char *l = git_label(p, g);

				sb_str(&s, l);
				free(l);
			} else if (*f == 'G') {
				put_git_marks(&s, p, g, color);
			} else {
				struct sb marks = { NULL, 0, 0 };
				struct sb head = { NULL, 0, 0 };
				char *l = git_label(p, g);

				put_git_marks(&marks, p, g, color);
				sb_str(&head, p->git_prefix);
				sb_str(&head, l);
				free(l);
				put_sep(&s, p, color);
				put_colored(&s, p, PC_GIT, head.b ? head.b : "", color);
				if (marks.n > 0) {
					sb_str(&s, " ");
					sb_str(&s, marks.b);
				}
				free(head.b);
				free(marks.b);
			}
			break;
		}
		case '|':
			put_sep(&s, p, color);
			break;
		case '%':
			sb_str(&s, "%");
			break;
		case '{': {
			char name[PROMPT_COLOR_MAX];
			char sgr[PROMPT_COLOR_MAX * 2];
			size_t len;
			int role;

			if (brace_end(f + 1, &len) != 0)
				break;
			memcpy(name, f + 1, len);
			name[len] = '\0';
			f += len + 1;
			if (strcmp(name, "/") == 0 || strcmp(name, "reset") == 0) {
				if (open)
					emit_reset(&s, color);
				open = 0;
			} else {
				const char *use = sgr;

				sgr[0] = '\0';
				if (strcmp(name, "state") == 0)
					use = role_sgr(p, st->status ? PC_ERR : PC_OK);
				else if ((role = role_find(name)) >= 0)
					use = role_sgr(p, role);
				else
					sgr_parse(name, sgr, sizeof(sgr));
				if (color && *use) {
					emit_sgr(&s, use, color);
					open = 1;
				}
			}
			break;
		}
		default:
			break;
		}
		if (!*f)
			break;
	}
	if (open)
		emit_reset(&s, color);
	if (!s.b)
		s.b = xstrdup("");
	return s.b;
}

static int set_text(const char *val)
{
	if (strlen(val) >= PROMPT_TEXT_MAX)
		return 1;
	for (; *val; val++)
		if ((unsigned char)*val < 0x20 || *val == 0x7f)
			return 1;
	return 0;
}

static int set_int(const char *val, long lo, long hi, long *out)
{
	char *end;
	long v;

	errno = 0;
	v = strtol(val, &end, 10);
	if (errno || end == val || *end || v < lo || v > hi)
		return 1;
	*out = v;
	return 0;
}

void prompt_cfg_init(struct config *c)
{
	struct promptcfg *p = &c->pc;

	memset(p, 0, sizeof(*p));
	snprintf(c->prompt, sizeof(c->prompt), "%s", DEFAULT_PROMPT);
	snprintf(p->cont, sizeof(p->cont), "%s", CONT_PROMPT);
	snprintf(p->palette, sizeof(p->palette), "default");
	snprintf(p->symbol, sizeof(p->symbol), ">");
	snprintf(p->symbol_root, sizeof(p->symbol_root), "#");
	snprintf(p->separator, sizeof(p->separator), " ");
	snprintf(p->status_error, sizeof(p->status_error), "rc=");
	snprintf(p->ellipsis, sizeof(p->ellipsis), "...");
	p->duration_min = 1000;
	p->dir_max = 40;
	p->dir_keep = 2;
	p->git = 1;
	p->git_timeout = GIT_TIMEOUT_DEFAULT;
	p->git_max = 24;
	snprintf(p->git_dirty, sizeof(p->git_dirty), "*");
	snprintf(p->git_staged, sizeof(p->git_staged), "+");
	snprintf(p->git_untracked, sizeof(p->git_untracked), "?");
}

int prompt_cfg_key(struct config *c, const char *key, const char *val)
{
	struct promptcfg *p = &c->pc;
	long v;
	int i;

	if (strcasecmp(key, "prompt") == 0) {
		if (!prompt_fmt_valid(val) || strlen(val) >= sizeof(c->prompt))
			return 1;
		snprintf(c->prompt, sizeof(c->prompt), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "prompt_cont") == 0) {
		if (!prompt_fmt_valid(val) || strlen(val) >= sizeof(p->cont))
			return 1;
		snprintf(p->cont, sizeof(p->cont), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "palette") == 0) {
		const struct palette *pal = palette_find(val);

		if (!pal)
			return 1;
		snprintf(p->palette, sizeof(p->palette), "%s", pal->name);
		p->palette_set = 1;
		return 0;
	}
	if (strcasecmp(key, "symbol") == 0) {
		if (!*val || set_text(val))
			return 1;
		snprintf(p->symbol, sizeof(p->symbol), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "symbol_error") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->symbol_error, sizeof(p->symbol_error), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "symbol_root") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->symbol_root, sizeof(p->symbol_root), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "separator") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->separator, sizeof(p->separator), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "status_ok") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->status_ok, sizeof(p->status_ok), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "status_error") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->status_error, sizeof(p->status_error), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "dir_ellipsis") == 0) {
		if (!*val || set_text(val))
			return 1;
		snprintf(p->ellipsis, sizeof(p->ellipsis), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "dir_max") == 0) {
		if (set_int(val, 0, 4096, &v) || (v > 0 && v < 8))
			return 1;
		p->dir_max = (int)v;
		return 0;
	}
	if (strcasecmp(key, "dir_keep") == 0) {
		if (set_int(val, 1, 64, &v))
			return 1;
		p->dir_keep = (int)v;
		return 0;
	}
	if (strcasecmp(key, "dir_style") == 0) {
		if (strcasecmp(val, "fish") == 0)
			p->dir_fish = 1;
		else if (strcasecmp(val, "truncate") == 0)
			p->dir_fish = 0;
		else
			return 1;
		return 0;
	}
	if (strcasecmp(key, "duration_min") == 0) {
		if (set_int(val, 0, 86400000L, &v))
			return 1;
		p->duration_min = v;
		return 0;
	}
	if (strcasecmp(key, "git") == 0) {
		if (strcasecmp(val, "on") == 0 || strcasecmp(val, "yes") == 0 ||
		    strcasecmp(val, "true") == 0 || strcmp(val, "1") == 0)
			p->git = 1;
		else if (strcasecmp(val, "off") == 0 || strcasecmp(val, "no") == 0 ||
			 strcasecmp(val, "false") == 0 || strcmp(val, "0") == 0)
			p->git = 0;
		else
			return 1;
		return 0;
	}
	if (strcasecmp(key, "git_timeout") == 0) {
		if (set_int(val, 20, 10000, &v))
			return 1;
		p->git_timeout = v;
		return 0;
	}
	if (strcasecmp(key, "git_max") == 0) {
		if (set_int(val, 0, 255, &v) || (v > 0 && v < 4))
			return 1;
		p->git_max = (int)v;
		return 0;
	}
	if (strcasecmp(key, "git_prefix") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->git_prefix, sizeof(p->git_prefix), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "git_dirty") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->git_dirty, sizeof(p->git_dirty), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "git_staged") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->git_staged, sizeof(p->git_staged), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "git_untracked") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->git_untracked, sizeof(p->git_untracked), "%s", val);
		return 0;
	}
	if (strcasecmp(key, "git_clean") == 0) {
		if (set_text(val))
			return 1;
		snprintf(p->git_clean, sizeof(p->git_clean), "%s", val);
		return 0;
	}
	if (strncasecmp(key, "color_", 6) == 0) {
		for (i = 0; i < PC_COUNT; i++) {
			if (strcasecmp(key + 6, role_names[i]) == 0) {
				char tmp[PROMPT_COLOR_MAX];

				if (sgr_parse(val, tmp, sizeof(tmp)) != 0)
					return 1;
				snprintf(p->color[i], sizeof(p->color[i]), "%s", tmp);
				p->colorset[i] = 1;
				return 0;
			}
		}
	}
	return -1;
}

int prompt_theme_key(struct themedata *t, const char *key, const char *val)
{
	int i;

	if (strcasecmp(key, "palette") == 0) {
		const struct palette *pal = palette_find(val);

		if (!pal)
			return 1;
		snprintf(t->palette, sizeof(t->palette), "%s", pal->name);
		t->has_palette = 1;
		return 0;
	}
	if (strncasecmp(key, "color_", 6) == 0) {
		for (i = 0; i < PC_COUNT; i++) {
			if (strcasecmp(key + 6, role_names[i]) == 0) {
				char tmp[PROMPT_COLOR_MAX];

				if (sgr_parse(val, tmp, sizeof(tmp)) != 0)
					return 1;
				snprintf(t->color[i], sizeof(t->color[i]), "%s", tmp);
				t->colorset[i] = 1;
				return 0;
			}
		}
	}
	return -1;
}

void prompt_config_print(const struct config *c)
{
	const struct promptcfg *p = &c->pc;
	char line[PROMPT_MAX + 64];
	char num[16];

	snprintf(line, sizeof(line), "palette = %s", p->palette);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "theme = %s", p->theme);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "prompt_cont = %s", p->cont);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "symbol = %s", p->symbol);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "symbol_error = %s", p->symbol_error);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "symbol_root = %s", p->symbol_root);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "separator = \"%s\"", p->separator);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "status_ok = %s", p->status_ok);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "status_error = %s", p->status_error);
	say(stdout, M_CFG_LINE, line);
	snprintf(num, sizeof(num), "%d", p->dir_max);
	snprintf(line, sizeof(line), "dir_max = %s", num);
	say(stdout, M_CFG_LINE, line);
	snprintf(num, sizeof(num), "%d", p->dir_keep);
	snprintf(line, sizeof(line), "dir_keep = %s", num);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "dir_style = %s", p->dir_fish ? "fish" : "truncate");
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "dir_ellipsis = %s", p->ellipsis);
	say(stdout, M_CFG_LINE, line);
	snprintf(num, sizeof(num), "%ld", p->duration_min);
	snprintf(line, sizeof(line), "duration_min = %s", num);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "git = %s", p->git ? "on" : "off");
	say(stdout, M_CFG_LINE, line);
	snprintf(num, sizeof(num), "%ld", p->git_timeout);
	snprintf(line, sizeof(line), "git_timeout = %s", num);
	say(stdout, M_CFG_LINE, line);
	snprintf(num, sizeof(num), "%d", p->git_max);
	snprintf(line, sizeof(line), "git_max = %s", num);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "git_prefix = \"%s\"", p->git_prefix);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "git_dirty = %s", p->git_dirty);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "git_staged = %s", p->git_staged);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "git_untracked = %s", p->git_untracked);
	say(stdout, M_CFG_LINE, line);
	snprintf(line, sizeof(line), "git_clean = %s", p->git_clean);
	say(stdout, M_CFG_LINE, line);
}
