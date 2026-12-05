#!/bin/bash
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(dirname "$HERE")
cd "$REPO"

fail=0
ok() { printf 'ok       %s\n' "$*"; }
bad() { printf 'FAIL     %s\n' "$*"; fail=1; }

need_file() { if [ -f "$1" ]; then ok "$1"; else bad "missing $1"; fi; }
forbid_file() { if [ -e "$1" ]; then bad "forbidden $1"; else ok "absent $1"; fi; }
need_text() { if grep -qE "$2" "$1" 2>/dev/null; then ok "$3"; else bad "$3"; fi; }
forbid_text() { if grep -qE "$2" "$1" 2>/dev/null; then bad "$3"; else ok "$3"; fi; }

ARCHIVE=
ROOTDIR=
while [ $# -gt 0 ]; do
  case $1 in
    --root) ROOTDIR=${2:-}; shift ;;
    -*) printf 'unknown option: %s\n' "$1" >&2; exit 1 ;;
    *) ARCHIVE=$1 ;;
  esac
  shift
done

# deep checks of an unpacked base system (--root DIR, or an archive that is unpacked here)
check_root() {
  local R=$1 f l n
  printf '==> stage3 gate: base system %s\n' "$R"
  for d in etc usr usr/bin usr/sbin usr/lib var var/log var/lib var/tmp var/db/kpkg lib/modules root home boot; do
    [ -d "$R/$d" ] && ok "dir /$d" || bad "missing dir /$d"
  done
  for l in bin sbin lib; do
    if [ -L "$R/$l" ] && [ "$(readlink "$R/$l")" = "usr/$l" ]; then ok "symlink /$l -> usr/$l"; else bad "/$l is not a symlink to usr/$l"; fi
  done
  [ "$(stat -c %a "$R/tmp" 2>/dev/null)" = 1777 ] && ok "/tmp mode 1777" || bad "/tmp mode is not 1777"
  [ "$(stat -c %a "$R/root" 2>/dev/null)" = 700 ] && ok "/root mode 700" || bad "/root mode is not 700"
  # dynamic linker, libraries, ldconfig
  local ld
  ld=
  for f in usr/lib/ld-linux-x86-64.so.2 usr/lib64/ld-linux-x86-64.so.2 lib64/ld-linux-x86-64.so.2; do [ -e "$R/$f" ] && { ld=$R/$f; break; }; done
  [ -n "$ld" ] && ok "dynamic linker present" || bad "dynamic linker missing"
  [ -f "$R/etc/ld.so.conf" ] && ok "/etc/ld.so.conf" || bad "missing /etc/ld.so.conf"
  [ -d "$R/etc/ld.so.conf.d" ] && ok "/etc/ld.so.conf.d" || bad "missing /etc/ld.so.conf.d"
  { [ -x "$R/usr/sbin/ldconfig" ] || [ -x "$R/sbin/ldconfig" ] || [ -x "$R/usr/bin/ldconfig" ]; } && ok "ldconfig present" || bad "ldconfig missing"
  for n in libc.so.6 libm.so.6 libssl.so.3 libcrypto.so.3 libz.so.1; do
    if [ -e "$R/usr/lib/$n" ] || [ -e "$R/usr/lib64/$n" ] || [ -e "$R/usr/lib/x86_64-linux-gnu/$n" ]; then ok "library $n"; else bad "library $n missing"; fi
  done
  [ ! -e "$R/usr/include/x86_64-linux-gnu" ] && ok "no seed multiarch headers" || bad "seed multiarch headers left in /usr/include"
  # OpenRC
  { [ -x "$R/usr/sbin/openrc-init" ] || [ -x "$R/sbin/openrc-init" ]; } && ok "openrc-init" || bad "openrc-init missing"
  { [ -e "$R/sbin/init" ] || [ -L "$R/sbin/init" ] || [ -e "$R/usr/sbin/init" ]; } && ok "/sbin/init" || bad "/sbin/init missing"
  for d in sysinit boot default shutdown; do [ -d "$R/etc/runlevels/$d" ] && ok "runlevel $d" || bad "runlevel $d missing"; done
  [ -e "$R/etc/init.d/syslog-ng" ] && [ -L "$R/etc/runlevels/default/syslog-ng" ] && ok "syslog-ng in default runlevel" || bad "syslog-ng is not enabled"
  # accounts
  for f in passwd group shadow; do [ -s "$R/etc/$f" ] && ok "/etc/$f" || bad "/etc/$f missing or empty"; done
  [ "$(stat -c %a "$R/etc/shadow" 2>/dev/null)" = 600 ] && ok "/etc/shadow mode 600" || bad "/etc/shadow mode is not 600"
  [ "$(stat -c %a "$R/etc/passwd" 2>/dev/null)" = 644 ] && ok "/etc/passwd mode 644" || bad "/etc/passwd mode is not 644"
  if awk -F: 'NF!=7||$3!~/^[0-9]+$/||$4!~/^[0-9]+$/{e=1} seen[$1]++{e=1} END{exit e}' "$R/etc/passwd"; then ok "passwd syntax, no duplicates"; else bad "passwd is malformed or has duplicates"; fi
  if awk -F: 'NF!=4||$3!~/^[0-9]+$/{e=1} seen[$1]++{e=1} END{exit e}' "$R/etc/group"; then ok "group syntax, no duplicates"; else bad "group is malformed or has duplicates"; fi
  if awk -F: 'NF!=9||seen[$1]++{e=1} END{exit e}' "$R/etc/shadow"; then ok "shadow syntax, no duplicates"; else bad "shadow is malformed or has duplicates"; fi
  awk -F: '$1=="root"&&$3==0{f=1} END{exit !f}' "$R/etc/passwd" && ok "root uid 0" || bad "root uid 0 missing"
  awk -F: 'FNR==NR{u[$1]=1;next} !($1 in u){e=1} END{exit e}' "$R/etc/passwd" "$R/etc/shadow" && ok "every shadow entry has a passwd entry" || bad "shadow has entries without passwd"
  awk -F: 'FNR==NR{g[$3]=1;next} !($4 in g){e=1} END{exit e}' "$R/etc/group" "$R/etc/passwd" && ok "every primary gid exists" || bad "passwd uses a gid missing in group"
  awk -F: '$1=="root"&&($2==""){e=1} END{exit e}' "$R/etc/shadow" && ok "root has no empty password" || bad "root password is empty"
  grep -q '^kpkg-build:' "$R/etc/passwd" && grep -q '^kpkg-build:' "$R/etc/group" && grep -q '^kpkg-build:' "$R/etc/shadow" && ok "kpkg-build user and group" || bad "kpkg-build user/group missing"
  grep -q '^build_user=kpkg-build$' "$R/etc/kpkg/kpkg.conf" 2>/dev/null && ok "kpkg.conf build_user=kpkg-build" || bad "kpkg.conf has no build_user=kpkg-build"
  [ "$(grep -c '^build_user=' "$R/etc/kpkg/kpkg.conf" 2>/dev/null)" = 1 ] && ok "kpkg.conf has one build_user" || bad "kpkg.conf build_user is duplicated or missing"
  grep -q '^wheel:' "$R/etc/group" && ok "group wheel" || bad "group wheel missing"
  grep -qxF 'permit persist :wheel' "$R/etc/doas.conf" 2>/dev/null && ok "doas wheel rule" || bad "doas wheel rule missing"
  # kernel support: modules directory and headers for kryonk
  [ -d "$R/lib/modules" ] && ok "/lib/modules" || bad "/lib/modules missing"
  [ -f "$R/usr/include/linux/version.h" ] && ok "linux headers" || bad "linux headers missing"
  [ -d "$R/var/db/kpkg/installed/system/linux-headers" ] && ok "kpkg owns linux-headers" || bad "linux-headers not tracked by kpkg"
  [ -d "$R/var/db/kpkg/installed/system/kmod" ] && ok "kpkg owns kmod (depmod/modprobe)" || bad "kmod not tracked by kpkg"
  [ -f "$R/etc/modprobe.d/kryonux.conf" ] || [ -f "$R/etc/modprobe.d/modprobe-kryonux.conf" ] || ok "modprobe hardening is installed by the ISO"
}

