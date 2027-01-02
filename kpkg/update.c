#include "kpkg.h"
int safe_id(const char *s)
{
	if (!*s) return 0;
	for (; *s; s++)
		if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '.' || *s == '_' || *s == '-' || *s == '/')) return 0;
	return 1;
}
int ver_ok(const char *s)
{
	return *s >= '0' && *s <= '9' && strspn(s, "0123456789.") == strlen(s) && s[strlen(s) - 1] != '.';
}
int remote_ver(const char *dir, char *out, size_t n)
{
	char p[BUF], line[BUF], *s, *e;
	FILE *f;
	int ok = 0;
	snprintf(p, sizeof p, "%s/kpkg.c", dir);
	f = fopen(p, "r");
	if (!f) return 0;
	while (fgets(line, sizeof line, f)) {
		if (strncmp(line, "#define VERSION \"", 17)) continue;
		s = line + 17;
		e = strchr(s, '"');
		if (e && e > s && (size_t)(e - s) < n) {
			*e = 0;
			if (ver_ok(s)) {
				memcpy(out, s, strlen(s) + 1);
				ok = 1;
			}
		}
		break;
	}
	fclose(f);
	return ok;
}
int verify_sig(const char *file, const char *sig)
{
	return verify_sig_with(PUBKEY, file, sig);
}
int verify_sig_with(const char *key, const char *file, const char *sig)
{
	char *a[10];
	if (!have("minisign")) {
		fputs("kpkg: minisign is required for signature verification\n", stderr);
		return 0;
	}
	if (access(key, R_OK) != 0) {
		fprintf(stderr, "kpkg: public key not found: %s\n", key);
		return 0;
	}
	a[0] = "minisign"; a[1] = "-V"; a[2] = "-q"; a[3] = "-p"; a[4] = (char *)key;
	a[5] = "-x"; a[6] = (char *)sig; a[7] = "-m"; a[8] = (char *)file; a[9] = NULL;
	return run(a) == 0;
}
static int same_bytes(const char *a, const char *b)
{
	FILE *x = fopen(a, "r"), *y = fopen(b, "r");
	int p = 0, q = 0, same = 0;
	if (x && y) {
		do {
			p = getc(x);
			q = getc(y);
		} while (p == q && p != EOF);
		same = p == q;
	}
	if (x) fclose(x);
	if (y) fclose(y);
	return same;
}
static int update_kryntal(const char *tmp, const char *tgz, int force)
{
	static const char *const prefixes[] = { "/usr", "/usr/local" };
	const char *prefix = NULL;
	char dir[BUF], bin[BUF + 16], cur[BUF], pre[BUF], *a[10];
	int i;
	for (i = 0; i < 2 && !prefix; i++) {
		snprintf(cur, sizeof cur, "%s/bin/kryntal", prefixes[i]);
		if (access(cur, X_OK) == 0) prefix = prefixes[i];
	}
	if (!prefix) return 0;
	snprintf(dir, sizeof dir, "%s/kryntal", tmp);
	if (mkdir(dir, 0700) != 0) return 1;
	a[0] = "tar"; a[1] = "xzf"; a[2] = (char *)tgz; a[3] = "--strip-components=2"; a[4] = "--no-same-owner";
	a[5] = "-C"; a[6] = dir; a[7] = "--wildcards"; a[8] = "*/kryntal/*"; a[9] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: the archive has no kryntal sources\n", stderr);
		return 1;
	}
	snprintf(pre, sizeof pre, "PREFIX=%s", prefix);
	a[0] = "make"; a[1] = "-C"; a[2] = dir; a[3] = pre; a[4] = "kryntal"; a[5] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: the new kryntal failed to build, keeping the current one\n", stderr);
		return 1;
	}
	snprintf(bin, sizeof bin, "%s/kryntal", dir);
	if (!force && same_bytes(bin, cur)) {
		puts("kpkg: kryntal is up to date");
		return 0;
	}
	a[0] = bin; a[1] = "-c"; a[2] = "true"; a[3] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: the new kryntal failed to run, keeping the current one\n", stderr);
		return 1;
	}
	a[0] = "make"; a[1] = "-C"; a[2] = dir; a[3] = pre; a[4] = "install"; a[5] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: cannot install kryntal\n", stderr);
		return 1;
	}
	puts("kpkg: kryntal updated from source, it applies to new shells");
	return 0;
}
int cmd_update(int argc, char **argv)
{
	char tmp[] = "/var/tmp/kpkg-upd.XXXXXX";
	char url[BUF], tgz[BUF], me[BUF], neu[BUF + 8], bak[BUF + 8], rv[32], bin[BUF], sigf[BUF], surl[BUF + 16];
	const char *repo_id = getenv("KPKG_REPO"), *br = getenv("KPKG_BRANCH");
	char *a[12];
	ssize_t l;
	int force = 0, i, r = 1, newer;
	static const char *need[] = { "curl", "tar", "make", "gcc" };
	for (i = 0; i < argc; i++) {
		if (!strcmp(argv[i], "--force") || !strcmp(argv[i], "-f")) force = 1;
		else {
			fputs("kpkg: usage: kpkg update [--force]\n", stderr);
			return 1;
		}
	}
	if (!repo_id || !*repo_id) repo_id = UPD_REPO;
	if (!br || !*br) br = UPD_BRANCH;
	if (!safe_id(repo_id) || !safe_id(br) || strstr(repo_id, "..") || strstr(br, "..")) {
		fputs("kpkg: bad repository or branch name\n", stderr);
		return 1;
	}
	if (!need_root()) return 1;
	for (i = 0; i < 4; i++) {
		if (!have(need[i])) {
			fprintf(stderr, "kpkg: update needs %s\n", need[i]);
			return 1;
		}
	}
	l = readlink("/proc/self/exe", me, sizeof me - 8);
	if (l <= 0 || me[0] != '/') {
		fputs("kpkg: cannot locate the running binary\n", stderr);
		return 1;
	}
	me[l] = 0;
	if (!mkdtemp(tmp)) {
		perror("kpkg: mkdtemp");
		return 1;
	}
	snprintf(tgz, sizeof tgz, "%s/src.tar.gz", tmp);
	snprintf(url, sizeof url, "https://github.com/%s/releases/download/%s/%s", repo_id, UPD_TAG, UPD_ASSET);
	snprintf(surl, sizeof surl, "%s.minisig", url);
	snprintf(sigf, sizeof sigf, "%s/src.tar.gz.minisig", tmp);
	printf("kpkg: checking %s (%s)\n", repo_id, UPD_TAG);
	if (fetch(url, tgz) != 0) {
		fputs("kpkg: cannot download the update\n", stderr);
		goto out;
	}
	if (fetch(surl, sigf) != 0) {
		fputs("kpkg: cannot download the signature\n", stderr);
		goto out;
	}
	if (!verify_sig(tgz, sigf)) {
		fputs("kpkg: signature mismatch, update aborted\n", stderr);
		goto out;
	}
	puts("kpkg: minisign signature verified");
	a[0] = "tar"; a[1] = "xzf"; a[2] = tgz; a[3] = "--strip-components=2"; a[4] = "--no-same-owner";
	a[5] = "-C"; a[6] = tmp; a[7] = "--wildcards"; a[8] = "*/kpkg/*"; a[9] = NULL;
	if (run(a) != 0 || !remote_ver(tmp, rv, sizeof rv)) {
		fputs("kpkg: the archive has no valid kpkg directory\n", stderr);
		goto out;
	}
	newer = vercmp(rv, cp_version) > 0;
	if (vercmp(rv, cp_version) < 0 && !force) {
		printf("kpkg: repository version %s is older than installed %s, skipped (--force overrides)\n", rv, cp_version);
		goto conf;
	}
	a[0] = "make"; a[1] = "-C"; a[2] = tmp; a[3] = "kpkg"; a[4] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: the new version failed to build, keeping the current one\n", stderr);
		goto out;
	}
	snprintf(bin, sizeof bin, "%s/kpkg", tmp);
	if (!newer && !force && same_bytes(bin, me)) {
		printf("kpkg: already at the latest version (%s)\n", cp_version);
	} else {
		printf("kpkg: updating %s -> %s\n", cp_version, rv);
		a[0] = bin; a[1] = "version"; a[2] = NULL;
		if (run(a) != 0) {
			fputs("kpkg: the new version failed to run, keeping the current one\n", stderr);
			goto out;
		}
		snprintf(neu, sizeof neu, "%s.new", me);
		snprintf(bak, sizeof bak, "%s.bak", me);
		a[0] = "install"; a[1] = "-m755"; a[2] = bin; a[3] = neu; a[4] = NULL;
		if (run(a) != 0) {
			fprintf(stderr, "kpkg: cannot write %s\n", neu);
			goto out;
		}
		a[0] = "cp"; a[1] = "-p"; a[2] = me; a[3] = bak; a[4] = NULL;
		if (run(a) != 0) {
			fprintf(stderr, "kpkg: cannot save a backup at %s, update aborted\n", bak);
			unlink(neu);
			goto out;
		}
		if (rename(neu, me) != 0) {
			perror("kpkg: rename");
			unlink(neu);
			goto out;
		}
		printf("kpkg: updated to %s, previous binary kept at %s\n", rv, bak);
	}
