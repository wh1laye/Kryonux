#!/bin/bash
set -u

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(dirname "$HERE")
RUNS=3
BASE_LIST=$HERE/stage3/kryonux-packages.list
BASE_COUNT=5
BUILD_PKG=
ISO=
BOOT_MARKER='login:'
BOOT_TIMEOUT=300
QEMU_MEM=2048
QEMU_SMP=2
KPKG=${KPKG:-kpkg}
OUT=
DO_BASE=0

usage() {
  echo "usage: bash tools/benchmark.sh [--base] [--build PKG] [--iso FILE] [--runs N] [--out FILE]"
  echo "  --base          install the first --base-count packages of --base-list with kpkg, as root"
  echo "  --base-list F   package list for --base (default tools/stage3/kryonux-packages.list)"
  echo "  --base-count N  how many packages from the list to install (default 5)"
  echo "  --build PKG     build one package from source with --no-binpkg, as root"
  echo "  --iso FILE      boot the live ISO in QEMU until the marker appears on the serial console"
  echo "  --marker TEXT   serial console text that ends the boot measurement (default 'login:')"
  echo "  --runs N        runs per metric, the median is reported (default 3)"
  echo "  --out FILE      also write the Markdown table to FILE"
  echo "every metric that cannot be measured on this host is printed as n/a with the reason, nothing is estimated"
}

while [ $# -gt 0 ]; do
  case $1 in
    --base) DO_BASE=1 ;;
    --base-list) BASE_LIST=${2:-}; shift ;;
    --base-count) BASE_COUNT=${2:-}; shift ;;
    --build) BUILD_PKG=${2:-}; shift ;;
    --iso) ISO=${2:-}; shift ;;
    --marker) BOOT_MARKER=${2:-}; shift ;;
    --runs) RUNS=${2:-}; shift ;;
    --out) OUT=${2:-}; shift ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 1 ;;
  esac
  shift
done

case $RUNS in ''|*[!0-9]*|0) echo "--runs must be a positive number" >&2; exit 1 ;; esac
case $BASE_COUNT in ''|*[!0-9]*|0) echo "--base-count must be a positive number" >&2; exit 1 ;; esac

TMP=$(mktemp -d /var/tmp/kryonux-bench.XXXXXX)
trap 'rm -rf "$TMP"' EXIT
ROWS=$TMP/rows
: > "$ROWS"

now() { date +%s.%N; }
median() {
  sort -n | awk '{a[NR]=$1} END {if (NR==0) {print "n/a"; exit} if (NR%2) printf "%.2f\n", a[(NR+1)/2]; else printf "%.2f\n", (a[NR/2]+a[NR/2+1])/2}'
}
row() { printf '| %s | %s | %s | %s |\n' "$1" "$2" "$3" "$4" >> "$ROWS"; }
have() { command -v "$1" >/dev/null 2>&1; }

HAVE_TIME=0
[ -x /usr/bin/time ] && /usr/bin/time -f '%e %M' true >/dev/null 2>&1 && HAVE_TIME=1

timed() {
  local logf=$1; shift
  local t0 t1 st
  if [ "$HAVE_TIME" = 1 ]; then
    /usr/bin/time -f '%e %M' -o "$TMP/tm" "$@" > "$logf" 2>&1
    st=$?
    tail -n1 "$TMP/tm"
    return $st
  fi
  t0=$(now)
  "$@" > "$logf" 2>&1
  st=$?
  t1=$(now)
  awk -v a="$t0" -v b="$t1" 'BEGIN {printf "%.2f n/a\n", b-a}'
  return $st
}

stats() {
  local file=$1 t m
  t=$(awk '{print $1}' "$file" | median)
  if grep -q 'n/a' "$file"; then m="n/a (/usr/bin/time is missing)"; else m=$(awk '{printf "%.1f\n", $2/1024}' "$file" | median); fi
  echo "$t|$m"
}

bench_kpkg() {
  local label=$1 ; shift
  local pkgs=("$@") i res st=0 acc=$TMP/acc.$RANDOM
  : > "$acc"
  for ((i = 1; i <= RUNS; i++)); do
    "$KPKG" remove -y "${pkgs[@]}" >/dev/null 2>&1
    res=$(timed "$TMP/kpkg.log" "$KPKG" install -y --no-binpkg "${pkgs[@]}") || st=1
    echo "$res" >> "$acc"
    "$KPKG" remove -y "${pkgs[@]}" >/dev/null 2>&1
    [ "$st" = 1 ] && break
  done
  if [ "$st" = 1 ]; then
    row "$label" "n/a (kpkg install failed, see below)" "n/a" "$RUNS"
    echo "kpkg install failed during '$label'; last lines:" >&2
    tail -n 8 "$TMP/kpkg.log" >&2
    return 1
  fi
  local s
  s=$(stats "$acc")
  row "$label" "${s%%|*}" "${s##*|}" "$RUNS"
}

