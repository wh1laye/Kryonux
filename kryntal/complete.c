#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kryntal.h"

#define COMP_MAX 20000
#define LEARN_MAX 2000

extern char **environ;

struct sb {
	char *b;
	size_t n;
	size_t cap;
};

struct flagtab {
	const char *cmd;
	const char *flags;
};

static const struct flagtab flag_tab[] = {
	{ "kryntal", "-c -h -V -- --lang --help --version" },
	{ "flow", "--dry-run --" },
	{ "echo", "-n" },
	{ "cd", "-" },
	{ "export", "-p" },
	{ "unset", "-v -f" },
	{ "unalias", "-a" },
	{ "ls", "-a -A -l -h -d -R -r -t -S -1 -F -i -s -L --all --almost-all --classify "
		"--color --directory --human-readable --inode --recursive --reverse "
		"--size --sort --help --version" },
	{ "cp", "-a -f -i -l -n -p -r -R -s -u -v -T --archive --force --interactive "
		"--link --no-clobber --preserve --recursive --symbolic-link --update "
		"--verbose --help --version" },
	{ "mv", "-f -i -n -u -v -T --force --interactive --no-clobber --update "
		"--verbose --help --version" },
	{ "rm", "-f -i -r -R -v -d --force --interactive --recursive --verbose "
		"--dir --help --version" },
	{ "mkdir", "-p -m -v --parents --mode --verbose --help --version" },
	{ "rmdir", "-p -v --parents --verbose --help --version" },
	{ "cat", "-A -b -E -n -s -T -v --number --number-nonblank --show-all "
		 "--squeeze-blank --help --version" },
	{ "grep", "-c -e -E -F -f -H -h -i -I -l -L -n -o -q -r -R -s -v -w -x "
		  "--color --count --extended-regexp --fixed-strings --ignore-case "
		  "--invert-match --line-number --recursive --help --version" },
	{ "head", "-c -n -q -v --bytes --lines --quiet --verbose --help --version" },
	{ "tail", "-c -f -F -n -q -v --bytes --follow --lines --quiet --verbose "
		  "--help --version" },
	{ "sort", "-b -f -n -r -u -k -t -o --numeric-sort --reverse --unique "
		  "--key --output --help --version" },
	{ "wc", "-c -l -m -w --bytes --lines --chars --words --help --version" },
	{ "touch", "-a -c -m -r -t --no-create --reference --help --version" },
	{ "ln", "-f -s -v -n -r --force --symbolic --verbose --relative --help --version" },
	{ "du", "-a -c -h -s -d --all --total --human-readable --summarize "
		"--max-depth --help --version" },
	{ "df", "-a -h -H -i -T --all --human-readable --inodes --type --help --version" },
	{ "chmod", "-R -c -f -v --recursive --changes --verbose --help --version" },
	{ "chown", "-R -c -f -h -v --recursive --changes --verbose --help --version" },
	{ "tar", "-c -x -t -v -f -z -j -J -C -r -u --create --extract --list --verbose "
		 "--file --gzip --bzip2 --xz --directory --help --version" },
	{ "find", "-name -iname -type -maxdepth -mindepth -mtime -size -user -perm "
		  "-path -exec -print -delete -newer -empty" },
	{ "ps", "-a -e -f -u -x -l -o --forest --help --version" },
	{ "diff", "-q -r -u -N -y -i -w --brief --recursive --unified --help --version" },
};

static void sb_put(struct sb *o, const char *s, size_t n)
{
	if (o->n + n + 1 > o->cap) {
		while (o->n + n + 1 > o->cap)
			o->cap = o->cap ? o->cap * 2 : 128;
		o->b = xrealloc(o->b, o->cap);
	}
	memcpy(o->b + o->n, s, n);
	o->n += n;
	o->b[o->n] = '\0';
}

static void sb_chr(struct sb *o, char c)
{
	sb_put(o, &c, 1);
}

static char *join3(const char *a, const char *b, const char *c)
{
	size_t la = strlen(a);
	size_t lb = strlen(b);
	size_t lc = strlen(c);
	char *out = xmalloc(la + lb + lc + 1);

	memcpy(out, a, la);
	memcpy(out + la, b, lb);
	memcpy(out + la + lb, c, lc + 1);
	return out;
}

