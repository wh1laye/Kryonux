#!/bin/bash
# Destructive scenarios for kpkg. Everything runs in a private mount namespace: /usr/local and /etc are
# overlays whose changes are thrown away, the database, journal and build tree live in a temporary
# directory, so the host is not touched. Needs root; without it (or without unshare) the tests are skipped.
set -u

HERE=$(cd "$(dirname "$0")" && pwd)
ARGS=()
for a in "$@"; do
  if [ "$a" = "--require-stress" ]; then KPKG_REQUIRE_STRESS=1; else ARGS+=("$a"); fi
done
export KPKG_REQUIRE_STRESS=${KPKG_REQUIRE_STRESS:-0}
SRC=${ARGS[0]:-$(dirname "$HERE")/kpkg}
[ -f "$SRC/kpkg.c" ] || { printf 'no kpkg sources in %s\n' "$SRC" >&2; exit 1; }

skip_all() {
  if [ "$KPKG_REQUIRE_STRESS" = 1 ]; then
    printf 'FAIL  kpkg stress tests are required but were skipped: %s\n' "$1"
    printf '\nkpkg stress: 0 passed, 1 failed (required scenarios skipped)\n'
    exit 1
  fi
  printf 'SKIP  %s\n' "$1"
  printf '\nkpkg stress: 0 passed, 0 failed (skipped)\n'
  exit 0
}

if [ -z "${KPKG_STRESS_INNER:-}" ]; then
  if [ "$(id -u)" != 0 ] || ! unshare -m true >/dev/null 2>&1; then
    skip_all "kpkg stress tests need root and a mount namespace"
  fi
  KPKG_STRESS_INNER=1 exec unshare -m --propagation private bash "$0" "${ARGS[@]}"
fi

T=$(mktemp -d /tmp/kpkg-stress.XXXXXX)
P=$(mktemp -d /var/tmp/kpkg-stress-probe.XXXXXX)
trap 'umount "$T/ov" 2>/dev/null; rm -rf "$T" "$P"' EXIT
chmod 755 "$T"   # mktemp makes it 0700; the unprivileged build user has to traverse it to reach the work tree
mkdir -p "$T/db" "$T/tree" "$T/src" "$T/work" "$T/dist" "$T/rec" "$T/ov" "$T/pkg/s-1.0"

mount -t tmpfs tmpfs "$T/ov" || skip_all "cannot mount a tmpfs"
for d in /usr/local /etc; do
  n=$(echo "$d" | tr / _)
  mkdir -p "$d" "$T/ov/u$n" "$T/ov/w$n"
  mount -t overlay overlay -o "lowerdir=$d,upperdir=$T/ov/u$n,workdir=$T/ov/w$n" "$d" || skip_all "cannot mount an overlay on $d"
done

cat > "$T/kpkg.conf" <<CONF
repo=$T/tree
distdir=$T/dist
workdir=$T/work
jobs=2
snapshots=0
CONF
: > "$T/config.kpkg"