if [ "$DO_BASE" = 1 ]; then
  if [ "$(id -u)" != 0 ] || ! have "$KPKG"; then
    row "Base set install (kpkg)" "n/a (needs root and kpkg)" "n/a" "0"
  elif [ ! -f "$BASE_LIST" ]; then
    row "Base set install (kpkg)" "n/a (no package list $BASE_LIST)" "n/a" "0"
  else
    mapfile -t PK < <(grep -v '^[[:space:]]*$' "$BASE_LIST" | head -n "$BASE_COUNT")
    bench_kpkg "Base set install, ${#PK[@]} packages from source (kpkg)" "${PK[@]}"
  fi
fi

if [ -n "$BUILD_PKG" ]; then
  if [ "$(id -u)" != 0 ] || ! have "$KPKG"; then
    row "Package build: $BUILD_PKG" "n/a (needs root and kpkg)" "n/a" "0"
  else
    bench_kpkg "Package build: $BUILD_PKG (kpkg, no binary cache)" "$BUILD_PKG"
  fi
fi

if [ -n "$ISO" ]; then
  if ! have qemu-system-x86_64; then
    row "Live ISO boot (QEMU)" "n/a (qemu-system-x86_64 is missing)" "n/a" "0"
  elif [ ! -f "$ISO" ]; then
    row "Live ISO boot (QEMU)" "n/a (no such file $ISO)" "n/a" "0"
  else
    ACCEL=()
    [ -w /dev/kvm ] && ACCEL=(-accel kvm)
    ACC=$TMP/boot
    PEAK=$TMP/peak
    : > "$ACC"; : > "$PEAK"
    bad=0
    for ((i = 1; i <= RUNS; i++)); do
      log=$TMP/serial.$i
      t0=$(now)
      qemu-system-x86_64 "${ACCEL[@]}" -cpu max -m "$QEMU_MEM" -smp "$QEMU_SMP" -display none -serial "file:$log" -no-reboot -cdrom "$ISO" -boot d >/dev/null 2>&1 &
      qp=$!
      ok=0
      peak=0
      while kill -0 "$qp" 2>/dev/null; do
        if grep -qF -- "$BOOT_MARKER" "$log" 2>/dev/null; then ok=1; t1=$(now); break; fi
        rss=$(awk '/VmHWM/ {print $2}' "/proc/$qp/status" 2>/dev/null)
        [ -n "${rss:-}" ] && [ "$rss" -gt "$peak" ] && peak=$rss
        if awk -v a="$t0" -v b="$(now)" -v l="$BOOT_TIMEOUT" 'BEGIN {exit !(b-a > l)}'; then break; fi
        sleep 0.2
      done
      rss=$(awk '/VmHWM/ {print $2}' "/proc/$qp/status" 2>/dev/null)
      [ -n "${rss:-}" ] && [ "$rss" -gt "$peak" ] && peak=$rss
      kill "$qp" 2>/dev/null; wait "$qp" 2>/dev/null
      if [ "$ok" = 1 ]; then
        awk -v a="$t0" -v b="$t1" 'BEGIN {printf "%.2f\n", b-a}' >> "$ACC"
        awk -v p="$peak" 'BEGIN {printf "%.1f\n", p/1024}' >> "$PEAK"
      else
        bad=1
        break
      fi
    done
    if [ "$bad" = 1 ]; then
      row "Live ISO boot (QEMU, ${QEMU_MEM} MiB, ${QEMU_SMP} vCPU${ACCEL[*]:+, KVM})" "n/a (marker '$BOOT_MARKER' not seen within ${BOOT_TIMEOUT}s)" "n/a" "$RUNS"
    else
      row "Live ISO boot (QEMU, ${QEMU_MEM} MiB, ${QEMU_SMP} vCPU${ACCEL[*]:+, KVM}${ACCEL[*]:-, no KVM})" "$(median < "$ACC")" "$(median < "$PEAK") (QEMU process peak RSS)" "$RUNS"
    fi
  fi
fi

if [ ! -s "$ROWS" ]; then
  usage >&2
  exit 1
fi

CPU=$(awk -F: '/model name/ {gsub(/^ +/, "", $2); print $2; exit}' /proc/cpuinfo 2>/dev/null)
MEM=$(awk '/MemTotal/ {printf "%.1f GiB", $2/1048576}' /proc/meminfo 2>/dev/null)
KVER=$(uname -r)
KPV=$("$KPKG" --version 2>/dev/null | head -n1)
REV=$(git -C "$REPO" rev-parse --short HEAD 2>/dev/null)

emit() {
  echo "### Benchmark results"
  echo
  echo "- Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "- Host: ${CPU:-unknown CPU}, ${MEM:-unknown RAM}, kernel $KVER"
  echo "- kpkg: ${KPV:-not installed}, repository revision: ${REV:-unknown}"
  echo "- Runs per metric: $RUNS, the median is reported"
  echo
  echo "| Metric | Time, s | Peak RAM, MiB | Runs |"
  echo "| :--- | ---: | ---: | ---: |"
  cat "$ROWS"
}

emit
[ -n "$OUT" ] && emit > "$OUT"
exit 0