static int id_char(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
	       (c >= '0' && c <= '9');
}

static int clean_name(const char *s)
{
	for (; *s; s++) {
		if ((unsigned char)*s < 0x20 || *s == 0x7f)
			return 0;
	}
	return 1;
}

static void item_add(struct comp *c, const char *word, int dir)
{
	if (c->n >= COMP_MAX || !clean_name(word))
		return;
	if (c->n == c->cap) {
		c->cap = c->cap ? c->cap * 2 : 32;
		c->items = xrealloc(c->items, (size_t)c->cap * sizeof(*c->items));
	}
	c->items[c->n].word = xstrdup(word);
	c->items[c->n].dir = dir;
	c->n++;
}

static int item_cmp(const void *a, const void *b)
{
	const struct comp_item *x = a;
	const struct comp_item *y = b;

	return strcmp(x->word, y->word);
}

static void items_finish(struct comp *c)
{
	int i;
	int w = 0;

	if (c->n == 0)
		return;
	qsort(c->items, (size_t)c->n, sizeof(*c->items), item_cmp);
	for (i = 0; i < c->n; i++) {
		if (w > 0 && strcmp(c->items[w - 1].word, c->items[i].word) == 0) {
			if (c->items[i].dir)
				c->items[w - 1].dir = 1;
			free(c->items[i].word);
			continue;
		}
		c->items[w++] = c->items[i];
	}
	c->n = w;
}

void comp_free(struct comp *c)
{
	int i;

	for (i = 0; i < c->n; i++)
		free(c->items[i].word);
	free(c->items);
	free(c->prefix);
	memset(c, 0, sizeof(*c));
}

static int has_prefix(const char *s, const char *p, size_t pl)
{
	return strncmp(s, p, pl) == 0;
}

static void add_words(struct comp *c, const char *list, const char *prefix)
{
	size_t pl = strlen(prefix);
	const char *p = list;

	while (*p) {
		size_t n;
		char *w;

		while (*p == ' ')
			p++;
		n = strcspn(p, " ");
		if (n == 0)
			break;
		w = xstrndup(p, n);
		if (has_prefix(w, prefix, pl))
			item_add(c, w, 0);
		free(w);
		p += n;
	}
}

static int exec_regular(const char *path)
{
	struct stat sb;

	return stat(path, &sb) == 0 && S_ISREG(sb.st_mode) && access(path, X_OK) == 0;
}

static int is_dir(const char *path)
{
	struct stat sb;

	return stat(path, &sb) == 0 && S_ISDIR(sb.st_mode);
}

static void add_cmds(struct state *st, struct comp *c, const char *prefix)
{
	size_t pl = strlen(prefix);
	size_t i;
	int k;
	const char *path;
	const char *p;

	for (i = 0; i < builtin_count(); i++) {
		const char *nm = builtin_name(i);

		if (has_prefix(nm, prefix, pl))
			item_add(c, nm, 0);
	}
	add_words(c, "command builtin fn function", prefix);
	for (k = 0; k < st->naliases; k++) {
		if (has_prefix(st->aliases[k].name, prefix, pl))
			item_add(c, st->aliases[k].name, 0);
	}
	for (k = 0; k < st->nfuncs; k++) {
		if (has_prefix(st->funcs[k].name, prefix, pl))
			item_add(c, st->funcs[k].name, 0);
	}
	path = var_get(st, "PATH");
	if (!path)
		path = "/usr/local/bin:/usr/bin:/bin";
	for (p = path;;) {
		const char *colon = strchr(p, ':');
		size_t dl = colon ? (size_t)(colon - p) : strlen(p);
		char *dir = dl ? xstrndup(p, dl) : xstrdup(".");
		DIR *d = opendir(dir);

		if (d) {
			struct dirent *de;

			while ((de = readdir(d)) != NULL) {
				char *full;

				if (de->d_name[0] == '.' && prefix[0] != '.')
					continue;
				if (!has_prefix(de->d_name, prefix, pl))
					continue;
				full = join3(dir, "/", de->d_name);
				if (exec_regular(full))
					item_add(c, de->d_name, 0);
				free(full);
			}
			closedir(d);
		}
		free(dir);
		if (!colon)
			break;
		p = colon + 1;
	}
}

