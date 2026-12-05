#!/bin/bash
set -u

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(dirname "$HERE")
pass=0
fail=0

ok() { printf 'PASS  %s\n' "$1"; pass=$((pass+1)); }
bad() { printf 'FAIL  %s\n' "$1"; fail=$((fail+1)); }
check() { if eval "$2" >/dev/null 2>&1; then ok "$1"; else bad "$1"; fi; }

KPKG_VER=$(sed -n 's/^#define VERSION "\(.*\)"/\1/p' "$REPO/kpkg/kpkg.c" | head -1)
MK=$HERE/mkiso.sh
INS=$HERE/iso/kryonux-install
KCFG=$HERE/kernel/kryonk-config.sh
LIST=$HERE/stage3/kryonux-packages.list

while read -r f; do
  [ -n "$f" ] || continue
  check "file exists: $f" "[ -f '$HERE/$f' ]"
done < <(sed -n 's/.*for f in \(iso\/[^;]*\); do.*/\1/p' "$MK" | tr ' ' '\n')

for f in "$HERE"/iso/init "$HERE"/iso/mkiso-inside.sh "$HERE"/iso/kryonux-install "$HERE"/iso/kryonux-rescue "$HERE"/iso/kryonux-secureboot "$HERE"/iso/kryonux-uki "$HERE"/iso/kryonux-tpm2 "$MK" "$HERE"/build-stage3.sh; do
  check "syntax: ${f#"$HERE"/}" "bash -n '$f'"
done

check "kpkg version is set" "[ -n '$KPKG_VER' ]"
check "mkiso.sh default version matches kpkg" "grep -q 'VERSION=\${VERSION:-$KPKG_VER}' '$MK'"
check "mkiso.sh kernel version matches kpkg" "grep -q 'KRYONK_VER=\${KRYONK_VER:-$KPKG_VER}' '$MK'"
check "mkiso-inside.sh default version matches kpkg" "grep -q 'VERSION=\${1:-$KPKG_VER}' '$HERE/iso/mkiso-inside.sh'"
check "build-stage3.sh default version matches kpkg" "grep -q 'VERSION=\${VERSION:-$KPKG_VER}' '$HERE/build-stage3.sh'"
check "iso workflow version matches kpkg" "awk '/^      version:/{f=1} f&&/default:/{print; exit}' '$REPO/.github/workflows/iso.yml' | grep -q '\"$KPKG_VER\"'"
check "stage3 workflow version matches kpkg" "awk '/^      version:/{f=1} f&&/default:/{print; exit}' '$REPO/.github/workflows/stage3.yml' | grep -q '\"$KPKG_VER\"'"
check "ISO consumes the stage3 of the same version" "grep -q 'BASE_VERSION=\${BASE_VERSION:-$KPKG_VER}' '$MK'"
check "ISO is named kryonux-live-amd64" "grep -q 'kryonux-live-amd64' '$MK'"
check "stage3 is named kryonux-stage3-amd64" "grep -q 'kryonux-stage3-amd64' '$MK' && grep -q 'kryonux-stage3-amd64' '$HERE/build-stage3.sh'"

for s in ISO9660_FS SQUASHFS SQUASHFS_XZ OVERLAY_FS EXT4_FS BTRFS_FS VFAT_FS EFI EFI_STUB BLK_DEV_DM DM_CRYPT; do
  check "kernel builds in $s for the live system" "grep -qw '$s' '$KCFG'"
done

check "live init mounts the squashfs root" "grep -q 'squashfs' '$HERE/iso/init'"
check "live init builds an overlay" "grep -q 'overlay' '$HERE/iso/init'"
check "installer uses limine" "grep -q 'limine' '$INS'"
check "installer can format ext4" "grep -q 'mkfs.ext4' '$INS'"
check "installer can format btrfs" "grep -q 'mkfs.btrfs' '$INS'"
RES=$HERE/iso/kryonux-rescue
check "rescue script mounts the @, @home and @snapshots subvolumes" "grep -q 'subvol=@home' '$RES' && grep -q 'subvol=@snapshots' '$RES' && grep -q 'subvol=@' '$RES'"
check "rescue script offers rollback, doctor --fix, limine and chroot" "grep -q 'kpkg rollback' '$RES' && grep -q 'kpkg doctor --fix' '$RES' && grep -q 'act_limine' '$RES' && grep -q 'act_chroot' '$RES'"
check "live iso menu has the rescue entry" "grep -q '^/Kryonux Rescue / Recovery Mode' '$HERE/iso/mkiso-inside.sh' && grep -q 'kryonux.rescue' '$HERE/iso/mkiso-inside.sh'"
check "live image gets kryonux-rescue" "grep -q 'kryonux-rescue' '$HERE/iso/mkiso-inside.sh'"
check "live init starts the rescue menu on kryonux.rescue" "grep -q 'kryonux.rescue' '$HERE/iso/init'"
check "installer reads the squashfs from the ISO" "grep -q 'rootfs.squashfs' '$INS'"

