#include "kpkg.h"
#include <gnu/libc-version.h>

char foreign_image[BUF];
struct recipe foreign_recipe;
static char notes_units, notes_scripts;

int foreign_is(const char *arg)
{
	static const char *ext[] = { ".deb", ".pkg.tar.zst", ".pkg.tar.xz", ".pkg.tar.gz", NULL };
	size_t l = strlen(arg);
	int i;
	for (i = 0; ext[i]; i++) {
		size_t e = strlen(ext[i]);
		if (l > e && !strcmp(arg + l - e, ext[i])) return 1;
	}
	return 0;
}

static int join(char *out, size_t n, const char *a, const char *b)
{
	int w = snprintf(out, n, "%s%s%s", a, *a && a[strlen(a) - 1] != '/' ? "/" : "", b);
	return w > 0 && (size_t)w < n;
}

static int untar(const char *tar, const char *dir)
{
	char *a[] = { "tar", "--no-same-owner", "-xpf", (char *)tar, "-C", (char *)dir, NULL };
	return run(a) == 0;
}

static int ar_split(const char *deb, const char *base, char *control, char *data, size_t n)
{
	FILE *f = fopen(deb, "rb"), *o;
	char h[60], name[17], num[11], buf[65536], out[BUF], *end;
	unsigned long long size, left;
	size_t got;
	int ok = 0, i;
	control[0] = data[0] = 0;
	if (!f) return 0;
	if (fread(buf, 1, 8, f) != 8 || memcmp(buf, "!<arch>\n", 8)) goto done;
	while (fread(h, 1, sizeof h, f) == sizeof h) {
		if (h[58] != '`' || h[59] != '\n') goto done;
		memcpy(name, h, 16);
		name[16] = 0;
		for (i = 15; i >= 0 && (name[i] == ' ' || name[i] == '/'); i--) name[i] = 0;
		memcpy(num, h + 48, 10);
		num[10] = 0;
		size = strtoull(num, &end, 10);
		if (end == num) goto done;
		o = NULL;
		if ((!strncmp(name, "control.tar", 11) || !strncmp(name, "data.tar", 8)) && !strchr(name, '/')) {
			if (!join(out, sizeof out, base, name)) goto done;
			snprintf(name[0] == 'c' ? control : data, n, "%s", out);
			if (!(o = fopen(out, "wb"))) goto done;
		}
		for (left = size; left; left -= got) {
			got = fread(buf, 1, left < sizeof buf ? (size_t)left : sizeof buf, f);
			if (!got || (o && fwrite(buf, 1, got, o) != got)) {
				if (o) fclose(o);
				goto done;
			}
		}
		if (o && fclose(o)) goto done;
		if ((size & 1) && fgetc(f) == EOF) break;
	}
	ok = control[0] && data[0];
done:
	fclose(f);
	return ok;
}

static int field(const char *file, const char *key, char *out, size_t n)
{
	FILE *f = fopen(file, "r");
	char line[BUF], *s;
	size_t k = strlen(key);
	out[0] = 0;
	if (!f) return 0;
	while (fgets(line, sizeof line, f)) {
		if (strncmp(line, key, k)) continue;
		s = trim(line + k);
		if (strlen(s) >= n && strncmp(key, "Description", 11) && strncmp(key, "pkgdesc", 7)) break;
		snprintf(out, n, "%.*s", (int)n - 1, s);
		break;
	}
	fclose(f);
	return out[0] != 0;
}

static void clean_version(char *v)
{
	for (; *v; v++) {
		*v = (char)tolower((unsigned char)*v);
		if (!strchr("0123456789abcdefghijklmnopqrstuvwxyz.+_~-", *v)) *v = '_';
	}
}

static int name_blocked(const char *n)
{
	static const char *exact[] = { "glibc", "libc6", "openrc", "kpkg", "systemd", "kryonk", "limine", "filesystem", "base-files", NULL };
	static const char *prefix[] = { "linux-image", "linux-headers", "linux-firmware", "linux-modules", "kryonk-", NULL };
	int i;
	if (!strcmp(n, "linux") || !strcmp(n, "linux-lts") || !strcmp(n, "linux-zen") || !strcmp(n, "linux-hardened")) return 1;
	for (i = 0; exact[i]; i++)
		if (!strcmp(n, exact[i])) return 1;
	for (i = 0; prefix[i]; i++)
		if (!strncmp(n, prefix[i], strlen(prefix[i]))) return 1;
	return 0;
}

