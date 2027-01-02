#!/bin/bash
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(dirname "$HERE")
cd "$REPO" || exit 1
pass=0
fail=0
ok() { printf 'PASS  %s\n' "$1"; pass=$((pass+1)); }
bad() { printf 'FAIL  %s\n' "$1"; fail=$((fail+1)); }
check() { local n=$1; shift; if "$@" >/dev/null 2>&1; then ok "$n"; else bad "$n"; fi; }
has() { grep -qE -- "$2" "$1"; }

V=$(sed -n 's/^#define VERSION "\(.*\)"/\1/p' kpkg/kpkg.c)
[ -n "$V" ] || { echo "FAIL  kpkg version not found"; exit 1; }
printf 'release version: %s\n' "$V"
E=$(printf '%s' "$V" | sed 's/\./\\./g')

check "kryntal version equals $V" has kryntal/kryntal.h "#define KRYNTAL_VERSION \"$E\""
check "stage 3 builder VERSION default is $V" has tools/build-stage3.sh "^VERSION=\\$\\{VERSION:-$E\\}"
check "stage 3 inside builder version is $V" has tools/stage3/build-inside.sh "^VERSION=\\$\\{1:-$E\\}"
check "mkiso VERSION default is $V" has tools/mkiso.sh "^VERSION=\\$\\{VERSION:-$E\\}"
check "mkiso KRYONK_VER default is $V" has tools/mkiso.sh "^KRYONK_VER=\\$\\{KRYONK_VER:-$E\\}"
check "mkiso BASE_VERSION default is $V" has tools/mkiso.sh "^BASE_VERSION=\\$\\{BASE_VERSION:-$E\\}"
check "kryonk builder KRYONK_VER default is $V" has tools/kernel/build-kryonk.sh "^KRYONK_VER=\\$\\{KRYONK_VER:-$E\\}"
check "kpkg installer stage 3 tag is base-$V" has kpkg/install.sh "base-$E"
check "AGENTS.md current version is v$V" has AGENTS.md "Current version:\\*\\* \`v$E\`"
check "AGENTS.md artifact names carry $V" bash -c "grep -q 'kryonk-$V' AGENTS.md && grep -q 'kryonux-live-amd64-$V.iso' AGENTS.md && grep -q 'kryonux-stage3-amd64-$V.tar.xz' AGENTS.md"
check "README badge and components show $V" bash -c "grep -q 'version-v$V-' README.md && grep -q 'kryonk-$V' README.md && grep -q 'kryonux-stage3-amd64-$V' README.md && grep -q 'kryonux-live-amd64-$V' README.md"
check "CHANGELOG lists component versions $V" has CHANGELOG.md "Kryonux \`v$E\`, website \`v$E\`, live ISO \`v$E\`, stage 3 \`v$E\`, kernel \`kryonk-$E\`, kpkg \`$E\`"
check "CHANGELOG has an Unreleased section" has CHANGELOG.md '^## \[Unreleased\]'
check "kpkg README shows $V" has kpkg/README.md "kpkg $E"
check "website home shows v$V" bash -c "grep -q 'kryonux-live-amd64-$V.iso' docs/index.html"
check "website releases page names the $V artifacts" bash -c "grep -q 'kryonux-live-amd64-$V.iso' docs/releases/index.html && grep -q 'kryonux-stage3-amd64-$V.tar.xz' docs/releases/index.html && grep -q 'kryonk-$V' docs/releases/index.html"
check "bug template example version is $V" has .github/ISSUE_TEMPLATE/bug.yml "placeholder: \"$E\""
check "site public key equals the kpkg key" cmp docs/kryonux.pub kpkg/etc/kpkg/kryonux.pub

check "sign.sh signs every file with a .minisig and verifies against the public key" bash -c "grep -q -- '-x \"\$f.minisig\"' tools/sign.sh && grep -q 'minisign -V -p \"\$PUB\"' tools/sign.sh"
check "kryonk build writes .sha256 and signs it with sign.sh" bash -c "grep -q 'sha256sum .*> \"\$CK.sha256\"' tools/kernel/build-kryonk.sh && grep -q 'tools/sign.sh\" \"\$OUT/\$CK.sha256\"' tools/kernel/build-kryonk.sh"
check "stage 3 workflow signs the archive and its .sha256" has .github/workflows/stage3.yml 'tools/sign.sh out/\*\.tar\.xz out/\*\.tar\.xz\.sha256'
check "ISO workflow signs the image and its .sha256" has .github/workflows/iso.yml 'tools/sign.sh out/\*\.iso out/\*\.iso\.sha256'
check "ISO workflow verifies sha256 and minisign before publishing" bash -c "grep -q 'sha256sum -c \"\$f.sha256\"' .github/workflows/iso.yml && grep -q 'minisign -V -p' .github/workflows/iso.yml"
check "stage 3 workflow generates a .sha256" bash -c "grep -q 'sha256sum' .github/workflows/stage3.yml"