static int tilde_prefix(const char *w)
{
	return w[0] == '~' && (w[1] == '\0' || w[1] == '/');
}

static char *home_join(const char *rest)
{
	const char *home = getenv("HOME");
	size_t hl;
	char *out;

	if (!home || !*home)
		return xstrdup(rest);
	hl = strlen(home);
	out = xmalloc(hl + strlen(rest) + 1);
	memcpy(out, home, hl);
	strcpy(out + hl, rest);
	return out;
}

static void add_paths(struct comp *c, const char *dq, int tilde, int mode)
{
	const char *slash = strrchr(dq, '/');
	size_t dl = slash ? (size_t)(slash - dq) + 1 : 0;
	char *dirpart = xstrndup(dq, dl);
	const char *base = dq + dl;
	size_t bl = strlen(base);
	char *scan;
	DIR *d;
	struct dirent *de;

	if (tilde && dl == 0 && strcmp(dq, "~") == 0) {
		item_add(c, "~", 1);
		free(dirpart);
		return;
	}
	if (dl == 0)
		scan = xstrdup(".");
	else if (tilde && dirpart[0] == '~')
		scan = home_join(dirpart + 1);
	else
		scan = xstrdup(dirpart);
	d = opendir(scan);
	if (d) {
		size_t sl = strlen(scan);

		while ((de = readdir(d)) != NULL) {
			char *full;
			char *word;
			int dir;

			if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
				continue;
			if (de->d_name[0] == '.' && base[0] != '.')
				continue;
			if (!has_prefix(de->d_name, base, bl))
				continue;
			full = join3(scan, sl > 0 && scan[sl - 1] == '/' ? "" : "/", de->d_name);
			dir = is_dir(full);
			if (mode == 1 && !dir) {
				free(full);
				continue;
			}
			if (mode == 2 && !dir && !exec_regular(full)) {
				free(full);
				continue;
			}
			word = join3(dirpart, "", de->d_name);
			item_add(c, word, dir);
			free(word);
			free(full);
		}
		closedir(d);
	}
	free(scan);
	free(dirpart);
}

static void add_vars(struct state *st, struct comp *c, const char *prefix)
{
	size_t pl = strlen(prefix);
	char **e;
	int i;

	for (e = environ; e && *e; e++) {
		const char *eq = strchr(*e, '=');
		size_t nl = eq ? (size_t)(eq - *e) : 0;
		char *nm;

		if (nl == 0)
			continue;
		nm = xstrndup(*e, nl);
		if (has_prefix(nm, prefix, pl) && name_valid(nm))
			item_add(c, nm, 0);
		free(nm);
	}
	for (i = 0; i < st->nvars; i++) {
		if (has_prefix(st->vars[i].name, prefix, pl))
			item_add(c, st->vars[i].name, 0);
	}
}

static char *resolve_cmd(struct state *st, const char *name)
{
	char *cur = xstrdup(name);
	int i;

	for (i = 0; i < 8; i++) {
		const char *v;
		size_t n;
		char *first;
		char *dq;
		int same;

		if (!alias_valid(cur))
			break;
		v = alias_get(st, cur);
		if (!v)
			break;
		while (*v == ' ' || *v == '\t')
			v++;
		n = 0;
		while (v[n] && v[n] != ' ' && v[n] != '\t' && !strchr("|&;<>", v[n]))
			n++;
		if (n == 0)
			break;
		first = xstrndup(v, n);
		dq = syn_unquote(first, n, NULL, NULL);
		free(first);
		same = strcmp(dq, cur) == 0;
		free(cur);
		cur = dq;
		if (same)
			break;
	}
	return cur;
}

static int flag_ok(const char *f)
{
	size_t n = strlen(f);
	size_t i;

	if (n < 2 || n > 48 || f[0] != '-')
		return 0;
	for (i = 1; i < n; i++) {
		if (!id_char(f[i]) && !strchr("-.+:,@", f[i]))
			return 0;
	}
	return 1;
}

