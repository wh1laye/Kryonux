# 📝 Changelog

All notable changes to The Kryonux Project are recorded here.

Component versions at this release: Kryonux `v0.0.1`, website `v0.0.1`, live ISO `v0.0.1`, stage 3 `v0.0.1`, kernel `kryonk-0.0.1`, kpkg `0.0.1`.

## Unreleased

### Kryntal and kpkg

- Added the `reboot`, `poweroff`, `halt`, `suspend`, `hibernate`, `logout` and `source` built-ins to Kryntal
- `kpkg update` now rebuilds Kryntal from the signed sources and also updates kpkg when only its code changed

### repository: binary build failures

- Recorded the remaining `binpkgs` recipe failures in the troubleshooting tables
- Recorded the fixes for the next round of `binpkgs` and `release` failures

### kpkg: several binary releases

- A `release=` line in the signed binary metadata selects the `binpkgs-N` release that holds the package

### website: handbook order

- Reordered the handbook chapters from installation to reference, added package manager sections based on the `kpkg` help and corrected the statement that there are no binary packages

### kpkg: dependency names

- A dependency without a version operator keeps its full name, so `libs/cairomm-1.16` is no longer read as `libs/cairomm`

### repository: documentation

- Fixed outdated versions, dead website links, the build privilege description and missing commands and tests in the Markdown documents

### repository: troubleshooting

- Recorded the package file and recipe build failures
- Recorded the `setuptools` failure on the system Python

### kpkg: package file fixes

- A package with very deeply nested directories no longer crashes `kpkg`, and an overlong name or version is refused instead of truncated
- A missing `.deb` or Arch file is reported as unreadable instead of being looked up as a recipe
- Added `tools/test-foreign.sh`: crash, fuzz and real download tests for `.deb` and Arch packages

### kpkg: package files

- `kpkg install` accepts local `.deb` and `.pkg.tar.{zst,xz,gz}` files as `foreign/name`, with library and glibc checks, no package scripts, no systemd units, no overwriting and no suid bits

### Website: handbook and light theme

- The Kryonux handbook is split into Kryonux, Stage 3, Kryonk, Kryntal, Kpkg, ISO and Troubleshooting parts, in Russian and English
- Troubleshooting is grouped by topic with error diagnostics; the Linux mode has a chapter on memory, load and isolation
- The light theme has grey borders around elements

### Website 0.0.7

- Removed the More menu with the status, news, hardware, compare and security pages and the news RSS feed
- Aligned the logo letters, restored the navigation icons, filled out the home page and put one footer on every page
- Removed the settings panel, extra themes, glow and frames; new flat design in `docs/flat.css`
- The header has an `RU`/`EN` button and a sun/moon theme button; English is the default language
- New home page with the 0.0.7 release files (`.iso`, `.sha256`, `.minisig`, `.sha256.minisig`) and binary packages
- The releases page lists every release file, including kernel and `kpkg` releases
- Versions in the handbook, news, RSS and README match ISO 0.0.7 and `kryonk` 0.0.7

### kpkg

- `kpkg` unpacks `.deb` sources with `ar`

### kpkg-recipes

- Fixed the GNOME and Plasma binary builds and recorded the causes in the troubleshooting tables

### ISO 0.0.7

- Bluetooth is installed and enabled in the live system and the installed system
- The installer adds Windows to the boot menu and asks again before wiping a Windows disk

### kryonk 0.0.7

- Enabled AMD pinctrl, DesignWare I2C, HP hotkeys, Bluetooth HID, webcam, card reader, AMD digital microphone, NTFS and exFAT drivers

### kpkg

- Builds now get a private writable `/dev/shm`, so tools that need POSIX semaphores work in the sandbox

### kryonk

- Enabled more Wi-Fi, USB network, laptop audio and touchpad drivers

### Repository

- Documented the `pango`, `ctypes`, FTS5 and Hyprland stack build failures
- Documented the latest binary package build failures in the troubleshooting guides
- Documented the `gtk4`, Hyprland and Python build failures

### kpkg

- Binary packages are downloaded while the plan is built, so a failed download no longer leaves a source build without its build dependencies
- A partly unpacked binary package is removed before the source build
- Fixed a buffer overflow in `kpkg checksum` for recipes with repeated `SHA256` lines

### ISO

- Added Wi-Fi: `wpa_supplicant`, the `kryonux-wifi` command and a Wi-Fi step in the installer
- Added GPU, Wi-Fi, Bluetooth, network and audio firmware and the wireless regulatory database
- Fixed the installer hanging while setting passwords: `SHA_CRYPT_*` rounds are removed from `login.defs`
- Fixed missing network on real hardware: udev now starts at boot and loads the drivers
- Module dependencies are generated for the real kryonk release, `/etc/kryonux-march` and `/etc/issue` are written, and the build host `resolv.conf` is no longer left in the image
- Added installer options to update packages, install extra packages and create a swap file, with a network check

### Stage 3

- Added the udev service and removed the `SHA_CRYPT_*` rounds from `login.defs`

- Fixed `kryonux-install` and `kryonux-tpm2` checks that could give a wrong result under `pipefail`

- Builds on a multiarch host now load the libraries from `/usr/lib` first
- Fixed silent truncation of long `DEPEND`, `RDEPEND` and `BUILD_FLAGS` values

## [Unreleased]

### Website
- Versions now match the releases: live ISO 0.0.4, stage 3 0.0.5, kernel `kryonk` 0.0.5

### Kryntal
- New `type NAME...` built-in; the README marks all 6 of 6 stages as done

### Repository
- `README.md` lists the latest ISO, stage 3 and kernel releases

### Stage 3 glibc
- New `tools/stage3/seed-glibc.sh` points the seed glibc libraries to `/usr/lib`, so programs with a `RUNPATH` (`clang`, `rustc`, `cargo`) no longer load a libc that does not match the loader

### 📖 Website
- The handbook describes binary packages (`name-bin`, `--bin`, `--bin-only`)

### 📦 Binary packages
- `kpkg`: `name-bin`, `--bin` and `--bin-only` install signed `.kpkbin` packages from the recipe repository; `kpkg binkey` prints a package key
- `kpkg`: the binary package key no longer depends on the directory the tree is in
- `kpkg install --rebuild` builds an installed package again, so the binary workflow also builds the stage3 base
- The installer downloads the desktop software as binaries instead of compiling it

### ✨ Changed
- Stage 3: `neofetch` is added with the same blue logo, and the Kryonux `fastfetch` configuration is always installed
- Stage 3: new large `fastfetch` logo built from the shape of `logo.svg`; the previous one is kept in `/etc/xdg/fastfetch/logo-classic.txt`

### 🐛 Fixed
- `kryonux-uki build` and `kryonux-tpm2 enroll` exited with an error after success (`w: unbound variable` in the EXIT trap), so `kryonux-kernel` and the initramfs rebuild stopped before secure boot signing
- `kryonux-tpm2 enroll`: a failed TPM sealing no longer leaves LUKS slot 7 occupied
- `kryonux-kernel rollback`: a full `/boot` no longer aborts the rollback while saving the failed kernel
- `kryonux-firewall remove`: the rule is restored when `nft` rejects the new ruleset
- `kryonux-audit`: an empty root password is reported as an error, not as a locked account
- `kryonux-rescue`: `resolv.conf.rescue` is no longer left in the repaired system
- Changelog: repeated headings in the unreleased section are merged
- ISO and installed system: boot stopped after `Starting local` with no login prompt, because `openrc-init` starts no terminals by itself; `agetty` is now enabled on tty1 to tty3, and the live session logs in as root
- ISO: `chmod` was missing from the initramfs
- Kernel: black screen and no boot from a USB stick on real hardware. `USB_STORAGE` was a module that the initramfs does not carry, and there was no early framebuffer console; both are now built in, and the kernel and ISO builds check it
- `iso.yml`: the bootloader check stops QEMU as soon as OpenRC starts instead of waiting 300 s in each mode
- Installer: on btrfs without an initramfs the root device is named `/dev/root`, which does not exist, so `kpkg snapshot` could not mount the top level; a new `kryonux-devroot` service creates the link
- ISO: the build stops early when `mkfs.btrfs` or `btrfs` does not run
- `iso.yml`: the btrfs chain also runs when the ext4 chain fails, so one run shows both results
- e2e: the upgrade step booted the UEFI Shell, because `-boot c` is ignored by OVMF and the disk was behind the shell in the saved boot order; the disk now has `bootindex=0`
- e2e: OVMF kept the disk first in its boot order and ignored `-boot d`, so the rescue step booted the installed system; the CD now has `bootindex=0`
- e2e: the rescue report did not reach the serial console, so its result lines could not be checked
- ISO: the base lists manual and info pages in the `kpkg` database but does not ship them, so `kpkg doctor` failed; the ISO build drops the missing entries
- Stage 3: removing the seed deleted the documentation installed by `kpkg`; only files no package owns are removed now
- e2e: the `kpkg doctor` output goes to the serial console when it fails
- ISO: `udevd` does not run in the system, so `dhcpcd` ignored every interface and there was no network; the service starts it with `--nodev` when `udevd` is absent, and the ISO always installs this script
- Installer: a loopback-only `resolv.conf` copied from the live system is replaced with a public resolver
- `iso.yml`: the BIOS boot path test edited the ISO without replaying the boot records, so it could not boot; BIOS and UEFI now use the same replayed image
- ISO: the base has no OpenRC script for `dhcpcd`, so neither the live nor the installed system had network; the ISO adds `/etc/init.d/dhcpcd` and enables it
- ISO: the base has no CA certificates, so HTTPS failed; the ISO takes the bundle from the build host
- e2e: smoke checks the `dhcpcd` service and the CA bundle, a network failure prints addresses, routes, DNS and the `curl` error
- `iso.yml`: the runner gets access to `/dev/kvm`, without it QEMU ran in software emulation and the test install hit its time limit
- e2e: without KVM the QEMU time limits are three times longer, a time-out is named in the log; the chain step and job limits are raised
- ISO: the initramfs gets its own `ld.so.cache` and the program loader paths, so `bash` finds `libreadline.so.8`; the build checks every program in it
- ISO: the loader in `/lib64` is switched together with `libc`, through the new loader, so no program runs with a mixed pair
- ISO: the whole `glibc` of the base points to the new one, the new loader with the old `libc.so.6` crashed programs
- e2e: the installer log goes to the serial console while the installer runs
- Installer: users and groups are read from `/etc/passwd` and `/etc/group`, because `getent` in the image aborts with `stack smashing detected`
- ISO: the old `util-linux` library files of the base are removed, so `ldconfig` cannot restore them
- ISO: the old `util-linux` libraries of the base point to the new ones, so `lsblk` runs and the installer sees the disk
- `iso.yml`: the bootloader check turns on the Limine serial console, so its log shows the loader errors
- Installer: `BOOTIA32.EFI` is optional, the `limine` package builds only the x86-64 UEFI loader
- `test-kernel-userspace.sh`: the previous kernel entry check covers the new `kernel_path` line
- ISO, installer, rescue, `kryonux-kernel`: Limine entries now really carry `kernel_path` next to `path`
- ISO: the build installs the current `syslog-ng.initd` over the one from an older stage 3 base
- `iso.yml`: the UEFI bootloader check boots its own test ISO built with `-boot_image any replay`, and OVMF is never passed with `-bios`
- `iso.yml`: the bootloader boot check builds the UEFI test ISO with `xorriso -indev/-outdev ... -boot_image any replay` (the in-place edit dropped the EFI boot image), keeps the in-place copy for BIOS, adds `kernel_path` and a 1 second Limine timeout, and passes OVMF only as a pflash drive instead of `-bios`
- `syslog-ng.initd`: `checkconfig` and `reload` return early when `/usr/sbin/syslog-ng` is missing, so the live ISO never prints `syslog-ng: not found`
- `test-iso-e2e.sh`: a failed e2e step prints the last 80 lines of its serial log, so the cause of an installer failure is visible in the CI output
- `mkiso-inside.sh`, `test-iso-e2e.sh`, `iso.yml`: the live Limine entries also carry `kernel_path`, because the UEFI boot of the ISO panicked with `linux: KERNEL_PATH not specified`; the e2e and bootpath test configs also get `serial: yes`, `verbose: yes` and `earlycon`
- `test-iso-e2e.sh`, `iso.yml`: the UEFI test ISOs with `console=ttyS0` are built with `xorriso -indev/-outdev ... -boot_image any replay` (the in-place `xorriso -dev` edit dropped the EFI boot image and OVMF fell through to the EFI shell); the BIOS check keeps the in-place copy; the e2e install chain boots the patched ISO with a 1 second Limine timeout, because without a serial console the `kryonux-e2e: firmware uefi` marker never reached the log and the install step timed out; the rescue test ISO is built the same way
- `syslog-ng.initd`: the service skips start and stop with a warning when `/usr/sbin/syslog-ng` is not installed, so the live ISO no longer prints `syslog-ng: not found` and `ERROR: syslog-ng failed to start` when the optional `admin/syslog-ng` package is missing
- `iso.yml` and `test-iso-e2e.sh`: UEFI boots use the OVMF code and vars files as pflash drives instead of `-bios`, because qemu could not load `OVMF_CODE_4M.fd` with `-bios`; the bootloader boot check edits `limine.conf` in place on a copy of the ISO (`xorriso -dev`) instead of rebuilding the image, because a rebuilt image moves `limine-bios.sys` and breaks the BIOS stage that `limine bios-install` patched; the check prints the end of the boot log when a mode fails; `mkiso-inside.sh` fails the build when `limine bios-install` fails
- `iso.yml`: the bootloader boot check now boots a copy of the ISO with `console=ttyS0` in `limine.conf`, because without a serial console the openrc output never reached the log and the check always failed; the shipped ISO is unchanged
- `iso.yml`: removed the legacy `itest` install step that waited for the `kryonux-smoke: itest ok` marker nobody prints and failed every run after a successful smoke; install checks are covered by the e2e ext4 and btrfs chains

