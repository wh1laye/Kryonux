#!/bin/bash
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ARGS=()
for a in "$@"; do
  if [ "$a" = "--require-stress" ]; then KPKG_REQUIRE_STRESS=1; else ARGS+=("$a"); fi
done
KPKG_REQUIRE_STRESS=${KPKG_REQUIRE_STRESS:-0}
SRC=${ARGS[0]:-$(dirname "$HERE")/kpkg}
[ -f "$SRC/kpkg.c" ] || { printf 'no kpkg sources in %s\n' "$SRC" >&2; exit 1; }

T=$(mktemp -d /var/tmp/kpkg-test.XXXXXX)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/db" "$T/tree" "$T/src" "$T/work" "$T/dist"

cat > "$T/kpkg.conf" <<CONF
repo=$T/tree
distdir=$T/dist
binpkgdir=$T/binpkgs
workdir=$T/work
jobs=2
snapshots=0
CONF

make -C "$SRC" clean >/dev/null
cp "$SRC"/*.c "$SRC"/*.h "$T/"
gcc -O2 -std=gnu17 -Wall -Wextra -Wsign-conversion -Wformat=2 -Wno-format-truncation \
  -fstack-protector-strong -fPIE -D_FORTIFY_SOURCE=3 ${KPKG_TEST_CFLAGS:-} \
  -DCONF="\"$T/kpkg.conf\"" -DREPOSCONF="\"$T/repos.conf\"" -DPKGOPTS="\"$T/package.kpkg\"" -DUSERCONF="\"$T/config.kpkg\"" -DDBDIR="\"$T/db\"" -DJOURNALDIR="\"$T/jr\"" -DLOCKFILE="\"$T/lock\"" -DHOLDFILE="\"$T/hold\"" -DMOUNTINFO="\"$T/mountinfo\"" -DTOPMNT="\"$T/topmnt\"" \
  -pie -Wl,-z,relro,-z,now -o "$T/kpkg" \
  "$T"/kpkg.c "$T"/util.c "$T"/lock.c "$T"/recipe.c "$T"/db.c "$T"/build.c "$T"/cmds.c "$T"/snap.c "$T"/update.c "$T"/check.c "$T"/binpkg.c "$T"/foreign.c

mkdir -p "$T/pkg/hello-1.0"
printf '#!/bin/sh\necho configured\n' > "$T/pkg/hello-1.0/configure"
chmod +x "$T/pkg/hello-1.0/configure"
printf 'all:\n\tprintf "#!/bin/sh\\necho hello\\n" > hello\ninstall:\n\tmkdir -p $(DESTDIR)/usr/bin\n\tcp hello $(DESTDIR)/usr/bin/hello\n\tchmod 755 $(DESTDIR)/usr/bin/hello\n' > "$T/pkg/hello-1.0/Makefile"
tar -czf "$T/src/hello-1.0.tar.gz" -C "$T/pkg" hello-1.0

mkdir -p "$T/tree/libs/hellolib/hellolib-1.0" "$T/tree/editors/hello/hello-1.0" "$T/tree/editors/broken/broken-1.0"
cat > "$T/tree/libs/hellolib/hellolib-1.0/hellolib-1.0.kpkg" <<CPR
PACKAGE=hellolib
VERSION=1.0
DESCRIPTION="Test library"
LICENSE="MIT"
SRC_URI="$T/src/hello-1.0.tar.gz -> hellolib-1.0.tar.gz"
CPR
cat > "$T/tree/editors/hello/hello-1.0/hello-1.0.kpkg" <<CPR
PACKAGE=hello
VERSION=1.0
DESCRIPTION="Test editor"
LICENSE="MIT"
SRC_URI="$T/src/hello-1.0.tar.gz"
DEPEND="libs/hellolib"
RDEPEND="libs/hellolib"
CPR
printf 'PACKAGE=broken\nVERSION=1.0\nRDEPEND="\n' > "$T/tree/editors/broken/broken-1.0/broken-1.0.kpkg"

pass=0; fail=0
SBX=""
if ! unshare -n true >/dev/null 2>&1; then SBX=--no-strict-sandbox; fi
run() { "$T/kpkg" $SBX "$@" >"$T/out" 2>&1 </dev/null; echo $?; }
check() {
  local name=$1 want=$2 code=$3 text=$4
  if [ "$code" = "$want" ] && grep -qF -- "$text" "$T/out"; then
    printf 'PASS  %s\n' "$name"; pass=$((pass+1))
  else
    printf 'FAIL  %s (exit %s, wanted %s, text "%s")\n' "$name" "$code" "$want" "$text"; fail=$((fail+1))
    sed -n '1,12p' "$T/out"
  fi
}

check version 0 "$(run version)" "kpkg "
check help 0 "$(run help)" "standalone source package manager"
check search 0 "$(run search hello)" "editors/hello 1.0"
check info 0 "$(run info hello)" "libs/hellolib"
check plan 0 "$(run install -p hello)" "libs/hellolib-1.0 (dependency)"
check plan-target 0 "$(run install -p hello)" "editors/hello-1.0"
check broken 1 "$(run install -p broken)" "unterminated quoted value"
check not-installed 1 "$(run remove -p hello)" "is not installed"
check empty-list 0 "$(run list)" "no packages installed"
check owns 1 "$(run owns /usr/bin/definitely-not-tracked)" "untracked"
check clean-pretend 0 "$(run clean -p)" "would clear distfiles"
check upgrade-pretend 0 "$(run upgrade -p)" "up to date"
check doctor 1 "$(run doctor)" "system id"

FD="$T/foreign"
mkdir -p "$FD/deb/control" "$FD/deb/data/usr/bin" "$FD/deb/data/usr/lib/x86_64-linux-gnu" "$FD/deb/data/usr/lib/systemd/system"
printf '#!/bin/sh\necho deb\n' > "$FD/deb/data/usr/bin/kpkg-test-deb"
chmod 4755 "$FD/deb/data/usr/bin/kpkg-test-deb"
echo data > "$FD/deb/data/usr/lib/x86_64-linux-gnu/kpkg-test.dat"
echo unit > "$FD/deb/data/usr/lib/systemd/system/kpkg-test.service"
printf 'Package: kpkg-test-deb\nVersion: 1:2.0-1\nArchitecture: amd64\nDescription: test\n' > "$FD/deb/control/control"
printf '2.0\n' > "$FD/debian-binary"
tar -cJf "$FD/control.tar.xz" -C "$FD/deb/control" .
tar -cJf "$FD/data.tar.xz" -C "$FD/deb/data" .
(cd "$FD" && ar rc t.deb debian-binary control.tar.xz data.tar.xz)
mkdir -p "$FD/arch/boot"
printf 'pkgname = kpkg-test-arch\npkgver = 1.0-1\narch = any\n' > "$FD/arch/.PKGINFO"
echo x > "$FD/arch/boot/kpkg-test"
tar -cJf "$FD/bad.pkg.tar.xz" -C "$FD/arch" .PKGINFO boot
check foreign-pretend 0 "$(KPKG_FORCE=1 run install -p "$FD/t.deb")" "foreign/kpkg-test-deb-1_2.0-1"
check foreign-units 0 "$(KPKG_FORCE=1 run install -p "$FD/t.deb")" "write your own OpenRC script"
check foreign-protected 1 "$(KPKG_FORCE=1 run install -p "$FD/bad.pkg.tar.xz")" "protected path /boot/kpkg-test"

mkdir -p "$T/rec"
SUM=$(sha256sum "$T/src/hello-1.0.tar.gz" | awk '{print $1}')
cat > "$T/rec/good-1.0.kpkg" <<REC
PACKAGE=good
VERSION=1.0
DESCRIPTION="Good recipe"
LICENSE="MIT"
SRC_URI="$T/src/hello-1.0.tar.gz -> good-1.0.tar.gz"
SHA256="$SUM"
build() {
  make
}
install() {
  make DESTDIR="\$DESTDIR" install
}
REC
printf 'PACKAGE=nodesc\nVERSION=1.0\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/nodesc-1.0.kpkg"
printf 'PACKAGE=nosum\nVERSION=1.0\nDESCRIPTION="No checksum"\nLICENSE="MIT"\nSRC_URI="%s"\n' "$T/src/hello-1.0.tar.gz" > "$T/rec/nosum-1.0.kpkg"
printf 'PACKAGE=oldnames\nVERSION=1.0\nDESCRIPTION="Old names"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\nsrc_compile() {\n  make\n}\nsrc_install() {\n  make DESTDIR="$DESTDIR" install\n}\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/oldnames-1.0.kpkg"
printf 'PACKAGE=dupfunc\nVERSION=1.0\nDESCRIPTION="Duplicate"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\nbuild() {\n  make\n}\nbuild() {\n  make\n}\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/dupfunc-1.0.kpkg"
mkdir -p "$T/tree/tools/badsum/badsum-1.0"
printf 'PACKAGE=badsum\nVERSION=1.0\nDESCRIPTION="Wrong checksum"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\n' "$T/src/hello-1.0.tar.gz" "0000000000000000000000000000000000000000000000000000000000000000" > "$T/tree/tools/badsum/badsum-1.0/badsum-1.0.kpkg"

check lint-good 0 "$(run lint "$T/rec/good-1.0.kpkg")" "ok:"
check lint-no-description 1 "$(run lint "$T/rec/nodesc-1.0.kpkg")" "DESCRIPTION is missing"
check lint-no-sha256 1 "$(run lint "$T/rec/nosum-1.0.kpkg")" "SHA256 is missing"
check lint-legacy-names 0 "$(run lint "$T/rec/oldnames-1.0.kpkg")" "ok:"
check lint-duplicate-function 1 "$(run lint "$T/rec/dupfunc-1.0.kpkg")" "dupfunc"
printf 'PACKAGE=patchlevel\nVERSION=9.9p1\nDESCRIPTION="Letter in the version"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/patchlevel-9.9p1.kpkg"
check lint-version-with-letters 0 "$(run lint "$T/rec/patchlevel-9.9p1.kpkg")" "ok:"
printf 'PACKAGE=badver\nVERSION=1.0 beta\nDESCRIPTION="Bad"\nLICENSE="MIT"\nSRC_URI="x"\nSHA256="y"\n' > "$T/rec/badver-1.kpkg"
check lint-bad-version 1 "$(run lint "$T/rec/badver-1.kpkg")" "invalid characters"
check lint-no-args 1 "$(run lint)" "specify at least one"
check lint-missing-file 1 "$(run lint "$T/rec/absent.kpkg")" "absent"
check local-plan 0 "$(run install -p "$T/rec/good-1.0.kpkg")" "local/good-1.0"
check local-bad-file 1 "$(run install -p "$T/rec/dupfunc-1.0.kpkg")" "not a valid recipe"

cp "$T/rec/nosum-1.0.kpkg" "$T/rec/fill-1.0.kpkg"
sed -i 's/PACKAGE=nosum/PACKAGE=fill/' "$T/rec/fill-1.0.kpkg"
check checksum-writes 0 "$(run checksum "$T/rec/fill-1.0.kpkg")" "SHA256 written"
if grep -qF "SHA256=\"$SUM\"" "$T/rec/fill-1.0.kpkg"; then printf 'PASS  checksum-value\n'; pass=$((pass+1)); else printf 'FAIL  checksum-value\n'; fail=$((fail+1)); fi
check checksum-then-lint 0 "$(run lint "$T/rec/fill-1.0.kpkg")" "ok:"
run checksum "$T/rec/fill-1.0.kpkg" >/dev/null
if [ "$(grep -c '^SHA256=' "$T/rec/fill-1.0.kpkg")" = 1 ]; then printf 'PASS  checksum-idempotent\n'; pass=$((pass+1)); else printf 'FAIL  checksum-idempotent\n'; fail=$((fail+1)); fi
check checksum-missing-source 1 "$(run checksum "$T/rec/dupfunc-1.0.kpkg")" "dupfunc"
chmod 755 "$T"
if [ "$(id -u)" = 0 ] && ! id kpkg-build >/dev/null 2>&1; then export KPKG_ALLOW_ROOT_BUILD=1; fi
if [ "$(id -u)" = 0 ]; then
  check install-asks-without-yes 1 "$(KPKG_FORCE=1 run install badsum)" "pass -y"
  check checksum-mismatch-blocks-install 1 "$(KPKG_FORCE=1 run install -y badsum)" "SHA256 mismatch"
  check assume-yes-env 1 "$(KPKG_ASSUME_YES=1 KPKG_FORCE=1 run install badsum)" "SHA256 mismatch"
fi
: > "$T/config.kpkg"
chmod 644 "$T/config.kpkg"
check config-empty-loads 1 "$(run doctor)" "config.kpkg"
printf 'JOBS=3\nCFLAGS="-O2 -pipe"\nBOGUS=1\nLDFLAGS="-wrapper evil"\n' > "$T/config.kpkg"
check config-unknown-key 0 "$(run list)" "unknown option BOGUS"
check config-bad-flags 0 "$(run list)" "LDFLAGS has unsupported"
check plan-shows-source 0 "$(run install -p "$T/rec/good-1.0.kpkg")" "source $T/src/hello-1.0.tar.gz"
check plan-shows-description 0 "$(run install -p "$T/rec/good-1.0.kpkg")" "Good recipe"
check plan-shows-sha256 0 "$(run install -p "$T/rec/good-1.0.kpkg")" "sha256 "
printf 'PACKAGE=plain\nVERSION=1.0\nDESCRIPTION="Plain http"\nLICENSE="MIT"\nSRC_URI="http://example.org/a.tar.gz"\nSHA256="%s"\n' "$SUM" > "$T/rec/plain-1.0.kpkg"
check lint-http-refused 1 "$(run lint "$T/rec/plain-1.0.kpkg")" "must use https"
printf 'PACKAGE=skip\nVERSION=1.0\nDESCRIPTION="Skip"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\nSKIP_CHECKSUM="yes"\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/skip-1.0.kpkg"
check lint-no-skip-field 1 "$(run lint "$T/rec/skip-1.0.kpkg")" "unknown header field SKIP_CHECKSUM"
printf 'PACKAGE=short\nVERSION=1.0\nDESCRIPTION="Short"\nLICENSE="MIT"\nSRC_URI="%s %s"\nSHA256="%s"\n' "$T/src/hello-1.0.tar.gz" "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/short-1.0.kpkg"
check lint-checksum-count 1 "$(run lint "$T/rec/short-1.0.kpkg")" "2 sources but 1 checksums"
check update-unsigned-gone 1 "$(KPKG_FORCE=1 run update --unsigned)" "usage: kpkg update [--force]"
printf 'tree\n' > "$T/fake-tree.tar.gz"
check sync-needs-signature 1 "$(KPKG_FORCE=1 run sync --file "$T/fake-tree.tar.gz")" "without a minisign signature is refused"
mkdir -p "$T/ctree/libs/ok/ok-1.0"
cp "$T/rec/good-1.0.kpkg" "$T/ctree/libs/ok/ok-1.0/ok-1.0.kpkg"
sed -i 's/PACKAGE=good/PACKAGE=ok/' "$T/ctree/libs/ok/ok-1.0/ok-1.0.kpkg"
check tree-check-good 0 "$(run check "$T/ctree")" "1 recipes checked, 0 problems"
mkdir -p "$T/ctree/libs/badcat/badcat-1.0" "$T/ctree/weird/x/x-1.0"
printf 'PACKAGE=badcat\nVERSION=1.0\nDESCRIPTION="Needs a missing dependency"\nLICENSE="MIT"\nDEPEND="libs/nothing"\n' > "$T/ctree/libs/badcat/badcat-1.0/badcat-1.0.kpkg"
check tree-check-missing-dep 1 "$(run check "$T/ctree")" "dependency libs/nothing has no recipe"
check tree-check-category 1 "$(run check "$T/ctree")" "unknown category weird"
rm -rf "$T/ctree/libs/badcat" "$T/ctree/weird"
check tree-check-clean 0 "$(run check "$T/ctree")" "1 recipes checked, 0 problems"
check unknown-command 1 "$(run frobnicate)" "usage"

check hold-empty 0 "$(run hold)" "no packages are held"
check hold-add 0 "$(run hold fastfetch)" "fastfetch is held"
check hold-list 0 "$(run hold)" "fastfetch"
run hold fastfetch >/dev/null
if [ "$(grep -c '^fastfetch$' "$T/hold")" = 1 ]; then printf 'PASS  hold-idempotent\n'; pass=$((pass+1)); else printf 'FAIL  hold-idempotent\n'; fail=$((fail+1)); fi
check hold-invalid-name 1 "$(run hold 'bad name')" "invalid package name"
check hold-release 0 "$(run unhold fastfetch)" "is released"
if ! grep -q fastfetch "$T/hold"; then printf 'PASS  hold-file-cleared\n'; pass=$((pass+1)); else printf 'FAIL  hold-file-cleared\n'; fail=$((fail+1)); fi

if [ "$(id -u)" = 0 ]; then
  mkdir -p "$T/e2e/e2e-1.0"
  echo data > "$T/e2e/e2e-1.0/README"
  tar -czf "$T/src/e2e-1.0.tar.gz" -C "$T/e2e" e2e-1.0
  E2ESUM=$(sha256sum "$T/src/e2e-1.0.tar.gz" | awk '{print $1}')
  mkrec() {
    cat > "$T/rec/e2e-$1.kpkg" <<REC
PACKAGE=e2e
VERSION=$1
DESCRIPTION="End to end test package"
LICENSE="MIT"
SRC_URI="$T/src/e2e-1.0.tar.gz"
SHA256="$E2ESUM"
configure() {
  true
}
build() {
  test -f README
}
install() {
  mkdir -p "\$DESTDIR/etc" "\$DESTDIR/usr/local/bin"
  printf '%s\n' "$2" > "\$DESTDIR/etc/kpkg-e2e.conf"
  printf '#!/bin/sh\necho e2e %s\n' "$1" > "\$DESTDIR/usr/local/bin/kpkg-e2e"
  chmod 755 "\$DESTDIR/usr/local/bin/kpkg-e2e"
}
REC
  }
  rm -f /etc/kpkg-e2e.conf /etc/kpkg-e2e.conf.kpkg-new /usr/local/bin/kpkg-e2e
  mkrec 1.0 factory-v1
  mkrec 1.1 factory-v2
  check e2e-install 0 "$(KPKG_FORCE=1 run install -y "$T/rec/e2e-1.0.kpkg")" "installed local/e2e-1.0"
  if [ -x /usr/local/bin/kpkg-e2e ] && grep -qx factory-v1 /etc/kpkg-e2e.conf; then printf 'PASS  e2e-files-installed\n'; pass=$((pass+1)); else printf 'FAIL  e2e-files-installed\n'; fail=$((fail+1)); fi
  check e2e-owns 0 "$(run owns /usr/local/bin/kpkg-e2e)" "e2e"
  printf 'mine\n' > /etc/kpkg-e2e.conf
  check e2e-upgrade 0 "$(KPKG_FORCE=1 run install -y "$T/rec/e2e-1.1.kpkg")" "installed local/e2e-1.1"
  if grep -q 'e2e 1.1' /usr/local/bin/kpkg-e2e; then printf 'PASS  e2e-binary-upgraded\n'; pass=$((pass+1)); else printf 'FAIL  e2e-binary-upgraded\n'; fail=$((fail+1)); fi
  if grep -qx mine /etc/kpkg-e2e.conf && grep -qx factory-v2 /etc/kpkg-e2e.conf.kpkg-new; then printf 'PASS  e2e-config-kept\n'; pass=$((pass+1)); else printf 'FAIL  e2e-config-kept\n'; fail=$((fail+1)); fi
  run hold e2e >/dev/null
  check e2e-held-not-downgraded 0 "$(KPKG_FORCE=1 run install -y "$T/rec/e2e-1.0.kpkg")" "is held at 1.1"
  if grep -q 'e2e 1.1' /usr/local/bin/kpkg-e2e; then printf 'PASS  e2e-hold-kept-version\n'; pass=$((pass+1)); else printf 'FAIL  e2e-hold-kept-version\n'; fail=$((fail+1)); fi
  run unhold e2e >/dev/null
  check e2e-remove 0 "$(KPKG_FORCE=1 run remove -y e2e)" "e2e"
  if [ ! -e /usr/local/bin/kpkg-e2e ]; then printf 'PASS  e2e-removed\n'; pass=$((pass+1)); else printf 'FAIL  e2e-removed\n'; fail=$((fail+1)); fi
  rm -f /etc/kpkg-e2e.conf /etc/kpkg-e2e.conf.kpkg-new /usr/local/bin/kpkg-e2e
  check build-user-missing-refused 1 "$(unset KPKG_ALLOW_ROOT_BUILD; KPKG_BUILD_USER=kpkg-missing-user KPKG_FORCE=1 run install -y "$T/rec/e2e-1.0.kpkg")" "build user kpkg-missing-user does not exist"
  check build-user-missing-hint 1 "$(unset KPKG_ALLOW_ROOT_BUILD; KPKG_BUILD_USER=kpkg-missing-user KPKG_FORCE=1 run install -y "$T/rec/e2e-1.0.kpkg")" "--allow-root-build"
  if [ ! -e /usr/local/bin/kpkg-e2e ]; then printf 'PASS  build-user-missing-nothing-installed\n'; pass=$((pass+1)); else printf 'FAIL  build-user-missing-nothing-installed\n'; fail=$((fail+1)); fi
  check allow-root-build-flag 0 "$(unset KPKG_ALLOW_ROOT_BUILD; KPKG_BUILD_USER=kpkg-missing-user KPKG_FORCE=1 run --allow-root-build install -y "$T/rec/e2e-1.0.kpkg")" "installed local/e2e-1.0"
  KPKG_FORCE=1 run remove -y e2e >/dev/null
  check allow-root-build-env 0 "$(unset KPKG_ALLOW_ROOT_BUILD; KPKG_ALLOW_ROOT_BUILD=1 KPKG_BUILD_USER=kpkg-missing-user KPKG_FORCE=1 run install -y "$T/rec/e2e-1.0.kpkg")" "installed local/e2e-1.0"
  KPKG_FORCE=1 run remove -y e2e >/dev/null
  rm -f /etc/kpkg-e2e.conf /etc/kpkg-e2e.conf.kpkg-new /usr/local/bin/kpkg-e2e
  mkdir -p "$T/who/who-1.0"
  echo data > "$T/who/who-1.0/README"
  tar -czf "$T/src/who-1.0.tar.gz" -C "$T/who" who-1.0
  WHOSUM=$(sha256sum "$T/src/who-1.0.tar.gz" | awk '{print $1}')
  cat > "$T/rec/who-1.0.kpkg" <<REC
PACKAGE=who
VERSION=1.0
DESCRIPTION="Build user test package"
LICENSE="MIT"
SRC_URI="$T/src/who-1.0.tar.gz"
SHA256="$WHOSUM"
configure() {
  true
}
build() {
  id -un > who-build
}
install() {
  mkdir -p "\$DESTDIR/usr/local/share"
  cp who-build "\$DESTDIR/usr/local/share/kpkg-who-test"
}
REC
  WANTUSER=root
  if id kpkg-build >/dev/null 2>&1; then WANTUSER=kpkg-build; fi
  check build-phase-user 0 "$(KPKG_FORCE=1 run install -y "$T/rec/who-1.0.kpkg")" "installed local/who-1.0"
  if [ "$(cat /usr/local/share/kpkg-who-test 2>/dev/null)" = "$WANTUSER" ]; then printf 'PASS  build-phase-runs-as-%s\n' "$WANTUSER"; pass=$((pass+1)); else printf 'FAIL  build-phase-runs-as-%s\n' "$WANTUSER"; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y who >/dev/null
  rm -f /usr/local/share/kpkg-who-test
  mkpk() {
    mkdir -p "$T/$1/$1-1.0"
    echo data > "$T/$1/$1-1.0/README"
    tar -czf "$T/src/$1-1.0.tar.gz" -C "$T/$1" "$1-1.0"
    MKSUM=$(sha256sum "$T/src/$1-1.0.tar.gz" | awk '{print $1}')
  }
  mkpk netbox
  cat > "$T/rec/netbox-1.0.kpkg" <<REC
PACKAGE=netbox
VERSION=1.0
DESCRIPTION="Network sandbox test package"
LICENSE="MIT"
SRC_URI="$T/src/netbox-1.0.tar.gz"
SHA256="$MKSUM"
configure() {
  true
}
build() {
  grep -c ':' /proc/net/dev > nets
}
install() {
  mkdir -p "\$DESTDIR/usr/local/share"
  cp nets "\$DESTDIR/usr/local/share/kpkg-net-test"
  echo data > "\$DESTDIR/usr/local/share/kpkg-own-test"
}
REC
  check sandbox-build-runs 0 "$(KPKG_FORCE=1 run install -y "$T/rec/netbox-1.0.kpkg")" "installed local/netbox-1.0"
  NETS=$(cat /usr/local/share/kpkg-net-test 2>/dev/null)
  if [ "$NETS" = 1 ] || grep -qF "network sandbox unavailable" "$T/out"; then printf 'PASS  network-sandbox-or-clear-fallback\n'; pass=$((pass+1)); else printf 'FAIL  network-sandbox-or-clear-fallback (interfaces: %s)\n' "$NETS"; fail=$((fail+1)); fi
  if [ "$(stat -c %U /usr/local/share/kpkg-own-test 2>/dev/null)" = root ]; then printf 'PASS  staged-image-owned-by-root\n'; pass=$((pass+1)); else printf 'FAIL  staged-image-owned-by-root\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y netbox >/dev/null
  rm -f /usr/local/share/kpkg-net-test /usr/local/share/kpkg-own-test
  check sandbox-off-flag 0 "$(KPKG_FORCE=1 run --no-network-sandbox install -y "$T/rec/netbox-1.0.kpkg")" "installed local/netbox-1.0"
  HOSTNETS=$(grep -c ':' /proc/net/dev)
  if [ "$(cat /usr/local/share/kpkg-net-test 2>/dev/null)" = "$HOSTNETS" ]; then printf 'PASS  sandbox-off-keeps-host-network\n'; pass=$((pass+1)); else printf 'FAIL  sandbox-off-keeps-host-network\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y netbox >/dev/null
  rm -f /usr/local/share/kpkg-net-test /usr/local/share/kpkg-own-test
  if command -v setpriv >/dev/null 2>&1 && setpriv --bounding-set=-sys_admin true >/dev/null 2>&1 && ! setpriv --bounding-set=-sys_admin unshare -n true >/dev/null 2>&1; then
    NOCAP="setpriv --bounding-set=-sys_admin"
    code=0
    KPKG_FORCE=1 $NOCAP "$T/kpkg" install -y "$T/rec/netbox-1.0.kpkg" >"$T/out" 2>&1 || code=$?
    if [ "$code" != 0 ] && grep -qF "refusing to build without isolation" "$T/out" && [ ! -e /usr/local/share/kpkg-net-test ]; then printf 'PASS  strict-sandbox-refuses-without-unshare\n'; pass=$((pass+1)); else printf 'FAIL  strict-sandbox-refuses-without-unshare (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
    code=0
    KPKG_FORCE=1 $NOCAP "$T/kpkg" --no-strict-sandbox install -y "$T/rec/netbox-1.0.kpkg" >"$T/out" 2>&1 || code=$?
    if [ "$code" = 0 ] && grep -qF "sandbox unavailable" "$T/out" && grep -qF "installed local/netbox-1.0" "$T/out"; then printf 'PASS  no-strict-sandbox-falls-back-with-warning\n'; pass=$((pass+1)); else printf 'FAIL  no-strict-sandbox-falls-back-with-warning (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
    KPKG_FORCE=1 run remove -y netbox >/dev/null
    rm -f /usr/local/share/kpkg-net-test /usr/local/share/kpkg-own-test
  else
    printf 'PASS  strict-sandbox-tests-skipped-no-setpriv\n'; pass=$((pass+1))
  fi
  printf 'post_install() {\n  true\n}\n' >> "$T/rec/netbox-1.0.kpkg"
  check maintainer-script-runs 0 "$(KPKG_FORCE=1 run install -y "$T/rec/netbox-1.0.kpkg")" "installed local/netbox-1.0"
  if grep -q 'maintainer-script pkg_postinst local/netbox-1.0 as uid=0 end exit=0' /var/log/kpkg/audit.log 2>/dev/null; then printf 'PASS  maintainer-script-audit-logged\n'; pass=$((pass+1)); else printf 'FAIL  maintainer-script-audit-logged\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y netbox >/dev/null
  rm -f /usr/local/share/kpkg-net-test /usr/local/share/kpkg-own-test
  mkdir -p /usr/local/share
  echo mine > /usr/local/share/kpkg-own-test
  code=$(KPKG_FORCE=1 run install -y "$T/rec/netbox-1.0.kpkg")
  if [ "$code" != 0 ] && grep -qF -- "--overwrite" "$T/out" && [ "$(cat /usr/local/share/kpkg-own-test)" = mine ]; then printf 'PASS  conflict-blocks-without-overwrite\n'; pass=$((pass+1)); else printf 'FAIL  conflict-blocks-without-overwrite (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,8p' "$T/out"; fi
  check conflict-allowed-with-overwrite 0 "$(KPKG_FORCE=1 run install -y --overwrite "$T/rec/netbox-1.0.kpkg")" "installed local/netbox-1.0"
  head -n -3 "$T/rec/netbox-1.0.kpkg" | sed 's/^VERSION=1.0/VERSION=2.0/; s/echo data >/echo v2 >/' > "$T/rec/netbox-2.0.kpkg"
  printf 'post_install() {\n  false\n}\n' >> "$T/rec/netbox-2.0.kpkg"
  code=$(KPKG_FORCE=1 run install -y --overwrite "$T/rec/netbox-2.0.kpkg")
  if [ "$code" != 0 ] && [ "$(cat /usr/local/share/kpkg-own-test)" = data ] && [ -d "$T/db/installed/local/netbox/1.0" ] && [ ! -d "$T/db/installed/local/netbox/2.0" ] && [ ! -e "$T/jr/txn.journal" ]; then printf 'PASS  failed-postinst-restores-old-version\n'; pass=$((pass+1)); else printf 'FAIL  failed-postinst-restores-old-version (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  rm -f "$T/db/installed/local/netbox/1.0/files"
  code=$(KPKG_FORCE=1 run remove -y netbox)
  if [ "$code" != 0 ] && [ -d "$T/db/installed/local/netbox/1.0" ]; then printf 'PASS  remove-keeps-record-on-error\n'; pass=$((pass+1)); else printf 'FAIL  remove-keeps-record-on-error (exit %s)\n' "$code"; fail=$((fail+1)); fi
  check remove-force-drops-record 0 "$(KPKG_FORCE=1 run remove -y --force netbox)" "removed local/netbox-1.0"
  rm -f /usr/local/share/kpkg-net-test /usr/local/share/kpkg-own-test
  BK="$T/jr/backup/local-recpkg-1.0"
  mkdir -p "$BK"
  echo old > /usr/local/share/kpkg-rec-test
  tar -C / -cpf "$BK/files.tar" usr/local/share/kpkg-rec-test
  printf 'usr/local/share/kpkg-rec-new\n' > "$BK/created.list"
  echo new > /usr/local/share/kpkg-rec-test
  echo new > /usr/local/share/kpkg-rec-new
  printf 'state=applying\ncat=local\nname=recpkg\nnewver=1.0\noldver=\ndir=%s\n' "$BK" > "$T/jr/txn.journal"
  check journal-recovery-runs 0 "$(KPKG_FORCE=1 run clean -p)" "rolled back"
  if [ "$(cat /usr/local/share/kpkg-rec-test)" = old ] && [ ! -e /usr/local/share/kpkg-rec-new ] && [ ! -e "$T/jr/txn.journal" ] && [ ! -d "$BK" ]; then printf 'PASS  journal-recovery-restores-files\n'; pass=$((pass+1)); else printf 'FAIL  journal-recovery-restores-files\n'; fail=$((fail+1)); fi
  rm -f /usr/local/share/kpkg-rec-test /usr/local/share/kpkg-rec-new
  : > "$T/config.kpkg"
  mkdir -p "$T/cfg/cfg-1.0"
  echo data > "$T/cfg/cfg-1.0/README"
  tar -czf "$T/src/cfg-1.0.tar.gz" -C "$T/cfg" cfg-1.0
  CFGSUM=$(sha256sum "$T/src/cfg-1.0.tar.gz" | awk '{print $1}')
  cat > "$T/rec/cfg-1.0.kpkg" <<REC
PACKAGE=cfg
VERSION=1.0
DESCRIPTION="Config test package"
LICENSE="MIT"
SRC_URI="$T/src/cfg-1.0.tar.gz"
SHA256="$CFGSUM"
configure() {
  true
}
build() {
  test -f README
}
install() {
  mkdir -p "\$DESTDIR/usr/local/share"
  printf '%s|%s\n' "\$JOBS" "\$CFLAGS" > "\$DESTDIR/usr/local/share/kpkg-cfg-test"
}
REC
  printf 'JOBS=3\nCFLAGS="-O2 -pipe"\n' > "$T/config.kpkg"
  check config-applied 0 "$(KPKG_FORCE=1 run install -y "$T/rec/cfg-1.0.kpkg")" "installed local/cfg-1.0"
  if [ "$(cat /usr/local/share/kpkg-cfg-test 2>/dev/null)" = "3|-O2 -pipe" ]; then printf 'PASS  config-reaches-build\n'; pass=$((pass+1)); else printf 'FAIL  config-reaches-build\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y cfg >/dev/null
  rm -f /usr/local/share/kpkg-cfg-test
  : > "$T/config.kpkg"
  printf 'PACKAGE=nosum2\nVERSION=1.0\nDESCRIPTION="No checksum"\nLICENSE="MIT"\nSRC_URI="%s"\n' "$T/src/hello-1.0.tar.gz" > "$T/rec/nosum2-1.0.kpkg"
  check build-without-sha256-refused 1 "$(KPKG_FORCE=1 run install -y "$T/rec/nosum2-1.0.kpkg")" "a source without a checksum is never built"
  rm -f /etc/kpkg-e2e.conf /etc/kpkg-e2e.conf.kpkg-new /usr/local/bin/kpkg-e2e
fi

mkdir -p "$T/tree/cyc/ca/ca-1.0" "$T/tree/cyc/cb/cb-1.0" "$T/tree/cyc/cs/cs-1.0" "$T/tree/cyc/cc/cc-1.0"
cycrec() { printf 'PACKAGE=%s\nVERSION=1.0\nDESCRIPTION="Cycle"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\nDEPEND="%s"\n' "$1" "$T/src/hello-1.0.tar.gz" "$SUM" "$2"; }
cycrec ca "cyc/cb" > "$T/tree/cyc/ca/ca-1.0/ca-1.0.kpkg"
cycrec cb "cyc/cc" > "$T/tree/cyc/cb/cb-1.0/cb-1.0.kpkg"
cycrec cc "cyc/ca" > "$T/tree/cyc/cc/cc-1.0/cc-1.0.kpkg"
cycrec cs "cyc/cs" > "$T/tree/cyc/cs/cs-1.0/cs-1.0.kpkg"
check cycle-three-detected 1 "$(run install -p cyc/ca)" "dependency cycle"
check cycle-self-detected 1 "$(run install -p cyc/cs)" "dependency cycle"
check cycle-plan-installs-nothing 1 "$(KPKG_FORCE=1 run install -y cyc/ca)" "dependency cycle"
check missing-dependency-refused 1 "$(run install -p libs/nothing)" "nothing"
check repo-missing-dir 1 "$(run install -p absent-pkg-xyz)" "absent-pkg-xyz"
check repo-unreachable-sync 1 "$(KPKG_FORCE=1 run sync --file "$T/no-such-tree.tar.gz")" "no-such-tree"
mkdir -p "$T/db/installed/local/junk/1.0"
printf '\377\000garbage\n' > "$T/db/installed/local/junk/1.0/meta"
printf '\000\000\n' > "$T/db/installed/local/junk/1.0/files"
for c in list doctor; do
  code=$(run "$c")
  if [ "$code" -lt 128 ]; then printf 'PASS  corrupt-db-%s-no-crash\n' "$c"; pass=$((pass+1)); else printf 'FAIL  corrupt-db-%s-no-crash (exit %s)\n' "$c" "$code"; fail=$((fail+1)); fi
done
check corrupt-db-doctor-reports 1 "$(run doctor)" "junk"
rm -rf "$T/db/installed/local/junk"
rmdir "$T/db/installed/local" 2>/dev/null || true
check rollback-needs-btrfs 1 "$(run rollback)" "not btrfs"
check snapshot-needs-btrfs 1 "$(KPKG_FORCE=1 run snapshot)" "not btrfs"
check snapshots-needs-btrfs 1 "$(run snapshots)" "not btrfs"
printf '30 1 0:25 / / rw - btrfs /dev/kpkg-no-such-dev rw\n' > "$T/mountinfo"
check rollback-unmountable-top 1 "$(KPKG_FORCE=1 run rollback -y)" "kpkg:"
check rollback-bad-name 1 "$(KPKG_FORCE=1 run rollback -y ../etc)" "kpkg:"
check snapshot-bad-label 1 "$(KPKG_FORCE=1 run snapshot 'Bad Label')" "kpkg:"
rm -f "$T/mountinfo"
check doctor-flags-system 1 "$(run doctor)" "system id"
check doctor-unknown-flag 1 "$(run doctor --bogus)" "kpkg:"

if [ "$(id -u)" = 0 ]; then
  mkdir -p "$T/ms/ms-1.0"
  echo one > "$T/ms/ms-1.0/README"
  tar -czf "$T/src/ms-a.tar.gz" -C "$T/ms" ms-1.0
  echo two >> "$T/ms/ms-1.0/README"
  tar -czf "$T/src/ms-b.tar.gz" -C "$T/ms" ms-1.0
  MSA=$(sha256sum "$T/src/ms-a.tar.gz" | awk '{print $1}')
  MSB=$(sha256sum "$T/src/ms-b.tar.gz" | awk '{print $1}')
  ZERO=$(printf '%064d' 0)
  msrec() {
    cat > "$T/rec/$1.kpkg" <<REC
PACKAGE=$1
VERSION=1.0
DESCRIPTION="Multi source"
LICENSE="MIT"
SRC_URI="$T/src/ms-a.tar.gz $T/src/ms-b.tar.gz"
SHA256="$2"
build() {
  true
}
install() {
  mkdir -p "\$DESTDIR/usr/local/share"
  echo ok > "\$DESTDIR/usr/local/share/kpkg-$1"
}
REC
  }
  msrec msgood "$MSA $MSB"
  msrec msbad2 "$MSA $ZERO"
  msrec msbad1 "$ZERO $MSB"
  msrec msshort "$MSA"
  msrec msmalformed "$MSA xyz"
  check multisrc-second-mismatch-blocks 1 "$(KPKG_FORCE=1 run install -y "$T/rec/msbad2.kpkg")" "SHA256 mismatch for ms-b.tar.gz"
  check multisrc-first-mismatch-blocks 1 "$(KPKG_FORCE=1 run install -y "$T/rec/msbad1.kpkg")" "SHA256 mismatch for ms-a.tar.gz"
  check multisrc-missing-checksum-blocks 1 "$(KPKG_FORCE=1 run install -y "$T/rec/msshort.kpkg")" "checksum"
  check multisrc-malformed-checksum-blocks 1 "$(KPKG_FORCE=1 run install -y "$T/rec/msmalformed.kpkg")" "checksum"
  if [ ! -e /usr/local/share/kpkg-msbad2 ] && [ ! -e /usr/local/share/kpkg-msbad1 ] && [ ! -d "$T/db/installed/local/msbad2" ]; then printf 'PASS  multisrc-mismatch-installs-nothing\n'; pass=$((pass+1)); else printf 'FAIL  multisrc-mismatch-installs-nothing\n'; fail=$((fail+1)); fi
  check multisrc-good-installs 0 "$(KPKG_FORCE=1 run install -y "$T/rec/msgood.kpkg")" "installed local/msgood-1.0"
  KPKG_FORCE=1 run remove -y msgood >/dev/null
  rm -f /usr/local/share/kpkg-msgood

  printf 'PACKAGE=slow\nVERSION=1.0\nDESCRIPTION="Slow build"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\nbuild() {\n  sleep 47\n}\ninstall() {\n  mkdir -p "$DESTDIR/usr/local/share"\n  echo slow > "$DESTDIR/usr/local/share/kpkg-slow"\n}\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/slow-1.0.kpkg"
  for sig in INT TERM; do
    KPKG_FORCE=1 "$T/kpkg" $SBX install -y "$T/rec/slow-1.0.kpkg" >"$T/out" 2>&1 &
    kp=$!
    sleep 3
    kill -"$sig" "$kp" 2>/dev/null || true
    code=0
    wait "$kp" 2>/dev/null || code=$?
    if [ "$code" -ge 128 ] && [ ! -e /usr/local/share/kpkg-slow ] && [ ! -e "$T/jr/txn.journal" ] && [ ! -d "$T/db/installed/local/slow" ]; then printf 'PASS  sig%s-during-build-leaves-nothing\n' "$sig"; pass=$((pass+1)); else printf 'FAIL  sig%s-during-build-leaves-nothing (exit %s)\n' "$sig" "$code"; fail=$((fail+1)); sed -n '1,8p' "$T/out"; fi
    sleep 1
    if pgrep -f '^sleep 47$' >/dev/null 2>&1; then printf 'FAIL  sig%s-orphaned-build-process\n' "$sig"; fail=$((fail+1)); pkill -f '^sleep 47$' || true; else printf 'PASS  sig%s-no-orphaned-build-process\n' "$sig"; pass=$((pass+1)); fi
    check "sig$sig-next-command-works" 0 "$(KPKG_FORCE=1 run list)" "no packages installed"
  done

  rm -rf /etc/kpkg-udata.conf /usr/local/share/kpkg-udata
  printf 'PACKAGE=udata\nVERSION=1.0\nDESCRIPTION="User data"\nLICENSE="MIT"\nSRC_URI="%s"\nSHA256="%s"\nbuild() {\n  true\n}\ninstall() {\n  mkdir -p "$DESTDIR/etc" "$DESTDIR/usr/local/share/kpkg-udata"\n  echo factory > "$DESTDIR/etc/kpkg-udata.conf"\n  echo bin > "$DESTDIR/usr/local/share/kpkg-udata/prog"\n}\n' "$T/src/hello-1.0.tar.gz" "$SUM" > "$T/rec/udata-1.0.kpkg"
  check udata-install 0 "$(KPKG_FORCE=1 run install -y "$T/rec/udata-1.0.kpkg")" "installed local/udata-1.0"
  echo mine > /etc/kpkg-udata.conf
  echo note > /usr/local/share/kpkg-udata/user-note
  check udata-remove 0 "$(KPKG_FORCE=1 run remove -y udata)" "removed local/udata-1.0"
  if [ ! -e /usr/local/share/kpkg-udata/prog ] && [ "$(cat /usr/local/share/kpkg-udata/user-note 2>/dev/null)" = note ]; then printf 'PASS  remove-keeps-untracked-user-files\n'; pass=$((pass+1)); else printf 'FAIL  remove-keeps-untracked-user-files\n'; fail=$((fail+1)); fi
  if [ "$(cat /etc/kpkg-udata.conf 2>/dev/null)" = mine ]; then printf 'PASS  remove-keeps-modified-config\n'; pass=$((pass+1)); else printf 'FAIL  remove-keeps-modified-config\n'; fail=$((fail+1)); fi
  rm -rf /etc/kpkg-udata.conf /usr/local/share/kpkg-udata

  mkdir -p "$T/db/installed/local/halfpkg/1.0"
  printf 'category=local\n' > "$T/db/installed/local/halfpkg/1.0/meta"
  code=$(run doctor)
  if [ "$code" != 0 ] && [ "$code" -lt 128 ]; then printf 'PASS  doctor-half-db-entry-flagged\n'; pass=$((pass+1)); else printf 'FAIL  doctor-half-db-entry-flagged (exit %s)\n' "$code"; fail=$((fail+1)); fi
  rm -rf "$T/db/installed/local/halfpkg"
  rmdir "$T/db/installed/local" 2>/dev/null || true
  printf '%s\n' 'state=applying' 'cat=local' 'name=../../x' 'newver=1.0' 'oldver=' "dir=$T/jr/backup/x" > "$T/jr/txn.journal"
  code=$(KPKG_FORCE=1 run list)
  if [ "$code" -lt 128 ] && [ ! -e "$T/x" ]; then printf 'PASS  hostile-journal-no-crash\n'; pass=$((pass+1)); else printf 'FAIL  hostile-journal-no-crash (exit %s)\n' "$code"; fail=$((fail+1)); fi
  rm -f "$T/jr/txn.journal"
  printf 'junk\n' > "$T/jr/txn.journal"
  code=$(KPKG_FORCE=1 run list)
  if [ "$code" -lt 128 ]; then printf 'PASS  garbage-journal-no-crash\n'; pass=$((pass+1)); else printf 'FAIL  garbage-journal-no-crash (exit %s)\n' "$code"; fail=$((fail+1)); fi
  rm -f "$T/jr/txn.journal"
fi

if [ "$(id -u)" = 0 ]; then
  mkdir -p "$T/sec/sec-1.0"
  echo data > "$T/sec/sec-1.0/README"
  tar -czf "$T/src/sec-1.0.tar.gz" -C "$T/sec" sec-1.0
  SECSUM=$(sha256sum "$T/src/sec-1.0.tar.gz" | awk '{print $1}')
  : > "$T/config.kpkg"
  rm -rf /usr/local/share/kpkg-sec /usr/local/share/kpkg-escape /etc/kpkg-escape
  secrec() {
    cat > "$T/rec/$1.kpkg" <<REC
PACKAGE=$1
VERSION=1.0
DESCRIPTION="Security test package"
LICENSE="MIT"
SRC_URI="$T/src/sec-1.0.tar.gz"
SHA256="$2"
src_prepare() {
  echo PREPARE_RAN
}
build() {
$3
}
install() {
  mkdir -p "\$DESTDIR/usr/local/share/kpkg-sec"
  cp -f probe-* "\$DESTDIR/usr/local/share/kpkg-sec/" 2>/dev/null || true
}
REC
  }
  PROBES='  id -u > probe-uid
  env > probe-env
  grep NoNewPrivs /proc/self/status > probe-nnp
  if ( echo x > /usr/local/share/kpkg-escape ) 2>/dev/null; then echo yes > probe-usr; else echo no > probe-usr; fi
  if ( echo x > /etc/kpkg-escape ) 2>/dev/null; then echo yes > probe-etc; else echo no > probe-etc; fi'
  secrec secprobe "$SECSUM" "$PROBES"
  secrec secbad "$(printf '%064d' 0)" "  true"
  secrec secesc "$SECSUM" '  echo x > /usr/local/share/kpkg-escape2'
  sec_install() { env -u KPKG_ALLOW_ROOT_BUILD KPKG_BUILD_USER=nobody KPKG_SECRET_TEST=leak KPKG_FORCE=1 "$T/kpkg" $SBX "$@" >"$T/out" 2>&1 </dev/null; echo $?; }

  code=$(sec_install install -y "$T/rec/secbad.kpkg")
  if [ "$code" != 0 ] && grep -qF "SHA256 mismatch" "$T/out" && ! grep -qE "phase src_(prepare|configure|compile)|PREPARE_RAN" "$T/out"; then printf 'PASS  sha256-mismatch-stops-before-any-phase\n'; pass=$((pass+1)); else printf 'FAIL  sha256-mismatch-stops-before-any-phase (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  code=$(sec_install install -y "$T/rec/msbad2.kpkg")
  if [ "$code" != 0 ] && grep -qF "SHA256 mismatch for ms-b.tar.gz" "$T/out" && ! grep -qE "phase src_" "$T/out"; then printf 'PASS  second-source-mismatch-stops-before-any-phase\n'; pass=$((pass+1)); else printf 'FAIL  second-source-mismatch-stops-before-any-phase (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  if [ ! -d "$T/work/local-secbad-1.0/src" ] || [ -z "$(ls -A "$T/work/local-secbad-1.0/src" 2>/dev/null)" ]; then printf 'PASS  sha256-mismatch-extracts-nothing\n'; pass=$((pass+1)); else printf 'FAIL  sha256-mismatch-extracts-nothing\n'; fail=$((fail+1)); fi

  code=$(sec_install install -y "$T/rec/msgood.kpkg")
  printf 'tampered\n' > "$T/dist/ms-a.tar.gz"
  KPKG_FORCE=1 run remove -y msgood >/dev/null
  code=$(sec_install install -y "$T/rec/msgood.kpkg")
  if [ "$code" = 0 ] && grep -qF "downloading the file again" "$T/out" && [ "$(sha256sum "$T/dist/ms-a.tar.gz" | awk '{print $1}')" = "$MSA" ]; then printf 'PASS  tampered-cached-distfile-is-replaced\n'; pass=$((pass+1)); else printf 'FAIL  tampered-cached-distfile-is-replaced (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  KPKG_FORCE=1 run remove -y msgood >/dev/null
  rm -f /usr/local/share/kpkg-msgood

  cp "$T/src/ms-b.tar.gz" "$T/src/ms-b.orig"
  printf 'evil\n' >> "$T/src/ms-b.tar.gz"
  rm -f "$T/dist/ms-b.tar.gz"
  code=$(sec_install install -y "$T/rec/msgood.kpkg")
  if [ "$code" != 0 ] && grep -qF "the file was removed" "$T/out" && [ ! -e "$T/dist/ms-b.tar.gz" ] && [ ! -d "$T/db/installed/local/msgood" ]; then printf 'PASS  tampered-source-is-removed-and-refused\n'; pass=$((pass+1)); else printf 'FAIL  tampered-source-is-removed-and-refused (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  mv "$T/src/ms-b.orig" "$T/src/ms-b.tar.gz"
  rm -f "$T/dist/ms-a.tar.gz" "$T/dist/ms-b.tar.gz"

  if [ -z "$SBX" ]; then
    code=$(sec_install install -y "$T/rec/secesc.kpkg")
    if [ "$code" != 0 ] && [ ! -e /usr/local/share/kpkg-escape2 ] && [ ! -d "$T/db/installed/local/secesc" ]; then printf 'PASS  build-write-outside-build-dir-fails\n'; pass=$((pass+1)); else printf 'FAIL  build-write-outside-build-dir-fails (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
    code=$(sec_install install -y "$T/rec/secprobe.kpkg")
    P=/usr/local/share/kpkg-sec
    if [ "$code" = 0 ] && [ "$(cat $P/probe-usr 2>/dev/null)" = no ] && [ "$(cat $P/probe-etc 2>/dev/null)" = no ] && [ ! -e /usr/local/share/kpkg-escape ] && [ ! -e /etc/kpkg-escape ]; then printf 'PASS  build-cannot-write-system-paths\n'; pass=$((pass+1)); else printf 'FAIL  build-cannot-write-system-paths (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  else
    printf 'PASS  build-write-outside-tests-skipped-no-unshare\n'; pass=$((pass+1))
    code=$(sec_install install -y "$T/rec/secprobe.kpkg")
    P=/usr/local/share/kpkg-sec
  fi
  if [ "$(cat $P/probe-uid 2>/dev/null)" = 65534 ]; then printf 'PASS  build-privileges-dropped-to-build-user\n'; pass=$((pass+1)); else printf 'FAIL  build-privileges-dropped-to-build-user (uid %s)\n' "$(cat $P/probe-uid 2>/dev/null)"; fail=$((fail+1)); fi
  if [ -s $P/probe-env ] && ! grep -q 'KPKG_SECRET_TEST\|KPKG_BUILD_USER\|KPKG_FORCE' $P/probe-env; then printf 'PASS  build-environment-is-scrubbed\n'; pass=$((pass+1)); else printf 'FAIL  build-environment-is-scrubbed\n'; fail=$((fail+1)); fi
  if grep -q '1' $P/probe-nnp 2>/dev/null; then printf 'PASS  build-has-no-new-privs\n'; pass=$((pass+1)); else printf 'FAIL  build-has-no-new-privs\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y secprobe >/dev/null
  rm -rf /usr/local/share/kpkg-sec /usr/local/share/kpkg-escape /usr/local/share/kpkg-escape2 /etc/kpkg-escape

  check build-weak-config-warns 0 "$(printf 'strict_sandbox=no\nnetwork_sandbox=no\nallow_root_build=yes\n' >> "$T/kpkg.conf"; env KPKG_BUILD_USER=nobody KPKG_FORCE=1 "$T/kpkg" $SBX install -y "$T/rec/secprobe.kpkg" >"$T/out" 2>&1 </dev/null; echo $?)" "weaker isolation in the configuration is ignored"
  if grep -qF "strict_sandbox=no needs --no-strict-sandbox" "$T/out" && grep -qF "allow_root_build=yes needs --allow-root-build" "$T/out"; then printf 'PASS  build-weak-config-names-the-flags\n'; pass=$((pass+1)); else printf 'FAIL  build-weak-config-names-the-flags\n'; fail=$((fail+1)); fi
  if [ -z "$SBX" ] && ! grep -qF "network sandbox is switched off" "$T/out"; then printf 'PASS  config-cannot-disable-network-sandbox\n'; pass=$((pass+1)); elif [ -n "$SBX" ]; then printf 'PASS  config-cannot-disable-network-sandbox-skipped\n'; pass=$((pass+1)); else printf 'FAIL  config-cannot-disable-network-sandbox\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y secprobe >/dev/null
  if command -v setpriv >/dev/null 2>&1 && setpriv --bounding-set=-sys_admin true >/dev/null 2>&1 && ! setpriv --bounding-set=-sys_admin unshare -n true >/dev/null 2>&1; then
    code=0
    env KPKG_BUILD_USER=nobody KPKG_FORCE=1 setpriv --bounding-set=-sys_admin "$T/kpkg" install -y "$T/rec/secprobe.kpkg" >"$T/out" 2>&1 </dev/null || code=$?
    if [ "$code" != 0 ] && grep -qF "refusing to build without isolation" "$T/out" && [ ! -d "$T/db/installed/local/secprobe" ]; then printf 'PASS  config-cannot-disable-strict-sandbox\n'; pass=$((pass+1)); else printf 'FAIL  config-cannot-disable-strict-sandbox (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,12p' "$T/out"; fi
  else
    printf 'PASS  config-cannot-disable-strict-sandbox-skipped-no-setpriv\n'; pass=$((pass+1))
  fi
  sed -i '/^strict_sandbox=no$/d;/^network_sandbox=no$/d;/^allow_root_build=yes$/d' "$T/kpkg.conf"

  if command -v setpriv >/dev/null 2>&1; then
    code=0
    env KPKG_FORCE=1 setpriv --reuid=65534 --regid=65534 --clear-groups "$T/kpkg" install -y "$T/rec/secprobe.kpkg" >"$T/out" 2>&1 </dev/null || code=$?
    if [ "$code" != 0 ] && grep -qF "root privileges are required" "$T/out" && [ ! -d "$T/db/installed/local/secprobe" ]; then printf 'PASS  install-without-root-refused\n'; pass=$((pass+1)); else printf 'FAIL  install-without-root-refused (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,8p' "$T/out"; fi
    code=0
    env KPKG_FORCE=1 setpriv --reuid=65534 --regid=65534 --clear-groups "$T/kpkg" sync --file "$T/fake-tree.tar.gz" >"$T/out" 2>&1 </dev/null || code=$?
    if [ "$code" != 0 ] && grep -qF "root privileges are required" "$T/out"; then printf 'PASS  sync-without-root-refused\n'; pass=$((pass+1)); else printf 'FAIL  sync-without-root-refused (exit %s)\n' "$code"; fail=$((fail+1)); fi
  else
    printf 'PASS  without-root-tests-skipped-no-setpriv\n'; pass=$((pass+1))
  fi

  printf 'tree\n' > "$T/forged-tree.tar.gz"
  printf 'untrusted comment: forged\nRWQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA==\ntrusted comment: forged\nAAAA\n' > "$T/forged-tree.tar.gz.minisig"
  TREEBEFORE=$(find "$T/tree" -type f | LC_ALL=C sort | xargs sha256sum | sha256sum)
  code=$(KPKG_FORCE=1 run sync --file "$T/forged-tree.tar.gz")
  TREEAFTER=$(find "$T/tree" -type f | LC_ALL=C sort | xargs sha256sum | sha256sum)
  if [ "$code" != 0 ] && grep -qE "signature mismatch|minisign is required|public key not found" "$T/out" && [ "$TREEBEFORE" = "$TREEAFTER" ]; then printf 'PASS  forged-signature-refused-tree-untouched\n'; pass=$((pass+1)); else printf 'FAIL  forged-signature-refused-tree-untouched (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,8p' "$T/out"; fi
  if [ ! -e "$T/tree.new" ] && [ ! -e "$T/tree.old" ]; then printf 'PASS  forged-signature-leaves-no-staging-tree\n'; pass=$((pass+1)); else printf 'FAIL  forged-signature-leaves-no-staging-tree\n'; fail=$((fail+1)); fi
  if command -v minisign >/dev/null 2>&1; then
    minisign -G -W -f -p "$T/evil.pub" -s "$T/evil.key" >/dev/null 2>&1
    minisign -S -s "$T/evil.key" -m "$T/forged-tree.tar.gz" -x "$T/forged-tree.tar.gz.minisig" >/dev/null 2>&1 < /dev/null || true
    code=$(KPKG_FORCE=1 run sync --file "$T/forged-tree.tar.gz")
    if [ "$code" != 0 ] && grep -qE "signature mismatch|public key not found" "$T/out"; then printf 'PASS  signature-from-foreign-key-refused\n'; pass=$((pass+1)); else printf 'FAIL  signature-from-foreign-key-refused (exit %s)\n' "$code"; fail=$((fail+1)); sed -n '1,8p' "$T/out"; fi
  fi
fi

# overlays: repos.conf priorities, shadowing and distfiles cache
mkdir -p "$T/ovl/editors/hello/hello-2.0" "$T/ovl/editors/extra/extra-1.0" "$T/ovl2/editors/hello/hello-3.0"
S1=$(sha256sum "$T/src/hello-1.0.tar.gz" | cut -d' ' -f1)
for spec in "ovl editors hello 2.0" "ovl editors extra 1.0" "ovl2 editors hello 3.0"; do
  set -- $spec
  printf 'PACKAGE=%s\nVERSION=%s\nDESCRIPTION="Overlay %s"\nLICENSE="MIT"\nSRC_URI="%s/src/hello-1.0.tar.gz -> %s-%s.tar.gz"\nSHA256="%s"\n' "$3" "$4" "$1" "$T" "$3" "$4" "$S1" > "$T/$1/$2/$3/$3-$4/$3-$4.kpkg"
done
check no-repos-conf-compat 0 "$(run search hello)" "editors/hello 1.0"
printf '# overlays\nbad = relative/path\nmissing = /nonexistent/xyz\nlow = %s/ovl 5\nhigh = %s/ovl2 20\n' "$T" "$T" > "$T/repos.conf"
check repos-list-priority 0 "$(run repos)" "high"
if [ "$(sed -n 2p "$T/out" | awk '{print $2}')" = low ] && [ "$(sed -n 1p "$T/out" | awk '{print $2}')" = high ] && [ "$(grep -c . "$T/out")" = 3 ]; then printf 'PASS  repos-order-and-skips-invalid\n'; pass=$((pass+1)); else printf 'FAIL  repos-order-and-skips-invalid\n'; fail=$((fail+1)); cat "$T/out"; fi
check overlay-higher-priority-wins 0 "$(run search hello)" "editors/hello 3.0"
check overlay-adds-new-package 0 "$(run search extra)" "editors/extra 1.0"
check overlay-shadows-whole-package 1 "$(run info hello@2.0)" "no version 2.0"
check overlay-pinned-version 0 "$(run info hello@3.0)" "Overlay ovl2"
check main-tree-still-resolves 0 "$(run info libs/hellolib)" "hellolib"
printf '' > "$T/repos.conf"
check empty-repos-conf-falls-back 0 "$(run search hello)" "editors/hello 1.0"
printf 'low = %s/ovl 5\n' "$T" > "$T/repos.conf"
if [ "$(id -u)" = 0 ]; then
  rm -rf "$T/dist"
  check distfiles-download 0 "$(KPKG_FORCE=1 run install -y extra)" "downloading"
  [ -f "$T/dist/extra-1.0.tar.gz" ] && { printf 'PASS  distfiles-stored\n'; pass=$((pass+1)); } || { printf 'FAIL  distfiles-stored\n'; fail=$((fail+1)); }
  KPKG_FORCE=1 run remove -y extra >/dev/null
  mv "$T/src/hello-1.0.tar.gz" "$T/src/hello-1.0.tar.gz.off"
  check distfiles-reuse-no-download 0 "$(KPKG_FORCE=1 run install -y extra)" "using cached extra-1.0.tar.gz"
  if ! grep -q "downloading" "$T/out"; then printf 'PASS  distfiles-no-second-download\n'; pass=$((pass+1)); else printf 'FAIL  distfiles-no-second-download\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y extra >/dev/null
  printf 'corrupt' > "$T/dist/extra-1.0.tar.gz"
  check distfiles-corrupt-rejected 1 "$(KPKG_FORCE=1 run install -y extra)" "SHA256 mismatch"
  mv "$T/src/hello-1.0.tar.gz.off" "$T/src/hello-1.0.tar.gz"
  check distfiles-corrupt-redownloaded 0 "$(KPKG_FORCE=1 run install -y extra)" "installed editors/extra-1.0"
  KPKG_FORCE=1 run remove -y extra >/dev/null
fi
printf '' > "$T/repos.conf"

# deptree / revdeps
mkdir -p "$T/tree/libs/cyca/cyca-1.0" "$T/tree/libs/cycb/cycb-1.0" "$T/tree/editors/bpk/bpk-1.0"
printf 'PACKAGE=cyca\nVERSION=1.0\nDESCRIPTION="a"\nLICENSE="MIT"\nRDEPEND="libs/cycb"\n' > "$T/tree/libs/cyca/cyca-1.0/cyca-1.0.kpkg"
printf 'PACKAGE=cycb\nVERSION=1.0\nDESCRIPTION="b"\nLICENSE="MIT"\nRDEPEND="libs/cyca libs/nosuchlib"\n' > "$T/tree/libs/cycb/cycb-1.0/cycb-1.0.kpkg"
printf 'PACKAGE=bpk\nVERSION=1.0\nDESCRIPTION="Binpkg test"\nLICENSE="MIT"\nSRC_URI="%s/src/hello-1.0.tar.gz -> bpk-1.0.tar.gz"\nSHA256="%s"\n' "$T" "$S1" > "$T/tree/editors/bpk/bpk-1.0/bpk-1.0.kpkg"
check deptree-shows-dependency 0 "$(run deptree hello)" "libs/hellolib-1.0 [not installed]"
check deptree-root-first 0 "$(run deptree hello)" "editors/hello-1.0"
check deptree-cycle-detected 1 "$(run deptree cyca)" "(cycle)"
check deptree-unresolved-reported 1 "$(run deptree cycb)" "libs/nosuchlib [unresolved]"
check deptree-usage 1 "$(run deptree)" "usage: kpkg deptree"
mkdir -p "$T/pkg/app-1.0" "$T/tree/editors/bpkapp/bpkapp-1.0"
printf '#!/bin/sh\necho configured\n' > "$T/pkg/app-1.0/configure"; chmod +x "$T/pkg/app-1.0/configure"
printf 'all:\n\ttrue\ninstall:\n\tmkdir -p $(DESTDIR)/usr/bin\n\tprintf "#!/bin/sh\\n" > $(DESTDIR)/usr/bin/kpkg-bpkapp\n\tchmod 755 $(DESTDIR)/usr/bin/kpkg-bpkapp\n' > "$T/pkg/app-1.0/Makefile"
tar -czf "$T/src/app-1.0.tar.gz" -C "$T/pkg" app-1.0
S2=$(sha256sum "$T/src/app-1.0.tar.gz" | cut -d' ' -f1)
printf 'PACKAGE=bpkapp\nVERSION=1.0\nDESCRIPTION="App"\nLICENSE="MIT"\nSRC_URI="%s/src/app-1.0.tar.gz"\nSHA256="%s"\nRDEPEND="editors/bpk"\n' "$T" "$S2" > "$T/tree/editors/bpkapp/bpkapp-1.0/bpkapp-1.0.kpkg"
check revdeps-tree-scan 0 "$(run revdeps -a hellolib)" "editors/hello"
check revdeps-tree-scan-bpk 0 "$(run revdeps -a bpk)" "editors/bpkapp"
check deptree-nested 0 "$(run deptree bpkapp)" "  editors/bpk-1.0 [not installed]"
check revdeps-none-installed 0 "$(run revdeps bpk)" "nothing installed depends on"
check revdeps-usage 1 "$(run revdeps)" "usage: kpkg revdeps"
check binpkgs-usage 1 "$(run binpkgs bogus)" "usage: kpkg binpkgs"
check binpkgs-empty-list 0 "$(run binpkgs list)" "0 binary packages"
if [ "$(id -u)" = 0 ]; then
  rm -f /usr/bin/hello /usr/bin/kpkg-bpkapp
  check revdeps-installed 0 "$(KPKG_FORCE=1 run install -y bpkapp)" "installed editors/bpkapp-1.0"
  check revdeps-installed-lists 0 "$(run revdeps bpk)" "editors/bpkapp"
  KPKG_FORCE=1 run remove -y bpkapp >/dev/null; KPKG_FORCE=1 run remove -y bpk >/dev/null; rm -f /usr/bin/hello /usr/bin/kpkg-bpkapp
  # binary packages
  check binpkg-off-by-default 0 "$(KPKG_FORCE=1 run install -y bpk)" "phase src_compile"
  if [ -z "$(ls "$T/binpkgs" 2>/dev/null)" ]; then printf 'PASS  binpkg-nothing-stored-by-default\n'; pass=$((pass+1)); else printf 'FAIL  binpkg-nothing-stored-by-default\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  check binpkg-store 0 "$(KPKG_FORCE=1 run install -y --binpkg bpk)" "stored binary package"
  check binpkg-list 0 "$(run binpkgs list)" "ok  editors-bpk-1.0-"
  check binpkg-verify 0 "$(run binpkgs verify)" "1 binary packages, 0 damaged"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  mv "$T/src/hello-1.0.tar.gz" "$T/src/hello-1.0.tar.gz.off"; rm -rf "$T/dist"
  check binpkg-install-without-rebuild 0 "$(KPKG_FORCE=1 run install -y --binpkg bpk)" "using binary package"
  if ! grep -qE "phase src_|downloading" "$T/out" && [ -x /usr/bin/hello ]; then printf 'PASS  binpkg-no-build-no-download\n'; pass=$((pass+1)); else printf 'FAIL  binpkg-no-build-no-download\n'; fail=$((fail+1)); fi
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  mv "$T/src/hello-1.0.tar.gz.off" "$T/src/hello-1.0.tar.gz"
  check binpkg-no-flag-rebuilds 0 "$(KPKG_FORCE=1 run install -y bpk)" "phase src_compile"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  check binpkg-opt-out-flag 0 "$(KPKG_FORCE=1 run install -y --binpkg --no-binpkg bpk)" "phase src_compile"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  # per-package options change the key, so the cached package is not reused
  printf '# options\nother JOBS=7\nbpk CFLAGS="-O1 -pipe" JOBS=3\n' > "$T/package.kpkg"; chmod 644 "$T/package.kpkg"
  check pkgopts-jobs-applied 0 "$(KPKG_FORCE=1 run install -y --binpkg bpk)" "with 3 jobs"
  grep -q "phase src_compile" "$T/out" && ! grep -q "using binary package" "$T/out" && { printf 'PASS  pkgopts-flags-change-key\n'; pass=$((pass+1)); } || { printf 'FAIL  pkgopts-flags-change-key\n'; fail=$((fail+1)); }
  check binpkg-two-variants-stored 0 "$(run binpkgs verify)" "2 binary packages, 0 damaged"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  check pkgopts-same-flags-reuse 0 "$(KPKG_FORCE=1 run install -y --binpkg bpk)" "using binary package"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  printf 'bpk CFLAGS=-wrapper=evil BOGUS=1 BINPKG=no\n' > "$T/package.kpkg"
  check pkgopts-bad-flags-ignored 0 "$(KPKG_FORCE=1 run install -y --binpkg bpk)" "unsupported characters or options"
  grep -q "unknown option BOGUS" "$T/out" && { printf 'PASS  pkgopts-unknown-key-reported\n'; pass=$((pass+1)); } || { printf 'FAIL  pkgopts-unknown-key-reported\n'; fail=$((fail+1)); }
  grep -q "phase src_compile" "$T/out" && ! grep -q "using binary package" "$T/out" && { printf 'PASS  pkgopts-binpkg-no\n'; pass=$((pass+1)); } || { printf 'FAIL  pkgopts-binpkg-no\n'; fail=$((fail+1)); }
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  chmod 666 "$T/package.kpkg"
  check pkgopts-writable-file-ignored 0 "$(KPKG_FORCE=1 run install -y bpk)" "not writable by others"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  rm -f "$T/package.kpkg"
  # integrity: a damaged package is detected, removed and rebuilt
  for f in "$T"/binpkgs/*.tar.gz; do printf 'x' >> "$f"; done
  check binpkg-verify-detects-damage 1 "$(run binpkgs verify)" "damaged"
  check binpkg-damaged-rebuilt 0 "$(KPKG_FORCE=1 run install -y --binpkg bpk)" "failed the integrity check"
  grep -q "phase src_compile" "$T/out" && { printf 'PASS  binpkg-damaged-falls-back-to-source\n'; pass=$((pass+1)); } || { printf 'FAIL  binpkg-damaged-falls-back-to-source\n'; fail=$((fail+1)); }
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  check binpkg-clean 0 "$(KPKG_FORCE=1 run binpkgs clean)" "removed"
  mkdir -p "$T/stub" "$T/bh" "$T/bh.good"
  printf '#!/bin/sh\nwhile [ $# -gt 1 ]; do [ "$1" = -o ] && out=$2; shift; done\necho "$1" >> "$BH_DIR.urls"\nsrc="$BH_DIR/${1##*/}"\n[ -f "$src" ] || exit 22\ncp "$src" "$out"\n' > "$T/stub/curl"
  printf '#!/bin/sh\nwhile [ $# -gt 0 ]; do case $1 in -x) sig=$2; shift;; -m) f=$2; shift;; -p) k=$2; shift;; esac; shift; done\n[ -r "$k" ] || exit 1\n[ "$(cat "$sig")" = "SIG:$(sha256sum "$f" | cut -c1-64)" ]\n' > "$T/stub/minisign"
  chmod 755 "$T/stub/curl" "$T/stub/minisign"
  : > "$T/binhost.pub"
  bh_sign() { for f in "$T"/bh/*.tar.gz "$T"/bh/*.meta; do [ -f "$f" ] && printf 'SIG:%s' "$(sha256sum "$f" | cut -c1-64)" > "$f.minisig"; done; return 0; }
  bh_reset() { KPKG_FORCE=1 run remove -y bpk >/dev/null; KPKG_FORCE=1 run binpkgs clean >/dev/null; rm -rf "$T/bh"; mkdir -p "$T/bh"; cp "$T"/bh.good/* "$T/bh/"; bh_sign; }
  bh_src() { grep -q "phase src_compile" "$T/out"; }
  KPKG_FORCE=1 run install -y --binpkg bpk >/dev/null
  cp "$T"/binpkgs/*.tar.gz "$T"/binpkgs/*.meta "$T/bh.good/"
  grep -q '^arch=x86_64$' "$T"/bh.good/*.meta && { printf 'PASS  binhost-meta-records-arch\n'; pass=$((pass+1)); } || { printf 'FAIL  binhost-meta-records-arch\n'; fail=$((fail+1)); }
  printf 'binhost=https://binhost.example/kryonux\nbinhost_key=%s/binhost.pub\n' "$T" >> "$T/kpkg.conf"
  export BH_DIR="$T/bh"
  bh_reset
  check binhost-signed-package-used 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg bpk)" "binhost: signature verified"
  if grep -q "using binary package" "$T/out" && ! bh_src; then printf 'PASS  binhost-no-source-build\n'; pass=$((pass+1)); else printf 'FAIL  binhost-no-source-build\n'; fail=$((fail+1)); fi
  bh_reset
  printf 'x' >> "$T"/bh/*.tar.gz
  check binhost-bad-package-signature 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg bpk)" "package signature is invalid"
  bh_src && { printf 'PASS  binhost-bad-signature-falls-back\n'; pass=$((pass+1)); } || { printf 'FAIL  binhost-bad-signature-falls-back\n'; fail=$((fail+1)); }
  bh_reset
  rm -f "$T"/bh/*.tar.gz "$T"/bh/*.tar.gz.minisig
  check binhost-missing-package 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg bpk)" "package or signature is missing"
  bh_src && { printf 'PASS  binhost-missing-falls-back\n'; pass=$((pass+1)); } || { printf 'FAIL  binhost-missing-falls-back\n'; fail=$((fail+1)); }
  bh_reset
  rm -f "$T"/bh/*
  check binhost-no-package-for-flags 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg bpk)" "no binary package for these flags"
  bh_src && { printf 'PASS  binhost-empty-falls-back\n'; pass=$((pass+1)); } || { printf 'FAIL  binhost-empty-falls-back\n'; fail=$((fail+1)); }
  bh_reset
  sed -i 's/^arch=.*/arch=aarch64/' "$T"/bh/*.meta; bh_sign
  check binhost-wrong-arch-refused 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg bpk)" "architecture is not x86_64"
  bh_src && { printf 'PASS  binhost-wrong-arch-falls-back\n'; pass=$((pass+1)); } || { printf 'FAIL  binhost-wrong-arch-falls-back\n'; fail=$((fail+1)); }
  bh_reset
  rm -f "$T"/bh/*.meta.minisig
  check binhost-unsigned-meta-refused 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg bpk)" "metadata signature is missing or invalid"
  bh_src && { printf 'PASS  binhost-unsigned-meta-falls-back\n'; pass=$((pass+1)); } || { printf 'FAIL  binhost-unsigned-meta-falls-back\n'; fail=$((fail+1)); }
  bh_reset
  check binhost-opt-out 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --binpkg --no-binpkg bpk)" "phase src_compile"
  KPKG_FORCE=1 run remove -y bpk >/dev/null
  printf 'binhost=http://insecure.example/x\n' >> "$T/kpkg.conf"
  check binhost-http-rejected 0 "$(run binpkgs list)" "binhost must be an https:// URL"
  sed -i '/^binhost/d' "$T/kpkg.conf"
  KPKG_FORCE=1 run binpkgs clean >/dev/null
  printf 'binfiles=https://files.example/dl\nbinrepo=https://repo.example/tree\nbinhost_key=%s/binhost.pub\n' "$T" >> "$T/kpkg.conf"
  repo_reset() { KPKG_FORCE=1 run remove -y bpk >/dev/null || true; KPKG_FORCE=1 run binpkgs clean >/dev/null || true; rm -rf "$T/bh"; mkdir -p "$T/bh"; cp "$T"/bh.good/*.tar.gz "$T/bh/editors-bpk-1.0.kpkbin"; { cat "$T"/bh.good/*.meta; echo parts=1; echo file=editors-bpk-1.0.kpkbin; } > "$T/bh/bpk-1.0.kpkbin.meta"; printf 'SIG:%s' "$(sha256sum "$T/bh/bpk-1.0.kpkbin.meta" | cut -c1-64)" > "$T/bh/bpk-1.0.kpkbin.meta.minisig"; }
  repo_reset
  check binrepo-suffix-downloads 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y bpk-bin)" "signature and SHA256 verified"
  if grep -q "using binary package" "$T/out" && ! bh_src; then printf 'PASS  binrepo-no-source-build\n'; pass=$((pass+1)); else printf 'FAIL  binrepo-no-source-build\n'; fail=$((fail+1)); fi
  repo_release() { repo_reset; echo "release=$1" >> "$T/bh/bpk-1.0.kpkbin.meta"; printf 'SIG:%s' "$(sha256sum "$T/bh/bpk-1.0.kpkbin.meta" | cut -c1-64)" > "$T/bh/bpk-1.0.kpkbin.meta.minisig"; rm -f "$T/bh.urls"; }
  repo_release binpkgs-2
  check binrepo-second-release 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y bpk-bin)" "signature and SHA256 verified"
  if grep -qx 'https://files.example/dl-2/editors-bpk-1.0.kpkbin' "$T/bh.urls"; then printf 'PASS  binrepo-second-release-url\n'; pass=$((pass+1)); else printf 'FAIL  binrepo-second-release-url\n'; fail=$((fail+1)); fi
  repo_release ../x
  check binrepo-bad-release-refused 1 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y bpk-bin)" "binary package"
  repo_reset
  check binrepo-plain-name-compiles 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y bpk)" "phase src_compile"
  repo_reset; printf x >> "$T/bh/editors-bpk-1.0.kpkbin"
  check binrepo-damaged-refused 1 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y bpk-bin)" "checksum check failed"
  repo_reset; rm -f "$T/bh/bpk-1.0.kpkbin.meta.minisig"
  check binrepo-unsigned-refused 1 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y bpk-bin)" "no binary package"
  repo_reset; rm -f "$T"/bh/*
  check binrepo-only-never-compiles 1 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --bin-only bpk)" "no binary package"
  check binrepo-bin-falls-back 0 "$(PATH="$T/stub:$PATH" KPKG_FORCE=1 run install -y --bin bpk)" "phase src_compile"
  KPKG_FORCE=1 run remove -y bpk >/dev/null || true
  sed -i '/^bin[rhf]/d' "$T/kpkg.conf"
  KPKG_FORCE=1 run install -y bpk >/dev/null || true
  check rebuild-installed-skips-without-flag 0 "$(KPKG_FORCE=1 run install -y -o --bin --force bpk)" "nothing to do"
  KPKG_FORCE=1 run binpkgs clean >/dev/null || true
  check rebuild-installed-package 0 "$(KPKG_FORCE=1 run install -y -o --bin --rebuild bpk)" "stored binary package"
  KPKG_FORCE=1 run remove -y bpk >/dev/null || true
  rm -f /usr/bin/hello
fi

SFLAG=()
[ "$KPKG_REQUIRE_STRESS" = 1 ] && SFLAG=(--require-stress)
if [ "$(id -u)" = 0 ]; then
  STRESS=$(bash "$HERE/kpkg-stress-test.sh" "${SFLAG[@]}" "$SRC" 2>&1) || true
  printf '%s\n' "$STRESS" | grep -E '^(PASS|FAIL|SKIP|WARN)  ' || true
  sp=$(printf '%s\n' "$STRESS" | grep -c '^PASS  ' || true)
  sf=$(printf '%s\n' "$STRESS" | grep -c '^FAIL  ' || true)
  pass=$((pass + sp)); fail=$((fail + sf))
  if ! printf '%s\n' "$STRESS" | grep -q '^kpkg stress: '; then printf 'FAIL  stress-test-did-not-finish\n'; fail=$((fail+1)); fi
  if [ "$KPKG_REQUIRE_STRESS" = 1 ] && { [ "$sp" = 0 ] || printf '%s\n' "$STRESS" | grep -q '(skipped)'; }; then
    printf 'FAIL  stress-tests-required-but-skipped\n'; fail=$((fail+1))
  fi
elif [ "$KPKG_REQUIRE_STRESS" = 1 ]; then
  printf 'FAIL  stress-tests-required-but-not-root\n'; fail=$((fail+1))
fi

if [ "$(id -u)" = 0 ]; then
  CL=/usr/local/lib/kpkg-core
  CB="$T/corebin"
  rm -rf "$CL" "$CB"
  mkdir -p "$CB" "$T/cr/core-1.0" "$T/top"
  echo data > "$T/cr/core-1.0/README"
  tar -czf "$T/src/core-1.0.tar.gz" -C "$T/cr" core-1.0
  CSUM=$(sha256sum "$T/src/core-1.0.tar.gz" | awk '{print $1}')
  mkcore() {
    local n=$1 v=$2 body=$3
    mkdir -p "$T/tree/system/$n/$n-$v"
    cat > "$T/tree/system/$n/$n-$v/$n-$v.kpkg" <<REC
PACKAGE=$n
VERSION=$v
DESCRIPTION="Core upgrade test package"
LICENSE="MIT"
SRC_URI="$T/src/core-1.0.tar.gz"
SHA256="$CSUM"
configure() {
  true
}
build() {
  test -f README
}
install() {
  $body
}
REC
  }
  okbody() { printf 'mkdir -p "$DESTDIR%s"; echo v%s > "$DESTDIR%s/%s"; ln -sf %s "$DESTDIR%s/%s.link"' "$CL" "$2" "$CL" "$1" "$1" "$CL" "$1"; }
  for n in kpkg glibc zzother; do mkcore "$n" 1.0 "$(okbody "$n" 1.0)"; done
  printf '#!/bin/sh\necho "ldconfig $*" >> "%s/ldconfig.log"\n' "$T" > "$CB/ldconfig"
  chmod +x "$CB/ldconfig"
  OLDPATH=$PATH
  export PATH="$CB:$PATH"
  check core-install 0 "$(KPKG_FORCE=1 run install -y kpkg glibc zzother)" "installed"
  for n in kpkg glibc zzother; do mkcore "$n" 1.1 "$(okbody "$n" 1.1)"; done
  run upgrade -p >/dev/null
  pk=$(grep -n 'system/kpkg ' "$T/out" | head -n1 | cut -d: -f1)
  pg=$(grep -n 'system/glibc ' "$T/out" | head -n1 | cut -d: -f1)
  pz=$(grep -n 'system/zzother ' "$T/out" | head -n1 | cut -d: -f1)
  if [ -n "$pk" ] && [ -n "$pg" ] && [ -n "$pz" ] && [ "$pk" -lt "$pg" ] && [ "$pg" -lt "$pz" ]; then printf 'PASS  upgrade-order-kpkg-libs-rest\n'; pass=$((pass+1)); else printf 'FAIL  upgrade-order-kpkg-libs-rest\n'; fail=$((fail+1)); fi
  rm -f "$T/gaps" "$T/stopw" "$T/ldconfig.log"
  exec 8< "$CL/glibc"
  ( while [ ! -e "$T/stopw" ]; do [ -e "$CL/glibc" ] && [ -e "$CL/glibc.link" ] || echo gap >> "$T/gaps"; done ) &
  WP=$!
  check core-upgrade 0 "$(KPKG_FORCE=1 run upgrade -y)" "transaction finished: 3"
  : > "$T/stopw"
  wait "$WP" || true
  read -r held <&8 || true
  exec 8<&-
  if [ ! -e "$T/gaps" ]; then printf 'PASS  library-replaced-without-a-gap\n'; pass=$((pass+1)); else printf 'FAIL  library-replaced-without-a-gap\n'; fail=$((fail+1)); fi
  if [ "$held" = v1.0 ] && grep -qx v1.1 "$CL/glibc"; then printf 'PASS  running-process-keeps-old-library\n'; pass=$((pass+1)); else printf 'FAIL  running-process-keeps-old-library (%s)\n' "$held"; fail=$((fail+1)); fi
  if [ -s "$T/ldconfig.log" ]; then printf 'PASS  ldconfig-runs-after-upgrade\n'; pass=$((pass+1)); else printf 'FAIL  ldconfig-runs-after-upgrade\n'; fail=$((fail+1)); fi
  if ! find "$CL" -name '*.kpkg-new' | grep -q .; then printf 'PASS  no-temporary-files-left\n'; pass=$((pass+1)); else printf 'FAIL  no-temporary-files-left\n'; fail=$((fail+1)); fi

  printf '%s\n' '24 1 0:21 / / rw,noatime shared:1 - btrfs /dev/vda2 rw,subvolid=5' > "$T/mi.btrfs"
  sed 's/^snapshots=.*/snapshots=3/' "$T/kpkg.conf" > "$T/kpkg-snap.conf"
  gcc -O2 -std=gnu17 -Wall -Wextra -Wno-format-truncation -fPIE -D_FORTIFY_SOURCE=3 \
    -DCONF="\"$T/kpkg-snap.conf\"" -DREPOSCONF="\"$T/repos.conf\"" -DPKGOPTS="\"$T/package.kpkg\"" -DUSERCONF="\"$T/config.kpkg\"" -DDBDIR="\"$T/db\"" -DJOURNALDIR="\"$T/jr\"" -DLOCKFILE="\"$T/lock\"" -DHOLDFILE="\"$T/hold\"" -DMOUNTINFO="\"$T/mi.btrfs\"" -DTOPMNT="\"$T/top\"" \
    -pie -o "$T/kpkg-snap" "$T"/kpkg.c "$T"/util.c "$T"/lock.c "$T"/recipe.c "$T"/db.c "$T"/build.c "$T"/cmds.c "$T"/snap.c "$T"/update.c "$T"/check.c "$T"/binpkg.c "$T"/foreign.c
  cat > "$CB/btrfs" <<'EOS'
