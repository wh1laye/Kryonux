🌐 [English](TROUBLESHOOTING.md) · [Русский](TROUBLESHOOTING.ru.md)

# 🛠️ Troubleshooting build failures

Causes of CI and build failures and how each was fixed. Format: symptom (a line from the log), cause, fix. Add every new failure here.

## ISO (`iso.yml`, `tools/mkiso.sh`, `tools/iso/mkiso-inside.sh`)

| Symptom | Cause | Fix |
| --- | --- | --- |
| `Dependency "libsystemd" not found` in `gnome-session` | Upstream requires `systemd` | Replaced with a launcher that starts `gnome-shell` and the settings daemons |
| `Dependency "libecal-2.0" not found` | The calendar server needs `evolution-data-server` | Removed the calendar server in `prepare` |
| `Program 'cvt' not found` | `mutter` did not depend on `libxcvt` | Added `libs/libxcvt` |
| `Dependency "mm-glib" not found` | `gnome-control-center` did not depend on ModemManager | Added `network/modemmanager` |
| `ICU` not found in `plasma-workspace` | Missing dependency | Added `libs/icu` |
| `Program 'register-python-argcomplete' not found` | `mutter` installs bash completion by default | Set `-Dbash_completion=false` |
| `Dependency "ibus-1.0" not found` | There is no IBus recipe | Set `-Dibus=false` |
| `Program 'msgfmt' not found` in `nautilus` and `mutter` | Neither depended on `gettext` | Added `toolchain/gettext` |
| `CUPS 1.4 or newer not found` | `gnome-control-center` did not depend on CUPS | Added `admin/cups` |
| `blueprint-compiler` `***** COMPILER BUG *****` in `nautilus` | GTK 4 typelibs were missing, introspection was disabled | Enabled introspection in `graphene`, `gtk4`, `libadwaita` |
| `Git program not found, cannot download sysprof.wrap via git` | `mutter` enables the sysprof profiler by default | Set `-Dprofiler=false` |
| `Dependency "pwquality" not found` | There were no `cracklib` and `libpwquality` recipes | Added both |
| `Dependency "glib-2.0" not found` in `pipewire` | `pipewire` 1.6 needs GLib | Added `libs/glib` |
| `Program 'gtk-update-icon-cache' not found` | `gnome-online-accounts` did not depend on `gtk3` | Added `libs/gtk3` |
| `Program 'update-desktop-database' not found` | There was no `desktop-file-utils` recipe | Added `tools/desktop-file-utils` |
| `Unknown option: "systemd"` in `pipewire` | The option was renamed in 1.6 | Used `libsystemd` and the service options |
| `Program 'msgfmt' not found` in `glycin` | The recipe did not depend on `gettext` | Added `toolchain/gettext` |
| `Git program not found, cannot download goa.wrap via git` | GNOME Online Accounts had no recipe | Added `libs/gnome-online-accounts` |
| `Dependency "gnome-qr-gtk-4" not found` | `gnome-desktop` was built with `qr` disabled | Enabled `qr` and vendored `qrcodegen` |
| `Dependency "libwacom" not found` | `mutter` did not depend on `libwacom` | Added `libs/libwacom` |
| `klipper/urlgrabber.cpp: fatal error: netwm.h` | `plasma-workspace` 6.8 klipper needs X11 headers even with `WITH_X11=OFF` | Not fixed yet, needs the X11 library stack |
| `Dependency "gl" not found` | `mutter` enables desktop OpenGL, Mesa is built without X11 | Set `-Dopengl=false` |
| `Dependency "xfixes" not found` | `gnome-settings-daemon` enables Xwayland by default | Set `-Dxwayland=false` |
| `Program 'msgfmt' not found` | `gnome-control-center` did not depend on `gettext` | Added `toolchain/gettext` |
| `logout-greeter/CMakeLists.txt:13 (target_link_libraries)` target not found | `plasma-workspace` links `X11::X11` with X11 disabled | Removed the link line in `prepare` |
| `Dependency "xcomposite" not found` | `mutter` enables Xwayland by default | Set `-Dxwayland=false` |
| `fatal error: KX11Extras: No such file or directory` | `plasma-nm` includes an X11 only header unconditionally | Removed the X11 lines in `prepare` |
| `kcms/colors/CMakeLists.txt:86 (target_link_libraries)` target not found | `plasma-workspace` links `X11::X11` with X11 disabled | Removed the link line in `prepare` |
| `Subproject gvc is buildable: NO`, `Subproject tecla is buildable: NO` | Meson subprojects are not in the GitHub archives | Added them as extra sources |
| `Dependency "libeis-1.0" not found` | `mutter` did not depend on `libei` | Added `libs/libei` |
| `org.kde.kirigamiaddons.formcard-QMLModule` not found | `plasma-nm` did not depend on `kirigami-addons` | Added the dependency |
| `Could NOT find XCB (missing: UTIL IMAGE ICCCM)` | `xembed-sni-proxy` needs X11 libraries even with `WITH_X11=OFF` | Set `BUILD_xembed-sni-proxy=OFF` |
| `Dependency "libsystemd" not found` in `gnome-settings-daemon` | The elogind build flags were not written to the recipe | Added `BUILD_FLAGS` |
| `Could not find a package configuration file provided by "Union"` | `plasma-workspace` 6.8 needs Union, which had no recipe | Added `libs/union` without the CSS and SVG inputs |
| `Could NOT find KF6 (missing: NetworkManagerQt ModemManagerQt)` | `plasma-nm` lacked `networkmanager-qt`, and ModemManager had no recipes | Added `modemmanager`, `modemmanager-qt` and the dependencies |
| `Git program not found, cannot download gvdb.wrap via git` | Meson subprojects `gvdb` and `libgxdp` are not in the GitHub archives | Added them as extra sources of `mutter` and `nautilus` |
| `Dependency "gweather4" not found` | `gnome-settings-daemon` missed dependencies and `geoclue` had no recipe | Added `libs/geoclue`, the dependencies and elogind flags |
| `sha256sum: kryonk-…-krel.txt: No such file` and `error: kryonk sha256 mismatch` | `build-kryonk.sh` lists `-krel.txt` in `kryonk-*.sha256`, but `mkiso.sh` did not download it | `mkiso.sh` fetches `-krel.txt` together with the other kernel files |
| `error: no kernel config: kryonk-…-config` | `mkiso.sh` copied only `vmlinuz` and the modules into the chroot, `mkiso-inside.sh` also needs the config | `-config` and `-krel.txt` are copied into `/var/tmp/isosrc` |
| `kernel config has no CONFIG_SECURITY_APPARMOR_BOOTPARAM_VALUE` | the symbol is not in the kernel 6.x config; AppArmor is enabled by `apparmor=1 security=apparmor` on the command line anyway | the symbol is no longer required; `SECURITY_APPARMOR=y` and `CONFIG_LSM` are still checked |
| `kernel config has no CONFIG_PAGE_TABLE_ISOLATION` | the symbol was renamed to `MITIGATION_PAGE_TABLE_ISOLATION` in newer kernels | both names are accepted |
| `Failed to read file //proc/…, creating empty file`, `mksquashfs` is slow and reads about 1 GB | `mksquashfs /` also read `proc`, `sys`, `dev` and `run` | their contents are excluded (`'proc/*' 'sys/*' 'dev/*' 'run/*'`) |
| `error: no limine file: limine-bios-cd.bin` | `tools/iso/limine/` does not exist; the Limine files are installed in the base | the files are taken from `/usr/share/limine` when `tools/iso/limine/` is missing; the `limine` recipe was built without `--enable-bios-cd`, so `limine-bios-cd.bin` was missing from the base; the recipe is fixed, rebuild the stage 3 base (new `base-*` release) so that `/usr/share/limine` contains it |
| `mount: /mnt/sq: unknown filesystem type 'squashfs'` in the e2e boot | the kryonk kernel has no built-in `SQUASHFS`/`SQUASHFS_XZ`, or the squashfs was zstd-compressed without `SQUASHFS_ZSTD` | the image uses xz; the ISO build now fails early if the kernel config lacks `SQUASHFS`, `SQUASHFS_XZ`, `ISO9660_FS` or `BLK_DEV_LOOP` as `=y`; if it does, rebuild kryonk |
| `kernel config has no CONFIG_SQUASHFS=y` in the ISO build | `build-kryonk.sh` builds `x86_64_defconfig` plus `kryonk.config`, it does not use the required list from `kryonk-config.sh`, and `kryonk.config` had no squashfs options | `kryonk.config` enables `SQUASHFS`, `SQUASHFS_XZ`, `ISO9660_FS`, `OVERLAY_FS`, `BTRFS_FS`; `build-kryonk.sh` fails if they are not `=y`; run the `kryonk` workflow again and use the new release |
| `kryonux-smoke: ok` is not printed, qemu stops by timeout after `Starting local` | `kryonux-e2e run` exits silently without an `E2EPLAN` disk, and nothing printed the line that `iso.yml` waits for | the `kryonux-smoke` service prints `kryonux-smoke: ok` or `FAIL ...` and powers off when the kernel command line has `kryonux.smoke` |
| `kryonux-smoke: FAIL no installer` | `mkiso.sh` copies `kryonux-install` into the chroot, but `mkiso-inside.sh` never installed it into `/usr/sbin` | `rescue_install` installs `kryonux-install` into `/usr/sbin` |
| `в логе загрузки нет nftables` (no nftables in the boot log) | the base has `nft` but neither the `nftables` init script, the rules nor the runlevel link; the stage 3 build never installed them | `firewall_install` in `mkiso-inside.sh` installs `nftables.initd`, `nftables.conf`, `nftables.local` and enables the service; `mkiso.sh` copies the three files |
| `nft: /etc/nftables.conf:30:40-42: Error: Could not process rule: No such file or directory` on the `log prefix "nft-drop: "` rule, `nftables не принял правила` | the `log` expression needs a registered netfilter logger; the kryonk kernel had `NFT_LOG` but no `NF_LOG_SYSLOG`, so `nf_tables` answered ENOENT | `kryonk.config` enables `NF_LOG_SYSLOG`, `build-kryonk.sh` checks it after `olddefconfig`; run the `kryonk` workflow again and use the new release (the old `kryonk-0.0.1` kernel cannot load these rules) |
| `/lib/rc/sh/openrc-run.sh: 36: syslog-ng: not found` and `ERROR: syslog-ng failed to start` in the live ISO log | `admin/syslog-ng` is an optional extra package and was not installed, but the init script is enabled in the default runlevel | `syslog-ng.initd` now skips start and stop with a warning when `/usr/sbin/syslog-ng` is missing |
| `iso.yml`, `загрузка iso через загрузчик`: `bios: не дошла до openrc` or `uefi: не дошла до openrc` | the OVMF path was hard-coded and the modified test ISO was not committed explicitly; a silent `limine bios-install` failure also left the ISO without BIOS boot | the step finds OVMF like `test-iso-e2e.sh`, uses `-commit` and prints the boot log tail; `mkiso-inside.sh` fails when `limine bios-install` fails |
| `qemu: could not load PC BIOS '/usr/share/OVMF/OVMF_CODE_4M.fd'` in `iso.yml` or `test-iso-e2e.sh`, and `bios: не дошла до openrc` with an empty log | `OVMF_CODE_4M.fd` is a code-only image that cannot be passed to `-bios`; the test ISO was rebuilt with `xorriso -outdev`, which moves `limine-bios.sys` and breaks the BIOS boot sector patched by `limine bios-install` | UEFI uses `-drive if=pflash` with the matching `OVMF_VARS` copy; the test ISO is a copy of the ISO edited in place with `xorriso -dev` |
| `linux: KERNEL_PATH not specified`, `загрузка iso через загрузчик: failure` | the Limine entries had only `path` | the entries carry `kernel_path` too |
| `w: unbound variable` from `kryonux-uki build` or `kryonux-tpm2 enroll` | the EXIT trap read a local variable after the function returned (`set -u`) | the path is expanded when the trap is set |
| `syslog-ng: not found` again in an ISO built from an older stage 3 | the init script came from the base | `mkiso-inside.sh` installs the current `syslog-ng.initd` |
| `Failed to connect to mirrors.edge.kernel.org port 443`, `download failed` for `system/kmod-33` | the mirror is unreachable from the build host | use `cdn.kernel.org` in the `kmod` recipe in `kpkg-recipes`, then rerun with `RESUME=1` |
| `тест не пройден: fallback entry lost the cmdline` | the test read only 4 lines of the entry, which now has `kernel_path` | the test reads 5 lines and checks `kernel_path` |
| `error: no /usr/share/limine/BOOTIA32.EFI`, `install on ext4 failed` | the installer required a loader that the `limine` package does not build | the 32-bit loader is copied only when present |
| `SMARTCOLS_2.40' not found`, then `/dev/vda is not a whole disk` | `lsblk` loaded the older library of the base from `x86_64-linux-gnu` | `mkiso-inside.sh` points it to the library in `/usr/lib` |
| `stack smashing detected`, then `group 'wheel' already exists` during installation | `getent` of the image aborts | the installer reads `/etc/passwd` and `/etc/group` |
| `warning: getent does not work`, `stack smashing detected` | the new loader loaded the old `libc.so.6` from `x86_64-linux-gnu` | `mkiso-inside.sh` points it to `/usr/lib` |
| `libreadline.so.8: cannot open shared object file`, `Attempted to kill init` | the new loader does not search `x86_64-linux-gnu` without a cache | `mkiso-inside.sh` writes `ld.so.cache` into the initramfs and runs each program in it |
| `dependency ioning must be category/name` | `DEPEND` cut at 1024 bytes | Enlarge the kpkg buffers |
| `Could NOT find Qt6LinguistTools`, `Qt6Qml` | Missing recipe dependencies | Add `libs/qttools` and `libs/qtdeclarative` |
| `Could NOT find X11`, `Shiboken6` | Optional X11 and Python bindings enabled | Disable them in the KDE recipes |
| `No module named 'jinja2'` | Modules installed for a fixed Python version | Use the running interpreter site directory |
| `cannot stat ./../LICENSE` in `icu` | the source archive has no `LICENSE` | `prepare` creates it |
| `OpenGL::OpenGL` target not found, `could not find git for clone of glaze` | no libglvnd; no `glaze` recipe | link `OpenGL::GLES3`; added `glaze` |
| `libarchive`, `msgfmt`, `intltool`, `LibGcrypt` not found, `pango` subproject | missing or old dependencies | dependencies added and updated |
| `exit 139` in `ctypes` in `firefox`, `zen-browser` | likely `_ctypes` built against the host `libffi` | `toolchain/python` depends on `libs/libffi` |
| `Meson version is 1.5.2 but project requires >= 1.8.0` | old meson | meson 1.8.5 |
| `gdk/gdkx.h: No such file or directory` in `libcanberra` | gtk3 is built without X11 | patch guards the X11 code |
| `geocode-glib-1.0 not found`, `systemd required but not found`, `Unknown options: "gcr, introspection, libnma_gtk4"`, `icu4c ... name resolution`, `NL`/`Sensors` not found, `append_range` | outdated version, wrong options or missing dependencies | recipes updated, `icu` and `lm-sensors` added |
| `src_compile failed (exit 139)` in `firefox`, `zen-browser` | not found yet | `PYTHONFAULTHANDLER=1` added to get the trace |
| `REQUIRED packages have not been found`: `LibXslt`, `Xattr` | no recipes for the libraries | added `libs/libxslt` and `libs/attr` |
| `MOUNT_2_40 not found` in `glib-gir`, `Couldn’t recognize the image file format` in `gtk3` | host `libmount` was loaded; no MIME database | `-Dlibmount=disabled`; `update-mime-database` in `shared-mime-info` |
| `conflicting declaration ... GEmblemClass` | glibmm 2.66 against newer GLib | Patch two generated headers |
| `Program 'cargo-cbuild' not found` | No `cargo-c` recipe, crates not vendored | Add `toolchain/cargo-c`, vendor the crates |
| `Dependency "libsoup-2.4"/"gusb"/"gudev-1.0"/"libgcrypt" not found` | Missing recipes or dependencies | Add them and set meson options |
| `cannot overwrite non-directory ... dtd/4.5/ent` | Path already owned by the host system | Install to `xml-dtd-4.5` |
| `local: can only be used in a function` | Phase body does not run as a function | Remove `local` |
| `undefined reference to gpgrt_logv_domain` | Older host `libgpg-error` linked first | Add `-L/usr/lib` |
| `Couldn't recognize the image file format` | PNG loader not registered | Build the PNG loader into `gdk-pixbuf` |
| `No module named 'distutils'` | No `distutils` shim in `setuptools` | Install `distutils-precedence.pth` |
| `qlitehtml not found`, `duktape.h not found`, `missing modules: gi` | Missing submodule or recipes | Disable Assistant, add `duktape` and `pygobject` |
| `version 'MOUNT_2_40' not found`, `gpgrt_logv_domain`, gtk3 PNG errors | Older multiarch host libraries loaded before `/usr/lib` | Set `LD_LIBRARY_PATH=/usr/lib` in kpkg builds |
| `Program 'cargo' not found`, `No module named 'jinja2'` in binpkgs | build dependencies were skipped for a binary package that was then built from source | `kpkg` downloads the binary package while planning |
| `broken regex` in `index.katesyntax` | PCRE2 10.42 lacks variable lookbehind | Update to PCRE2 10.45 |
| `Dependency "libnm"` needs `>= 1.52.0` in `gnome-control-center` | `networkmanager` was 1.46 | Updated it to 1.54.3 |
| `Dependency "libpulse" not found` and `Couldn't find include 'PolkitAgent-1.0.gir'` in `gnome-shell` | Missing dependency, introspection was disabled in `polkit` and `networkmanager` | Added `libs/pulseaudio`, enabled introspection |
| `fatal error: KWindowInfo`, `fixx11h.h` or `Target "X11::xkbfile" was not found` in Plasma | `kwindowsystem` is built without X11 | Removed the X11 code, `kfontinst`, `kaccess` and `tastenbrett` in `prepare` |
| `download failed: https://kerberos.org/...` for `krb5` | kerberos.org is unreachable from CI | Fetch the GitHub tag and run `autoreconf` |
| `Unknown option: "man"` in `networkmanager` | Version 1.54 has no such option | Removed it |
| `Dependency "iso-codes" not found` in `libnma` | Missing dependency | Added `libs/iso-codes` |

