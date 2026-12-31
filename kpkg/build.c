#include "kpkg.h"
#include <pwd.h>
#include <sys/prctl.h>
#include <grp.h>
#include <sched.h>
#include <sys/mount.h>
#include <sys/statvfs.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <ftw.h>
#include <sys/xattr.h>
#include <net/if.h>
struct build_ctx {
	struct recipe r;
	char base[BUF]; char srcdir[BUF]; char image[BUF]; char log[BUF];
	char distfiles[16][256];
	int ndist; int jobcount;
};
struct owned { char *path; char owner[260]; };
static struct owned *owned_idx;
static int nowned;
static int owned_built;
static const char *configure_default =
	"if [ -x ./configure ]; then ./configure --prefix=/usr ${BUILD_FLAGS}; "
	"elif [ -f CMakeLists.txt ]; then cmake -B build -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release ${BUILD_FLAGS}; "
	"elif [ -f meson.build ]; then meson setup build --prefix=/usr --buildtype=release ${BUILD_FLAGS}; fi";
static const char *compile_default =
	"if [ -f build/CMakeCache.txt ]; then cmake --build build --parallel \"${JOBS}\"; "
	"elif [ -f build/build.ninja ]; then ninja -C build -j \"${JOBS}\"; "
	"elif [ -f build/Makefile ]; then make -C build; "
	"elif [ -f Makefile ] || [ -f makefile ] || [ -f GNUmakefile ]; then make; fi";
static const char *install_default =
	"if [ -f build/CMakeCache.txt ]; then DESTDIR=\"${D}\" cmake --install build; "
	"elif [ -f build/build.ninja ]; then DESTDIR=\"${D}\" ninja -C build install; "
	"elif [ -f build/Makefile ]; then make -C build DESTDIR=\"${D}\" install; "
	"elif [ -f Makefile ] || [ -f makefile ] || [ -f GNUmakefile ]; then make DESTDIR=\"${D}\" install; "
	"else echo \"no src_install phase and no recognized build system\" >&2; exit 1; fi";