static int starts(const char *s, const char *p)
{
	return !strncmp(s, p, strlen(p));
}

static int path_blocked(const char *rel)
{
	static const char *dirs[] = { "boot/", "dev/", "proc/", "sys/", "run/", "tmp/", "usr/lib/modules/", "usr/lib/firmware/", "usr/lib/openrc/", "etc/kpkg/", "etc/openrc/", "etc/runlevels/", "var/db/kpkg/", "var/lib/kpkg/", "etc/pam.d/", "etc/sudoers.d/", NULL };
	static const char *files[] = { "etc/passwd", "etc/shadow", "etc/group", "etc/gshadow", "etc/fstab", "etc/rc.conf", "etc/doas.conf", "etc/sudoers", "etc/ld.so.preload", NULL };
	static const char *libc[] = { "libc.so.6", "libm.so.6", "libdl.so.2", "librt.so.1", "libpthread.so.0", "ld-linux-x86-64.so.2", NULL };
	const char *base = strrchr(rel, '/');
	int i;
	base = base ? base + 1 : rel;
	for (i = 0; dirs[i]; i++)
		if (starts(rel, dirs[i])) return 1;
	for (i = 0; files[i]; i++)
		if (!strcmp(rel, files[i])) return 1;
	for (i = 0; libc[i]; i++)
		if (!strcmp(base, libc[i])) return 1;
	return 0;
}

static void drop_multiarch(char *s)
{
	char *p;
	while ((p = strstr(s, "/x86_64-linux-gnu/"))) memmove(p, p + 17, strlen(p + 17) + 1);
}

static void map_path(const char *rel, char *out, size_t n)
{
	static const char *top[] = { "bin/", "sbin/", "lib/", "lib64/", NULL };
	char tmp[PATH_MAX], live[PATH_MAX], real[PATH_MAX], *sl;
	struct stat st;
	int i, pre = 0;
	for (i = 0; top[i]; i++)
		if (starts(rel, top[i])) pre = 1;
	if (snprintf(tmp, sizeof tmp, "%s%s", pre ? "usr/" : "", rel) >= (int)sizeof tmp) {
		out[0] = 0;
		return;
	}
	drop_multiarch(tmp);
	if (starts(tmp, "usr/lib64/")) memmove(tmp + 7, tmp + 9, strlen(tmp + 9) + 1);
	snprintf(out, n, "%s", tmp);
	for (sl = strchr(tmp, '/'); sl; sl = strchr(sl + 1, '/')) {
		*sl = 0;
		snprintf(live, sizeof live, "/%.*s", (int)sizeof live - 2, tmp);
		*sl = '/';
		if (lstat(live, &st) || !S_ISLNK(st.st_mode)) continue;
		if (!realpath(live, real) || !is_dir(real) || !real[1]) continue;
		if (snprintf(out, n, "%s%s", real + 1, sl) >= (int)n) out[0] = 0;
	}
}