## Recipes (`kpkg-recipes`)

| Symptom | Cause | Fix |
| --- | --- | --- |
| `cp: cannot overwrite non-directory '/./var/run'` | `cups` staged `/var/run` | Remove it in `install` |
| `implicit declaration of function 'getipnodebyname'` | `ruby` `--enable-wide-getaddrinfo` | Flag removed |
| `ERROR: Unknown options` | `networkmanager`, `pango` pass missing meson options | Options removed |
| `'FF_PROFILE_UNKNOWN' undeclared` | FFmpeg 8 removed `FF_PROFILE_*` | `mpv` uses `AV_PROFILE_*` |
| `Dependency "gl" not found` | Mesa is built without GLX | `xwayland` `-Dglx=false` |
| `Program 'msgfmt' not found` | No gettext in the tree | Add `toolchain/gettext` |
| `gtk-update-icon-cache' not found` | `adwaita-icon-theme` lacked `gtk3` | Add the dependency |
| `clang` or `cbindgen`: `*** stack smashing detected ***` | the loader and libc come from different glibc builds: the `RUNPATH` picks `/usr/lib/libc.so.6`, the loader stays from the seed | `tools/stage3/seed-glibc.sh` points the seed glibc to `/usr/lib` |
| `python3 is missing modules: setuptools`, `glib-mkenums not found`, `Dependency "gio-2.0" not found`, `Qt6Config.cmake` | recipes lacked dependencies | dependencies added, new `python-setuptools` and `glib-gir` |
| `Program 'dot' not found`, `docbook.sourceforge.net` load error | documentation is built without its tools | documentation is disabled |
| `implicit declaration of function 'getipnodebyaddr'` | `ruby` used its bundled `getaddrinfo` | `--enable-wide-getaddrinfo` |
| `SHA256 is missing` in `test-recipes.sh` on a Pull Request | new recipes get their checksums later from the `fill-checksums` workflow | a missing `SHA256` is allowed in PR checks; `release.yml` sets `REQUIRE_SHA256=1` and still fails on it |
| `check-sources.sh` or `release` fails with `SHA256 is missing` | checksums were not filled | run `fill-checksums`, wait for its commit, then re-run `release` |
| `fill-checksums`: `download failed … 404` | a wrong source URL; `gtk3` needs `sources/gtk+/3.24/gtk+-3.24.41.tar.xz`, `xorgproto` lives in `individual/proto/` | the URLs in the recipes are corrected |
| `curl: (28) Connection timed out` in `check-sources.sh` | a temporary network failure of one source | re-run the job; the script retries and only warns |
| `syslog-ng: not found` and `ERROR: syslog-ng failed to start` on the live ISO boot | the optional `admin/syslog-ng` package is not installed, but `checkconfig` still ran `syslog-ng` | `syslog-ng.initd`: `start`, `stop`, `checkconfig` and `reload` return early when `/usr/sbin/syslog-ng` is missing |
| `загрузка iso через загрузчик` fails in `iso.yml` while the direct kernel smoke passes | the UEFI test ISO was edited in place (`xorriso -dev`), which drops the EFI boot image; OVMF was also passed with `-bios` | the UEFI test ISO is built with `-indev/-outdev ... -boot_image any replay`, with `kernel_path` and a 1 second timeout; OVMF is passed as a pflash drive |

