#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "kryntal.h"

#define CTL(c) ((c) & 0x1f)
#define LIST_ASK 100

enum {
	K_CHAR = 256,
	K_UP,
	K_DOWN,
	K_LEFT,
	K_RIGHT,
	K_HOME,
	K_END,
	K_DEL,
	K_WLEFT,
	K_WRIGHT,
	K_ESC,
	K_EOF,
	K_IGN
};

enum { SR_CANCEL, SR_CONT, SR_ENTER, SR_EOF };

struct key {
	int code;
	char u[8];
	size_t n;
};

struct ob {
	char *b;
	size_t n;
	size_t cap;
};

struct pos {
	int row;
	int col;
};

struct ed {
	struct state *st;
	char *buf;
	size_t len;
	size_t cap;
	size_t cur;
	int row;
	int hl;
	int color;
	int sugg;
};

static char *killbuf;
static char lastq[EDIT_QUERY_MAX + 1];

static void ob_put(struct ob *o, const char *s, size_t n)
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

static void ob_str(struct ob *o, const char *s)
{
	ob_put(o, s, strlen(s));
}

static void ob_csi(struct ob *o, int v, char fin)
{
	char t[24];
	int k = snprintf(t, sizeof(t), "\033[%d%c", v, fin);

	if (k > 0)
		ob_put(o, t, (size_t)k);
}

static void ob_flush(struct ob *o)
{
	size_t off = 0;

	while (off < o->n) {
		ssize_t w = write(STDOUT_FILENO, o->b + off, o->n - off);

		if (w < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		off += (size_t)w;
	}
	free(o->b);
	o->b = NULL;
	o->n = 0;
	o->cap = 0;
}

static void out_str(const char *s)
{
	struct ob o = { NULL, 0, 0 };

	ob_str(&o, s);
	ob_flush(&o);
}

static int term_cols(void)
{
	struct winsize ws;

	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 1)
		return (int)ws.ws_col;
	return 80;
}

static unsigned decode(const char *s, size_t n, size_t *adv)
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

static int cwidth(unsigned cp)
{
	if (cp < 0x20 || (cp >= 0x7f && cp < 0xa0))
		return 0;
	if ((cp >= 0x300 && cp <= 0x36f) || (cp >= 0x200b && cp <= 0x200f) ||
	    (cp >= 0xfe00 && cp <= 0xfe0f) || cp == 0xfeff)
		return 0;
	if ((cp >= 0x1100 && cp <= 0x115f) || (cp >= 0x2e80 && cp <= 0xa4cf) ||
	    (cp >= 0xac00 && cp <= 0xd7a3) || (cp >= 0xf900 && cp <= 0xfaff) ||
	    (cp >= 0xfe30 && cp <= 0xfe6f) || (cp >= 0xff00 && cp <= 0xff60) ||
	    (cp >= 0xffe0 && cp <= 0xffe6) || (cp >= 0x1f300 && cp <= 0x1f64f) ||
	    (cp >= 0x1f900 && cp <= 0x1f9ff) || (cp >= 0x20000 && cp <= 0x3fffd))
		return 2;
	return 1;
}

static size_t str_width(const char *s)
{
	size_t n = strlen(s);
	size_t i = 0;
	size_t w = 0;

	while (i < n) {
		size_t a;
		unsigned cp = decode(s + i, n - i, &a);

		i += a;
		w += (size_t)cwidth(cp);
	}
	return w;
}

static void adv_pos(struct pos *p, int w, int cols)
{
	if (w <= 0)
		return;
	if (p->col + w > cols) {
		p->row++;
		p->col = 0;
	}
	p->col += w;
}

static void sim_str(const char *s, size_t n, struct pos *p, int cols)
{
	size_t i = 0;

	while (i < n) {
		unsigned char c = (unsigned char)s[i];
		size_t a;
		unsigned cp;

		if (c == 0x1b) {
			i++;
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
			continue;
		}
		if (c == 1 || c == 2) {
			i++;
			continue;
		}
		if (c == '\n') {
			p->row++;
			p->col = 0;
			i++;
			continue;
		}
		if (c == '\r') {
			p->col = 0;
			i++;
			continue;
		}
		cp = decode(s + i, n - i, &a);
		i += a;
		adv_pos(p, cwidth(cp), cols);
	}
}

