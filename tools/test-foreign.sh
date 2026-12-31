#!/bin/bash
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
REQUIRE_DOWNLOAD=0
ARGS=()
for a in "$@"; do
  if [ "$a" = "--require-download" ]; then REQUIRE_DOWNLOAD=1; else ARGS+=("$a"); fi
done
SRC=${ARGS[0]:-$(dirname "$HERE")/kpkg}
[ -f "$SRC/foreign.c" ] || { printf 'no kpkg sources in %s\n' "$SRC" >&2; exit 1; }

T=$(mktemp -d /var/tmp/kpkg-foreign.XXXXXX)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/db" "$T/tree" "$T/work" "$T/dist" "$T/dl"
printf 'repo=%s\ndistdir=%s\nbinpkgdir=%s\nworkdir=%s\nsnapshots=0\n' "$T/tree" "$T/dist" "$T/binpkgs" "$T/work" > "$T/kpkg.conf"

read -r -a CF <<<"${KPKG_TEST_CFLAGS:-}"
gcc -O2 -std=gnu17 -fPIE "${CF[@]}" \
  -DCONF="\"$T/kpkg.conf\"" -DREPOSCONF="\"$T/repos.conf\"" -DPKGOPTS="\"$T/package.kpkg\"" -DUSERCONF="\"$T/config.kpkg\"" -DDBDIR="\"$T/db\"" -DJOURNALDIR="\"$T/jr\"" -DLOCKFILE="\"$T/lock\"" -DHOLDFILE="\"$T/hold\"" -DMOUNTINFO="\"$T/mountinfo\"" -DTOPMNT="\"$T/topmnt\"" \
  -pie -o "$T/kpkg" "$SRC"/*.c

export KPKG_FORCE=1
pass=0; fail=0; skip=0
ok() { printf 'PASS  %s\n' "$1"; pass=$((pass+1)); }
bad() { printf 'FAIL  %s\n' "$1"; fail=$((fail+1)); sed -n '1,15p' "$T/out"; }
run() { local c=0; timeout 60 "$T/kpkg" "$@" >"$T/out" 2>&1 </dev/null || c=$?; echo "$c"; }
check() {
  local name=$1 want=$2 code=$3 text=$4
  if [ "$code" = "$want" ] && grep -qF -- "$text" "$T/out"; then ok "$name"; else bad "$name (exit $code)"; fi
}
survives() {
  local name=$1 code
  code=$(run install -p "$2")
  if [ "$code" -le 1 ] && ! grep -qE 'AddressSanitizer|runtime error:' "$T/out"; then ok "$name"; else bad "$name (exit $code)"; fi
}

cat > "$T/mk.py" <<'PY'
import io, os, random, sys, tarfile

out = sys.argv[1]

def tar(entries):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w:xz", format=tarfile.GNU_FORMAT) as t:
        for name, kind, data in entries:
            i = tarfile.TarInfo(name)
            i.mode = 0o755
            if kind == "f":
                i.size = len(data)
                t.addfile(i, io.BytesIO(data))
                continue
            if kind == "l":
                i.type, i.linkname = tarfile.SYMTYPE, data
            elif kind == "h":
                i.type, i.linkname = tarfile.LNKTYPE, data
            elif kind == "p":
                i.type = tarfile.FIFOTYPE
            elif kind == "c":
                i.type, i.devmajor, i.devminor = tarfile.CHRTYPE, 1, 3
            t.addfile(i)
    return b.getvalue()

def member(name, data, size=None):
    h = "%-16s%-12s%-6s%-6s%-8s%-10s`\n" % (name, "0", "0", "0", "100644", len(data) if size is None else size)
    return h.encode() + data + (b"\n" if len(data) % 2 else b"")

def control(name="kpkg-test-x", ver="1.0", arch="amd64", extra=""):
    return tar([("control", "f", ("Package: %s\nVersion: %s\nArchitecture: %s\nDescription: t\n%s" % (name, ver, arch, extra)).encode())])

def deb(path, data=None, ctl=None, raw=None):
    if raw is None:
        data = data if data is not None else tar([("usr/share/kpkg-test-x/a", "f", b"a")])
        raw = b"!<arch>\n" + member("debian-binary", b"2.0\n") + member("control.tar.xz", ctl or control()) + member("data.tar.xz", data)
    open(os.path.join(out, path), "wb").write(raw)

def arch(path, entries, name="kpkg-test-x", ver="1.0-1", a="any"):
    info = ("pkgname = %s\npkgver = %s\narch = %s\n" % (name, ver, a)).encode()
    open(os.path.join(out, path), "wb").write(tar([(".PKGINFO", "f", info)] + entries))

good = tar([("usr/share/kpkg-test-x/a", "f", b"a")])
deb("good.deb")
arch("good.pkg.tar.xz", [("usr/share/kpkg-test-x/a", "f", b"a")])
deb("bad-magic.deb", raw=b"not an archive at all")
deb("empty.deb", raw=b"")
deb("no-data.deb", raw=b"!<arch>\n" + member("control.tar.xz", control()))
deb("no-control.deb", raw=b"!<arch>\n" + member("data.tar.xz", good))
deb("huge-size.deb", raw=b"!<arch>\n" + member("data.tar.xz", b"x", "9999999999"))
deb("neg-size.deb", raw=b"!<arch>\n" + member("data.tar.xz", b"x", "-1"))
deb("junk-size.deb", raw=b"!<arch>\n" + member("data.tar.xz", b"x", "zz"))
deb("junk-data.deb", data=b"garbage" * 100)
deb("wrong-arch.deb", ctl=control(arch="arm64"))
deb("bad-name.deb", ctl=control(name="../../evil"))
deb("dot-name.deb", ctl=control(name=".."))
deb("bad-ver.deb", ctl=control(ver=""))
deb("long-fields.deb", ctl=control(name="a" * 9000, ver="1" * 9000, extra="X: " + "y" * 100000))
deb("glibc.deb", ctl=control(name="glibc"))
deb("special.deb", data=tar([("usr/share/kpkg-test-x/fifo", "p", None)]))
deb("device.deb", data=tar([("usr/share/kpkg-test-x/null", "c", None)]))
deb("ctrl-name.deb", data=tar([("usr/share/kpkg-test-x/a\nb", "f", b"a")]))
deb("dotdot.deb", data=tar([("../../../../var/tmp/kpkg-foreign-escape", "f", b"x")]))
deb("abs-link.deb", data=tar([("usr/share/kpkg-test-x/l", "l", "/var/tmp"), ("usr/share/kpkg-test-x/l/kpkg-foreign-escape", "f", b"x")]))
deb("rel-link.deb", data=tar([("usr/share/kpkg-test-x/l", "l", "../../../../../../../var/tmp"), ("usr/share/kpkg-test-x/l/kpkg-foreign-escape", "f", b"x")]))
deb("merge-clash.deb", data=tar([("bin/kpkg-test-x", "f", b"a"), ("usr/bin/kpkg-test-x", "f", b"b")]))
deb("deep.deb", data=tar([("usr/share/" + "d/" * 1500 + "a", "f", b"a")]))
deb("bad-elf.deb", data=tar([("usr/bin/kpkg-test-x", "f", b"\x7fELF\x02\x01\x01" + b"\0" * 11 + b"\x3e\0" + os.urandom(200))]))
deb("short-elf.deb", data=tar([("usr/bin/kpkg-test-x", "f", b"\x7fELF")]))
for i, p in enumerate(["boot/x", "etc/passwd", "etc/pam.d/x", "usr/lib/modules/x", "var/lib/kpkg/x", "usr/lib/x86_64-linux-gnu/libc.so.6", "lib64/ld-linux-x86-64.so.2"]):
    deb("protected%d.deb" % i, data=tar([(p, "f", b"x")]))
arch("arch-arm.pkg.tar.xz", [], a="aarch64")
arch("arch-dotdot.pkg.tar.xz", [("../../../../var/tmp/kpkg-foreign-escape", "f", b"x")])
open(os.path.join(out, "noinfo.pkg.tar.xz"), "wb").write(tar([("usr/share/kpkg-test-x/a", "f", b"a")]))
open(os.path.join(out, "empty.pkg.tar.zst"), "wb").write(b"")

random.seed(1)
for base in ("good.deb", "good.pkg.tar.xz"):
    blob = open(os.path.join(out, base), "rb").read()
    ext = base.split(".", 1)[1]
    for i in range(40):
        b = blob[: len(blob) * i // 40]
        open(os.path.join(out, "fuzz-cut%d.%s" % (i, ext)), "wb").write(b)
    for i in range(120):
        b = bytearray(blob)
        for _ in range(random.randint(1, 8)):
            b[random.randrange(len(b))] = random.randrange(256)
        open(os.path.join(out, "fuzz-flip%d.%s" % (i, ext)), "wb").write(bytes(b))
PY
mkdir "$T/pk"
python3 -I "$T/mk.py" "$T/pk"
rm -f /var/tmp/kpkg-foreign-escape

check good-deb 0 "$(run install -p "$T/pk/good.deb")" "foreign/kpkg-test-x-1.0"
check good-arch 0 "$(run install -p "$T/pk/good.pkg.tar.xz")" "foreign/kpkg-test-x-1.0-1"
check missing-file 1 "$(run install -p "$T/pk/nothing.deb")" "cannot read"
for f in bad-magic empty no-data no-control huge-size neg-size junk-size junk-data wrong-arch; do
  check "reject-$f" 1 "$(run install -p "$T/pk/$f.deb")" "cannot unpack"
done
for f in bad-name dot-name bad-ver long-fields; do
  check "reject-$f" 1 "$(run install -p "$T/pk/$f.deb")" "invalid name or version"
done
check reject-glibc 1 "$(run install -p "$T/pk/glibc.deb")" "protected system component"
check reject-fifo 1 "$(run install -p "$T/pk/special.deb")" "special file"
check reject-control-chars 1 "$(run install -p "$T/pk/ctrl-name.deb")" "control characters"
check reject-merge-clash 1 "$(run install -p "$T/pk/merge-clash.deb")" "two files of the package"
for f in "$T"/pk/protected*.deb; do
  check "reject-$(basename "$f" .deb)" 1 "$(run install -p "$f")" "protected path"
done
check reject-arch-arm 1 "$(run install -p "$T/pk/arch-arm.pkg.tar.xz")" "not x86_64"

for f in "$T"/pk/dotdot.deb "$T"/pk/abs-link.deb "$T"/pk/rel-link.deb "$T"/pk/arch-dotdot.pkg.tar.xz "$T"/pk/device.deb "$T"/pk/deep.deb "$T"/pk/bad-elf.deb "$T"/pk/short-elf.deb "$T"/pk/noinfo.pkg.tar.xz "$T"/pk/empty.pkg.tar.zst; do
  survives "crash-$(basename "$f")" "$f"
done
check reject-deep-tree 1 "$(run install -p "$T/pk/deep.deb")" "nested too deeply"
if [ -e /var/tmp/kpkg-foreign-escape ]; then bad "no file escaped the work directory"; rm -f /var/tmp/kpkg-foreign-escape; else ok "no file escaped the work directory"; fi

crashed=0
for f in "$T"/pk/fuzz-*; do
  code=$(run install -p "$f")
  if [ "$code" -gt 1 ] || grep -qE 'AddressSanitizer|runtime error:' "$T/out"; then
    crashed=$((crashed+1)); printf 'crash on %s (exit %s)\n' "$(basename "$f")" "$code"
  fi
done
if [ "$crashed" = 0 ]; then ok "fuzz: truncated and corrupted packages"; else bad "fuzz: $crashed crashes"; fi
if [ -z "$(ls -A "$T/work")" ]; then ok "work directory is cleaned"; else bad "work directory is cleaned"; fi

fetch() { curl -fsSL --retry 3 --max-time 120 -o "$T/dl/$2" "$1" 2>"$T/out"; }
unavailable() {
  if [ "$REQUIRE_DOWNLOAD" = 1 ]; then bad "download $1"; else printf 'SKIP  download %s\n' "$1"; skip=$((skip+1)); fi
}
real() {
  local name=$1 file=$2 want=$3 code
  code=$(run install -p "$T/dl/$file")
  if [ "$code" = 0 ] && grep -qF -- "$want" "$T/out"; then ok "real $name"
  elif [ "$code" = 1 ] && grep -qF 'missing on this system' "$T/out"; then ok "real $name (refused: missing libraries)"
  else bad "real $name (exit $code)"; fi
}

U=https://archive.ubuntu.com/ubuntu/pool/main/h/hello/hello_2.10-3build1_amd64.deb
if fetch "$U" hello.deb; then
  real ubuntu-hello hello.deb foreign/hello-2.10
  if [ "$(id -u)" = 0 ] && [ ! -e /usr/bin/hello ]; then
    check real-deb-install 0 "$(run install -y "$T/dl/hello.deb")" "foreign/hello"
    if [ "$(/usr/bin/hello 2>/dev/null)" = "Hello, world!" ]; then ok real-deb-runs; else bad real-deb-runs; fi
    check real-deb-remove 0 "$(run remove -y hello)" "hello"
    if [ ! -e /usr/bin/hello ]; then ok real-deb-removed; else bad real-deb-removed; fi
  fi
else
  unavailable ubuntu-hello
fi

command -v zstd >/dev/null || { printf 'zstd is required for the download tests\n' >&2; exit 1; }
for p in tree:x86_64 which:x86_64 python-six:any; do
  n=${p%:*}; a=${p#*:}
  base=https://archive.archlinux.org/packages/${n:0:1}/$n/
  if fetch "$base" list.html &&
     file=$(grep -oE "href=\"$n-[^\"]*-$a\.pkg\.tar\.zst\"" "$T/dl/list.html" | sed 's/^href="//;s/"$//' | sort -V | tail -n 1) &&
     [ -n "$file" ] && fetch "$base$file" "$n.pkg.tar.zst"; then
    real "arch-$n" "$n.pkg.tar.zst" "foreign/$n-"
    head -c 4000 "$T/dl/$n.pkg.tar.zst" > "$T/dl/cut.pkg.tar.zst"
    check "real arch-$n truncated" 1 "$(run install -p "$T/dl/cut.pkg.tar.zst")" "cannot unpack"
  else
    unavailable "arch-$n"
  fi
done

printf '\nkpkg package file tests: %d passed, %d failed, %d skipped\n' "$pass" "$fail" "$skip"
[ "$fail" = 0 ]