static int plain_line(const char *s)
{
	for (; *s; s++) {
		if ((unsigned char)*s < 0x20 || *s == 0x7f)
			return 0;
	}
	return 1;
}

static void add_learned(struct state *st, struct comp *c, const char *typed,
			const char *resolved, const char *prefix)
{
	const struct history *h = &st->hist;
	size_t pl = strlen(prefix);
	int i;

	for (i = h->n > LEARN_MAX ? h->n - LEARN_MAX : 0; i < h->n; i++) {
		const char *line = h->e[i].cmd;
		struct syn s;
		int j;

		if (!plain_line(line))
			continue;
		syn_scan(line, strlen(line), &s);
		for (j = 0; j < s.n; j++) {
			const struct syn_tok *k = &s.v[j];
			const struct syn_tok *ck;
			char *cn;
			char *w;
			char *eq;
			int match;
			int dyn;

			if (k->kind != SYN_WORD || k->cmdpos || k->target || k->cmd < 0)
				continue;
			ck = &s.v[k->cmd];
			cn = syn_unquote(line + ck->s, ck->e - ck->s, NULL, NULL);
			match = strcmp(cn, typed) == 0 || strcmp(cn, resolved) == 0;
			free(cn);
			if (!match)
				continue;
			w = syn_unquote(line + k->s, k->e - k->s, &dyn, NULL);
			eq = strchr(w, '=');
			if (eq && w[1] == '-')
				*eq = '\0';
			if (!dyn && flag_ok(w) && has_prefix(w, prefix, pl))
				item_add(c, w, 0);
			free(w);
		}
		syn_free(&s);
	}
}

static void add_flags(struct state *st, struct comp *c, const char *typed,
		      const char *resolved, const char *prefix)
{
	size_t i;
	enum cmd_kind k = syn_cmd_kind(st, resolved);

	for (i = 0; i < sizeof(flag_tab) / sizeof(flag_tab[0]); i++) {
		if (strcmp(flag_tab[i].cmd, resolved) == 0)
			add_words(c, flag_tab[i].flags, prefix);
	}
	if (k == CK_EXT)
		add_words(c, "--help --version", prefix);
	add_learned(st, c, typed, resolved, prefix);
}

static int has_flag(const struct syn *s, const char *text, int cmd, const char *flag)
{
	int j;

	for (j = 0; j < s->n; j++) {
		const struct syn_tok *k = &s->v[j];
		char *w;
		int hit;

		if (k->kind != SYN_WORD || k->cmd != cmd || k->cmdpos)
			continue;
		w = syn_unquote(text + k->s, k->e - k->s, NULL, NULL);
		hit = strcmp(w, flag) == 0;
		free(w);
		if (hit)
			return 1;
	}
	return 0;
}

static void add_flow_names(struct state *st, struct comp *c, const char *prefix)
{
	struct strv names = { NULL, 0, 0 };
	size_t pl = strlen(prefix);
	int i;

	flow_names(st, &names);
	for (i = 0; i < names.n; i++) {
		if (has_prefix(names.v[i], prefix, pl))
			item_add(c, names.v[i], 0);
	}
	strv_free(&names);
}

static int add_flow(struct state *st, struct comp *c, const char *prefix,
		    const struct syn *s, const char *text, int cmd, size_t from)
{
	char *sub = NULL;
	int nargs = 0;
	int names = 0;
	int opts_done = 0;
	size_t tl = strlen(text);
	int j;
	int ret;

	for (j = 0; j < s->n; j++) {
		const struct syn_tok *k = &s->v[j];
		char *w;

		if (k->kind != SYN_WORD || k->cmd != cmd || k->cmdpos || k->target ||
		    k->e > from || k->e > tl)
			continue;
		w = syn_unquote(text + k->s, k->e - k->s, NULL, NULL);
		if (nargs == 0) {
			sub = w;
		} else {
			if (!opts_done && strcmp(w, "--") == 0)
				opts_done = 1;
			else if (opts_done || strcmp(w, "--dry-run") != 0)
				names++;
			free(w);
		}
		nargs++;
	}
	if (!sub) {
		add_words(c, "list run show check", prefix);
		add_flow_names(st, c, prefix);
		return 1;
	}
	if (strcmp(sub, "run") == 0) {
		ret = 0;
		if (names == 0) {
			add_flow_names(st, c, prefix);
			ret = 1;
		}
	} else if (strcmp(sub, "show") == 0 || strcmp(sub, "check") == 0) {
		if (nargs == 1)
			add_flow_names(st, c, prefix);
		ret = 1;
	} else if (strcmp(sub, "list") == 0) {
		ret = 1;
	} else {
		ret = 0;
	}
	free(sub);
	return ret;
}

