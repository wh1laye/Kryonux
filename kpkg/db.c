#include "kpkg.h"
static int meta_get(const char *dir, const char *key, char *out, size_t n)
{
	char path[BUF], line[BUF];
	size_t kl = strlen(key);
	FILE *f;
	int found = 0;
	snprintf(path, sizeof path, "%s/meta", dir);
	f = fopen(path, "r");
	if (!f) return 0;
	while (fgets(line, sizeof line, f)) {
		if (!strncmp(line, key, kl) && line[kl] == '=') {
			snprintf(out, n, "%s", trim(line + kl + 1));
			found = 1;
			break;
		}
	}
	fclose(f);
	return found;
}
static int best_version_dir(const char *dir, char *ver, size_t n)
{
	struct dirent **nl;
	int i, cnt, found = 0;
	cnt = scandir(dir, &nl, NULL, alphasort);
	if (cnt < 0) return 0;
	for (i = 0; i < cnt; i++) {
		if (nl[i]->d_name[0] != '.') {
			if (!found || vercmp(nl[i]->d_name, ver) > 0) {
				snprintf(ver, n, "%s", nl[i]->d_name);
				found = 1;
			}
		}
		free(nl[i]);
	}
	free(nl);
	return found;
}
int db_installed_version(const char *cat, const char *name, char *ver, size_t n)
{
	char dir[BUF];
	snprintf(dir, sizeof dir, "%s/%s/%s", INSTALLED, cat, name);
	return best_version_dir(dir, ver, n);
}
int db_find_installed(const char *name, char *cat, size_t cn, char *ver, size_t vn)
{
	struct dirent **nl;
	int i, cnt, found = 0;
	char dir[BUF];
	cnt = scandir(INSTALLED, &nl, NULL, alphasort);
	if (cnt < 0) return 0;
	for (i = 0; i < cnt && !found; i++) {
		if (nl[i]->d_name[0] == '.') continue;
		snprintf(dir, sizeof dir, "%s/%s/%s", INSTALLED, nl[i]->d_name, name);
		if (is_dir(dir) && best_version_dir(dir, ver, vn)) {
			snprintf(cat, cn, "%.127s", nl[i]->d_name);
			found = 1;
		}
	}
	for (i = 0; i < cnt; i++) free(nl[i]);
	free(nl);
	return found;
}
int db_all(struct db_pkg **out)
{
	struct dirent **cats, **names = NULL, **vers = NULL;
	int nc, nn, nv, i, j, k, n = 0;
	char dir[BUF];
	struct db_pkg p;
	*out = NULL;
	nc = scandir(INSTALLED, &cats, NULL, alphasort);
	if (nc < 0) return 0;
	for (i = 0; i < nc; i++) {
		if (cats[i]->d_name[0] == '.') continue;
		snprintf(dir, sizeof dir, "%s/%s", INSTALLED, cats[i]->d_name);
		nn = scandir(dir, &names, NULL, alphasort);
		for (j = 0; j < nn; j++) {
			if (names[j]->d_name[0] == '.') continue;
			snprintf(dir, sizeof dir, "%s/%s/%s", INSTALLED, cats[i]->d_name, names[j]->d_name);
			nv = scandir(dir, &vers, NULL, alphasort);
			for (k = 0; k < nv; k++) {
				if (vers[k]->d_name[0] != '.') {
					memset(&p, 0, sizeof p);
					snprintf(p.category, sizeof p.category, "%.127s", cats[i]->d_name);
					snprintf(p.name, sizeof p.name, "%.127s", names[j]->d_name);
					snprintf(p.version, sizeof p.version, "%.63s", vers[k]->d_name);
					p.explicit = db_explicit(p.category, p.name, p.version);
					*out = xrealloc(*out, ((size_t)n + 1) * sizeof **out);
					(*out)[n++] = p;
				}
				free(vers[k]);
			}
			if (nv >= 0) free(vers);
		}
		if (nn >= 0) free(names);
	}
	for (i = 0; i < nc; i++) free(cats[i]);
	free(cats);
	return n;
}
int db_explicit(const char *cat, const char *name, const char *ver)
{
	char dir[BUF], val[16];
	snprintf(dir, sizeof dir, "%s/%s/%s/%s", INSTALLED, cat, name, ver);
	if (meta_get(dir, "explicit", val, sizeof val)) return !strcmp(val, "1");
	return 0;
}
char **db_read_list(const char *path, int *n)
{
	FILE *f = fopen(path, "r");
	char line[BUF], *t;
	char **v = NULL;
	*n = 0;
	if (!f) return NULL;
	while (fgets(line, sizeof line, f)) {
		t = trim(line);
		if (*t) list_add(&v, n, t);
	}
	fclose(f);
	return v;
}
int fsync_dir(const char *path)
{
	int fd = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	int r;
	if (fd < 0) return -1;
	r = fsync(fd);
	close(fd);
	return r;
}
FILE *atomic_open(const char *path, char *tmp, size_t n)
{
	FILE *f;
	if (snprintf(tmp, n, "%s.tmp", path) >= (int)n) {
		fprintf(stderr, "kpkg: path too long: %s\n", path);
		return NULL;
	}
	f = fopen(tmp, "w");
	if (!f) fprintf(stderr, "kpkg: cannot write %s: %s\n", tmp, strerror(errno));
	return f;
}
int atomic_commit(FILE *f, const char *tmp, const char *path)
{
	char dir[BUF + 64], *slash;
	int err = 0;
	if (fflush(f) != 0 || ferror(f)) err = errno ? errno : EIO;
	else if (fsync(fileno(f)) != 0) err = errno;
	if (fclose(f) != 0 && !err) err = errno;
	if (!err && rename(tmp, path) != 0) err = errno;
	if (err) {
		fprintf(stderr, "kpkg: cannot commit %s: %s\n", path, strerror(err));
		unlink(tmp);
		return 0;
	}
	snprintf(dir, sizeof dir, "%s", path);
	slash = strrchr(dir, '/');
	if (slash) *slash = 0;
	if (slash && fsync_dir(dir[0] ? dir : "/") != 0) {
		fprintf(stderr, "kpkg: cannot sync directory %s: %s\n", dir, strerror(errno));
		return 0;
	}
	return 1;
}
static int write_list(const char *path, char **v, int n)
{
	char tmp[BUF + 64];
	FILE *f = atomic_open(path, tmp, sizeof tmp);
	int i;
	if (!f) return 0;
	for (i = 0; i < n; i++) fprintf(f, "%s\n", v[i]);
	return atomic_commit(f, tmp, path);
}
static void db_entry_paths(const char *cat, const char *name, const char *ver, char *parent, char *fin, char *stg, char *old, size_t n)
{
	snprintf(parent, n, "%s/%s/%s", INSTALLED, cat, name);
	snprintf(fin, n + 64, "%s/%s", parent, ver);
	snprintf(stg, n + 64, "%s/.stg-%s", parent, ver);
	snprintf(old, n + 64, "%s/.old-%s", parent, ver);
}
int db_entry_complete(const char *dir)
{
	char path[BUF + 64];
	snprintf(path, sizeof path, "%s/files", dir);
	if (!exists(path)) return 0;
	snprintf(path, sizeof path, "%s/dirs", dir);
	if (!exists(path)) return 0;
	snprintf(path, sizeof path, "%s/meta", dir);
	return exists(path);
}
static int write_meta(const char *path, const struct recipe *r, int explicit)
{
	char tmp[BUF + 64];
	FILE *f = atomic_open(path, tmp, sizeof tmp);
	if (!f) return 0;
	fprintf(f, "category=%s\n", r->category);
	fprintf(f, "name=%s\n", r->name);
	fprintf(f, "version=%s\n", r->version);
	fprintf(f, "description=%s\n", r->description);
	fprintf(f, "homepage=%s\n", r->homepage);
	fprintf(f, "license=%s\n", r->license);
	fprintf(f, "slot=%s\n", r->slot);
	fprintf(f, "depend=%s\n", r->depend);
	fprintf(f, "rdepend=%s\n", r->rdepend);
	fprintf(f, "explicit=%d\n", explicit);
	fprintf(f, "build_time=%ld\n", (long)time(NULL));
	return atomic_commit(f, tmp, path);
}
static int rel_path_ok(const char *s);
static int write_etc_sums(const char *path, const char *image, char **files, int nf)
{
	char tmp[BUF + 64], src[BUF + 300], got[BUF], *a[3];
	struct stat st;
	int i;
	FILE *f = atomic_open(path, tmp, sizeof tmp);
	if (!f) return 0;
	for (i = 0; i < nf; i++) {
		if (strncmp(files[i], "etc/", 4) || !rel_path_ok(files[i])) continue;
		snprintf(src, sizeof src, "%s/%s", image, files[i]);
		if (lstat(src, &st) != 0 || !S_ISREG(st.st_mode)) {
			snprintf(src, sizeof src, "%s/%s.kpkg-new", image, files[i]);
			if (lstat(src, &st) != 0 || !S_ISREG(st.st_mode)) continue;
		}
		a[0] = "sha256sum"; a[1] = src; a[2] = NULL;
		got[0] = 0;
		if (capture(a, got, sizeof got) != 0 || strspn(got, "0123456789abcdef") < 64) continue;
		fprintf(f, "%.64s  %s\n", got, files[i]);
	}
	return atomic_commit(f, tmp, path);
}
static int etc_modified(const char *dir, const char *rel, const char *full)
{
	char path[BUF + 32], line[BUF + 300], got[BUF], *a[3];
	FILE *f;
	size_t n = strlen(rel);
	int known = 0, same = 0;
	struct stat st;
	if (lstat(full, &st) != 0 || !S_ISREG(st.st_mode)) return 0;
	snprintf(path, sizeof path, "%s/etcsums", dir);
	f = fopen(path, "r");
	if (f) {
		while (fgets(line, sizeof line, f)) {
			line[strcspn(line, "\n")] = 0;
			if (strlen(line) != 66 + n || strcmp(line + 66, rel)) continue;
			known = 1;
			a[0] = "sha256sum"; a[1] = (char *)full; a[2] = NULL;
			got[0] = 0;
			if (capture(a, got, sizeof got) == 0 && !strncmp(got, line, 64)) same = 1;
			break;
		}
		fclose(f);
	}
	return !(known && same);
}
int db_stage(const struct recipe *r, char **files, int nf, char **dirs, int nd, int explicit, const char *image)
{
	char parent[BUF], fin[BUF + 64], stg[BUF + 64], old[BUF + 64], path[BUF + 128], up[BUF + 64], *slash;
	db_entry_paths(r->category, r->name, r->version, parent, fin, stg, old, sizeof parent);
	rm_tree(stg);
	if (!mkdirs(stg)) {
		fprintf(stderr, "kpkg: cannot create database staging entry %s\n", stg);
		return 0;
	}
	snprintf(path, sizeof path, "%s/files", stg);
	if (!write_list(path, files, nf)) goto fail;
	snprintf(path, sizeof path, "%s/dirs", stg);
	if (!write_list(path, dirs, nd)) goto fail;
	snprintf(path, sizeof path, "%s/meta", stg);
	if (!write_meta(path, r, explicit)) goto fail;
	snprintf(path, sizeof path, "%s/etcsums", stg);
	if (image && !write_etc_sums(path, image, files, nf)) goto fail;
	if (fsync_dir(stg) != 0) {
		fprintf(stderr, "kpkg: cannot sync %s: %s\n", stg, strerror(errno));
		goto fail;
	}
	snprintf(up, sizeof up, "%s", parent);
	while (strlen(up) > strlen(INSTALLED)) {
		if (fsync_dir(up) != 0) {
			fprintf(stderr, "kpkg: cannot sync %s: %s\n", up, strerror(errno));
			goto fail;
		}
		slash = strrchr(up, '/');
		if (!slash) break;
		*slash = 0;
	}
	if (fsync_dir(INSTALLED) != 0) {
		fprintf(stderr, "kpkg: cannot sync %s: %s\n", INSTALLED, strerror(errno));
		goto fail;
	}
	return 1;
fail:
	rm_tree(stg);
	return 0;
}
int db_publish(const char *cat, const char *name, const char *ver)
{
	char parent[BUF], fin[BUF + 64], stg[BUF + 64], old[BUF + 64];
	db_entry_paths(cat, name, ver, parent, fin, stg, old, sizeof parent);
	if (!is_dir(stg)) {
		if (!db_entry_complete(fin)) return 0;
		rm_tree(old);
		return 1;
	}
	if (!db_entry_complete(stg)) return 0;
	if (is_dir(fin)) {
		rm_tree(old);
		if (rename(fin, old) != 0) {
			fprintf(stderr, "kpkg: cannot replace database entry %s: %s\n", fin, strerror(errno));
			return 0;
		}
	}
	if (rename(stg, fin) != 0) {
		fprintf(stderr, "kpkg: cannot publish database entry %s: %s\n", fin, strerror(errno));
		if (is_dir(old) && !is_dir(fin)) rename(old, fin);
		return 0;
	}
	if (fsync_dir(parent) != 0) {
		fprintf(stderr, "kpkg: cannot sync %s: %s\n", parent, strerror(errno));
		if (rename(fin, stg) != 0) {
			fprintf(stderr, "kpkg: warning: cannot undo the publish of %s: %s, keeping the new entry\n", fin, strerror(errno));
			rm_tree(old);
			return 1;
		}
		if (is_dir(old) && rename(old, fin) != 0) {
			fprintf(stderr, "kpkg: error: cannot restore the previous database entry %s from %s: %s\n", fin, old, strerror(errno));
			rename(stg, fin);
			return 1;
		}
		fsync_dir(parent);
		return 0;
	}
	rm_tree(old);
	return 1;
}
void db_discard_stage(const char *cat, const char *name, const char *ver)
{
	char parent[BUF], fin[BUF + 64], stg[BUF + 64], old[BUF + 64];
	db_entry_paths(cat, name, ver, parent, fin, stg, old, sizeof parent);
	rm_tree(stg);
	if (is_dir(old)) {
		if (!is_dir(fin)) {
			if (rename(old, fin) != 0) fprintf(stderr, "kpkg: warning: cannot restore %s: %s\n", fin, strerror(errno));
		} else {
			rm_tree(old);
		}
	}
	if (fsync_dir(parent) != 0 && errno != ENOENT) fprintf(stderr, "kpkg: warning: cannot sync %s: %s\n", parent, strerror(errno));
}
int db_stale_scan(int fix)
{
	struct dirent **cats, **names = NULL, **vers = NULL;
	int nc, nn, nv, i, j, k, found = 0;
	char dir[BUF], ent[BUF + 320], ver[256];
	nc = scandir(INSTALLED, &cats, NULL, alphasort);
	if (nc < 0) return 0;
	for (i = 0; i < nc; i++) {
		if (cats[i]->d_name[0] == '.') {
			free(cats[i]);
			continue;
		}
		snprintf(dir, sizeof dir, "%s/%s", INSTALLED, cats[i]->d_name);
		nn = scandir(dir, &names, NULL, alphasort);
		for (j = 0; j < nn; j++) {
			if (names[j]->d_name[0] == '.') {
				free(names[j]);
				continue;
			}
			snprintf(dir, sizeof dir, "%s/%s/%s", INSTALLED, cats[i]->d_name, names[j]->d_name);
			nv = scandir(dir, &vers, NULL, alphasort);
			for (k = 0; k < nv; k++) {
				if (!strncmp(vers[k]->d_name, ".stg-", 5) || !strncmp(vers[k]->d_name, ".old-", 5)) {
					found++;
					snprintf(ver, sizeof ver, "%s", vers[k]->d_name + 5);
					snprintf(ent, sizeof ent, "%s/%s", dir, vers[k]->d_name);
					if (fix) {
						db_discard_stage(cats[i]->d_name, names[j]->d_name, ver);
						fprintf(stderr, "kpkg: removed the leftover database entry %s\n", ent);
					} else {
						fprintf(stderr, "kpkg: warning: leftover database entry %s, run kpkg doctor --fix\n", ent);
					}
				}
				free(vers[k]);
			}
			if (nv >= 0) free(vers);
			free(names[j]);
		}
		if (nn >= 0) free(names);
		free(cats[i]);
	}
	free(cats);
	return found;
}
int db_record(const struct recipe *r, char **files, int nf, char **dirs, int nd, int explicit)
{
	if (!db_stage(r, files, nf, dirs, nd, explicit, NULL)) return 0;
	return db_publish(r->category, r->name, r->version);
}
static int depth_cmp(const void *a, const void *b)
{
	const char *x = *(const char *const *)a;
	const char *y = *(const char *const *)b;
	int dx = 0, dy = 0;
	const char *p;
	for (p = x; *p; p++)
		if (*p == '/') dx++;
	for (p = y; *p; p++)
		if (*p == '/') dy++;
	if (dx != dy) return dy - dx;
	return strcmp(y, x);
}
static int rel_path_ok(const char *s)
{
	if (!*s || *s == '/' || strstr(s, "..")) return 0;
	return 1;
}
int db_remove(const char *cat, const char *name, const char *ver, char **keep, int nkeep, int force)
{
	char dir[BUF], path[BUF + 32], full[BUF + 256], parent[BUF];
	char **files, **dirs, **failed = NULL;
	int nf, nd, i, removed = 0, nfail = 0;
	snprintf(dir, sizeof dir, "%s/%s/%s/%s", INSTALLED, cat, name, ver);
	snprintf(path, sizeof path, "%s/files", dir);
	if (!exists(path) && !force) {
		fprintf(stderr, "kpkg: the file list of %s/%s-%s is missing in the database, rerun with --force to drop the record\n", cat, name, ver);
		return 0;
	}
	files = db_read_list(path, &nf);
	snprintf(path, sizeof path, "%s/dirs", dir);
	dirs = db_read_list(path, &nd);
	for (i = 0; i < nf; i++) {
		if (keep && list_has(keep, nkeep, files[i])) continue;
		if (!rel_path_ok(files[i])) continue;
		if (snprintf(full, sizeof full, "/%s", files[i]) >= (int)sizeof full) continue;
		if (!keep && !strncmp(files[i], "etc/", 4) && etc_modified(dir, files[i], full)) {
			printf("kpkg: kept modified %s\n", full);
			continue;
		}
		if (unlink(full) == 0) removed++;
		else if (errno != ENOENT) {
			list_add(&failed, &nfail, full);
			fprintf(stderr, "kpkg: cannot remove %s: %s\n", full, strerror(errno));
		}
	}
	if (nd > 0) {
		qsort(dirs, (size_t)nd, sizeof *dirs, depth_cmp);
		for (i = 0; i < nd; i++) {
			if (!rel_path_ok(dirs[i])) continue;
			if (snprintf(full, sizeof full, "/%s", dirs[i]) >= (int)sizeof full) continue;
			if (rmdir(full) != 0 && errno != ENOENT && errno != ENOTEMPTY && errno != EBUSY)
				fprintf(stderr, "kpkg: warning: cannot remove directory %s: %s\n", full, strerror(errno));
		}
	}
	list_free(files, nf);
	list_free(dirs, nd);
	if (nfail) {
		fprintf(stderr, "kpkg: %d file(s) of %s/%s-%s could not be removed:\n", nfail, cat, name, ver);
		for (i = 0; i < nfail; i++) fprintf(stderr, "  %s\n", failed[i]);
		list_free(failed, nfail);
		if (!force) {
			fprintf(stderr, "kpkg: the database record of %s/%s-%s is kept, fix the files and rerun, or use --force to drop the record\n", cat, name, ver);
			return 0;
		}
		fputs("kpkg: dropping the record anyway (--force)\n", stderr);
	}
	rm_tree(dir);
	if (exists(dir)) {
		fprintf(stderr, "kpkg: cannot delete the database entry %s\n", dir);
		return 0;
	}
	snprintf(parent, sizeof parent, "%s/%s/%s", INSTALLED, cat, name);
	if (rmdir(parent) != 0 && errno != ENOTEMPTY && errno != ENOENT)
		fprintf(stderr, "kpkg: warning: cannot remove %s: %s\n", parent, strerror(errno));
	if (fsync_dir(INSTALLED) != 0 && errno != ENOENT) fprintf(stderr, "kpkg: warning: cannot sync %s: %s\n", INSTALLED, strerror(errno));
	printf("kpkg: removed %s/%s-%s (%d files)\n", cat, name, ver, removed);
	return 1;
}
int db_verify_integrity(void)
{
	struct db_pkg *all;
	int n, i, k, nf, errs = 0, warned = 0;
	char dir[BUF], path[BUF + 32], val[256], full[BUF + 256], **files, **w;
	DIR *d;
	struct dirent *e;
	struct stat st;
	n = db_all(&all);
	for (i = 0; i < n; i++) {
		snprintf(dir, sizeof dir, "%s/%s/%s/%s", INSTALLED, all[i].category, all[i].name, all[i].version);
		if (!meta_get(dir, "name", val, sizeof val) || strcmp(val, all[i].name) || !meta_get(dir, "version", val, sizeof val) || strcmp(val, all[i].version)) {
			fprintf(stderr, "kpkg: database: %s/%s-%s has a missing or mismatched meta file\n", all[i].category, all[i].name, all[i].version);
			errs++;
			continue;
		}
		snprintf(path, sizeof path, "%s/files", dir);
		if (!exists(path)) {
			fprintf(stderr, "kpkg: database: %s/%s-%s has no file list\n", all[i].category, all[i].name, all[i].version);
			errs++;
			continue;
		}
		d = opendir(dir);
		while (d && (e = readdir(d))) {
			if (strlen(e->d_name) > 4 && !strcmp(e->d_name + strlen(e->d_name) - 4, ".tmp")) {
				fprintf(stderr, "kpkg: warning: stray file %s/%s\n", dir, e->d_name);
				warned++;
			}
		}
		if (d) closedir(d);
		files = db_read_list(path, &nf);
		for (k = 0; k < nf && warned < 20; k++) {
			if (!rel_path_ok(files[k]) || snprintf(full, sizeof full, "/%s", files[k]) >= (int)sizeof full) continue;
			if (lstat(full, &st) != 0 && errno == ENOENT && strncmp(files[k], "etc/", 4)) {
				fprintf(stderr, "kpkg: warning: %s/%s-%s lists %s, which is missing\n", all[i].category, all[i].name, all[i].version, full);
				warned++;
			}
		}
		list_free(files, nf);
	}
	free(all);
	db_stale_scan(0);
	w = db_read_list(WORLD, &nf);
	for (k = 0; k < nf; k++) {
		snprintf(dir, sizeof dir, "%s/%s", INSTALLED, w[k]);
		if (!is_dir(dir)) fprintf(stderr, "kpkg: warning: world lists %s, which is not installed\n", w[k]);
	}
	list_free(w, nf);
	if (errs) fprintf(stderr, "kpkg: database integrity check found %d problem(s), run kpkg doctor\n", errs);
	return errs;
}
int db_reverse_deps(const char *name, char ***out)
{
	struct db_pkg *all;
	int n, i, j, nd, nr = 0;
	char **deps = NULL, key[260], depname[160], dir[BUF], val[2048], *slash;
	*out = NULL;
	n = db_all(&all);
	for (i = 0; i < n; i++) {
		if (!strcmp(all[i].name, name)) continue;
		snprintf(dir, sizeof dir, "%s/%s/%s/%s", INSTALLED, all[i].category, all[i].name, all[i].version);
		nd = 0;
		if (meta_get(dir, "depend", val, sizeof val)) dep_split(val, &deps, &nd);
		if (meta_get(dir, "rdepend", val, sizeof val)) dep_split(val, &deps, &nd);
		for (j = 0; j < nd; j++) {
			slash = strchr(deps[j], '/');
			snprintf(depname, sizeof depname, "%s", slash ? slash + 1 : deps[j]);
			if (!strcmp(depname, name)) {
				snprintf(key, sizeof key, "%s/%s", all[i].category, all[i].name);
				if (!list_has(*out, nr, key)) list_add(out, &nr, key);
				break;
			}
		}
		list_free(deps, nd);
		deps = NULL;
	}
	free(all);
	return nr;
}
static char **world_read(int *n)
{
	return db_read_list(WORLD, n);
}
static void world_write(char **v, int n)
{
	if (!write_list(WORLD, v, n)) fprintf(stderr, "kpkg: warning: the world file %s was not updated\n", WORLD);
}
int world_has(const char *cat, const char *name)
{
	char key[260], **v;
	int n, has;
	snprintf(key, sizeof key, "%s/%s", cat, name);
	v = world_read(&n);
	has = list_has(v, n, key);
	list_free(v, n);
	return has;
}
void world_add(const char *cat, const char *name)
{
	char key[260], **v;
	int n;
	snprintf(key, sizeof key, "%s/%s", cat, name);
	v = world_read(&n);
	if (!list_has(v, n, key)) list_add(&v, &n, key);
	world_write(v, n);
	list_free(v, n);
}
void world_del(const char *cat, const char *name)
{
	char key[260], **v;
	int n, i, j = 0;
	snprintf(key, sizeof key, "%s/%s", cat, name);
	v = world_read(&n);
	for (i = 0; i < n; i++) {
		if (strcmp(v[i], key)) v[j++] = v[i];
		else free(v[i]);
	}
	world_write(v, j);
	list_free(v, j);
}
