#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "kryntal.h"

enum {
	K_NONE = 0x200000,
	K_EOF,
	K_ENTER,
	K_BS,
	K_DEL,
	K_LEFT,
	K_RIGHT,
	K_UP,
	K_DOWN,
	K_HOME,
	K_END,
	K_WLEFT,
	K_WRIGHT,
	K_ESC,
	K_TAB
};

#define KCTRL(c) ((c) & 0x1f)
#define CONT (-1)

struct obuf {
	char *b;
	size_t n;
	size_t cap;
};

struct ed {
	struct state *st;
	struct history *h;
	int color;
	int hl;
	int sug;
	int noghost;
	size_t below;
	char *buf;
	size_t len;
	size_t cap;
	size_t cur;
	size_t crow;
	char *kill;
	char *draft;
	int hpos;
	int searching;
	char q[EDIT_QUERY_MAX];
	size_t qlen;
	int midx;
	size_t moff;
	int dir;
	int failed;
	const char *prompt;
};

static struct termios saved_tio;
static volatile sig_atomic_t raw_on;
static struct sigaction old_term;
static struct sigaction old_hup;
static char last_query[EDIT_QUERY_MAX];

static void on_fatal(int sig)
{
	if (raw_on)
		tcsetattr(STDIN_FILENO, TCSADRAIN, &saved_tio);
	signal(sig, SIG_DFL);
	raise(sig);
}

static void term_restore(void)
{
	if (!raw_on)
		return;
	tcsetattr(STDIN_FILENO, TCSADRAIN, &saved_tio);
	raw_on = 0;
	sigaction(SIGTERM, &old_term, NULL);
	sigaction(SIGHUP, &old_hup, NULL);
}

static int term_raw(void)
{
	struct termios t;
	struct sigaction sa;

	if (tcgetattr(STDIN_FILENO, &saved_tio) != 0)
		return -1;
	t = saved_tio;
	t.c_iflag &= (tcflag_t) ~(IXON | ICRNL | INLCR | ISTRIP | BRKINT);
	t.c_lflag &= (tcflag_t) ~(ICANON | ECHO | IEXTEN | ISIG);
	t.c_cc[VMIN] = 1;
	t.c_cc[VTIME] = 0;
	if (tcsetattr(STDIN_FILENO, TCSADRAIN, &t) != 0)
		return -1;
	raw_on = 1;
	memset(&sa, 0, sizeof(sa));
	sigemptyset(&sa.sa_mask);
	sa.sa_handler = on_fatal;
	sigaction(SIGTERM, &sa, &old_term);
	sigaction(SIGHUP, &sa, &old_hup);
	return 0;
}

int edit_usable(void)
{
	const char *term = getenv("TERM");
	struct termios t;

	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO))
		return 0;
	if (!term || !*term || strcmp(term, "dumb") == 0)
		return 0;
	return tcgetattr(STDIN_FILENO, &t) == 0;
}

static void out_write(const char *b, size_t n)
{
	while (n > 0) {
		ssize_t w = write(STDOUT_FILENO, b, n);

		if (w < 0) {
			if (errno == EINTR)
				continue;
			return;
		}
		b += w;
		n -= (size_t)w;
	}
}

static void ob_put(struct obuf *o, const char *s, size_t n)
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

static void ob_str(struct obuf *o, const char *s)
{
	ob_put(o, s, strlen(s));
}

static void ob_move(struct obuf *o, size_t n, char dir)
{
	char tmp[40];
	int len;

	if (n == 0)
		return;
	len = snprintf(tmp, sizeof(tmp), "\x1b[%zu%c", n, dir);
	if (len > 0)
		ob_put(o, tmp, (size_t)len);
}

static size_t term_width(void)
{
	struct winsize ws;

	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
		return ws.ws_col;
	return 80;
}

static size_t vis_cols(const char *s, size_t n)
{
	size_t i = 0;
	size_t cols = 0;

	while (i < n) {
		unsigned char c = (unsigned char)s[i];

		if (c == 0x1b && i + 1 < n && s[i + 1] == '[') {
			i += 2;
			while (i < n && !((unsigned char)s[i] >= 0x40 &&
					  (unsigned char)s[i] <= 0x7e))
				i++;
			if (i < n)
				i++;
			continue;
		}
		if ((c & 0xc0) != 0x80)
			cols++;
		i++;
	}
	return cols;
}