#!/bin/sh
echo "btrfs $*" >> "$SNAPLOG"
case "$1 $2" in
"subvolume snapshot") for a in "$@"; do last=$a; done; mkdir -p "$last" ;;
"subvolume delete") rm -rf "$3" ;;
"inspect-internal rootid") echo 257 ;;
esac
exit 0
EOS
  for c in mount umount; do printf '#!/bin/sh\necho "%s $*" >> "$SNAPLOG"\n' "$c" > "$CB/$c"; done
  chmod +x "$CB/btrfs" "$CB/mount" "$CB/umount"
  export SNAPLOG="$T/snap.log"
  : > "$SNAPLOG"
  mkcore kpkg 1.2 "$(okbody kpkg 1.2)"
  mkcore glibc 1.2 'echo broken-install >&2; exit 1'
  mkcore zzother 1.2 "$(okbody zzother 1.2)"
  rm -f "$T/gaps" "$T/stopw"
  ( while [ ! -e "$T/stopw" ]; do [ -e "$CL/glibc" ] || echo gap >> "$T/gaps"; done ) &
  WP=$!
  sout=$(KPKG_FORCE=1 "$T/kpkg-snap" $SBX upgrade -y 2>&1 </dev/null) && scode=0 || scode=$?
  : > "$T/stopw"
  wait "$WP" || true
  printf '%s\n' "$sout" > "$T/out"
  if [ "$scode" != 0 ]; then printf 'PASS  failed-critical-upgrade-exits-with-error\n'; pass=$((pass+1)); else printf 'FAIL  failed-critical-upgrade-exits-with-error\n'; fail=$((fail+1)); fi
  if grep -q 'btrfs subvolume snapshot -r /' "$SNAPLOG"; then printf 'PASS  btrfs-snapshot-taken-before-the-upgrade\n'; pass=$((pass+1)); else printf 'FAIL  btrfs-snapshot-taken-before-the-upgrade\n'; fail=$((fail+1)); fi
  if grep -qF 'the snapshot taken before it stays' "$T/out"; then printf 'PASS  failed-upgrade-points-to-the-snapshot\n'; pass=$((pass+1)); else printf 'FAIL  failed-upgrade-points-to-the-snapshot\n'; fail=$((fail+1)); fi
  if grep -qx v1.2 "$CL/kpkg" && grep -qx v1.1 "$CL/glibc" && grep -qx v1.1 "$CL/zzother"; then printf 'PASS  failed-critical-package-keeps-old-files-and-stops-the-rest\n'; pass=$((pass+1)); else printf 'FAIL  failed-critical-package-keeps-old-files-and-stops-the-rest\n'; fail=$((fail+1)); fi
  if [ ! -e "$T/gaps" ]; then printf 'PASS  library-present-during-a-failed-upgrade\n'; pass=$((pass+1)); else printf 'FAIL  library-present-during-a-failed-upgrade\n'; fail=$((fail+1)); fi
  if "$T/kpkg-snap" $SBX rollback -y >/dev/null 2>&1 && grep -q 'btrfs subvolume set-default 257' "$SNAPLOG"; then printf 'PASS  rollback-after-failed-critical-upgrade\n'; pass=$((pass+1)); else printf 'FAIL  rollback-after-failed-critical-upgrade\n'; fail=$((fail+1)); fi
  export PATH=$OLDPATH
  unset SNAPLOG
  rm -rf "$CL" "$CB"
fi

printf '\nkpkg tests: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" = 0 ] || exit 1