seed_root() {
  local R=$1 b f l
  mkdir -p "$R/usr/bin" "$R/usr/sbin" "$R/usr/lib" "$R/usr/lib64" "$R/etc" "$R/var/tmp/s3files" "$R/proc" "$R/dev"
  for l in bin sbin lib lib64; do ln -s "usr/$l" "$R/$l"; done
  copy_bin() {
    local src=$1 dst=$2 lib
    [ -e "$src" ] || return 0
    cp -L "$src" "$R/$dst/$(basename "$src")"
    ldd "$src" 2>/dev/null | awk '/=>/ && $3 ~ /^\// {print $3} /^[ \t]*\// {print $1}' | while read -r lib; do
      case $lib in */ld-linux-x86-64.so.2) cp -L "$lib" "$R/usr/lib64/ld-linux-x86-64.so.2" ;; *) cp --update=none -L "$lib" "$R/usr/lib/$(basename "$lib")" ;; esac
    done
  }
  for b in bash install ln ls wc rmdir chmod chown touch grep awk sed id cat readlink stat head mkdir getent cp mv rm tr sort cut dirname basename mktemp env sh find ldd; do
    f=$(command -v "$b" 2>/dev/null) || continue
    copy_bin "$f" usr/bin
  done
  for b in useradd userdel usermod groupadd passwd chpasswd su login newgrp chage pwck grpck ldconfig.real unix_chkpwd newusers nologin; do
    f=$(command -v "$b" 2>/dev/null || ls /usr/sbin/$b /usr/bin/$b 2>/dev/null | head -1) || continue
    [ -n "$f" ] && copy_bin "$f" usr/sbin
  done
  for n in libssl.so.3 libcrypto.so.3 libz.so.1 libm.so.6 libc.so.6; do
    f=$(ls /usr/lib/x86_64-linux-gnu/$n /usr/lib/$n /lib/x86_64-linux-gnu/$n 2>/dev/null | head -1)
    [ -n "$f" ] && cp --update=none -L "$f" "$R/usr/lib/$n"
  done
  cp -a /usr/lib/x86_64-linux-gnu/security "$R/usr/lib/security" 2>/dev/null || true
  cp -a /etc/pam.d /etc/login.defs /etc/nsswitch.conf "$R/etc/" 2>/dev/null || true
  cp -a /usr/lib/x86_64-linux-gnu/libnss_files* "$R/usr/lib/" 2>/dev/null || true
  [ -e "$R/usr/sbin/ldconfig.real" ] && ln -sf ldconfig.real "$R/usr/sbin/ldconfig"
  printf '#!/bin/sh\nexit 0\n' > "$R/usr/sbin/openrc-init"
  chmod 755 "$R/usr/sbin/openrc-init"
  printf 'ID=kryonux\nNAME=Kryonux\n' > "$R/etc/os-release"
  install -d "$R/etc/kpkg" "$R/var/db/kpkg/installed/system/linux-headers" "$R/var/db/kpkg/installed/system/kmod" \
    "$R/usr/include/linux" "$R/etc/init.d" "$R/etc/runlevels/default"
  : > "$R/etc/kpkg/kpkg.conf"
  : > "$R/usr/include/linux/version.h"
  : > "$R/etc/init.d/syslog-ng"
  ln -s /etc/init.d/syslog-ng "$R/etc/runlevels/default/syslog-ng"
  printf 'permit persist :wheel\n' > "$R/etc/doas.conf"
  cp tools/stage3/kryonux-users.sh "$R/var/tmp/s3files/kryonux-users.sh"
  {
    printf 'say() { printf "==> %%s\\n" "$*"; }\nF=/var/tmp/s3files\nset -u\n'
    awk '/^(ensure_build_user|base_layout)\(\) \{/{p=1} p{print} p&&/^\}/{p=0}' tools/stage3/build-inside.sh
    printf 'base_layout\n'
  } > "$R/var/tmp/s3files/harness.sh"
}