static void add_context_names(struct comp *c, const char *prefix)
{
	struct strv names = { NULL, 0, 0 };
	size_t pl = strlen(prefix);
	int i;

	context_names(&names);
	for (i = 0; i < names.n; i++) {
		if (has_prefix(names.v[i], prefix, pl))
			item_add(c, names.v[i], 0);
	}
	strv_free(&names);
}

static int add_context(struct comp *c, const char *prefix, const struct syn *s,
		       const char *text, int cmd, size_t from)
{
	char *sub = NULL;
	int nargs = 0;
	size_t tl = strlen(text);
	int j;
	int ret = 0;

	for (j = 0; j < s->n; j++) {
		const struct syn_tok *k = &s->v[j];

		if (k->kind != SYN_WORD || k->cmd != cmd || k->cmdpos || k->target ||
		    k->e > from || k->e > tl)
			continue;
		if (nargs == 0)
			sub = syn_unquote(text + k->s, k->e - k->s, NULL, NULL);
		nargs++;
	}
	if (!sub) {
		add_words(c, "list use auto off refresh doctor trust untrust", prefix);
		return 1;
	}
	if (strcmp(sub, "use") == 0) {
		if (nargs == 1)
			add_context_names(c, prefix);
		ret = 1;
	} else if (strcmp(sub, "list") == 0 || strcmp(sub, "auto") == 0 ||
		   strcmp(sub, "off") == 0 || strcmp(sub, "refresh") == 0 ||
		   strcmp(sub, "doctor") == 0) {
		ret = 1;
	}
	free(sub);
	return ret;
}

static int add_special(struct state *st, struct comp *c, const char *rname,
		       const char *prefix, const struct syn *s, const char *text,
		       int cmd, size_t from, int *pathmode)
{
	size_t pl = strlen(prefix);
	int i;

	if (syn_cmd_kind(st, rname) != CK_BUILTIN)
		return 0;
	if (strcmp(rname, "cd") == 0) {
		*pathmode = 1;
		return 0;
	}
	if (strcmp(rname, "flow") == 0)
		return add_flow(st, c, prefix, s, text, cmd, from);
	if (strcmp(rname, "context") == 0)
		return add_context(c, prefix, s, text, cmd, from);
	if (strcmp(rname, "lang") == 0) {
		add_words(c, "en ru", prefix);
		return 1;
	}
	if (strcmp(rname, "help") == 0) {
		size_t k;

		for (k = 0; k < help_topic_count(); k++) {
			if (has_prefix(help_topic_name(k), prefix, pl))
				item_add(c, help_topic_name(k), 0);
		}
		return 1;
	}
	if (strcmp(rname, "history") == 0) {
		add_words(c, "clear", prefix);
		return 1;
	}
	if (strcmp(rname, "theme") == 0) {
		char *names = theme_names();

		add_words(c, names, prefix);
		free(names);
		return 1;
	}
	if (strcmp(rname, "unalias") == 0 || (strcmp(rname, "alias") == 0 && !strchr(prefix, '='))) {
		for (i = 0; i < st->naliases; i++) {
			if (has_prefix(st->aliases[i].name, prefix, pl))
				item_add(c, st->aliases[i].name, 0);
		}
		c->nospace = strcmp(rname, "alias") == 0;
		return 1;
	}
	if (strcmp(rname, "unset") == 0 && has_flag(s, text, cmd, "-f")) {
		for (i = 0; i < st->nfuncs; i++) {
			if (has_prefix(st->funcs[i].name, prefix, pl))
				item_add(c, st->funcs[i].name, 0);
		}
		return 1;
	}
	if (strcmp(rname, "unset") == 0 ||
	    (strcmp(rname, "export") == 0 && !strchr(prefix, '='))) {
		add_vars(st, c, prefix);
		c->nospace = strcmp(rname, "export") == 0;
		return 1;
	}
	if (strcmp(rname, "help") == 0 || strcmp(rname, "pwd") == 0 ||
	    strcmp(rname, "version") == 0 || strcmp(rname, "config") == 0 ||
	    strcmp(rname, "exit") == 0 || strcmp(rname, "return") == 0)
		return 1;
	return 0;
}

