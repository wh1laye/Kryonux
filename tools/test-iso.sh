#!/bin/bash
set -u

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(dirname "$HERE")
pass=0
fail=0

ok() { printf 'PASS  %s\n' "$1"; pass=$((pass+1)); }
bad() { printf 'FAIL  %s\n' "$1"; fail=$((fail+1)); }
check() { if eval "$2" >/dev/null 2>&1; then ok "$1"; else bad "$1"; fi; }
check_show() { local out; if out=$(eval "$2" 2>&1); then ok "$1"; else bad "$1"; printf '%s\n' "$out" >&2; fi; }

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
check "installer does not require the 32-bit uefi loader" "! grep -q 'for f in .*BOOTIA32' '$INS'"
check "iso build points the seed libc and util-linux libraries at the new ones" "grep -q '^seed_libs$' '$HERE/iso/mkiso-inside.sh'"
check "installer reads users and groups without getent" "! grep -q getent '$INS'"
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
check "the iso adds the dhcpcd service and CA certificates" "grep -qx network_install '$HERE/iso/mkiso-inside.sh' && grep -qx ca_install '$HERE/iso/mkiso-inside.sh'"
check "installer enables dhcpcd and nftables" "grep -q 'dhcpcd nftables' '$INS'"
check "installer prepares kpkg directories and checks kpkg files" "grep -q 'var/db/kpkg/installed' '$INS' && grep -q 'var/cache/kpkg/distfiles' '$INS' && grep -q 'var/tmp/kpkg-build' '$INS' && grep -q 'etc/kpkg/\$f' '$INS' && grep -q 'usr/bin/kpkg' '$INS'"
check "installer writes a resolver for kpkg sync" "grep -q 'nameserver 1.1.1.1' '$INS'"
check "installer verifies users, passwords and bootloader at the end" "grep -q 'bootloader was not written' '$INS' && grep -q 'root password was not set' '$INS'"
check "rescue writes luks entries with initramfs" "grep -q 'rd.luks.uuid' '$RES' && grep -q 'module_path: boot():/initramfs.img' '$RES'"
check "installer and rescue share the limine entry layout" "grep -q 'path: boot():/vmlinuz' '$INS' && grep -q 'path: boot():/vmlinuz' '$RES'"
check_show "installer, rescue and mkiso pass shellcheck when available" "! command -v shellcheck >/dev/null || shellcheck -x -S error '$INS' '$RES' '$MK' '$MI' '$INIT'"
check "rescue can reset broken login shells" "grep -q 'act_shells' '$RES' && grep -q 'usermod -s /bin/sh' '$RES'"
E2E=$HERE/iso/kryonux-e2e
RUNNER=$HERE/test-iso-e2e.sh
WF=$REPO/.github/workflows/iso.yml
check "syntax: iso/kryonux-e2e and test-iso-e2e.sh" "bash -n '$E2E' && bash -n '$RUNNER'"
check "e2e harness is shipped in the live image and the build file list" "grep -q 'kryonux-e2e' '$MI' && grep -q 'iso/kryonux-e2e' '$MK' && grep -q 'kryonux-smoke' '$MI'"
check "e2e harness covers smoke, install, upgrade and rescue phases" "grep -q 'phase_smoke' '$E2E' && grep -q 'phase_install' '$E2E' && grep -q 'phase_upgrade' '$E2E' && grep -q 'phase_rescue' '$E2E'"
check "e2e upgrade phase runs kpkg sync and kpkg upgrade" "grep -q 'kpkg sync' '$E2E' && grep -q 'kpkg upgrade -y' '$E2E'"
check "installer has a post hook that is removed from the live-only smoke service" "grep -q 'KRYONUX_POST_HOOK' '$INS' && grep -q 'hook' '$E2E'"
check "rescue has an unattended --auto mode with rollback and doctor --fix" "grep -q -- '--auto' '$RES' && grep -q 'auto rollback ok' '$RES' && grep -q 'auto doctor ok' '$RES'"
check "e2e runner boots UEFI, the rescue entry, ext4 and btrfs" "grep -q 'find_ovmf' '$RUNNER' && grep -q 'default_entry: 2' '$RUNNER' && grep -q 'ext4 btrfs' '$RUNNER' && grep -q 'kpkg upgrade ok' '$RUNNER'"
check "e2e runner checks rollback and doctor in rescue" "grep -q 'auto rollback ok' '$RUNNER' && grep -q 'auto doctor ok' '$RUNNER'"
check "iso workflow runs the UEFI chain for ext4 and btrfs" "grep -q 'test-iso-e2e.sh chain .* ext4' '$WF' && grep -q 'test-iso-e2e.sh chain .* btrfs' '$WF' && grep -q 'test-iso-e2e.sh smoke' '$WF'"
check "iso workflow publish needs smoke, ext4 chain and btrfs chain" "grep -q 'name: ворота публикации' '$WF' && grep -q 'steps.gate.outcome' '$WF' && grep -q 'IBTRFS' '$WF'"
check "iso workflow checks the e2e scripts" "grep -q 'tools/iso/kryonux-e2e' '$WF' && grep -q 'tools/test-iso-e2e.sh' '$WF'"
check "iso workflow has no continue-on-error on the gating steps" "! awk '/id: (smoke|chain_ext4|chain_btrfs|gate)\$/{f=1} f&&/continue-on-error/{bad=1} /^      - name:/{if(!/ворота|цепочка|проверочная/)f=0} END{exit !bad}' '$WF'"
check_show "e2e scripts pass shellcheck when available" "! command -v shellcheck >/dev/null || shellcheck -x -S error '$E2E' '$RUNNER'"

