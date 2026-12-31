🌐 [English](README.md) · [Русский](README.ru.md)

# 🛠️ Kryonux build tools

Scripts for building the base system (stage 3), the live ISO and the `kryonk` kernel, plus the test suites.

## 🗜️ Building stage 3

`build-stage3.sh` starts a chroot and runs `stage3/build-inside.sh`, which installs packages with `kpkg` from the list in `stage3/kryonux-packages.list`.

The first stage 3 has no previous base: without `BASE` (or `BASE_TAG` and `BASE_VERSION`) the script bootstraps a minimal seed with `debootstrap`, builds everything with `kpkg` and removes the seed `apt` and `dpkg` before packing. Later builds can run inside an earlier base: `BASE_TAG=base-0.0.5 BASE_VERSION=0.0.5 sudo -E bash tools/build-stage3.sh`.

## 💿 Building the live ISO

`mkiso.sh` unpacks the stage 3 archive and the `kryonk` kernel, then `iso/mkiso-inside.sh` assembles the `squashfs` image and the `Limine` boot setup.

## 🧠 Building the kernel

`kernel/build-kryonk.sh` builds `kryonk` from pinned upstream sources. `kernel/pin-kernel.sh` writes the pin and checksums to `kernel/kernel-pin.txt`; the file is not in the repository until you pin a release.

## 📊 Benchmarks and binary host

`benchmark.sh` measures the base set install time, a package build time, peak RAM and the live ISO boot time in QEMU, and prints a Markdown table; metrics it cannot measure on the host are printed as `n/a`. `binhost-sign.sh DIR` signs a `kpkg` binary package cache with `minisign` for use as `binhost`.

```sh
sudo bash tools/benchmark.sh --base --build toolchain/make --iso kryonux-live-amd64-0.0.4.iso --runs 3
```

## 🧪 Tests

The `test-*.sh` scripts cover `kpkg` (`test-kpkg.sh` also runs `kpkg-stress-test.sh`, eight destructive scenarios in a private mount namespace, as root), `.deb` and Arch package files (`test-foreign.sh`), the firewall, hardening, snapshots, forum policies and update signing. `test-site.js` checks the website.

```sh
node tools/test-site.js
```

## 📜 License

Copyright © 2026 The Kryonux Project. Licensed under GNU GPLv3. Package recipes live in [kpkg-recipes](https://github.com/wh1laye/kpkg-recipes).