static int rd(int ms)
{
	unsigned char c;

	for (;;) {
		ssize_t r;

		if (ms >= 0) {
			struct pollfd p;
			int pr;

			p.fd = STDIN_FILENO;
			p.events = POLLIN;
			p.revents = 0;
			pr = poll(&p, 1, ms);
			if (pr < 0) {
				if (errno == EINTR)
					continue;
				return -2;
			}
			if (pr == 0)
				return -1;
		}
		r = read(STDIN_FILENO, &c, 1);
		if (r == 1)
			return (int)c;
		if (r < 0 && errno == EINTR)
			continue;
		return -2;
	}
}

static void esc_key(struct key *k)
{
	int c = rd(100);
	char par[16];
	size_t np = 0;
	int f;

	if (c == -1) {
		k->code = K_ESC;
		return;
	}
	if (c == -2) {
		k->code = K_EOF;
		return;
	}
	k->code = K_IGN;
	if (c == '[') {
		for (;;) {
			f = rd(100);
			if (f < 0)
				return;
			if (f >= 0x40 && f <= 0x7e)
				break;
			if (np < sizeof(par) - 1)
				par[np++] = (char)f;
		}
		par[np] = '\0';
		switch (f) {
		case 'A':
			k->code = K_UP;
			break;
		case 'B':
			k->code = K_DOWN;
			break;
		case 'C':
		case 'D':
			if (np > 0 && (par[np - 1] == '5' || par[np - 1] == '3'))
				k->code = f == 'C' ? K_WRIGHT : K_WLEFT;
			else
				k->code = f == 'C' ? K_RIGHT : K_LEFT;
			break;
		case 'H':
			k->code = K_HOME;
			break;
		case 'F':
			k->code = K_END;
			break;
		case '~':
			if (strcmp(par, "1") == 0 || strcmp(par, "7") == 0)
				k->code = K_HOME;
			else if (strcmp(par, "4") == 0 || strcmp(par, "8") == 0)
				k->code = K_END;
			else if (strcmp(par, "3") == 0)
				k->code = K_DEL;
			break;
		default:
			break;
		}
		return;
	}
	if (c == 'O') {
		f = rd(100);
		switch (f) {
		case 'A':
			k->code = K_UP;
			break;
		case 'B':
			k->code = K_DOWN;
			break;
		case 'C':
			k->code = K_RIGHT;
			break;
		case 'D':
			k->code = K_LEFT;
			break;
		case 'H':
			k->code = K_HOME;
			break;
		case 'F':
			k->code = K_END;
			break;
		default:
			break;
		}
		return;
	}
	if (c == 'b')
		k->code = K_WLEFT;
	else if (c == 'f')
		k->code = K_WRIGHT;
}

static void read_key(struct key *k)
{
	int c = rd(-1);
	size_t need;
	size_t i;

	memset(k, 0, sizeof(*k));
	if (c < 0) {
		k->code = K_EOF;
		return;
	}
	if (c == 0x1b) {
		esc_key(k);
		return;
	}
	if (c < 0x20 || c == 0x7f) {
		k->code = c;
		return;
	}
	k->u[0] = (char)c;
	k->n = 1;
	k->code = K_CHAR;
	if (c < 0x80)
		return;
	if (c >= 0xc2 && c <= 0xdf)
		need = 2;
	else if (c >= 0xe0 && c <= 0xef)
		need = 3;
	else if (c >= 0xf0 && c <= 0xf4)
		need = 4;
	else {
		k->code = K_IGN;
		return;
	}
	for (i = 1; i < need; i++) {
		int d = rd(200);

		if (d < 0 || (d & 0xc0) != 0x80) {
			k->code = K_IGN;
			return;
		}
		k->u[i] = (char)d;
		k->n++;
	}
}

static void reserve(struct ed *e, size_t need)
{
	if (need + 1 > e->cap) {
		size_t c = e->cap * 2;

		if (c < need + 1)
			c = need + 1;
		e->buf = xrealloc(e->buf, c);
		e->cap = c;
	}
}

static void set_line(struct ed *e, const char *s)
{
	size_t n = strlen(s);

	if (n > EDIT_LINE_MAX)
		n = EDIT_LINE_MAX;
	reserve(e, n);
	memcpy(e->buf, s, n);
	e->buf[n] = '\0';
	e->len = n;
	e->cur = n;
}