MI=$HERE/iso/mkiso-inside.sh
INIT=$HERE/iso/init
check "ISO has kryonux/rootfs.squashfs like the installer and init expect" "grep -q 'kryonux/rootfs.squashfs' '$MI' && grep -q 'kryonux/rootfs.squashfs' '$INIT'"
check "ISO has boot/vmlinuz and boot/initramfs.img" "grep -q 'boot/vmlinuz' '$MI' && grep -q 'boot/initramfs.img' '$MI'"
check "ISO builds an initramfs with the live init" "grep -q 'initramfs_build' '$MI' && grep -q 'cpio' '$MI'"
check "ISO is BIOS and UEFI bootable" "grep -q 'limine-bios-cd.bin' '$MI' && grep -q 'limine-uefi-cd.bin' '$MI' && grep -q 'bios-install' '$MI'"
check "ISO writes sha256 of rootfs.squashfs for kryonux.verify" "grep -q 'rootfs.squashfs.sha256' '$MI'"
check "installer reads vmlinuz from the ISO boot directory" "grep -q 'BS=\${KRYONUX_BOOTSRC:-/media/cdrom/boot}' '$INS'"
check "installer partitions uefi as gpt and bios as dos" "grep -q 'label: gpt' '$INS' && grep -q 'label: dos' '$INS'"
check "installer installs limine for uefi and bios" "grep -q 'BOOTX64.EFI' '$INS' && grep -q 'limine bios-install' '$INS'"
check "installer checks a bios boot partition on gpt" "grep -q '21686148-6449-6E6F-744E-656564454649' '$INS'"
check "installer boots without initramfs unless luks" "grep -q 'root=PARTUUID' '$INS' && grep -q 'rd.luks.uuid' '$INS' && grep -q 'module_path: boot():/initramfs.img' '$INS' && grep -q 'rm -f \"\$T/boot/initramfs.img\"' '$INS'"
check "installer uses luks2 and dracut crypt" "grep -q 'luksFormat --type luks2' '$INS' && grep -q -- '--add crypt' '$INS'"
check "installer picks the kryonk kernel for dracut" "grep -q 'grep kryonk | head -n1)' '$INS' && grep -q 'dracut --force' '$INS'"
check "installer has a /bin/sh fallback next to kryntal" "grep -q 'LOGINSH=/bin/sh' '$INS' && grep -q 'LOGINSH=/usr/bin/kryntal' '$INS' && grep -q 'kryntal -c true' '$INS'"
check "installer registers shells in /etc/shells" "grep -q '/etc/shells' '$INS'"
check "installer user and root use LOGINSH" "grep -q 'useradd .* -s \"\$LOGINSH\"' '$INS' && grep -q 'usermod -s /bin/sh root' '$INS' && grep -q 'kryntal-login' '$INS'"
check "installer is rerunnable: stale mount and mapper cleanup" "grep -q 'kryonux-install-incomplete' '$INS' && grep -q 'cryptsetup close kryonuxcrypt' '$INS' && grep -q 'rm -f \"\$T/\$MARK\"' '$INS'"
check "installer wipes before formatting and keeps backups of limine files" "grep -q 'wipefs -a' '$INS' && grep -q 'limine.conf.bak' '$INS' && grep -q 'BOOTX64.EFI.bak' '$INS'"
check "installer enables dhcpcd and nftables" "grep -q 'dhcpcd nftables' '$INS'"
check "installer prepares kpkg directories and checks kpkg files" "grep -q 'var/db/kpkg/installed' '$INS' && grep -q 'var/cache/kpkg/distfiles' '$INS' && grep -q 'var/tmp/kpkg-build' '$INS' && grep -q 'etc/kpkg/\$f' '$INS' && grep -q 'usr/bin/kpkg' '$INS'"
check "installer writes a resolver for kpkg sync" "grep -q 'nameserver 1.1.1.1' '$INS'"
check "installer verifies users, passwords and bootloader at the end" "grep -q 'bootloader was not written' '$INS' && grep -q 'root password was not set' '$INS'"
check "rescue writes luks entries with initramfs" "grep -q 'rd.luks.uuid' '$RES' && grep -q 'module_path: boot():/initramfs.img' '$RES'"
check "installer and rescue share the limine entry layout" "grep -q 'path: boot():/vmlinuz' '$INS' && grep -q 'path: boot():/vmlinuz' '$RES'"
check "installer, rescue and mkiso pass shellcheck when available" "! command -v shellcheck >/dev/null || shellcheck -x -S error '$INS' '$RES' '$MK' '$MI' '$INIT'"
check "rescue can reset broken login shells" "grep -q 'act_shells' '$RES' && grep -q 'usermod -s /bin/sh' '$RES'"
check "installer --help works" "bash '$INS' --help"

for p in toolchain/gcc toolchain/binutils system/glibc system/linux-headers init/openrc boot/limine system/kmod system/eudev system/util-linux fs/e2fsprogs fs/dosfstools fs/btrfs-progs network/dhcpcd network/openssh network/nftables admin/doas tools/minisign tools/fastfetch tools/squashfs-tools tools/libisoburn fs/cryptsetup libs/zstd tools/cpio; do
  check "stage3 list has $p" "grep -qx '$p' '$LIST'"
done
check "stage3 list has no duplicates" "[ -z \"\$(sort '$LIST' | uniq -d)\" ]"
check "stage3 list uses our categories" "! grep -vE '^(system|fs|network|toolchain|build|tools|libs|boot|init|admin)/[a-z0-9+._-]+$' '$LIST'"
check "no foreign names in the ISO and stage3 scripts" "! grep -rIiE 'gentoo|portage|cachy|kryounix|cloudos' '$HERE/iso' '$HERE/stage3' '$MK' '$HERE/build-stage3.sh'"
check "kernel patch series is complete" "while read -r n; do [ -f '$HERE/kernel/patches/'\"\$n\" ] || exit 1; done < '$HERE/kernel/patches/series'"

printf '\niso tests: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" = 0 ]
