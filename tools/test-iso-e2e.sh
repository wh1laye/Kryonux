#!/bin/bash
set -u

usage() {
  echo "usage: bash tools/test-iso-e2e.sh smoke ISO | chain ISO [ext4] [btrfs] | selftest"
  echo "  smoke   boots the live ISO with the kernel and initramfs from the ISO and waits for the harness"
  echo "  chain   per filesystem: UEFI live boot, install, installed system boot with kpkg sync and upgrade, Rescue entry with kpkg rollback and doctor --fix"
  echo "  needs qemu-system-x86_64, qemu-img, xorriso and OVMF; logs go to \$E2E_LOGS (default ./e2e-logs)"
}

LOGS=${E2E_LOGS:-$PWD/e2e-logs}
WORK=$(mktemp -d /var/tmp/kryonux-e2e.XXXXXX)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$LOGS"
ACCEL=()
if [ -w /dev/kvm ]; then ACCEL=(-enable-kvm); fi

die() { echo "e2e: $*" >&2; exit 1; }

need() {
  local c
  for c in "$@"; do command -v "$c" >/dev/null || die "missing command: $c"; done
}

find_ovmf() {
  local f
  for f in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd /usr/share/qemu/OVMF.fd; do
    [ -f "$f" ] && { echo "$f"; return 0; }
  done
  return 1
}

setup_fw() {
  local code=$1 tag=$2 vars=""
  FWARGS=()
  case $code in
    *_CODE_4M.fd) vars=${code%_CODE_4M.fd}_VARS_4M.fd ;;
    *_CODE.fd) vars=${code%_CODE.fd}_VARS.fd ;;
  esac
  if [ -n "$vars" ] && [ -f "$vars" ]; then
    cp "$vars" "$WORK/vars-$tag.fd" || die "cannot copy the OVMF vars"
    FWARGS=(-drive "if=pflash,format=raw,readonly=on,file=$code" -drive "if=pflash,format=raw,file=$WORK/vars-$tag.fd")
  else
    FWARGS=(-bios "$code")
  fi
}

make_plan() {
  local out=$1 phase=$2 fs=$3
  rm -rf "$WORK/plan"
  mkdir -p "$WORK/plan"
  printf 'PHASE=%s\nFS=%s\nDISK=/dev/vda\n' "$phase" "$fs" > "$WORK/plan/plan"
  xorriso -as mkisofs -quiet -V E2EPLAN -o "$out" "$WORK/plan" >/dev/null 2>&1 || die "cannot build the plan image"
}

expect() {
  local log=$1 text=$2 what=$3
  grep -aqF -- "$text" "$log" || { echo "--- $what: no '$text' in $log ---"; tail -n 60 "$log" | tr -d '\033'; return 1; }
  return 0
}

reject() {
  local log=$1 what=$2
  if grep -aqE 'Kernel panic|kryonux-e2e: FAIL|kryonux-smoke: FAIL' "$log"; then
    echo "--- $what: failure markers in $log ---"
    grep -aE 'Kernel panic|kryonux-e2e: FAIL|kryonux-smoke: FAIL' "$log" | head -n 10
    echo "--- tail of $log ---"
    tr -d '\033\r' < "$log" | grep -a -v '^\[' | tail -n 80
    return 1
  fi
  return 0
}

qrun() {
  local limit=$1 log=$2
  shift 2
  local rc=0
  [ "${#ACCEL[@]}" -gt 0 ] || limit=$((limit * 3))
  timeout "$limit" qemu-system-x86_64 "${ACCEL[@]}" -cpu max -smp 2 -display none -serial stdio -no-reboot "$@" > "$log" 2>&1 || rc=$?
  [ "$rc" != 124 ] || echo "e2e: qemu timed out after ${limit}s, log $log"
  return 0
}

smoke() {
  local iso=$1 log=$LOGS/smoke.log
  need qemu-system-x86_64 xorriso
  mkdir -p "$WORK/k"
  xorriso -osirrox on -indev "$iso" -extract /boot/vmlinuz "$WORK/k/vmlinuz" -extract /boot/initramfs.img "$WORK/k/initramfs.img" >/dev/null 2>&1
  [ -s "$WORK/k/vmlinuz" ] && [ -s "$WORK/k/initramfs.img" ] || die "the ISO has no vmlinuz or initramfs"
  make_plan "$WORK/plan-smoke.iso" smoke ext4
  qrun 420 "$log" -m 2048 -kernel "$WORK/k/vmlinuz" -initrd "$WORK/k/initramfs.img" \
    -append "console=ttyS0 earlycon=uart8250,io,0x3f8,115200n8" -cdrom "$iso" \
    -drive "file=$WORK/plan-smoke.iso,format=raw,if=virtio,readonly=on"
  reject "$log" smoke || return 1
  expect "$log" 'kryonux-init: switch_root' smoke || return 1
  expect "$log" 'kryonux-e2e: booted openrc' smoke || return 1
  expect "$log" 'kryonux-e2e: smoke ok' smoke || return 1
  grep -aqE 'nftables|нет службы nftables' "$log" || { echo "no nftables in the boot log"; return 1; }
  ! grep -aqE 'правила в .* не проходят проверку' "$log" || { echo "nftables rejected the rules"; return 1; }
  echo "smoke: ok"
}

cdboot() {
  CDARGS=(-drive "file=$1,media=cdrom,if=none,id=cd0,readonly=on" -device "ide-cd,drive=cd0,bootindex=0")
}