static void ins(struct ed *e, const char *s, size_t n)
{
	if (e->len + n > EDIT_LINE_MAX)
		return;
	reserve(e, e->len + n);
	memmove(e->buf + e->cur + n, e->buf + e->cur, e->len - e->cur + 1);
	memcpy(e->buf + e->cur, s, n);
	e->len += n;
	e->cur += n;
}

static void del_range(struct ed *e, size_t a, size_t b)
{
	if (a >= b)
		return;
	memmove(e->buf + a, e->buf + b, e->len - b + 1);
	e->len -= b - a;
	if (e->cur > e->len)
		e->cur = e->len;
	if (e->cur > a)
		e->cur = a;
}

static size_t prev_char(const struct ed *e, size_t p)
{
	if (p == 0)
		return 0;
	p--;
	while (p > 0 && ((unsigned char)e->buf[p] & 0xc0) == 0x80)
		p--;
	return p;
}

static size_t next_char(const struct ed *e, size_t p)
{
	if (p >= e->len)
		return e->len;
	p++;
	while (p < e->len && ((unsigned char)e->buf[p] & 0xc0) == 0x80)
		p++;
	return p;
}

static size_t word_left(const struct ed *e)
{
	size_t p = e->cur;

	while (p > 0 && e->buf[p - 1] == ' ')
		p--;
	while (p > 0 && e->buf[p - 1] != ' ')
		p--;
	return p;
}

static size_t word_right(const struct ed *e)
{
	size_t p = e->cur;

	while (p < e->len && e->buf[p] == ' ')
		p++;
	while (p < e->len && e->buf[p] != ' ')
		p++;
	return p;
}

static void set_kill(const char *s, size_t n)
{
	free(killbuf);
	killbuf = xstrndup(s, n);
}

static int plain(const char *s)
{
	for (; *s; s++) {
		if ((unsigned char)*s < 0x20 || *s == 0x7f)
			return 0;
	}
	return 1;
}

static const char *cur_sugg(const struct ed *e)
{
	if (!e->sugg || e->cur != e->len || e->len == 0)
		return NULL;
	return sug_find(&e->st->hist, e->buf);
}

static void draw(struct ed *e, const char *prompt, const char *text, size_t tlen,
		 size_t cur, const char *sugg, int hl)
{
	struct ob o = { NULL, 0, 0 };
	struct pos pe = { 0, 0 };
	struct pos cp;
	int cols = term_cols();
	char *hs = NULL;
	int up;

	if (e->row > 0)
		ob_csi(&o, e->row, 'A');
	ob_str(&o, "\r\033[J");
	ob_str(&o, prompt);
	if (hl && tlen > 0)
		hs = syn_highlight(e->st, text);
	if (hs)
		ob_str(&o, hs);
	else
		ob_put(&o, text, tlen);
	free(hs);
	sim_str(prompt, strlen(prompt), &pe, cols);
	cp = pe;
	sim_str(text, cur, &cp, cols);
	sim_str(text, tlen, &pe, cols);
	if (sugg) {
		ob_str(&o, e->color ? "\033[90m" : "\033[2m");
		ob_str(&o, sugg);
		ob_str(&o, "\033[0m");
		sim_str(sugg, strlen(sugg), &pe, cols);
	}
	if (pe.col >= cols) {
		ob_str(&o, "\r\n");
		pe.row++;
		pe.col = 0;
	}
	if (cp.col >= cols) {
		cp.row++;
		cp.col = 0;
	}
	up = pe.row - cp.row;
	if (up > 0)
		ob_csi(&o, up, 'A');
	ob_str(&o, "\r");
	if (cp.col > 0)
		ob_csi(&o, cp.col, 'C');
	e->row = cp.row;
	ob_flush(&o);
}

static void draw_line(struct ed *e, const char *prompt)
{
	draw(e, prompt, e->buf, e->len, e->cur, cur_sugg(e), e->hl);
}

static void finish(struct ed *e, const char *prompt, const char *tail)
{
	draw(e, prompt, e->buf, e->len, e->len, NULL, e->hl);
	out_str(tail);
	e->row = 0;
}

static int read_yn(void)
{
	struct key k;

	read_key(&k);
	return k.code == K_CHAR && k.n == 1 && (k.u[0] == 'y' || k.u[0] == 'Y');
}