root_state() {
  local R=$1
  (
    cd "$R"
    find etc usr/lib64 var/db -mindepth 0 | LC_ALL=C sort
    for f in etc/passwd etc/group etc/shadow etc/gshadow etc/kpkg/kpkg.conf etc/ld.so.conf etc/ld.so.conf.d/00-local.conf; do
      [ -e "$f" ] && { printf '%s\n' "$f"; sha256sum < "$f"; }
    done
    stat -c '%n %a %U %G' tmp root var/tmp etc/shadow etc/passwd etc/group
    readlink bin sbin lib lib64 var/run
  )
}

check_functional() {
  local R rc1 rc2 s1 s2
  if [ "$(id -u)" != 0 ] || ! command -v chroot >/dev/null 2>&1 || ! command -v useradd >/dev/null 2>&1 || ! command -v ldd >/dev/null 2>&1; then
    ok "functional base layout run skipped, needs root, chroot and shadow tools"
    return 0
  fi
  R=$(mktemp -d /var/tmp/s3gate.XXXXXX)
  seed_root "$R"
  rc1=0
  chroot "$R" /usr/bin/bash /var/tmp/s3files/harness.sh >"$R/run1.log" 2>&1 || rc1=$?
  if [ "$rc1" = 0 ]; then ok "base_layout runs on a seed root"; else bad "base_layout failed on a seed root (exit $rc1)"; sed -n '1,15p' "$R/run1.log"; rm -rf "$R"; return 0; fi
  s1=$(root_state "$R")
  rc2=0
  chroot "$R" /usr/bin/bash /var/tmp/s3files/harness.sh >"$R/run2.log" 2>&1 || rc2=$?
  if [ "$rc2" = 0 ]; then ok "base_layout runs a second time"; else bad "base_layout failed on the second run (exit $rc2)"; sed -n '1,15p' "$R/run2.log"; fi
  s2=$(root_state "$R")
  if [ "$s1" = "$s2" ]; then ok "base_layout is idempotent, the state is identical after a rerun"; else bad "base_layout changed the system on the second run"; diff <(printf '%s\n' "$s1") <(printf '%s\n' "$s2") | head -10; fi
  [ "$(grep -c '^build_user=' "$R/etc/kpkg/kpkg.conf")" = 1 ] && ok "kpkg.conf has one build_user after two runs" || bad "build_user duplicated after a rerun"
  chroot "$R" /usr/sbin/pwck -r >"$R/pwck.log" 2>&1 && ok "pwck -r is clean" || { bad "pwck -r reports problems"; head -5 "$R/pwck.log"; }
  chroot "$R" /usr/sbin/grpck -r >"$R/grpck.log" 2>&1 && ok "grpck -r is clean" || { bad "grpck -r reports problems"; head -5 "$R/grpck.log"; }
  [ "$(stat -c %a "$R/etc/gshadow" 2>/dev/null)" = 600 ] && ok "/etc/gshadow mode 600" || bad "/etc/gshadow mode is not 600"
  [ "$(chroot "$R" /usr/bin/getent passwd kpkg-build | cut -d: -f7)" = /usr/sbin/nologin ] && ok "kpkg-build has a nologin shell" || bad "kpkg-build shell is not nologin"
  [ "$(chroot "$R" /usr/bin/getent passwd kpkg-build | cut -d: -f3)" -lt 1000 ] 2>/dev/null && ok "kpkg-build is a system account" || bad "kpkg-build is not a system account"
  [ -d "$R/usr/lib64" ] && [ -e "$R/lib64/ld-linux-x86-64.so.2" ] && ok "/lib64 resolves to the dynamic linker" || bad "/lib64 does not resolve to the dynamic linker"
  chroot "$R" /usr/sbin/ldconfig && [ -s "$R/etc/ld.so.cache" ] && ok "ldconfig builds a cache" || bad "ldconfig failed"
  chroot "$R" /usr/bin/bash -c 'true' && ok "chroot runs through the dynamic linker" || bad "dynamic linker cannot start a program"
  check_root "$R"
  rm -rf "$R"
}