static int var_start(const char *raw, size_t n, int quote, int *brace)
{
	size_t k = n;
	size_t bs = 0;
	size_t d;

	*brace = 0;
	if (quote == '\'' || n > (size_t)INT_MAX)
		return -1;
	while (k > 0 && id_char(raw[k - 1]))
		k--;
	if (k > 0 && raw[k - 1] == '$') {
		d = k - 1;
	} else if (k > 1 && raw[k - 1] == '{' && raw[k - 2] == '$') {
		d = k - 2;
		*brace = 1;
	} else {
		return -1;
	}
	while (d > bs && raw[d - 1 - bs] == '\\')
		bs++;
	if (bs % 2 == 1)
		return -1;
	return (int)k;
}

int comp_run(struct state *st, const char *text, size_t cur, struct comp *c)
{
	struct syn s;
	const struct syn_tok *last = NULL;
	size_t ws = cur;
	int cmdpos;
	int target;
	int cmd;
	int skip = 0;
	int dyn = 0;
	int quote = 0;
	int brace = 0;
	int vs;
	char *dq;
	const char *raw;
	size_t rawn;
	int have_word = 0;
	size_t tlen = strlen(text);

	memset(c, 0, sizeof(*c));
	if (cur > tlen)
		cur = tlen;
	syn_scan(text, cur, &s);
	if (s.n > 0)
		last = &s.v[s.n - 1];
	if (last && last->kind == SYN_WORD && last->e == cur) {
		have_word = 1;
		ws = last->s;
		cmdpos = last->cmdpos;
		target = last->target;
		cmd = last->cmd;
		skip = last->assign || last->fndef;
	} else {
		cmdpos = s.next_cmdpos;
		target = s.next_target;
		cmd = s.cur_cmd;
		skip = s.next_fnhdr != 0;
	}
	raw = text + ws;
	rawn = cur - ws;
	dq = syn_unquote(raw, rawn, &dyn, &quote);
	c->prefix = dq;
	c->quote = quote;
	c->from = ws;
	c->tilde = rawn > 0 && raw[0] == '~' && tilde_prefix(dq);
	vs = have_word ? var_start(raw, rawn, quote, &brace) : -1;
	if (vs >= 0) {
		char *nm = xstrndup(raw + vs, rawn - (size_t)vs);

		c->kind = COMP_VAR;
		c->from = ws + (size_t)vs;
		c->brace = brace && text[cur] != '}';
		free(c->prefix);
		c->prefix = nm;
		add_vars(st, c, nm);
	} else if (skip) {
		c->kind = COMP_NONE;
	} else if (cmdpos && !target) {
		if (!strchr(dq, '/') && !c->tilde && !dyn) {
			c->kind = COMP_CMD;
			add_cmds(st, c, dq);
		} else {
			c->kind = COMP_PATH;
			add_paths(c, dq, c->tilde, 2);
		}
	} else {
		int pathmode = 0;
		int handled = 0;
		char *typed = NULL;
		char *rname = NULL;

		if (cmd >= 0 && !target) {
			const struct syn_tok *ck = &s.v[cmd];

			typed = syn_unquote(text + ck->s, ck->e - ck->s, NULL, NULL);
			rname = resolve_cmd(st, typed);
		}
		if (rname && !quote && dq[0] == '-') {
			c->kind = COMP_FLAG;
			add_flags(st, c, typed, rname, dq);
		} else if (rname) {
			c->kind = COMP_ARG;
			handled = add_special(st, c, rname, dq, &s, text, cmd, ws, &pathmode);
		}
		if (!handled && c->n == 0) {
			c->kind = COMP_PATH;
			add_paths(c, dq, c->tilde, pathmode);
		}
		free(typed);
		free(rname);
	}
	items_finish(c);
	syn_free(&s);
	return 0;
}

