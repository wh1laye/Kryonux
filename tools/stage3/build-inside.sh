#!/bin/bash
set -u

VERSION=${1:-0.0.1}
STRICT=${2:-0}

say() { printf '==> %s\n' "$*"; }

F=/var/tmp/s3files
ST=/var/tmp/s3stamp
PKG=/var/tmp/kpkg-src
L=/var/tmp/s3log
REPORT=/var/tmp/kryonux-report.txt

unset CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH OBJC_INCLUDE_PATH CPPFLAGS LIBRARY_PATH PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR

mkdir -p "$ST" "$L"
rm -f "$REPORT"
rm -rf /var/tmp/kpkg-build/* /var/tmp/kpkg-build/.[!.]* 2>/dev/null
rm -f /var/db/kpkg/.transaction /run/kpkg.lock

step() {
  local name=$1; shift
  if [ -e "$ST/$name" ]; then
    say "step $name: done, skipping"
    return 0
  fi
  say "step $name"
  if "$@" > "$L/$name.log" 2>&1; then
    touch "$ST/$name"
  else
    tail -40 "$L/$name.log" >&2
    echo "step $name failed, log: /var/tmp/s3log/$name.log" >> "$REPORT"
    return 1
  fi
}

ensure_build_user() {
  id kpkg-build >/dev/null 2>&1 || useradd -r -M -d /var/tmp/kpkg-build -s /usr/sbin/nologin -U kpkg-build >/dev/null 2>&1 || true
  if id kpkg-build >/dev/null 2>&1; then
    printf 'build_user=kpkg-build\n' >> /etc/kpkg/kpkg.conf
  else
    say "the kpkg-build user could not be created, builds in this chroot fall back to root"
    printf 'allow_root_build=yes\n' >> /etc/kpkg/kpkg.conf
  fi
}

setup_kpkg() {
  install -d /etc/kpkg /var/db/kpkg/installed /var/db/repos \
    /var/cache/kpkg/distfiles /var/tmp/kpkg-build
  cat > /etc/kpkg/kpkg.conf <<CONF
repo=/var/db/repos/kpkg-recipes
recipes_url=https://github.com/wh1laye/kpkg-recipes/releases/download/recipes-latest/kpkg-recipes.tar.gz
distdir=/var/cache/kpkg/distfiles
workdir=/var/tmp/kpkg-build
jobs=0
snapshots=0
keep_workdir=no
allow_host=yes
strict_sandbox=no
CONF
  ensure_build_user
  install -m644 "$PKG/etc/kpkg/kryonux.pub" /etc/kpkg/kryonux.pub
  install -m644 "$PKG/etc/kpkg/recipes.pub" /etc/kpkg/recipes.pub
  [ -e /etc/kpkg/config.kpkg ] || install -m644 "$PKG/etc/kpkg/config.kpkg" /etc/kpkg/config.kpkg
  if [ -d /var/lib/dpkg ]; then
    printf 'CFLAGS="-O2 -U_FORTIFY_SOURCE"\nCXXFLAGS="-O2 -U_FORTIFY_SOURCE"\n' > /etc/kpkg/config.kpkg
    chmod 644 /etc/kpkg/config.kpkg
  fi
  make -C "$PKG" clean >/dev/null
  make -C "$PKG" -j"$(nproc)"
  install -m755 "$PKG/kpkg" /usr/bin/kpkg
  "$PKG/kpkg" version
}

fetch_recipes() {
  if [ -s /var/tmp/recipes.tar.gz ] && [ -s /var/tmp/recipes.tar.gz.minisig ]; then
    kpkg sync --file /var/tmp/recipes.tar.gz
  else
    kpkg sync
  fi
}

isolate_headers() {
  local mh=/usr/include/x86_64-linux-gnu
  [ -d "$mh" ] || return 0
  [ -d /var/db/kpkg/installed/system/glibc ] || return 0
  [ -d /var/db/kpkg/installed/system/linux-headers ] || return 0
  [ -f /usr/include/bits/types.h ] || return 0
  if [ -d /var/db/kpkg/installed/toolchain/gcc ]; then
    rm -rf "$mh"
    say "removed the seed multiarch headers $mh"
  else
    # the seed g++ needs $mh/c++/<ver>/bits/c++config.h until toolchain/gcc is installed
    find "$mh" -mindepth 1 -maxdepth 1 ! -name c++ -exec rm -rf {} +
    say "removed the seed multiarch headers $mh, kept $mh/c++ for the seed g++"
  fi
}

fix_compiler_links() {
  [ -d /var/db/kpkg/installed/toolchain/gcc ] || return 0
  local n real c t tgt
  for n in gcc g++; do
    real=
    # a real binary of the new compiler, never a path through /etc/alternatives or a loop
    for c in /usr/bin/$n /usr/bin/x86_64-*-linux-gnu-$n /usr/bin/$n-[0-9]* /usr/local/bin/$n; do
      [ -e "$c" ] || [ -L "$c" ] || continue
      t=$(readlink -e "$c" 2>/dev/null) || continue
      case $t in /etc/alternatives/*) continue ;; esac
      [ -f "$t" ] && [ -x "$t" ] || continue
      real=$c
      break
    done
    if [ -z "$real" ]; then
      say "warning: no working $n found after toolchain/gcc"
      continue
    fi
    # a real file stays in place, a link target is used directly so nothing points back at c++/cc
    tgt=$(readlink -e "$real")
    [ "$real" = "/usr/bin/$n" ] && [ ! -L "$real" ] && tgt=$real
    if [ "/usr/bin/$n" != "$tgt" ]; then
      ln -sfn "$tgt" "/usr/bin/$n"
    fi
  done
  ln -sfn gcc /usr/bin/cc
  ln -sfn g++ /usr/bin/c++
  say "compiler links fixed: cc, gcc, c++, g++"
}

seed_cleanup() {
  [ -d /var/db/kpkg/installed/toolchain/gcc ] || return 0
  rm -rf /usr/include/x86_64-linux-gnu/c++
  rmdir /usr/include/x86_64-linux-gnu 2>/dev/null || true
  say "removed the last seed C++ multiarch headers"
}

bootstrap_base() {
  local p log
  for p in system/linux-headers system/glibc; do
    [ -d "/var/db/kpkg/installed/$p" ] && continue
    say "bootstrap: $p"
    log=$L/bootstrap-$(printf '%s' "$p" | tr / -).log
    if ! kpkg --no-strict-sandbox install -y --force "$p" > "$log" 2>&1; then
      show_build_log "$log"
      echo "$p" >> "$REPORT"
      return 1
    fi
  done
  isolate_headers
}

show_build_log() {
  local log=$1 pkg bl
  tail -20 "$log" >&2 || true
  pkg=$(sed -n 's/^kpkg: build failed for \([^,]*\),.*/\1/p' "$log" | head -1)
  for bl in $(sed -n 's/.*full log: \(\/[^ ,]*build\.log\).*/\1/p' "$log" | sort -u) ${pkg:+/var/tmp/kpkg-build/$(printf '%s' "$pkg" | tr / -)/build.log}; do
    [ -f "$bl" ] || continue
    echo "----- last 50 lines of $bl -----" >&2
    tail -50 "$bl" >&2 || true
    echo "----- end of $bl -----" >&2
  done
}