static void list_items(struct ed *e, const char *prompt, struct comp *c)
{
	struct ob o = { NULL, 0, 0 };
	struct pos pe = { 0, 0 };
	int cols = term_cols();
	int down;
	char **lab;
	size_t maxw = 0;
	size_t colw;
	int ncol;
	int nrow;
	int r;
	int i;

	sim_str(prompt, strlen(prompt), &pe, cols);
	sim_str(e->buf, e->len, &pe, cols);
	if (pe.col >= cols) {
		pe.row++;
		pe.col = 0;
	}
	down = pe.row - e->row;
	if (down > 0)
		ob_csi(&o, down, 'B');
	ob_str(&o, "\r\n");
	e->row = 0;
	if (c->n > LIST_ASK) {
		char num[16];
		char *q;

		snprintf(num, sizeof(num), "%d", c->n);
		q = msg_fmt(M_COMP_QUERY, num, NULL);
		ob_str(&o, q);
		free(q);
		ob_flush(&o);
		if (!read_yn()) {
			out_str("\r\n");
			return;
		}
		ob_str(&o, "\r\n");
	}
	lab = xmalloc((size_t)c->n * sizeof(*lab));
	for (i = 0; i < c->n; i++) {
		size_t w;

		lab[i] = comp_label(c, i);
		w = str_width(lab[i]);
		if (w > maxw)
			maxw = w;
	}
	colw = maxw + 2;
	ncol = (int)((size_t)cols / colw);
	if (ncol < 1)
		ncol = 1;
	if (ncol > c->n)
		ncol = c->n;
	nrow = (c->n + ncol - 1) / ncol;
	for (r = 0; r < nrow; r++) {
		int col;

		for (col = 0; col < ncol; col++) {
			int idx = col * nrow + r;

			if (idx >= c->n)
				break;
			ob_str(&o, lab[idx]);
			if (col + 1 < ncol && (col + 1) * nrow + r < c->n) {
				size_t w = str_width(lab[idx]);

				for (; w < colw; w++)
					ob_str(&o, " ");
			}
		}
		ob_str(&o, "\r\n");
	}
	for (i = 0; i < c->n; i++)
		free(lab[i]);
	free(lab);
	ob_flush(&o);
}

static void complete_tab(struct ed *e, const char *prompt)
{
	struct comp c;
	char *rep;

	comp_run(e->st, e->buf, e->cur, &c);
	if (c.n == 0 || c.kind == COMP_NONE) {
		out_str("\a");
		comp_free(&c);
		return;
	}
	rep = comp_replacement(&c);
	if (rep) {
		size_t from = c.from;
		size_t rl = strlen(rep);
		size_t tail = e->len - e->cur;
		char *rest = xstrndup(e->buf + e->cur, tail);

		if (from > e->cur)
			from = e->cur;
		e->len = from;
		e->buf[e->len] = '\0';
		e->cur = e->len;
		ins(e, rep, rl);
		{
			size_t at = e->cur;

			ins(e, rest, tail);
			e->cur = at;
		}
		free(rest);
		free(rep);
	} else if (c.n > 1) {
		list_items(e, prompt, &c);
	} else {
		out_str("\a");
	}
	comp_free(&c);
}

static int hfind(const struct history *h, int from, int step, const char *q, const char *differ)
{
	int i;

	for (i = from; i >= 0 && i < h->n; i += step) {
		const char *c = h->e[i].cmd;

		if (!plain(c) || !strstr(c, q))
			continue;
		if (differ && strcmp(c, differ) == 0)
			continue;
		return i;
	}
	return -1;
}