patch_iso_conf() {
  local iso=$1 out=$2 rescue=$3 conf=$WORK/limine.conf
  xorriso -osirrox on -indev "$iso" -extract /limine.conf "$conf" >/dev/null 2>&1 || die "no limine.conf in the ISO"
  grep -q '^default_entry:' "$conf" || die "limine.conf has no default_entry"
  grep -q '^/Kryonux Rescue / Recovery Mode' "$conf" || die "limine.conf has no rescue entry"
  sed -i 's/ quiet / console=ttyS0 earlycon=uart8250,io,0x3f8,115200n8 /; s/ quiet$/ console=ttyS0 earlycon=uart8250,io,0x3f8,115200n8/' "$conf"
  sed -i '1i serial: yes\nverbose: yes' "$conf"
  grep -q '^ *kernel_path:' "$conf" || sed -i 's/^\( *\)path: \(.*\)$/&\n\1kernel_path: \2/' "$conf"
  grep -q 'console=ttyS0' "$conf" || die "cannot add console=ttyS0 to limine.conf"
  sed -i 's/^timeout:.*/timeout: 1/' "$conf"
  if [ "$rescue" = 1 ]; then sed -i 's/^default_entry:.*/default_entry: 2/' "$conf"; fi
  xorriso -indev "$iso" -outdev "$out" -boot_image any replay -map "$conf" /limine.conf -commit >/dev/null 2>&1 || die "cannot build the test ISO"
  [ -s "$out" ] || die "the test ISO is empty"
}

chain_fs() {
  local iso=$1 fs=$2 fw=$3 disk=$WORK/disk-$2.img l
  rm -f "$disk"
  setup_fw "$fw" "$fs"
  qemu-img create -f raw "$disk" 6G >/dev/null || die "cannot create the disk"
  make_plan "$WORK/plan-install.iso" install "$fs"
  l=$LOGS/e2e-$fs-install.log
  cdboot "$WORK/live.iso"
  qrun 1800 "$l" -m 3072 "${FWARGS[@]}" "${CDARGS[@]}" \
    -drive "file=$disk,format=raw,if=virtio" -drive "file=$WORK/plan-install.iso,format=raw,if=virtio,readonly=on"
  reject "$l" "install $fs" || return 1
  expect "$l" 'kryonux-e2e: firmware uefi' "install $fs" || return 1
  expect "$l" "kryonux-e2e: install $fs ok" "install $fs" || return 1

  make_plan "$WORK/plan-upgrade.iso" upgrade "$fs"
  l=$LOGS/e2e-$fs-upgrade.log
  qrun 2400 "$l" -m 3072 "${FWARGS[@]}" -netdev user,id=n0 -device virtio-net-pci,netdev=n0 \
    -drive "file=$disk,format=raw,if=none,id=hd0" -device "virtio-blk-pci,drive=hd0,bootindex=0" \
    -drive "file=$WORK/plan-upgrade.iso,format=raw,if=none,id=plan0,readonly=on" -device "virtio-blk-pci,drive=plan0"
  reject "$l" "upgrade $fs" || return 1
  local m
  for m in "booted installed system $fs" 'booted openrc' 'kpkg sync ok' 'kpkg upgrade ok' 'upgrade ok'; do
    expect "$l" "kryonux-e2e: $m" "upgrade $fs" || return 1
  done
  if [ "$fs" = btrfs ]; then expect "$l" 'kryonux-e2e: kpkg snapshot ok' "upgrade $fs" || return 1; fi

  make_plan "$WORK/plan-rescue.iso" rescue "$fs"
  l=$LOGS/e2e-$fs-rescue.log
  cdboot "$WORK/rescue.iso"
  qrun 900 "$l" -m 2048 "${FWARGS[@]}" "${CDARGS[@]}" -netdev user,id=n0 -device virtio-net-pci,netdev=n0 \
    -drive "file=$disk,format=raw,if=virtio" -drive "file=$WORK/plan-rescue.iso,format=raw,if=virtio,readonly=on"
  reject "$l" "rescue $fs" || return 1
  expect "$l" 'kryonux-e2e: booted rescue entry' "rescue $fs" || return 1
  expect "$l" 'kryonux-rescue: auto doctor ok' "rescue $fs" || return 1
  if [ "$fs" = btrfs ]; then expect "$l" 'kryonux-rescue: auto rollback ok' "rescue $fs" || return 1; fi
  expect "$l" "kryonux-e2e: rescue $fs ok" "rescue $fs" || return 1
  echo "chain $fs: ok"
}

chain() {
  local iso=$1 fw fs rc=0
  shift
  [ $# -gt 0 ] || set -- ext4 btrfs
  need qemu-system-x86_64 qemu-img xorriso
  fw=$(find_ovmf) || die "no OVMF firmware, install the ovmf package"
  patch_iso_conf "$iso" "$WORK/live.iso" 0
  patch_iso_conf "$iso" "$WORK/rescue.iso" 1
  for fs in "$@"; do
    case $fs in ext4|btrfs) ;; *) die "unknown filesystem $fs" ;; esac
    chain_fs "$iso" "$fs" "$fw" || rc=1
  done
  return $rc
}

selftest() {
  bash -n "$0"
}

case ${1:-} in
  smoke) [ -f "${2:-}" ] || { usage; exit 1; }; smoke "$2" ;;
  chain) [ -f "${2:-}" ] || { usage; exit 1; }; iso=$2; shift 2; chain "$iso" "$@" ;;
  selftest) selftest ;;
  *) usage; exit 1 ;;
esac
