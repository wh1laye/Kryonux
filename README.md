🌐 [English](README.md) · [Русский](README.ru.md)

<div align="center">

<img src="docs/logo.svg" alt="Kryonux logo" width="120" height="120">

# 💎 Kryonux

**A security-hardened Linux distribution built on an LFS-style base.**

![version](https://img.shields.io/badge/version-v0.0.7-5fb4ff?style=flat-square)
![license](https://img.shields.io/badge/license-GPLv3-blue?style=flat-square)
![arch](https://img.shields.io/badge/arch-x86__64-informational?style=flat-square)
![init](https://img.shields.io/badge/init-OpenRC-success?style=flat-square)

[🌐 Website](https://wh1laye.github.io/Kryonux/) · [📖 Handbook](https://wh1laye.github.io/Kryonux/handbook/en/) · [📦 Releases](https://github.com/wh1laye/Kryonux/releases) · [🍳 Recipes](https://github.com/wh1laye/kpkg-recipes) · [💬 Forum](https://wh1laye.github.io/Kryonux/forum/)

</div>

---

## ✨ Overview

Kryonux is an independent Linux distribution built from scratch on an LFS-style base with `glibc`, `OpenRC`, `Limine` and its own kernel, `kryonk`. Every package is compiled from source by `kpkg`, a standalone package manager written in C.

| Component | What it is | Version |
| :--- | :--- | :--- |
| 🐧 **Kryonux** | The distribution | `v0.0.7` |
| 🧠 **kryonk** | Linux 6.18 LTS kernel with a hardened configuration (KSPP based) and the Kryonux patch series | `kryonk-0.0.7` |
| 📦 **kpkg** | Source-based package manager written in C | `0.0.1` |
| 🍳 **kpkg-recipes** | Package recipes in `.kpkg` format | [separate repository](https://github.com/wh1laye/kpkg-recipes) |
| 🐚 **Kryntal** | Kryonux command shell: Flow, Context, Recovery, `/bin/sh` fallback | [kryntal/README.md](kryntal/README.md) |
| 🗜️ **Stage 3** | Minimal base root filesystem archive | `kryonux-stage3-amd64-0.0.5.tar.xz` |
| 💿 **Live ISO** | Bootable installer image, published in Releases | `kryonux-live-amd64-0.0.7.iso` |

## 🛡️ Highlights

- 🔒 **Hardened kernel**: `kryonk` is the Linux 6.18 LTS kernel with a hardened configuration based on the KSPP recommendations and a small Kryonux patch series. Sources come from kernel.org and are verified with the kernel.org PGP signature, then the Kryonux patch series, KSPP options and built-in disk and filesystem drivers are applied, so it boots without an initramfs unless LUKS2 is used
- 🧱 **Restrictive defaults**: nftables with `drop` policies, sysctl hardening, limited logins and an unprivileged user with `doas`
- 🔐 **Full-disk encryption**: optional `LUKS2` with `TPM2` unlock and custom `Secure Boot` UKI images
- 🖥️ **UEFI and Legacy BIOS** with `ext4` or `btrfs`, booted by `Limine`
- 🗂️ **No systemd**: `OpenRC` services and per-recipe build options
- ♻️ **Safe upgrades**: automatic `btrfs` snapshots before `kpkg upgrade` and one-command `kpkg rollback`
- ✍️ **Signed releases**: artifacts are verified with `minisign` using `docs/kryonux.pub`

## 🚀 Quick start

> **Latest separate releases:** live ISO 0.0.7, stage 3 0.0.5, kernel `kryonk` 0.0.7.

> **Status:** the live ISO 0.0.7 is published in [Releases](https://github.com/wh1laye/Kryonux/releases). It can also be built from source with the scripts in `tools/iso/` (entry point `tools/mkiso.sh`). Requirements: x86_64, 2 GB RAM, 10 GB disk (20 GB to build packages), UEFI or Legacy BIOS.

1. Build the image from source (`bash tools/mkiso.sh`), or wait for a published image.
2. When a binary image is published, download `kryonux-live-amd64-0.0.7.iso` with its `.sha256` and `.minisig` files and verify it:

```sh
sha256sum -c kryonux-live-amd64-0.0.7.iso.sha256
minisign -V -p docs/kryonux.pub -m kryonux-live-amd64-0.0.7.iso
```

3. Boot the ISO and run the installer:

```sh
doas kryonux-install
```

The [handbook](https://wh1laye.github.io/Kryonux/handbook/en/) also covers manual installation step by step.

### 🛟 Emergency recovery

If the system does not boot or an update was interrupted, boot the live ISO and choose **Kryonux Rescue / Recovery Mode** in the Limine menu (or run `doas kryonux-rescue` in a normal live session). It finds the Kryonux partition, mounts the `@`, `@home` and `@snapshots` subvolumes and the EFI partition under `/mnt/kryonux`, then offers `kpkg rollback`, `kpkg doctor --fix`, a Limine repair and a chroot. Quit with `q` to unmount, then `reboot`. After a bad `kpkg update`, `kpkg self-rollback` restores the previous `kpkg` binary.

## 📦 kpkg

```sh
kpkg sync
kpkg search editor
kpkg info nano
kpkg install -a nano
kpkg upgrade
kpkg snapshots
kpkg rollback
kpkg lint hello-1.0.kpkg
kpkg install ./hello-1.0.kpkg
kpkg doctor
```

Package forms: `name`, `category/name`, `name@version`. Recipes are plain `.kpkg` files, see [kpkg/RECIPES.md](kpkg/RECIPES.md). Run `kpkg help` for every command and option.

To install `kpkg` on another system:

```sh
curl -fsSL https://raw.githubusercontent.com/wh1laye/Kryonux/main/kpkg/install.sh | sh
```

Overlays, the distfiles cache, the sandbox and rollback are described in [kpkg/README.md](kpkg/README.md) and [kpkg/CONFIG.md](kpkg/CONFIG.md); the recipe guide is [kpkg/RECIPES.md](kpkg/RECIPES.md).

### `.deb` and Arch package files

```sh
doas kpkg install ./file.deb
doas kpkg install ./file.pkg.tar.zst
```

`kpkg` unpacks the file and installs it through its own transaction, so `list`, `files` and `remove` work; the package is recorded as `foreign/name`. This is on the main branch and not in ISO 0.0.7.

- systemd units and SysV scripts are not installed and package scripts are not run; write your own OpenRC script
- Dependencies are not downloaded. Missing `.so` files or a too old glibc stop the install with a list
- Existing files are never replaced, the kernel, glibc and OpenRC cannot be replaced, and suid bits are removed
- A local file has no signature check: compare the SHA256 that `kpkg` shows before you confirm
- Debian libraries move from `/usr/lib/x86_64-linux-gnu` to `/usr/lib`

## 🐚 Kryntal

`kryntal` is the login shell of new users and the installer user, with a safe fallback: `kryntal-login` starts it only when `kryntal -c true` works and otherwise runs `/bin/sh` (`KRYNTAL_FORCE_SH=1`, `~/.kryntal-disable` and `/etc/kryntal-disable` skip it on purpose; `root` keeps `/bin/sh`). It adds:

- **Flow**: named command scenarios, `flow run NAME` stops at the first failing step
- **Context**: project profiles that set variables inside project directories (`context`)
- **Recovery**: hints after a failed command and `retry`, which asks before running again

Scripts with a shebang go to their own interpreter and never get hints. See [kryntal/README.md](kryntal/README.md).

## 🧠 Kernel

`kryonk` follows the Linux 6.18 LTS series from kernel.org and is built with a hardened configuration based on the KSPP recommendations and adds the Kryonux patches: integrity checks at boot reported through `/proc/kryonk` and the one-way `kernel.kryonk.lock` sysctl. These are hardening measures, not a security guarantee: `kryonk` has not been independently audited and the project makes no claims about it being more secure than other distributions. See [tools/kernel/README.md](tools/kernel/README.md) for the patch list, build variables and CI signing setup.

## 🗺️ Repository layout

| Path | Contents |
| :--- | :--- |
| `kpkg/` | Package manager sources, configuration and installer |
| `kryntal/` | Kryntal shell sources, themes, installer and tests |
| `tools/` | Stage 3, ISO and kernel build scripts, tests, forum SQL |
| `tools/kernel/` | `kryonk` patch series, configuration, boot checks and [README](tools/kernel/README.md) |
| `docs/` | Website sources (Russian and English) |
| `.github/` | CI workflows, issue and pull request templates |

## 🏗️ Build pipeline

1. 🧠 **kryonk**: the Linux 6.18 LTS tree from kernel.org with the Kryonux patch series, boot-tested in QEMU
2. 🗜️ **Stage 3**: a minimal root filesystem, only the toolchain, core utilities and `kpkg` 0.0.1, built with `kpkg` inside a chroot
3. 💿 **Live ISO 0.0.1**: stage 3 built with `kpkg` 0.0.1, the `kryonk` kernel and `Limine`, smoke-tested and install-tested in QEMU
4. ✍️ **Signing**: every artifact gets a `sha256` file and a `minisign` signature

## 🌐 Website

The site is static and lives in `docs/`.

- 🔗 https://wh1laye.github.io/Kryonux/
- 🔗 https://kryonux.pages.dev/

Run the site checks with `node tools/test-site.js`.

## 🧪 Tests

```sh
bash tools/test-kpkg.sh        # package manager, recipes, checksums
bash tools/test-iso.sh         # ISO, installer, versions, stage 3 list
bash tools/test-stage3-gate.sh # stage 3 rules
bash tools/test-kernel-patches.sh # kernel patch series on the latest 6.18
make -C kryntal check          # Kryntal shell
node tools/test-site.js        # website
```

The recipe tree has its own checks in [kpkg-recipes](https://github.com/wh1laye/kpkg-recipes).

## ⚠️ Known issues

- Secure Boot with own keys, signed UKI and LUKS2 with TPM2 are not tested on real hardware
- AppArmor is built into the kernel, no profiles are shipped
- `kpkg` snapshots and `kpkg rollback` need btrfs; on ext4 use backups
- Storage controllers other than SATA, NVMe, virtio and USB storage may need your own kernel
- `kryonk` has not been independently audited

## 🖥️ Supported hardware

| Item | Status |
| :--- | :--- |
| CPU | any `x86_64`, one image for all |
| Boot | UEFI and Legacy BIOS (disks up to 2 TB in BIOS) |
| Disks | SATA, NVMe, virtio, USB storage; `ext4` and `btrfs` |
| Network | wired DHCP, Wi-Fi through `iwctl` |
| Tested | Ryzen 7 5700X, Radeon RX 9060 XT, SATA: works |
| Everything else | `Untested` or `Known Issues`, see the [compatibility matrix](https://wh1laye.github.io/Kryonux/hardware/) |

Add your hardware on the [hardware page](https://wh1laye.github.io/Kryonux/hardware/).

## 🤝 Contributing

Contributions are welcome: bug reports, recipes and kernel or `kpkg` improvements. Please read [CONTRIBUTING.md](CONTRIBUTING.md) first. Report vulnerabilities privately as described in [SECURITY.md](SECURITY.md). Causes of build failures are collected in [TROUBLESHOOTING.md](TROUBLESHOOTING.md).

## 📜 License

Copyright © 2026 The Kryonux Project. Released under the [GNU General Public License v3.0](LICENSE).

The names "Kryonux", "kryonk" and "kpkg" and the official Kryonux crystal logo are identifiers of The Kryonux Project. Modified forks and unofficial builds distributed publicly must use a different name and logo. See [NOTICE](NOTICE) for details.

## ❤️ Support the project

<a href="https://nowpayments.io/donation?api_key=1fb8d9d7-88e2-48db-b923-17868a27790e" target="_blank" rel="noreferrer noopener">
  <img src="https://nowpayments.io/images/embeds/donation-button-black.svg" alt="Crypto donation button by NOWPayments" width="220">
</a>

---

<div align="center">

📝 See the [CHANGELOG](CHANGELOG.md) for release history.

</div>