static int stage(const char *raw, const char *rel, const char *image)
{
	char full[PATH_MAX], sub[PATH_MAX], mapped[PATH_MAX], dst[PATH_MAX], link[PATH_MAX], *sl;
	const char *p;
	struct dirent *e;
	struct stat st;
	ssize_t l;
	DIR *d;
	int ok = 0, depth = 0;
	for (p = rel; *p; p++)
		if (*p == '/') depth++;
	if (depth > 96) {
		fputs("kpkg: refusing the package, its directories are nested too deeply\n", stderr);
		return 0;
	}
	if (!join(full, sizeof full, raw, rel)) return 0;
	if (!(d = opendir(full))) return 0;
	while ((e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		for (p = e->d_name; *p; p++)
			if ((unsigned char)*p < 32) {
				fputs("kpkg: the package has a file name with control characters\n", stderr);
				goto done;
			}
		if (!join(sub, sizeof sub, rel, e->d_name) || !join(full, sizeof full, raw, sub) || lstat(full, &st)) goto done;
		if (S_ISDIR(st.st_mode)) {
			if (!stage(raw, sub, image)) goto done;
			continue;
		}
		if (!S_ISREG(st.st_mode) && !S_ISLNK(st.st_mode)) {
			fprintf(stderr, "kpkg: refusing the special file /%s\n", sub);
			goto done;
		}
		map_path(sub, mapped, sizeof mapped);
		if (!mapped[0]) goto done;
		if (starts(mapped, "usr/lib/systemd/") || starts(mapped, "etc/systemd/") || starts(mapped, "etc/init.d/")) {
			notes_units = 1;
			continue;
		}
		if (path_blocked(mapped)) {
			fprintf(stderr, "kpkg: refusing the package, it would install the protected path /%s\n", mapped);
			goto done;
		}
		if (!join(dst, sizeof dst, image, mapped)) goto done;
		sl = strrchr(dst, '/');
		*sl = 0;
		if (!mkdirs(dst)) goto done;
		*sl = '/';
		if (!lstat(dst, &st)) {
			fprintf(stderr, "kpkg: two files of the package map to /%s\n", mapped);
			goto done;
		}
		if (lstat(full, &st)) goto done;
		if (S_ISLNK(st.st_mode)) {
			l = readlink(full, link, sizeof link - 1);
			if (l < 0) goto done;
			link[l] = 0;
			drop_multiarch(link);
			if (symlink(link, dst)) goto done;
		} else {
			if (chmod(full, st.st_mode & 0775) || rename(full, dst)) goto done;
		}
	}
	ok = 1;
done:
	closedir(d);
	return ok;
}

static int in_tree(const char *dir, const char *name)
{
	char full[PATH_MAX];
	struct dirent *e;
	struct stat st;
	DIR *d = opendir(dir);
	int found = 0;
	if (!d) return 0;
	while (!found && (e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (!join(full, sizeof full, dir, e->d_name) || lstat(full, &st)) continue;
		if (S_ISDIR(st.st_mode)) found = in_tree(full, name);
		else found = !strcmp(e->d_name, name);
	}
	closedir(d);
	return found;
}

static int have_lib(const char *image, const char *so, const char *cache)
{
	static const char *dirs[] = { "/usr/lib", "/usr/local/lib", "/lib", "/usr/lib64", "/lib64", NULL };
	char p[PATH_MAX], key[300];
	int i;
	if (strchr(so, '/')) return exists(so);
	for (i = 0; dirs[i]; i++)
		if (join(p, sizeof p, dirs[i], so) && exists(p)) return 1;
	snprintf(key, sizeof key, "\t%.290s (", so);
	if (strstr(cache, key)) return 1;
	return in_tree(image, so);
}

static int elf_check(const char *file, const char *image, const char *cache, char ***miss, int *nmiss)
{
	static char out[1 << 18];
	unsigned char h[20];
	char *a[] = { "readelf", "-dVW", (char *)file, NULL }, *p, *q, msg[320];
	FILE *f = fopen(file, "rb");
	size_t n;
	if (!f) return 0;
	n = fread(h, 1, sizeof h, f);
	fclose(f);
	if (n < sizeof h || memcmp(h, "\177ELF", 4)) return 1;
	if (h[4] != 2 || h[18] != 62 || h[19]) {
		snprintf(msg, sizeof msg, "a binary for another architecture: %.240s", file + strlen(image));
		list_add(miss, nmiss, msg);
		return 1;
	}
	if (capture(a, out, sizeof out) != 0 || strlen(out) + 1 >= sizeof out) return 0;
	for (p = out; (p = strstr(p, "(NEEDED)")); p++) {
		if (!(q = strchr(p, '['))) continue;
		n = strcspn(q + 1, "]\n");
		snprintf(msg, sizeof msg, "%.*s", (int)(n < 256 ? n : 256), q + 1);
		if (!have_lib(image, msg, cache) && !list_has(*miss, *nmiss, msg)) list_add(miss, nmiss, msg);
	}
	for (p = out; (p = strstr(p, "Name: GLIBC_")); p++) {
		q = p + 12;
		n = strspn(q, "0123456789.");
		if (!n || n > 30) continue;
		snprintf(msg, sizeof msg, "%.*s", (int)n, q);
		if (vercmp(msg, gnu_get_libc_version()) <= 0) continue;
		snprintf(msg, sizeof msg, "glibc %.*s (installed: %s)", (int)n, q, gnu_get_libc_version());
		if (!list_has(*miss, *nmiss, msg)) list_add(miss, nmiss, msg);
	}
	return 1;
}

static int scan(const char *dir, const char *image, const char *cache, char ***miss, int *nmiss)
{
	char full[PATH_MAX];
	struct dirent *e;
	struct stat st;
	DIR *d = opendir(dir);
	int ok = 1;
	if (!d) return 0;
	while (ok && (e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (!join(full, sizeof full, dir, e->d_name) || lstat(full, &st)) ok = 0;
		else if (S_ISDIR(st.st_mode)) ok = scan(full, image, cache, miss, nmiss);
		else if (S_ISREG(st.st_mode)) ok = elf_check(full, image, cache, miss, nmiss);
	}
	closedir(d);
	return ok;
}

static int read_deb(const char *pkg, const char *base, const char *raw, char *name, size_t nn, char *ver, size_t vn, char *desc, size_t dn)
{
	static const char *scripts[] = { "preinst", "postinst", "prerm", "postrm", NULL };
	char control[BUF], data[BUF], cdir[BUF], p[BUF + 32], arch[32];
	int i;
	if (!ar_split(pkg, base, control, data, sizeof control)) return 0;
	if (!join(cdir, sizeof cdir, base, "control") || !mkdirs(cdir) || !untar(control, cdir) || !untar(data, raw)) return 0;
	join(p, sizeof p, cdir, "control");
	field(p, "Package:", name, nn);
	field(p, "Version:", ver, vn);
	field(p, "Description:", desc, dn);
	field(p, "Architecture:", arch, sizeof arch);
	for (i = 0; scripts[i]; i++)
		if (join(p, sizeof p, cdir, scripts[i]) && exists(p)) notes_scripts = 1;
	if (strcmp(arch, "amd64") && strcmp(arch, "all")) {
		fprintf(stderr, "kpkg: the package is for %s, not x86_64\n", arch);
		return 0;
	}
	return 1;
}

static int read_arch(const char *pkg, const char *raw, char *name, size_t nn, char *ver, size_t vn, char *desc, size_t dn)
{
	static const char *meta[] = { ".PKGINFO", ".INSTALL", ".MTREE", ".BUILDINFO", ".CHANGELOG", NULL };
	char p[BUF + 32], arch[32];
	int i;
	if (!untar(pkg, raw)) return 0;
	join(p, sizeof p, raw, ".PKGINFO");
	field(p, "pkgname = ", name, nn);
	field(p, "pkgver = ", ver, vn);
	field(p, "pkgdesc = ", desc, dn);
	field(p, "arch = ", arch, sizeof arch);
	if (join(p, sizeof p, raw, ".INSTALL") && exists(p)) notes_scripts = 1;
	for (i = 0; meta[i]; i++)
		if (join(p, sizeof p, raw, meta[i])) unlink(p);
	if (strcmp(arch, "x86_64") && strcmp(arch, "any")) {
		fprintf(stderr, "kpkg: the package is for %s, not x86_64\n", arch[0] ? arch : "an unknown architecture");
		return 0;
	}
	return 1;
}

int foreign_install(const char *path, int pretend, int yes, int force)
{
	static char cache[1 << 18];
	char base[BUF], pkg[BUF + 16], raw[BUF + 16], name[128] = "", ver[64] = "", desc[512] = "", sum[600], cat[128], old[64], ans[16];
	char *cp[] = { "cp", "--", (char *)path, pkg, NULL }, *sha[] = { "sha256sum", "--", pkg, NULL }, *ld[] = { "ldconfig", "-p", NULL };
	char **miss = NULL, *sl;
	const char *file;
	int nmiss = 0, i, r = 1;
	notes_units = notes_scripts = 0;
	if (!have("tar") || !have("sha256sum") || !have("readelf")) {
		fputs("kpkg: tar, sha256sum and readelf (binutils) are required\n", stderr);
		return 1;
	}
	if (!mkdirs(workdir) || snprintf(base, sizeof base, "%s/foreign-XXXXXX", workdir) >= (int)sizeof base || !mkdtemp(base)) {
		fprintf(stderr, "kpkg: cannot create a work directory in %s\n", workdir);
		return 1;
	}
	file = strrchr(path, '/');
	file = file ? file + 1 : path;
	if (snprintf(pkg, sizeof pkg, "%s/%s", base, strlen(file) > 4 && !strcmp(file + strlen(file) - 4, ".deb") ? "p.deb" : "p.tar") >= (int)sizeof pkg) goto out;
	join(raw, sizeof raw, base, "raw");
	join(foreign_image, sizeof foreign_image, base, "staged");
	if (!mkdirs(raw) || !mkdirs(foreign_image) || run(cp) != 0 || capture(sha, sum, sizeof sum) != 0) {
		fprintf(stderr, "kpkg: cannot read %s\n", path);
		goto out;
	}
	sum[strcspn(sum, " \n")] = 0;
	if (!(!strcmp(pkg + strlen(pkg) - 4, ".deb") ? read_deb(pkg, base, raw, name, sizeof name, ver, sizeof ver, desc, sizeof desc) : read_arch(pkg, raw, name, sizeof name, ver, sizeof ver, desc, sizeof desc))) {
		fprintf(stderr, "kpkg: cannot unpack %s\n", path);
		goto out;
	}
	clean_version(ver);
	if (!safe_id(name) && strchr(name, '+')) {
		for (sl = name; *sl; sl++)
			if (*sl == '+') *sl = 'p';
	}
	if (!safe_id(name) || strchr(name, '/') || name[0] == '.' || name[0] == '-' || !recipe_ver_ok(ver)) {
		fputs("kpkg: the package has an invalid name or version\n", stderr);
		goto out;
	}
	if (name_blocked(name)) {
		fprintf(stderr, "kpkg: %s is a protected system component and cannot be replaced by a package file\n", name);
		goto out;
	}
	if (db_find_installed(name, cat, sizeof cat, old, sizeof old) && strcmp(cat, "foreign")) {
		fprintf(stderr, "kpkg: %s is already installed as %s/%s, remove it first\n", name, cat, name);
		goto out;
	}
	if (!stage(raw, "", foreign_image)) goto out;
	cache[0] = 0;
	if (have("ldconfig")) capture(ld, cache, sizeof cache);
	if (!scan(foreign_image, foreign_image, cache, &miss, &nmiss)) {
		fputs("kpkg: cannot check the libraries of the package\n", stderr);
		goto out;
	}
	printf("kpkg: package  foreign/%s-%s\nkpkg: file     %s\nkpkg: sha256   %s\n", name, ver, path, sum);
	puts("kpkg: the signature of a local file is not checked, compare the SHA256 with the publisher's");
	if (notes_scripts) puts("kpkg: install scripts of the package will not be run");
	if (notes_units) puts("kpkg: service files were skipped, write your own OpenRC script in /etc/init.d");
	if (nmiss) {
		fputs("kpkg: cannot install, missing on this system:\n", stderr);
		for (i = 0; i < nmiss; i++) fprintf(stderr, "  %s\n", miss[i]);
		goto out;
	}
	if (pretend) {
		r = 0;
		goto out;
	}
	if (!yes) {
		if (!isatty(0)) {
			fputs("kpkg: confirmation is required and there is no terminal, pass -y to proceed\n", stderr);
			goto out;
		}
		fputs("\nInstall this package file? [y/N] ", stderr);
		if (!fgets(ans, sizeof ans, stdin) || (ans[0] != 'y' && ans[0] != 'Y')) goto out;
	}
	if (!power_ok()) goto out;
	recipe_init(&foreign_recipe);
	snprintf(foreign_recipe.category, sizeof foreign_recipe.category, "foreign");
	snprintf(foreign_recipe.name, sizeof foreign_recipe.name, "%s", name);
	snprintf(foreign_recipe.version, sizeof foreign_recipe.version, "%s", ver);
	snprintf(foreign_recipe.description, sizeof foreign_recipe.description, "%s", desc);
	opt_overwrite = 0;
	r = pkg_build_install("foreign", name, ver, 1, force);
	ownership_free();
out:
	list_free(miss, nmiss);
	rm_tree(base);
	return r;
}
