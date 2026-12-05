#!/bin/bash
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
SRC_HOME="$HERE/kernel"
T=$(mktemp -d)
KRYONK_VER=${KRYONK_VER:-0.0.1}
export KRYONK_VER
trap 'rm -rf "$T"' EXIT

fail() { printf 'fail: %s\n' "$*" >&2; exit 1; }
ok() { printf 'ok: %s\n' "$*"; }
say() { printf '==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }
export -f say die

for c in tar patch sha256sum od; do
  command -v "$c" >/dev/null || fail "$c is required"
done
for f in lib.sh kryonk-source.sh patches/series kryonk.config; do
  [ -f "$SRC_HOME/$f" ] || fail "missing $SRC_HOME/$f"
done
. "$SRC_HOME/lib.sh"

while read -r name; do
  case $name in ''|\#*) continue ;; esac
  [ -f "$SRC_HOME/patches/$name" ] || fail "the series lists a missing patch: $name"
done < "$SRC_HOME/patches/series"
ok "every patch in the series exists"


KC=$SRC_HOME/kryonk.config
KX=$SRC_HOME/kryonk-extra.config
KS=$SRC_HOME/kryonk-config.sh
P1=$SRC_HOME/patches/0001-security-add-kryonk-guard.patch
P2=$SRC_HOME/patches/0002-security-kryonk-add-lock-sysctl.patch
P3=$SRC_HOME/patches/0003-security-kryonk-report-lock-state.patch

sk=$T/skel
mkdir -p "$sk/security" "$sk/lib" "$sk/mm"
printf 'menu "Security"\nendmenu\n' > "$sk/security/Kconfig"
printf '# security\n' > "$sk/security/Makefile"
printf 'int kptr_restrict __read_mostly;\n' > "$sk/lib/vsprintf.c"
printf 'static int vm_dirty_ratio = 20;\nstatic int dirty_background_ratio = 10;\n' > "$sk/mm/page-writeback.c"
printf 'int vm_swappiness = 60;\n' > "$sk/mm/vmscan.c"
cp -r "$sk" "$T/skel.orig"
(
  cd "$sk"
  while read -r name; do
    case $name in ''|\#*) continue ;; esac
    patch -p1 --forward --batch -N < "$SRC_HOME/patches/$name" >/dev/null
  done < "$SRC_HOME/patches/series"
  STRICT=1
  . "$SRC_HOME/kryonk-source.sh"
  KRYONK_VER=0.0.1 kryonk_source >/dev/null
) || fail "the series and the source edits do not apply to a kernel skeleton"
ok "the series and the source edits apply to a kernel skeleton (STRICT=1)"
grep -q 'kptr_restrict __read_mostly = 2;' "$sk/lib/vsprintf.c" && grep -Eq 'vm_swappiness = +100;' "$sk/mm/vmscan.c" || fail "default edits are wrong"
ok "kptr_restrict, dirty ratios and swappiness defaults are edited"
grep -q 'KRYONK_VERSION "0.0.1"' "$sk/security/kryonk/kryonk_version.h" || fail "version header is wrong"
ok "kryonk_version.h carries the version"

grep -q '^rm -rf security/kryonk$' "$SRC_HOME/build-kryonk.sh" || fail "build-kryonk.sh does not clean a reused source tree before patching"
n1=$(wc -l < "$sk/security/kryonk/kryonk.c")
(
  cd "$sk"
  rm -rf security/kryonk
  while read -r name; do
    case $name in ''|\#*) continue ;; esac
    patch -p1 --forward --batch -N < "$SRC_HOME/patches/$name" >/dev/null
  done < "$SRC_HOME/patches/series"
) || fail "the series does not apply again after cleaning"
[ "$n1" = "$(wc -l < "$sk/security/kryonk/kryonk.c")" ] || fail "a reused tree got duplicate code"
ok "a reused source tree is cleaned first, the series does not duplicate code"

L=$sk/security/kryonk/kryonk_lock.c
C=$sk/security/kryonk/kryonk.c
grep -q 'DEFINE_MUTEX' "$L" || fail "lock: no mutex"
[ "$(grep -c 'mutex_lock(' "$L")" = "$(grep -c 'mutex_unlock(' "$L")" ] && [ "$(grep -c 'mutex_lock(' "$L")" = 1 ] || fail "lock: mutex_lock and mutex_unlock are not balanced"
ok "lock: one mutex, lock and unlock are balanced"
! grep -q 'if (write && kryonk_locked)' "$L" || fail "lock: check-then-act race is back"
grep -q 'WRITE_ONCE(kryonk_locked, 1)' "$L" && grep -q 'READ_ONCE(kryonk_locked)' "$L" || fail "lock: lockless accesses are not marked"
grep -q -- '-EPERM' "$L" || fail "lock: no EPERM after the lock"
ok "lock: no check-then-act race, accesses marked, EPERM after the lock"
awk '/mutex_lock\(/{l=1} /mutex_unlock\(/{l=0} /return/{ if (l) bad=1 } END{exit bad}' "$L" || fail "lock: return while the mutex is held"
ok "lock: no return while the mutex is held"
grep -q 'extra1.*SYSCTL_ZERO' "$L" && grep -q 'extra2.*SYSCTL_ONE' "$L" || fail "lock: value is not limited to 0 and 1"
ok "lock: value is limited to 0 and 1"
grep -q 'READ_ONCE(kryonk_locked)' "$C" || fail "proc: locked is read without READ_ONCE"
ok "proc: the lock state is read with READ_ONCE"
grep -q 'single_release' "$C" && grep -q 'single_open' "$C" || fail "proc: single_open without single_release leaks"
ok "proc: single_open is paired with single_release"
grep -q 'kryonk_version.h' "$C" && grep -q 'late_initcall' "$C" "$L" || fail "init hooks are missing"
ok "guard and lock use late_initcall"
grep -q 'module_param_named(guard' "$C" || fail "no kryonk.guard parameter"
ok "kryonk.guard=0 is available"

( cd "$sk" && while read -r name; do :; done < /dev/null; for n in 0003-security-kryonk-report-lock-state.patch 0002-security-kryonk-add-lock-sysctl.patch; do patch -p1 -R -E --batch < "$SRC_HOME/patches/$n" >/dev/null || exit 1; done ) || fail "patches 3 and 2 do not reverse"
[ ! -e "$sk/security/kryonk/kryonk_lock.c" ] || fail "reverse left kryonk_lock.c"
ok "patches 3 and 2 reverse cleanly"

for sym in SECURITY_KRYONK MODULE_SIG MODULE_SIG_ALL EFI EFI_STUB DM_CRYPT TCG_TPM TCG_TIS TCG_CRB CRYPTO_XTS CRYPTO_AES_NI_INTEL BLK_DEV_NVME SATA_AHCI USB_XHCI_HCD CFG80211 MAC80211 BT BT_HCIBTUSB DRM_AMDGPU DRM_I915 DRM_NOUVEAU E1000E IGC R8169 USB_RTL8152 IWLWIFI MT7921E MMC SDHCI X86_AMD_PSTATE; do
  grep -q "^CONFIG_$sym=[ym]$" "$KC" || fail "kryonk.config lacks CONFIG_$sym"
done
ok "kryonk.config covers NVMe, SATA, USB, Wi-Fi, Bluetooth, NIC, GPU, TPM2, LUKS2 and Secure Boot"
for sym in INTEL_IDLE ACPI_BATTERY SUSPEND PM_SLEEP CPU_FREQ_GOV_SCHEDUTIL THERMAL RFKILL I2C_HID_ACPI USB_UAS DRM_XE DRM_VIRTIO_GPU NVME_HWMON; do
  grep -q "^CONFIG_$sym=[ym]$" "$KX" || fail "kryonk-extra.config lacks CONFIG_$sym"
  grep -qw "$sym" "$KS" || fail "kryonk-config.sh does not list $sym"
done
ok "kryonk-extra.config adds power management, laptop input and more GPUs and is listed for verification"
for sym in $(grep -o '^CONFIG_[A-Z0-9_]*=y' "$KX" | sed 's/^CONFIG_//; s/=y//'); do
  ! grep -q "^CONFIG_$sym=n$" "$KC" || fail "CONFIG_$sym is y in the extra fragment and n in kryonk.config"
done
for sym in $(grep -o '^CONFIG_[A-Z0-9_]*=n' "$KX" | sed 's/^CONFIG_//; s/=n//'); do
  ! grep -q "^CONFIG_$sym=[ym]$" "$KC" || fail "CONFIG_$sym is n in the extra fragment and enabled in kryonk.config"
done
ok "the base config and the extra fragment do not contradict each other"
[ -z "$(sort "$KX" | uniq -d)" ] || fail "kryonk-extra.config has duplicate lines"
ok "kryonk-extra.config has no duplicates"
grep -q '^CONFIG_HIBERNATION=n' "$KX" && grep -q '^CONFIG_SUSPEND=y' "$KX" || fail "suspend and hibernation settings are inconsistent"
ok "suspend stays on while hibernation is off (lockdown)"
grep -q 'KEXEC' "$KS" && grep -q 'MODULE_SIG_FORCE' "$KS" || fail "kryonk-config.sh does not require kexec off and forced module signatures"
ok "kryonk-config.sh requires kexec off and forced module signatures"
grep -q '^CONFIG_LSM=.*lockdown' "$KC" && grep -q '^CONFIG_LSM=.*apparmor' "$KC" || fail "LSM list lacks lockdown or apparmor"
ok "the LSM list has lockdown and apparmor"

KB=$T/kboot
mkdir -p "$KB/limine" "$T/bin"
mk() { head -c 514 /dev/zero > "$1"; printf 'HdrS' >> "$1"; printf '%s' "$2" >> "$1"; }
mk "$T/k1" one; mk "$T/k2" two; printf 'initrd1' > "$T/i1"; printf 'initrd2' > "$T/i2"
printf 'junk' > "$T/notk"
printf 'timeout: 3\n\n/Kryonux\n    protocol: linux\n    path: boot():/vmlinuz\n    module_path: boot():/initramfs.img\n    cmdline: root=PARTUUID=x rw\n' > "$KB/limine/limine.conf"
KK="$HERE/iso/kryonux-kernel"
export KRYONUX_BOOT=$KB KRYONUX_SBDIR=$T/nosb
bash "$KK" install "$T/k1" "$T/i1" >/dev/null || fail "first kernel install failed"
bash "$KK" install "$T/k2" "$T/i2" >/dev/null || fail "second kernel install failed"
cmp -s "$KB/vmlinuz" "$T/k2" && cmp -s "$KB/vmlinuz.old" "$T/k1" && cmp -s "$KB/initramfs.img.old" "$T/i1" || fail "install does not keep the previous kernel"
ok "kernel install keeps the previous kernel and initramfs"
[ "$(grep -c '(previous kernel)' "$KB/limine/limine.conf")" = 1 ] && grep -q 'boot():/vmlinuz.old' "$KB/limine/limine.conf" || fail "previous kernel entry is wrong"
ok "limine gets exactly one previous kernel entry"
bash "$KK" install "$T/notk" >/dev/null 2>&1 && fail "a file that is not a kernel was installed"
cmp -s "$KB/vmlinuz" "$T/k2" || fail "a refused install changed the kernel"
ok "a file that is not a kernel is refused and nothing changes"
bash "$KK" install "$T/nonexistent" >/dev/null 2>&1 && fail "a missing kernel was installed"
ok "a missing kernel file is refused"
[ -z "$(ls "$KB" | grep '\.new$')" ] || fail "temporary files are left in /boot"
ok "no temporary files are left in /boot"
bash "$KK" rollback >/dev/null || fail "rollback failed"
cmp -s "$KB/vmlinuz" "$T/k1" && cmp -s "$KB/vmlinuz.bad" "$T/k2" && cmp -s "$KB/initramfs.img" "$T/i1" || fail "rollback does not restore the previous kernel"
ok "rollback restores the previous kernel and keeps the failed one as vmlinuz.bad"
rm -f "$KB/vmlinuz.old"
bash "$KK" rollback >/dev/null 2>&1 && fail "rollback without a previous kernel succeeded"
ok "rollback without a previous kernel fails safely"
st=$(bash "$KK" status)
[ "${st#vmlinuz }" != "$st" ] || fail "status output is wrong"
ok "status lists the kernel files"
mkdir -p "$T/sb" "$T/fakebin"
: > "$T/sb/db.key"
printf '#!/bin/sh\necho "$@" >> %s/sb.calls\n' "$T" > "$T/fakebin/kryonux-secureboot"
printf '#!/bin/sh\necho "$@" >> %s/uki.calls\n' "$T" > "$T/fakebin/kryonux-uki"
chmod +x "$T/fakebin/"*
mkdir -p "$KB/EFI/Linux"; : > "$KB/EFI/Linux/kryonux.efi"
PATH="$T/fakebin:$PATH" KRYONUX_SBDIR="$T/sb" bash "$KK" install "$T/k2" >/dev/null || fail "install with secure boot failed"
grep -q sign "$T/sb.calls" && grep -q build "$T/uki.calls" || fail "install does not refresh secure boot hashes and the UKI"
ok "install refreshes the UKI and the secure boot hashes"
rm -f "$T/sb.calls"
PATH="$T/fakebin:$PATH" KRYONUX_SBDIR="$T/sb" bash "$KK" rollback >/dev/null || fail "rollback with secure boot failed"
grep -q sign "$T/sb.calls" || fail "rollback does not refresh the secure boot hashes"
ok "rollback refreshes the secure boot hashes"
unset KRYONUX_BOOT KRYONUX_SBDIR

SBS=$HERE/iso/kryonux-secureboot; UKI=$HERE/iso/kryonux-uki; TPM=$HERE/iso/kryonux-tpm2
grep -q 'path: boot():/' "$SBS" && grep -q 'enroll-config' "$SBS" && grep -q 'sbverify' "$SBS" || fail "secure boot script misses hashes, config enrollment or verification"
ok "secure boot hashes every kernel path, enrolls the config and verifies the signature"
grep -q 'kryonux-uki build' "$TPM" && grep -q 'add "crypt kryonux-tpm2"' "$TPM" && grep -q 'PCR=' "$TPM" || fail "tpm2 script does not rebuild the initramfs and UKI"
ok "tpm2 rebuilds the initramfs with crypt and refreshes the UKI"
grep -q 'initramfs' "$UKI" && grep -q 'cmdline' "$UKI" && grep -q 'objcopy\|ukify\|--add-section' "$UKI" || fail "uki script misses the initramfs or cmdline"
ok "UKI embeds the kernel, initramfs and cmdline"
grep -q 'kryonux-kernel' "$HERE/iso/mkiso-inside.sh" && grep -q kryonux-kernel "$HERE/mkiso.sh" || fail "kryonux-kernel is not shipped on the ISO"
ok "kryonux-kernel is shipped on the ISO"
bash -n "$KK" || fail "kryonux-kernel syntax"

if [ "${KERNEL_OFFLINE:-0}" = 1 ] || ! command -v curl >/dev/null || ! command -v gpg >/dev/null || ! curl -fsI --max-time 15 --proto =https "$KERNEL_BASE/" >/dev/null 2>&1; then
  echo "skip: kernel.org is not reachable, the download and PGP checks are skipped"
  echo "all tests passed"
  exit 0
fi
KVER=${KVER:-$(kernel_latest "$T/index.html")}
[ -n "$KVER" ] || fail "cannot detect the latest $KERNEL_SERIES kernel"
kernel_get "$KVER" "$T"
ok "kernel.org PGP signature verifies for linux-$KVER"

printf 'fake\n' > "$T/bad.sign"
if kernel_pgp "$T/linux-$KVER.tar.xz" "$T/bad.sign"; then
  fail "a forged signature was accepted"
fi
ok "a forged signature is rejected"

mkdir -p "$T/src"
tar -xf "$T/linux-$KVER.tar.xz" -C "$T/src" --strip-components=1
[ -f "$T/src/Makefile" ] && [ -d "$T/src/security" ] || fail "the archive is not a kernel tree"
(
  cd "$T/src"
  while read -r name; do
    case $name in ''|\#*) continue ;; esac
    patch -p1 --forward --batch -N < "$SRC_HOME/patches/$name" >/dev/null
  done < "$SRC_HOME/patches/series"
  STRICT=1
  . "$SRC_HOME/kryonk-source.sh"
  kryonk_source
) || fail "the kryonk series or source edits do not apply to linux-$KVER"
ok "the kryonk series and source edits apply to linux-$KVER"

grep -q 'SECURITY_KRYONK' "$T/src/security/Makefile" || fail "the guard is not wired into security/Makefile"
ok "the guard is wired into the build"
echo "all tests passed"