cp "$SRC"/*.c "$SRC"/*.h "$T/"
gcc -O2 -std=gnu17 -Wall -Wextra -Wsign-conversion -Wformat=2 -Wno-format-truncation \
  -fstack-protector-strong -fPIE -D_FORTIFY_SOURCE=3 ${KPKG_TEST_CFLAGS:-} \
  -DCONF="\"$T/kpkg.conf\"" -DUSERCONF="\"$T/config.kpkg\"" -DDBDIR="\"$T/db\"" -DJOURNALDIR="\"$T/jr\"" -DLOCKFILE="\"$T/lock\"" -DHOLDFILE="\"$T/hold\"" \
  -pie -Wl,-z,relro,-z,now -o "$T/kpkg" \
  "$T"/kpkg.c "$T"/util.c "$T"/lock.c "$T"/recipe.c "$T"/db.c "$T"/build.c "$T"/cmds.c "$T"/snap.c "$T"/update.c "$T"/check.c "$T"/binpkg.c "$T"/foreign.c || { echo "FAIL  stress-build"; exit 1; }

K=$T/kpkg
export KPKG_FORCE=1
if ! id kpkg-build >/dev/null 2>&1; then export KPKG_ALLOW_ROOT_BUILD=1; fi
SBX=""
if ! unshare -n true >/dev/null 2>&1; then SBX=--no-strict-sandbox; fi
# the same build flags for every kpkg call: root build allowed, sandbox only as strict as the host permits
BF="--allow-root-build${SBX:+ $SBX}"

mkdir -p "$T/tree/libs/stresslib/stresslib-1.0"
printf 'PACKAGE=stresslib\nVERSION=1.0\nDESCRIPTION="Placeholder so the recipe tree is not empty"\nLICENSE="MIT"\n' > "$T/tree/libs/stresslib/stresslib-1.0/stresslib-1.0.kpkg"
echo data > "$T/pkg/s-1.0/README"
tar -czf "$T/src/s-1.0.tar.gz" -C "$T/pkg" s-1.0
SUM=$(sha256sum "$T/src/s-1.0.tar.gz" | awk '{print $1}')

pass=0; fail=0
ok() { printf 'PASS  %s\n' "$1"; pass=$((pass+1)); }
bad() { printf 'FAIL  %s\n' "$1"; fail=$((fail+1)); [ -f "$T/out" ] && tail -n 12 "$T/out"; }
skipped() {
  if [ "$KPKG_REQUIRE_STRESS" = 1 ]; then bad "$1 (required in this run)"; else printf 'SKIP  %s\n' "$1"; fi
}
cond() { if eval "$2"; then ok "$1"; else bad "$1"; fi; }
run() { "$K" $BF "$@" >"$T/out" 2>&1; echo $?; }
has() { grep -qF -- "$1" "$T/out"; }

# mkrec name version "function definitions"
mkrec() {
  local body=${3//@T@/$T}; body=${body//@P@/$P}
  cat > "$T/rec/$1-$2.kpkg" <<REC
PACKAGE=$1
VERSION=$2
DESCRIPTION="Stress test package"
LICENSE="MIT"
SRC_URI="$T/src/s-1.0.tar.gz"
SHA256="$SUM"
REC
  printf '%s\n' "$body" >> "$T/rec/$1-$2.kpkg"
}
dbsum() { (cd "$T/db" && find . -type f -print0 | sort -z | xargs -0 sha256sum 2>/dev/null | sha256sum); }
wait_for() { local i; for i in $(seq 1 600); do compgen -G "$1" >/dev/null && return 0; sleep 0.1; done; return 1; }

# the state after every scenario: list works, the database is sound, no unfinished transaction
consistent() {
  local c
  c=$(run list)
  [ "$c" = 0 ] || { bad "$1: kpkg list works afterwards"; return; }
  c=$(run doctor)
  if grep -Eq 'package database +ok' "$T/out" && grep -Eq 'txn.journal +none' "$T/out" && ! grep -q 'unfinished transaction' "$T/out"; then
    ok "$1: doctor and list are clean afterwards"
  else
    bad "$1: doctor reports a damaged database or a pending transaction"
  fi
}

INSTALL_BODY='install() {
  mkdir -p "$DESTDIR/usr/local/stress/@N@"
  echo @V@ > "$DESTDIR/usr/local/stress/@N@/ver"
  echo f2 > "$DESTDIR/usr/local/stress/@N@/f2"
  echo f3 > "$DESTDIR/usr/local/stress/@N@/f3"
}'
simple() { mkrec "$1" "$2" "$(printf '%s' "$INSTALL_BODY" | sed "s/@N@/$1/g; s/@V@/$2/g")${3:+
$3}"; }

# 1) install killed while the files are being applied
simple kill1 1.0 'post_install() {
  touch @T@/marker1
  sleep 300
}'
setsid "$K" $BF install -y "$T/rec/kill1-1.0.kpkg" >"$T/out1" 2>&1 &
KP=$!
if wait_for "$T/marker1"; then
  kill -KILL -- "-$KP" 2>/dev/null
  wait "$KP" 2>/dev/null
  cond "1 killed install: the files were already applied (the window was hit)" '[ -f /usr/local/stress/kill1/ver ] && grep -q "state=applying" "$T/jr/txn.journal"'
  c=$(run clean -p)
  cond "1 killed install: the next command recovers the transaction" '[ "$c" = 0 ] && has "recovering the interrupted transaction"'
  cond "1 killed install: new files are gone, journal removed" '[ ! -e /usr/local/stress/kill1/ver ] && [ ! -e "$T/jr/txn.journal" ]'
  c=$(run list)
  cond "1 killed install: the package is not recorded" '! has kill1'
else
  kill -KILL -- "-$KP" 2>/dev/null; wait "$KP" 2>/dev/null
  bad "1 killed install: the install never reached pkg_postinst"; sed -n '1,10p' "$T/out1"
fi
consistent "1"

# 2) not enough free space on /var/tmp
simple space1 1.0
mkdir -p /var/tmp
B=$(dbsum)
if mount -t tmpfs -o size=2m tmpfs /var/tmp 2>/dev/null; then
  c=$(run install -y "$T/rec/space1-1.0.kpkg")
  umount /var/tmp
  cond "2 low disk space: a clear error and a failed exit code" '[ "$c" != 0 ] && has "not enough free space"'
  cond "2 low disk space: nothing installed, database untouched" '[ ! -e /usr/local/stress/space1/ver ] && [ "$(dbsum)" = "$B" ]'
else
  skipped "2 low disk space: cannot mount a small tmpfs on /var/tmp"
fi
consistent "2"

# 3) the same file in two packages
mkrec conf-a 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress"
  echo A > "$DESTDIR/usr/local/stress/shared.txt"
}'
mkrec conf-b 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress"
  echo B > "$DESTDIR/usr/local/stress/shared.txt"
}'
c=$(run install -y "$T/rec/conf-a-1.0.kpkg")
cond "3 file conflict: the first package installs" '[ "$c" = 0 ] && [ "$(cat /usr/local/stress/shared.txt)" = A ]'
c=$(run install -y "$T/rec/conf-b-1.0.kpkg")
cond "3 file conflict: the second package is refused" '[ "$c" != 0 ] && has "file conflicts detected"'
cond "3 file conflict: the file was not overwritten" '[ "$(cat /usr/local/stress/shared.txt)" = A ]'
c=$(run list)
cond "3 file conflict: only the first package is recorded" 'has conf-a && ! has conf-b'
consistent "3"

# 4) damaged database metadata
simple meta1 1.0
c=$(run install -y "$T/rec/meta1-1.0.kpkg")
M=$T/db/installed/local/meta1/1.0/meta
if [ "$c" = 0 ] && [ -f "$M" ]; then
  cp -p "$M" "$T/meta.good"
  printf 'garbage\n' > "$M"
  c=$(run doctor)
  cond "4 damaged meta: doctor finds it" '[ "$c" != 0 ] && has "meta file" && grep -Eq "package database +PROBLEMS" "$T/out"'
  cp -p "$T/meta.good" "$M"
else
  bad "4 damaged meta: the test package did not install"
fi
consistent "4"
run remove -y meta1 >/dev/null

# 5) failed build
mkrec buildfail 1.0 'src_compile() {
  return 1
}
src_install() {
  mkdir -p "$DESTDIR/usr/local/stress/buildfail"
  echo x > "$DESTDIR/usr/local/stress/buildfail/ver"
}'
c=$(run install -y "$T/rec/buildfail-1.0.kpkg")
cond "5 failed build: a failed exit code and a message" '[ "$c" != 0 ] && has "build failed"'
c=$(run list)
cond "5 failed build: not in kpkg list, no files installed" '! has buildfail && [ ! -e /usr/local/stress/buildfail/ver ]'
cond "5 failed build: no journal or transaction left" '[ ! -e "$T/jr/txn.journal" ] && [ ! -e "$T/db/.transaction" ]'
c=$(run clean -y)
cond "5 failed build: kpkg clean empties the build tree" '[ -z "$(find "$T/work" -mindepth 1 2>/dev/null | head -1)" ]'
consistent "5"

# 6) the file system refuses to delete a file during remove
simple rm1 1.0
c=$(run install -y "$T/rec/rm1-1.0.kpkg")
if [ "$c" = 0 ]; then
  rm -f /usr/local/stress/rm1/f3
  mkdir -p /usr/local/stress/rm1/f3
  echo keep > /usr/local/stress/rm1/f3/inner
  c=$(run remove -y rm1)
  cond "6 failed removal: reported, the database record is kept" '[ "$c" != 0 ] && has "could not be removed" && has "record of local/rm1-1.0 is kept"'
  c=$(run list)
  cond "6 failed removal: the package is still listed" 'has rm1'
  rm -rf /usr/local/stress/rm1/f3
  echo f3 > /usr/local/stress/rm1/f3
  c=$(run remove -y rm1)
  cond "6 failed removal: after the fix remove finishes, files and record are gone" '[ "$c" = 0 ] && [ ! -e /usr/local/stress/rm1/ver ] && [ ! -d "$T/db/installed/local/rm1" ]'
else
  bad "6 failed removal: the test package did not install"
fi
consistent "6"

# 7) upgrade killed while the new files are being applied
mkrec up1 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/up1"
  echo old > "$DESTDIR/usr/local/stress/up1/ver"
}'
mkrec up1 2.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/up1"
  echo new > "$DESTDIR/usr/local/stress/up1/ver"
  echo new > "$DESTDIR/usr/local/stress/up1/only2"
}
post_install() {
  touch @T@/marker7
  sleep 300
}'
c=$(run install -y "$T/rec/up1-1.0.kpkg")
setsid "$K" $BF install -y "$T/rec/up1-2.0.kpkg" >"$T/out7" 2>&1 &
KP=$!
if [ "$c" = 0 ] && wait_for "$T/marker7"; then
  kill -KILL -- "-$KP" 2>/dev/null
  wait "$KP" 2>/dev/null
  cond "7 killed upgrade: the new files were already applied (the window was hit)" '[ "$(cat /usr/local/stress/up1/ver)" = new ]'
  c=$(run clean -p)
  cond "7 killed upgrade: the next command recovers" '[ "$c" = 0 ] && has "recovering the interrupted transaction"'
  cond "7 killed upgrade: the previous version is back, no partial files" '[ "$(cat /usr/local/stress/up1/ver)" = old ] && [ ! -e /usr/local/stress/up1/only2 ] && [ ! -e "$T/jr/txn.journal" ]'
  c=$(run list)
  cond "7 killed upgrade: the database still has version 1.0 only" 'has "up1" && has "1.0" && ! has "2.0"'
else
  kill -KILL -- "-$KP" 2>/dev/null; wait "$KP" 2>/dev/null
  bad "7 killed upgrade: the upgrade never reached pkg_postinst"; sed -n '1,10p' "$T/out7"
fi
consistent "7"
run remove -y up1 >/dev/null

# 8) a build phase cannot write outside its work directory
mkrec esc1 1.0 'build() {
  echo x > @P@/escape
}
install() {
  mkdir -p "$DESTDIR/usr/local/stress/esc1"
  echo x > "$DESTDIR/usr/local/stress/esc1/ver"
}'
mkrec esc2 1.0 'build() {
  echo x > /usr/local/stress-escape
  echo x > /etc/stress-escape
}
install() {
  mkdir -p "$DESTDIR/usr/local/stress/esc2"
  echo x > "$DESTDIR/usr/local/stress/esc2/ver"
}'
if [ -n "$SBX" ]; then
  skipped "8 read-only namespace: the namespace sandbox is unavailable here"
else
  c=$(run install -y "$T/rec/esc1-1.0.kpkg")
  cond "8 read-only namespace: a write outside the work directory fails the build" '[ "$c" != 0 ] && [ ! -e "$P/escape" ]'
  c=$(run list)
  cond "8 read-only namespace: the package is not recorded" '! has esc1'
  run install -y "$T/rec/esc2-1.0.kpkg" >/dev/null
  if [ -e /usr/local/stress-escape ] || [ -e /etc/stress-escape ]; then
    bad "8 read-only namespace: separately mounted file systems stay writable during a build"
  else
    ok "8 read-only namespace: separately mounted file systems are read-only too"
  fi
  run remove -y esc2 >/dev/null
fi
consistent "8"

# 9) power loss between the database update and the final commit of txn.journal
PWD_DB=$T/db/installed/local/pw
jwrite() {
  mkdir -p "$T/jr/backup"
  printf 'state=%s\ncat=local\nname=pw\nnewver=%s\noldver=%s\ndir=%s\n' "$1" "$2" "$3" "$T/jr/backup/local-pw-$2" > "$T/jr/txn.journal"
}
mkrec pw 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/pw"
  echo old > "$DESTDIR/usr/local/stress/pw/ver"
}'
mkrec pw 2.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/pw"
  echo new > "$DESTDIR/usr/local/stress/pw/ver"
  echo new > "$DESTDIR/usr/local/stress/pw/only2"
}'
c=$(run install -y "$T/rec/pw-1.0.kpkg")
if [ "$c" = 0 ] && [ -f "$PWD_DB/1.0/meta" ]; then
  cp -a "$PWD_DB/1.0" "$T/pw1.saved"
  BK=$T/jr/backup/local-pw-2.0
  mkdir -p "$BK"
  printf 'usr/local/stress/pw/ver\n' > "$BK/files.list"
  printf 'usr/local/stress/pw/only2\n' > "$BK/created.list"
  tar -C / -cpf "$BK/files.tar" usr/local/stress/pw/ver
  echo new > /usr/local/stress/pw/ver
  echo new > /usr/local/stress/pw/only2
  mkdir -p "$PWD_DB/.stg-2.0"
  printf 'usr/local/stress/pw/ver\nusr/local/stress/pw/only2\n' > "$PWD_DB/.stg-2.0/files"
  printf 'usr/local/stress/pw\n' > "$PWD_DB/.stg-2.0/dirs"
  jwrite db_commit 2.0 1.0
  c=$(run clean -p)
  cond "9a power loss while the database entry is half written: recovery rolls everything back" '[ "$c" = 0 ] && has "recovering the interrupted transaction" && [ "$(cat /usr/local/stress/pw/ver)" = old ] && [ ! -e /usr/local/stress/pw/only2 ] && [ ! -e "$T/jr/txn.journal" ]'
  cond "9a power loss while the database entry is half written: no staging leftovers, no mixed state" '[ ! -e "$PWD_DB/.stg-2.0" ] && [ ! -d "$PWD_DB/2.0" ] && cmp -s "$PWD_DB/1.0/meta" "$T/pw1.saved/meta" && cmp -s "$PWD_DB/1.0/files" "$T/pw1.saved/files"'
  consistent "9a"

  rm -f "$T/jr/txn.journal"
  mkdir -p "$PWD_DB/.stg-2.0"
  printf 'usr/local/stress/pw/ver\n' > "$PWD_DB/.stg-2.0/files"
  printf 'usr/local/stress/pw\n' > "$PWD_DB/.stg-2.0/dirs"
  run doctor >/dev/null
  cond "9b leftover staging entry without a journal: doctor warns, the package is untouched" 'grep -q "leftover database entry" "$T/out" && [ -d "$PWD_DB/.stg-2.0" ] && [ -f "$PWD_DB/1.0/meta" ]'
  run doctor --fix >/dev/null
  cond "9b leftover staging entry without a journal: doctor --fix removes it" '[ ! -e "$PWD_DB/.stg-2.0" ] && [ -f "$PWD_DB/1.0/meta" ]'
  consistent "9b"

  c=$(run install -y "$T/rec/pw-2.0.kpkg")
  if [ "$c" = 0 ] && [ -f "$PWD_DB/2.0/meta" ] && [ ! -d "$PWD_DB/1.0" ]; then
    cp -a "$PWD_DB/2.0" "$T/pw2.saved"
    mkdir -p "$PWD_DB/.stg-2.0"
    cp -a "$T/pw2.saved/." "$PWD_DB/.stg-2.0/"
    printf 'garbage\n' > "$PWD_DB/.stg-2.0/meta"
    rm -f "$PWD_DB/.stg-2.0/dirs"
    jwrite db_commit 2.0 2.0
    mkdir -p "$T/jr/backup/local-pw-2.0"
    c=$(run clean -p)
    cond "9c power loss during a reinstall: the complete old entry survives untouched" '[ "$c" = 0 ] && has "recovering the interrupted transaction" && [ ! -e "$PWD_DB/.stg-2.0" ] && cmp -s "$PWD_DB/2.0/meta" "$T/pw2.saved/meta" && cmp -s "$PWD_DB/2.0/files" "$T/pw2.saved/files" && cmp -s "$PWD_DB/2.0/dirs" "$T/pw2.saved/dirs" && [ ! -e "$T/jr/txn.journal" ]'
    consistent "9c"

    rm -rf "$PWD_DB/2.0"
    cp -a "$T/pw1.saved" "$PWD_DB/1.0"
    mkdir -p "$PWD_DB/.stg-2.0"
    cp -a "$T/pw2.saved/." "$PWD_DB/.stg-2.0/"
    jwrite db_staged 2.0 1.0
    mkdir -p "$T/jr/backup/local-pw-2.0"
    c=$(run clean -p)
    cond "9d power loss after the staged entry is complete: recovery commits it and drops the old record" '[ "$c" = 0 ] && has "was completed" && [ -f "$PWD_DB/2.0/meta" ] && [ ! -d "$PWD_DB/1.0" ] && [ ! -e "$PWD_DB/.stg-2.0" ] && [ ! -e "$T/jr/txn.journal" ] && [ "$(cat /usr/local/stress/pw/ver)" = new ]'
    consistent "9d"
  else
    bad "9c power loss during a reinstall: the test package did not install"
  fi
else
  bad "9 power loss: the test package did not install"
fi
run remove -y pw >/dev/null

# 10) fsync of the database directory fails right after the staged entry was renamed into place
cat > "$T/failsync.c" <<'SHIM'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int fsync(int fd)
{
	static int (*real)(int);
	char link[64], path[4096];
	const char *dir = getenv("KPKG_FSYNC_DIR"), *stg = getenv("KPKG_FSYNC_STG"), *trig = getenv("KPKG_FSYNC_TRIGGER");
	ssize_t n;
	struct stat st;
	if (!real) real = (int (*)(int))dlsym(RTLD_NEXT, "fsync");
	if (dir && stg && trig && access(trig, F_OK) == 0 && access(stg, F_OK) != 0 && fstat(fd, &st) == 0 && S_ISDIR(st.st_mode)) {
		snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
		n = readlink(link, path, sizeof path - 1);
		if (n > 0) {
			path[n] = 0;
			if (!strcmp(path, dir)) {
				unlink(trig);
				errno = EIO;
				return -1;
			}
		}
	}
	return real(fd);
}
SHIM
if gcc -std=gnu17 -shared -fPIC -O2 -Wall -Wextra -o "$T/failsync.so" "$T/failsync.c" -ldl 2>"$T/shim.log"; then
  mkrec fs1 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/fs1"
  echo old > "$DESTDIR/usr/local/stress/fs1/ver"
}'
  FSDB=$T/db/installed/local/fs1
  failrun() {
    : > "$T/fs.trigger"
    ASAN_OPTIONS=verify_asan_link_order=0:detect_leaks=0 LD_PRELOAD="$T/failsync.so" KPKG_FSYNC_DIR="$FSDB" KPKG_FSYNC_STG="$FSDB/.stg-1.0" KPKG_FSYNC_TRIGGER="$T/fs.trigger" run "$@"
  }
  c=$(failrun install -y "$T/rec/fs1-1.0.kpkg")
  cond "10a failed directory sync on a new install: the install fails and is rolled back" '[ "$c" != 0 ] && has "cannot sync" && [ ! -e "$T/fs.trigger" ] && [ ! -e /usr/local/stress/fs1/ver ] && [ ! -d "$FSDB/1.0" ] && [ ! -e "$FSDB/.stg-1.0" ] && [ ! -e "$T/jr/txn.journal" ]'
  consistent "10a"
  mkrec fs1 2.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/fs1"
  echo new > "$DESTDIR/usr/local/stress/fs1/ver"
  echo new > "$DESTDIR/usr/local/stress/fs1/only2"
}'
  c=$(run install -y "$T/rec/fs1-1.0.kpkg")
  if [ "$c" = 0 ] && [ -f "$FSDB/1.0/meta" ]; then
    cp -a "$FSDB/1.0" "$T/fs1.saved"
    FSTG=$FSDB/.stg-2.0
    : > "$T/fs.trigger"
    c=$(ASAN_OPTIONS=verify_asan_link_order=0:detect_leaks=0 LD_PRELOAD="$T/failsync.so" KPKG_FSYNC_DIR="$FSDB" KPKG_FSYNC_STG="$FSTG" KPKG_FSYNC_TRIGGER="$T/fs.trigger" run install -y "$T/rec/fs1-2.0.kpkg")
    cond "10b failed directory sync on an upgrade: the upgrade fails and is rolled back" '[ "$c" != 0 ] && has "cannot sync" && [ ! -e "$T/fs.trigger" ] && [ "$(cat /usr/local/stress/fs1/ver)" = old ] && [ ! -e /usr/local/stress/fs1/only2 ] && [ ! -d "$FSDB/2.0" ] && [ ! -e "$FSDB/.stg-2.0" ] && [ ! -e "$T/jr/txn.journal" ]'
    cond "10b failed directory sync on an upgrade: the previous database record is kept intact" 'cmp -s "$FSDB/1.0/meta" "$T/fs1.saved/meta" && cmp -s "$FSDB/1.0/files" "$T/fs1.saved/files" && cmp -s "$FSDB/1.0/dirs" "$T/fs1.saved/dirs"'
    consistent "10b"

    c=$(run install -y "$T/rec/fs1-2.0.kpkg")
    if [ "$c" = 0 ] && [ -f "$FSDB/2.0/meta" ]; then
      cp -a "$FSDB/2.0" "$T/fs2.saved"
      mkdir -p "$T/jr/backup/local-fs1-2.0" "$FSDB/.stg-2.0"
      cp -a "$T/fs2.saved/." "$FSDB/.stg-2.0/"
      echo marker=staged >> "$FSDB/.stg-2.0/meta"
      printf 'state=db_staged\ncat=local\nname=fs1\nnewver=2.0\noldver=2.0\ndir=%s\n' "$T/jr/backup/local-fs1-2.0" > "$T/jr/txn.journal"
      : > "$T/fs.trigger"
      c=$(ASAN_OPTIONS=verify_asan_link_order=0:detect_leaks=0 LD_PRELOAD="$T/failsync.so" KPKG_FSYNC_DIR="$FSDB" KPKG_FSYNC_STG="$FSTG" KPKG_FSYNC_TRIGGER="$T/fs.trigger" run clean -p)
      cond "10c failed directory sync while replacing a same-version entry: the old entry is never lost" '[ ! -e "$T/fs.trigger" ] && cmp -s "$FSDB/2.0/meta" "$T/fs2.saved/meta" && cmp -s "$FSDB/2.0/files" "$T/fs2.saved/files" && cmp -s "$FSDB/2.0/dirs" "$T/fs2.saved/dirs" && [ ! -e "$FSDB/.stg-2.0" ] && [ ! -e "$FSDB/.old-2.0" ] && [ ! -e "$T/jr/txn.journal" ]'
      consistent "10c"
    else
      bad "10c failed directory sync while replacing a same-version entry: the test package did not install"
    fi
    run remove -y fs1 >/dev/null
  else
    bad "10b failed directory sync on an upgrade: the test package did not install"
  fi
else
  printf 'kpkg: the fsync shim failed to build with %s, compiler output:\n' "$(gcc --version | head -n 1)"; cat "$T/shim.log"; : > "$T/out"; skipped "10 failed directory sync: cannot build the fsync shim"
fi

phase_kill() {
  local tag=$1 name=$2 sig=$3 phase=$4 marker=$5 body
  body="$phase() {
  touch \"\$HOME/$marker\"
  sleep 300
}"
  case $phase in
    src_compile) body="$body
src_install() {
  mkdir -p \"\$DESTDIR/usr/local/stress/$name\"
  echo x > \"\$DESTDIR/usr/local/stress/$name/ver\"
}" ;;
    src_install) body="src_compile() {
  true
}
src_install() {
  mkdir -p \"\$DESTDIR/usr/local/stress/$name\"
  echo x > \"\$DESTDIR/usr/local/stress/$name/ver\"
  touch \"\$HOME/$marker\"
  sleep 300
}" ;;
    pkg_preinst) body="install() {
  mkdir -p \"\$DESTDIR/usr/local/stress/$name\"
  echo x > \"\$DESTDIR/usr/local/stress/$name/ver\"
}
pkg_preinst() {
  touch @T@/$marker
  sleep 300
}" ;;
    pkg_postinst) body="install() {
  mkdir -p \"\$DESTDIR/usr/local/stress/$name\"
  echo x > \"\$DESTDIR/usr/local/stress/$name/ver\"
  echo y > \"\$DESTDIR/usr/local/stress/$name/f2\"
}
pkg_postinst() {
  touch @T@/$marker
  sleep 300
}" ;;
  esac
  mkrec "$name" 1.0 "$body"
  setsid "$K" $BF install -y "$T/rec/$name-1.0.kpkg" >"$T/outk" 2>&1 &
  KP=$!
  case $phase in src_*) mk="$T/work/*-$name-1.0/$marker" ;; *) mk="$T/$marker" ;; esac
  if wait_for "$mk"; then
    kill -"$sig" -- "-$KP" 2>/dev/null
    kill -"$sig" "$KP" 2>/dev/null
    for _ in $(seq 1 100); do kill -0 "$KP" 2>/dev/null || break; sleep 0.1; done
    kill -KILL -- "-$KP" 2>/dev/null
    wait "$KP" 2>/dev/null
    local c
    c=$(run clean -p)
    cond "$tag $sig in $phase: the next command works" '[ "$c" = 0 ]'
    cond "$tag $sig in $phase: no files left, no journal" '[ ! -e "/usr/local/stress/$name/ver" ] && [ ! -e "/usr/local/stress/$name/f2" ] && [ ! -e "$T/jr/txn.journal" ]'
    c=$(run list)
    cond "$tag $sig in $phase: the package is not recorded" '! has "$name"'
    c=$(run install -y "$T/rec/$name-1.0.kpkg.missing")
    c=$(run clean -y)
    cond "$tag $sig in $phase: clean empties the build tree" '[ -z "$(find "$T/work" -mindepth 1 2>/dev/null | head -1)" ]'
  else
    kill -KILL -- "-$KP" 2>/dev/null; wait "$KP" 2>/dev/null
    bad "$tag $sig in $phase: the phase was never reached"; sed -n '1,10p' "$T/outk"
  fi
  consistent "$tag $sig $phase"
}

phase_kill 11a pk1 KILL src_compile mk11a
phase_kill 11b pk2 TERM src_compile mk11b
phase_kill 11c pk3 KILL src_install mk11c
phase_kill 11d pk4 TERM src_install mk11d
phase_kill 11e pk5 KILL pkg_preinst mk11e
phase_kill 11f pk6 TERM pkg_preinst mk11f
phase_kill 11g pk7 TERM pkg_postinst mk11g

mkrec stale1 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/stale1/olddir/deep"
  echo keep > "$DESTDIR/usr/local/stress/stale1/keep"
  echo gone > "$DESTDIR/usr/local/stress/stale1/gone"
  echo gone > "$DESTDIR/usr/local/stress/stale1/olddir/deep/x"
}'
mkrec stale1 2.0 'install() {
  mkdir -p "$DESTDIR/usr/local/stress/stale1"
  echo keep2 > "$DESTDIR/usr/local/stress/stale1/keep"
  echo fresh > "$DESTDIR/usr/local/stress/stale1/fresh"
}'
c=$(run install -y "$T/rec/stale1-1.0.kpkg")
cond "12 stale files: version 1.0 installs" '[ "$c" = 0 ] && [ -f /usr/local/stress/stale1/olddir/deep/x ]'
mkdir -p "$T/tree/misc/stale1/stale1-2.0"
cp "$T/rec/stale1-2.0.kpkg" "$T/tree/misc/stale1/stale1-2.0/"
cp "$T/rec/stale1-1.0.kpkg" "$T/tree/misc/stale1/stale1-1.0.kpkg.tmp"
mkdir -p "$T/tree/misc/stale1/stale1-1.0"; mv "$T/tree/misc/stale1/stale1-1.0.kpkg.tmp" "$T/tree/misc/stale1/stale1-1.0/stale1-1.0.kpkg"
c=$(run install -y "$T/rec/stale1-2.0.kpkg")
cond "12 stale files: the upgrade succeeds" '[ "$c" = 0 ] && [ "$(cat /usr/local/stress/stale1/keep)" = keep2 ] && [ -f /usr/local/stress/stale1/fresh ]'
cond "12 stale files: files and directories of the old version are removed" '[ ! -e /usr/local/stress/stale1/gone ] && [ ! -e /usr/local/stress/stale1/olddir ]'
c=$(run owns /usr/local/stress/stale1/gone)
cond "12 stale files: the old file is no longer owned" '[ "$c" != 0 ]'
cond "12 stale files: only one version is recorded" '[ -d "$T/db/installed/local/stale1/2.0" ] && [ ! -d "$T/db/installed/local/stale1/1.0" ]'
consistent "12"
run remove -y stale1 >/dev/null
cond "12 stale files: remove cleans everything" '[ ! -e /usr/local/stress/stale1 ]'

simple dbc1 1.0
c=$(run install -y "$T/rec/dbc1-1.0.kpkg")
D1=$T/db/installed/local/dbc1/1.0
if [ "$c" = 0 ] && [ -f "$D1/files" ]; then
  cp -a "$D1" "$T/dbc1.good"
  B=$(dbsum)
  rm -f /usr/local/stress/dbc1/f2
  c=$(run doctor)
  cond "13 damaged db: a file listed in the database but missing on disk is found by doctor" '[ "$c" != 0 ] && grep -Eq "problems found" "$T/out"'
  echo f2 > /usr/local/stress/dbc1/f2
  rm -f "$D1/meta"
  c=$(run doctor)
  cond "13 damaged db: a missing meta file is found by doctor" '[ "$c" != 0 ] && grep -Eq "package database +PROBLEMS" "$T/out"'
  c=$(run list)
  cond "13 damaged db: list does not crash on a missing meta" '[ "$c" = 0 ] || [ "$c" = 1 ]'
  rm -rf "$D1"; cp -a "$T/dbc1.good" "$D1"
  printf '\377\000garbage\n' > "$D1/dirs"
  c=$(run doctor)
  cond "13 damaged db: a garbage dirs file does not crash doctor" '[ "$c" -lt 128 ]'
  rm -rf "$D1"; cp -a "$T/dbc1.good" "$D1"
  cond "13 damaged db: the restored record equals the original" '[ "$(dbsum)" = "$B" ]'
else
  bad "13 damaged db: the test package did not install"
fi
consistent "13"
run remove -y dbc1 >/dev/null

mkdir -p /usr/local/bin
mktree() {
  local n=$1 v=$2 body=$3 d=$T/tree/misc/$1/$1-$2
  mkdir -p "$d"
  {
    printf 'PACKAGE=%s\nVERSION=%s\nDESCRIPTION="Stress test package"\nLICENSE="MIT"\nSRC_URI="%s/src/s-1.0.tar.gz"\nSHA256="%s"\n' "$n" "$v" "$T" "$SUM"
    printf '%s\n' "${body//@T@/$T}"
  } > "$d/$n-$v.kpkg"
}
for n in selfa selfz; do
  for v in 1.0 2.0; do
    mktree $n $v "install() {
  mkdir -p \"\$DESTDIR/usr/local/stress/$n\"
  echo $v > \"\$DESTDIR/usr/local/stress/$n/ver\"
}"
  done
done
mktree kpkg 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/bin" "$DESTDIR/usr/local/stress/kpkg"
  cp @T@/kpkg "$DESTDIR/usr/local/bin/kpkg"
  echo 1 > "$DESTDIR/usr/local/stress/kpkg/ver"
}'
mktree kpkg 2.0 'install() {
  mkdir -p "$DESTDIR/usr/local/bin" "$DESTDIR/usr/local/stress/kpkg"
  cp @T@/kpkg "$DESTDIR/usr/local/bin/kpkg"
  echo 2 > "$DESTDIR/usr/local/stress/kpkg/ver"
}'
rm -rf "$T/tree/misc/selfa/selfa-2.0" "$T/tree/misc/selfz/selfz-2.0" "$T/tree/misc/kpkg/kpkg-2.0"
ok_i=1
for n in selfa selfz kpkg; do [ "$(run install -y $n)" = 0 ] || ok_i=0; done
cond "14 self upgrade: the old packages and kpkg 1.0 install" '[ "$ok_i" = 1 ] && [ -x /usr/local/bin/kpkg ]'
if [ "$ok_i" = 1 ]; then
  for n in selfa selfz; do mktree $n 2.0 "install() {
  mkdir -p \"\$DESTDIR/usr/local/stress/$n\"
  echo 2.0 > \"\$DESTDIR/usr/local/stress/$n/ver\"
}"; done
  mktree kpkg 2.0 'install() {
  mkdir -p "$DESTDIR/usr/local/bin" "$DESTDIR/usr/local/stress/kpkg"
  cp @T@/kpkg "$DESTDIR/usr/local/bin/kpkg"
  printf "\n" >> "$DESTDIR/usr/local/bin/kpkg"
  echo 2 > "$DESTDIR/usr/local/stress/kpkg/ver"
}'
  c=$(/usr/local/bin/kpkg $BF upgrade -y >"$T/out" 2>&1; echo $?)
  cond "14 self upgrade: the mass upgrade replaces kpkg and finishes" '[ "$c" = 0 ] && [ "$(cat /usr/local/stress/kpkg/ver)" = 2 ]'
  cond "14 self upgrade: the packages around it are upgraded too" '[ "$(cat /usr/local/stress/selfa/ver)" = 2.0 ] && [ "$(cat /usr/local/stress/selfz/ver)" = 2.0 ]'
  cond "14 self upgrade: the new binary is in place and no transaction is left" '[ "$(stat -c %s /usr/local/bin/kpkg)" -gt "$(stat -c %s "$K")" ] && [ ! -e "$T/jr/txn.journal" ]'
fi
consistent "14"
for n in selfa selfz kpkg; do run remove -y $n >/dev/null; done
rm -f /usr/local/bin/kpkg
rm -rf "$T/tree/misc"

mkdir -p "$T/pkg/big-1.0"
head -c 400000000 /dev/zero > "$T/pkg/big-1.0/blob"
tar -czf "$T/src/big-1.0.tar.gz" -C "$T/pkg" big-1.0
rm -rf "$T/pkg/big-1.0"
BSUM=$(sha256sum "$T/src/big-1.0.tar.gz" | awk '{print $1}')
cat > "$T/rec/enospc1-1.0.kpkg" <<REC
PACKAGE=enospc1
VERSION=1.0
DESCRIPTION="ENOSPC test"
LICENSE="MIT"
SRC_URI="$T/src/big-1.0.tar.gz"
SHA256="$BSUM"
install() {
  mkdir -p "\$DESTDIR/usr/local/stress/enospc1"
  echo x > "\$DESTDIR/usr/local/stress/enospc1/ver"
}
REC
mkdir -p "$T/work"
B=$(dbsum)
if mount -t tmpfs -o size=300m tmpfs "$T/work" 2>/dev/null; then
  c=$(run install -y "$T/rec/enospc1-1.0.kpkg")
  cond "15 ENOSPC while unpacking: a failed exit code and a message" '[ "$c" != 0 ] && { has "cannot extract" || has "not enough free space" || has "No space left"; }'
  cond "15 ENOSPC while unpacking: nothing installed, database untouched" '[ ! -e /usr/local/stress/enospc1/ver ] && [ "$(dbsum)" = "$B" ] && [ ! -e "$T/jr/txn.journal" ]'
  run clean -y >/dev/null
  cond "15 ENOSPC while unpacking: the partial tree is cleaned" '[ -z "$(find "$T/work" -mindepth 1 2>/dev/null | head -1)" ]'
  umount "$T/work"
else
  skipped "15 ENOSPC while unpacking: cannot mount a small tmpfs on the work directory"
fi
rm -f "$T/src/big-1.0.tar.gz"
consistent "15"

mkdir -p /usr/local/small
mkrec enospc2 1.0 'install() {
  mkdir -p "$DESTDIR/usr/local/small" "$DESTDIR/usr/local/stress/enospc2"
  echo a > "$DESTDIR/usr/local/stress/enospc2/a"
  head -c 3000000 /dev/zero > "$DESTDIR/usr/local/small/big"
  echo z > "$DESTDIR/usr/local/small/zlast"
}'
B=$(dbsum)
if mount -t tmpfs -o size=1m tmpfs /usr/local/small 2>/dev/null; then
  c=$(run install -y "$T/rec/enospc2-1.0.kpkg")
  cond "16 ENOSPC while merging into the root: failed exit code" '[ "$c" != 0 ]'
  cond "16 ENOSPC while merging into the root: no broken or partial files left" '[ ! -e /usr/local/small/big ] && [ ! -e /usr/local/small/zlast ] && [ ! -e /usr/local/stress/enospc2/a ]'
  cond "16 ENOSPC while merging into the root: database untouched, no journal" '[ "$(dbsum)" = "$B" ] && [ ! -e "$T/jr/txn.journal" ]'
  c=$(run list)
  cond "16 ENOSPC while merging into the root: the package is not recorded" '! has enospc2'
  umount /usr/local/small
else
  skipped "16 ENOSPC while merging into the root: cannot mount a small tmpfs"
fi
consistent "16"

printf '\nkpkg stress: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" = 0 ]