## Recipes (`release.yml`)

| Symptom | Cause | Fix |
| --- | --- | --- |
| `SHA256 mismatch for https://gitlab.freedesktop.org/…/shared-mime-info-2.4.tar.bz2` | the archive generated by GitLab changed | `SHA256` of the recipe updated to the value from the run log |
| `FcConfigSetDefaultSubstitute` implicit declaration in `pango` | `pango` 1.58 needs fontconfig 2.17, the tree has 2.15 | Call `FcDefaultSubstitute` in `prepare` |
| `Meson version is 1.5.2 but project requires >= 1.8.0` | the stage3 keeps the old `meson` because the dependency name is satisfied | `bin-build.sh` reinstalls `toolchain/meson` first |
| `exit 139` in `firefox` and `zen-browser` while importing `ctypes` | a stale `_ctypes` of the seed system stays in the stage3 `python` | `bin-build.sh` reinstalls `toolchain/python` first |
| `SQLite has no builtin FTS5` | `sqlite` was built without FTS5 | `BUILD_FLAGS="--enable-fts5"` |
| `libstemmer.h: No such file`, `xau`, `dconf`, `xcursor`, `libeis-1.0`, `sassc`, `libsecret-1`, `hyprwire` not found | missing recipes or dependencies | Add the recipes and the `DEPEND` entries |
| `graphene-gobject-1.0 found: NO` | `graphene` was built without `glib` | Add `libs/glib` to its `DEPEND` |
| `append_range`, `insert_range`, `starts_with`, `subview`, `value_or`, `SPixelBuffer is ambiguous` in the Hyprland stack | the sources need a newer C++ library than GCC 14 | Patch the calls in `prepare` |
| `libpipewire-0.3>=1.1.82` not found | the base has PipeWire 1.0.5 | Relax the version in `prepare` |
| `cannot find -lOpenGL` in `hyprpaper` | there is no `libOpenGL` without libglvnd | Drop `OpenGL` from the link list |
| `kryonux-install` stops at `removing live traces and creating users`, `chpasswd` uses 100% CPU | shadow 4.16.0 computes huge rounds from `SHA_CRYPT_MIN_ROUNDS` and `SHA_CRYPT_MAX_ROUNDS` | Remove both keys from `login.defs`, the installer sets rounds with `chpasswd -s` |
| Only `lo` exists in the live ISO, no network | no udev service in any runlevel, network card modules were never loaded | Add the `udev` OpenRC service to `sysinit` |
| `firefox` and `zen-browser` binary builds stop with `This platform lacks a functioning sem_open implementation` | `python` was configured without POSIX semaphores in the build chroot | Force `ac_cv_posix_semaphores_enabled=yes` in the `python` recipe |
| `gcr`, `gnome-desktop`, `baloo`, `libplasma` binary builds stop at configure with a missing dependency | recipes did not list or did not have `p11-kit`, `iso-codes`, `lmdb` and KDE libraries | Add the recipes and the `DEPEND` entries |
| `mesa` stops with `Python (3.x) mako module >= 0.8.0 required` | Python 3.12 has no `distutils` and `python-packaging` was not a dependency | Add `python-packaging` to `mesa`, build its drivers against `llvm18` |
| `p11-kit` stops with `Subproject exists but has no meson.build file` | the GitHub tag archive lacks the submodules | Use the release tarball |
| `vala` stops with `Unable to retrieve girdir`, `brightnessctl` with `systemd/sd-bus.h: No such file or directory` | missing `gobject-introspection`; `ENABLE_SYSTEMD=0` still enables systemd | Add the dependency and drop the variable |
| `mesa` stops with `unexpected EOF while looking for matching`, `libgee` with `-Wincompatible-pointer-types` | broken quoting in the recipe; GCC 14 makes the warning an error | Quote with double quotes; add `-Wno-incompatible-pointer-types` |
| `mesa` stops with `Dependency "libdrm_amdgpu" not found` | `libdrm` was built with every GPU backend disabled | Enable `radeon`, `amdgpu` and `nouveau` in the `libdrm` recipe |
| `firefox` and `zen-browser` stop with `OSError: [Errno 30] Read-only file system` in `SemLock` | the kpkg build sandbox remounted `/dev/shm` read-only | Mount a private `tmpfs` on `/dev/shm` in the sandbox |
| `granite`, `gcr`, `gnome-desktop`, `libadwaita`, `kscreenlocker`, `zen-browser` binary builds fail at configure or compile | unknown meson option, docs and QR enabled by default, missing `sassc`, X11 headers, missing include | Fix the flags and dependencies, patch the sources in `prepare` |
| `libadwaita`, `libnma`, `gnome-desktop`, `kscreenlocker` fail to build | GObject introspection is disabled in GTK, missing `itstool` and mobile broadband data, X11 header `netwm.h` | Disable those features in the recipes and drop the include |
| `swaync`, `gnome-desktop`, `gjs`, `kwin`, `plasma-*`, `network-manager-applet`, `gnome-bluetooth` do not build | GTK built without introspection, missing `mozjs`, Vulkan, gettext, `gsound`, `libwacom`, Qt Location | Enable introspection, add the recipes and `DEPEND` entries |
| `gdk/gdkx.h: No such file or directory`, `Couldn't find include 'GObject-2.0.gir'`, `No module named pip`, `unsafe distfile name` | `gtk3` built without X11, missing `glib-gir`, Python without pip, `~` in source file names | Enable X11 in `gtk3` and GLX in `mesa`, add `glib-gir` and `python-pip`, rename the distfiles |
| `foreign.c: error: '%s' directive output may be truncated` | `-Werror=format-truncation` rejects an unchecked `snprintf` into a smaller buffer | Limit the string with a precision or check the return value of `snprintf` |
| `tools/test-foreign.sh` segfaults on a deeply nested package, and long names are cut silently | `kpkg/foreign.c` recursed without a limit and truncated header fields | Refuse trees deeper than 96 directories and overlong names, versions and architectures |
| `src_install produced no files` for `linux-firmware` and `edk2-ovmf` | The Ubuntu archives were empty meta packages | Use the kernel.org firmware tarball and `ovmf-generic` |
| Recipe builds fail in `binpkgs` with missing tools such as `xmlto`, `groff`, `cargo` or `cython` | Undeclared build tools, and Python packages installed without metadata | Fix the recipes in `kpkg-recipes`, install Python packages with `pip` |
| `KeyError: 'posix_local'` while `pip` builds a Python package | `setuptools` loaded the Debian `_distutils_system_mod` of the seed Python | Install `setuptools` from its wheel and drop that import |
| `Run-time dependency cairomm-1.16 found: NO` while building `pangomm-2.48` | `kpkg` cut `-1.16` from the dependency name as a version | Strip a version only from atoms with a version operator |
| `Dependency "xapp" not found`, `cairo-fc` not found, `pixman-1` too old, `field_trial.h: No such file` in `binpkgs` | Missing recipes or `DEPEND` entries, an old `pixman` and a `tg-owt` newer than AyuGram expects | Fix the recipes in `kpkg-recipes` |
| `binpkgs`: `autoconf.rst` has no rule in `gsl`, `absl::Nullable has not been declared` in `webrtc-audio-processing-2`, `cannot find -lfftw3f` in `zita-convolver` | The Debian tarball lacks docs, new Abseil dropped the nullability templates, `fftw` built only a static double library | Skip `doc`, strip the templates and add `<cstdint>`, build shared double and float `fftw` |
| `binpkgs`: `Symbols NERD font`, `XML/Parser.pm`, `sqlite3.c`, `gtk+-2.0`, `libsasl2`, `help2man`, `Qt6NetworkAuth`, `libseat`, `systemd required` | Missing `DEPEND` entries, stripped bundled sources and defaults that need absent libraries | Add the dependencies and `cmark`, use the system libraries in `qt5-base`, disable the features |
| `binpkgs`: `crc32c_config.h.in does not exist` in `tg-owt` | GitHub archives do not contain submodules | Add the `crc32c` and `libyuv` sources and drop the MSA files from the list |
| `release`: `tg-owt: 2 sources but 1 checksums` | `vendor-sources.sh` replaced both checksums with the vendored one | Remove `tg-owt` from `vendor.list` |
| `binpkgs`: `uintptr_t does not name a type`, `simde/x86/avx2.h` missing, `untracked/` files missing in `gtkmm`, `sqlite3_column_table_name16`, `HAVE_VALGRIND was never defined` | Missing include, header library and column metadata, maintainer mode off, conditional defined only with tests | Include `stdint.h`, add `simde`, enable maintainer mode and metadata, define the conditional |
| `binpkgs`: `Java_JAVADOC_EXECUTABLE` in `prismlauncher`, `meson: unrecognized arguments` in `qemu`, `git` not found in `gamescope` | `JAVA_HOME` unset, `qemu` needs its own `configure`, missing build tool | Set `JAVA_HOME`, call `./configure`, add `tools/git` |