### 📚 Docs
- README, website and handbook say that the live ISO 0.0.1 is published; the outdated note about missing `btrfs-progs` is removed

### 🗂️ Repository
#### Added
- `TROUBLESHOOTING.md` and `TROUBLESHOOTING.ru.md`: causes of CI and build failures and their fixes, linked from `README.md` and `AGENTS.md`

### 🌐 Website
#### Added
- handbook, `kryntal` section (Russian and `en/`): install and start, config keys, the command language, line editor, history and completion, prompt, Git segment and themes, scripts and the shebang table, help and troubleshooting
- handbook, Linux mode: new sections 6 to 11 (packages and building from source, the shell and scripts, init systems, logs and scheduling, security, Linux projects and ecosystem, practical guides), with the contents and the quick cards updated in both languages

### 💿 ISO
#### Fixed
- the live image installs `kryonux-install` into `/usr/sbin`, the smoke service prints `kryonux-smoke: ok`, and the `nftables` service with its rules is installed and enabled
- `mkiso.sh` downloads `-krel.txt` and passes the kernel config and `-krel.txt` into the chroot
- the kernel hardening check no longer requires `SECURITY_APPARMOR_BOOTPARAM_VALUE` and accepts `MITIGATION_PAGE_TABLE_ISOLATION`
- `squashfs` no longer reads `proc`, `sys`, `dev` and `run`
- the Limine files are taken from `/usr/share/limine` when `tools/iso/limine/` is missing
- stage 3 build: new `kryonux-syslog` step in `tools/stage3/build-inside.sh` installs the syslog-ng init script, conf.d file and config and enables it in the default runlevel, so the archive check no longer fails with `the archive is incomplete`; `admin/syslog-ng` is tried as an optional extra package
- stage 3 chroot build: `xsltproc`, `docbook-xsl` and `docbook-xml` are added to the debootstrap host packages in `tools/build-stage3.sh` and `.github/workflows/stage3-smoke.yml`, so `network/iputils` (meson `doc/`) no longer fails with `Program 'xsltproc' not found`
- `tools/iso/kryonux-e2e`: `first_root` is defined before `phase_rescue`, which calls it (shellcheck SC2218)
- `tools/iso/kryonux-e2e` and `tools/test-iso-e2e.sh`: shellcheck cleanup after a manual audit (`if` instead of `&& ||` chains, `ACCEL` as an array)
- `tools/iso/kryonux-e2e`: `IFS='=' read` is quoted in `load_plan` (shellcheck SC1097)
- `tools/test-iso.sh`: the shellcheck checks print the shellcheck output to stderr when they fail, so the exact `SCxxxx` lines show in the CI log
- `.github/workflows/iso.yml` now runs `tools/test-iso-e2e.sh` (smoke, ext4 chain, btrfs chain) and publishes only after the publication gate passes, as `tools/test-iso.sh` requires
- `.github/workflows/iso.yml`: the e2e scripts get `bash -n` and `shellcheck`, the e2e smoke, ext4 and btrfs UEFI chains are separate gating steps, and the release step runs only after the `ворота публикации` step passes; publishing now also requires `install_test_btrfs`
#### Added
- `tools/iso/kryonux-e2e` harness (service `kryonux-smoke` in the live image, plan disk labelled `E2EPLAN`) and `tools/test-iso-e2e.sh`: UEFI live boot, install on ext4 and btrfs, boot of the installed system with `kpkg sync` and `kpkg upgrade`, boot of the Kryonux Rescue / Recovery Mode entry with `kpkg rollback` and `kpkg doctor --fix`, without manual steps
- `kryonux-rescue --auto` runs `kpkg rollback -y` (btrfs) and `kpkg doctor --fix` unattended; `kryonux-install` supports `KRYONUX_POST_HOOK`
#### Fixed
- `iso.yml`: the `kryonux.smoke` and `kryonux.itest` markers waited for by the workflow were not produced by anything; the UEFI chain is now a gating step, publication needs smoke, the ext4 chain and the btrfs chain, and the release step runs only after the explicit gate
- `tools/test-iso.sh` checks the harness, the runner, `--auto` and the publication gate
#### Fixed
- `mkiso-inside.sh` builds the layout the installer, `init` and the workflow expect: `kryonux/rootfs.squashfs` (with `.sha256`), `boot/vmlinuz` and a new `boot/initramfs.img` (cpio of the live `init` and its tools); Limine entries use `boot():/boot/...` paths and the ISO stays BIOS and UEFI bootable
- `kryonux-install` cleans up a mount and an open `kryonuxcrypt` left by an interrupted install (marker `.kryonux-install-incomplete`), so a repeated run works
- login shell is `kryntal` only when it starts (`kryntal -c true`) and is listed in `/etc/shells`; otherwise `/bin/sh` is used for the user and root
- LUKS: dracut uses the `kryonk` kernel version; a stale `initramfs.img` is removed for non-LUKS installs
- a manual BIOS install on GPT checks the BIOS boot partition before anything is formatted
- the installed system has `dhcpcd` and `nftables` enabled, the `kpkg` directories (`/var/db/kpkg`, `/var/lib/kpkg`, cache, build directory owned by `kpkg-build`), a non-empty `resolv.conf`, and the installer checks `kpkg` and its keys, so `kpkg sync` and `kpkg upgrade` work right after the first boot
- `kryonux-rescue` writes `rd.luks.uuid` and the initramfs module for encrypted roots

### 🔧 kpkg
#### Fixed
- `tools/kpkg-stress-test.sh` 11a to 11d: the `src_compile` and `src_install` kill scenarios now write their marker into the sandboxed build directory (`$HOME`) instead of the test directory, so the phase is detected as reached when the build sandbox is active
#### Added
- remote `BINHOST`: `binhost` and `binhost_key` in `kpkg.conf`; a binary package is downloaded only over `https`, and installed only when the `.minisig` signatures of the package and its metadata verify, the metadata says `arch=x86_64` on an `x86_64` host, and the cache key and SHA256 match; otherwise `kpkg` builds from source
- binary package metadata records `arch`; `tools/binhost-sign.sh` signs a cache directory for publication
- `tools/test-kpkg.sh`: signed package used, bad signature, missing package, empty host, wrong architecture, unsigned metadata, opt-out and rejected `http://` URLs
#### Added
- `kpkg upgrade` upgrades `kpkg` first, then `glibc`, `linux-headers`, `binutils`, `gcc`, then `openrc`, the kernel and the bootloader, then everything else; the Btrfs snapshot is taken before the first package and a failed upgrade points to `kpkg rollback`
- existing files are replaced atomically (staged next to the target, `fsync`, `rename`), so a library such as `glibc` is never missing for a new process and running processes keep the old file; `ldconfig` runs after the merge
- `tools/test-kpkg.sh`: upgrade order, no gap while a library is replaced, a running process keeps the old library, `ldconfig`, a failing critical package leaves the old files and stops the rest, snapshot before the upgrade, rollback afterwards
- `tools/kpkg-stress-test.sh`: scenarios 11 to 16 cover SIGKILL and SIGTERM in `src_compile`, `src_install`, `pkg_preinst` and `pkg_postinst`, removal of stale files and directories on upgrade, damaged database records, upgrade of `kpkg` itself inside a mass `kpkg upgrade`, and ENOSPC while unpacking sources and while merging into the root
#### Fixed
- build phase processes are killed when `kpkg` dies from SIGKILL, so an orphaned build no longer keeps the lock and blocks the next `kpkg` run

### 🛠️ tools
#### Added
- `tools/benchmark.sh`: reproducible measurements of base set install time, package build time, peak RAM and live ISO boot time in QEMU, printed as a Markdown table; unmeasurable metrics are printed as `n/a`

### 📚 docs
#### Added
- hardware compatibility matrix (CPU, GPU, Wi-Fi, Ethernet, NVMe, SATA, UEFI and more) with `Tested`, `Untested` and `Known Issues` statuses on the hardware page and in `README.md`
#### Changed
- removed unconfirmed speed claims ("fast", "fast install", boot and runtime "speed") from the website and README until real measurements exist
#### Added
- full Russian versions `CODE_OF_CONDUCT.ru.md`, `kryntal/README.ru.md`, `tools/README.ru.md` and `tools/kernel/README.ru.md` with the language switcher; links in all `.ru.md` files point to Russian siblings
- the website rewrites links to documentation in the GitHub repository to `.ru.md` for `RU` and to `.md` for `EN`
- `tools/test-site.js` checks that every documentation `.md` has a `.ru.md` pair, both have the language switcher and every link and anchor inside is valid
- full Russian versions `README.ru.md`, `CONTRIBUTING.ru.md`, `SECURITY.ru.md`, `SUPPORT.ru.md`, `ACCESSIBILITY.ru.md`, `kpkg/README.ru.md`, `kpkg/CONFIG.ru.md` and `kpkg/RECIPES.ru.md`; internal links in them point to the `.ru.md` siblings
- a language switcher `🌐 [English](...) · [Русский](...)` as the first line of all these files, English and Russian
- `tools/test-release.sh` checks the switchers, the links and the version numbers of the Russian files
#### Changed
- `README.md`, `kpkg/README.md`, `kpkg/RECIPES.md`, `kpkg/CONFIG.md` and `tools/kernel/README.md` match the current project: kpkg architecture, overlays (`repos.conf`), distfiles and binary caches, sandbox, rollback and `self-rollback`, a recipe build walkthrough, the Kryntal shell (Flow, Context, Recovery, `kryntal-login` fallback), recovery with `kryonux-rescue`, known issues and a supported hardware table; kernel checks are listed
- handbook (Russian and `handbook/en/`): new 11.7 "Overlays, cache, sandbox and rollback", new section 15 "The kryntal shell", new 8.1 "Known issues", contents updated, FAQ is section 16
- `hardware/` has a supported hardware table; `releases/` describes release files, verification, recovery and known issues; `docs/README.md` lists the content; English strings are in `I18N_EXTRA`
- `docs/sw.js` cache version `50`

### 🐚 kryntal
#### Added
- `kryntal/tests/resilience.sh` and `kryntal/tests/resilience.py`, run by `make -C kryntal check`: damaged, binary, truncated, huge and unreadable config, damaged history, damaged profiles and a binary `.kryntal` file, a 600 command session with pipelines and subshells without descriptor leaks or memory growth, unusual `TERM` values and bursts of window resizes

### 🐧 kryonk
#### Added
- `tools/test-kernel-userspace.sh` checks the Limine fallback entry for the previous working kernel after install, repeated install, second update, failed update, missing initramfs, full `/boot` and rollback
#### Fixed
- `kryonk.config` enables `SQUASHFS`, `SQUASHFS_XZ`, `ISO9660_FS`, `OVERLAY_FS`, `BTRFS_FS`, and `build-kryonk.sh` checks them after `olddefconfig`; the live ISO needs a rebuilt kryonk
- `kryonux-kernel install` stages the kernel and initramfs first, adds the fallback entry before the boot files are replaced, no longer overwrites the previous kernel when the same kernel is installed again, and adds the previous initramfs to an existing fallback entry

