#!/bin/bash
set -u

VERSION=${1:-0.0.1}
STRICT=${2:-0}

say() { printf '==> %s\n' "$*"; }

F=/var/tmp/s3files
ST=/var/tmp/s3stamp
PKG=/var/tmp/kpkg-src
KRY=/var/tmp/kryntal-src
L=/var/tmp/s3log
REPORT=/var/tmp/kryonux-report.txt
PACKAGE_LIST=${STAGE3_PACKAGE_LIST:-$F/kryonux-packages.list}
case $PACKAGE_LIST in /*) ;; *) PACKAGE_LIST=$F/$PACKAGE_LIST ;; esac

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
  sed -i '/^build_user=/d;/^allow_root_build=/d' /etc/kpkg/kpkg.conf
  if id kpkg-build >/dev/null 2>&1; then
    printf 'build_user=kpkg-build\n' >> /etc/kpkg/kpkg.conf
  else
    say "the kpkg-build user could not be created, builds in this chroot fall back to root"
    export KPKG_ALLOW_ROOT_BUILD=1
  fi
}

id kpkg-build >/dev/null 2>&1 || export KPKG_ALLOW_ROOT_BUILD=1

base_layout() {
  local d
  for d in /etc /usr/bin /usr/sbin /usr/lib /usr/lib64 /usr/include /usr/share /usr/local/bin /usr/local/sbin \
           /var/log /var/lib /var/cache /var/tmp /var/db/kpkg /boot /home /root /mnt /opt /srv \
           /lib/modules /run /proc /sys /dev /tmp; do
    install -d "$d"
  done
  chmod 1777 /tmp /var/tmp
  chmod 700 /root
  # merged /usr: /bin /sbin /lib /lib64 are symlinks into /usr
  local l
  for l in bin sbin lib lib64; do
    [ -e "/usr/$l" ] || [ "$l" = lib64 ] || continue
    if [ -L "/$l" ]; then continue; fi
    [ -d "/$l" ] || { ln -s "usr/$l" "/$l"; continue; }
    [ "$(ls -A "/$l" | wc -l)" = 0 ] && { rmdir "/$l" && ln -s "usr/$l" "/$l"; }
  done
  [ -e /var/run ] || ln -s ../run /var/run
  # dynamic linker config
  install -d /etc/ld.so.conf.d
  [ -f /etc/ld.so.conf ] || printf 'include /etc/ld.so.conf.d/*.conf\n' > /etc/ld.so.conf
  grep -qxF /usr/local/lib /etc/ld.so.conf.d/*.conf /etc/ld.so.conf 2>/dev/null || printf '/usr/local/lib\n' > /etc/ld.so.conf.d/00-local.conf
  ldconfig || return 1
  # account databases and groups
  touch /etc/passwd /etc/group /etc/shadow /etc/gshadow
  grep -q '^root:' /etc/passwd || echo 'root:x:0:0:root:/root:/bin/bash' >> /etc/passwd
  grep -q '^root:' /etc/group || echo 'root:x:0:' >> /etc/group
  grep -q '^root:' /etc/shadow || echo 'root:!:19000:0:99999:7:::' >> /etc/shadow
  grep -q '^root:' /etc/gshadow || echo 'root:*::' >> /etc/gshadow
  chmod 644 /etc/passwd /etc/group
  chmod 600 /etc/shadow /etc/gshadow
  grep -q '^nobody:' /etc/passwd || echo 'nobody:x:65534:65534:nobody:/:/usr/sbin/nologin' >> /etc/passwd
  grep -q '^nogroup:' /etc/group || echo 'nogroup:x:65534:' >> /etc/group
  grep -q '^nogroup:' /etc/gshadow || echo 'nogroup:*::' >> /etc/gshadow
  grep -q '^nobody:' /etc/shadow || echo 'nobody:!:19000:0:99999:7:::' >> /etc/shadow
  KRYONUX_ROOT= bash "$F/kryonux-users.sh" || return 1
  ensure_build_user
  pwck -r >/dev/null 2>&1 || true
  # OpenRC
  [ -x /usr/sbin/openrc-init ] || [ -x /sbin/openrc-init ] || return 1
  install -d /etc/runlevels/sysinit /etc/runlevels/boot /etc/runlevels/default /etc/runlevels/shutdown
  [ -e /sbin/init ] || ln -sf openrc-init /sbin/init
  [ -f /etc/os-release ] || return 1
}

install_udev() {
  [ -f "$F/udev.initd" ] || { echo "error: $F/udev.initd is missing" >&2; return 1; }
  command -v udevd >/dev/null && command -v udevadm >/dev/null || return 0
  install -d /etc/init.d /etc/runlevels/sysinit
  install -m755 "$F/udev.initd" /etc/init.d/udev
  ln -sf /etc/init.d/udev /etc/runlevels/sysinit/udev
}

install_syslog() {
  local f
  for f in syslog-ng.initd syslog-ng.confd syslog-ng.conf; do
    [ -f "$F/$f" ] || { echo "error: $F/$f is missing" >&2; return 1; }
  done
  install -d /etc/init.d /etc/conf.d /etc/syslog-ng /etc/runlevels/default /var/lib/syslog-ng
  install -m755 "$F/syslog-ng.initd" /etc/init.d/syslog-ng
  install -m644 "$F/syslog-ng.confd" /etc/conf.d/syslog-ng
  install -m644 "$F/syslog-ng.conf" /etc/syslog-ng/syslog-ng.conf
  ln -sf /etc/init.d/syslog-ng /etc/runlevels/default/syslog-ng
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
CONF
  ensure_build_user
  install -m644 "$PKG/etc/kpkg/kryonux.pub" /etc/kpkg/kryonux.pub
  install -m644 "$PKG/etc/kpkg/recipes.pub" /etc/kpkg/recipes.pub
  [ ! -f "$PKG/etc/kpkg/binhost.pub" ] || install -m644 "$PKG/etc/kpkg/binhost.pub" /etc/kpkg/binhost.pub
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
  # keep a copy of the seed C++ target headers in the generic g++ search path
  local cv ver
  for cv in "$mh"/c++/*; do
    [ -d "$cv" ] || continue
    ver=${cv##*/}
    mkdir -p "/usr/include/c++/$ver/x86_64-linux-gnu"
    cp -an "$cv"/. "/usr/include/c++/$ver/x86_64-linux-gnu/" 2>/dev/null || true
  done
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
  bash "$F/seed-glibc.sh" || return 1
  [ -d /var/db/kpkg/installed/toolchain/gcc ] || return 0
  rm -rf /usr/include/x86_64-linux-gnu/c++
  rmdir /usr/include/x86_64-linux-gnu 2>/dev/null || true
  say "removed the last seed C++ multiarch headers"
}