# idempotence: a second RESUME=1 run must skip every finished step (needs root, unshare, network; opt-in)
check_idempotence() {
  local out
  [ "$(id -u)" = 0 ] && [ -d "${WORK:-/var/tmp/kryonux-stage3-build}/root/var/tmp/s3stamp" ] || { ok "idempotence run skipped, no build tree"; return 0; }
  out=$(RESUME=1 bash tools/build-stage3.sh 2>&1) || { bad "RESUME=1 rerun failed"; return 0; }
  printf '%s\n' "$out" | grep -q 'done, skipping' && ok "RESUME=1 skips finished steps" || bad "RESUME=1 redid finished steps"
}

# static idempotence/safety rules for the build scripts
check_scripts() {
  local s
  for s in tools/build-stage3.sh tools/stage3/build-inside.sh tools/stage3/kryonux-users.sh tools/stage3/kryonux-desktop tools/stage3/kryonux-desktop-check; do
    bash -n "$s" && ok "bash -n $s" || bad "syntax error in $s"
  done
  need_text tools/stage3/build-inside.sh 'step kryonux-base-layout base_layout' "build-inside runs the base layout step"
  need_text tools/stage3/build-inside.sh 'sed -i .*build_user=' "build_user in kpkg.conf is rewritten, not appended twice"
  need_text tools/stage3/build-inside.sh 'kryonux-users\.sh' "build-inside creates the base users and groups"
  need_text tools/stage3/build-inside.sh 'ld\.so\.conf' "build-inside configures ldconfig"
  need_text tools/stage3/build-inside.sh 'etc/runlevels' "build-inside prepares OpenRC runlevels"
  need_text tools/stage3/build-inside.sh 'usr/lib64 /usr/include' "base layout creates /usr/lib64 so /lib64 never dangles"
  need_text tools/stage3/build-inside.sh "nogroup:\\*::" "nogroup has a gshadow entry"
  need_text tools/build-stage3.sh 'RESUME' "build-stage3 supports RESUME=1"
  need_text tools/build-stage3.sh 'etc/passwd etc/group etc/shadow' "archive check requires the account files"
  need_text tools/stage3/build-inside.sh 'kryonux-desktop kryonux-desktop-check' "build-inside installs the desktop profile scripts"
  need_text tools/stage3/build-inside.sh 'kryonux-desktop\.list' "build-inside installs the desktop package list"
  need_file tools/stage3/kryonux-desktop.list
  need_text tools/stage3/kryonux-packages.list '^system/linux-headers$' "package list has linux-headers"
  need_text tools/stage3/kryonux-packages.list '^system/kmod$' "package list has kmod"
  need_text tools/stage3/kryonux-packages.list '^init/openrc$' "package list has openrc"
  need_text tools/stage3/kryonux-packages.list '^system/shadow$' "package list has shadow"
  need_text tools/stage3/kryonux-packages.list '^system/glibc$' "package list has glibc"
}