static void redraw(struct ed *e, const char *prompt, const char *shown, const char *plain,
		   const char *ghost, size_t cur)
{
	struct obuf o = { NULL, 0, 0 };
	size_t w = term_width();
	size_t pw = vis_cols(prompt, strlen(prompt));
	size_t tw = vis_cols(plain, strlen(plain));
	size_t gw = vis_cols(ghost, strlen(ghost));
	size_t cw = vis_cols(plain, cur);
	size_t total = pw + tw + gw;
	size_t endrow = total / w;
	size_t crow = (pw + cw) / w;
	size_t ccol = (pw + cw) % w;

	ob_move(&o, e->crow, 'A');
	ob_str(&o, "\r\x1b[J");
	ob_str(&o, prompt);
	ob_str(&o, shown);
	if (gw > 0) {
		ob_str(&o, e->color ? "\x1b[90m" : "\x1b[2m");
		ob_str(&o, ghost);
		ob_str(&o, "\x1b[0m");
	}
	if (total > 0 && total % w == 0)
		ob_str(&o, "\r\n");
	ob_move(&o, endrow - crow, 'A');
	ob_str(&o, "\r");
	ob_move(&o, ccol, 'C');
	out_write(o.b, o.n);
	free(o.b);
	e->crow = crow;
	e->below = endrow - crow;
}

static void redraw_normal(struct ed *e)
{
	const char *ghost = "";
	char *shown = NULL;

	if (e->sug && !e->noghost && !e->searching && e->cur == e->len && e->len > 0) {
		const char *g = sug_find(&e->st->hist, e->buf);

		if (g)
			ghost = g;
	}
	if (e->hl)
		shown = syn_highlight(e->st, e->buf);
	redraw(e, e->prompt, shown ? shown : e->buf, e->buf, ghost, e->cur);
	free(shown);
}

static int read_byte(int timeout_ms)
{
	unsigned char c;

	for (;;) {
		ssize_t n;

		if (timeout_ms >= 0) {
			struct pollfd p = { STDIN_FILENO, POLLIN, 0 };
			int r = poll(&p, 1, timeout_ms);

			if (r == 0)
				return -1;
			if (r < 0) {
				if (errno == EINTR)
					continue;
				return -2;
			}
		}
		n = read(STDIN_FILENO, &c, 1);
		if (n == 1)
			return c;
		if (n < 0 && errno == EINTR)
			continue;
		return -2;
	}
}

