#!/bin/bash
set -euo pipefail

ROOT=${1:?usage: fetch-firmware.sh root work}
WORK=${2:?usage: fetch-firmware.sh root work}
BASE=${FIRMWARE_URL:-https://cdn.kernel.org/pub/linux/kernel/firmware}
REGDB=${REGDB_URL:-https://cdn.kernel.org/pub/software/network/wireless-regdb}
SOF_VER=${SOF_VER:-2026.09.2}
SOF_SHA=${SOF_SHA:-5f7bc30b2b5c1e6b0da55a33fc44e2b7f56ae9b06952edcde614f51ef6b943e1}

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
fetch() { curl -fL --retry 3 --connect-timeout 20 -sS -o "$2" "$1" || die "download failed: $1"; }

latest() {
  local url=$1 prefix=$2 out=$3 line sum name
  fetch "$url/sha256sums.asc" "$WORK/sums"
  line=$(grep -E "^[0-9a-f]{64}  $prefix-[0-9.]+\.tar\.xz$" "$WORK/sums" | sort -k2 -V | tail -n 1)
  [ -n "$line" ] || die "no $prefix release at $url"
  read -r sum name <<< "$line"
  fetch "$url/$name" "$WORK/$name"
  echo "$sum  $WORK/$name" | sha256sum -c - >/dev/null || die "checksum mismatch: $name"
  rm -rf "$out"
  mkdir -p "$out"
  tar -xJf "$WORK/$name" -C "$out" --strip-components=1
}

mkdir -p "$WORK" "$ROOT/lib/firmware"
latest "$BASE" linux-firmware "$WORK/fw-src"
rm -rf "$WORK/fw"
make -C "$WORK/fw-src" DESTDIR="$WORK/fw" FIRMWAREDIR=/lib/firmware install >/dev/null
(
  cd "$WORK/fw/lib/firmware"
  shopt -s nullglob
  cp -a --parents amdgpu radeon i915 xe nvidia intel amd amd-ucode amdnpu amdtee rtl_nic rtl_bt rtlwifi rtw88 rtw89 \
    mediatek ath9k_htc ath10k ath11k ath12k ath6k ar3k qca brcm cypress mrvl \
    iwlwifi-* rt2*.bin rt3*.bin rt73* mt7* ar9* "$ROOT/lib/firmware/"
)

latest "$REGDB" wireless-regdb "$WORK/regdb"
install -m644 "$WORK/regdb/regulatory.db" "$WORK/regdb/regulatory.db.p7s" "$ROOT/lib/firmware/"

fetch "https://github.com/thesofproject/sof-bin/releases/download/v$SOF_VER/sof-bin-$SOF_VER.tar.gz" "$WORK/sof.tar.gz"
echo "$SOF_SHA  $WORK/sof.tar.gz" | sha256sum -c - >/dev/null || die "checksum mismatch: sof-bin"
rm -rf "$WORK/sof"
mkdir -p "$WORK/sof" "$ROOT/lib/firmware/intel"
tar -xzf "$WORK/sof.tar.gz" -C "$WORK/sof" --strip-components=1
cp -a "$WORK"/sof/sof* "$ROOT/lib/firmware/intel/"

find "$ROOT/lib/firmware" -xtype l -delete
rm -rf "$WORK/fw" "$WORK/fw-src" "$WORK/sof" "$WORK/regdb" "$WORK"/*.tar.*
du -sh "$ROOT/lib/firmware"