install_set() {
  local ok=0 fail=0 line log broken last=
  isolate_headers
  fix_compiler_links
  bootstrap_base || return 1
  while read -r line; do
    case $line in ''|\#*) continue ;; esac
    say "install: $line"
    log=$L/$(printf '%s' "$line" | tr / -).log
    if kpkg --no-strict-sandbox install -y --force "$line" > "$log" 2>&1; then
      ok=$((ok+1))
      isolate_headers
      fix_compiler_links
    else
      fail=$((fail+1))
      echo "$line" >> "$REPORT"
      show_build_log "$log"
      broken=$(sed -n 's/^kpkg: build failed for \([^,]*\),.*/\1/p' "$log" | head -1)
      if [ -n "$broken" ] && [ "$broken" = "$last" ]; then
        echo "dependency $broken cannot be built, stopping instead of repeating the same failure" | tee -a "$REPORT" >&2
        break
      fi
      last=$broken
    fi
  done < "$F/kryonux-packages.list"
  say "packages: installed $ok, failed $fail"
  [ "$fail" = 0 ]
}

install_extra() {
  local line log
  [ -f "$F/kryonux-extra.list" ] || return 0
  while read -r line; do
    case $line in ''|\#*) continue ;; esac
    log=$L/extra-$(printf '%s' "$line" | tr / -).log
    isolate_headers
    fix_compiler_links
    if kpkg --no-strict-sandbox install -y --force "$line" > "$log" 2>&1; then
      fix_compiler_links
      say "extra: $line installed"
    else
      say "extra: $line skipped, see $log"
    fi
  done < "$F/kryonux-extra.list"
  return 0
}

layout() {
  install -d /usr/share/kryonux
  [ -f "$F/logo.txt" ] && install -m644 "$F/logo.txt" /usr/share/kryonux/logo.txt
  [ -f "$F/logo.ansi" ] && install -m644 "$F/logo.ansi" /usr/share/kryonux/logo.ansi
  [ -f "$F/logo.png" ] && install -m644 "$F/logo.png" /usr/share/kryonux/logo.png
  local f src
  install -d /etc/xdg/fastfetch
  [ -f /etc/xdg/fastfetch/config.jsonc ] || install -m644 "$F/fastfetch.jsonc" /etc/xdg/fastfetch/config.jsonc
  install -d /etc/kpkg
  install -m644 "$PKG/etc/kpkg/config.kpkg" /etc/kpkg/config.kpkg
  grep -qx fastfetch /etc/kpkg/hold 2>/dev/null || printf 'fastfetch\n' >> /etc/kpkg/hold
  for f in kryonux-users kryonux-adduser kryonux-fix kryonux-firewall kryonux-audit; do
    src=$F/$f
    [ -f "$src" ] || src=$F/$f.sh
    [ -f "$src" ] || return 1
    install -m755 "$src" /usr/sbin/$f
  done
  printf 'kryonux\n' > /etc/hostname
  grep -q '^ID=kryonux' /etc/os-release
}

clean() {
  rm -rf /var/cache/kpkg/distfiles/* /var/tmp/kpkg-build/* /var/tmp/recipes.tar.gz* \
    /var/tmp/kpkg-src /root/.cache /tmp/* /etc/resolv.conf
}

step kpkg-setup setup_kpkg || exit 1
step kpkg-recipes fetch_recipes || exit 1
step kryonux-package-set install_set || exit 1
step kryonux-extra-packages install_extra || exit 1
step kryonux-seed-cleanup seed_cleanup || exit 1
step kryonux-layout layout || exit 1
clean

if [ -s "$REPORT" ]; then
  say "report: $REPORT"
  cat "$REPORT" >&2
  if [ "$STRICT" = 1 ]; then
    die() { printf 'error: %s\n' "$*" >&2; exit 1; }
    die "STRICT=1: package set is incomplete"
  fi
fi
say "stage3 inside build finished"