### 🚀 release
#### Added
- `tools/test-release.sh`, run by `tools/test-all.sh`: checks that `kpkg`, `kryntal`, `kryonk`, stage 3, the ISO, `AGENTS.md`, `README.md`, `CHANGELOG.md`, the website and the bug template carry one version; that `kpkg` and `kryntal` binaries report it; that `kryonk`, stage 3 and ISO artifacts are checksummed and signed through `tools/sign.sh`; a `sign.sh` round trip with a temporary key when `minisign` is installed, including a tampered file; and the policy files
#### Fixed
- `tools/test-all.sh`: the sanitizer run of the fsync failure tests no longer fails on the ASan link order, and `kpkg/binpkg.c` has no source comments again
#### Changed
- `SECURITY.md` and `SUPPORT.md`: versioning policy, update procedure between releases, rollback and rescue, plain text bug report template; the bug form asks for the component

### 📦 kpkg
#### Added
- several recipe repositories: `/etc/kpkg/repos.conf` (`name = /absolute/path [priority]`, default priority 10, higher wins, the main tree has priority 0) lets overlays shadow or extend the main tree per package; missing, relative and duplicate paths are skipped, an empty or absent file changes nothing; `kpkg repos` lists them by priority
- distfiles cache: a cached source is checked against its SHA256 before every use and is never downloaded again; a corrupt cached file is removed and fetched again
- `tools/test-kpkg.sh` covers overlay priorities, shadowing, new packages, fallback and the distfiles cache
- local binary package cache (`binpkgs`): `kpkg install --binpkg` stores the staged image as `binpkgdir/<cat>-<n>-<ver>-<key>.tar.gz` with a `.meta` file (recipe directory hash, flags, SHA256) and installs it without rebuilding when the recipe and the flags are unchanged; a damaged package is detected, removed and rebuilt; `--no-binpkg` and `binpkgs=yes|no` in `kpkg.conf` control it, off by default; recipes with `pkg_preinst`/`pkg_postinst` are always built; `kpkg binpkgs list|verify|clean`
- per-package build options in `/etc/kpkg/package.kpkg` (`category/name KEY=value ...`: `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `BUILD_FLAGS`, `JOBS`, `BINPKG=no`), the file must be owned by root and not writable by others, flags use the same checks as `config.kpkg`
- `kpkg deptree package` prints the dependency tree (installed state, cycles and unresolved dependencies marked); `kpkg revdeps [-a] package` lists installed packages, or with `-a` all recipes, that depend on it
- `tools/test-kpkg.sh` covers `binpkgs`, per-package options, `deptree` and `revdeps`
#### Fixed
- `allow_root_build=yes`, `strict_sandbox=no` and `network_sandbox=no` in the configuration files no longer weaken the build: they are ignored with a warning that names the explicit flag, so a missing sandbox fails the build unless `--no-strict-sandbox` is passed
- every distfile is checked against its SHA256 again immediately before extraction, and a changed file stops the build before anything is unpacked
- the build phases set `no_new_privs` before they drop to the build user, so setuid programs cannot regain root
- a run with `--no-network-sandbox` prints a warning
- `SIGINT`/`SIGTERM`/`SIGHUP`/`SIGQUIT` now kill the whole build process group before `kpkg` exits, so an interrupted build no longer leaves an orphaned process that keeps the lock
- `kpkg remove` keeps `/etc` files changed since install (checksums stored in the database entry as `etcsums`); entries without checksums keep every `/etc` file
- `kpkg rollback` checks for a btrfs root before asking for confirmation
- a staged image with real `/bin`, `/sbin`, `/lib` or `/lib64` directories is merged into `/usr` before it is copied when the system root uses symlinks for them, so installs no longer fail with `cannot overwrite non-directory`
- installing a package over a running binary no longer fails with `Text file busy` (`cp -a --remove-destination`), which stopped `system/coreutils`
#### Changed
- The package record in the database is now written as one atomic unit: `files`, `dirs` and `meta` are written and synced in a `.stg-<version>` staging entry and published with a single `rename`; `txn.journal` gets a new `db_staged` state, so recovery rolls an unfinished write back (`db_commit`) or completes it (`db_staged`) and never mixes old and new data; `kpkg doctor` reports leftover staging entries and `kpkg doctor --fix` removes them
- The build sandbox now remounts every mount point listed in `/proc/self/mountinfo` read-only, keeping the original `nosuid`, `nodev` and `noexec` flags; only `/tmp` and the package work directory stay writable

### 🖥️ desktop
#### Added
- desktop (Wayland) profile: `kryonux-desktop setup|install|list` enables seatd or elogind, dbus, NetworkManager (replaces dhcpcd) or dhcpcd, BlueZ and CUPS in OpenRC, adds the user to `video`, `audio`, `input`, `seat`, `netdev`, `lp` and `lpadmin`, writes `/etc/profile.d/kryonux-desktop.sh` (Wayland and XDG variables), the `kryonux-session` launcher that starts PipeWire, WirePlumber and the compositor, and the XDG user directories; `tools/stage3/kryonux-desktop.list` is the software list (compositor, terminal, browser, fonts, audio and network tools) installed through `kpkg`
- `kryonux-desktop-check [--user NAME] [--root DIR] [--strict]`: post-install check of services, groups, directories, environment and software
- `kryonux-install`: `KRYONUX_DESKTOP=1|0` (asked in interactive mode, off for unattended installs) and `KRYONUX_DESKTOP_PKGS=1`
- `tools/test-iso.sh` and `tools/test-stage3-gate.sh` check the desktop profile, `test-iso.sh` also runs the setup and the check on a test root

### 🧠 kryonk
#### Fixed
- `kernel.kryonk.lock`: the check and the write were not atomic, so two racing writers could unlock a locked sysctl; the handler now parses into a local value and decides under a mutex, every write after the lock fails with `EPERM`, reads and writes of the state use `READ_ONCE`/`WRITE_ONCE` (`/proc/kryonk` too)
- `build-kryonk.sh` removes `security/kryonk` before applying the series: a reused source tree got the new-file hunks appended a second time and failed to build
- `mkcpio.py` no longer embeds the output file name in the gzip header, so the test initramfs is reproducible
- the README no longer claims that `/proc/kryonk` shows the module loading state

#### Added
- `kryonux-kernel install|rollback|status` (on the ISO and in the installed system): keeps the previous kernel and initramfs as `vmlinuz.old`/`initramfs.img.old`, adds a `previous kernel` Limine entry, checks the boot image header and copies, keeps the failed kernel as `vmlinuz.bad`, and refreshes the UKI and the Secure Boot hashes after install and rollback
- `kryonk-extra.config` and the optional lists in `kryonk-config.sh`: Bluetooth profiles and vendor support, `USB_UAS`, `MMC_BLOCK`, `I2C_HID`, Intel LPSS, `INTEL_IDLE`, battery and AC, thermal, RAPL, suspend, `DRM_XE`, virtual GPUs, more Ethernet and USB network drivers, UCSI and multitouch
- the userspace boot check reports the guard values and tests that the lock is one-way; `userspace-verdict.sh` also rejects `Oops`, `BUG` and `Call Trace`

### 🧪 repository
#### Added
- `tools/test-kernel-patches.sh` runs offline on a kernel skeleton: applies and reverses the series, re-applies it to a reused tree, checks the lock for races, balanced mutex use and `single_release`, checks the config for hardware, power, Secure Boot, LUKS2 and TPM2 options and for contradictions between fragments, and tests `kryonux-kernel` (update, rollback, refusals, UKI and Secure Boot refresh); the kernel.org download and PGP checks run when the network is reachable
- `tools/test-kernel-userspace.sh` covers the guard, lock and oops checks of the verdict, reproducible and large initramfs images and a missing busybox
#### Added
- `tools/test-iso.sh` has 25 more checks: ISO layout, BIOS/UEFI boot, installer partitioning, Limine, LUKS2, shell fallback, rerun safety, network and `kpkg` readiness, rescue
#### Added
- `tools/test-kpkg.sh` has security tests: SHA256 mismatch stops before any phase and extracts nothing, tampered cached and source files, writes outside the build directory, dropped privileges and `no_new_privs`, scrubbed environment, weaker isolation in the configuration, runs without root, forged recipe tree signatures
- `tools/test-kpkg.sh` covers dependency cycles, multi-source SHA256, unreachable repository, corrupt database and journal, `SIGINT`/`SIGTERM` during a build, user data on remove, `rollback`, `snapshot` and `doctor` failures

### 🐚 Kryntal
#### Added
- `kryntal-login`: login shell wrapper that starts `kryntal` only when `kryntal -c true` works (5 s limit) and otherwise runs `/bin/sh`; `KRYNTAL_FORCE_SH=1`, `~/.kryntal-disable` and `/etc/kryntal-disable` skip `kryntal` on purpose; `make install` and `install.sh` install it
- `make check` covers the wrapper (fallback on failure, missing binary, hang, empty environment, exit status), `TERM` values `xterm-256color`, `linux`, `vt100` and empty, narrow and wide terminals, interactive programs, `Ctrl+C` in commands, pipelines and edited lines, `SIGTERM`, `SIGPIPE`, redirects, `SIGWINCH` at the prompt and during a command, a 300-command session, a failing flow and recovery

#### Changed
- `root` keeps `/bin/sh`; new users and the installer user get `kryntal-login` as the login shell (`/etc/default/useradd`, `/etc/shells`); stage 3 and `kryonux-install` fall back to `/bin/sh` when `kryntal` does not start
- `kryonux-rescue` has a menu item that resets broken login shells to `/bin/sh` and the chroot opens `/bin/sh`
#### Changed
- `root` and users created by the installer get `kryntal` as the login shell when it is installed
- stage 3 builds and installs `kryntal` to `/usr/bin`, lists it in `/etc/shells` and makes it the default login shell for new users; `/bin/sh` and `/bin/bash` stay untouched and the build falls back to bash when kryntal does not build
#### Fixed
- `make check` no longer fails the 59 PTY tests in CI: `tests/run.sh` sets `TERM` when it is unset or `dumb`, pins a Git identity and ignores the global Git config; the workflow runs the suite with `dash`, `LC_ALL=C` and prints every `FAIL` line
- `install.sh` and `uninstall.sh` pass `shellcheck` (SC1007)

#### Changed
- `make check` has stress tests for nested functions and flows at the depth limit, very long arguments, variables and paths, many commands, syntax errors without descriptor leaks, runs without `HOME`, `TERM`, `XDG_CONFIG_HOME` and `PATH`, and `SIGINT`, `SIGTERM` and `SIGPIPE` during pipelines and flows
- The whole test suite was run under AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer with no findings
- Context finds the project root without Git by walking up to the nearest directory with `.kryntal`, `Makefile`, `Cargo.toml`, `go.mod`, `pyproject.toml` or another project marker; the search stops at the home directory and never reaches `/` (`context.c`: `marker_root`)
- `README.md` and `help context` state that `PATH += VALUE` prepends `VALUE` to the beginning of `PATH`
- `make check` covers root detection by marker, switching Context profiles, restoring the environment and manual pinning
#### Fixed
- Recovery skips wrapper commands together with their own flags and arguments when it looks for the build tool: `sudo -u root make`, `sudo -E -g wheel make`, `nice -n 10 make`, `nice -10 make`, `env -u VARIABLE make`, `env VAR=val make` and chains such as `sudo -u root env -u A VAR=1 nice -n 5 make` are recognised as `make` (`recovery.c`: `head_of`, `skip_wrapper`)
- `make check` covers wrapped builds with `sudo`, `nice`, `env`, `nohup` and `command`, a wrapped `make -j4` and a wrapped non-build command
- Prefix assignments are applied one after another while the line is expanded and restored before the command words, redirects and the command itself are expanded, so `X=5; X=1 Y=$X` gives `Y=1`, `X=1 echo "$X"` still prints `5`, and a failed expansion leaves the shell variables unchanged (`exec.c`, `env.c`: `var_restore`)
- A script file no longer loads the aliases and functions of the config file; `-c` and interactive sessions still do
- The built-in palettes follow the documented roles: `git` is blue, `git_dirty` red, `git_staged` green and `git_untracked` yellow in `default`; `nord`, `dracula` and the `gruvbox` theme colour the directory without bold; `solarized` uses 256-colour indexes
- A whitespace-only prompt separator is no longer coloured, so the status segment keeps a plain space before `rc=N`
- An empty `symbol` is reported as an invalid value; `config` prints `theme =` when no theme is active and prints `git_dirty`, `git_staged` and `git_untracked` without quotes
- `retry` usage, `help retry` and the overview mention `-y, --yes` and the `Run it again? [y/N]` question; `help pwd`, `help :`, `help config` and `help version` have examples in English and Russian
- A failed build whose output matches no known pattern says that the cause was not recognised (`причина не определена`) instead of implying a diagnosis; `help recovery` describes it
- `tests/ptydrive.py` validates `PTY_COLS` and `PTY_ROWS`, writes input completely, tolerates a vanished child and a closed output pipe, and always kills and reaps the child and closes the terminal
- Completion of an unfinished `${` no longer closes the brace twice when `}` already follows the cursor, and a cursor position past the end of the line is clamped to the line length instead of being read out of bounds
- The history file honours `XDG_CONFIG_HOME` only when it is an absolute path; an empty or relative value falls back to `~/.config/kryntal/history`, as the config, themes, profiles and flows already did
- The screen width of text is now calculated in one place (`util.c`: UTF-8 decoding, wide CJK and emoji characters, zero-width and combining marks, ANSI escape sequences ignored) and used by both the prompt and the line editor; `dir_max`, `dir_ellipsis` and the prompt clipping count wide characters as two columns instead of one per code point
- `make check` covers a relative and an empty `XDG_CONFIG_HOME` for the history file and `dir_max` with wide characters
- Prefix assignments are expanded one after another, so `A=1 B=$A cmd` gives `B` the new value of `A` (also for `${A}`, for chains and for assignment-only lines); the earlier value is not touched, the values stay temporary and the command words are still expanded in the shell's own environment
- `make check` covers `$10`, `${10}`, `${11}`, `${12}` in functions (`$10` is `${1}0`, as in POSIX shells), missing multi-digit arguments and sequential prefix assignments
- `context` finds flows in `NAME.kryntal` files as well as `NAME.flow` files, so the flow list of the project matches `flow list` and `flow run`; names that are not valid flow names are skipped
- `retry` restores the whole recorded execution context before running the command again, not only the directory: the profile that was active at the failure (also when it was chosen with `context use` or switched off with `context off`) and the values of its variables, including a variable that was unset or changed after the failure; the previous profile, its mode and the variable values are put back afterwards when the retried command did not change them itself, and `retry` no longer announces a profile switch while it changes the directory
- Variables whose value contains a newline are not stored in the `retry` snapshot
- `make check` covers `.kryntal` flows in `context` and `retry` with a profile switched by `cd`, switched off and with a changed variable
- `return` inside a Flow step ends the flow and the calling user function instead of being swallowed by the flow; the flow reports completion with the steps run so far, the function gets the status of `return`, and a flow started outside any function keeps the shell line running
- Scripts are checked for NUL bytes in the whole file, not only in the first 512 bytes, so a binary file with a late NUL byte is refused with `cannot execute binary file` and status `126`
- `make check` covers `return` in flows (inside a function, with and without a status, at top level) and a late NUL byte in a script
- A redirect of a built-in, function or assignment whose target descriptor was closed before the command now closes it again afterwards; previously `open` could return that very descriptor and the shell kept it open and wrote later output into the file; the descriptor is saved before the file is opened, also when the redirect fails
- `make check` covers closed descriptors after output, append, input, function and descriptor-copy redirects, a failed redirect and a descriptor that was open
- `flow check NAME` now also verifies that every command exists: built-ins, aliases (including aliases defined by earlier steps), functions (including functions defined by earlier steps or in the session) and programs in `PATH`; every command of a pipeline is checked, commands after prefix assignments and after `command` are checked, and the body of every function a step calls is checked too, with the report naming the function (`command not found: 'x' in function 'f'`); words that need expansion or a path (`$VAR`, quotes, `./tool`) are skipped
- `flow NAME` for a flow that does not exist reports `flow not found, see 'flow list'` (English and Russian) and exits with `1` instead of printing the usage; an invalid flow name still prints the usage
- `make check` covers the new `flow check` rules and the `flow not found` message
- `flow check` verifies the command after `builtin`: `builtin nonexistent_command` is reported as `not a shell builtin: 'x'` (also inside functions, English and Russian) instead of being skipped
- `flow check` no longer exits silently when the body of a function cannot be parsed; it reports `invalid syntax in the body of function 'f'` with the step and fails
- `flow check` checks the body of every function declared in the flow, also when the flow never calls it; functions that were already checked through a call are not reported twice
- `flow check` states that a command name that needs expansion (`$MY_COMMAND`, command substitution) is dynamic and cannot be checked statically; this is a warning and does not fail the check
- A `;` inside a `# ...` comment of an inline flow (`flow NAME { ... }` in the config file) no longer splits the steps; the comment runs to the end of the line, while a quoted `#`, `$#` and `a#b` are not comments
- `make check` covers the `builtin` check, uncalled functions, unparsable function bodies, dynamic command names and `;` in inline comments

#### Added
- Tab completion for Context: `context` offers the subcommands `list`, `use`, `auto`, `off`, `refresh`, `doctor`, `trust` and `untrust`; `context use` offers the names of the available profiles (from `NAME.profile` files) and nothing after the name has been typed; `trust` and `untrust` complete directories
- `make check` covers Tab completion for Flow (subcommands, flow names from `NAME.flow` and `NAME.kryntal`, `--dry-run`, no name after the name) and for Context, and an unfinished `${` with and without a closing `}` after the cursor
- Tab completion for Flow: `flow` offers the subcommands `list`, `run`, `show` and `check` together with the names of the available flows (from the config and from `NAME.flow` and `NAME.kryntal` files); `flow run` offers `--dry-run` and `--` and then the flow name, and `flow show` and `flow check` offer the flow name; no name is offered after the name has already been typed
- `tests/ptydrive.py` is restored: it starts the shell in a pseudo-terminal, decodes `\r`, `\t`, octal and `\x` escapes in its arguments, sends each argument after the output settles and the shell is the foreground process, honours `PTY_COLS` and `PTY_ROWS`, prints the session output and returns the shell exit status, so the interactive `make check` cases run again
- `.github/workflows/kryntal.yml` builds Kryntal and runs `make -C kryntal check` on `x86_64` and ARM64 runners, then checks `install.sh` and `uninstall.sh` and the driver syntax
- `context` without arguments shows the project root (Git root, the matched directory or the current one), the directory, the Git state, the profile with its mode, the `match` rule that fired, the variables it changed, the trust state, tools found for the project (`make`, `cmake`, `cargo`, `node`, `go`, `python3`, `git` and others, with versions only for trusted projects), the available flows and the last 5 commands; an interactive `cd` announces a profile switch\n- `context doctor` checks every `.profile` file (invalid lines and values, missing or shared `match` directories, repeated variables, missing `PATH` entries, loader variables such as `LD_PRELOAD`) and exits with `1` on errors; `context trust [DIR]` and `context untrust [DIR]` keep trusted projects in `~/.config/kryntal/trusted` (`KRYNTAL_TRUSTED` override)\n- Recovery and retry messages, the failure state fields and the pipeline report types that `recovery.c` already uses are now declared in `kryntal.h` and `messages.h`, so Kryntal builds again\n- Project profiles (`context.c`): `NAME.profile` files in `~/.config/kryntal/profiles` (`KRYNTAL_PROFILES` and `XDG_CONFIG_HOME` overrides) with several `match = DIR` lines, `NAME = VALUE` and `NAME += VALUE` (prepends to the current value), the longest matching directory wins and the profile switches automatically on `cd`; the shell remembers the old value, whether it was set and whether it was exported, so deactivation restores local variables as local, exported ones as exported and removes variables that did not exist; new `context list`, `use NAME`, `auto`, `off` and `refresh`
- Kryntal Recovery: a child process now reports a failed program start or redirect to the shell as a structured record (kind, `errno`, exit code, name or path) through a close-on-exec pipe, and the shell prints the hint, also for every stage of a pipeline; the exit status stays `127` or `126`
- Recovery build analysis: the last 16 KiB of the error output of build tools (`make`, `ninja`, `cmake`, `gcc`, `cc`, `g++`, `clang`, `cargo`, `go`, `npm`, `yarn`, `pnpm`, `mvn`, `gradle`, `configure`) is kept while it is still shown unchanged, and known messages (missing header or library, `undefined reference`, `No rule to make target`, `missing separator`, `-Werror`, undeclared or implicit names, internal compiler error, missing `pkg-config` or CMake dependency, full disk, out of memory, permission denied, no network, missing tool or compiler, npm `ERESOLVE`) get an explanation of the cause
- `retry` stores the profile, the reason of a failed start and the variables of the profile with the command, directory and exit status, shows them with notes about a changed profile or variables (secret-looking values are hidden) and asks `Run it again? [y/N]` before running; new `retry -y` / `--yes` skips the question
- `help` is driven by one command catalogue in `help.c` (overview, pages and `Tab` completion); `config`, `pwd`, `:`, `version` and `help recovery` pages gained examples
- Tests for the confirmation, `retry -y`, cancelling, structured pipeline reports, build diagnosis in both languages and the usage and examples of every help page
- New `kryntal/` directory with stage 1.1 of the Kryntal shell: a C17 source build (`Makefile` with `-Werror`, hardening flags and a target check that accepts only Linux `x86_64` and ARM64), `install.sh` and `uninstall.sh` (prefix, `DESTDIR` and `--purge` support, no prebuilt binaries) and `make check` with a shell test suite
- Interactive read-eval-print loop with quoting, a built-in set (`help`, `exit`, `cd`, `pwd`, `echo`, `lang`, `config`, `version`), external command execution with exit status tracking and `Ctrl+C` / `Ctrl+D` handling
- Config reader for `~/.config/kryntal/config` (`lang`, `prompt`, `KRYNTAL_CONFIG` and `XDG_CONFIG_HOME` overrides) with line-numbered warnings for invalid lines, unknown keys and bad values
- Language engine with English (`en`) as the default for every message and Russian (`ru`) on request through `--lang`, `KRYNTAL_LANG` or `lang = en | ru`; all messages live in one table in `kryntal/messages.h`, so a missing translation fails the build

- Command line parser (`parse.c`) with a lexer and a syntax tree: `'...'`, `"..."` and `\` quoting, comments, and line-level syntax errors for dangling operators, missing redirect targets and unsupported `&` and `<<`
- Variable expansion (`expand.c`, `env.c`): `$VAR`, `${VAR}`, `$?`, `$$`, `~`, field splitting of unquoted values, `NAME=value` shell variables, `NAME=value command` prefix assignments and bad substitution errors
- Pipelines with `|`, redirects `>`, `>>`, `<`, `N>`, `N>>`, `N<` and descriptor copies `N>&M` (such as `2>&1`) applied left to right, and the chains `;`, `&&` and `||` with the usual status rules (`exec.c`); built-ins work in pipes and with redirects, and their file descriptors are restored afterwards
- Built-ins `export` (with `-p` and a quoted sorted listing), `unset` and `env`; `env` with arguments falls through to the external `env`
- Messages for syntax errors, bad substitutions, ambiguous redirects, bad descriptors, pipe errors, invalid identifiers and invalid options in English and Russian
- About 120 new `make check` cases for quoting, expansion, pipes, redirects, chains, syntax errors and the environment built-ins

- Aliases (`alias.c`): `alias`, `alias NAME`, `alias NAME=VALUE`, `alias -p` and `unalias [-a]`; an alias is expanded in command position at the start of a line and after `|`, `&&`, `||`, `;` and variable assignments, never expands itself, stops alias loops and skips quoted words
- Functions (`func.c`): `name() { ... }`, `fn name() { ... }`, `fn name { ... }` and `function name { ... }` with multi-line bodies (brace on the next line, quotes, comments and `${VAR}` are safe), definitions after `;`, calls in pipes, with redirects and with prefix assignments, positional parameters `$0` to `$9`, `${N}`, `$#`, `$*`, `$@` and `"$@"`, `return`, `local`, `unset -f`, the `:`, `command` and `builtin` built-ins and a 200-call nesting limit
- Config file definitions: `alias NAME = VALUE` lines and function definitions are read from `~/.config/kryntal/config` and loaded for interactive sessions, `-c` and standard input; only definitions are read, nothing runs at start, and invalid lines or unfinished functions are reported with line numbers; `config` shows the alias and function counts
- Script mode (`script.c`): `kryntal SCRIPT [ARGS...]`, `kryntal -c COMMAND NAME ARGS...` and `--`; a script with a `#!/bin/sh`, `#!/bin/bash`, `#!/usr/bin/env bash` or any other non-Kryntal shebang is handed to that interpreter before the config is read, `*.sh` and `*.bash` files without a shebang go to `/bin/sh` and bash, `#!/usr/bin/env kryntal` scripts and a shebang pointing back at Kryntal run natively without a loop, and bad interpreters, missing, unreadable and binary files get clear messages and statuses 127 and 126
- 84 new `make check` cases for aliases, functions, config definitions and script hand-off

- Command history (`history.c`): every interactive command line is appended to `~/.config/kryntal/history` (`XDG_CONFIG_HOME` and `KRYNTAL_HISTORY` overrides) with its start time, duration in milliseconds and exit status; one tab separated entry per line with escaped newlines, so a multi-line function is a single entry; the directory is `0700`, the file `0600`, scripts, `-c` and piped input are never recorded, a failed write is reported once, and the file is cut to the newest 10000 entries at start
- Built-in `history [N|clear]`: lists entries as `NUMBER  DATE TIME  rc=STATUS  DURATION  COMMAND` (all of them or the last `N`), reads the file on every call so other sessions show up, and `history clear` empties the file and is not recorded itself; `config` shows the history file and `help` lists the command
- Line editor (`edit.c`) for terminals: UTF-8 aware cursor movement and editing, word moves, `Ctrl+A/E/B/F/K/U/W/Y/L/D/C`, `Up` / `Down` history browsing, correct redraw of lines that wrap, and the terminal is restored on exit, `SIGTERM` and `SIGHUP`; without a usable terminal the old line-by-line input stays
- Incremental history search on `Ctrl+R` (`Ctrl+S` goes forward): live match display, repeated `Ctrl+R` for older matches, `Esc` / `Ctrl+G` / `Ctrl+C` to cancel, `Enter` to run the match, any other key to edit it, a `failed` state when nothing matches, and the previous search text reused on an empty search
- English and Russian messages for the history built-in, its usage and I/O errors, the write warning, the search prompts and the new `KRYNTAL_HISTORY` line of `--help`
- About 55 new `make check` cases for the history file format, the built-in and its errors, and interactive recording, `Ctrl+R`, `Up` / `Down`, UTF-8, editing keys, wrapping and `history clear` through a pseudo-terminal driver (`tests/ptydrive.py`, needs `python3`; the interactive cases are skipped without it)
- Real-time syntax highlighting (`syntax.c`): the line is tokenized with the same quoting, operator, redirect and comment rules as the parser and coloured on every key press; built-ins and keywords are bold green, external programs found in `PATH` green, aliases bold cyan, functions bold magenta, unknown commands red, flags cyan, quoted strings yellow, `$VAR` references blue, existing paths underlined, operators and redirects magenta and comments grey; unterminated quotes, `NAME=value` prefixes, `command` / `builtin`, function definitions (`name()`, `fn name`, `function name`) and UTF-8 text are handled, and `PATH` lookups are cached per prompt
- `Tab` completion (`complete.c`): command names (built-ins, aliases, functions and every `PATH` executable), flags (built-in flags, a table of common tools, `--help` / `--version` and the flags already used with the command in the history, without ever running a program), files and directories with `~/`, directory-only completion for `cd`, redirect targets, built-in arguments (`lang`, `history`, `alias`, `unalias`, `export`, `unset`, `unset -f`) and `$NAME` / `${NAME}` variable names; names are escaped or kept inside open quotes, a unique match is inserted with a space or `/`, several matches insert the common prefix and a second `Tab` lists them in columns, more than 100 variants ask first, and no match rings the bell
- History autosuggestions: the newest history entry that starts with the typed text is shown in grey after the cursor and accepted with `Right` or `Ctrl+F` (one word with `Ctrl+Right` or `Alt+F`); `Enter` never takes it
- Config keys `highlight` and `suggest` (`on`, `off`, `yes`, `no`, `true`, `false`, `1`, `0`; both default to `on`), shown by `config`, and `NO_COLOR` disables colours
- English and Russian messages for the completion question and the new `config` lines; `help` mentions `Tab` and the suggestion keys
- 48 new `make check` cases for highlighting colours, `NO_COLOR` and the config switches, completion of commands, files, quotes, flags, variables and arguments, the variant list and its question, and suggestions with `Right`, `Ctrl+F`, `Ctrl+Right` and wrapped lines

- Configurable prompt (`prompt.c`): `prompt` in `~/.config/kryntal/config` is now a format string with `%d` (current directory), `%D`, `%u`, `%h`, `%t`, `%s` (exit code after a failure), `%T` (duration of the last command), `%e`, `%r`, `%p` (symbol), `%|` (separator), `%%` and inline `%{colour}` markers; it is rendered before every line, a plain text prompt such as `kryntal> ` keeps working, and a bad token or colour is reported with its line number
- Prompt symbols and separators: keys `symbol`, `symbol_error`, `symbol_root`, `separator`, `status_ok`, `status_error` and `prompt_cont` (the continuation prompt)
- Colour palettes: `palette = default | solarized | nord | dracula | mono | none`, per-role overrides `color_dir`, `color_ok`, `color_err`, `color_time`, `color_user`, `color_host`, `color_sep` and `color_dur`, and inline colours as names, `bright_*`, `0` to `255`, `#rrggbb`, `bold`, `dim`, `italic`, `underline`, `reverse` and `on_*` backgrounds joined with `+`; colours follow `NO_COLOR`, `TERM` and whether the output is a terminal
- Current directory indicator with neat shortening: `$HOME` as `~`, `dir_max` columns, `dir_keep` trailing components, `dir_ellipsis` and `dir_style = truncate | fish`; shortening counts UTF-8 characters, cuts one huge component from the left, and control characters in directory, user and host names are shown as `?`
- Exit code and duration indicators: the last command's status and run time (`850ms`, `3.2s`, `2m05s`, `1h02m`, `1d03h`) are measured by the shell loop and shown by `%s` and `%T`, the duration only from `duration_min` milliseconds
- Built-in `prompt [-c]` previews the rendered prompt; `config` lists the new keys; `help` and `--help` texts exist in English and Russian
- About 70 new `make check` cases for tokens, shortening, UTF-8 and hostile names, statuses, colours and palettes, config errors and the interactive prompt, duration and continuation prompt through a pseudo-terminal

- Live Git information in the prompt (`git.c`): the new `%g` token shows the current branch with change indicators, `%G` shows only the indicators and `%b` only the branch; staged (`+`), dirty (`*`, unstaged changes, deletions and conflicts) and untracked (`?`) states come from one `git status --porcelain=v2` run per prompt with a `git_timeout` (default 500 ms), the branch is read from `HEAD` first so it still shows when `git` is missing or slow, and linked worktrees, submodule `.git` files, repositories without commits and a detached `HEAD` (`@` and the short hash) are handled; nothing is shown outside a repository and the repository is found without starting `git`
- Git keys `git`, `git_timeout`, `git_max`, `git_prefix`, `git_staged`, `git_dirty`, `git_untracked` and `git_clean`, the colour roles `git`, `git_dirty`, `git_staged` and `git_untracked` (`color_*` keys, `%{git}` markers and every built-in palette), and `config` lines for them; an empty symbol hides an indicator and an empty `git_untracked` skips the untracked scan
- The prompt never runs code from a repository: `git` is started with `core.fsmonitor=false`, optional locks and terminal prompts off, `/dev/null` as input and its own process group, and is killed when the timeout expires
- Colour themes (`theme.c`): `theme = NAME` in the config loads `NAME.theme` from `~/.config/kryntal/themes/` (`XDG_CONFIG_HOME` and `KRYNTAL_THEMES` overrides), then from `PREFIX/share/kryntal/themes/`, then falls back to a built-in palette of that name; a theme file sets `color_ROLE` keys and optionally a base `palette`, and the order of strength is the config `color_*` keys, the theme and the palette; bad lines are reported with the theme file name and line number
- Ten ready-made themes in `kryntal/themes/`: `catppuccin`, `forest`, `gruvbox`, `high-contrast`, `light`, `monokai`, `ocean`, `one-dark`, `sunset` and `tokyo-night`; `make install` and `install.sh` copy them to `share/kryntal/themes` and `uninstall.sh` removes them
- Built-in `theme [NAME]` lists every theme with its source and marks the active one, or switches the theme for the current session; `Tab` completes theme names; English and Russian messages for the theme and Git features, `help` and `--help` (`KRYNTAL_THEMES`)
- About 120 new `make check` cases for the Git segment (states, symbols, shortening, detached HEAD, worktrees, empty repositories, a hung or missing `git`, a hostile `core.fsmonitor`, colours, the live interactive prompt) and for themes (lookup order, precedence, errors, listing, switching, every shipped theme)
- Kryntal Flow (`flow.c`): named scenarios run with `flow run NAME`; flows are `flow NAME { ... }` blocks in `~/.config/kryntal/config` (one step per line, `#` comments, the last of two equal names wins) or `NAME.flow` files in `~/.config/kryntal/flows/` (`KRYNTAL_FLOWS` overrides the directory); every step is a full command line run in the current shell, so variables, aliases, functions and `cd` are shared and flows may call other flows up to 8 levels deep
- Built-in `flow [list]`, `flow show NAME` and `flow run NAME`: `run` prints a `[N/M]` line per step with its result and time, stops at the first failing step, prints a summary with the step count, status and total time, and returns 0 or the status of the failing step; unknown and invalid names, empty flows and over-long flows get clear messages and statuses 1 and 2; invalid headers and unclosed blocks in the config are reported with line numbers
- Kryntal Context (`context.c`): environment profiles `~/.config/kryntal/profiles/NAME.profile` (`KRYNTAL_PROFILES` overrides the directory) with `match = DIR` lines (several allowed, the longest match wins), `description`, `NAME = VALUE` exported variables (`~`, `$VAR` and `${VAR}` expand unless single quoted) and `NAME += VALUE` to prepend to a value such as `PATH`
- Automatic profile pick-up by directory at start and after every `cd`; leaving a project restores the earlier values and unsets variables that did not exist; interactive sessions announce a change; the config key `context = on | off` (default `on`) switches it, `config` shows it, and scripts do not read profiles
- Built-in `context`: shows the project (Git root or current directory), the directory, the Git branch with modified, staged and untracked state (independent of the prompt Git segment), the active profile with its mode, description and variable names, and the last five commands from the history with status and time; `context list`, `context use NAME`, `context auto` and `context off` manage profiles by hand
- English and Russian messages for the new built-ins, `help` entries, `--help` lines for `KRYNTAL_FLOWS` and `KRYNTAL_PROFILES`, `README.md` sections and `config.example` hints
- 90 new `make check` cases for flow blocks and files, progress, failure handling, nested flows, config errors, profile matching, variable restore, `+=`, quoting, Git state, manual and automatic modes, and interactive announcements and recent commands through the pseudo-terminal driver

- Kryntal Recovery (`recovery.c`): in interactive sessions a failed command is followed by a dimmed `hint:` line that explains the likely cause; the command, its output and its exit status are never changed, and scripts, `-c` and piped input stay silent
- Recovery hints for typos (closest built-in, alias, function or `PATH` program by Damerau-Levenshtein distance, transpositions such as `gti` first, up to three names, `cd..` becomes `cd ..`, an unknown name points to `kpkg search`), `permission denied` (file without execute permission with the `chmod u+x` command, directory used as a command, unreadable file, redirect into a place that cannot be written with the `| doas tee` advice, `noexec` mounts), paths (nearest existing name for `cd`, redirects and file arguments of failed tools, missing directory with `mkdir -p`, file where a directory is expected, link loops, read-only file system, too long names), missing interpreters, crashes (`SIGSEGV`, `SIGABRT`, `SIGBUS`, `SIGFPE`, `SIGILL`) and the out-of-memory killer
- Recovery hints for builds (`make`, `ninja`, `cmake`, `gcc`, `cc`, `g++`, `clang`, `rustc`, `cargo`, `go`, `npm`, `yarn`, `pnpm`, `mvn`, `gradle`, `configure`, also behind `sudo`, `doas` and `env`): missing `Makefile` with the project file that is really there (`CMakeLists.txt`, `configure`, `autogen.sh`, `meson.build`), missing project files, parallel `-j` output that hides the first error, and a short note for a failed compile or configure step
- Hints speak English by default and Russian with `lang = ru`, `--lang ru` or `KRYNTAL_LANG=ru`; the new config key `recovery = on | off` (default `on`) switches them and `config` shows it
- Built-in `retry [-s | --show]`: repeats the last failed command line exactly as typed in the directory where it first ran, returns to the current directory afterwards unless the command moved the shell, prints the hints again, forgets the command after a success and keeps it after another failure; `-s` shows the stored command, status and directory; it works for interactive and piped input
- Built-in `help [COMMAND | TOPIC]...`: a detailed page with usage, behaviour and examples for every built-in and for the topics `syntax`, `editing`, `functions` and `recovery`; aliases, functions and external programs are explained, a misspelled name gets a suggestion, `Tab` completes names; the overview lists `retry` and points to `help COMMAND`
- All new messages, help pages and hints in English and Russian in `messages.h`; `say2` and `msg_fmt` fill two placeholders
- 138 new `make check` cases for help pages in both languages (every built-in is checked), `retry` state, directory and status handling, silent scripts, and interactive hints for typos, paths, permissions, crashes, builds, languages and `recovery = off` through the pseudo-terminal driver

#### Changed
- Unrecognised build failures now say that the cause was not recognised instead of suggesting generic causes; the hint texts for `make`, `cc`, `cargo`, `npm`, `cmake` and `configure` were reworded and translated
- `retry` no longer runs the stored command without asking; scripts and piped input answer with the next input line or use `retry -y`
- The default `prompt` now contains `%g`, so the branch and changes show inside a Git repository without any configuration; outside a repository the prompt looks as before
- `config_report` is split into `config_report_from`; config issues can point at a theme file
- `kryntal/README.md`: stage 2.2B, new "Git" and "Themes" sections, the new tokens, keys and roles, `theme` in the built-in list
- `kryntal/config.example`: the `%g` tokens, `theme`, `git*` keys and the new colour roles
- `AGENTS.md`: the Kryntal layout lists `git.c`, `theme.c` and `themes/`
- `Makefile`: builds `git.c` and `theme.c` and compiles in the system themes directory from `PREFIX`; `install.sh` passes `PREFIX` to the build
- `edit_readline` takes the shell state instead of the history so the editor can see aliases, functions, variables and the config
- `kryntal/README.md`: stage 2.1, new "Syntax highlighting", "Tab completion" and "History suggestions" sections and the `highlight` / `suggest` keys; was stage 1.2B-2, a new "History and line editing" section and the `history` built-in in the list
- `AGENTS.md`: the Kryntal layout lists `tests/ptydrive.py`
- `AGENTS.md`: added `kryntal/` to the layout and its build commands
- `-c` runs its text line by line, so it can define and call functions; a line that is not a function definition is parsed exactly as before
- `$#`, `$@`, `$*` and `$1` to `$9` now expand instead of staying literal
- `cd`, `exit` and `lang` report `too many arguments` with their own name; the built-ins moved to `builtin.c`

### 🧱 stage 3
#### Added
- `tools/test-stage3-gate.sh` runs `base_layout` and `kryonux-users.sh` twice in a seed chroot (root only), compares the state after both runs, and checks `pwck -r`, `grpck -r`, the `kpkg-build` account, `ldconfig` and `/lib64`
- `build-inside.sh` has a `kryonux-base-layout` step: base directories and merged-`/usr` symlinks, `/etc/ld.so.conf` and `ldconfig`, `passwd`/`group`/`shadow`/`gshadow` with correct modes, base groups and the `kpkg-build` user via `kryonux-users.sh`, OpenRC runlevel directories and `/sbin/init`
- `tools/test-stage3-gate.sh` checks the build scripts and, with `--root DIR` or `STAGE3_DEEP=1` on an archive, the base system: `/etc`, `/usr`, `/var`, `/lib` layout, symlinks, dynamic linker, libraries, `ldconfig`, OpenRC, account files, `kpkg-build`, kernel modules directory and headers; `STAGE3_IDEMPOTENCE=1` checks that `RESUME=1` skips finished steps
#### Fixed
- `nogroup` gets a `gshadow` entry, so `grpck -r` is clean
- the base layout creates `/usr/lib64`, so `/lib64` is never a dangling symlink
- the stage 3 gate no longer fails when a library exists in only one of the checked directories (`ls` with several paths) or when OpenRC runlevel links are absolute
- `build_user` is no longer appended to `/etc/kpkg/kpkg.conf` twice when the setup runs again
- the stage 3 archive check requires `etc/passwd`, `etc/group`, `etc/shadow` and `etc/ld.so.conf`

### 🧪 Tests
#### Added
- `--require-stress` for `tools/test-kpkg.sh` and `tools/kpkg-stress-test.sh` (and `KPKG_REQUIRE_STRESS=1`): a skipped stress scenario is an error; `tests.yml` enables it and builds `kpkg` with the full CI warning flags
- Stress scenario 9: power loss between the database update and the final `txn.journal` commit, including staging leftovers and `kpkg doctor --fix`

#### Changed
- Stress scenario 8 fails instead of warning when a separately mounted file system stays writable during a build

#### Fixed
- `stage3-smoke` no longer fails with `Cannot find a C++ compiler that supports both C++11` while bootstrapping CMake: `isolate_headers` copies the seed `c++/<ver>` target headers to `/usr/include/c++/<ver>/x86_64-linux-gnu/` before removing the multiarch directory, and `bootstrap_base` ends with a `c++ -std=c++11` check
- `smoke_check` links its OpenSSL test programs with `-Wl,--no-as-needed`, because the default `--as-needed` dropped `libssl.so.3` from `ldd` (the test only calls a `libcrypto` function), which failed the check with `loads libssl.so.3 from ''`
- `stage3` prints the `kpkg:` messages and the last 80 lines of the kpkg output (not only `build.log`) for every failed package and copies them to the report, and the install loop passes `--overwrite` explicitly
- `stage3-smoke` installs only `system/openssl` and `system/zlib` by default (no `toolchain/cmake`, which `libs/json-c` pulls in) and has a new step that builds a C++11 program in the chroot and runs `ldd` on `openssl` and `libz`; the timeout is 20 minutes

### 🧱 Stage 3
#### Fixed
- `tools/stage3/build-inside.sh`: `system/openssl` is now installed in `bootstrap_base`, and the seed `libssl.so*` and `libcrypto.so*` in `/lib/x86_64-linux-gnu` and `/usr/lib/x86_64-linux-gnu` are replaced with links to `/usr/lib/libssl.so.3` and `/usr/lib/libcrypto.so.3`; `/usr/lib` and `/usr/lib64` get the top priority in `ld.so.conf` and `ldconfig` is rerun, so `toolchain/cmake` no longer fails with `version 'OPENSSL_3.2.0' not found`

#### Added
- `STAGE3_PACKAGE_LIST` for `tools/build-stage3.sh` and `tools/stage3/build-inside.sh`: a shortened package list for a quick check, by default `tools/stage3/kryonux-packages.list`
- `.github/workflows/stage3-smoke.yml`: a quick check of the stage 3 base in a minimal chroot (`bootstrap_base`, `system/openssl`, `system/zlib`, `libs/json-c`, `ldd` and `cc`/`c++` checks), run by hand and on changes in `tools/stage3/**` and `tools/build-stage3.sh`

## [v0.0.1] - 2026-11-25

### 🌐 Website
#### Added
- Handbook: a two mode switch at the top of the side menu, `Kryonux` (default) and `Linux`, in the Russian page and in `docs/handbook/en/`; the mode is kept in `localStorage` (`hbdoc`) and follows a `#` link to a chapter of the other mode, the contents and the Ctrl+K search follow the active mode (new `docs/handbook/modes.js`)
- Handbook, Kryonux mode: five chapters on how the distribution works inside (architecture and build chain, `kpkg` internals and paths, recipe format and layout, building the kernel, stage 3 and the iso, utilities and sysctl settings); the questions chapter is now chapter 15
- Handbook, Linux mode: a distribution independent knowledge base with five chapters (FHS, boot process and kernel, permissions and users, processes and the terminal, filesystems, disks and network)
- `sw.js` cache version bumped to 49

#### Changed
- README, `SECURITY.md`, the handbook and the site describe `kryonk` as Linux 6.18 LTS with a KSPP based configuration and integrity checks, without comparisons to other distributions, and say that binary ISO images are not published yet: the ISO is built from source with `tools/iso/` until stage 3 `v0.0.1` is stable
- Website: page backgrounds on the home page, 404, captcha gate and handbook are now a flat theme colour with no decor; Night and Nord got their own palettes and the Forest and Rain effects were retuned for the light themes; the handbook lost the boot mode switch and the manual install chapter (chapters renumbered), the demo terminal and `kpkg` help no longer use Portage-style output or flags, and the gap between the logo and the handbook label was restored without a divider
- Settings: the "Стекло" tab and all `backdrop-filter` blur effects were removed, remaining options are grouped into Вид / Цвета / Чтение / Эффекты / Оформление, the font choice was removed and Comfortaa Bold is the only site font; the logo divider, the handbook search input frame, the extra terminal lines on the home page and the doubled header progress line were fixed; turning the accent gradient off now fully resets it to the theme accent
- The interface was rebuilt on a flat, calm layer: `home.css` and `ui.css` were rewritten, and the stacked gradients, diagonal grid background, shine sweeps, diamond decorations, gradient headings and hard-coded light chips were removed from `style.css` and `theme.css`
- The home page lost the chips row, the duplicated "Проверка защиты" card and the "Дальше" link grid; the stats are one strip and the feature grid is three columns
- The scroll progress line is now a rounded bottom edge that follows the corners of the floating header, with a JS fallback for browsers without scroll timelines
- The terminal windows got their red, yellow and green dots back
- The settings panel has larger titles, clearer tabs and a plain close button; every setting is kept
- The forest theme no longer draws diagonal light beams and the summer theme no longer puts sunglasses on the logo letter K
- `sw.js` cache version bumped to 48

### 🧱 Live ISO
#### Added
- `kryonux-rescue` in the live ISO and the Limine entry "Kryonux Rescue / Recovery Mode": it finds the Kryonux partition, mounts the `@`, `@home` and `@snapshots` subvolumes and the EFI partition, and offers `kpkg rollback`, `kpkg doctor --fix`, a Limine repair and a chroot; the handbook (`ru` and `en`) and `README.md` describe the recovery steps

### 📦 kpkg
#### Fixed
- `tools/kpkg-stress-test.sh`: the temporary directory is made traversable (`chmod 755`), so the unprivileged `kpkg-build` user can reach the work tree; before, scenarios 1, 3, 4, 6 and 7 failed with `src_configure` exit 126 whenever the build user existed; a failing scenario now prints the last 12 lines of the `kpkg` output; every call passes `--allow-root-build` and the sandbox flag

#### Added
- `tools/kpkg-stress-test.sh`: eight destructive scenarios (killed install, low disk space, file conflict, damaged database metadata, failed build, failed removal, killed upgrade, writes outside the work directory) in a private mount namespace, run by `tools/test-kpkg.sh` as root; `doctor` and `list` are checked after each scenario
- `kpkg doctor [--fix]` also checks the package database, `txn.journal`, listed files against the disk, the kernel image, the Limine config and Btrfs snapshots; `--fix` recreates the database directories and finishes an interrupted transaction
- `kpkg self-rollback` restores `kpkg.bak` after `update` (`self-update` is an alias), checking that both binaries run
- `ROOT_INSTALL="1"` recipe field: `src_install` runs as `kpkg-build` unless it is set; the staged image is checked for owners, device nodes, world-writable files and setuid bits, and `install_root_fallback` is ignored
- Kernel and `limine` updates check for a non-empty kernel image and Limine config before and after the change and restore the previous version when the boot files are broken
- `Makefile` no longer disables `-Wformat-truncation`; `print_changes` limits the printed name widths
- Package database writes are atomic (temporary file, `fflush`, `fsync`, `rename`, directory `fsync`) and every error is handled; `db_remove` keeps the record and lists the paths that could not be removed unless `--force` is given; `db_verify_integrity()` runs after install, upgrade and removal
- File conflicts are checked before copying and need `--overwrite` (`--force` implies it); free space is checked on `/` and `/var/tmp` with `statvfs`
- Transaction journal `/var/lib/kpkg/txn.journal` (`staging`, `backup`, `applying`, `db_commit`) with a backup of the replaced files; an interrupted transaction is completed or rolled back at the next start, and a failed copy or `pkg_postinst` restores the old version during an upgrade
- `install` and `upgrade` print a table of installed and new versions, marking kernel and bootloader packages, before the confirmation
- The mount namespace helper is renamed to `isolate_rootfs` so the hardening audit no longer matches `system(`
- `strict_sandbox` option (default `yes`) and `--no-strict-sandbox` flag: `kpkg` aborts the build when the network, IPC, PID or mount namespace cannot be set up instead of building without isolation
- Mount namespace for `src_prepare`, `src_configure` and `src_compile`: the host filesystem is read-only except `/tmp` and the package work directory
- `pkg_preinst` and `pkg_postinst` run in a separate function with a cleared environment and a minimal `PATH`, every run is appended to `/var/log/kpkg/audit.log`, and a recipe without them never starts a root shell
- `tools/test-kpkg.sh` checks the strict refusal without `CAP_SYS_ADMIN`, `--no-strict-sandbox` and the audit log; `SECURITY.md` and `kpkg/CONFIG.md` describe the sandbox and the maintainer script model
- `kpkg` runs `src_prepare`, `src_configure` and `src_compile` as the unprivileged `kpkg-build` user (`build_user` in `kpkg.conf`); `src_install` and the copy into `/` stay with root; `--allow-root-build`, `KPKG_ALLOW_ROOT_BUILD=1` or `allow_root_build=yes` is the fallback for the stage 3 chroot, which creates the user when it can
- When `src_configure` fails, `kpkg` prints the last error lines of `config.log` so the real cause shows in the CI log

### 🧱 Stage 3
#### Fixed
- `tools/stage3/build-inside.sh` prints the last 50 lines of the failed package `build.log` into the stage 3 log next to the last 20 lines of the `kpkg` output, for the bootstrap packages and for the package list
- `kpkg` retries a failed source download up to 3 times with a short pause, follows at most 10 redirects, and on a SHA256 mismatch prints the expected and the actual hash and downloads the file once more before it gives up
- The chroot build no longer fails in `configure` with `unknown type name '__time64_t'` and `Cannot find a type to use in place of socklen_t`: the debootstrap seed keeps its Debian multiarch headers in `/usr/include/x86_64-linux-gnu`, and once `system/glibc` and `system/linux-headers` are installed by `kpkg` they shadowed the new headers; `build-inside.sh` now removes that directory as soon as both packages are installed and before every package after a `RESUME=1`, clears the include related variables, and `build-stage3.sh` refuses to run if the host mounts anything inside the chroot `/usr`
- `RESUME=1` now wipes the build directory of the package that failed and a stale `kpkg` lock and transaction marker before continuing
- The chroot build installs `system/linux-headers` and `system/glibc` first and removes the seed multiarch headers before any other package, so `toolchain/m4-1.4.19` no longer fails in `configure` with `unknown type name '__time64_t'`; a rerun with `RESUME=1` still wipes `/var/tmp/kpkg-build` first

#### Added
- The CI keeps `config.log` and `build.log` of failed package builds in the `s3log` artifact (`kpkg-build-logs.tgz`)

### 📦 kpkg
#### Added
- The recipe tree has its own public key, `/etc/kpkg/recipes.pub` (shipped as `kpkg/etc/kpkg/recipes.pub`); `kpkg sync` verifies the tree with it and `kpkg doctor` checks it. `kryonux.pub` stays the key of kpkg, stage 3, ISO and kernel releases
- `/etc/kpkg/config.kpkg`: optional settings (`JOBS`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `NICE`, `ASK`, `SNAPSHOTS`, `MIN_BATTERY`, `KEEP_WORKDIR`); it ships empty and an empty file changes nothing, see `kpkg/CONFIG.md`
- The install plan shows the package name, version, description, source URL and SHA256 prefix and asks `Download, verify and build these packages? [Y/n]` before anything is downloaded
- `kpkg check [tree]` lints every recipe in a tree and checks the layout, category and dependencies
- `kpkg sync --file tree.tar.gz` installs a recipe tree from a local archive that has a valid `.minisig`
- Recipes can ship extra files in a `files/` directory next to the `.kpkg`, available as `$FILESDIR`
- The lock file records the holder pid, an interrupted install (power loss, crash) is detected and reported on the next run and in `kpkg doctor`, signals are blocked while files are copied and the database is written, and changes are refused on a battery below `MIN_BATTERY`

#### Fixed
- Build failure in CI: `-Werror=format-truncation` in `extract_sources` (`build.c`) when the probed source directory path was copied into `srcdir`; the length is now checked and the path is copied with `memcpy`
- Stage 3 build: every package failed because the unpacked source directory was never entered (`scandir` counted `.` and `..`), so `make mrproper` ran without a Makefile in `linux-headers`
- `bsearch` was called with a null pointer when no package was installed (found by UBSan)
- `--force` overwrote edited `/etc` files; they are now always kept as `.kpkg-new`
- The `kpkg checksum` temporary file name was predictable; it now uses `mkstemp`

#### Changed
- A source without `SHA256` is never built, the checksum count must match the source count, `http://` sources and unknown header fields are lint errors, and a recipe cannot switch verification off
- `kpkg sync` requires a minisign signature and the public key, it no longer falls back to trusting HTTPS; the default tree URL is the signed `recipes-latest` release
- `kpkg update --unsigned`, `install.sh --insecure` and the unsigned branch download in `kpkg-setup.sh` were removed
- Build phases run with a clean environment and a fixed `PATH`; downloads allow https only

### 🧱 Stage 3
#### Fixed
- The seed `gcc` forced `_FORTIFY_SOURCE` and broke the `glibc` build in `syslog.c`; while the first stage 3 is seeded, `/etc/kpkg/config.kpkg` sets `-U_FORTIFY_SOURCE` and the layout step restores the empty file
- The layout step creates `/usr/share/kryonux` before installing the logo files

#### Added
- `tools/stage3/kryonux-extra.list`: optional packages installed when their recipe has a checksum
- The build is fed the signed recipe tree (`RECIPES_TARBALL`), downloaded from the `recipes-latest` release and verified with `recipes.pub`; stage 3 ships `recipes.pub`

#### Fixed
- The build stops after the same dependency fails twice instead of repeating a 20 minute failure for every package
- `kryonux-fix` piped an unsigned script from a branch into `bash` and called the removed `kpkg vdb`; it now runs `kpkg update`, `kpkg sync` and `kpkg doctor`

#### Changed
- Extra `sysctl`, `modprobe` and `sshd` hardening; `kernel.core_pattern` no longer writes dumps

### 🌐 Website
#### Fixed
- The 404 page has no logo, only the code and text, and uses a new icy cryo look; the entry check (`gate.js`) uses the same look and no logo
- The `Другие` menu opens directly under its button instead of the screen corner
- The `Мои значения` feature and its button were removed from the handbook
- Settings are regrouped: seasonal themes, animations, smooth transitions and extras moved to the new `эффекты` tab, rounding and density moved to `ещё`
- Cards, chips, the header and primary buttons follow the active theme and accent instead of fixed blue colours
- The scroll progress line follows the rounded corners of the floating header
- Handbook and header buttons are flat, without glow or white gradients; the divider next to the brand text was removed
- The 404 page logo did not load on `github.io` because the `base` host check compared ten characters against `github.io`; it now uses the right length
- The home terminal shared `id="tb"` with the theme toggle, so changing the colour theme painted the moon icon (a black circle) over the terminal; the terminal id is now `tmb`
- The scroll progress and rainbow line no longer stick out of the rounded corners of the floating header
- The `K` in the header logo sits on the text baseline and reads as the first letter of the name
- Handbook buttons (`UEFI`/`BIOS`, search, copy, quick cards) use theme colours instead of white glass gradients
- Bumped the service worker cache to `45` and the `ui.css`, `style.css` and `home.css` asset versions
- The 404 page and the entry check (`gate.js`) use the site's default blue crystal theme in a simpler layout, are always in English regardless of the saved language, and the Turnstile widget is rendered with `language: en`
- The 404 page is always English: no language switch, no translation scripts, `translate="no"`

### 🗂️ Repository
#### Fixed
- `test-firewall.sh` rejected the `kernel.core_pattern = |/bin/false` line of `sysctl-kryonux.conf` and failed the stage 3 workflow; the sysctl line check now allows it and multi-number values such as `kernel.printk`

#### Added
- `kpkg-recipes`: the release workflow uses a pinned `actions/checkout`, and the README shows only the number of recipes instead of the full list
- `tools/test-all.sh` runs the scripts, C code (including UBSan and ASan), kpkg, security, fastfetch, website, stage 3, ISO and kernel checks in one go

### 📦 kpkg (earlier in this release)
### 📦 kpkg
#### Added
- `kpkg lint` checks `.kpkg` files for missing fields and syntax errors
- `kpkg install ./name-version.kpkg` installs straight from a local recipe file; dependencies still come from the recipe tree and the package is recorded in the category `local`
- Short build function names in recipes: `prepare`, `configure`, `build`, `install`, `pre_install`, `post_install`, `pre_remove`, `post_remove`. The old `src_*` and `pkg_*` names still work
- `kpkg/RECIPES.md` documents the recipe format
- `kpkg checksum file.kpkg` downloads every source and writes the `SHA256` field
- Recipe versions may contain lowercase letters, such as `9.9p1`
- `SHA256` recipe field: every downloaded source is verified and `kpkg lint` requires it

#### Fixed
- Installing from a local `.kpkg` file crashed with a buffer overflow detected by the new tests; the path buffer is now `PATH_MAX`
- `kpkg lint` rejected valid recipes that rely on the default build steps

#### Changed
- The Gentoo style `Manifest` checks (BLAKE2B and SHA512) were replaced by the `SHA256` field
- Recipe header keys may contain digits, so `SHA256` is a valid key
- Version is `0.0.1`; live ISO 0.0.1 is built from stage 3 0.0.1, which is built by kpkg 0.0.1
- `kpkg/README.md` rewritten; kpkg is documented as independent of Gentoo and other package managers

### 🗜️ Stage 3
#### Changed
- Stage 3 is now minimal: the toolchain, core utilities, filesystem tools, `dhcpcd`, `curl`, `openssh`, `nftables`, `nano`, `fastfetch` and `kpkg`, plus the build tools `m4`, `autoconf`, `automake`, `libtool`, `bison`, `flex`, `pkgconf`, `gmp`, `mpfr` and `mpc`, and the base tools every system needs: `openrc`, `limine`, `kmod`, `eudev`, `ncurses`, `readline`, `less`, `file`, `iproute2`, `iputils` and `minisign`
- Version is `0.0.1`; this is the first stage 3, so it has no previous base release, and the ISO consumes the new `base-0.0.1`

#### Removed
- The Gentoo style extra package list, `SOURCES.txt` and its download loop, `neofetch`, the old logo assets, `make-logo.py`, `tools/pack-fetch.sh` and the `fetch-pack` workflow, and `man-db`, `man-pages`, `psmisc`, `wget`, `rsync`, `git`, `screen`, `autoconf`, `automake` and `libtool` from the package set

#### Added
- `fastfetch` with the Kryonux K logo: the configuration moved from `docs/config.jsonc` to `tools/stage3/fastfetch.jsonc` and is installed as `/etc/xdg/fastfetch/config.jsonc`

#### Fixed
- The `stage3` workflow failed with `404` while downloading `base-0.0.0/kryonux-stage3-amd64-0.0.0.tar.xz`: that release never existed. `build-stage3.sh` no longer defaults to a previous base. Without `BASE`, or `BASE_TAG` and `BASE_VERSION`, it bootstraps the first stage 3 from a minimal `noble` seed made by `debootstrap`, builds every package with `kpkg` and removes the seed `apt` and `dpkg` before packing; the seed uses the `main` and `universe` components because `texinfo` and `minisign` live in `universe`. The workflow has the new optional inputs `base_tag` and `base_version` for later builds inside an earlier Kryonux base
- `build-inside.sh` looked for `kryonux-users` and `kryonux-fix` without the `.sh` suffix, so they were never installed and the archive check failed
- `build-stage3.sh` defaulted to the base release `1.6`

### 📦 kpkg (confirmation, config protection and hold)
#### Added
- `kpkg install`, `remove` and `upgrade` now ask for confirmation like `apt` or `pacman`; pass `-y` (or set `KPKG_ASSUME_YES=1`) to skip it. Without a terminal and without `-y` they refuse to continue. `-p` still shows the plan without asking
- Colored plan and progress output on a terminal; plain text in logs and with `NO_COLOR`
- Config protection: a file in `/etc` that already exists and differs is kept, and the new version is saved next to it as `.kpkg-new`
- `kpkg hold`, `kpkg unhold`: held packages are not changed by `install` or `upgrade`; the list is `/etc/kpkg/hold`
- GNU sources are retried from `ftpmirror.gnu.org` and `mirrors.kernel.org` when `ftp.gnu.org` is unreachable
- Tests for the confirmation, `hold`, config protection and a real end to end install, upgrade, hold and removal of a package: 50 tests in total

### 🗜️ Stage 3 (fastfetch and installer tools)
#### Changed
- New `fastfetch` configuration with a blue K logo built from block characters. It is installed to `/etc/xdg/fastfetch/config.jsonc` and `fastfetch` is put on hold, so an upgrade cannot replace the configuration
- Added the tools the installer and ISO build use: `squashfs-tools`, `xorriso`, `cryptsetup` with `lvm2`, `popt`, `json-c`, `zstd`, `cpio` and `psmisc`. Every one has a recipe in `kpkg-recipes`
- `dracut`, `sbsigntools` and `tpm2-tools` still have no recipes, so the optional Secure Boot and TPM2 installer features cannot be built yet

### 🧪 Tests (workflow)
#### Fixed
- `tools/test-kpkg.sh` uses `KPKG_ALLOW_ROOT_BUILD=1` when the `kpkg-build` user does not exist, checks that a missing build user is refused with a clear message, that `--allow-root-build` and `KPKG_ALLOW_ROOT_BUILD=1` allow the build, and that the build phases run as `kpkg-build` when it exists; the tests workflow creates that user

#### Added
- `tests.yml` workflow: run it from the Actions tab with **Run workflow**. It builds `kpkg` and runs the kpkg tests, the ISO and stage 3 checks, the website checks and the shell script checks. Tick the option to also test the kernel patches on the latest 6.18 kernel

### 🧪 Tests
#### Added
- `tools/test-iso.sh` with 67 checks: the files `mkiso.sh` needs exist, scripts parse, versions match `kpkg` everywhere, artifact names agree, the kernel builds in the live system filesystems, the live init and installer have what they need, the stage 3 list covers the ISO tools, and no foreign names remain. It runs in CI
- kpkg tests grew from 13 to 31: recipe linting, installing from a local `.kpkg` file, `kpkg checksum` and SHA256 mismatch handling
- `tools/test-recipes.sh` in the recipes repository

#### Fixed
- CI failed to compile `kpkg/cmds.c` with `-Werror=format-truncation`; the local recipe path buffer is now `PATH_MAX` long

### 🧠 kryonk
#### Changed
- `kryonk` is now a fork of the Linux 6.18 LTS series built from kernel.org sources. Tarballs are verified with the kernel.org PGP signature; the latest 6.18.y release is resolved automatically and can be pinned with `tools/kernel/pin-kernel.sh`
- The fork is the patch series in `tools/kernel/patches/`: `0001-security-add-kryonk-guard.patch` adds `security/kryonk` with `/proc/kryonk` and restrictive defaults (`kptr_restrict=2`, `dmesg_restrict=1`, `panic_on_oops=1`, disabled with `kryonk.guard=0`). Scripted default edits remain in `kryonk-source.sh` and fail the build in strict mode when they do not apply
- Version is `0.0.1`; the target CPU level is passed as `-march` instead of relying on third-party patches

#### Added
- Patches `0002` and `0003`: the one-way `kernel.kryonk.lock` sysctl and the lock state in `/proc/kryonk`
- More hardening in `kryonk.config`: Landlock, no `kexec`, hibernation, `/proc/kcore`, `TIOCSTI` and `modify_ldt`, strict `/dev/mem` and zeroed call-used registers
- `tools/kernel/README.md` documents the patch series, build variables and signing

#### Fixed
- The kernel build now has a safe fallback. The extra hardening options moved to `kryonk-extra.config`. If the full build (all three patches and the extra options) fails, the script prints the real error and repeats the build with patch 0001 and `kryonk.config` only, the combination that built in CI run #1. Set `KRYONK_LEVEL=safe` to force it
- The CI run `kryonk #2` failed late in the build. Patch 0002 referenced `modules_disabled`, which the 6.18 kernel no longer exports, so the final link failed. The patch no longer touches it, and `ZERO_CALL_USED_REGS` was removed from `kryonk.config`. A failed parallel build is now repeated with one job so the real compiler error is printed
- The CI run `kryonk #1` built the kernel but failed with "Error while loading the secret key file". The workflow passes the key as a file path while `tools/sign.sh` treated the variable as the key text. `sign.sh` now accepts a file path or the key text, rejects anything that is not a minisign key, and signs keys without a password with `-W`

#### Removed
- The CachyOS patch series, key and tag, and the duplicated overlay directories `tools/overlay` and `tools/kernel/overlay`

### 💿 ISO
#### Changed
- Version is `0.0.1` and the default base is the stage 3 `base-0.0.1`

### 🌐 Website
#### Fixed
- The 404 page no longer depends on `i18n.js`: it has its own Russian and English text, picks the language from the saved setting, the `/en/` path or the browser, and the English title is capitalized
- The `Космос` season theme button stayed Russian in the English interface; it is now `Space`
- The pre-login check screen in `gate.js` was Russian only; it now follows the language
- The `Ctrl+K` palette showed the handbook chapter names and `Тема: сепия` in Russian in English mode
- The handbook search showed `глава` and `ничего не найдено` in Russian on the English handbook

#### Changed
- Every cloud was replaced with the Kryonux logo: the header brand mark on all pages, the pre-login check screen, the summer theme, the space theme background and the forum sticker
- The PWA icons (`icons/icon-192.png`, `icon-512.png`, `icon-maskable-512.png`) were still the old cloud and are now the Kryonux K
- The moon in the space theme was removed because it covered the header text
- The 404 page now follows the language: its title and text are translated for English users
- The summer theme flies redesigned fluffy clouds with a soft shadow, and the space theme drops meteorites and comets diagonally down the screen in separate lanes so they no longer overlap or fly sideways. The purple K over the header in the space theme is gone: the seasonal brand overlays no longer redraw the logo shape; the Kryonux logo no longer drifts across the themes. Logo icons stay in the header, the pre-login screen and the forum sticker
- The forum sticker `:s_cloud:` is now `:s_kryonux:`, the cloud emoji was removed from the emoji picker, and the "cloud" color preset is now "cryo"
- The header logo is a tight crop of the K and sits next to `ryonux` like a letter; `canonical` links were added to every page and `theme-color` to the 404 and offline pages
- Settings have five tabs: Theme, Colors, Glass, Reading and More. The More tab with all extra options (view and comfort, text, appearance, extras) is kept. Each core section has a short hint, and there is a "Reset all settings" button
- Brand text: `typo.js` capitalized the first letter of the header text, so `ryonux` rendered as `Ryonux`; the header brand is now excluded
- Stronger ice and diamond look: frosted gradient cards with a light sweep on hover, ice chips, a second diamond facet in the hero and a deep blue dark theme
- New ice and diamond look: icy blue light and dark palettes, a faint crystal lattice background, a diamond facet behind the home hero and gradient accent buttons
- In the header the Kryonux logo now replaces the letter K, so the brand reads as the logo followed by `ryonux`
- Theme stylesheet selectors use `.kryonux`, and the seasonal theme layer class is `zs-logo`
- Handbook, home page, hidden terminal and news show version `v0.0.1`; service worker cache version bumped to `42`

#### Added
- News and RSS entry for `v0.0.1`

### 📚 Repository
#### Fixed
- The `ci` run of `kpkg-recipes` failed with `No url found for submodule path 'cloudpkg/recipes'`: the old repository is gone, no `.gitmodules` or submodule remains in either repository
- The `recipes` workflow of `kpkg-recipes` failed with `kpkg is not available`: `test-kpkg.sh` runs `make clean` and deleted the freshly built `kpkg`. The workflow now builds `kpkg` after the kpkg tests
- `test-recipes.sh` in `kpkg-recipes` scanned the checked out `kryonux/` directory for old names and failed on `AGENTS.md` and `test-iso.sh`; it now skips that directory
- `AGENTS.md` no longer says that stage 3 is built inside `base-0.0.0`

#### Added
- `AGENTS.md` with project context for OpenCode and other agents

#### Changed
- Issue templates and the pull request template are in English with sentence case and punctuation
- `CLAUDE.md` rewritten: it imports `AGENTS.md` and keeps the Claude Code specific rules
- `README.md` shows version `v0.0.1` and describes the new stage 3 and kernel

## [v0.0.0] - 2026-11-21

### 🌐 Website
#### Added
- `icon.svg`, `favicon.ico`, `apple-touch-icon.png` and `og.png`, generated from `docs/logo.svg` and `docs/logo.png`; they were referenced by every page and the service worker but missing
- English translations for the footer license line and for all page titles
- `docs/README.md`

#### Changed
- `sitemap.xml` now lists every page for both `https://wh1laye.github.io/Kryonux/` and `https://kryonux.pages.dev/`; `robots.txt` points to both sitemaps
- Page titles follow one `Section: Kryonux` pattern; meta, Open Graph and JSON-LD descriptions share one tagline
- License shown on the site is GNU GPLv3 (stats block, footer, JSON-LD, English handbook); it previously said MIT
- Author shown on the site and in structured data is The Kryonux Project instead of a personal nickname
- Legacy `Cloud*` identifiers renamed: `KryonuxTheme`, `KryonuxSeason`, `KryonuxSecret`, `KryonuxWords`, `KryonuxTypo`, the `kryonuxlang` event, and the `#kryonux` and `.kryonux` selectors
- Service worker cache version bumped to `34`

#### Fixed
- `404.html` loaded its assets from the domain root, which breaks under the `/Kryonux/` project path; it now sets a base path per host
- `og:image` on the hardware and status pages pointed to a root-relative path instead of the absolute URL
- Removed stale i18n entries that mentioned stage 3 `1.6`, live ISO `1.0`, a manual kernel configuration flow and the old MIT and nickname footer strings

#### Removed
- Sandbox page, its navigation entries, its home page card, its command palette entry and its sitemap entry
- "Sandbox" wording in the hidden terminal demo, which now says "demo"

### 💿 ISO and 🗜️ Stage 3
#### Changed
- Leftover `kryounix` name replaced with `kryonux` in all tools, services, paths, environment variables and artifacts: `kryonux-install`, `kryonux-firewall`, `kryonux-audit`, `kryonux-secureboot`, `kryonux-tpm2`, `kryonux-uki`, `KRYONUX_*`, `/etc/kryonux`, `/mnt/kryonux`, `kryonux-live-amd64-0.0.0.iso`, `kryonux-stage3-amd64-0.0.0.tar.xz`
- Release verification key renamed from `kryounix.pub` to `kryonux.pub` (site, `kpkg/etc/kpkg/` and all workflows)
- LUKS mapper name is now `kryonuxcrypt` and the EFI boot partition label is `KRYONUXBOOT`

#### Fixed
- `tools/mkiso.sh` and the CI workflows looked for `kryounix-stage3-*` while `tools/build-stage3.sh` produced `kryonux-stage3-*`, so the ISO build could not find its base archive

### 🧠 kryonk
#### Changed
- `MODULE_AUTHOR` is now The Kryonux Project

### 📦 kpkg
#### Changed
- Documentation rewritten in English with the current command list

### 📚 Repository
#### Added
- English `README.md` with logo, ASCII art, component table and quick start
- `CHANGELOG.md`

#### Changed
- `tools/README.md` and `kpkg/README.md` translated to English; `tools/README.md` no longer claims the MIT license
- `CLAUDE.md` updated with the changelog rule and the current conventions