fix_seed_libs() {
  [ -d /var/db/kpkg/installed/system/openssl ] || return 0
  local d f t n=0 newdir= newssl newcry
  for d in /usr/lib /usr/lib64; do
    if [ -e "$d/libssl.so.3" ] && [ -e "$d/libcrypto.so.3" ]; then
      newdir=$d
      break
    fi
  done
  if [ -z "$newdir" ]; then
    echo "error: system/openssl is installed but /usr/lib has no libssl.so.3 and libcrypto.so.3" >&2
    return 1
  fi
  newssl=$(readlink -f "$newdir/libssl.so.3")
  newcry=$(readlink -f "$newdir/libcrypto.so.3")
  for d in /lib/x86_64-linux-gnu /usr/lib/x86_64-linux-gnu; do
    [ -d "$d" ] || continue
    for f in "$d"/libssl.so "$d"/libssl.so.3 "$d"/libcrypto.so "$d"/libcrypto.so.3; do
      [ -e "$f" ] || [ -L "$f" ] || continue
      case $f in */libssl.so*) t=$newssl ;; *) t=$newcry ;; esac
      [ "$(readlink -f "$f" 2>/dev/null)" = "$t" ] && continue
      ln -sfn "$t" "$f" || return 1
      n=$((n+1))
    done
  done
  [ "$n" = 0 ] || say "seed libssl and libcrypto in x86_64-linux-gnu now point to $newdir ($n links)"
  rm -f /etc/ld.so.conf.d/00-kryonux-lib.conf
  ldconfig
  if ! env -i /usr/bin/tail -n 1 /dev/null || ! env -i /usr/bin/cat /dev/null; then
    echo "error: the seed tools stopped working after ldconfig" >&2
    return 1
  fi
}

bootstrap_pkg() {
  local p=$1 log
  [ -d "/var/db/kpkg/installed/$p" ] && return 0
  say "bootstrap: $p"
  log=$L/bootstrap-$(printf '%s' "$p" | tr / -).log
  if ! kpkg --no-strict-sandbox install -y --force "$p" > "$log" 2>&1; then
    show_build_log "$log"
    echo "$p" >> "$REPORT"
    return 1
  fi
}

check_cxx() {
  command -v c++ >/dev/null 2>&1 || { say "warning: no c++ in PATH, C++ check skipped"; return 0; }
  printf '#include <cstdlib>\n#include <iostream>\nint main() { std::cout << "ok" << std::endl; return EXIT_SUCCESS; }\n' \
    | c++ -std=c++11 -x c++ - -o /dev/null || return 1
  say "C++11 compiler check passed"
}