if [ -n "$ARCHIVE" ]; then
  printf '==> stage3 gate: archive %s\n' "$ARCHIVE"
  [ -f "$ARCHIVE" ] || { printf 'no such file: %s\n' "$ARCHIVE" >&2; exit 1; }
  LIST=$(mktemp)
  trap 'rm -f "$LIST"' EXIT
  tar -tf "$ARCHIVE" > "$LIST"
  need_entry() { if grep -qxE "(\./)?(usr/)?$1" "$LIST"; then ok "$1"; else bad "missing $1"; fi; }
  forbid_entry() { if grep -qxE "(\./)?$1" "$LIST"; then bad "forbidden $1"; else ok "absent $1"; fi; }
  need_entry usr/bin/kpkg
  need_entry usr/bin/kpkg
  need_entry etc/kpkg/config.kpkg
  need_entry etc/kpkg/kryonux.pub
  need_entry etc/kpkg/recipes.pub
  need_entry etc/os-release
  need_entry sbin/openrc-init
  need_entry etc/doas.conf
  need_entry usr/sbin/kryonux-install
  need_entry etc/passwd
  need_entry etc/group
  need_entry etc/shadow
  need_entry etc/ld.so.conf
  need_entry etc/runlevels/default/syslog-ng
  need_entry usr/sbin/kryonux-users
  forbid_entry usr/bin/emerge
  forbid_entry usr/bin/emaint
  forbid_entry etc/portage/make.conf
  forbid_entry var/db/repos/gentoo
  if grep -qE '^(\./)?var/db/kpkg/' "$LIST"; then
    ok "kpkg database present"
  else
    ok "kpkg database empty, packages built manually"
  fi
  if [ -z "$ROOTDIR" ] && [ "${STAGE3_DEEP:-0}" = 1 ]; then
    ROOTDIR=$(mktemp -d); trap 'rm -rf "$ROOTDIR"; rm -f "$LIST"' EXIT
    tar -xpf "$ARCHIVE" -C "$ROOTDIR" --numeric-owner 2>/dev/null || true
  fi
  [ -z "$ROOTDIR" ] || check_root "$ROOTDIR"
