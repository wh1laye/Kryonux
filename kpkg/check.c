#include "kpkg.h"
static const char *const cats_ok[] = { "system", "fs", "network", "toolchain", "build", "tools", "libs", "boot", "init", "admin", NULL };
static int cat_ok(const char *c)
{
	int i;
	for (i = 0; cats_ok[i]; i++)
		if (!strcmp(cats_ok[i], c)) return 1;
	return 0;
}
static int skip(const char *n)
{
	return n[0] == '.' || !strcmp(n, "files") || !strcmp(n, "metadata") || !strcmp(n, "profiles");
}
static int check_deps(const char *root, const char *path, const struct recipe *r)
{
	char all[2048], buf[2048], *tok, *save = NULL, probe[BUF + 512];
	int bad = 0;
	snprintf(all, sizeof all, "%s %s", r->depend, r->rdepend);
	snprintf(buf, sizeof buf, "%s", all);
	for (tok = strtok_r(buf, " \t\n", &save); tok; tok = strtok_r(NULL, " \t\n", &save)) {
		if (!strchr(tok, '/')) {
			fprintf(stderr, "kpkg: %s: dependency %s must be category/name\n", path, tok);
			bad++;
			continue;
		}
		if (!strncmp(tok, "virtual/", 8)) continue;
		snprintf(probe, sizeof probe, "%s/%s", root, tok);
		if (!is_dir(probe)) {
			fprintf(stderr, "kpkg: %s: dependency %s has no recipe in this tree\n", path, tok);
			bad++;
		}
	}
	return bad;
}
static int check_pkg(const char *root, const char *cat, const char *name, const char *vdir)
{
	char path[BUF + 512], want[512];
	struct recipe r;
	int bad = 0, n;
	if (snprintf(path, sizeof path, "%s/%s/%s/%s/%s.kpkg", root, cat, name, vdir, vdir) >= (int)sizeof path) return 1;
	if (!exists(path)) {
		fprintf(stderr, "kpkg: %s/%s/%s: expected %s.kpkg inside\n", cat, name, vdir, vdir);
		return 1;
	}
	n = recipe_lint(path);
	if (n) return n;
	recipe_init(&r);
	if (!recipe_load(path, &r)) return 1;
	snprintf(want, sizeof want, "%s-%s", r.name, r.version);
	if (strcmp(r.name, name)) {
		fprintf(stderr, "kpkg: %s: PACKAGE is %s, the directory is %s\n", path, r.name, name);
		bad++;
	}
	if (strcmp(want, vdir)) {
		fprintf(stderr, "kpkg: %s: directory is %s, expected %s\n", path, vdir, want);
		bad++;
	}
	bad += check_deps(root, path, &r);
	recipe_free(&r);
	return bad;
}
int cmd_check(int argc, char **argv)
{
	const char *root = argc > 0 ? argv[0] : repo;
	struct dirent **cl = NULL, **nl = NULL, **vl = NULL;
	char p[BUF + 256], q[BUF + 512];
	int nc, nn, nv, i, j, k, bad = 0, pkgs = 0;
	if (argc > 1) {
		fputs("kpkg: usage: kpkg check [tree]\n", stderr);
		return 1;
	}
	nc = scandir(root, &cl, NULL, alphasort);
	if (nc < 0) {
		fprintf(stderr, "kpkg: cannot read %s\n", root);
		return 1;
	}
	for (i = 0; i < nc; i++) {
		if (skip(cl[i]->d_name)) { free(cl[i]); continue; }
		snprintf(p, sizeof p, "%s/%s", root, cl[i]->d_name);
		if (!is_dir(p)) { free(cl[i]); continue; }
		if (!cat_ok(cl[i]->d_name)) {
			fprintf(stderr, "kpkg: unknown category %s\n", cl[i]->d_name);
			bad++;
			free(cl[i]);
			continue;
		}
		nn = scandir(p, &nl, NULL, alphasort);
		for (j = 0; j < nn; j++) {
			if (nl[j]->d_name[0] != '.') {
				snprintf(q, sizeof q, "%s/%s", p, nl[j]->d_name);
				nv = scandir(q, &vl, NULL, alphasort);
				for (k = 0; k < nv; k++) {
					if (vl[k]->d_name[0] != '.') {
						pkgs++;
						bad += check_pkg(root, cl[i]->d_name, nl[j]->d_name, vl[k]->d_name);
					}
					free(vl[k]);
				}
				if (nv >= 0) free(vl);
			}
			free(nl[j]);
		}
		if (nn >= 0) free(nl);
		free(cl[i]);
	}
	free(cl);
	printf("kpkg: %d recipes checked, %d problems\n", pkgs, bad);
	return bad ? 1 : 0;
}
int boot_kind(const char *cat, const char *name)
{
	if (strstr(name, "kernel") || !strncmp(name, "kryonk", 6)) return 1;
	if (!strcmp(cat, "boot") || !strcmp(name, "limine") || strstr(name, "grub") || strstr(name, "efibootmgr")) return 2;
	return 0;
}
static int nonempty(const char *p)
{
	struct stat st;
	return stat(p, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0;
}
int boot_kernel_ok(const char *root, int verbose)
{
	static const char *const pre[] = { "vmlinuz", "kryonk", "Image", "bzImage", NULL };
	char dir[BUF + 16], p[BUF + 320];
	struct dirent *e;
	DIR *d;
	int i, ok = 0, empty = 0;
	snprintf(dir, sizeof dir, "%s/boot", root);
	d = opendir(dir);
	while (d && (e = readdir(d)) && !ok) {
		for (i = 0; pre[i]; i++) {
			if (strncmp(e->d_name, pre[i], strlen(pre[i]))) continue;
			snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
			if (nonempty(p)) ok = 1;
			else empty = 1;
			break;
		}
	}
	if (d) closedir(d);
	if (!ok && verbose) fprintf(stderr, "kpkg: no %skernel image in %s/boot\n", empty ? "non-empty " : "", root);
	return ok;
}
int boot_conf_ok(const char *root, int verbose)
{
	static const char *const cf[] = { "boot/limine.conf", "boot/limine/limine.conf", "boot/limine.cfg", "boot/limine/limine.cfg", "boot/efi/limine.conf", "boot/efi/EFI/BOOT/limine.conf", "efi/limine.conf", "limine.conf", NULL };
	char p[BUF + 64];
	int i;
	for (i = 0; cf[i]; i++) {
		snprintf(p, sizeof p, "%s/%s", root, cf[i]);
		if (nonempty(p)) return 1;
	}
	if (verbose) fprintf(stderr, "kpkg: the Limine config is missing or empty (looked in /boot and the ESP)\n");
	return 0;
}
static int perms_walk(const char *root, const char *rel, uid_t owner, int strict, int depth)
{
	char full[BUF + 256], sub[BUF];
	struct dirent *e;
	struct stat st;
	DIR *d;
	int bad = 0;
	if (depth > 64) return 1;
	snprintf(full, sizeof full, "%s/%s", root, rel);
	if (lstat(full, &st) != 0) return 1;
	if (strict && st.st_uid != owner && st.st_uid != 0) {
		fprintf(stderr, "kpkg: image: /%s has an unexpected owner (uid %lu)\n", rel, (unsigned long)st.st_uid);
		bad++;
	}
	if (S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode)) {
		fprintf(stderr, "kpkg: image: /%s is a device node\n", rel);
		bad++;
	}
	if (!S_ISLNK(st.st_mode) && (st.st_mode & S_IWOTH) && !(S_ISDIR(st.st_mode) && (st.st_mode & S_ISVTX))) {
		fprintf(stderr, "kpkg: image: /%s is world-writable\n", rel);
		bad++;
	}
	if (S_ISREG(st.st_mode) && (st.st_mode & (S_ISUID | S_ISGID)))
		fprintf(stderr, "kpkg: warning: image: /%s has the setuid or setgid bit\n", rel);
	if (!S_ISDIR(st.st_mode)) return bad;
	d = opendir(full);
	if (!d) return bad + 1;
	while ((e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if (snprintf(sub, sizeof sub, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name) >= (int)sizeof sub) { bad++; continue; }
		bad += perms_walk(root, sub, owner, strict, depth + 1);
	}
	closedir(d);
	return bad;
}
int image_perms_ok(const char *root, uid_t owner, int strict_owner)
{
	int bad = perms_walk(root, "", owner, strict_owner, 0);
	if (bad) fprintf(stderr, "kpkg: the staged image failed the permission and owner check (%d problem(s))\n", bad);
	return bad == 0;
}
static void drow(const char *name, const char *val)
{
	printf("  %-32s %s\n", name, val);
}
static int rel_ok(const char *s)
{
	return *s && *s != '/' && !strstr(s, "..");
}
int doctor_deep(int fix)
{
	struct db_pkg *all;
	struct jr j;
	char path[BUF + 64], full[BUF + 320], msg[160], **files;
	int bad = 0, n, i, k, nf, miss, total = 0, jrc, kern = 0, lim = 0, sn_t, sn_b;
	struct stat st;
	if (fix) {
		if (!mkdirs(INSTALLED) || !mkdirs(JOURNALDIR) || !mkdirs(BACKUPDIR)) {
			fputs("kpkg: cannot create the database and journal directories\n", stderr);
			bad++;
		}
	}
	k = db_verify_integrity();
	drow("package database", k ? "PROBLEMS" : "ok");
	if (k) bad++;
	jrc = jr_read(&j);
	if (jrc == 0) {
		drow("txn.journal", "none");
	} else {
		if (jrc > 0) snprintf(msg, sizeof msg, "PENDING (%.40s/%.40s, state %.16s)", j.cat, j.name, j.state);
		else snprintf(msg, sizeof msg, "UNREADABLE");
		drow("txn.journal", msg);
		if (fix && jrc > 0 && txn_recover() == 0 && jr_read(&j) == 0) {
			drow("txn.journal recovery", "done");
		} else {
			fprintf(stderr, "kpkg: unfinished transaction in %s, run kpkg doctor --fix as root%s\n", JOURNAL, jrc < 0 ? " (the journal is unreadable, inspect it by hand)" : "");
			bad++;
		}
	}
	if (fix && jr_read(&j) == 0) db_stale_scan(1);
	n = db_all(&all);
	for (i = 0; i < n; i++) {
		int bk = boot_kind(all[i].category, all[i].name);
		if (bk == 1) kern = 1;
		if (!strcmp(all[i].name, "limine")) lim = 1;
		snprintf(path, sizeof path, "%s/%s/%s/%s/files", INSTALLED, all[i].category, all[i].name, all[i].version);
		files = db_read_list(path, &nf);
		miss = 0;
		for (k = 0; k < nf; k++) {
			if (!rel_ok(files[k]) || !strncmp(files[k], "etc/", 4)) continue;
			snprintf(full, sizeof full, "/%s", files[k]);
			total++;
			if (lstat(full, &st) != 0 && errno == ENOENT) {
				if (miss < 3) fprintf(stderr, "kpkg: %s/%s-%s: missing %s\n", all[i].category, all[i].name, all[i].version, full);
				miss++;
			}
		}
		list_free(files, nf);
		if (miss) {
			fprintf(stderr, "kpkg: %s/%s-%s: %d listed file(s) are missing, reinstall with: kpkg install --force %s/%s\n", all[i].category, all[i].name, all[i].version, miss, all[i].category, all[i].name);
			bad++;
		}
	}
	free(all);
	snprintf(msg, sizeof msg, "%d packages, %d files checked", n, total);
	drow("files on disk", msg);
	if (kern) {
		drow("kernel image", boot_kernel_ok("", 1) ? "ok" : "MISSING");
		if (!boot_kernel_ok("", 0)) bad++;
	} else {
		drow("kernel image", "skipped (no kernel package installed)");
	}
	if (lim) {
		drow("Limine config", boot_conf_ok("", 1) ? "ok" : "MISSING");
		if (!boot_conf_ok("", 0)) bad++;
	} else {
		drow("Limine config", "skipped (limine is not installed)");
	}
	if (!root_btrfs(path, sizeof path)) {
		drow("btrfs snapshots", "skipped (root is not btrfs)");
	} else if (geteuid() != 0) {
		drow("btrfs snapshots", "skipped (needs root)");
	} else if (sn_check(&sn_t, &sn_b) != 0) {
		drow("btrfs snapshots", "UNAVAILABLE");
		bad++;
	} else if (sn_b) {
		snprintf(msg, sizeof msg, "%d of %d are not valid subvolumes", sn_b, sn_t);
		drow("btrfs snapshots", msg);
		bad++;
	} else if (!sn_t) {
		drow("btrfs snapshots", "none yet (create one with: kpkg snapshot)");
	} else {
		snprintf(msg, sizeof msg, "%d ok", sn_t);
		drow("btrfs snapshots", msg);
	}
	return bad;
}