bootstrap_base() {
  local p
  for p in system/linux-headers system/glibc; do
    bootstrap_pkg "$p" || return 1
  done
  isolate_headers
  bash "$F/seed-glibc.sh" || return 1
  bootstrap_pkg system/openssl || return 1
  isolate_headers
  fix_seed_libs || return 1
  check_cxx || { echo "error: c++ cannot compile a C++11 program after isolate_headers" >&2; return 1; }
}

show_build_log() {
  local log=$1 pkg bl
  {
    echo "----- kpkg messages from $log -----"
    grep -a '^kpkg:' "$log" | tail -40 || true
    echo "----- last 80 lines of $log (kpkg output) -----"
    tail -80 "$log" || true
    echo "----- end of $log -----"
  } 2>&1 | tee -a "$REPORT" >&2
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
  if [ ! -f "$PACKAGE_LIST" ]; then
    echo "error: package list not found: $PACKAGE_LIST" >&2
    return 1
  fi
  say "package list: $PACKAGE_LIST"
  isolate_headers
  fix_compiler_links
  bootstrap_base || return 1
  while read -r line; do
    case $line in ''|\#*) continue ;; esac
    say "install: $line"
    log=$L/$(printf '%s' "$line" | tr / -).log
    if kpkg --no-strict-sandbox install -y --force --overwrite "$line" > "$log" 2>&1; then
      ok=$((ok+1))
      isolate_headers
      fix_compiler_links
      fix_seed_libs || true
      bash "$F/seed-glibc.sh" || return 1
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
  done < "$PACKAGE_LIST"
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
      fix_seed_libs || true
      say "extra: $line installed"
    else
      say "extra: $line skipped, see $log"
    fi
  done < "$F/kryonux-extra.list"
  return 0
}

install_kryntal() {
  [ -f "$KRY/Makefile" ] || { say "warning: kryntal sources are missing, the default shell stays bash"; return 0; }
  make -C "$KRY" clean >/dev/null 2>&1 || true
  if ! make -C "$KRY" PREFIX=/usr kryntal >/dev/null 2>&1 || ! "$KRY/install.sh" --prefix /usr >/dev/null 2>&1 || ! /usr/bin/kryntal --version >/dev/null 2>&1; then
    say "warning: kryntal did not build, the default shell stays bash"
    return 0
  fi
  touch /etc/shells
  [ -x /usr/bin/kryntal-login ] || { say "warning: kryntal-login is missing, the default shell stays bash"; return 0; }
  for s in /bin/sh /usr/bin/kryntal /usr/bin/kryntal-login; do grep -qxF "$s" /etc/shells || echo "$s" >> /etc/shells; done
  install -d /etc/default
  if grep -q '^SHELL=' /etc/default/useradd 2>/dev/null; then
    sed -i 's|^SHELL=.*|SHELL=/usr/bin/kryntal-login|' /etc/default/useradd
  else
    echo 'SHELL=/usr/bin/kryntal-login' >> /etc/default/useradd
  fi
  usermod -s /bin/sh root >/dev/null 2>&1 || true
  say "kryntal-login (kryntal with a /bin/sh fallback) is the default shell of new users, root keeps /bin/sh"
}

layout() {
  install -d /usr/share/kryonux
  [ -f "$F/logo.txt" ] && install -m644 "$F/logo.txt" /usr/share/kryonux/logo.txt
  [ -f "$F/logo.ansi" ] && install -m644 "$F/logo.ansi" /usr/share/kryonux/logo.ansi
  [ -f "$F/logo.png" ] && install -m644 "$F/logo.png" /usr/share/kryonux/logo.png
  local f src
  install -d /etc/xdg/fastfetch
  install -m644 "$F/fastfetch.jsonc" /etc/xdg/fastfetch/config.jsonc
  install -m644 "$F/logo-classic.txt" /etc/xdg/fastfetch/logo-classic.txt
  install -d /etc/kpkg
  install -m644 "$PKG/etc/kpkg/config.kpkg" /etc/kpkg/config.kpkg
  grep -qx fastfetch /etc/kpkg/hold 2>/dev/null || printf 'fastfetch\n' >> /etc/kpkg/hold
  for f in kryonux-users kryonux-adduser kryonux-fix kryonux-firewall kryonux-audit kryonux-desktop kryonux-desktop-check; do
    src=$F/$f
    [ -f "$src" ] || src=$F/$f.sh
    [ -f "$src" ] || return 1
    install -m755 "$src" /usr/sbin/$f
  done
  install -d /usr/share/kryonux
  install -m644 "$F/kryonux-desktop.list" /usr/share/kryonux/kryonux-desktop.list
  printf 'kryonux\n' > /etc/hostname
  grep -q '^ID=kryonux' /etc/os-release
}

