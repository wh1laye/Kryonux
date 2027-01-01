#include "kpkg.h"
#include <sys/utsname.h>
char binpkgdir[256] = "/var/cache/kpkg/binpkgs";
int cfg_binpkgs = 0; int opt_nobinpkg;
char cfg_extra_build_flags[512];
int opt_bin; static char **need; static int nneed;
char cfg_binrepo[512] = BINREPO_URL;
char cfg_binfiles[512] = BINFILES_URL;
char cfg_binhost[512]; char cfg_binhost_key[256] = BINHOST_PUBKEY;
static int sha_cmd(const char *script, const char *arg, char *out)
{
	char buf[BUF], *a[6];
	a[0] = "sh"; a[1] = "-c"; a[2] = (char *)script; a[3] = "sh"; a[4] = (char *)arg; a[5] = NULL;
	if (capture(a, buf, sizeof buf) != 0 || strspn(buf, "0123456789abcdef") < 64) return 0;
	memcpy(out, buf, 64); out[64] = 0;
	return 1;
}
static int file_sha(const char *path, char *out)
{
	return sha_cmd("sha256sum \"$1\" | cut -c1-64", path, out);
}
int binpkg_key(const struct recipe *r, char *key)
{
	char dh[72], text[8192];
	if (!sha_cmd("cd \"$1\" && find . -type f ! -name '*.kpkbin*' | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -c1-64", r->dir, dh)) return 0;
	snprintf(text, sizeof text, "%s|%s/%s-%s|%s|%s|%s|%s", dh, r->category, r->name, r->version, cfg_cflags, cfg_cxxflags, cfg_ldflags, r->build_flags);
	return sha_cmd("printf %s \"$1\" | sha256sum | cut -c1-64", text, key);
}
static void bp_paths(const struct recipe *r, const char *key, char *tar, char *meta, size_t n)
{
	snprintf(tar, n, "%s/%s-%s-%s-%.16s.tar.gz", binpkgdir, r->category, r->name, r->version, key);
	snprintf(meta, n, "%s.meta", tar);
}
static int meta_read(const char *meta, char *key, char *sum)
{
	FILE *f = fopen(meta, "r");
	char line[256];
	int ok = 0;
	key[0] = sum[0] = 0;
	if (!f) return 0;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\n")] = 0;
		if (!strncmp(line, "key=", 4) && strlen(line + 4) == 64) { memcpy(key, line + 4, 65); ok |= 1; }
		else if (!strncmp(line, "sha256=", 7) && strlen(line + 7) == 64) { memcpy(sum, line + 7, 65); ok |= 2; }
	}
	fclose(f);
	return ok == 3;
}
static int tar_verify(const char *tar, const char *meta, const char *key)
{
	char k[72], s[72], got[72];
	if (!exists(tar) || !meta_read(meta, k, s)) return 0;
	if (key && strcmp(k, key)) return 0;
	return file_sha(tar, got) && !strcmp(got, s);
}
int binhost_url_ok(const char *u)
{
	size_t l = strlen(u);
	if (l < 12 || l > 400 || strncmp(u, "https://", 8)) return 0;
	return strspn(u, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._~:/%@+-") == l && !strstr(u, "..");
}
static int host_arch(char *out, size_t n)
{
	struct utsname u;
	if (uname(&u) != 0) return 0;
	snprintf(out, n, "%.*s", (int)n - 1, u.machine);
	return 1;
}
static int meta_field(const char *meta, const char *field, char *out, size_t n)
{
	FILE *f = fopen(meta, "r");
	char line[256];
	size_t fl = strlen(field);
	int ok = 0;
	if (!f) return 0;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\n")] = 0;
		if (!strncmp(line, field, fl) && line[fl] == '=') { snprintf(out, n, "%.*s", (int)n - 1, line + fl + 1); ok = 1; break; }
	}
	fclose(f);
	return ok;
}
static int bh_get(const char *base, const char *out)
{
	char url[BUF + 300], *a[16];
	int n = 0;
	snprintf(url, sizeof url, "%s/%s", cfg_binhost, base);
	if (!binhost_url_ok(url)) return 0;
	a[n++] = "curl"; a[n++] = "-fsSL"; a[n++] = "--proto"; a[n++] = "=https"; a[n++] = "--proto-redir"; a[n++] = "=https";
	a[n++] = "--max-redirs"; a[n++] = "5"; a[n++] = "--connect-timeout"; a[n++] = "10"; a[n++] = "--max-time"; a[n++] = "900";
	a[n++] = "-o"; a[n++] = (char *)out; a[n++] = url; a[n] = NULL;
	return run(a) == 0;
}
static void bh_clean(const char *p1, const char *p2, const char *p3, const char *p4)
{
	unlink(p1); unlink(p2); unlink(p3); unlink(p4);
}
static int binhost_pull(const char *key, const char *tar, const char *meta)
{
	char tp[BUF + 270], mp[BUF + 270], ts[BUF + 280], ms[BUF + 280], tsf[BUF + 280], msf[BUF + 280];
	char tb[300], mb[320], sb[330], arch[72], host[64], k[72], s[72], got[72];
	const char *sl = strrchr(tar, '/');
	snprintf(tb, sizeof tb, "%.*s", (int)sizeof tb - 1, sl ? sl + 1 : tar);
	snprintf(mb, sizeof mb, "%s.meta", tb);
	if (!host_arch(host, sizeof host) || strcmp(host, "x86_64")) {
		fprintf(stderr, "kpkg: binhost: host architecture %s is not x86_64, building from source\n", host);
		return 0;
	}
	if (!have("minisign") || access(cfg_binhost_key, R_OK) != 0) {
		fprintf(stderr, "kpkg: binhost: minisign or the key %s is missing, building from source\n", cfg_binhost_key);
		return 0;
	}
	if (!mkdirs(binpkgdir)) return 0;
	snprintf(tp, sizeof tp, "%s.bh", tar); snprintf(mp, sizeof mp, "%s.bh", meta);
	snprintf(ts, sizeof ts, "%s.minisig.bh", tar); snprintf(ms, sizeof ms, "%s.minisig.bh", meta);
	snprintf(tsf, sizeof tsf, "%s.minisig", tar); snprintf(msf, sizeof msf, "%s.minisig", meta);
	bh_clean(tp, mp, ts, ms);
	if (!bh_get(mb, mp)) {
		fprintf(stderr, "kpkg: binhost: no binary package for these flags, building from source\n");
		goto bad;
	}
	snprintf(sb, sizeof sb, "%s.minisig", mb);
	if (!bh_get(sb, ms) || !verify_sig_with(cfg_binhost_key, mp, ms)) {
		fprintf(stderr, "kpkg: binhost: metadata signature is missing or invalid, building from source\n");
		goto bad;
	}
	if (!meta_field(mp, "arch", arch, sizeof arch) || strcmp(arch, "x86_64")) {
		fprintf(stderr, "kpkg: binhost: package architecture is not x86_64, building from source\n");
		goto bad;
	}
	if (!meta_read(mp, k, s) || strcmp(k, key)) {
		fprintf(stderr, "kpkg: binhost: package does not match the recipe and build flags, building from source\n");
		goto bad;
	}
	snprintf(sb, sizeof sb, "%s.minisig", tb);
	if (!bh_get(tb, tp) || !bh_get(sb, ts)) {
		fprintf(stderr, "kpkg: binhost: package or signature is missing, building from source\n");
		goto bad;
	}
	if (!verify_sig_with(cfg_binhost_key, tp, ts)) {
		fprintf(stderr, "kpkg: binhost: package signature is invalid, building from source\n");
		goto bad;
	}
	if (!file_sha(tp, got) || strcmp(got, s)) {
		fprintf(stderr, "kpkg: binhost: package checksum differs from its metadata, building from source\n");
		goto bad;
	}
	if (rename(tp, tar) != 0 || rename(mp, meta) != 0 || rename(ts, tsf) != 0 || rename(ms, msf) != 0) {
		unlink(tar); unlink(meta); unlink(tsf); unlink(msf);
		goto bad;
	}
	printf("kpkg: binhost: signature verified for %s\n", tb);
	return 1;
bad:
	bh_clean(tp, mp, ts, ms);
	return 0;
}
void binpkg_require(const char *catname)
{
	list_add(&need, &nneed, catname);
}
int binpkg_required(const char *cat, const char *name)
{
	char k[260];
	snprintf(k, sizeof k, "%s/%s", cat, name);
	return opt_bin > 1 || list_has(need, nneed, k);
}
static int repo_get(const char *url, const char *out)
{
	char *a[16];
	int n = 0;
	if (!binhost_url_ok(url)) return 0;
	a[n++] = "curl"; a[n++] = "-fsSL"; a[n++] = "--proto"; a[n++] = "=https"; a[n++] = "--proto-redir"; a[n++] = "=https";
	a[n++] = "--max-redirs"; a[n++] = "5"; a[n++] = "--connect-timeout"; a[n++] = "10"; a[n++] = "--max-time"; a[n++] = "3600";
	a[n++] = "-o"; a[n++] = (char *)out; a[n++] = (char *)url; a[n] = NULL;
	return run(a) == 0;
}
static int append_file(FILE *to, const char *from)
{
	char buf[65536];
	size_t got;
	int ok = 1;
	FILE *f = fopen(from, "rb");
	if (!f) return 0;
	while ((got = fread(buf, 1, sizeof buf, f)) > 0)
		if (fwrite(buf, 1, got, to) != got) { ok = 0; break; }
	if (ferror(f)) ok = 0;
	fclose(f);
	return ok;
}
static int repo_meta(const struct recipe *r, const char *key, char *base, size_t bn, const char *mp)
{
	char url[BUF + 700], sp[BUF + 300], k[72], s[72], arch[72], pkg[600], want[600];
	int ok;
	if (!cfg_binrepo[0] || !have("minisign") || access(cfg_binhost_key, R_OK) != 0 || !mkdirs(binpkgdir)) return 0;
	snprintf(base, bn, "%s/%s/%s/%s-%s/%s-%s.kpkbin", cfg_binrepo, r->category, r->name, r->name, r->version, r->name, r->version);
	snprintf(sp, sizeof sp, "%s.minisig", mp);
	snprintf(url, sizeof url, "%s.meta", base);
	ok = repo_get(url, mp);
	snprintf(url, sizeof url, "%s.meta.minisig", base);
	ok = ok && repo_get(url, sp) && verify_sig_with(cfg_binhost_key, mp, sp);
	unlink(sp);
	snprintf(want, sizeof want, "%s/%s-%s", r->category, r->name, r->version);
	ok = ok && meta_read(mp, k, s) && !strcmp(k, key) && meta_field(mp, "package", pkg, sizeof pkg) && !strcmp(pkg, want)
		&& meta_field(mp, "arch", arch, sizeof arch) && !strcmp(arch, "x86_64");
	if (!ok) unlink(mp);
	return ok;
}
static int repo_pull(const struct recipe *r, const char *key, const char *tar, const char *meta)
{
	char base[BUF + 600], file[256], rel[32], files[560], url[BUF + 900], mp[BUF + 270], tp[BUF + 270], pp[BUF + 280], num[16], k[72], s[72], got[72];
	FILE *out;
	long parts;
	int i, ok = 1;
	snprintf(mp, sizeof mp, "%s.rp", meta);
	snprintf(tp, sizeof tp, "%s.rp", tar);
	snprintf(pp, sizeof pp, "%s.part.rp", tar);
	if (!repo_meta(r, key, base, sizeof base, mp)) return 0;
	parts = meta_field(mp, "parts", num, sizeof num) ? strtol(num, NULL, 10) : 1;
	if (!meta_field(mp, "file", file, sizeof file) || !file[0] || file[0] == '.'
		|| strspn(file, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") != strlen(file)) {
		unlink(mp);
		return 0;
	}
	if (!meta_field(mp, "release", rel, sizeof rel)) snprintf(rel, sizeof rel, "binpkgs");
	if (strncmp(rel, "binpkgs", 7) || (rel[7] && (rel[7] != '-' || !rel[8] || strspn(rel + 8, "0123456789") != strlen(rel + 8)))) {
		unlink(mp);
		return 0;
	}
	snprintf(files, sizeof files, "%s%s", cfg_binfiles, rel + 7);
	out = parts >= 1 && parts <= 100 ? fopen(tp, "wb") : NULL;
	if (!out) { unlink(mp); return 0; }
	printf("kpkg: downloading binary package %s/%s-%s\n", r->category, r->name, r->version);
	for (i = 0; i < parts && ok; i++) {
		if (parts == 1) snprintf(url, sizeof url, "%s/%s", files, file);
		else snprintf(url, sizeof url, "%s/%s.%02d", files, file, i);
		ok = repo_get(url, pp) && append_file(out, pp);
		unlink(pp);
	}
	if (fclose(out) != 0) ok = 0;
	ok = ok && meta_read(mp, k, s) && file_sha(tp, got) && !strcmp(got, s) && rename(tp, tar) == 0 && rename(mp, meta) == 0;
	if (!ok) {
		fprintf(stderr, "kpkg: binary package download or checksum check failed\n");
		unlink(tp); unlink(mp);
		return 0;
	}
	printf("kpkg: signature and SHA256 verified\n");
	return 1;
}
int binpkg_available(const struct recipe *r, int fetch)
{
	char key[72], tar[BUF + 256], meta[BUF + 262], base[BUF + 600], mp[BUF + 270];
	if (recipe_phase(r, "pkg_preinst") || (opt_nobinpkg & 1) || (!opt_bin && recipe_phase(r, "pkg_postinst")) || !binpkg_key(r, key)) return 0;
	bp_paths(r, key, tar, meta, sizeof tar);
	if (tar_verify(tar, meta, key)) return 1;
	if (fetch) return mkdirs(binpkgdir) && repo_pull(r, key, tar, meta);
	snprintf(mp, sizeof mp, "%s.rp", meta);
	if (!repo_meta(r, key, base, sizeof base, mp)) return 0;
	unlink(mp);
	return 1;
}
int binpkg_use(const struct recipe *r, const char *key, const char *image)
{
	char tar[BUF + 256], meta[BUF + 262], *a[8];
	if (!cfg_binpkgs || opt_nobinpkg || recipe_phase(r, "pkg_preinst") || (!opt_bin && recipe_phase(r, "pkg_postinst"))) return 0;
	bp_paths(r, key, tar, meta, sizeof tar);
	if (!exists(tar) && opt_bin) repo_pull(r, key, tar, meta);
	if (!exists(tar) && cfg_binhost[0]) binhost_pull(key, tar, meta);
	if (!exists(tar)) return 0;
	if (!tar_verify(tar, meta, key)) {
		fprintf(stderr, "kpkg: binary package %s failed the integrity check, removed\n", tar);
		unlink(tar); unlink(meta);
		return 0;
	}
	a[0] = "tar"; a[1] = "--numeric-owner"; a[2] = "-xzpf"; a[3] = tar; a[4] = "-C"; a[5] = (char *)image; a[6] = NULL;
	if (run(a) != 0) {
		char *w[] = { "find", (char *)image, "-mindepth", "1", "-delete", NULL };
		if (run(w) != 0) fprintf(stderr, "kpkg: cannot clean %s\n", image);
		fprintf(stderr, "kpkg: cannot unpack %s, building from source\n", tar);
		return 0;
	}
	printf("kpkg: using binary package %s\n", tar);
	return 1;
}
void binpkg_store(const struct recipe *r, const char *key, const char *image)
{
	char tar[BUF + 256], meta[BUF + 262], part[BUF + 270], mp[BUF + 270], sum[72], *a[9];
	FILE *f;
	if (!cfg_binpkgs || opt_nobinpkg || recipe_phase(r, "pkg_preinst") || (!opt_bin && recipe_phase(r, "pkg_postinst"))) return;
	if (!mkdirs(binpkgdir)) return;
	bp_paths(r, key, tar, meta, sizeof tar);
	snprintf(part, sizeof part, "%s.part", tar);
	snprintf(mp, sizeof mp, "%s.part", meta);
	a[0] = "tar"; a[1] = "--numeric-owner"; a[2] = "-czpf"; a[3] = part; a[4] = "-C"; a[5] = (char *)image; a[6] = "."; a[7] = NULL;
	if (run(a) != 0 || !file_sha(part, sum)) { unlink(part); fputs("kpkg: warning: cannot create the binary package\n", stderr); return; }
	f = fopen(mp, "w");
	if (!f) { unlink(part); return; }
	{
		char host[72] = "x86_64";
		host_arch(host, sizeof host);
		fprintf(f, "key=%s\nsha256=%s\npackage=%s/%s-%s\narch=%s\n", key, sum, r->category, r->name, r->version, host);
	}
	if (fclose(f) != 0 || rename(part, tar) != 0 || rename(mp, meta) != 0) { unlink(part); unlink(mp); unlink(tar); unlink(meta); return; }
	printf("kpkg: stored binary package %s\n", tar);
}
int cmd_binpkgs(int argc, char **argv)
{
	struct dirent **nl;
	int n, i, bad = 0, cnt = 0, clean = 0, verify = 0;
	char tar[BUF + 256], meta[BUF + 262], k[72], s[72];
	if (argc != 1 || (strcmp(argv[0], "list") && strcmp(argv[0], "verify") && strcmp(argv[0], "clean"))) {
		fputs("kpkg: usage: kpkg binpkgs list|verify|clean\n", stderr);
		return 1;
	}
	clean = !strcmp(argv[0], "clean"); verify = !strcmp(argv[0], "verify");
	if (clean && !need_root()) return 1;
	n = scandir(binpkgdir, &nl, NULL, alphasort);
	for (i = 0; i < n; i++) {
		size_t l = strlen(nl[i]->d_name);
		if (l > 7 && !strcmp(nl[i]->d_name + l - 7, ".tar.gz") && l < 240) {
			snprintf(tar, sizeof tar, "%s/%s", binpkgdir, nl[i]->d_name);
			snprintf(meta, sizeof meta, "%s.meta", tar);
			cnt++;
			if (clean) { unlink(tar); unlink(meta); }
			else {
				int ok = meta_read(meta, k, s) && tar_verify(tar, meta, NULL);
				if (!ok) bad++;
				if (!verify || !ok) printf("%s %s\n", ok ? "ok " : "BAD", nl[i]->d_name);
			}
		}
		free(nl[i]);
	}
	if (n >= 0) free(nl);
	if (clean) { printf("kpkg: removed %d binary packages\n", cnt); return 0; }
	printf("kpkg: %d binary packages, %d damaged\n", cnt, bad);
	return bad ? 1 : 0;
}
struct saved { char cf[512], cx[512], ld[512]; int jobs; };
static struct saved sv; static int applied;
static char *next_tok(char **p)
{
	char *s = *p, *e;
	while (*s == ' ' || *s == '\t') s++;
	if (!*s) return NULL;
	if (strchr(s, '=') && strchr(s, '=') < s + strcspn(s, " \t") && s[strcspn(s, "= \t")] == '=' && s[strcspn(s, "= \t") + 1] == '"') {
		e = strchr(s + strcspn(s, "=") + 2, '"');
		if (!e) { *p = s + strlen(s); return s; }
		e++;
		if (*e) *e++ = 0;
		*p = e;
		return s;
	}
	e = s + strcspn(s, " \t");
	if (*e) *e++ = 0;
	*p = e;
	return s;
}
void pkgopts_apply(const char *cat, const char *name)
{
	FILE *f = fopen(PKGOPTS, "r");
	struct stat st;
	char line[BUF], key[260], *h, *p, *tok, *eq, *v, *who;
	size_t l;
	long lv;
	int ln = 0;
	applied = 1;
	memcpy(sv.cf, cfg_cflags, 512); memcpy(sv.cx, cfg_cxxflags, 512); memcpy(sv.ld, cfg_ldflags, 512); sv.jobs = jobs;
	cfg_extra_build_flags[0] = 0;
	if (!f) return;
	if (fstat(fileno(f), &st) != 0 || (geteuid() == 0 && (st.st_uid != 0 || (st.st_mode & (S_IWGRP | S_IWOTH))))) {
		fprintf(stderr, "kpkg: %s must be owned by root and not writable by others, the file is ignored\n", PKGOPTS);
		fclose(f);
		return;
	}
	snprintf(key, sizeof key, "%s/%s", cat, name);
	while (fgets(line, sizeof line, f)) {
		ln++;
		h = strchr(line, '#');
		if (h) *h = 0;
		p = trim(line);
		if (!*p) continue;
		who = next_tok(&p);
		if (!who || (strcmp(who, key) && strcmp(who, name))) continue;
		while ((tok = next_tok(&p)) != NULL) {
			eq = strchr(tok, '=');
			if (!eq) { fprintf(stderr, "kpkg: %s:%d: expected KEY=value, ignored\n", PKGOPTS, ln); continue; }
			*eq = 0; v = eq + 1; l = strlen(v);
			if (l >= 2 && v[0] == '"' && v[l - 1] == '"') { v[l - 1] = 0; v++; }
			if (!strcmp(tok, "CFLAGS") || !strcmp(tok, "CXXFLAGS") || !strcmp(tok, "LDFLAGS") || !strcmp(tok, "BUILD_FLAGS")) {
				if (!flags_ok(v)) { fprintf(stderr, "kpkg: %s:%d: %s has unsupported characters or options, ignored\n", PKGOPTS, ln, tok); continue; }
				if (!strcmp(tok, "CFLAGS")) snprintf(cfg_cflags, 512, "%s", v);
				else if (!strcmp(tok, "CXXFLAGS")) snprintf(cfg_cxxflags, 512, "%s", v);
				else if (!strcmp(tok, "LDFLAGS")) snprintf(cfg_ldflags, 512, "%s", v);
				else snprintf(cfg_extra_build_flags, sizeof cfg_extra_build_flags, "%s", v);
			} else if (!strcmp(tok, "JOBS")) {
				lv = strtol(v, NULL, 10);
				if (lv < 0 || lv > 256) { fprintf(stderr, "kpkg: %s:%d: JOBS must be 0 to 256, ignored\n", PKGOPTS, ln); continue; }
				jobs = (int)lv;
			} else if (!strcmp(tok, "BINPKG")) {
				if (!strcmp(v, "no") || !strcmp(v, "0")) opt_nobinpkg |= 2;
			} else fprintf(stderr, "kpkg: %s:%d: unknown option %s, ignored\n", PKGOPTS, ln, tok);
		}
	}
	fclose(f);
}
void pkgopts_restore(void)
{
	if (!applied) return;
	memcpy(cfg_cflags, sv.cf, 512); memcpy(cfg_cxxflags, sv.cx, 512); memcpy(cfg_ldflags, sv.ld, 512); jobs = sv.jobs;
	cfg_extra_build_flags[0] = 0; opt_nobinpkg &= ~2; applied = 0;
}
static int dep_children(const char *cat, const char *name, const char *ver, char ***out)
{
	char path[BUF + 256];
	struct recipe r;
	int n = 0;
	*out = NULL;
	recipe_init(&r);
	if (!recipe_path(cat, name, ver, path, sizeof path) || !recipe_load(path, &r)) { recipe_free(&r); return 0; }
	snprintf(r.category, sizeof r.category, "%s", cat); snprintf(r.name, sizeof r.name, "%s", name); snprintf(r.version, sizeof r.version, "%s", ver);
	snprintf(r.dir, sizeof r.dir, "%.*s", (int)sizeof r.dir - 1, path);
	if (strrchr(r.dir, '/')) *strrchr(r.dir, '/') = 0;
	recipe_expand(&r);
	dep_split(r.depend, out, &n);
	dep_split(r.rdepend, out, &n);
	recipe_free(&r);
	return n;
}
static char walk_stack[34][300];
static int tree_walk(const char *cat, const char *name, const char *ver, int depth, char ***seen, int *nseen)
{
	char **kids, key[300], iv[64], c2[128], n2[128], v2[64];
	int nk, i, d, missing = 0, inst;
	snprintf(key, sizeof key, "%s/%s", cat, name);
	inst = db_installed_version(cat, name, iv, sizeof iv);
	printf("%*s%s/%s-%s", depth * 2, "", cat, name, ver);
	if (!inst) puts(" [not installed]");
	else if (strcmp(iv, ver)) printf(" [installed %s]\n", iv);
	else puts(" [installed]");
	for (d = 0; d < depth; d++)
		if (!strcmp(walk_stack[d], key)) { printf("%*s(cycle)\n", depth * 2 + 2, ""); return 0; }
	if (list_has(*seen, *nseen, key)) return 0;
	list_add(seen, nseen, key);
	if (depth >= 32) return 0;
	snprintf(walk_stack[depth], sizeof walk_stack[0], "%s", key);
	nk = dep_children(cat, name, ver, &kids);
	for (i = 0; i < nk; i++) {
		if (!resolve_dep(kids[i], c2, sizeof c2, n2, sizeof n2, v2, sizeof v2)) {
			printf("%*s%s [unresolved]\n", depth * 2 + 2, "", kids[i]);
			missing++;
			continue;
		}
		missing += tree_walk(c2, n2, v2, depth + 1, seen, nseen);
	}
	list_free(kids, nk);
	return missing;
}
int cmd_deptree(int argc, char **argv)
{
	char cat[128], name[128], ver[64], **seen = NULL;
	int nseen = 0, bad;
	if (argc != 1) { fputs("kpkg: usage: kpkg deptree package\n", stderr); return 1; }
	if (!ensure_tree() || !resolve_name(argv[0], cat, sizeof cat, name, sizeof name, ver, sizeof ver)) return 1;
	bad = tree_walk(cat, name, ver, 0, &seen, &nseen);
	list_free(seen, nseen);
	return bad ? 1 : 0;
}
int cmd_revdeps(int argc, char **argv)
{
	char cat[128], name[128], ver[64], **hits = NULL, **cats = NULL, **kids, dir[BUF], key[300];
	int nh = 0, all = 0, i, j, k, nc, np, nk;
	struct dirent **nl;
	if (argc == 2 && !strcmp(argv[0], "-a")) { all = 1; argv++; argc--; }
	if (argc != 1) { fputs("kpkg: usage: kpkg revdeps [-a] package   (-a also scans the recipe tree)\n", stderr); return 1; }
	if (!ensure_tree() || !resolve_name(argv[0], cat, sizeof cat, name, sizeof name, ver, sizeof ver)) return 1;
	if (!all) {
		nh = db_reverse_deps(name, &hits);
	} else {
		char **rts = NULL; int nr, r;
		nc = tree_categories(&cats);
		nr = repo_roots(&rts);
		for (r = 0; r < nr; r++)
		for (i = 0; i < nc; i++) {
			snprintf(dir, sizeof dir, "%s/%s", rts[r], cats[i]);
			np = scandir(dir, &nl, NULL, alphasort);
			for (j = 0; j < np; j++) {
				char v2[64];
				const char *pr = nl[j]->d_name[0] != '.' ? pkg_root(cats[i], nl[j]->d_name) : NULL;
				if (pr && !strcmp(pr, rts[r]) && strcmp(nl[j]->d_name, name) && recipe_best(cats[i], nl[j]->d_name, v2, sizeof v2)) {
					nk = dep_children(cats[i], nl[j]->d_name, v2, &kids);
					for (k = 0; k < nk; k++) {
						char *sl = strchr(kids[k], '/');
						if (!strcmp(sl ? sl + 1 : kids[k], name)) {
							snprintf(key, sizeof key, "%s/%s", cats[i], nl[j]->d_name);
							if (!list_has(hits, nh, key)) list_add(&hits, &nh, key);
							break;
						}
					}
					list_free(kids, nk);
				}
				free(nl[j]);
			}
			if (np >= 0) free(nl);
		}
		list_free(rts, nr);
		list_free(cats, nc);
	}
	for (i = 0; i < nh; i++) puts(hits[i]);
	if (!nh) printf("kpkg: nothing %sdepends on %s/%s\n", all ? "" : "installed ", cat, name);
	list_free(hits, nh);
	return 0;
}