static void esc_word(struct sb *o, const char *w, size_t n, int quote, int tilde)
{
	size_t i = 0;

	if (tilde && n >= 1 && w[0] == '~' && (n == 1 || w[1] == '/')) {
		sb_chr(o, '~');
		i = 1;
	}
	if (quote)
		sb_chr(o, (char)quote);
	for (; i < n; i++) {
		char ch = w[i];

		if (quote == '\'') {
			if (ch == '\'')
				sb_put(o, "'\\''", 4);
			else
				sb_chr(o, ch);
		} else if (quote == '"') {
			if (strchr("$\"\\`", ch))
				sb_chr(o, '\\');
			sb_chr(o, ch);
		} else {
			if (strchr(" \t\\'\"$|&;<>()`*?[]{}", ch) ||
			    (i == 0 && (ch == '#' || ch == '~')))
				sb_chr(o, '\\');
			sb_chr(o, ch);
		}
	}
}

static size_t common_len(const struct comp *c)
{
	size_t l = strlen(c->items[0].word);
	int i;

	for (i = 1; i < c->n; i++) {
		const char *a = c->items[0].word;
		const char *b = c->items[i].word;
		size_t k = 0;

		while (k < l && a[k] == b[k])
			k++;
		l = k;
	}
	while (l > 0 && ((unsigned char)c->items[0].word[l] & 0xc0) == 0x80)
		l--;
	return l;
}

char *comp_replacement(const struct comp *c)
{
	struct sb o = { NULL, 0, 0 };
	size_t l;

	if (c->n == 0 || c->kind == COMP_NONE)
		return NULL;
	if (c->n == 1) {
		const struct comp_item *it = &c->items[0];

		if (c->kind == COMP_VAR) {
			sb_put(&o, it->word, strlen(it->word));
			if (c->brace)
				sb_chr(&o, '}');
			return o.b;
		}
		esc_word(&o, it->word, strlen(it->word), c->quote, c->tilde);
		if (it->dir) {
			sb_chr(&o, '/');
		} else {
			if (c->quote)
				sb_chr(&o, (char)c->quote);
			if (!c->nospace)
				sb_chr(&o, ' ');
		}
		return o.b;
	}
	l = common_len(c);
	if (l <= strlen(c->prefix))
		return NULL;
	if (c->kind == COMP_VAR)
		sb_put(&o, c->items[0].word, l);
	else
		esc_word(&o, c->items[0].word, l, c->quote, c->tilde);
	return o.b;
}

char *comp_label(const struct comp *c, int i)
{
	const char *w = c->items[i].word;
	const char *sl = c->kind == COMP_PATH ? strrchr(w, '/') : NULL;
	size_t n;
	char *out;

	if (sl)
		w = sl + 1;
	n = strlen(w);
	out = xmalloc(n + 2);
	memcpy(out, w, n);
	if (c->items[i].dir)
		out[n++] = '/';
	out[n] = '\0';
	return out;
}

const char *sug_find(const struct history *h, const char *buf)
{
	size_t n = strlen(buf);
	const char *p = buf;
	int i;

	while (*p == ' ' || *p == '\t')
		p++;
	if (!*p)
		return NULL;
	for (i = h->n - 1; i >= 0; i--) {
		const char *c = h->e[i].cmd;

		if (strncmp(c, buf, n) == 0 && c[n] != '\0' && plain_line(c))
			return c + n;
	}
	return NULL;
}

size_t sug_word(const char *s)
{
	size_t n = 0;

	while (s[n] == ' ')
		n++;
	while (s[n] && s[n] != ' ')
		n++;
	return n;
}