static int read_utf8(int lead)
{
	static const int minv[] = { 0, 0x80, 0x800, 0x10000 };
	int extra;
	int cp;
	int i;

	if (lead >= 0xc2 && lead < 0xe0) {
		extra = 1;
		cp = lead & 0x1f;
	} else if (lead >= 0xe0 && lead < 0xf0) {
		extra = 2;
		cp = lead & 0x0f;
	} else if (lead >= 0xf0 && lead <= 0xf4) {
		extra = 3;
		cp = lead & 0x07;
	} else {
		return K_NONE;
	}
	for (i = 0; i < extra; i++) {
		int b = read_byte(100);

		if (b < 0 || (b & 0xc0) != 0x80)
			return K_NONE;
		cp = (cp << 6) | (b & 0x3f);
	}
	if (cp < minv[extra] || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
		return K_NONE;
	return cp;
}

static int read_csi(void)
{
	int p[2] = { 0, 0 };
	int np = 0;
	int b;

	for (;;) {
		b = read_byte(50);
		if (b < 0)
			return b == -2 ? K_EOF : K_NONE;
		if (b >= '0' && b <= '9') {
			if (p[np] < 10000)
				p[np] = p[np] * 10 + (b - '0');
		} else if (b == ';') {
			if (np < 1)
				np++;
		} else if (b >= 0x40 && b <= 0x7e) {
			break;
		} else if (b < 0x20 || b > 0x3f) {
			return K_NONE;
		}
	}
	switch (b) {
	case 'A':
		return K_UP;
	case 'B':
		return K_DOWN;
	case 'C':
		return p[1] == 5 || p[1] == 3 ? K_WRIGHT : K_RIGHT;
	case 'D':
		return p[1] == 5 || p[1] == 3 ? K_WLEFT : K_LEFT;
	case 'H':
		return K_HOME;
	case 'F':
		return K_END;
	case '~':
		if (p[0] == 1 || p[0] == 7)
			return K_HOME;
		if (p[0] == 3)
			return K_DEL;
		if (p[0] == 4 || p[0] == 8)
			return K_END;
		return K_NONE;
	default:
		return K_NONE;
	}
}

static int read_escape(void)
{
	int b = read_byte(50);

	if (b == -2)
		return K_EOF;
	if (b == -1)
		return K_ESC;
	if (b == '[')
		return read_csi();
	if (b == 'O') {
		b = read_byte(50);
		switch (b) {
		case 'A':
			return K_UP;
		case 'B':
			return K_DOWN;
		case 'C':
			return K_RIGHT;
		case 'D':
			return K_LEFT;
		case 'H':
			return K_HOME;
		case 'F':
			return K_END;
		default:
			return b == -2 ? K_EOF : K_NONE;
		}
	}
	if (b == 'b')
		return K_WLEFT;
	if (b == 'f')
		return K_WRIGHT;
	return K_NONE;
}

static int read_key(void)
{
	int b = read_byte(-1);

	if (b < 0)
		return K_EOF;
	if (b == 0x1b)
		return read_escape();
	if (b == 0x7f || b == 0x08)
		return K_BS;
	if (b == '\r' || b == '\n')
		return K_ENTER;
	if (b == '\t')
		return K_TAB;
	if (b < 0x80)
		return b;
	return read_utf8(b);
}

static size_t encode_utf8(int cp, char *out)
{
	if (cp < 0x80) {
		out[0] = (char)cp;
		return 1;
	}
	if (cp < 0x800) {
		out[0] = (char)(0xc0 | (cp >> 6));
		out[1] = (char)(0x80 | (cp & 0x3f));
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = (char)(0xe0 | (cp >> 12));
		out[1] = (char)(0x80 | ((cp >> 6) & 0x3f));
		out[2] = (char)(0x80 | (cp & 0x3f));
		return 3;
	}
	out[0] = (char)(0xf0 | (cp >> 18));
	out[1] = (char)(0x80 | ((cp >> 12) & 0x3f));
	out[2] = (char)(0x80 | ((cp >> 6) & 0x3f));
	out[3] = (char)(0x80 | (cp & 0x3f));
	return 4;
}

static void buf_reserve(struct ed *e, size_t extra)
{
	if (e->len + extra + 1 > e->cap) {
		while (e->len + extra + 1 > e->cap)
			e->cap = e->cap ? e->cap * 2 : 256;
		e->buf = xrealloc(e->buf, e->cap);
	}
}

static void buf_insert(struct ed *e, const char *s, size_t n)
{
	if (e->len + n > EDIT_LINE_MAX)
		return;
	buf_reserve(e, n);
	memmove(e->buf + e->cur + n, e->buf + e->cur, e->len - e->cur + 1);
	memcpy(e->buf + e->cur, s, n);
	e->len += n;
	e->cur += n;
}

static void buf_delete(struct ed *e, size_t from, size_t to)
{
	if (to <= from || to > e->len)
		return;
	memmove(e->buf + from, e->buf + to, e->len - to + 1);
	e->len -= to - from;
	if (e->cur > to)
		e->cur -= to - from;
	else if (e->cur > from)
		e->cur = from;
}

static void buf_set(struct ed *e, const char *s)
{
	size_t n = strlen(s);

	e->len = 0;
	e->cur = 0;
	buf_reserve(e, n);
	memcpy(e->buf, s, n + 1);
	e->len = n;
	e->cur = n;
}

static size_t prev_cp(const struct ed *e, size_t i)
{
	do
		i--;
	while (i > 0 && ((unsigned char)e->buf[i] & 0xc0) == 0x80);
	return i;
}

static size_t next_cp(const struct ed *e, size_t i)
{
	i++;
	while (i < e->len && ((unsigned char)e->buf[i] & 0xc0) == 0x80)
		i++;
	return i;
}

static size_t word_left(const struct ed *e)
{
	size_t i = e->cur;

	while (i > 0 && e->buf[i - 1] == ' ')
		i--;
	while (i > 0 && e->buf[i - 1] != ' ')
		i--;
	return i;
}

static size_t word_right(const struct ed *e)
{
	size_t i = e->cur;

	while (i < e->len && e->buf[i] == ' ')
		i++;
	while (i < e->len && e->buf[i] != ' ')
		i++;
	return i;
}

static int eligible(const char *s)
{
	for (; *s; s++) {
		if ((unsigned char)*s < 0x20 || *s == 0x7f)
			return 0;
	}
	return 1;
}

static void hist_prev(struct ed *e)
{
	int i = e->hpos - 1;
	const struct hentry *he = e->h->e;

	while (i >= 0 && (!eligible(he[i].cmd) ||
			  (e->hpos < e->h->n && strcmp(he[i].cmd, he[e->hpos].cmd) == 0)))
		i--;
	if (i < 0)
		return;
	if (e->hpos == e->h->n) {
		free(e->draft);
		e->draft = xstrdup(e->buf);
	}
	e->hpos = i;
	buf_set(e, he[i].cmd);
}

static void hist_next(struct ed *e)
{
	int i = e->hpos + 1;
	const struct hentry *he = e->h->e;

	if (e->hpos >= e->h->n)
		return;
	while (i < e->h->n && (!eligible(he[i].cmd) || strcmp(he[i].cmd, he[e->hpos].cmd) == 0))
		i++;
	if (i >= e->h->n) {
		e->hpos = e->h->n;
		buf_set(e, e->draft ? e->draft : "");
		return;
	}
	e->hpos = i;
	buf_set(e, he[i].cmd);
}

static int search_find(const struct ed *e, int from, int dir, const char *skip)
{
	int i;

	for (i = from; i >= 0 && i < e->h->n; i += dir) {
		const char *c = e->h->e[i].cmd;

		if (!eligible(c) || !strstr(c, e->q))
			continue;
		if (skip && strcmp(c, skip) == 0)
			continue;
		return i;
	}
	return -1;
}

static void search_run(struct ed *e, int from, int dir, const char *skip)
{
	int i = search_find(e, from, dir, skip);

	if (i < 0) {
		e->failed = 1;
		return;
	}
	e->midx = i;
	e->moff = (size_t)(strstr(e->h->e[i].cmd, e->q) - e->h->e[i].cmd);
	e->failed = 0;
}

static void search_draw(struct ed *e)
{
	enum msg id;
	struct obuf p = { NULL, 0, 0 };
	const char *text = e->midx >= 0 ? e->h->e[e->midx].cmd : "";

	if (e->dir < 0)
		id = e->failed ? M_SEARCH_REV_FAIL : M_SEARCH_REV;
	else
		id = e->failed ? M_SEARCH_FWD_FAIL : M_SEARCH_FWD;
	ob_str(&p, tr(id));
	ob_str(&p, "`");
	ob_str(&p, e->q);
	ob_str(&p, "': ");
	redraw(e, p.b, text, text, "", e->midx >= 0 ? e->moff : 0);
	free(p.b);
}

static void search_begin(struct ed *e)
{
	e->searching = 1;
	e->q[0] = '\0';
	e->qlen = 0;
	e->midx = -1;
	e->moff = 0;
	e->dir = -1;
	e->failed = 0;
	search_draw(e);
}

static void search_leave(struct ed *e, int accept)
{
	if (e->qlen > 0)
		memcpy(last_query, e->q, e->qlen + 1);
	if (accept && e->midx >= 0) {
		buf_set(e, e->h->e[e->midx].cmd);
		e->cur = e->moff;
		e->hpos = e->h->n;
	}
	e->searching = 0;
}

static int normal_key(struct ed *e, int k);

static int search_key(struct ed *e, int k)
{
	int start;

	switch (k) {
	case KCTRL('r'):
	case KCTRL('s'):
		e->dir = k == KCTRL('r') ? -1 : 1;
		if (e->qlen == 0 && last_query[0]) {
			e->qlen = strlen(last_query);
			memcpy(e->q, last_query, e->qlen + 1);
		}
		if (e->qlen > 0) {
			start = e->midx >= 0 ? e->midx + e->dir : (e->dir < 0 ? e->h->n - 1 : 0);
			search_run(e, start, e->dir, e->midx >= 0 ? e->h->e[e->midx].cmd : NULL);
		}
		break;
	case K_BS:
		if (e->qlen > 0) {
			do
				e->qlen--;
			while (e->qlen > 0 && ((unsigned char)e->q[e->qlen] & 0xc0) == 0x80);
			e->q[e->qlen] = '\0';
		}
		if (e->qlen == 0) {
			e->midx = -1;
			e->moff = 0;
			e->failed = 0;
		} else {
			start = e->midx >= 0 ? e->midx : (e->dir < 0 ? e->h->n - 1 : 0);
			search_run(e, start, e->dir, NULL);
		}
		break;
	case K_ESC:
	case KCTRL('g'):
	case KCTRL('c'):
		search_leave(e, 0);
		redraw_normal(e);
		return CONT;
	case K_NONE:
	case K_TAB:
		return CONT;
	default:
		if (k >= 0x20 && k < K_NONE) {
			char enc[4];
			size_t n = encode_utf8(k, enc);

			if (e->qlen + n < sizeof(e->q)) {
				memcpy(e->q + e->qlen, enc, n);
				e->qlen += n;
				e->q[e->qlen] = '\0';
				start = e->midx >= 0 ? e->midx : (e->dir < 0 ? e->h->n - 1 : 0);
				search_run(e, start, e->dir, NULL);
			}
			break;
		}
		search_leave(e, 1);
		return normal_key(e, k);
	}
	search_draw(e);
	return CONT;
}

static int ask_yes(void)
{
	int k = read_key();

	return k == 'y' || k == 'Y' || k == ' ';
}

static void list_show(struct ed *e, const struct comp *c)
{
	struct obuf o = { NULL, 0, 0 };
	char **labels;
	size_t w = term_width();
	size_t maxw = 0;
	size_t colw;
	size_t ncols;
	size_t nrows;
	size_t r;
	int i;

	e->noghost = 1;
	redraw_normal(e);
	e->noghost = 0;
	ob_move(&o, e->below, 'B');
	ob_str(&o, "\r\n");
	if (c->n > 100) {
		const char *tmpl = tr(M_COMP_QUERY);
		const char *br = strstr(tmpl, "{}");
		char num[16];
		int yes;

		snprintf(num, sizeof(num), "%d", c->n);
		if (br) {
			ob_put(&o, tmpl, (size_t)(br - tmpl));
			ob_str(&o, num);
			ob_str(&o, br + 2);
		} else {
			ob_str(&o, tmpl);
		}
		ob_str(&o, " ");
		out_write(o.b, o.n);
		free(o.b);
		o.b = NULL;
		o.n = 0;
		o.cap = 0;
		yes = ask_yes();
		ob_str(&o, "\r\n");
		if (!yes) {
			out_write(o.b, o.n);
			free(o.b);
			e->crow = 0;
			redraw_normal(e);
			return;
		}
	}
	labels = xmalloc((size_t)c->n * sizeof(*labels));
	for (i = 0; i < c->n; i++) {
		size_t lw;

		labels[i] = comp_label(c, i);
		lw = vis_cols(labels[i], strlen(labels[i]));
		if (lw > maxw)
			maxw = lw;
	}
	colw = maxw + 2;
	ncols = w / colw;
	if (ncols == 0)
		ncols = 1;
	nrows = ((size_t)c->n + ncols - 1) / ncols;
	for (r = 0; r < nrows; r++) {
		size_t col;

		for (col = 0; col < ncols; col++) {
			size_t idx = col * nrows + r;
			size_t lw;
			int isdir;

			if (idx >= (size_t)c->n)
				break;
			isdir = c->items[idx].dir;
			lw = vis_cols(labels[idx], strlen(labels[idx]));
			if (e->color && isdir)
				ob_str(&o, "\x1b[1;34m");
			ob_str(&o, labels[idx]);
			if (e->color && isdir)
				ob_str(&o, "\x1b[0m");
			if (col + 1 < ncols && (col + 1) * nrows + r < (size_t)c->n) {
				size_t pad = colw - lw;

				while (pad-- > 0)
					ob_str(&o, " ");
			}
		}
		ob_str(&o, "\r\n");
	}
	for (i = 0; i < c->n; i++)
		free(labels[i]);
	free(labels);
	out_write(o.b, o.n);
	free(o.b);
	e->crow = 0;
	redraw_normal(e);
}

static void complete_tab(struct ed *e)
{
	struct comp c;
	char *rep;

	comp_run(e->st, e->buf, e->cur, &c);
	if (c.n == 0) {
		out_write("\a", 1);
		comp_free(&c);
		return;
	}
	rep = comp_replacement(&c);
	if (rep) {
		size_t rl = strlen(rep);

		if (e->len - (e->cur - c.from) + rl <= EDIT_LINE_MAX) {
			buf_delete(e, c.from, e->cur);
			buf_insert(e, rep, rl);
		}
		free(rep);
		redraw_normal(e);
		comp_free(&c);
		return;
	}
	if (c.n > 1) {
		list_show(e, &c);
	} else {
		redraw_normal(e);
	}
	comp_free(&c);
}

static int accept_suggestion(struct ed *e, int word)
{
	const char *g;
	size_t n;

	if (!e->sug || e->cur != e->len || e->len == 0)
		return 0;
	g = sug_find(&e->st->hist, e->buf);
	if (!g)
		return 0;
	n = word ? sug_word(g) : strlen(g);
	if (n == 0 || e->len + n > EDIT_LINE_MAX)
		return 0;
	buf_insert(e, g, n);
	return 1;
}

static void kill_set(struct ed *e, size_t from, size_t to)
{
	if (to <= from)
		return;
	free(e->kill);
	e->kill = xstrndup(e->buf + from, to - from);
	buf_delete(e, from, to);
}

static int normal_key(struct ed *e, int k)
{
	switch (k) {
	case K_ENTER:
		e->cur = e->len;
		e->noghost = 1;
		redraw_normal(e);
		out_write("\r\n", 2);
		return EDIT_LINE;
	case K_EOF:
		out_write("\r\n", 2);
		return EDIT_EOF;
	case KCTRL('c'):
		e->noghost = 1;
		redraw_normal(e);
		out_write("^C\r\n", 4);
		return EDIT_INTR;
	case KCTRL('d'):
		if (e->len == 0) {
			out_write("\r\n", 2);
			return EDIT_EOF;
		}
		if (e->cur < e->len)
			buf_delete(e, e->cur, next_cp(e, e->cur));
		break;
	case K_DEL:
		if (e->cur < e->len)
			buf_delete(e, e->cur, next_cp(e, e->cur));
		break;
	case K_BS:
		if (e->cur > 0)
			buf_delete(e, prev_cp(e, e->cur), e->cur);
		break;
	case K_LEFT:
	case KCTRL('b'):
		if (e->cur > 0)
			e->cur = prev_cp(e, e->cur);
		break;
	case K_RIGHT:
	case KCTRL('f'):
		if (accept_suggestion(e, 0))
			break;
		if (e->cur < e->len)
			e->cur = next_cp(e, e->cur);
		break;
	case K_WLEFT:
		e->cur = word_left(e);
		break;
	case K_WRIGHT:
		if (accept_suggestion(e, 1))
			break;
		e->cur = word_right(e);
		break;
	case K_TAB:
		complete_tab(e);
		return CONT;
	case K_HOME:
	case KCTRL('a'):
		e->cur = 0;
		break;
	case K_END:
	case KCTRL('e'):
		e->cur = e->len;
		break;
	case K_UP:
	case KCTRL('p'):
		hist_prev(e);
		break;
	case K_DOWN:
	case KCTRL('n'):
		hist_next(e);
		break;
	case KCTRL('k'):
		kill_set(e, e->cur, e->len);
		break;
	case KCTRL('u'):
		kill_set(e, 0, e->cur);
		break;
	case KCTRL('w'):
		kill_set(e, word_left(e), e->cur);
		break;
	case KCTRL('y'):
		if (e->kill)
			buf_insert(e, e->kill, strlen(e->kill));
		break;
	case KCTRL('l'):
		out_write("\x1b[H\x1b[2J", 7);
		e->crow = 0;
		break;
	case KCTRL('r'):
		search_begin(e);
		return CONT;
	case K_NONE:
	case K_ESC:
		return CONT;
	default:
		if (k >= 0x20 && k < K_NONE) {
			char enc[4];
			size_t n = encode_utf8(k, enc);

			buf_insert(e, enc, n);
		}
		break;
	}
	redraw_normal(e);
	return CONT;
}

static int color_ok(void)
{
	const char *nc = getenv("NO_COLOR");

	return !(nc && *nc);
}

int edit_readline(struct state *st, const char *prompt, char **out)
{
	struct ed e;
	int rc;

	memset(&e, 0, sizeof(e));
	e.st = st;
	e.h = &st->hist;
	e.color = color_ok();
	e.hl = e.color && st->cfg.highlight;
	e.sug = st->cfg.suggest;
	e.below = 0;
	syn_cache_reset();
	e.prompt = prompt;
	e.hpos = e.h->n;
	e.midx = -1;
	e.buf = xmalloc(256);
	e.buf[0] = '\0';
	e.cap = 256;
	if (term_raw() != 0) {
		free(e.buf);
		return EDIT_ERR;
	}
	redraw_normal(&e);
	do {
		int k = read_key();

		rc = e.searching ? search_key(&e, k) : normal_key(&e, k);
	} while (rc == CONT);
	term_restore();
	if (rc == EDIT_LINE) {
		*out = e.buf;
	} else {
		free(e.buf);
		*out = NULL;
	}
	free(e.kill);
	free(e.draft);
	return rc;
}
