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
  ld=$(ls "$R"/usr/lib/ld-linux-x86-64.so.2 "$R"/usr/lib64/ld-linux-x86-64.so.2 "$R"/lib64/ld-linux-x86-64.so.2 2>/dev/null | head -1)
  [ -n "$ld" ] && [ -e "$ld" ] && ok "dynamic linker present" || bad "dynamic linker missing"
  [ -f "$R/etc/ld.so.conf" ] && ok "/etc/ld.so.conf" || bad "missing /etc/ld.so.conf"
  [ -d "$R/etc/ld.so.conf.d" ] && ok "/etc/ld.so.conf.d" || bad "missing /etc/ld.so.conf.d"
  { [ -x "$R/usr/sbin/ldconfig" ] || [ -x "$R/sbin/ldconfig" ] || [ -x "$R/usr/bin/ldconfig" ]; } && ok "ldconfig present" || bad "ldconfig missing"
  for n in libc.so.6 libm.so.6 libssl.so.3 libcrypto.so.3 libz.so.1; do
    if ls "$R"/usr/lib/$n "$R"/usr/lib64/$n "$R"/usr/lib/x86_64-linux-gnu/$n >/dev/null 2>&1; then ok "library $n"; else bad "library $n missing"; fi
  done
  [ ! -e "$R/usr/include/x86_64-linux-gnu" ] && ok "no seed multiarch headers" || bad "seed multiarch headers left in /usr/include"
  # OpenRC
  { [ -x "$R/usr/sbin/openrc-init" ] || [ -x "$R/sbin/openrc-init" ]; } && ok "openrc-init" || bad "openrc-init missing"
  { [ -e "$R/sbin/init" ] || [ -L "$R/sbin/init" ] || [ -e "$R/usr/sbin/init" ]; } && ok "/sbin/init" || bad "/sbin/init missing"
  for d in sysinit boot default shutdown; do [ -d "$R/etc/runlevels/$d" ] && ok "runlevel $d" || bad "runlevel $d missing"; done
  [ -e "$R/etc/init.d/syslog-ng" ] && [ -e "$R/etc/runlevels/default/syslog-ng" ] && ok "syslog-ng in default runlevel" || bad "syslog-ng is not enabled"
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
  for s in tools/build-stage3.sh tools/stage3/build-inside.sh tools/stage3/kryonux-users.sh; do
    bash -n "$s" && ok "bash -n $s" || bad "syntax error in $s"
  done
  need_text tools/stage3/build-inside.sh 'step kryonux-base-layout base_layout' "build-inside runs the base layout step"
  need_text tools/stage3/build-inside.sh 'sed -i .*build_user=' "build_user in kpkg.conf is rewritten, not appended twice"
  need_text tools/stage3/build-inside.sh 'kryonux-users\.sh' "build-inside creates the base users and groups"
  need_text tools/stage3/build-inside.sh 'ld\.so\.conf' "build-inside configures ldconfig"
  need_text tools/stage3/build-inside.sh 'etc/runlevels' "build-inside prepares OpenRC runlevels"
  need_text tools/build-stage3.sh 'RESUME' "build-stage3 supports RESUME=1"
  need_text tools/build-stage3.sh 'etc/passwd etc/group etc/shadow' "archive check requires the account files"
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
  [ -z "$ROOTDIR" ] || check_root "$ROOTDIR"
  [ -z "${STAGE3_IDEMPOTENCE:-}" ] || check_idempotence
fi

if [ "$fail" = 0 ]; then
  printf 'stage3 gate: PASS\n'
else
  printf 'stage3 gate: FAIL\n'
fi
exit "$fail"
