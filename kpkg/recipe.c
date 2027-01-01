#include "kpkg.h"
static const char *const phase_names[] = {
	"src_prepare", "src_configure", "src_compile", "src_install",
	"pkg_preinst", "pkg_postinst", "pkg_prerm", "pkg_postrm"
};
void recipe_init(struct recipe *r)
{
	memset(r, 0, sizeof *r);
}
void recipe_free(struct recipe *r)
{
	int i;
	for (i = 0; i < r->nphases; i++) free(r->phases[i].body);
	r->nphases = 0;
}
const char *recipe_phase(const struct recipe *r, const char *name)
{
	int i;
	for (i = 0; i < r->nphases; i++)
		if (!strcmp(r->phases[i].name, name)) return r->phases[i].body;
	return NULL;
}
static const char *const phase_alias[][2] = {
	{"prepare", "src_prepare"}, {"configure", "src_configure"},
	{"build", "src_compile"}, {"install", "src_install"},
	{"pre_install", "pkg_preinst"}, {"post_install", "pkg_postinst"},
	{"pre_remove", "pkg_prerm"}, {"post_remove", "pkg_postrm"}
};
static const char *phase_canon(const char *name)
{
	size_t i;
	for (i = 0; i < sizeof phase_names / sizeof *phase_names; i++)
		if (!strcmp(phase_names[i], name)) return phase_names[i];
	for (i = 0; i < sizeof phase_alias / sizeof *phase_alias; i++)
		if (!strcmp(phase_alias[i][0], name)) return phase_alias[i][1];
	return NULL;
}
static int phase_known(const char *name)
{
	return phase_canon(name) != NULL;
}
static void set_field(struct recipe *r, const char *key, const char *val)
{
	static const char *const known[] = { "PACKAGE", "VERSION", "DESCRIPTION", "HOMEPAGE", "LICENSE", "SLOT", "SRC_URI", "SHA256", "DEPEND", "RDEPEND", "BUILD_FLAGS", "ROOT_INSTALL", NULL };
	int k, ok = 0;
	for (k = 0; known[k]; k++)
		if (!strcmp(key, known[k])) ok = 1;
	if (!ok && !r->unknown[0]) snprintf(r->unknown, sizeof r->unknown, "%s", key);
	if (!strcmp(key, "PACKAGE")) snprintf(r->name, sizeof r->name, "%s", val);
	else if (!strcmp(key, "VERSION")) snprintf(r->version, sizeof r->version, "%s", val);
	else if (!strcmp(key, "DESCRIPTION")) snprintf(r->description, sizeof r->description, "%s", val);
	else if (!strcmp(key, "HOMEPAGE")) snprintf(r->homepage, sizeof r->homepage, "%s", val);
	else if (!strcmp(key, "LICENSE")) snprintf(r->license, sizeof r->license, "%s", val);
	else if (!strcmp(key, "SLOT")) snprintf(r->slot, sizeof r->slot, "%s", val);
	else if (!strcmp(key, "SRC_URI")) snprintf(r->src_uri, sizeof r->src_uri, "%s", val);
	else if (!strcmp(key, "SHA256")) snprintf(r->sha256, sizeof r->sha256, "%s", val);
	else if (!strcmp(key, "DEPEND")) snprintf(r->depend, sizeof r->depend, "%s", val);
	else if (!strcmp(key, "RDEPEND")) snprintf(r->rdepend, sizeof r->rdepend, "%s", val);
	else if (!strcmp(key, "BUILD_FLAGS")) snprintf(r->build_flags, sizeof r->build_flags, "%s", val);
	else if (!strcmp(key, "ROOT_INSTALL")) r->root_install = !strcmp(val, "1") || !strcmp(val, "yes");
}
static int key_valid(const char *k)
{
	if (!*k) return 0;
	for (; *k; k++)
		if (!((*k >= 'A' && *k <= 'Z') || *k == '_' || (*k >= '0' && *k <= '9'))) return 0;
	return 1;
}
static int body_append(char **body, size_t *len, const char *s)
{
	size_t n = strlen(s);
	if (*len + n + 2 > MAXPHASE) return 0;
	*body = xrealloc(*body, *len + n + 2);
	memcpy(*body + *len, s, n);
	*len += n;
	(*body)[(*len)++] = '\n';
	(*body)[*len] = 0;
	return 1;
}
static int value_append(char *buf, size_t n, const char *s)
{
	size_t l = strlen(buf), a = strlen(s);
	if (l + a + 2 > n) return 0;
	if (l) buf[l++] = ' ';
	memcpy(buf + l, s, a + 1);
	return 1;
}
int recipe_load(const char *path, struct recipe *r)
{
	FILE *f = fopen(path, "r");
	char line[BUF], vkey[64] = "", vbuf[4096] = "", pname[32] = "";
	char *pbody = NULL, *t, *eq, *q, *paren, *rest;
	size_t plen = 0;
	int lineno = 0, ok = 1, i;
	if (!f) {
		fprintf(stderr, "kpkg: cannot read recipe: %s\n", path);
		return 0;
	}
	while (fgets(line, sizeof line, f)) {
		lineno++;
		t = trim(line);
		if (pname[0]) {
			if (!strcmp(t, "}")) {
				for (i = 0; i < r->nphases; i++)
					if (!strcmp(r->phases[i].name, pname)) break;
				if (i < r->nphases) {
					fprintf(stderr, "kpkg: %s:%d: duplicate function %s\n", path, lineno, pname);
					ok = 0;
					break;
				}
				snprintf(r->phases[r->nphases].name, sizeof r->phases[r->nphases].name, "%s", pname);
				r->phases[r->nphases].body = pbody ? pbody : xstrdup("");
				r->nphases++;
				pbody = NULL;
				plen = 0;
				pname[0] = 0;
				continue;
			}
			if (!body_append(&pbody, &plen, line)) {
				fprintf(stderr, "kpkg: %s:%d: function %s is too large\n", path, lineno, pname);
				ok = 0;
				break;
			}
			continue;
		}
		if (vkey[0]) {
			q = strchr(t, '"');
			if (q) *q = 0;
			if (!value_append(vbuf, sizeof vbuf, t)) {
				fprintf(stderr, "kpkg: %s:%d: value of %s is too large\n", path, lineno, vkey);
				ok = 0;
				break;
			}
			if (q) {
				set_field(r, vkey, vbuf);
				vkey[0] = 0;
				vbuf[0] = 0;
			}
			continue;
		}
		if (!*t || *t == '#') continue;
		paren = strstr(t, "()");
		if (paren) {
			*paren = 0;
			rest = trim(paren + 2);
			if (!phase_known(t) || strcmp(rest, "{")) {
				fprintf(stderr, "kpkg: %s:%d: unsupported function or missing opening brace: %s\n", path, lineno, t);
				ok = 0;
				break;
			}
			if (r->nphases >= 8) {
				fprintf(stderr, "kpkg: %s:%d: too many functions\n", path, lineno);
				ok = 0;
				break;
			}
			snprintf(pname, sizeof pname, "%s", phase_canon(t));
			continue;
		}
		eq = strchr(t, '=');
		if (!eq) {
			fprintf(stderr, "kpkg: %s:%d: expected key=value or function, got: %s\n", path, lineno, t);
			ok = 0;
			break;
		}
		*eq = 0;
		if (!key_valid(trim(t))) {
			fprintf(stderr, "kpkg: %s:%d: invalid key: %s\n", path, lineno, t);
			ok = 0;
			break;
		}
		q = trim(eq + 1);
		if (*q == '"') {
			q++;
			eq = strchr(q, '"');
			if (eq) {
				*eq = 0;
				set_field(r, trim(t), q);
			} else {
				snprintf(vkey, sizeof vkey, "%s", trim(t));
				vbuf[0] = 0;
				if (!value_append(vbuf, sizeof vbuf, q)) {
					fprintf(stderr, "kpkg: %s:%d: value of %s is too large\n", path, lineno, vkey);
					ok = 0;
					break;
				}
			}
		} else {
			set_field(r, trim(t), q);
		}
	}
	if (ok && pname[0]) {
		fprintf(stderr, "kpkg: %s: unterminated function %s, missing closing brace\n", path, pname);
		ok = 0;
	}
	if (ok && vkey[0]) {
		fprintf(stderr, "kpkg: %s: unterminated quoted value of %s\n", path, vkey);
		ok = 0;
	}
	free(pbody);
	fclose(f);
	return ok;
}
static void expand_into(const char *in, const struct recipe *r, char *out, size_t n)
{
	static const char *keys[] = { "PACKAGE", "PN", "P", "VERSION", "PV", "DEPEND", "BUILD_FLAGS" };
	const char *vals[7];
	const char *p = in;
	size_t o = 0, k, kl, vl;
	int hit;
	vals[0] = r->name; vals[1] = r->name; vals[2] = r->name;
	vals[3] = r->version; vals[4] = r->version;
	vals[5] = r->depend; vals[6] = r->build_flags;
	while (*p && o + 1 < n) {
		hit = 0;
		if (*p == '$') {
			for (k = 0; k < 7 && !hit; k++) {
				kl = strlen(keys[k]);
				if (p[1] == '{' && !strncmp(p + 2, keys[k], kl) && p[2 + kl] == '}') {
					vl = strlen(vals[k]);
					if (o + vl + 1 >= n) break;
					memcpy(out + o, vals[k], vl);
					o += vl;
					p += kl + 3;
					hit = 1;
				} else if (!strncmp(p + 1, keys[k], kl) && !(isalnum((unsigned char)p[1 + kl]) || p[1 + kl] == '_')) {
					vl = strlen(vals[k]);
					if (o + vl + 1 >= n) break;
					memcpy(out + o, vals[k], vl);
					o += vl;
					p += kl + 1;
					hit = 1;
				}
			}
		}
		if (!hit) out[o++] = *p++;
	}
	out[o] = 0;
}
void recipe_expand(struct recipe *r)
{
	char buf[4096];
	expand_into(r->build_flags, r, buf, sizeof r->build_flags);
	memcpy(r->build_flags, buf, sizeof r->build_flags);
	expand_into(r->depend, r, buf, sizeof r->depend);
	memcpy(r->depend, buf, sizeof r->depend);
	expand_into(r->rdepend, r, buf, sizeof r->rdepend);
	memcpy(r->rdepend, buf, sizeof r->rdepend);
	expand_into(r->src_uri, r, buf, sizeof r->src_uri);
	memcpy(r->src_uri, buf, sizeof r->src_uri);
}
char recipe_local[PATH_MAX];
char recipe_local_name[128];
char recipe_local_ver[64];
#define MAXROOTS 16
static char roots[MAXROOTS][256]; static char rnames[MAXROOTS][64]; static int rprio[MAXROOTS]; static int nroots; static int roots_loaded;
static void roots_load(void)
{
	FILE *f;
	char line[BUF], *k, *v, *eq, *sp, *pe;
	int i, j, p, dup;
	if (roots_loaded) return;
	roots_loaded = 1;
	snprintf(roots[0], sizeof roots[0], "%s", repo); snprintf(rnames[0], sizeof rnames[0], "main"); rprio[0] = 0; nroots = 1;
	f = fopen(REPOSCONF, "r");
	if (!f) return;
	while (fgets(line, sizeof line, f) && nroots < MAXROOTS) {
		k = trim(line);
		if (!*k || *k == '#') continue;
		eq = strchr(k, '=');
		if (!eq) continue;
		*eq = 0; v = trim(eq + 1); k = trim(k);
		p = 10;
		sp = strpbrk(v, " \t");
		if (sp) {
			*sp = 0; pe = trim(sp + 1);
			p = (int)strtol(pe, NULL, 10);
			if (p < 1) p = 1;
			if (p > 1000) p = 1000;
		}
		if (v[0] != '/' || !is_dir(v) || !safe_dir(v) || strlen(v) >= sizeof roots[0] || !*k) continue;
		for (dup = 0, i = 0; i < nroots; i++) if (!strcmp(roots[i], v)) dup = 1;
		if (dup) continue;
		snprintf(roots[nroots], sizeof roots[0], "%s", v); snprintf(rnames[nroots], sizeof rnames[0], "%.63s", k); rprio[nroots] = p; nroots++;
	}
	fclose(f);
	for (i = 1; i < nroots; i++)
		for (j = i; j > 0 && rprio[j] > rprio[j - 1]; j--) {
			char t[256], tn[64]; int tp;
			memcpy(t, roots[j], sizeof t); memcpy(roots[j], roots[j - 1], sizeof t); memcpy(roots[j - 1], t, sizeof t);
			memcpy(tn, rnames[j], sizeof tn); memcpy(rnames[j], rnames[j - 1], sizeof tn); memcpy(rnames[j - 1], tn, sizeof tn);
			tp = rprio[j]; rprio[j] = rprio[j - 1]; rprio[j - 1] = tp;
		}
}
int repo_roots(char ***out)
{
	int i, n = 0;
	*out = NULL;
	roots_load();
	for (i = 0; i < nroots; i++) list_add(out, &n, roots[i]);
	return n;
}
const char *pkg_root(const char *cat, const char *name)
{
	char p[BUF + 512];
	int i;
	roots_load();
	for (i = 0; i < nroots; i++) {
		snprintf(p, sizeof p, "%.255s/%.255s/%.255s", roots[i], cat, name);
		if (is_dir(p)) return roots[i];
	}
	return NULL;
}
int cmd_repos(void)
{
	int i;
	roots_load();
	for (i = 0; i < nroots; i++) printf("%-4d %-16s %s\n", rprio[i], rnames[i], roots[i]);
	return 0;
}
int recipe_path(const char *cat, const char *name, const char *ver, char *out, size_t n)
{
	const char *root;
	if (!strcmp(cat, "local")) {
		if (recipe_local[0] && !strcmp(name, recipe_local_name) && !strcmp(ver, recipe_local_ver)) {
			snprintf(out, n, "%s", recipe_local);
			return exists(out);
		}
		return 0;
	}
	root = pkg_root(cat, name);
	if (!root) root = repo;
	snprintf(out, n, "%s/%s/%s/%s-%s/%s-%s.kpkg", root, cat, name, name, ver, name, ver);
	return exists(out);
}
int recipe_best(const char *cat, const char *name, char *ver, size_t n)
{
	char dir[BUF], probe[2048], prefix[160];
	struct dirent **nl;
	int i, cnt, found = 0;
	size_t pl;
	const char *root = pkg_root(cat, name);
	if (!root) return 0;
	snprintf(dir, sizeof dir, "%s/%s/%s", root, cat, name);
	cnt = scandir(dir, &nl, NULL, alphasort);
	if (cnt < 0) return 0;
	snprintf(prefix, sizeof prefix, "%s-", name);
	pl = strlen(prefix);
	for (i = 0; i < cnt; i++) {
		if (nl[i]->d_name[0] != '.' && !strncmp(nl[i]->d_name, prefix, pl) && nl[i]->d_name[pl]) {
			if (snprintf(probe, sizeof probe, "%s/%s/%s-%s.kpkg", dir, nl[i]->d_name, name, nl[i]->d_name + pl) >= (int)sizeof probe) {
				free(nl[i]);
				continue;
			}
			if (exists(probe) && (!found || vercmp(nl[i]->d_name + pl, ver) > 0)) {
				snprintf(ver, n, "%s", nl[i]->d_name + pl);
				found = 1;
			}
		}
		free(nl[i]);
	}
	free(nl);
	return found;
}
int tree_categories(char ***out)
{
	static char **cache;
	static int ncache;
	static int loaded;
	struct dirent **nl;
	int i, k, nr, cnt, n = 0;
	char p[BUF], **rts = NULL;
	*out = NULL;
	if (loaded) {
		for (i = 0; i < ncache; i++) list_add(out, &n, cache[i]);
		return n;
	}
	nr = repo_roots(&rts);
	for (k = 0; k < nr; k++) {
		cnt = scandir(rts[k], &nl, NULL, alphasort);
		if (cnt < 0) continue;
		for (i = 0; i < cnt; i++) {
			if (nl[i]->d_name[0] != '.' && strcmp(nl[i]->d_name, "metadata") && strcmp(nl[i]->d_name, "profiles")) {
				snprintf(p, sizeof p, "%s/%s", rts[k], nl[i]->d_name);
				if (is_dir(p) && !list_has(*out, n, nl[i]->d_name)) {
					list_add(out, &n, nl[i]->d_name);
					list_add(&cache, &ncache, nl[i]->d_name);
				}
			}
			free(nl[i]);
		}
		free(nl);
	}
	list_free(rts, nr);
	if (n > 0) loaded = 1;
	return n;
}
static int name_chars_ok(const char *s)
{
	if (!*s || *s == '-' || *s == '.' || strstr(s, "..")) return 0;
	for (; *s; s++)
		if (!(isalnum((unsigned char)*s) || *s == '.' || *s == '_' || *s == '+' || *s == '-')) return 0;
	return 1;
}
int resolve_name(const char *arg, char *cat, size_t cn, char *name, size_t nn, char *ver, size_t vn)
{
	char buf[512], probe[BUF + 256], *slash, *at;
	char **cats = NULL, **hits = NULL;
	int nc, nh = 0, i, ok;
	snprintf(buf, sizeof buf, "%s", arg);
	at = strchr(buf, '@');
	if (at) {
		*at = 0;
		snprintf(ver, vn, "%s", at + 1);
		if (!name_chars_ok(ver)) {
			fprintf(stderr, "kpkg: invalid version in %s\n", arg);
			return 0;
		}
	} else {
		ver[0] = 0;
	}
	slash = strchr(buf, '/');
	if (slash) {
		*slash = 0;
		if (!name_chars_ok(buf) || !name_chars_ok(slash + 1)) {
			fprintf(stderr, "kpkg: invalid package reference: %s\n", arg);
			return 0;
		}
		snprintf(cat, cn, "%s", buf);
		snprintf(name, nn, "%s", slash + 1);
		if (!pkg_root(cat, name)) {
			fprintf(stderr, "kpkg: no package %s/%s in the recipe tree\n", cat, name);
			return 0;
		}
	} else {
		if (!name_chars_ok(buf)) {
			fprintf(stderr, "kpkg: invalid package name: %s\n", arg);
			return 0;
		}
		snprintf(name, nn, "%s", buf);
		nc = tree_categories(&cats);
		for (i = 0; i < nc; i++) {
			if (pkg_root(cats[i], name)) list_add(&hits, &nh, cats[i]);
		}
		list_free(cats, nc);
		if (!nh) {
			fprintf(stderr, "kpkg: package not found in the recipe tree: %s\n", name);
			list_free(hits, nh);
			return 0;
		}
		if (nh > 1) {
			fprintf(stderr, "kpkg: ambiguous name %s, use category/name:", name);
			for (i = 0; i < nh; i++) fprintf(stderr, " %s/%s", hits[i], name);
			fputc('\n', stderr);
			list_free(hits, nh);
			return 0;
		}
		snprintf(cat, cn, "%s", hits[0]);
		list_free(hits, nh);
	}
	if (ver[0]) {
		ok = recipe_path(cat, name, ver, probe, sizeof probe);
		if (!ok) fprintf(stderr, "kpkg: no version %s of %s/%s in the recipe tree\n", ver, cat, name);
	} else {
		ok = recipe_best(cat, name, ver, vn);
		if (!ok) fprintf(stderr, "kpkg: no usable recipe versions for %s/%s\n", cat, name);
	}
	return ok;
}
static const char *map_category(const char *cat)
{
	static const char *pairs[][2] = {
		{ "sys-libs", "libs" }, { "dev-libs", "libs" }, { "media-libs", "libs" },
		{ "net-libs", "libs" }, { "dev-lang", "lang" }, { "dev-build", "build" },
		{ "sys-devel", "build" }, { "dev-util", "devel" }, { "dev-vcs", "vcs" },
		{ "dev-python", "python" }, { "dev-perl", "perl" }, { "dev-tcltk", "tcl" },
		{ "sys-apps", "admin" }, { "app-admin", "admin" }, { "sys-process", "admin" },
		{ "app-editors", "editors" }, { "app-shells", "shells" }, { "app-arch", "archivers" },
		{ "app-crypt", "crypto" }, { "app-misc", "misc" }, { "app-text", "text" },
		{ "app-backup", "backup" }, { "app-doc", "docs" }, { "net-misc", "tools" },
		{ "net-analyzer", "forensics" }, { "sys-fs", "tools" }, { "sys-boot", "tools" },
		{ "sys-cluster", "tools" }, { "net-firewall", "crypto" }, { "sci-libs", "libs" },
		{ "x11-libs", "libs" }, { "media-gfx", "misc" },
		{ NULL, NULL }
	};
	int i;
	for (i = 0; pairs[i][0]; i++)
		if (!strcmp(pairs[i][0], cat)) return pairs[i][1];
	return cat;
}
int resolve_dep(const char *token, char *cat, size_t cn, char *name, size_t nn, char *ver, size_t vn)
{
	char buf[512], *slash;
	snprintf(buf, sizeof buf, "%s", token);
	slash = strchr(buf, '/');
	if (slash) {
		*slash = 0;
		snprintf(cat, cn, "%s", map_category(buf));
		snprintf(name, nn, "%s", slash + 1);
		if (pkg_root(cat, name) && recipe_best(cat, name, ver, vn)) return 1;
		return resolve_name(name, cat, cn, name, nn, ver, vn);
	}
	snprintf(name, nn, "%s", buf);
	return resolve_name(buf, cat, cn, name, nn, ver, vn);
}
void dep_split(const char *deps, char ***out, int *n)
{
	char buf[4096], *tok, *save = NULL, *p, *slash, *dash;
	char clean[256];
	int versioned;
	snprintf(buf, sizeof buf, "%s", deps);
	for (tok = strtok_r(buf, " \t\n", &save); tok; tok = strtok_r(NULL, " \t\n", &save)) {
		if (*tok == '!') {
			fprintf(stderr, "kpkg: blocker dependencies are not supported, skipped: %s\n", tok);
			continue;
		}
		if (!strcmp(tok, "||") || !strcmp(tok, "(") || !strcmp(tok, ")")) continue;
		p = tok;
		while (*p == '>' || *p == '<' || *p == '=' || *p == '~') p++;
		versioned = p != tok;
		snprintf(clean, sizeof clean, "%s", p);
		p = strchr(clean, '[');
		if (p) *p = 0;
		slash = strchr(clean, '/');
		p = slash ? slash + 1 : clean;
		if (!*p || *p == '*') continue;
		for (dash = p; versioned && *dash; dash++) {
			if (*dash == '-' && dash[1] >= '0' && dash[1] <= '9') {
				*dash = 0;
				break;
			}
		}
		if (strstr(clean, "${") || strchr(clean, '?')) continue;
		if (!list_has(*out, *n, clean)) list_add(out, n, clean);
	}
}
int ensure_tree(void)
{
	char **cats = NULL;
	int n;
	if (exists(repo)) {
		n = tree_categories(&cats);
		list_free(cats, n);
		if (n > 0) return 1;
	}
	if (geteuid() != 0) {
		fputs("kpkg: recipe tree is missing, run as root: kpkg sync\n", stderr);
		return 0;
	}
	puts("kpkg: recipe tree is missing, downloading it now");
	return cmd_sync() == 0;
}
int recipe_ver_ok(const char *s)
{
	if (!*s || !((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'z'))) return 0;
	return strspn(s, "0123456789abcdefghijklmnopqrstuvwxyz.+_~-") == strlen(s) && s[strlen(s) - 1] != '.';
}
static int count_words(const char *s, int skip_arrows)
{
	char buf[4096], *tok, *save = NULL;
	int n = 0, after_arrow = 0;
	snprintf(buf, sizeof buf, "%s", s);
	for (tok = strtok_r(buf, " \t\n", &save); tok; tok = strtok_r(NULL, " \t\n", &save)) {
		if (skip_arrows && !strcmp(tok, "->")) { after_arrow = 1; continue; }
		if (after_arrow) { after_arrow = 0; continue; }
		n++;
	}
	return n;
}
static int hash_bad(const char *s)
{
	char buf[4096], *tok, *save = NULL;
	snprintf(buf, sizeof buf, "%s", s);
	for (tok = strtok_r(buf, " \t\n", &save); tok; tok = strtok_r(NULL, " \t\n", &save))
		if (strlen(tok) != 64 || strspn(tok, "0123456789abcdefABCDEF") != 64) return 1;
	return 0;
}
static int insecure_uri(const char *s)
{
	char buf[4096], *tok, *save = NULL;
	snprintf(buf, sizeof buf, "%s", s);
	for (tok = strtok_r(buf, " \t\n", &save); tok; tok = strtok_r(NULL, " \t\n", &save))
		if (!strncmp(tok, "http://", 7) || !strncmp(tok, "ftp://", 6)) return 1;
	return 0;
}
int recipe_lint(const char *path)
{
	struct recipe r;
	int bad = 0, ns, nh;
	recipe_init(&r);
	if (!recipe_load(path, &r)) {
		recipe_free(&r);
		return 1;
	}
	if (!r.name[0]) { fprintf(stderr, "kpkg: %s: PACKAGE is missing\n", path); bad++; }
	else if (!safe_id(r.name)) { fprintf(stderr, "kpkg: %s: PACKAGE has invalid characters\n", path); bad++; }
	if (!r.version[0]) { fprintf(stderr, "kpkg: %s: VERSION is missing\n", path); bad++; }
	else if (!recipe_ver_ok(r.version)) { fprintf(stderr, "kpkg: %s: VERSION has invalid characters\n", path); bad++; }
	if (!r.description[0]) { fprintf(stderr, "kpkg: %s: DESCRIPTION is missing\n", path); bad++; }
	if (!r.license[0]) { fprintf(stderr, "kpkg: %s: LICENSE is missing\n", path); bad++; }
	if (r.unknown[0]) { fprintf(stderr, "kpkg: %s: unknown header field %s\n", path, r.unknown); bad++; }
	if (r.src_uri[0] && !r.sha256[0]) { fprintf(stderr, "kpkg: %s: SHA256 is missing\n", path); bad++; }
	if (r.src_uri[0] && r.sha256[0]) {
		ns = count_words(r.src_uri, 1);
		nh = count_words(r.sha256, 0);
		if (ns != nh) { fprintf(stderr, "kpkg: %s: %d sources but %d checksums\n", path, ns, nh); bad++; }
		if (hash_bad(r.sha256)) { fprintf(stderr, "kpkg: %s: SHA256 must be 64 hex digits per source\n", path); bad++; }
	}
	if (r.src_uri[0] && insecure_uri(r.src_uri)) { fprintf(stderr, "kpkg: %s: SRC_URI must use https\n", path); bad++; }
	if (!r.src_uri[0] && recipe_phase(&r, "src_install")) { fprintf(stderr, "kpkg: %s: SRC_URI is missing\n", path); bad++; }
	if (!r.src_uri[0] && !recipe_phase(&r, "src_install") && !r.depend[0] && !r.rdepend[0]) {
		fprintf(stderr, "kpkg: %s: the recipe installs nothing and has no dependencies\n", path);
		bad++;
	}
	recipe_free(&r);
	return bad;
}