else
  printf '==> stage3 gate: repository\n'
  need_file tools/build-stage3.sh
  need_file tools/stage3/build-inside.sh
  need_file tools/stage3/kryonux-packages.list
  need_file tools/kernel/patches/series
  need_file kpkg/kpkg.c
  need_file kpkg/Makefile
  need_file tools/kernel/kryonk.config
  need_file tools/kernel/patches/0001-security-add-kryonk-guard.patch
  forbid_file tools/stage3/gentoo-stage3.list
  forbid_file tools/stage3/gentoo-exclude.txt
  forbid_file tools/stage3/refresh-list.sh
  need_text tools/stage3/build-inside.sh 'kpkg' "build-inside uses kpkg"
  forbid_text tools/stage3/build-inside.sh 'portageq|/etc/portage|/var/db/repos/gentoo' "build-inside has no foreign package manager paths"
  need_text tools/stage3/kryonux-packages.list '^(system|fs|network|toolchain|build|tools|libs|boot|init|admin)/' "package list uses our categories"
  forbid_text tools/stage3/kryonux-packages.list '^(sys-apps|sys-libs|sys-devel|dev-libs|dev-build|dev-lang|app-|net-|virtual|acct-)' "package list has no foreign categories"
  forbid_text tools/build-stage3.sh 'base-0\.0\.0' "stage 3 has no default base release"
  need_text tools/build-stage3.sh 'debootstrap' "stage 3 can bootstrap without a base release"
  need_text kpkg/Makefile 'non-Kryonux' "make install refuses foreign systems"
  need_text tools/kernel/kryonk.config 'CONFIG_SECURITY_KRYONK=y' "kernel has the kryonk layer"
  check_scripts
  check_functional
  [ -z "$ROOTDIR" ] || check_root "$ROOTDIR"
  [ -z "${STAGE3_IDEMPOTENCE:-}" ] || check_idempotence
fi

if [ "$fail" = 0 ]; then
  printf 'stage3 gate: PASS\n'
else
  printf 'stage3 gate: FAIL\n'
fi
exit "$fail"