conf:
	a[0] = "make"; a[1] = "-C"; a[2] = tmp; a[3] = "conf"; a[4] = NULL;
	if (run(a) != 0) fputs("kpkg: configuration files were not refreshed\n", stderr);
	r = update_kryntal(tmp, tgz, force);
	puts("kpkg: run kpkg sync to refresh the recipe tree");
out:
	a[0] = "rm"; a[1] = "-rf"; a[2] = tmp; a[3] = NULL;
	run(a);
	return r;
}
int cmd_self_rollback(int argc, char **argv)
{
	char me[BUF], bak[BUF + 8], tmp[BUF + 8], old[BUF + 8], *a[6];
	struct stat st;
	ssize_t l;
	(void)argv;
	if (argc) {
		fputs("kpkg: usage: kpkg self-rollback\n", stderr);
		return 1;
	}
	if (!need_root()) return 1;
	l = readlink("/proc/self/exe", me, sizeof me - 8);
	if (l <= 0 || me[0] != '/') {
		fputs("kpkg: cannot locate the running binary\n", stderr);
		return 1;
	}
	me[l] = 0;
	snprintf(bak, sizeof bak, "%s.bak", me);
	snprintf(tmp, sizeof tmp, "%s.rb", me);
	snprintf(old, sizeof old, "%s.failed", me);
	if (stat(bak, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || !(st.st_mode & S_IXUSR)) {
		fprintf(stderr, "kpkg: no usable backup at %s, nothing to roll back to\n", bak);
		return 1;
	}
	a[0] = bak; a[1] = "version"; a[2] = NULL;
	if (run(a) != 0) {
		fprintf(stderr, "kpkg: the backup %s does not run, rollback aborted\n", bak);
		return 1;
	}
	a[0] = "install"; a[1] = "-m755"; a[2] = bak; a[3] = tmp; a[4] = NULL;
	if (run(a) != 0) {
		fprintf(stderr, "kpkg: cannot write %s\n", tmp);
		return 1;
	}
	if (unlink(old) != 0 && errno != ENOENT) {
		fprintf(stderr, "kpkg: cannot replace %s\n", old);
		unlink(tmp);
		return 1;
	}
	if (link(me, old) != 0) {
		perror("kpkg: cannot keep the current binary");
		unlink(tmp);
		return 1;
	}
	if (rename(tmp, me) != 0) {
		perror("kpkg: rename");
		unlink(tmp);
		unlink(old);
		return 1;
	}
	a[0] = me; a[1] = "version"; a[2] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: the restored binary failed to run, putting the previous one back\n", stderr);
		if (rename(old, me) != 0) perror("kpkg: rename");
		return 1;
	}
	printf("kpkg: rolled back to the previous binary, the replaced one is kept at %s\n", old);
	return 0;
}