if command -v minisign >/dev/null 2>&1; then
  T=$(mktemp -d /var/tmp/kryonux-release.XXXXXX)
  trap 'rm -rf "$T"' EXIT
  minisign -G -W -f -p "$T/k.pub" -s "$T/k.key" >/dev/null 2>&1
  for n in kryonk-$V.sha256 kryonux-stage3-amd64-$V.tar.xz kryonux-live-amd64-$V.iso; do printf 'x\n' > "$T/$n"; done
  check "sign.sh signs kryonk, stage 3 and ISO artifacts" env PUB="$T/k.pub" MINISIGN_KEY="$T/k.key" bash tools/sign.sh "$T/kryonk-$V.sha256" "$T/kryonux-stage3-amd64-$V.tar.xz" "$T/kryonux-live-amd64-$V.iso"
  check "every signed artifact has a non-empty .minisig" bash -c "for n in kryonk-$V.sha256 kryonux-stage3-amd64-$V.tar.xz kryonux-live-amd64-$V.iso; do [ -s \"$T/\$n.minisig\" ] || exit 1; done"
  printf 'y\n' >> "$T/kryonk-$V.sha256"
  check "a modified artifact fails verification" bash -c "! minisign -V -p '$T/k.pub' -m '$T/kryonk-$V.sha256' -x '$T/kryonk-$V.sha256.minisig'"
else
  printf 'SKIP  minisign is not installed, sign.sh round trip not run\n'
fi

[ -x kpkg/kpkg ] || make -C kpkg >/dev/null 2>&1
check "kpkg binary reports $V" bash -c "kpkg/kpkg version 2>&1 | head -n1 | grep -q 'kpkg $V'"
if make -C kryntal >/dev/null 2>&1; then
  check "kryntal binary reports $V" bash -c "kryntal/kryntal -V 2>&1 | grep -q '$V'"
  make -C kryntal clean >/dev/null 2>&1
else
  bad "kryntal builds"
fi

check "kpkg release ships the kryntal sources" has .github/workflows/kpkg-release.yml 'kpkg-src\.tar\.gz kpkg kryntal$'

check "SECURITY.md has versioning, update and reporting sections" bash -c "grep -q '^## 1. Supported Versions' SECURITY.md && grep -q '^## 2. Reporting a Vulnerability' SECURITY.md && grep -q '^## 4. Updating Between Releases' SECURITY.md"
check "SUPPORT.md has versioning, update and bug report sections" bash -c "grep -q '^## Versioning' SUPPORT.md && grep -q '^## Updating Between Releases' SUPPORT.md && grep -q '^## Bug Report Template' SUPPORT.md"

for f in README CONTRIBUTING SECURITY SUPPORT ACCESSIBILITY kpkg/README kpkg/CONFIG kpkg/RECIPES; do
  b=${f##*/}
  check "$f.md and $f.ru.md link to each other at the top" bash -c "head -n1 '$f.md' | grep -qF '[English]($b.md) · [Русский]($b.ru.md)' && head -n1 '$f.ru.md' | grep -qF '[English]($b.md) · [Русский]($b.ru.md)'"
  check "$f.ru.md links only to existing files and to .ru.md siblings" bash -c "d=\$(dirname '$f.ru.md'); for l in \$(tail -n +2 '$f.ru.md' | grep -oE '\\]\\([^)#]+' | sed 's/^](//' | grep -vE '^(https?:|mailto:)'); do [ -e \"\$d/\$l\" ] || exit 1; p=\$(realpath --relative-to=. \"\$d/\$l\"); case \$p in README.md|CONTRIBUTING.md|SECURITY.md|SUPPORT.md|ACCESSIBILITY.md|kpkg/README.md|kpkg/CONFIG.md|kpkg/RECIPES.md) exit 1 ;; esac; done"
  check "$f.ru.md has no version that $f.md lacks" bash -c "for v in \$(grep -oE '[0-9]+\\.[0-9]+\\.[0-9]+' '$f.ru.md' | sort -u); do grep -q \"\$v\" '$f.md' || exit 1; done"
done

printf '\nrelease smoke: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" = 0 ]