check "installer --help works" "bash '$INS' --help"

for p in toolchain/gcc toolchain/binutils system/glibc system/linux-headers init/openrc boot/limine system/kmod system/eudev system/util-linux fs/e2fsprogs fs/dosfstools fs/btrfs-progs network/dhcpcd network/openssh network/nftables admin/doas tools/minisign tools/fastfetch tools/squashfs-tools tools/libisoburn fs/cryptsetup libs/zstd tools/cpio; do
  check "stage3 list has $p" "grep -qx '$p' '$LIST'"
done
check "stage3 list has no duplicates" "[ -z \"\$(sort '$LIST' | uniq -d)\" ]"
check "stage3 list uses our categories" "! grep -vE '^(system|fs|network|toolchain|build|tools|libs|boot|init|admin)/[a-z0-9+._-]+$' '$LIST'"
check "no foreign names in the ISO and stage3 scripts" "! grep -rIiE 'gentoo|portage|cachy|kryounix|cloudos' '$HERE/iso' '$HERE/stage3' '$MK' '$HERE/build-stage3.sh'"
check "kernel patch series is complete" "while read -r n; do [ -f '$HERE/kernel/patches/'\"\$n\" ] || exit 1; done < '$HERE/kernel/patches/series'"

# desktop (Wayland) profile
DK=$HERE/stage3/kryonux-desktop
DC=$HERE/stage3/kryonux-desktop-check
DL=$HERE/stage3/kryonux-desktop.list
for f in "$DK" "$DC"; do check "syntax: ${f#"$HERE"/}" "bash -n '$f'"; check "executable: ${f#"$HERE"/}" "[ -x '$f' ]"; done
check_show "desktop scripts pass shellcheck when available" "! command -v shellcheck >/dev/null || shellcheck -x -S error '$DK' '$DC'"
for p in seatd elogind dbus sway foot firefox font-noto pipewire wireplumber alsa-utils networkmanager bluez cups; do
  check "desktop list has $p" "sed -e 's/#.*//' -e 's/[[:space:]]//g' '$DL' | grep -qx '$p'"