static int owned_cmp(const void *a, const void *b)
{
	return strcmp(((const struct owned *)a)->path, ((const struct owned *)b)->path);
}
static void ownership_build(void)
{
	struct db_pkg *all;
	int n, i, j, nf;
	char path[BUF], **files;
	if (owned_built) return;
	owned_built = 1;
	n = db_all(&all);
	for (i = 0; i < n; i++) {
		snprintf(path, sizeof path, "%s/%s/%s/%s/files", INSTALLED, all[i].category, all[i].name, all[i].version);
		files = db_read_list(path, &nf);
		for (j = 0; j < nf; j++) {
			owned_idx = xrealloc(owned_idx, ((size_t)nowned + 1) * sizeof *owned_idx);
			owned_idx[nowned].path = files[j];
			snprintf(owned_idx[nowned].owner, sizeof owned_idx[nowned].owner, "%s/%s", all[i].category, all[i].name);
			nowned++;
		}
		free(files);
	}
	free(all);
	if (nowned > 0) qsort(owned_idx, (size_t)nowned, sizeof *owned_idx, owned_cmp);
}
void ownership_free(void)
{
	int i;
	for (i = 0; i < nowned; i++) free(owned_idx[i].path);
	free(owned_idx);
	owned_idx = NULL;
	nowned = 0;
	owned_built = 0;
}
static const char *find_owner(const char *path)
{
	struct owned key;
	struct owned *hit;
	if (!owned_idx || nowned <= 0) return NULL;
	key.path = (char *)path;
	hit = bsearch(&key, owned_idx, (size_t)nowned, sizeof *owned_idx, owned_cmp);
	return hit ? hit->owner : NULL;
}
const char *pkg_owner_of(const char *relpath)
{
	ownership_build();
	return find_owner(relpath);
}
static void url_basename(const char *url, char *out, size_t n)
{
	char buf[1024], *q, *slash;
	snprintf(buf, sizeof buf, "%s", url);
	q = strpbrk(buf, "?#");
	if (q) *q = 0;
	slash = strrchr(buf, '/');
	snprintf(out, n, "%.*s", (int)(n - 1), slash ? slash + 1 : buf);
}
static int distfile_name_ok(const char *s)
{
	if (!*s || *s == '.' || strchr(s, '/') || strstr(s, "..")) return 0;
	for (; *s; s++)
		if (!(isalnum((unsigned char)*s) || *s == '.' || *s == '_' || *s == '+' || *s == '-')) return 0;
	return 1;
}
static int checksum_check(const struct build_ctx *c, int idx, const char *filename, const char *full)
{
	char list[1024], got[BUF], *tok, *save = NULL, *a[3];
	int i = 0;
	snprintf(list, sizeof list, "%s", c->r.sha256);
	for (tok = strtok_r(list, " \t\n", &save); tok && i < idx; tok = strtok_r(NULL, " \t\n", &save)) i++;
	if (!tok) {
		fprintf(stderr, "kpkg: no SHA256 for %s, a source without a checksum is never built\n", filename);
		return 0;
	}
	if (strspn(tok, "0123456789abcdefABCDEF") != 64 || strlen(tok) != 64) {
		fprintf(stderr, "kpkg: malformed SHA256 for %s\n", filename);
		return 0;
	}
	a[0] = "sha256sum"; a[1] = (char *)full; a[2] = NULL;
	got[0] = 0;
	if (capture(a, got, sizeof got) != 0 || strncasecmp(got, tok, 64)) {
		fprintf(stderr, "kpkg: SHA256 mismatch for %s\nkpkg:   expected %.64s\nkpkg:   actual   %.64s\n", filename, tok, got[0] ? got : "(sha256sum failed)");
		return 0;
	}
	return 1;
}
static int fetch_one(struct build_ctx *c, const char *url, const char *filename)
{
	char out[BUF], part[BUF + 8];
	struct stat st;
	char *a[5];
	int tries = 0;
	if (!distfile_name_ok(filename)) {
		fprintf(stderr, "kpkg: unsafe distfile name: %s\n", filename);
		return 0;
	}
	if (c->ndist >= 16) {
		fputs("kpkg: too many source files in one recipe\n", stderr);
		return 0;
	}
	snprintf(out, sizeof out, "%s/%s", distdir, filename);
	snprintf(part, sizeof part, "%s.part", out);
again:
	if (stat(out, &st) == 0 && st.st_size > 0) {
		printf("kpkg: using cached %s (SHA256 is verified before use)\n", filename);
	} else {
		printf("kpkg: downloading %s\n", url);
		fflush(stdout);
		unlink(part);
		if (url[0] == '/') {
			a[0] = "cp"; a[1] = (char *)url; a[2] = part; a[3] = NULL;
			if (run(a) != 0) {
				fprintf(stderr, "kpkg: cannot copy local source %s\n", url);
				unlink(part);
				return 0;
			}
		} else if (fetch(url, part) != 0) {
			fprintf(stderr, "kpkg: download failed: %s\n", url);
			unlink(part);
			return 0;
		}
		if (rename(part, out) != 0) {
			perror("kpkg: rename");
			unlink(part);
			return 0;
		}
	}
	if (!checksum_check(c, c->ndist, filename, out)) {
		unlink(out);
		if (++tries < 2) {
			fputs("kpkg: checksum verification failed, downloading the file again\n", stderr);
			goto again;
		}
		fputs("kpkg: checksum verification failed, the file was removed\n", stderr);
		return 0;
	}
	snprintf(c->distfiles[c->ndist++], sizeof c->distfiles[0], "%s", filename);
	return 1;
}
static int fetch_distfiles(struct build_ctx *c)
{
	char buf[2048], *tok, *save = NULL, pending[1024] = "", name[256];
	int ok = 1;
	if (!mkdirs(distdir)) {
		fprintf(stderr, "kpkg: cannot create %s\n", distdir);
		return 0;
	}
	snprintf(buf, sizeof buf, "%s", c->r.src_uri);
	for (tok = strtok_r(buf, " \t\n", &save); tok && ok; tok = strtok_r(NULL, " \t\n", &save)) {
		if (!strcmp(tok, "->")) {
			tok = strtok_r(NULL, " \t\n", &save);
			if (!tok || !pending[0]) {
				fputs("kpkg: malformed SRC_URI arrow rename\n", stderr);
				return 0;
			}
			ok = fetch_one(c, pending, tok);
			pending[0] = 0;
			continue;
		}
		if (pending[0]) {
			url_basename(pending, name, sizeof name);
			ok = fetch_one(c, pending, name);
		}
		snprintf(pending, sizeof pending, "%s", tok);
	}
	if (ok && pending[0]) {
		url_basename(pending, name, sizeof name);
		ok = fetch_one(c, pending, name);
	}
	return ok;
}
static int extract_sources(struct build_ctx *c)
{
	char full[BUF], srcbase[BUF], probe[BUF + 256];
	char *a[8];
	int i, n, real = 0, last = -1;
	struct dirent **nl = NULL;
	size_t l;
	if (snprintf(srcbase, sizeof srcbase, "%s/src", c->base) >= (int)sizeof srcbase) return 0;
	for (i = 0; i < c->ndist; i++) {
		snprintf(full, sizeof full, "%s/%s", distdir, c->distfiles[i]);
		if (!checksum_check(c, i, c->distfiles[i], full)) {
			fprintf(stderr, "kpkg: %s changed after it was verified, nothing was extracted\n", c->distfiles[i]);
			return 0;
		}
		l = strlen(c->distfiles[i]);
		if (l > 4 && !strcmp(c->distfiles[i] + l - 4, ".deb")) {
			a[0] = "ar"; a[1] = "x"; a[2] = full; a[3] = "--output"; a[4] = srcbase; a[5] = NULL;
		} else if (l > 4 && !strcmp(c->distfiles[i] + l - 4, ".zip")) {
			a[0] = "unzip"; a[1] = "-q"; a[2] = "-o"; a[3] = full; a[4] = "-d"; a[5] = srcbase; a[6] = NULL;
		} else {
			a[0] = "tar"; a[1] = "-xf"; a[2] = full; a[3] = "-C"; a[4] = srcbase; a[5] = "--no-same-owner"; a[6] = NULL;
		}
		if (run(a) != 0) {
			fprintf(stderr, "kpkg: cannot extract %s\n", full);
			return 0;
		}
	}
	snprintf(c->srcdir, sizeof c->srcdir, "%s", srcbase);
	n = scandir(srcbase, &nl, NULL, alphasort);
	if (n < 0) return 0;
	for (i = 0; i < n; i++) {
		const char *d = nl[i]->d_name;
		if (d[0] == '.' && (!d[1] || (d[1] == '.' && !d[2]))) continue;
		real++;
		last = i;
	}
	if (real == 1 && snprintf(probe, sizeof probe, "%s/%s", srcbase, nl[last]->d_name) < (int)sizeof probe && is_dir(probe)
	    && strlen(probe) < sizeof c->srcdir)
		memcpy(c->srcdir, probe, strlen(probe) + 1);
	for (i = 0; i < n; i++) free(nl[i]);
	free(nl);
	return 1;
}
static int bu_on;
static uid_t bu_uid;
static gid_t bu_gid;
static char bu_name[64];
static int setup_build_user(void)
{
	const char *n = getenv("KPKG_BUILD_USER");
	const char *ar = getenv("KPKG_ALLOW_ROOT_BUILD");
	struct passwd *pw;
	int allow = cfg_allow_root_build || (ar && !strcmp(ar, "1"));
	bu_on = 0;
	if (geteuid() != 0) return 1;
	if (!n || !n[0]) n = cfg_build_user;
	pw = n[0] ? getpwnam(n) : NULL;
	if (!n[0] || !strcmp(n, "root") || (pw && pw->pw_uid == 0)) {
		fputs("kpkg: warning: the build phases run as root\n", stderr);
		return 1;
	}
	if (!pw) {
		if (allow) {
			fprintf(stderr, "kpkg: warning: build user %s does not exist, building as root (chroot bootstrap fallback)\n", n);
			return 1;
		}
		fprintf(stderr, "kpkg: build user %s does not exist\n", n);
		fputs("kpkg: create it: useradd -r -M -d /var/tmp/kpkg-build -s /usr/sbin/nologin -U kpkg-build\n", stderr);
		fputs("kpkg: or, for the stage 3 chroot only, pass --allow-root-build or set allow_root_build=yes\n", stderr);
		return 0;
	}
	bu_uid = pw->pw_uid;
	bu_gid = pw->pw_gid;
	snprintf(bu_name, sizeof bu_name, "%s", n);
	bu_on = 1;
	return 1;
}
static int hand_over(const struct build_ctx *c)
{
	char own[48], *a[5];
	if (!bu_on) return 1;
	snprintf(own, sizeof own, "%u:%u", (unsigned)bu_uid, (unsigned)bu_gid);
	a[0] = "chown"; a[1] = "-hR"; a[2] = own; a[3] = (char *)c->base; a[4] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: cannot hand the build directory to the build user\n", stderr);
		return 0;
	}
	if (chown(c->image, 0, 0) != 0 || chmod(c->image, 0755) != 0) {
		fputs("kpkg: cannot secure the staged image directory\n", stderr);
		return 0;
	}
	printf("kpkg: prepare, configure and compile run as user %s\n", bu_name);
	fflush(stdout);
	return 1;
}
static int install_unpriv;
static void loopback_up(void)
{
	struct ifreq ifr;
	int s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s < 0) return;
	memset(&ifr, 0, sizeof ifr);
	snprintf(ifr.ifr_name, sizeof ifr.ifr_name, "lo");
	if (ioctl(s, SIOCGIFFLAGS, &ifr) == 0) {
		ifr.ifr_flags = (short)(ifr.ifr_flags | IFF_UP);
		ioctl(s, SIOCSIFFLAGS, &ifr);
	}
	close(s);
}
static void sandbox_fail(const char *kind, const char *why)
{
	if (cfg_strict_sandbox) {
		fprintf(stderr, "kpkg: error: %s sandbox unavailable (%s), refusing to build without isolation; set strict_sandbox=no or pass --no-strict-sandbox to continue with weaker isolation\n", kind, why);
		_exit(126);
	}
	fprintf(stderr, "kpkg: warning: %s sandbox unavailable (%s), the build runs with weaker isolation\n", kind, why);
}
struct mnt { char path[PATH_MAX]; unsigned long flags; int special; };
static void mnt_unescape(char *s)
{
	char *w = s;
	while (*s) {
		if (s[0] == '\\' && s[1] >= '0' && s[1] <= '3' && s[2] >= '0' && s[2] <= '7' && s[3] >= '0' && s[3] <= '7') {
			*w++ = (char)(((s[1] - '0') << 6) | ((s[2] - '0') << 3) | (s[3] - '0'));
			s += 4;
		} else {
			*w++ = *s++;
		}
	}
	*w = 0;
}
static unsigned long mnt_opt_flags(char *opts)
{
	unsigned long fl = 0;
	char *sp, *t;
	for (t = strtok_r(opts, ",", &sp); t; t = strtok_r(NULL, ",", &sp)) {
		if (!strcmp(t, "ro")) fl |= MS_RDONLY;
		else if (!strcmp(t, "nosuid")) fl |= MS_NOSUID;
		else if (!strcmp(t, "nodev")) fl |= MS_NODEV;
		else if (!strcmp(t, "noexec")) fl |= MS_NOEXEC;
		else if (!strcmp(t, "noatime")) fl |= MS_NOATIME;
		else if (!strcmp(t, "nodiratime")) fl |= MS_NODIRATIME;
		else if (!strcmp(t, "relatime")) fl |= MS_RELATIME;
	}
	return fl;
}
static int mnt_special(const char *fst)
{
	static const char *const sp[] = { "proc", "sysfs", "cgroup", "cgroup2", "devpts", "mqueue", "securityfs", "debugfs", "tracefs", "pstore", "bpf", "configfs", "fusectl", "binfmt_misc", "autofs", "hugetlbfs", "efivarfs", "selinuxfs", "devtmpfs", NULL };
	int i;
	for (i = 0; sp[i]; i++)
		if (!strcmp(fst, sp[i])) return 1;
	return 0;
}
static int read_mounts(struct mnt **out)
{
	FILE *f = fopen("/proc/self/mountinfo", "re");
	char line[8192], *dash, *fst, *sp, *t, *mp, *opts;
	struct mnt *v = NULL;
	int n = 0, i;
	*out = NULL;
	if (!f) return -1;
	while (fgets(line, sizeof line, f)) {
		dash = strstr(line, " - ");
		if (!dash) continue;
		fst = dash + 3;
		fst[strcspn(fst, " \n")] = 0;
		*dash = 0;
		mp = NULL;
		opts = NULL;
		for (i = 1, t = strtok_r(line, " ", &sp); t && i <= 6; i++, t = strtok_r(NULL, " ", &sp)) {
			if (i == 5) mp = t;
			else if (i == 6) opts = t;
		}
		if (!mp || !opts) continue;
		mnt_unescape(mp);
		v = xrealloc(v, ((size_t)n + 1) * sizeof *v);
		memset(&v[n], 0, sizeof v[n]);
		snprintf(v[n].path, sizeof v[n].path, "%s", mp);
		v[n].flags = mnt_opt_flags(opts);
		v[n].special = mnt_special(fst);
		n++;
	}
	fclose(f);
	*out = v;
	return n;
}
static unsigned long mnt_flags_for(const struct mnt *v, int n, const char *path)
{
	size_t best = 0, l;
	unsigned long fl = 0;
	int i;
	for (i = 0; i < n; i++) {
		l = strlen(v[i].path);
		if (strncmp(path, v[i].path, l)) continue;
		if (l > 1 && path[l] && path[l] != '/') continue;
		if (l >= best) {
			best = l;
			fl = v[i].flags;
		}
	}
	return fl & ~(unsigned long)MS_RDONLY;
}
static int mount_writable(const char *d, unsigned long keep)
{
	if (mount(d, d, NULL, MS_BIND, NULL) != 0) return -1;
	return mount(NULL, d, NULL, MS_BIND | MS_REMOUNT | keep, NULL);
}
static int isolate_rootfs(const struct build_ctx *c)
{
	struct mnt *v;
	int n, i, rc = 0;
	unsigned long tmpfl, basefl;
	if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) != 0) return -1;
	if (mount("/", "/", NULL, MS_BIND | MS_REC, NULL) != 0) return -1;
	n = read_mounts(&v);
	if (n < 0) return -1;
	tmpfl = mnt_flags_for(v, n, "/tmp");
	basefl = mnt_flags_for(v, n, c->base);
	for (i = 0; i < n; i++) {
		if (mount(NULL, v[i].path, NULL, MS_BIND | MS_REMOUNT | MS_RDONLY | (v[i].flags & ~(unsigned long)MS_RDONLY), NULL) != 0 && !v[i].special) {
			fprintf(stderr, "kpkg: cannot remount %s read-only: %s\n", v[i].path, strerror(errno));
			rc = -1;
			break;
		}
	}
	free(v);
	if (rc != 0) return -1;
	if (mount_writable("/tmp", tmpfl) != 0) return -1;
	if (mount("tmpfs", "/dev/shm", "tmpfs", MS_NOSUID | MS_NODEV, "mode=1777") != 0 && errno != ENOENT) return -1;
	return mount_writable(c->base, basefl);
}
static void isolate_namespaces(const struct build_ctx *c)
{
	pid_t q;
	int s;
	char why[160];
	if (geteuid() != 0) {
		sandbox_fail("network", "not running as root");
		return;
	}
	if (unshare(CLONE_NEWNET | CLONE_NEWIPC | CLONE_NEWNS) != 0 && unshare(CLONE_NEWNET | CLONE_NEWNS) != 0) {
		sandbox_fail("network", strerror(errno));
		return;
	}
	loopback_up();
	if (isolate_rootfs(c) != 0) {
		snprintf(why, sizeof why, "mount namespace: %s", strerror(errno));
		sandbox_fail("mount", why);
	}
	if (unshare(CLONE_NEWPID) != 0) {
		sandbox_fail("pid", strerror(errno));
		return;
	}
	q = fork();
	if (q < 0) _exit(126);
	if (q == 0) die_with_parent(getppid());
	if (q > 0) {
		if (waitpid(q, &s, 0) < 0) _exit(126);
		_exit(WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s));
	}
}
static int run_phase(struct build_ctx *c, const char *name, const char *body, const char *dest, int maint)
{
	int fd[2], st, code;
	pid_t p, me = getpid();
	char buf[4096], jobsval[16], makeflags[24], filesdir[BUF + 16];
	ssize_t r;
	FILE *log;
	printf("kpkg: %s/%s-%s: phase %s\n", c->r.category, c->r.name, c->r.version, name);
	fflush(stdout);
	if (pipe(fd) < 0) return 1;
	p = fork();
	if (p < 0) {
		close(fd[0]);
		close(fd[1]);
		return 1;
	}
	if (p == 0) {
		die_with_parent(me);
		setpgid(0, 0);
		close(fd[0]);
		dup2(fd[1], 1);
		dup2(fd[1], 2);
		close(fd[1]);
		umask(022);
		clearenv();
		setenv("PATH", maint ? "/usr/sbin:/usr/bin:/sbin:/bin" : "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin", 1);
		setenv("TERM", "dumb", 1);
		if (maint) {
			snprintf(filesdir, sizeof filesdir, "%s/files", c->r.dir);
			setenv("FILESDIR", filesdir, 1);
			setenv("D", dest, 1);
			setenv("DESTDIR", dest, 1);
			setenv("PACKAGE", c->r.name, 1);
			setenv("PN", c->r.name, 1);
			setenv("VERSION", c->r.version, 1);
			setenv("PV", c->r.version, 1);
			setenv("HOME", "/root", 1);
			setenv("LC_ALL", "C", 1);
			if (chdir(c->srcdir) < 0 && chdir("/") < 0) _exit(126);
			execlp("bash", "bash", "-e", "-c", body, (char *)NULL);
			_exit(127);
		}
		if (cfg_nice > 0 && nice(cfg_nice) < 0) {}
		if (cfg_cflags[0]) setenv("CFLAGS", cfg_cflags, 1);
		if (cfg_cxxflags[0]) setenv("CXXFLAGS", cfg_cxxflags, 1);
		else if (cfg_cflags[0]) setenv("CXXFLAGS", cfg_cflags, 1);
		if (cfg_ldflags[0]) setenv("LDFLAGS", cfg_ldflags, 1);
		if (!access("/lib/x86_64-linux-gnu", F_OK)) setenv("LD_LIBRARY_PATH", "/usr/lib", 1);
		snprintf(filesdir, sizeof filesdir, "%s/files", c->r.dir);
		setenv("FILESDIR", filesdir, 1);
		snprintf(jobsval, sizeof jobsval, "%d", c->jobcount);
		snprintf(makeflags, sizeof makeflags, "-j%d", c->jobcount);
		setenv("D", dest, 1);
		setenv("DESTDIR", dest, 1);
		setenv("WORKDIR", c->srcdir, 1);
		setenv("PACKAGE", c->r.name, 1);
		setenv("PN", c->r.name, 1);
		setenv("VERSION", c->r.version, 1);
		setenv("PV", c->r.version, 1);
		setenv("JOBS", jobsval, 1);
		setenv("MAKEFLAGS", makeflags, 1);
		setenv("BUILD_FLAGS", c->r.build_flags, 1);
		setenv("PREFIX", "/usr", 1);
		setenv("HOME", c->base, 1);
		setenv("LC_ALL", "C", 1);
		const int pre = !strcmp(name, "src_prepare") || !strcmp(name, "src_configure") || !strcmp(name, "src_compile");
		if (pre && cfg_network_sandbox) isolate_namespaces(c);
		if (bu_on && (pre || (install_unpriv && !strcmp(name, "src_install")))) {
			setenv("USER", bu_name, 1);
			setenv("LOGNAME", bu_name, 1);
			if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) _exit(126);
			if (setgroups(0, NULL) != 0 || setgid(bu_gid) != 0 || setuid(bu_uid) != 0 || setuid(0) == 0) _exit(126);
		}
		if (chdir(c->srcdir) < 0) _exit(126);
		if (install_unpriv && !strcmp(name, "src_install") && have("fakeroot")) execlp("fakeroot", "fakeroot", "--", "bash", "-e", "-c", body, (char *)NULL);
		execlp("bash", "bash", "-e", "-c", body, (char *)NULL);
		_exit(127);
	}
	setpgid(p, p);
	child_pgrp = p;
	close(fd[1]);
	log = fopen(c->log, "a");
	while ((r = read(fd[0], buf, sizeof buf)) != 0) {
		if (r < 0) {
			if (errno == EINTR) continue;
			break;
		}
		fwrite(buf, 1, (size_t)r, stdout);
		fflush(stdout);
		if (log) fwrite(buf, 1, (size_t)r, log);
	}
	if (log) fclose(log);
	close(fd[0]);
	while (waitpid(p, &st, 0) < 0) {
		if (errno == EINTR) continue;
		child_pgrp = 0;
		return 1;
	}
	child_pgrp = 0;
	code = WIFEXITED(st) ? WEXITSTATUS(st) : 1;
	if (code != 0) fprintf(stderr, "kpkg: phase %s failed (exit %d), full log: %s\n", name, code, c->log);
	return code;
}
static void show_config_errors(const struct build_ctx *c)
{
	char path[BUF + 32], line[1024], *keep[24];
	FILE *f;
	int n = 0, i, k;
	static char store[24][1024];
	snprintf(path, sizeof path, "%s/config.log", c->srcdir);
	f = fopen(path, "r");
	if (!f) return;
	while (fgets(line, sizeof line, f)) {
		if (!strstr(line, "error:") && !strstr(line, "fatal error") && !strstr(line, "undeclared")) continue;
		k = n % 24;
		snprintf(store[k], sizeof store[k], "%s", line);
		keep[k] = store[k];
		n++;
	}
	fclose(f);
	if (!n) return;
	fprintf(stderr, "kpkg: last errors from %s:\n", path);
	for (i = n > 24 ? n - 24 : 0; i < n; i++) fputs(keep[i % 24], stderr);
}
static int run_named_phase(struct build_ctx *c, const char *name)
{
	const char *body = recipe_phase(&c->r, name);
	if (!body) {
		if (!strcmp(name, "src_configure")) body = configure_default;
		else if (!strcmp(name, "src_compile")) body = compile_default;
		else if (!strcmp(name, "src_install")) body = install_default;
		else return 0;
	}
	return run_phase(c, name, body, c->image, 0);
}
static void audit_log(const struct build_ctx *c, const char *phase, const char *event, int code)
{
	char ts[32];
	time_t t = time(NULL);
	struct tm tm;
	FILE *f;
	int fd;
	if (mkdir("/var/log/kpkg", 0750) != 0 && errno != EEXIST) return;
	fd = open("/var/log/kpkg/audit.log", O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
	if (fd < 0) return;
	f = fdopen(fd, "a");
	if (!f) {
		close(fd);
		return;
	}
	gmtime_r(&t, &tm);
	strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%SZ", &tm);
	fprintf(f, "%s maintainer-script %s %s/%s-%s as uid=%u %s exit=%d\n", ts, phase, c->r.category, c->r.name, c->r.version, (unsigned)geteuid(), event, code);
	fclose(f);
}
static int run_maintainer(struct build_ctx *c, const char *name, const char *dest)
{
	const char *body = recipe_phase(&c->r, name);
	int rc;
	if (!body) return 0;
	audit_log(c, name, "start", 0);
	rc = run_phase(c, name, body, dest, 1);
	audit_log(c, name, "end", rc);
	return rc;
}
static int install_image(struct build_ctx *c)
{
	char *a[5];
	install_unpriv = 0;
	if (c->r.root_install) {
		fputs("kpkg: warning: src_install runs as root (root_install=1 in the recipe)\n", stderr);
	} else if (bu_on) {
		install_unpriv = 1;
		if (chown(c->image, bu_uid, bu_gid) != 0) {
			fputs("kpkg: cannot hand the staged image to the build user\n", stderr);
			return 0;
		}
		if (run_named_phase(c, "src_install") != 0) {
			fputs("kpkg: src_install failed as the build user; a recipe that needs root must set ROOT_INSTALL=\"1\"\n", stderr);
			return 0;
		}
		if (!image_perms_ok(c->image, bu_uid, 1)) return 0;
		a[0] = "chown"; a[1] = "-hR"; a[2] = "0:0"; a[3] = c->image; a[4] = NULL;
		if (run(a) != 0) {
			fputs("kpkg: cannot give the staged image to root\n", stderr);
			return 0;
		}
		return 1;
	}
	if (run_named_phase(c, "src_install") != 0) return 0;
	return image_perms_ok(c->image, 0, 0);
}
static int boot_pre_ok(const struct build_ctx *c, const char *cat, const char *name, int was_installed)
{
	int k = boot_kind(cat, name);
	if (k == 1 && !boot_kernel_ok(c->image, 1)) {
		fputs("kpkg: the new kernel package has no non-empty kernel image in /boot, refusing to install it\n", stderr);
		return 0;
	}
	if (!strcmp(name, "limine") && was_installed && (!boot_kernel_ok("", 1) || !boot_conf_ok("", 1))) {
		fputs("kpkg: the kernel image or the Limine config is missing or empty, refusing to update the bootloader\n", stderr);
		return 0;
	}
	return 1;
}
static int boot_post_ok(const char *cat, const char *name)
{
	char c2[128], v2[64];
	int k = boot_kind(cat, name);
	if (k != 1 && strcmp(name, "limine")) return 1;
	if (!boot_kernel_ok("", 1)) return 0;
	if ((!strcmp(name, "limine") || db_find_installed("limine", c2, sizeof c2, v2, sizeof v2)) && !boot_conf_ok("", 1)) return 0;
	return 1;
}
static int scan_tree(const char *root, const char *rel, char ***files, int *nf, char ***dirs, int *nd)
{
	char full[BUF + 256], sub[BUF];
	DIR *d;
	struct dirent *e;
	struct stat st;
	if (snprintf(full, sizeof full, "%s%s%s", root, rel[0] ? "/" : "", rel) >= (int)sizeof full) return 0;
	d = opendir(full);
	if (!d) return 0;
	while ((e = readdir(d))) {
		if (e->d_name[0] == '.' && (!e->d_name[1] || (e->d_name[1] == '.' && !e->d_name[2]))) continue;
		if (snprintf(sub, sizeof sub, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name) >= (int)sizeof sub) continue;
		if (snprintf(full, sizeof full, "%s/%s", root, sub) >= (int)sizeof full) continue;
		if (lstat(full, &st) != 0) continue;
		if (S_ISDIR(st.st_mode)) {
			list_add(dirs, nd, sub);
			if (!scan_tree(root, sub, files, nf, dirs, nd)) {
				closedir(d);
				return 0;
			}
		} else {
			list_add(files, nf, sub);
		}
	}
	closedir(d);
	return 1;
}
static int check_conflicts(struct build_ctx *c, char **files, int nf)
{
	char full[BUF + 64], self[260];
	const char *owner;
	struct stat st;
	int i, conflicts = 0;
	snprintf(self, sizeof self, "%s/%s", c->r.category, c->r.name);
	ownership_build();
	for (i = 0; i < nf; i++) {
		if (snprintf(full, sizeof full, "/%s", files[i]) >= (int)sizeof full) continue;
		if (lstat(full, &st) != 0) continue;
		owner = find_owner(files[i]);
		if (owner && !strcmp(owner, self)) continue;
		if (conflicts < 20) fprintf(stderr, "kpkg: conflict: /%s (%s)\n", files[i], owner ? owner : "untracked");
		conflicts++;
	}
	if (!conflicts) return 1;
	if (!opt_overwrite) {
		fprintf(stderr, "kpkg: %d file conflicts detected, nothing was copied, rerun with --overwrite to replace these files\n", conflicts);
		return 0;
	}
	fprintf(stderr, "kpkg: overwriting %d conflicting files (--overwrite)\n", conflicts);
	return 1;
}
static int resolve_jobs(void)
{
	char out[64];
	char *a[2];
	long v;
	if (jobs > 0) return jobs;
	a[0] = "nproc"; a[1] = NULL;
	if (capture(a, out, sizeof out) == 0) {
		v = strtol(out, NULL, 10);
		if (v >= 1 && v <= 256) return (int)v;
	}
	return 2;
}
static void protect_configs(const char *image, char **files, int nf)
{
	int i;
	char src[BUF + 256], dst[BUF + 256], side[BUF + 280], *a[5];
	struct stat st;
	for (i = 0; i < nf; i++) {
		if (strncmp(files[i], "etc/", 4)) continue;
		snprintf(dst, sizeof dst, "/%s", files[i]);
		snprintf(src, sizeof src, "%s/%s", image, files[i]);
		if (lstat(dst, &st) != 0 || !S_ISREG(st.st_mode)) continue;
		if (lstat(src, &st) != 0 || !S_ISREG(st.st_mode)) continue;
		a[0] = "cmp"; a[1] = "-s"; a[2] = src; a[3] = dst; a[4] = NULL;
		if (have("cmp") && run(a) == 0) continue;
		snprintf(side, sizeof side, "%s.kpkg-new", src);
		if (rename(src, side) == 0)
			printf("kpkg: kept your /%s, the new version is /%s.kpkg-new\n", files[i], files[i]);
	}
}
#define MIN_FREE_ROOT (64ULL << 20)
#define MIN_FREE_TMP (256ULL << 20)
static int space_ok(const char *path, unsigned long long need)
{
	struct statvfs sv;
	unsigned long long avail;
	if (statvfs(path, &sv) != 0 || sv.f_blocks == 0) return 1;
	avail = (unsigned long long)sv.f_bavail * (unsigned long long)sv.f_frsize;
	if (avail >= need) return 1;
	fprintf(stderr, "kpkg: not enough free space on %s: %llu MiB free, %llu MiB needed\n", path, avail >> 20, (need + (1ULL << 20) - 1) >> 20);
	return 0;
}
static int merge_usr(struct build_ctx *c)
{
	char *a[6];

	a[0] = "sh";
	a[1] = "-c";
	a[2] = "for d in bin sbin lib lib64; do "
	       "if [ -d \"$1/$d\" ] && [ ! -L \"$1/$d\" ] && [ -L \"/$d\" ]; then "
	       "mkdir -p \"$1/usr/$d\" && cp -a \"$1/$d/.\" \"$1/usr/$d/\" && rm -rf \"$1/$d\" || exit 1; "
	       "fi; done";
	a[3] = "sh";
	a[4] = c->image;
	a[5] = NULL;
	return run(a) == 0;
}

int check_free_space(unsigned long long root_need, unsigned long long tmp_need)
{
	return space_ok("/", root_need + MIN_FREE_ROOT) && space_ok(is_dir("/var/tmp") ? "/var/tmp" : workdir, tmp_need);
}
static unsigned long long image_bytes(const char *image, char **files, int nf)
{
	char full[BUF + 256];
	struct stat st;
	unsigned long long sum = 0;
	int i;
	for (i = 0; i < nf; i++) {
		if (snprintf(full, sizeof full, "%s/%s", image, files[i]) >= (int)sizeof full) continue;
		if (lstat(full, &st) == 0) sum += (unsigned long long)st.st_blocks * 512ULL;
	}
	return sum;
}
static char **swap_rel;
static size_t swap_n, swap_cap;
static size_t swap_base;
static int swap_fail;
static void swap_free(void)
{
	size_t i;
	for (i = 0; i < swap_n; i++) free(swap_rel[i]);
	free(swap_rel);
	swap_rel = NULL;
	swap_n = swap_cap = 0;
}
static int swap_name(const char *rel, char *dst, size_t dn, char *tmp, size_t tn)
{
	if (snprintf(dst, dn, "/%s", rel) >= (int)dn) return 0;
	if (snprintf(tmp, tn, "%s.kpkg-new", dst) >= (int)tn) return 0;
	return 1;
}
static int swap_scan(const char *p, const struct stat *sb, int flag, struct FTW *w)
{
	char dst[PATH_MAX], tmp[PATH_MAX + 16];
	struct stat ds;
	(void)w;
	if (strlen(p) <= swap_base) return 0;
	if (flag != FTW_F && flag != FTW_SL) return 0;
	if (S_ISREG(sb->st_mode) && sb->st_nlink > 1) return 0;
	if (!swap_name(p + swap_base + 1, dst, sizeof dst, tmp, sizeof tmp)) return 0;
	if (lstat(dst, &ds) != 0 || (!S_ISREG(ds.st_mode) && !S_ISLNK(ds.st_mode))) return 0;
	if (swap_n == swap_cap) {
		char **n;
		swap_cap = swap_cap ? swap_cap * 2 : 256;
		n = realloc(swap_rel, swap_cap * sizeof *n);
		if (!n) { swap_fail = 1; return 1; }
		swap_rel = n;
	}
	swap_rel[swap_n] = strdup(p + swap_base + 1);
	if (!swap_rel[swap_n]) { swap_fail = 1; return 1; }
	swap_n++;
	return 0;
}
static void swap_xattrs(int in, int out)
{
	ssize_t l = flistxattr(in, NULL, 0), off = 0;
	char *names;
	if (l <= 0) return;
	names = malloc((size_t)l);
	if (!names) return;
	l = flistxattr(in, names, (size_t)l);
	while (l > 0 && off < l) {
		const char *nm = names + off;
		ssize_t vl = fgetxattr(in, nm, NULL, 0);
		if (vl >= 0) {
			char *v = malloc((size_t)vl + 1);
			if (v) {
				if (fgetxattr(in, nm, v, (size_t)vl) == vl) fsetxattr(out, nm, v, (size_t)vl, 0);
				free(v);
			}
		}
		off += (ssize_t)strlen(nm) + 1;
	}
	free(names);
}
static int swap_make(const char *src, const struct stat *sb, const char *tmp)
{
	if (S_ISLNK(sb->st_mode)) {
		char tg[PATH_MAX];
		ssize_t n = readlink(src, tg, sizeof tg - 1);
		if (n < 0) return 0;
		tg[n] = '\0';
		if (symlink(tg, tmp) != 0) return 0;
		if (lchown(tmp, sb->st_uid, sb->st_gid) != 0 && geteuid() == 0) return 0;
		return 1;
	} else {
		static char buf[65536];
		struct timespec ts[2];
		int in = open(src, O_RDONLY | O_CLOEXEC | O_NOFOLLOW), out, ok = 1;
		ssize_t n;
		if (in < 0) return 0;
		out = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
		if (out < 0) { close(in); return 0; }
		while (ok && (n = read(in, buf, sizeof buf)) > 0) {
			char *q = buf;
			while (n > 0) {
				ssize_t w = write(out, q, (size_t)n);
				if (w <= 0) { ok = 0; break; }
				q += w;
				n -= w;
			}
		}
		if (ok && n < 0) ok = 0;
		if (ok && fchown(out, sb->st_uid, sb->st_gid) != 0 && geteuid() == 0) ok = 0;
		if (ok && fchmod(out, sb->st_mode & 07777) != 0) ok = 0;
		if (ok) swap_xattrs(in, out);
		ts[0] = sb->st_atim;
		ts[1] = sb->st_mtim;
		if (ok) futimens(out, ts);
		if (ok && fsync(out) != 0) ok = 0;
		close(in);
		if (close(out) != 0) ok = 0;
		if (!ok) unlink(tmp);
		return ok;
	}
}
static void swap_drop(size_t n)
{
	size_t i;
	char dst[PATH_MAX], tmp[PATH_MAX + 16];
	for (i = 0; i < n; i++)
		if (swap_name(swap_rel[i], dst, sizeof dst, tmp, sizeof tmp)) unlink(tmp);
}
static int swap_apply(const char *image)
{
	char src[PATH_MAX + 64], dst[PATH_MAX], tmp[PATH_MAX + 16];
	struct stat sb;
	size_t i;
	swap_n = 0;
	swap_fail = 0;
	swap_base = strlen(image);
	nftw(image, swap_scan, 32, FTW_PHYS);
	if (swap_fail) { swap_free(); return 0; }
	for (i = 0; i < swap_n; i++) {
		if (snprintf(src, sizeof src, "%s/%s", image, swap_rel[i]) >= (int)sizeof src || lstat(src, &sb) != 0 ||
		    !swap_name(swap_rel[i], dst, sizeof dst, tmp, sizeof tmp)) {
			swap_drop(i);
			swap_free();
			return 0;
		}
		unlink(tmp);
		if (!swap_make(src, &sb, tmp)) {
			swap_drop(i + 1);
			swap_free();
			return 0;
		}
	}
	for (i = 0; i < swap_n; i++) {
		swap_name(swap_rel[i], dst, sizeof dst, tmp, sizeof tmp);
		if (rename(tmp, dst) != 0) {
			fprintf(stderr, "kpkg: cannot replace %s: %s\n", dst, strerror(errno));
			swap_drop(swap_n);
			swap_free();
			return 0;
		}
		if (snprintf(src, sizeof src, "%s/%s", image, swap_rel[i]) < (int)sizeof src) unlink(src);
	}
	swap_free();
	return 1;
}

static int rel_ok(const char *p)
{
	return *p && *p != '/' && !strstr(p, "..");
}
static int save_list(const char *path, char **v, int n)
{
	char tmp[BUF + 64];
	FILE *f = atomic_open(path, tmp, sizeof tmp);
	int i;
	if (!f) return 0;
	for (i = 0; i < n; i++) fprintf(f, "%s\n", v[i]);
	return atomic_commit(f, tmp, path);
}
static int make_backup(const struct jr *j, char **files, int nf)
{
	char **keep = NULL, **created = NULL, **old = NULL, path[BUF + 64], tarp[BUF + 64], full[BUF + 256], *a[10];
	int nk = 0, nc = 0, no = 0, i, fd, ok = 0;
	struct stat st;
	rm_tree(j->dir);
	if (!mkdirs(j->dir)) {
		fprintf(stderr, "kpkg: cannot create the backup directory %s\n", j->dir);
		return 0;
	}
	for (i = 0; i < nf; i++) {
		if (snprintf(full, sizeof full, "/%s", files[i]) >= (int)sizeof full) continue;
		if (lstat(full, &st) == 0) list_add(&keep, &nk, files[i]);
		else list_add(&created, &nc, files[i]);
	}
	if (j->oldver[0]) {
		snprintf(path, sizeof path, "%s/%s/%s/%s/files", INSTALLED, j->cat, j->name, j->oldver);
		old = db_read_list(path, &no);
		for (i = 0; i < no; i++) {
			if (!rel_ok(old[i]) || snprintf(full, sizeof full, "/%s", old[i]) >= (int)sizeof full) continue;
			if (lstat(full, &st) == 0 && !list_has(keep, nk, old[i])) list_add(&keep, &nk, old[i]);
		}
	}
	snprintf(path, sizeof path, "%s/files.list", j->dir);
	if (!save_list(path, keep, nk)) goto done;
	snprintf(full, sizeof full, "%s/created.list", j->dir);
	if (!save_list(full, created, nc)) goto done;
	if (nk) {
		if (!have("tar")) {
			fputs("kpkg: tar is required to back up the files that will be replaced\n", stderr);
			goto done;
		}
		snprintf(tarp, sizeof tarp, "%s/files.tar", j->dir);
		a[0] = "tar"; a[1] = "--xattrs"; a[2] = "--no-recursion"; a[3] = "-C"; a[4] = "/"; a[5] = "-cpf"; a[6] = tarp; a[7] = "-T"; a[8] = path; a[9] = NULL;
		if (run(a) != 0) {
			fputs("kpkg: cannot back up the files that will be replaced\n", stderr);
			goto done;
		}
		fd = open(tarp, O_RDONLY | O_CLOEXEC);
		if (fd < 0 || fsync(fd) != 0) {
			fprintf(stderr, "kpkg: cannot sync the backup %s: %s\n", tarp, strerror(errno));
			if (fd >= 0) close(fd);
			goto done;
		}
		close(fd);
	}
	if (fsync_dir(j->dir) != 0) {
		fprintf(stderr, "kpkg: cannot sync %s: %s\n", j->dir, strerror(errno));
		goto done;
	}
	ok = 1;
done:
	list_free(keep, nk);
	list_free(created, nc);
	list_free(old, no);
	return ok;
}
static int rollback_files(const struct jr *j)
{
	char tarp[BUF + 64], lp[BUF + 64], full[BUF + 256], dbdir[BUF], **created;
	char *a[8];
	int nc, i, ok = 1;
	snprintf(tarp, sizeof tarp, "%s/files.tar", j->dir);
	if (exists(tarp)) {
		a[0] = "tar"; a[1] = "--xattrs"; a[2] = "-C"; a[3] = "/"; a[4] = "-xpf"; a[5] = tarp; a[6] = NULL;
		if (run(a) != 0) {
			fprintf(stderr, "kpkg: error: cannot restore the backup %s\n", tarp);
			ok = 0;
		}
	}
	if (ok) {
		snprintf(lp, sizeof lp, "%s/created.list", j->dir);
		created = db_read_list(lp, &nc);
		for (i = 0; i < nc; i++) {
			if (!rel_ok(created[i]) || snprintf(full, sizeof full, "/%s", created[i]) >= (int)sizeof full) continue;
			if (unlink(full) != 0 && errno != ENOENT) fprintf(stderr, "kpkg: warning: cannot remove %s: %s\n", full, strerror(errno));
		}
		list_free(created, nc);
		db_discard_stage(j->cat, j->name, j->newver);
		if (!j->oldver[0] || strcmp(j->oldver, j->newver)) {
			snprintf(dbdir, sizeof dbdir, "%s/%s/%s/%s", INSTALLED, j->cat, j->name, j->newver);
			if (is_dir(dbdir)) rm_tree(dbdir);
		}
	}
	if (have("ldconfig")) {
		a[0] = "ldconfig"; a[1] = NULL;
		run(a);
	}
	return ok;
}
static void abort_txn(const struct jr *j, int rollback)
{
	if (rollback && !rollback_files(j)) {
		fprintf(stderr, "kpkg: error: the rollback is incomplete, the next kpkg run retries it from %s\n", JOURNAL);
		return;
	}
	rm_tree(j->dir);
	jr_clear();
	txn_end();
}
int txn_recover(void)
{
	struct jr j;
	char path[BUF + 64], **nfl;
	int rc, n;
	if (geteuid() != 0) return 0;
	rc = jr_read(&j);
	if (rc == 0) return 0;
	if (rc < 0 || strncmp(j.dir, BACKUPDIR "/", sizeof BACKUPDIR)) {
		fprintf(stderr, "kpkg: error: the transaction journal %s is unreadable, inspect it and remove it by hand\n", JOURNAL);
		return -1;
	}
	fprintf(stderr, "kpkg: recovering the interrupted transaction of %s/%s-%s (state %s)\n", j.cat, j.name, j.newver, j.state);
	snprintf(path, sizeof path, "%s/%s/%s/%s", INSTALLED, j.cat, j.name, j.newver);
	if (!strcmp(j.state, "db_staged") && db_publish(j.cat, j.name, j.newver) && db_entry_complete(path)) {
		snprintf(path, sizeof path, "%s/%s/%s/%s/files", INSTALLED, j.cat, j.name, j.newver);
		nfl = db_read_list(path, &n);
		snprintf(path, sizeof path, "%s/%s/%s/%s", INSTALLED, j.cat, j.name, j.oldver);
		if (j.oldver[0] && strcmp(j.oldver, j.newver) && is_dir(path)) db_remove(j.cat, j.name, j.oldver, nfl, n, 1);
		list_free(nfl, n);
		if (db_explicit(j.cat, j.name, j.newver)) world_add(j.cat, j.name);
		fputs("kpkg: the transaction had reached the database, it was completed\n", stderr);
	} else if (!strcmp(j.state, "applying") || !strcmp(j.state, "db_commit") || !strcmp(j.state, "db_staged")) {
		if (!rollback_files(&j)) {
			fprintf(stderr, "kpkg: error: the rollback failed, the backup is kept in %s\n", j.dir);
			return -1;
		}
		fputs("kpkg: the interrupted transaction was rolled back from the backup\n", stderr);
	} else {
		fputs("kpkg: nothing had been changed yet, the transaction was dropped\n", stderr);
	}
	rm_tree(j.dir);
	jr_clear();
	txn_end();
	return 1;
}
static int pkg_build_install_inner(const char *cat, const char *name, const char *ver, int explicit, int force)
{
	struct build_ctx c;
	char bkey[72] = "", path[BUF + 256], oldver[64] = "", srcarg[BUF + 8], txnname[320];
	char **files = NULL, **dirs = NULL;
	int nf = 0, nd = 0, r = 1, was_installed, old_explicit = 0, from_bin = 0, foreign;
	struct jr j;
	unsigned long long img;
	char *a[6];
	memset(&c, 0, sizeof c);
	recipe_init(&c.r);
	if (cfg_weak_note[0]) fprintf(stderr, "kpkg: warning: weaker isolation in the configuration is ignored (%s)\n", cfg_weak_note);
	if (!cfg_network_sandbox) fputs("kpkg: warning: the network sandbox is switched off for this run\n", stderr);
	foreign = !strcmp(cat, "foreign");
	if (foreign) {
		c.r = foreign_recipe;
	} else {
		if (!recipe_path(cat, name, ver, path, sizeof path)) {
			fprintf(stderr, "kpkg: recipe not found: %s/%s-%s\n", cat, name, ver);
			return 1;
		}
		if (!recipe_load(path, &c.r)) goto out;
		if (c.r.name[0] && strcmp(c.r.name, name)) {
			fprintf(stderr, "kpkg: %s: PACKAGE field %s does not match directory name %s\n", path, c.r.name, name);
			goto out;
		}
		if (c.r.version[0] && strcmp(c.r.version, ver)) {
			fprintf(stderr, "kpkg: %s: VERSION field %s does not match directory version %s\n", path, c.r.version, ver);
			goto out;
		}
		snprintf(c.r.category, sizeof c.r.category, "%s", cat);
		snprintf(c.r.name, sizeof c.r.name, "%s", name);
		snprintf(c.r.version, sizeof c.r.version, "%s", ver);
		if (strlen(path) >= sizeof c.r.dir) {
			fprintf(stderr, "kpkg: recipe path is too long: %s\n", path);
			goto out;
		}
		memcpy(c.r.dir, path, strlen(path) + 1);
		if (strrchr(c.r.dir, '/')) *strrchr(c.r.dir, '/') = 0;
		recipe_expand(&c.r);
		if (cfg_extra_build_flags[0]) {
			size_t bl = strlen(c.r.build_flags);
			snprintf(c.r.build_flags + bl, sizeof c.r.build_flags - bl, "%s%s", bl ? " " : "", cfg_extra_build_flags);
		}
	}
	was_installed = db_installed_version(cat, name, oldver, sizeof oldver);
	if (was_installed && !strcmp(oldver, ver) && !force) {
		printf("kpkg: %s/%s-%s is already installed\n", cat, name, ver);
		r = 0;
		goto out;
	}
	if (was_installed) old_explicit = db_explicit(cat, name, oldver);
	c.jobcount = resolve_jobs();
	if (snprintf(c.base, sizeof c.base, "%s/%s-%s-%s", workdir, cat, name, ver) >= (int)sizeof c.base) goto out;
	if (snprintf(c.image, sizeof c.image, "%s/image", c.base) >= (int)sizeof c.image) goto out;
	if (snprintf(c.log, sizeof c.log, "%s/build.log", c.base) >= (int)sizeof c.log) goto out;
	if (!foreign && !setup_build_user()) goto out;
	rm_tree(c.base);
	if (!mkdirs(c.base) || !mkdirs(c.image)) {
		fprintf(stderr, "kpkg: cannot create build directory %s\n", c.base);
		goto out;
	}
	if (snprintf(path, sizeof path, "%s/src", c.base) >= (int)sizeof path) goto out;
	if (!mkdirs(path)) {
		fprintf(stderr, "kpkg: cannot create source directory %s\n", path);
		goto out;
	}
	printf("%s::%s kpkg: building %s/%s-%s with %d jobs\n", C('b'), C('0'), cat, name, ver, c.jobcount);
	if (foreign) {
		from_bin = 1;
		if (rmdir(c.image) != 0 || rename(foreign_image, c.image) != 0) {
			fprintf(stderr, "kpkg: cannot move the unpacked package: %s\n", strerror(errno));
			goto fail;
		}
		goto staged;
	}
	if (binpkg_key(&c.r, bkey) && binpkg_use(&c.r, bkey, c.image)) {
		from_bin = 1;
		goto staged;
	}
	if (binpkg_required(cat, name)) {
		fputs("kpkg: the binary package is not available\n", stderr);
		goto fail;
	}
	if (!fetch_distfiles(&c)) goto fail;
	if (!extract_sources(&c)) goto fail;
	if (!hand_over(&c)) goto fail;
	if (run_named_phase(&c, "src_prepare") != 0) goto fail;
	if (run_named_phase(&c, "src_configure") != 0) {
		show_config_errors(&c);
		goto fail;
	}
	if (run_named_phase(&c, "src_compile") != 0) goto fail;
	if (run_maintainer(&c, "pkg_preinst", c.image) != 0) goto fail;
	if (!install_image(&c)) goto fail;
	if (!merge_usr(&c)) {
		fputs("kpkg: cannot merge the staged /bin, /sbin and /lib into /usr\n", stderr);
		goto fail;
	}
staged:
	if (!scan_tree(c.image, "", &files, &nf, &dirs, &nd)) {
		fprintf(stderr, "kpkg: cannot scan the staged image %s\n", c.image);
		goto fail;
	}
	if (!nf) {
		fputs("kpkg: src_install produced no files\n", stderr);
		goto fail;
	}
	if (!from_bin && bkey[0]) binpkg_store(&c.r, bkey, c.image);
	if (!boot_pre_ok(&c, cat, name, was_installed)) goto fail;
	if (!check_conflicts(&c, files, nf)) goto fail;
	protect_configs(c.image, files, nf);
	img = image_bytes(c.image, files, nf);
	if (!space_ok("/", img * (was_installed ? 2 : 1) + MIN_FREE_ROOT)) goto fail;
	memset(&j, 0, sizeof j);
	snprintf(j.cat, sizeof j.cat, "%s", cat);
	snprintf(j.name, sizeof j.name, "%s", name);
	snprintf(j.newver, sizeof j.newver, "%s", ver);
	if (was_installed) snprintf(j.oldver, sizeof j.oldver, "%s", oldver);
	if (snprintf(j.dir, sizeof j.dir, "%s/%s-%s-%s", BACKUPDIR, cat, name, ver) >= (int)sizeof j.dir) goto fail;
	snprintf(srcarg, sizeof srcarg, "%s/.", c.image);
	snprintf(txnname, sizeof txnname, "%s/%s-%s", cat, name, ver);
	crit_begin();
	snprintf(j.state, sizeof j.state, "staging");
	if (!jr_write(&j)) {
		crit_end();
		goto fail;
	}
	txn_begin(txnname);
	snprintf(j.state, sizeof j.state, "backup");
	if (!jr_write(&j) || !make_backup(&j, files, nf)) {
		abort_txn(&j, 0);
		crit_end();
		goto fail;
	}
	snprintf(j.state, sizeof j.state, "applying");
	if (!jr_write(&j)) {
		abort_txn(&j, 0);
		crit_end();
		goto fail;
	}
	if (!swap_apply(c.image)) {
		fputs("kpkg: cannot replace the installed files atomically, restoring the previous files\n", stderr);
		abort_txn(&j, 1);
		crit_end();
		goto fail;
	}
	a[0] = "cp"; a[1] = "-a"; a[2] = "--remove-destination"; a[3] = srcarg; a[4] = "/"; a[5] = NULL;
	if (run(a) != 0) {
		fputs("kpkg: cannot copy the staged image into /, restoring the previous files\n", stderr);
		abort_txn(&j, 1);
		crit_end();
		goto fail;
	}
	if (have("ldconfig")) {
		a[0] = "ldconfig"; a[1] = NULL;
		run(a);
	}
	crit_end();
	if (!boot_post_ok(cat, name)) {
		fputs("kpkg: the boot files are broken after this change\n", stderr);
		if (was_installed) {
			fputs("kpkg: restoring the previous version\n", stderr);
			crit_begin();
			abort_txn(&j, 1);
			crit_end();
			goto fail;
		}
	}
	if (run_maintainer(&c, "pkg_postinst", "/") != 0 && was_installed) {
		fputs("kpkg: pkg_postinst failed, restoring the previous version\n", stderr);
		crit_begin();
		abort_txn(&j, 1);
		crit_end();
		goto fail;
	}
	crit_begin();
	snprintf(j.state, sizeof j.state, "db_commit");
	if (!jr_write(&j) || !db_stage(&c.r, files, nf, dirs, nd, explicit || old_explicit, c.image)) {
		abort_txn(&j, 1);
		crit_end();
		goto fail;
	}
	snprintf(j.state, sizeof j.state, "db_staged");
	if (!jr_write(&j) || !db_publish(cat, name, ver)) {
		abort_txn(&j, 1);
		crit_end();
		goto fail;
	}
	if (was_installed && strcmp(oldver, ver)) {
		if (db_remove(cat, name, oldver, files, nf, force)) printf("kpkg: upgraded %s/%s %s -> %s\n", cat, name, oldver, ver);
		else fprintf(stderr, "kpkg: warning: the old version %s of %s/%s is still recorded\n", oldver, cat, name);
	}
	if (explicit || old_explicit) world_add(cat, name);
	rm_tree(j.dir);
	jr_clear();
	crit_end();
	txn_end();
	printf("%s::%s kpkg: installed %s/%s-%s (%d files)\n", C('g'), C('0'), cat, name, ver, nf);
	if (!keep_workdir) rm_tree(c.base);
	r = 0;
	goto out;
fail:
	fprintf(stderr, "kpkg: build failed for %s/%s-%s, work directory kept: %s\n", cat, name, ver, c.base);
out:
	list_free(files, nf);
	list_free(dirs, nd);
	recipe_free(&c.r);
	return r;
}
int pkg_build_install(const char *cat, const char *name, const char *ver, int explicit, int force)
{
	int r;
	pkgopts_apply(cat, name);
	r = pkg_build_install_inner(cat, name, ver, explicit, force);
	pkgopts_restore();
	return r;
}
