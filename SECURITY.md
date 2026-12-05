🌐 [English](SECURITY.md) · [Русский](SECURITY.ru.md)

# Security Policy

**The Kryonux Project** takes the security of the `kryonk` kernel, the `kpkg` package manager, and core system components seriously. We appreciate responsible disclosure of any vulnerabilities.

## 1. Supported Versions

Because Kryonux is under active development, security patches are only applied to the latest rolling release and the `main` branch:

| Version / Branch | Supported |
| :--- | :--- |
| `main` (Latest) | :white_check_mark: Yes |
| Latest tagged release (currently `v0.0.1`) | :white_check_mark: Yes |
| Older snapshots / tags | :x: No |

Versions follow `MAJOR.MINOR.PATCH`. Kryonux, the website, `kpkg`, `kryntal`, stage 3, the live ISO and `kryonk` share one version number in a release; `kryonk` is named `kryonk-VERSION`. While the major version is `0`, any release can change behaviour, and only the newest release gets fixes.

## 2. Reporting a Vulnerability

**Please do NOT report security vulnerabilities through public GitHub Issues, discussions, or pull requests.** Publicly disclosing an unpatched flaw in a kernel or package manager puts users at immediate risk.

Instead, please report vulnerabilities privately using one of the following methods:
1. **GitHub Private Vulnerability Reporting (Preferred):** Go to the **Security** tab of this repository and click **"Report a vulnerability"**.
2. **Email:** Send an encrypted or plain-text report to `wh1laye@gmail.com`.

### What to Include in Your Report
To help us triage and fix the issue quickly, please include:
* A clear description of the vulnerability and its potential impact (e.g., privilege escalation, arbitrary code execution, signature bypass in `kpkg`).
* Affected component (`kryonk`, `kpkg`, build scripts, or specific recipe) and commit hash.
* Step-by-step instructions or a Proof-of-Concept (PoC) to reproduce the issue.

## 3. Disclosure Process

* **Acknowledgment:** We will confirm receipt of your report within **48–72 hours**.
* **Investigation & Fix:** We will work to verify the vulnerability and prepare a patch for the `main` branch.
* **Public Disclosure:** Once a fix is released, we will publish a security advisory and credit you for the discovery (unless you prefer to remain anonymous).

## 4. Updating Between Releases

* Update packages with `doas kpkg sync` and `doas kpkg upgrade`; a btrfs snapshot is taken first and `doas kpkg rollback` returns to it
* Update `kpkg` itself with `doas kpkg update`; `doas kpkg self-rollback` restores the previous binary
* A new kernel arrives as the package `kryonk`; keep the old entry in the Limine menu until the new one boots
* A new live ISO is a fresh install medium: back up `/home` and reinstall, or upgrade packages in place
* Verify every downloaded artifact before use: `sha256sum -c FILE.sha256` and `minisign -V -p docs/kryonux.pub -m FILE`
* If a boot fails, use **Kryonux Rescue / Recovery Mode** from the live ISO (`kryonux-rescue`)

---
*Copyright © 2026 The Kryonux Project. Licensed under GNU GPLv3.*

## Security model notes

### Package build privileges

`kpkg` runs the `src_prepare`, `src_configure` and `src_compile` phases of a recipe as an unprivileged system user (`kpkg-build` by default, `build_user` in `/etc/kpkg/kpkg.conf`). The work directory `/var/tmp/kpkg-build/<category>-<name>-<version>` is handed to that user after the source archive has passed its SHA256 check and has been unpacked. `src_install`, `pkg_preinst` and `pkg_postinst` still run as root, because they create root-owned files in the staged image (`DESTDIR`) and run maintainer commands. The staged image is copied into `/` by `kpkg` itself, as root, after the conflict check.

This limits what a malicious or buggy source tree can do while it is configured and compiled. It is not a sandbox: code built in the unprivileged phases is executed as root during `src_install`, so recipes and sources must still be trusted. SHA256 and minisign verification stay mandatory.

If the build user does not exist, `kpkg` refuses to build. `--allow-root-build`, `KPKG_ALLOW_ROOT_BUILD=1` or `allow_root_build=yes` selects root builds and is meant only for the stage 3 chroot bootstrap. `tools/stage3/build-inside.sh` creates the user when it can and falls back to root builds only when it cannot.

### Build sandbox

With `network_sandbox=yes` (the default) the `src_prepare`, `src_configure` and `src_compile` phases run in new network, IPC, PID and mount namespaces: only an empty loopback, no access to host processes, and a read-only host filesystem with write access to `/tmp` and the package work directory only. `strict_sandbox=yes` (the default) makes `kpkg` abort the build when this cannot be set up instead of building without isolation. `strict_sandbox=no` or `--no-strict-sandbox` is for environments without `CAP_SYS_ADMIN` and prints a warning. See `kpkg/CONFIG.md`.

### Maintainer scripts

`pkg_preinst` and `pkg_postinst` are the only recipe code that runs as root outside `src_install`. They run in a separate function with a cleared environment and a minimal `PATH`, and each start and end is written to `/var/log/kpkg/audit.log`. A recipe without these functions never starts a root shell. Review them like any other root code before accepting a recipe.

### The kryonk kernel

`kryonk` is the Linux 6.18 LTS kernel with a hardened configuration based on the KSPP recommendations and a small patch series: integrity checks at boot reported through `/proc/kryonk` and the one-way `kernel.kryonk.lock` sysctl. It has not been independently audited. These measures reduce attack surface; they are not a guarantee, and the project does not claim that `kryonk` is more secure than the kernels of other distributions.