done
check "desktop list has no duplicates" "[ -z \"\$(sed -e 's/#.*//' -e 's/[[:space:]]//g' '$DL' | grep -v '^\$' | sort | uniq -d)\" ]"
check "desktop list uses plain package names" "! sed -e 's/#.*//' -e 's/[[:space:]]//g' '$DL' | grep -v '^\$' | grep -vE '^[a-z0-9][a-z0-9+._-]*\$'"
for g in video audio input seat netdev lp; do check "desktop setup grants group $g" "grep -q 'GROUPS_DESKTOP=.*\\b$g\\b' '$DK'"; done
for v in XDG_SESSION_TYPE=wayland MOZ_ENABLE_WAYLAND QT_QPA_PLATFORM GDK_BACKEND XDG_RUNTIME_DIR XDG_DATA_DIRS XDG_CONFIG_HOME; do check "desktop environment sets $v" "grep -q '$v' '$DK'"; done
check "desktop setup handles elogind, seatd, dbus, NetworkManager, dhcpcd, bluetooth, cups" "grep -q 'enable elogind' '$DK' && grep -q 'enable seatd' '$DK' && grep -q 'enable dbus' '$DK' && grep -q 'enable NetworkManager' '$DK' && grep -q 'disable dhcpcd' '$DK' && grep -q 'enable bluetooth' '$DK' && grep -q 'enable cupsd' '$DK'"
check "desktop setup starts PipeWire and WirePlumber with the session" "grep -q 'pipewire wireplumber pipewire-pulse' '$DK'"
check "desktop setup creates the XDG directories" "grep -q 'Desktop Documents Downloads Music Pictures Videos' '$DK' && grep -q 'user-dirs.dirs' '$DK'"
check "desktop check covers services, groups, directories and software" "grep -q 'is not in group' '$DC' && grep -q 'XDG directory' '$DC' && grep -q 'enabled elogind' '$DC' && grep -q -- '--strict' '$DC'"
check "installer has KRYONUX_DESKTOP and runs the setup" "grep -q 'KRYONUX_DESKTOP=1|0' '$INS' && grep -q 'kryonux-desktop setup --user' '$INS' && grep -q 'kryonux-desktop-check' '$INS'"
check "installer desktop profile is off by default" "grep -q 'KRYONUX_YES:-0}\" = 1 ]; then DESKTOP=0' '$INS'"
check "installer keeps dhcpcd off when NetworkManager is the desktop network" "grep -q 'NetworkManager' '$INS'"
check "stage3 installs the desktop scripts and list" "grep -q 'kryonux-desktop kryonux-desktop-check' '$HERE/stage3/build-inside.sh' && grep -q 'kryonux-desktop.list' '$HERE/stage3/build-inside.sh'"
check "kryonux-desktop help works" "bash '$DK' help | grep -q kryonux-desktop"
check "kryonux-desktop list prints the packages" "bash '$DK' list | grep -qx sway"
check "kryonux-desktop rejects unknown commands" "! bash '$DK' bogus"
if [ "$(id -u)" = 0 ] && command -v usermod >/dev/null && command -v groupadd >/dev/null; then
  DR=$(mktemp -d /var/tmp/kryonux-desktop-test.XXXXXX)
  mkdir -p "$DR/etc/init.d" "$DR/etc/runlevels/default" "$DR/etc/conf.d" "$DR/home/tu"
  for s in dbus elogind NetworkManager dhcpcd bluetooth cupsd; do : > "$DR/etc/init.d/$s"; done
  ln -s /etc/init.d/dhcpcd "$DR/etc/runlevels/default/dhcpcd"
  printf 'root:x:0:0::/root:/bin/sh\ntu:x:1500:1500::/home/tu:/bin/sh\n' > "$DR/etc/passwd"
  printf 'root:x:0:\ntu:x:1500:\nvideo:x:27:\n' > "$DR/etc/group"
  printf 'root:*:1::::::\ntu:*:1::::::\n' > "$DR/etc/shadow"
  printf 'root:::\ntu:::\nvideo:::\n' > "$DR/etc/gshadow"
  check "desktop setup runs on a test root" "KRYONUX_DESKTOP_LIST='$DL' bash '$DK' setup --root '$DR' --user tu"
  for g in video audio input seat netdev lp; do check "test root: tu is in $g" "awk -F: -v g=$g '\$1==g && \$4 ~ /(^|,)tu(,|\$)/ {f=1} END {exit !f}' '$DR/etc/group'"; done
  check "test root: elogind and dbus enabled" "[ -L '$DR/etc/runlevels/default/elogind' ] && [ -L '$DR/etc/runlevels/default/dbus' ]"
  check "test root: NetworkManager replaces dhcpcd" "[ -L '$DR/etc/runlevels/default/NetworkManager' ] && [ ! -e '$DR/etc/runlevels/default/dhcpcd' ]"
  check "test root: bluetooth and cups enabled" "[ -L '$DR/etc/runlevels/default/bluetooth' ] && [ -L '$DR/etc/runlevels/default/cupsd' ]"
  check "test root: environment file and session launcher" "bash -n '$DR/etc/profile.d/kryonux-desktop.sh' && [ -x '$DR/usr/bin/kryonux-session' ] && sh -n '$DR/usr/bin/kryonux-session'"
  check "test root: XDG directories are owned by the user" "[ \"\$(stat -c %u '$DR/home/tu/Downloads')\" = 1500 ] && [ -f '$DR/home/tu/.config/user-dirs.dirs' ]"
  check "desktop setup is idempotent" "KRYONUX_DESKTOP_LIST='$DL' bash '$DK' setup --root '$DR' --user tu && [ \"\$(grep -c '^video:' '$DR/etc/group')\" = 1 ]"
  check "desktop check passes on the test root" "bash '$DC' --root '$DR' --user tu"
  check "desktop check --strict fails while software is missing" "! bash '$DC' --root '$DR' --user tu --strict"
  rm -f "$DR/etc/runlevels/default/dbus"
  check "desktop check fails without dbus" "! bash '$DC' --root '$DR' --user tu"
  check "desktop setup refuses a missing user" "! KRYONUX_DESKTOP_LIST='$DL' bash '$DK' setup --root '$DR' --user nobody1"
  rm -rf "$DR"
fi

printf '\niso tests: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" = 0 ]