static int search_loop(struct ed *e, struct key *replay)
{
	const struct history *h = &e->st->hist;
	char q[EDIT_QUERY_MAX + 1];
	size_t ql = 0;
	int mi = -1;
	int fwd = 0;
	int fail = 0;
	int rc = -1;
	char *orig = xstrdup(e->buf);
	size_t ocur = e->cur;
	struct key k;

	q[0] = '\0';
	memset(&k, 0, sizeof(k));
	k.code = CTL('R');
	while (rc < 0) {
		const char *cmd = mi >= 0 ? h->e[mi].cmd : NULL;
		int r;

		switch (k.code) {
		case K_CHAR:
			if (ql + k.n <= EDIT_QUERY_MAX) {
				memcpy(q + ql, k.u, k.n);
				ql += k.n;
				q[ql] = '\0';
				r = hfind(h, mi >= 0 ? mi : (fwd ? 0 : h->n - 1), fwd ? 1 : -1, q, NULL);
				fail = r < 0;
				if (r >= 0)
					mi = r;
			}
			break;
		case 127:
		case 8:
			if (ql > 0) {
				ql--;
				while (ql > 0 && ((unsigned char)q[ql] & 0xc0) == 0x80)
					ql--;
				q[ql] = '\0';
				if (ql == 0) {
					mi = -1;
					fail = 0;
				} else {
					r = hfind(h, h->n - 1, -1, q, NULL);
					fail = r < 0;
					if (r >= 0)
						mi = r;
				}
			}
			break;
		case CTL('R'):
		case CTL('S'):
			fwd = k.code == CTL('S');
			if (ql == 0 && lastq[0]) {
				ql = strlen(lastq);
				memcpy(q, lastq, ql + 1);
				cmd = NULL;
				mi = -1;
			}
			if (ql > 0) {
				int start;

				if (fwd)
					start = mi >= 0 ? mi + 1 : 0;
				else
					start = mi >= 0 ? mi - 1 : h->n - 1;
				r = hfind(h, start, fwd ? 1 : -1, q, cmd);
				fail = r < 0;
				if (r >= 0)
					mi = r;
			}
			break;
		case K_ESC:
		case CTL('G'):
		case CTL('C'):
			set_line(e, orig);
			e->cur = ocur;
			rc = SR_CANCEL;
			break;
		case 13:
		case 10:
			set_line(e, mi >= 0 ? h->e[mi].cmd : orig);
			rc = SR_ENTER;
			break;
		case K_EOF:
			set_line(e, orig);
			rc = SR_EOF;
			break;
		case K_IGN:
			break;
		default:
			if (mi >= 0) {
				const char *at;

				set_line(e, h->e[mi].cmd);
				at = strstr(e->buf, q);
				if (at && ql > 0)
					e->cur = (size_t)(at - e->buf);
			} else {
				set_line(e, orig);
				e->cur = ocur;
			}
			*replay = k;
			rc = SR_CONT;
			break;
		}
		if (rc >= 0)
			break;
		{
			const char *label;
			const char *shown = mi >= 0 ? h->e[mi].cmd : "";
			size_t pl;
			char *p;

			if (fail)
				label = tr(fwd ? M_SEARCH_FWD_FAIL : M_SEARCH_REV_FAIL);
			else
				label = tr(fwd ? M_SEARCH_FWD : M_SEARCH_REV);
			pl = strlen(label) + ql + 8;
			p = xmalloc(pl);
			snprintf(p, pl, "%s`%s': ", label, q);
			draw(e, p, shown, strlen(shown), strlen(shown), NULL, 0);
			free(p);
		}
		read_key(&k);
	}
	if (ql > 0)
		memcpy(lastq, q, ql + 1);
	free(orig);
	return rc;
}

static int hprev(const struct history *h, int from)
{
	int i;

	for (i = from - 1; i >= 0; i--) {
		if (plain(h->e[i].cmd))
			return i;
	}
	return -1;
}

static int hnext(const struct history *h, int from)
{
	int i;

	for (i = from + 1; i < h->n; i++) {
		if (plain(h->e[i].cmd))
			return i;
	}
	return -1;
}