clean() {
  rm -rf /var/cache/kpkg/distfiles/* /var/tmp/kpkg-build/* /var/tmp/recipes.tar.gz* \
    /var/tmp/kpkg-src /root/.cache /tmp/* /etc/resolv.conf
}

smoke_check() {
  local d f t new newcry rc=0 w=/var/tmp/s3smoke b lib p
  new=$(readlink -f /usr/lib/libssl.so.3 2>/dev/null) || new=
  newcry=$(readlink -f /usr/lib/libcrypto.so.3 2>/dev/null) || newcry=
  if [ ! -f "$new" ] || [ ! -f "$newcry" ]; then
    echo "error: /usr/lib/libssl.so.3 or /usr/lib/libcrypto.so.3 is missing" >&2
    return 1
  fi
  grep -qa OPENSSL_3.2.0 "$new" || echo "warning: $new does not export OPENSSL_3.2.0" >&2
  for d in /lib/x86_64-linux-gnu /usr/lib/x86_64-linux-gnu; do
    for f in "$d"/libssl.so.3 "$d"/libcrypto.so.3; do
      [ -e "$f" ] || continue
      case $f in */libssl.so*) t=$new ;; *) t=$newcry ;; esac
      if [ "$(readlink -f "$f")" != "$t" ]; then
        echo "error: the seed library $f shadows $t" >&2
        rc=1
      fi
    done
  done
  rm -rf "$w"
  mkdir -p "$w"
  cat > "$w/t.c" <<'SRC'
#include <openssl/crypto.h>
#include <openssl/opensslv.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
	const char *r = OpenSSL_version(OPENSSL_VERSION);
	printf("%s\n", r);
	return strcmp(r, OPENSSL_VERSION_TEXT) != 0;
}
SRC
  cp "$w/t.c" "$w/t.cpp"
  cc -o "$w/t_c" "$w/t.c" -Wl,--no-as-needed -lssl -lcrypto || return 1
  c++ -o "$w/t_cpp" "$w/t.cpp" -Wl,--no-as-needed -lssl -lcrypto || return 1
  for b in t_c t_cpp; do
    env -i PATH=/usr/bin:/bin "$w/$b" || { echo "error: $b does not run with the new OpenSSL" >&2; rc=1; }
    for lib in libssl.so.3 libcrypto.so.3; do
      p=$(ldd "$w/$b" | awk -v l="$lib" '$1 == l { print $3 }')
      case $lib in libssl*) t=$new ;; *) t=$newcry ;; esac
      if [ -z "$p" ] || [ "$(readlink -f "$p")" != "$t" ]; then
        echo "error: $b loads $lib from '$p', expected $t" >&2
        rc=1
      fi
    done
  done
  if [ -d /var/db/kpkg/installed/system/zlib ]; then
    printf '#include <zlib.h>\n#include <stdio.h>\nint main(void){puts(zlibVersion());return 0;}\n' > "$w/z.c"
    cc -o "$w/z" "$w/z.c" -lz && "$w/z" || { echo "error: the zlib test program failed" >&2; rc=1; }
  fi
  if [ -d /var/db/kpkg/installed/libs/json-c ]; then
    printf '#include <json-c/json.h>\n#include <stdio.h>\nint main(void){puts(json_c_version());return 0;}\n' > "$w/j.c"
    cc -o "$w/j" "$w/j.c" -ljson-c && "$w/j" || { echo "error: the json-c test program failed" >&2; rc=1; }
  fi
  rm -rf "$w"
  [ "$rc" = 0 ] && say "smoke check passed: OpenSSL libraries come from $(dirname "$new")"
  return "$rc"
}

step kpkg-setup setup_kpkg || exit 1
step kpkg-recipes fetch_recipes || exit 1
if [ "${STAGE3_SMOKE:-0}" = 1 ]; then
  step kryonux-package-set install_set || { [ -s "$REPORT" ] && cat "$REPORT" >&2; exit 1; }
  step kryonux-smoke-check smoke_check || exit 1
  say "stage3 smoke build finished"
  exit 0
fi
step kryonux-package-set install_set || exit 1
step kryonux-extra-packages install_extra || exit 1
step kryonux-seed-cleanup seed_cleanup || exit 1
step kryonux-layout layout || exit 1
step kryonux-base-layout base_layout || exit 1
step kryonux-syslog install_syslog || exit 1
step kryonux-udev install_udev || exit 1
step kryonux-kryntal install_kryntal || exit 1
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
