#ifndef KPKG_H
#define KPKG_H
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <dirent.h>
#include <fcntl.h>
#include <ctype.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <signal.h>
#ifndef CONF
#define CONF "/etc/kpkg/kpkg.conf"
#endif
#ifndef USERCONF
#define USERCONF "/etc/kpkg/config.kpkg"
#endif
#ifndef LOCKFILE
#define LOCKFILE "/run/kpkg.lock"
#endif
#ifndef DBDIR
#define DBDIR "/var/db/kpkg"
#endif
#ifndef RECIPES_PUBKEY
#define RECIPES_PUBKEY "/etc/kpkg/recipes.pub"
#endif
#ifndef PUBKEY
#define PUBKEY "/etc/kpkg/kryonux.pub"
#endif
#ifndef JOURNALDIR
#define JOURNALDIR "/var/lib/kpkg"
#endif
#ifndef REPOSCONF
#define REPOSCONF "/etc/kpkg/repos.conf"
#endif
#ifndef BINHOST_PUBKEY
#define BINHOST_PUBKEY "/etc/kpkg/binhost.pub"
#define BINFILES_URL "https://github.com/wh1laye/kpkg-recipes/releases/download/binpkgs"
#define BINREPO_URL "https://raw.githubusercontent.com/wh1laye/kpkg-recipes/master"
#endif
#ifndef PKGOPTS
#define PKGOPTS "/etc/kpkg/package.kpkg"
#endif
#define JOURNAL JOURNALDIR "/txn.journal"
#define BACKUPDIR JOURNALDIR "/backup"
#define INSTALLED DBDIR "/installed"
#define WORLD DBDIR "/world"
#define UPD_REPO "wh1laye/Kryonux"
#define UPD_BRANCH "main"
#define UPD_TAG "kpkg-latest"
#define UPD_ASSET "kpkg-src.tar.gz"
#define RECIPES_URL "https://github.com/wh1laye/kpkg-recipes/releases/download/recipes-latest/kpkg-recipes.tar.gz"
#define MAXPLAN 512
#define MAXPHASE 65536
#define BUF 1024
struct phase { char name[32]; char *body; };
struct recipe {
	char category[128]; char name[128]; char version[64];
	char description[512]; char homepage[256]; char license[128]; char slot[32];
	char src_uri[2048]; char sha256[1024]; char depend[4096]; char rdepend[4096]; char build_flags[2048]; char unknown[64];
	char dir[BUF]; struct phase phases[8]; int nphases; int root_install;
};
struct jr { char state[16]; char cat[128]; char name[128]; char newver[64]; char oldver[64]; char dir[BUF]; };
struct db_pkg { char category[128]; char name[128]; char version[64]; int explicit; };
extern const char *cp_version;
extern char repo[256]; extern char distdir[256]; extern char workdir[256]; extern char recipes_url[512];
extern int jobs; extern int keep_workdir; extern int allow_host; extern int sn_keep; extern int lock_fd;
extern char cfg_cflags[512]; extern char cfg_cxxflags[512]; extern char cfg_ldflags[512];
extern int cfg_network_sandbox; extern int cfg_strict_sandbox; extern int cfg_install_root_fallback; extern char cfg_build_user[64]; extern int cfg_allow_root_build; extern int cfg_nice; extern int cfg_ask; extern int cfg_min_battery; extern int cfg_config_loaded;
extern volatile pid_t child_pgrp; extern char cfg_weak_note[256];
int acquire_lock(void); void release_lock(void);
void txn_begin(const char *what); void txn_end(void); int txn_interrupted(char *what, size_t n);
void crit_begin(void); void crit_end(void); int power_ok(void); void lock_signals(void);
void *xcalloc(size_t n, size_t m); void *xrealloc(void *p, size_t n); char *xstrdup(const char *s);
int run(char *const av[]);
void die_with_parent(pid_t parent);
int capture(char *const av[], char *out, size_t n);
char *trim(char *s); int exists(const char *p); int is_dir(const char *p);
int mkdirs(const char *path); int safe_dir(const char *p); void rm_tree(const char *path);
void loadconf(void); int flags_ok(const char *v); void osid(char *out, size_t n); int host_allowed(char *id, size_t n);
int host_ok(void); int need_root(void); int have(const char *cmd);
int fetch(const char *url, const char *out); extern int use_color; const char *C(char k); void ui_init(void); int vercmp(const char *a, const char *b);
void list_add(char ***v, int *n, const char *s); void list_free(char **v, int n); int list_has(char **v, int n, const char *s);
void recipe_init(struct recipe *r); void recipe_free(struct recipe *r);
int recipe_load(const char *path, struct recipe *r); const char *recipe_phase(const struct recipe *r, const char *name);
void recipe_expand(struct recipe *r);
extern char recipe_local[PATH_MAX]; extern char recipe_local_name[128]; extern char recipe_local_ver[64];
int recipe_lint(const char *path); int recipe_ver_ok(const char *s);
int recipe_path(const char *cat, const char *name, const char *ver, char *out, size_t n);
int recipe_best(const char *cat, const char *name, char *ver, size_t n);
int tree_categories(char ***out);
int repo_roots(char ***out);
const char *pkg_root(const char *cat, const char *name);
int cmd_repos(void);
extern char cfg_binhost[512]; extern char cfg_binhost_key[256]; int binhost_url_ok(const char *u);
extern char binpkgdir[256]; extern int cfg_binpkgs; extern int opt_nobinpkg; extern char cfg_extra_build_flags[512];
int binpkg_key(const struct recipe *r, char *key); int binpkg_use(const struct recipe *r, const char *key, const char *image);
void binpkg_store(const struct recipe *r, const char *key, const char *image);
extern int opt_bin; extern char cfg_binrepo[512]; extern char cfg_binfiles[512];
void binpkg_require(const char *catname); int binpkg_required(const char *cat, const char *name); int binpkg_available(const struct recipe *r, int fetch); int cmd_binkey(int argc, char **argv);
int cmd_binpkgs(int argc, char **argv); void pkgopts_apply(const char *cat, const char *name); void pkgopts_restore(void);
extern char foreign_image[BUF]; extern struct recipe foreign_recipe;
int foreign_is(const char *arg); int foreign_install(const char *path, int pretend, int yes, int force);
int cmd_deptree(int argc, char **argv); int cmd_revdeps(int argc, char **argv);
int resolve_name(const char *arg, char *cat, size_t cn, char *name, size_t nn, char *ver, size_t vn);
int resolve_dep(const char *token, char *cat, size_t cn, char *name, size_t nn, char *ver, size_t vn);
void dep_split(const char *deps, char ***out, int *n); int ensure_tree(void);
int db_installed_version(const char *cat, const char *name, char *ver, size_t n);
int db_find_installed(const char *name, char *cat, size_t cn, char *ver, size_t vn);
int db_all(struct db_pkg **out);
int db_record(const struct recipe *r, char **files, int nf, char **dirs, int nd, int explicit);
int db_stage(const struct recipe *r, char **files, int nf, char **dirs, int nd, int explicit, const char *image);
int db_publish(const char *cat, const char *name, const char *ver);
void db_discard_stage(const char *cat, const char *name, const char *ver);
int db_entry_complete(const char *dir);
int db_stale_scan(int fix);
int db_remove(const char *cat, const char *name, const char *ver, char **keep, int nkeep, int force);
int db_verify_integrity(void);
FILE *atomic_open(const char *path, char *tmp, size_t n);
int atomic_commit(FILE *f, const char *tmp, const char *path);
int fsync_dir(const char *path);
int jr_write(const struct jr *j); int jr_read(struct jr *j); void jr_clear(void);
int txn_recover(void); int check_free_space(unsigned long long root_need, unsigned long long tmp_need);
extern int opt_overwrite;
int db_reverse_deps(const char *name, char ***out);
char **db_read_list(const char *path, int *n);
int db_explicit(const char *cat, const char *name, const char *ver);
int world_has(const char *cat, const char *name); void world_add(const char *cat, const char *name); void world_del(const char *cat, const char *name);
int pkg_build_install(const char *cat, const char *name, const char *ver, int explicit, int force);
void ownership_free(void);
const char *pkg_owner_of(const char *relpath);
int cmd_sync(void); int cmd_sync_file(const char *file); int cmd_install(int argc, char **argv); int cmd_remove(int argc, char **argv);
int cmd_upgrade(int argc, char **argv); int cmd_clean(int argc, char **argv);
int cmd_search(int argc, char **argv); int cmd_info(int argc, char **argv); int cmd_list(void);
int cmd_files(int argc, char **argv); int cmd_owns(int argc, char **argv);
int cmd_lint(int argc, char **argv); int cmd_check(int argc, char **argv); int cmd_hold(int argc, char **argv, int add); int cmd_checksum(int argc, char **argv); int cmd_doctor(int argc, char **argv); int cmd_fix(void);
int doctor_deep(int fix); int boot_kind(const char *cat, const char *name); int boot_kernel_ok(const char *root, int verbose); int boot_conf_ok(const char *root, int verbose);
int image_perms_ok(const char *root, uid_t owner, int strict_owner); int sn_check(int *total, int *broken); int cmd_self_rollback(int argc, char **argv);
int root_btrfs(char *dev, size_t n); int sn_is_name(const char *s); int sn_label_ok(const char *s);
int top_mount(void); void top_umount(void); int sn_names(const char *dir, char ***out);
void sn_prune(const char *dir); void sn_stamp(char *out, size_t n, int full);
int sn_create(const char *label); int sn_auto(void); int sn_list(void);
int sn_remove(const char *name); int sn_rollback(const char *name);
int cmd_snapshot(int argc, char **argv); int cmd_snapshots(void); int cmd_snapshot_rm(int argc, char **argv); int cmd_rollback(int argc, char **argv);
int safe_id(const char *s); int ver_ok(const char *s); int remote_ver(const char *dir, char *out, size_t n);
int verify_sig(const char *file, const char *sig); int verify_sig_with(const char *key, const char *file, const char *sig); int cmd_update(int argc, char **argv); void usage(void);
#endif