static int edit_loop(struct state *st, const char *prompt, char **out)
{
	struct ed e;
	struct key replay;
	const struct history *h = &st->hist;
	int have = 0;
	int hpos = h->n;
	char *saved = NULL;
	int rc = EDIT_ERR;
	int done = 0;

	memset(&e, 0, sizeof(e));
	memset(&replay, 0, sizeof(replay));
	e.st = st;
	e.cap = 256;
	e.buf = xmalloc(e.cap);
	e.buf[0] = '\0';
	e.color = prompt_color_ok();
	e.hl = st->cfg.highlight && e.color;
	e.sugg = st->cfg.suggest;
	syn_cache_reset();
	while (!done) {
		struct key k;
		const char *sg;
		size_t p;

		if (have) {
			k = replay;
			have = 0;
		} else {
			draw_line(&e, prompt);
			read_key(&k);
		}
		switch (k.code) {
		case K_CHAR:
			ins(&e, k.u, k.n);
			break;
		case 13:
		case 10:
			*out = xstrdup(e.buf);
			finish(&e, prompt, "\r\n");
			rc = EDIT_LINE;
			done = 1;
			break;
		case CTL('C'):
			finish(&e, prompt, "^C\r\n");
			rc = EDIT_INTR;
			done = 1;
			break;
		case CTL('D'):
			if (e.len == 0) {
				out_str("\r\n");
				rc = EDIT_EOF;
				done = 1;
			} else if (e.cur < e.len) {
				del_range(&e, e.cur, next_char(&e, e.cur));
			}
			break;
		case K_EOF:
			rc = EDIT_EOF;
			done = 1;
			break;
		case 127:
		case 8:
			del_range(&e, prev_char(&e, e.cur), e.cur);
			break;
		case K_DEL:
			del_range(&e, e.cur, next_char(&e, e.cur));
			break;
		case CTL('A'):
		case K_HOME:
			e.cur = 0;
			break;
		case CTL('E'):
		case K_END:
			e.cur = e.len;
			break;
		case CTL('B'):
		case K_LEFT:
			e.cur = prev_char(&e, e.cur);
			break;
		case CTL('F'):
		case K_RIGHT:
			sg = cur_sugg(&e);
			if (e.cur == e.len && sg)
				ins(&e, sg, strlen(sg));
			else
				e.cur = next_char(&e, e.cur);
			break;
		case K_WLEFT:
			e.cur = word_left(&e);
			break;
		case K_WRIGHT:
			sg = cur_sugg(&e);
			if (e.cur == e.len && sg)
				ins(&e, sg, sug_word(sg));
			else
				e.cur = word_right(&e);
			break;
		case CTL('K'):
			set_kill(e.buf + e.cur, e.len - e.cur);
			del_range(&e, e.cur, e.len);
			break;
		case CTL('U'):
			set_kill(e.buf, e.cur);
			p = e.cur;
			del_range(&e, 0, p);
			e.cur = 0;
			break;
		case CTL('W'):
			p = word_left(&e);
			set_kill(e.buf + p, e.cur - p);
			del_range(&e, p, e.cur);
			break;
		case CTL('Y'):
			if (killbuf)
				ins(&e, killbuf, strlen(killbuf));
			break;
		case CTL('P'):
		case K_UP:
			if (hpos == h->n) {
				free(saved);
				saved = xstrdup(e.buf);
			}
			p = (size_t)hprev(h, hpos) + 1;
			if (p > 0) {
				hpos = (int)p - 1;
				set_line(&e, h->e[hpos].cmd);
			}
			break;
		case CTL('N'):
		case K_DOWN:
			if (hpos < h->n) {
				int j = hnext(h, hpos);

				if (j >= 0) {
					hpos = j;
					set_line(&e, h->e[j].cmd);
				} else {
					hpos = h->n;
					set_line(&e, saved ? saved : "");
				}
			}
			break;
		case CTL('L'):
			out_str("\033[H\033[2J");
			e.row = 0;
			break;
		case 9:
			complete_tab(&e, prompt);
			break;
		case CTL('R'):
			switch (search_loop(&e, &replay)) {
			case SR_CONT:
				have = 1;
				break;
			case SR_ENTER:
				memset(&replay, 0, sizeof(replay));
				replay.code = 13;
				have = 1;
				break;
			case SR_EOF:
				rc = EDIT_EOF;
				done = 1;
				break;
			default:
				break;
			}
			break;
		default:
			break;
		}
	}
	free(saved);
	free(e.buf);
	return rc;
}

int edit_usable(void)
{
	const char *t = getenv("TERM");
	struct termios tio;

	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO))
		return 0;
	if (!t || !*t || strcmp(t, "dumb") == 0)
		return 0;
	return tcgetattr(STDIN_FILENO, &tio) == 0;
}

int edit_readline(struct state *st, const char *prompt, char **out)
{
	struct termios orig;
	struct termios raw;
	int rc;

	*out = NULL;
	if (tcgetattr(STDIN_FILENO, &orig) != 0)
		return EDIT_ERR;
	raw = orig;
	raw.c_iflag &= ~(tcflag_t)(IXON | ICRNL | INLCR | IGNCR | BRKINT | ISTRIP | INPCK);
	raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG | IEXTEN);
	raw.c_cc[VMIN] = 1;
	raw.c_cc[VTIME] = 0;
	if (tcsetattr(STDIN_FILENO, TCSADRAIN, &raw) != 0)
		return EDIT_ERR;
	rc = edit_loop(st, prompt, out);
	tcsetattr(STDIN_FILENO, TCSADRAIN, &orig);
	return rc;
}
