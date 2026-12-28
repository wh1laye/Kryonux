#!/bin/bash
set -eu

VERSION=${1:-0.0.1}
KVER=${2:-6.18.10}
NAME=${3:-kryonux-live-amd64-$VERSION.iso}
MARCH=${4:-x86-64-v3}
KRYONK_VER=${5:-0.0.1}

ISOSRC=/var/tmp/isosrc
ISOFILES=/var/tmp/isofiles
ISOOUT=/var/tmp/isoout
CK=kryonk-$KRYONK_VER-$MARCH
CMDLINE="root=live:CDLABEL=KRYONUX_LIVE rd.live.image apparmor=1 security=apparmor quiet init=/init"

say() { printf '==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

[ -f "$ISOSRC/$CK-vmlinuz" ] || die "no kernel: $CK-vmlinuz"
[ -f "$ISOSRC/$CK-modules.tar.zst" ] || die "no modules: $CK-modules.tar.zst"
[ -f "$ISOSRC/$CK-config" ] || die "no kernel config: $CK-config"
[ -f "$ISOFILES/init" ] || die "no init"
for c in zstd tar mksquashfs xorriso awk grep cpio ldd; do
  command -v "$c" >/dev/null || die "missing command: $c"
done

mkdir -p "$ISOOUT"

kernel_hardening() {
  cfg=$ISOSRC/$CK-config
  for sym in \
    CONFIG_SECURITY_APPARMOR \
    CONFIG_SECURITY_YAMA \
    CONFIG_SECURITY_DMESG_RESTRICT \
    CONFIG_HARDENED_USERCOPY \
    CONFIG_FORTIFY_SOURCE \
    CONFIG_STACKPROTECTOR_STRONG \
    CONFIG_VMAP_STACK \
    CONFIG_STRICT_KERNEL_RWX \
    CONFIG_STRICT_MODULE_RWX \
    CONFIG_RANDOMIZE_BASE \
    CONFIG_INIT_ON_ALLOC_DEFAULT_ON \
    CONFIG_INIT_ON_FREE_DEFAULT_ON \
    CONFIG_SLAB_FREELIST_HARDENED \
    CONFIG_SLAB_FREELIST_RANDOM \
    CONFIG_RANDOMIZE_KSTACK_OFFSET_DEFAULT \
    CONFIG_MODULE_SIG; do
    grep -q "^$sym=" "$cfg" || die "kernel config has no $sym"
  done
  for o in CONFIG_SQUASHFS CONFIG_SQUASHFS_XZ CONFIG_ISO9660_FS CONFIG_BLK_DEV_LOOP CONFIG_USB_STORAGE CONFIG_SYSFB_SIMPLEFB CONFIG_DRM_SIMPLEDRM CONFIG_FRAMEBUFFER_CONSOLE; do
    grep -q "^$o=y" "$cfg" || die "kernel config has no $o=y (the live image cannot boot), rebuild kryonk"
  done
  grep -qE '^CONFIG_(MITIGATION_)?PAGE_TABLE_ISOLATION=y' "$cfg" || die "kernel config has no PAGE_TABLE_ISOLATION"
  grep -q '^CONFIG_SECURITY_APPARMOR=y' "$cfg" || die "apparmor is not built into the kernel"
  grep -q '^CONFIG_LSM=.*apparmor' "$cfg" || die "apparmor is not in CONFIG_LSM"
  grep -q '^CONFIG_MODULE_SIG=y' "$cfg" || die "module signing is off"
  say "kernel hardening ok: apparmor, kspp, module signing"
}

modules_install() {
  zstd -dc "$ISOSRC/$CK-modules.tar.zst" | tar -xpf - -C /lib/modules
  local krel
  krel=$(cat "$ISOSRC/$CK-krel.txt")
  [ -d "/lib/modules/$krel" ] || die "no /lib/modules/$krel"
  depmod -a "$krel" || die "depmod failed"
}

squashfs_build() {
  mkdir -p /run/live
  printf 'nameserver 1.1.1.1\nnameserver 9.9.9.9\n' > /etc/resolv.conf
  mksquashfs / /run/live/filesystem.squashfs -comp xz -b 1M -noappend -wildcards -e \
    var/tmp/isosrc var/tmp/isofiles var/tmp/isoout var/cache/kpkg var/tmp/kpkg-build \
    var/log var/run var/lock run/live tmp var/tmp/initramfs-root \
    'proc/*' 'sys/*' 'dev/*' 'run/*'
}

initramfs_build() {
  local r=/var/tmp/initramfs-root b lib
  rm -rf "$r"
  mkdir -p "$r"/bin "$r"/lib64 "$r"/proc "$r"/sys "$r"/dev "$r"/run "$r"/mnt/iso "$r"/mnt/sq "$r"/mnt/rw "$r"/mnt/new
  for b in bash mount umount blkid sleep switch_root cat mkdir sha256sum find grep chmod; do
    command -v "$b" >/dev/null || die "no $b for the initramfs"
    cp -L "$(command -v "$b")" "$r/bin/$b"
    ldd "$(command -v "$b")" 2>/dev/null | awk '$1 ~ /^\//{print $1} $2 == "=>" && $3 ~ /^\//{print $3}' | while read -r lib; do
      [ -f "$lib" ] && install -D -m755 "$(readlink -f "$lib")" "$r$lib"
    done
  done
  ln -sf bash "$r/bin/sh"
  mkdir -p "$r/etc"
  printf '%s\n' /usr/lib /lib/x86_64-linux-gnu /usr/lib/x86_64-linux-gnu > "$r/etc/ld.so.conf"
  ldconfig -r "$r" || die "no library cache for the initramfs"
  for b in bash mount umount blkid sleep switch_root cat mkdir sha256sum find grep chmod; do
    chroot "$r" "/bin/$b" --version >/dev/null || die "$b does not run in the initramfs"
  done
  install -m755 "$ISOFILES/init" "$r/init"
  ( cd "$r" && find . | cpio -o -H newc --quiet | zstd -19 -q -c ) > "$ISOOUT/boot/initramfs.img" || die "initramfs was not created"
  [ -s "$ISOOUT/boot/initramfs.img" ] || die "initramfs is empty"
  rm -rf "$r"
}

iso_build() {
  mkdir -p "$ISOOUT/efi/boot" "$ISOOUT/boot" "$ISOOUT/kryonux"
  cp "$ISOSRC/$CK-vmlinuz" "$ISOOUT/boot/vmlinuz"
  cp /run/live/filesystem.squashfs "$ISOOUT/kryonux/rootfs.squashfs"
  ( cd "$ISOOUT/kryonux" && sha256sum rootfs.squashfs > rootfs.squashfs.sha256 )
  initramfs_build
  cat > "$ISOOUT/limine.conf" <<CONF
timeout: 5
default_entry: 1

/Kryonux Live
    protocol: linux
    path: boot():/boot/vmlinuz
    kernel_path: boot():/boot/vmlinuz
    cmdline: $CMDLINE
    module_path: boot():/boot/initramfs.img

/Kryonux Rescue / Recovery Mode
    protocol: linux
    path: boot():/boot/vmlinuz
    kernel_path: boot():/boot/vmlinuz
    cmdline: $CMDLINE kryonux.rescue
    module_path: boot():/boot/initramfs.img
CONF
  LIM=$ISOFILES/limine; [ -d "$LIM" ] || LIM=/usr/share/limine
  for f in limine-bios-cd.bin limine-uefi-cd.bin limine-bios.sys BOOTX64.EFI; do
    [ -f "$LIM/$f" ] || die "no limine file: $f"
  done
  cp "$LIM/limine-bios.sys" "$ISOOUT/"
  cp "$LIM/limine-bios-cd.bin" "$ISOOUT/"
  cp "$LIM/limine-uefi-cd.bin" "$ISOOUT/efi/boot/"
  cp "$LIM/BOOTX64.EFI" "$ISOOUT/efi/boot/bootx64.efi"
  xorriso -as mkisofs -o "$ISOOUT/$NAME" \
    -c boot.cat -b limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table \
    -eltorito-alt-boot -e efi/boot/limine-uefi-cd.bin -no-emul-boot \
    -isohybrid-gpt-basdat -V KRYONUX_LIVE "$ISOOUT"
  if command -v limine >/dev/null; then limine bios-install "$ISOOUT/$NAME" >/dev/null 2>&1 || die "limine bios-install failed"; fi
}

rescue_install() {
  [ -f "$ISOFILES/kryonux-install" ] || die "no kryonux-install"
  install -Dm755 "$ISOFILES/kryonux-install" /usr/sbin/kryonux-install
  [ -f "$ISOFILES/kryonux-rescue" ] || die "no kryonux-rescue"
  install -Dm755 "$ISOFILES/kryonux-rescue" /usr/sbin/kryonux-rescue
  [ -f "$ISOFILES/kryonux-kernel" ] || die "no kryonux-kernel"
  install -Dm755 "$ISOFILES/kryonux-kernel" /usr/sbin/kryonux-kernel
  [ -f "$ISOFILES/kryonux-e2e" ] || die "no kryonux-e2e"
  install -Dm755 "$ISOFILES/kryonux-e2e" /usr/sbin/kryonux-e2e
  cat > /etc/init.d/kryonux-smoke <<'EOS'
#!/sbin/openrc-run
description="Kryonux end to end test harness"
depend() {
  after local
}
start() {
  if grep -q 'kryonux.smoke' /proc/cmdline 2>/dev/null; then
    (
      sleep 3
      r=ok
      command -v kpkg >/dev/null 2>&1 || r="FAIL no kpkg"
      [ -x /usr/sbin/kryonux-install ] || r="FAIL no installer"
      [ -x /usr/sbin/kryonux-rescue ] || r="FAIL no rescue tool"
      printf 'kryonux-smoke: %s\n' "$r" > /dev/ttyS0 2>/dev/null || printf 'kryonux-smoke: %s\n' "$r"
      sync; sleep 1
      poweroff -f 2>/dev/null || echo o > /proc/sysrq-trigger
    ) &
    return 0
  fi
  /usr/sbin/kryonux-e2e run &
  return 0
}
EOS
  chmod 755 /etc/init.d/kryonux-smoke
  install -d /etc/runlevels/default
  ln -sf /etc/init.d/kryonux-smoke /etc/runlevels/default/kryonux-smoke
}

firewall_install() {
  local f
  for f in nftables.initd nftables.conf nftables.local; do
    [ -f "$ISOFILES/$f" ] || die "no $f"
  done
  command -v nft >/dev/null || die "no nft in the base, the nftables package is missing"
  install -Dm755 "$ISOFILES/nftables.initd" /etc/init.d/nftables
  install -Dm644 "$ISOFILES/nftables.conf" /etc/nftables.conf
  install -d /etc/nftables.d /etc/runlevels/default
  install -m644 "$ISOFILES/nftables.local" /etc/nftables.d/00-local.nft
  ln -sf /etc/init.d/nftables /etc/runlevels/default/nftables
}

network_install() {
  [ -f "$ISOFILES/dhcpcd.initd" ] || die "no dhcpcd.initd"
  command -v dhcpcd >/dev/null || die "no dhcpcd in the base, the dhcpcd package is missing"
  install -Dm755 "$ISOFILES/dhcpcd.initd" /etc/init.d/dhcpcd
  install -d /etc/runlevels/default
  ln -sf /etc/init.d/dhcpcd /etc/runlevels/default/dhcpcd
}

udev_install() {
  [ -f "$ISOFILES/udev.initd" ] || die "no udev.initd"
  command -v udevd >/dev/null && command -v udevadm >/dev/null || die "no udev in the base, the eudev package is missing"
  install -Dm755 "$ISOFILES/udev.initd" /etc/init.d/udev
  install -d /etc/runlevels/sysinit
  ln -sf /etc/init.d/udev /etc/runlevels/sysinit/udev
}

system_fixups() {
  [ ! -f /etc/login.defs ] || sed -i '/^SHA_CRYPT_/d' /etc/login.defs
  echo "$MARCH" > /etc/kryonux-march
  printf 'Kryonux %s \\n \\l\n\n' "$VERSION" > /etc/issue
  printf 'Kryonux %s\n' "$VERSION" > /etc/issue.net
}

wifi_install() {
  if ! command -v wpa_supplicant >/dev/null; then
    kpkg sync || die "kpkg sync failed"
    kpkg --allow-root-build --no-strict-sandbox install -y --bin network/wpa_supplicant || die "wpa_supplicant was not installed"
  fi
  install -Dm755 "$ISOFILES/wpa_supplicant.initd" /etc/init.d/wpa_supplicant
  install -Dm755 "$ISOFILES/kryonux-wifi" /usr/sbin/kryonux-wifi
  install -d /etc/runlevels/default
  ln -sf /etc/init.d/wpa_supplicant /etc/runlevels/default/wpa_supplicant
}

ca_install() {
  if [ ! -s /etc/ssl/certs/ca-certificates.crt ]; then
    [ -s "$ISOFILES/ca-certificates.crt" ] || die "no CA bundle"
    install -Dm644 "$ISOFILES/ca-certificates.crt" /etc/ssl/certs/ca-certificates.crt
  fi
  [ -s /etc/ssl/cert.pem ] || ln -sfn certs/ca-certificates.crt /etc/ssl/cert.pem
}

bluetooth_install() {
  if [ ! -x /usr/libexec/bluetooth/bluetoothd ]; then
    kpkg --allow-root-build --no-strict-sandbox install -y --bin network/bluez || die "bluez was not installed"
  fi
  [ -x /etc/init.d/dbus ] && [ -x /etc/init.d/bluetooth ] || die "no dbus or bluetooth init script"
  install -d /etc/runlevels/default
  ln -sf /etc/init.d/dbus /etc/runlevels/default/dbus
  ln -sf /etc/init.d/bluetooth /etc/runlevels/default/bluetooth
}

syslog_refresh() {
  [ -f /etc/init.d/syslog-ng ] || return 0
  install -m755 "$ISOFILES/syslog-ng.initd" /etc/init.d/syslog-ng
}

seed_libs() {
  local root=${1:-} d n new f ld ln_bin rm_bin i
  local -a to=() at=() old=()
  ld=$root/usr/lib/ld-linux-x86-64.so.2
  [ -x "$ld" ] && [ -e "$root/usr/lib/libc.so.6" ] || return 0
  for n in ld-linux-x86-64.so.2 libc.so.6 libm.so.6 libmvec.so.1 libdl.so.2 libpthread.so.0 librt.so.1 libutil.so.1 \
    libresolv.so.2 libanl.so.1 libnss_files.so.2 libnss_dns.so.2 libnss_compat.so.2 libthread_db.so.1 \
    libblkid.so.1 libfdisk.so.1 libmount.so.1 libsmartcols.so.1 libuuid.so.1; do
    [ -e "$root/usr/lib/$n" ] || continue
    new=$(readlink -f "$root/usr/lib/$n")
    for d in "$root/lib/x86_64-linux-gnu" "$root/usr/lib/x86_64-linux-gnu" "$root/usr/lib64"; do
      [ -e "$d/$n" ] || [ -L "$d/$n" ] || continue
      [ "$d" -ef "${new%/*}" ] && continue
      [ "$d/$n" -ef "$new" ] && continue
      to+=("${new#"$root"}")
      at+=("$d/$n")
      for f in "$d/$n".*; do
        [ -e "$f" ] || [ -L "$f" ] || continue
        old+=("$f")
      done
    done
  done
  ln_bin=$(PATH=$root/usr/bin:$root/bin:$PATH type -P ln)
  rm_bin=$(PATH=$root/usr/bin:$root/bin:$PATH type -P rm)
  # between the loader and libc links only the new loader with the new libc can run a program
  for i in "${!at[@]}"; do
    "$ld" --library-path "$root/usr/lib" "$ln_bin" -sfn "${to[i]}" "${at[i]}"
  done
  [ ${#old[@]} = 0 ] || "$ld" --library-path "$root/usr/lib" "$rm_bin" -f "${old[@]}"
}

db_prune_docs() {
  local root=${1:-} f p
  for f in "$root"/var/db/kpkg/installed/*/*/*/files; do
    [ -f "$f" ] || continue
    while IFS= read -r p; do
      case $p in
        usr/share/man/*|usr/share/doc/*|usr/share/info/*) [ -e "$root/$p" ] || [ -L "$root/$p" ] || continue ;;
      esac
      printf '%s\n' "$p"
    done < "$f" > "$f.new"
    cat "$f.new" > "$f"
    rm -f "$f.new"
  done
}

kernel_hardening
db_prune_docs
seed_libs
ldconfig
lsblk --version >/dev/null || { ldd "$(command -v lsblk)" >&2; false; } || die "lsblk does not run, the util-linux libraries do not match"
[ -x /etc/init.d/agetty ] && command -v agetty >/dev/null || die "no agetty, the system would have no login prompt"
install -d /etc/runlevels/default /etc/conf.d
for t in tty1 tty2 tty3; do
  ln -sf agetty "/etc/init.d/agetty.$t"
  ln -sf "/etc/init.d/agetty.$t" "/etc/runlevels/default/agetty.$t"
done
echo 'agetty_options="--autologin root"' > /etc/conf.d/agetty.tty1
mkfs.btrfs --version >/dev/null && btrfs --version >/dev/null || die "btrfs-progs does not run"
syslog_refresh
getent group root >/dev/null || { ldd "$(command -v getent)" >&2; false; } || die "getent does not work, the C libraries do not match"
say "installing the firewall"
firewall_install
network_install
udev_install
system_fixups
ca_install
wifi_install
bluetooth_install
say "installing the rescue tool"
rescue_install
say "installing kernel modules"
modules_install
say "building squashfs"
squashfs_build
say "building iso"
iso_build
say "iso ready: $ISOOUT/$NAME ($(du -h "$ISOOUT/$NAME" | cut -f1))"
