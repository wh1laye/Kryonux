🌐 [English](CONFIG.md) · [Русский](CONFIG.ru.md)

# kpkg user settings

`/etc/kpkg/config.kpkg` holds optional settings. The file ships empty: an empty file means defaults, nothing is changed. It must be owned by root and not writable by others.

Format: one `KEY=value` per line, `#` starts a comment, values may be quoted.

| Key | Default | Meaning |
| :--- | :--- | :--- |
| `JOBS` | all cores | Parallel build jobs, 0 to 256 |
| `CFLAGS`, `CXXFLAGS`, `LDFLAGS` | unset | Passed to builds; only letters, digits and `- _ = + . , / : %` are allowed, `-wrapper`, `-fplugin`, `-specs` and `-B` are refused |
| `NICE` | 0 | Build priority, 0 to 19 |
| `ASK` | yes | Ask before installing; checksums and signatures are always verified |
| `SNAPSHOTS` | 5 | btrfs snapshots kept by `kpkg upgrade` |
| `MIN_BATTERY` | 10 | Refuse to change the system on a battery below this percent, 0 disables |
| `KEEP_WORKDIR` | no | Keep build directories |

Unknown keys and bad values are reported and ignored. Verification of SHA256 and minisign cannot be switched off.

## Build user

Recipe phases `prepare`, `configure` and `build` (older names `src_prepare`, `src_configure` and `src_compile`) run as an unprivileged system user, `kpkg-build` by default. `install` (`src_install`) also runs as that user, with `fakeroot` when it is installed, and `kpkg` then gives the staged image to `root:root` before the copy into `/`. Only `pkg_preinst`, `pkg_postinst` and the copy into `/` run as root. These settings live in `/etc/kpkg/kpkg.conf`, not in `config.kpkg`, because they are security settings.

| Key | Default | Meaning |
| :--- | :--- | :--- |
| `build_user` | `kpkg-build` | User for the unprivileged phases; `root` turns the drop off and prints a warning |
| `allow_root_build` | no | Build as root when the build user does not exist; meant for the stage 3 chroot only; `yes` in this file is ignored, see below |
| `network_sandbox` | yes | Run prepare, configure and compile in new network, IPC, PID and mount namespaces: no network except an empty loopback, and the host filesystem is read-only except `/tmp` and the work directory `/var/tmp/kpkg-build/<category>-<name>-<version>`. Needs root and `CAP_SYS_ADMIN` |
| `strict_sandbox` | yes | With `network_sandbox=yes`, abort the build when a namespace or mount cannot be set up (not root, no `CAP_SYS_ADMIN`, a restricted container, a chroot that is not a mount point). `no` prints a warning and builds with weaker isolation; use it only where the sandbox cannot exist, such as CI without `CAP_SYS_ADMIN` or the stage 3 chroot |
| `install_root_fallback` | yes | Ignored since this release: `src_install` runs as root only when the recipe sets `ROOT_INSTALL="1"` |

`kpkg --allow-root-build ...` and `KPKG_ALLOW_ROOT_BUILD=1` allow root builds for one run. Without the user and without one of these, `kpkg` refuses to build.

The keys `allow_root_build=yes`, `strict_sandbox=no` and `network_sandbox=no` in the configuration files are ignored with a warning: weaker isolation needs the explicit command line flag (`--allow-root-build`, `--no-strict-sandbox`, `--no-network-sandbox`) or `KPKG_ALLOW_ROOT_BUILD=1`.

`kpkg --no-network-sandbox ...` turns the namespaces off for one run. `kpkg --no-strict-sandbox ...` is `strict_sandbox=no` for one run. Files owned by anyone other than root in a staged image are reset to `root:root` after an unprivileged `src_install`; a recipe that must install files with another owner must set `ROOT_INSTALL="1"`.

## Files and paths

| File | Purpose |
| :--- | :--- |
| `/etc/kpkg/kpkg.conf` | `repo`, `recipes_url`, `distdir`, `workdir`, `jobs`, `snapshots`, `keep_workdir`, `allow_host` and the security keys above |
| `/etc/kpkg/config.kpkg` | user settings, empty by default |
| `/etc/kpkg/package.kpkg` | options of one package |
| `/etc/kpkg/repos.conf` | extra recipe trees (overlays) |
| `/var/db/repos/kpkg-recipes` | the main recipe tree, checked with minisign |
| `/var/cache/kpkg/distfiles` | source cache |
| `/var/cache/kpkg/binpkgs` | binary package cache |

## Overlays

`/etc/kpkg/repos.conf`: one tree per line, `name = /absolute/path [priority]`. The priority is 1 to 1000 (default 10), a higher number wins, the main tree is 0. A package is taken from the first tree by priority that has `category/name`. Relative and missing paths, unsafe directories and duplicates are skipped. An empty file changes nothing. `kpkg repos` lists the trees.

## Distfiles cache

Sources are stored in `distdir`. A cached file is verified against the recipe `SHA256` before every use; a corrupt file is removed and downloaded again. Verification cannot be turned off.

## Rollback

- `kpkg upgrade` takes a btrfs snapshot first (`SNAPSHOTS` of them are kept, `--no-snapshot` skips it); `kpkg snapshot [label]`, `kpkg snapshots`, `kpkg snapshot-rm NAME` and `kpkg rollback [-y] [NAME]` manage them. On other filesystems snapshots are unavailable
- an interrupted install or upgrade is finished or rolled back from the journal at the start of the next changing command
- `kpkg self-rollback` restores the previous `kpkg` binary after a bad `kpkg update`
- `kpkg doctor --fix` checks the environment, database, journal, files, kernel, Limine and snapshots
- from the live ISO, `kryonux-rescue` offers rollback, doctor, bootloader repair and a chroot

## Maintainer scripts

`pkg_preinst` and `pkg_postinst` run as root, because they change the system. They run in their own function with a cleared environment, `PATH=/usr/sbin:/usr/bin:/sbin:/bin`, only `DESTDIR`, `D`, `FILESDIR`, `PACKAGE`, `PN`, `VERSION`, `PV`, `HOME=/root` and `LC_ALL=C`, and the unpacked source tree as the working directory. Every start and end is appended with a UTC time stamp, the package, the phase, the uid and the exit code to `/var/log/kpkg/audit.log` (mode 0600). A recipe without these functions never starts a root shell. `pkg_prerm` and `pkg_postrm` are not part of this model.

## Transactions and safety checks

- File conflicts: before anything is copied into `/`, every file of the staged image is checked. A file that exists and belongs to another package, or to no package, stops the install; `--overwrite` allows replacing it. `--force` still implies `--overwrite` so existing scripts keep working.
- Free space: `kpkg` checks `/` and `/var/tmp` with `statvfs` before building and the staged image size (twice for an upgrade, because of the backup) before copying.
- Journal: `/var/lib/kpkg/txn.journal` records the states `staging`, `backup`, `applying` and `db_commit`. The files that will be replaced, and the files of the old version, are saved to `/var/lib/kpkg/backup/<category>-<name>-<version>/` first. A failed copy, or a failed `pkg_postinst` during an upgrade, restores them and removes the files that did not exist before. At the start of every command that changes the system, `kpkg` finishes or rolls back an interrupted transaction from this journal.
- Database: every file is written to a temporary file, flushed, `fsync`ed, renamed and the directory is `fsync`ed. A package whose files cannot be removed keeps its database record until `--force` is given, and the paths that failed are listed. `db_verify_integrity()` runs after install, upgrade and removal.
- Before the confirmation, install and upgrade print a table with the installed and new version of each package and mark kernel and bootloader packages.


## Per-package options and binary packages

`/etc/kpkg/package.kpkg` (root-owned, not writable by others) sets options for one package: `category/name KEY=value ...` or `name KEY=value`, keys `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `BUILD_FLAGS`, `JOBS`, `BINPKG=no`; values may be quoted. They replace the global value for that package only; unknown keys and bad values are reported and ignored.

`kpkg.conf` keys `binpkgdir` (default `/var/cache/kpkg/binpkgs`) and `binpkgs` (`yes` or `no`, default `no`). `kpkg install --binpkg` turns the cache on for one run, `--no-binpkg` off. A cached package is used only when the recipe directory, flags and version are unchanged and its SHA256 matches; recipes with `pkg_preinst` or `pkg_postinst` are always built. `kpkg binpkgs list|verify|clean` inspects the cache.

`kpkg install name-bin` or `--bin` installs signed `.kpkbin` packages from `binrepo` (signed metadata from `binrepo`, default the `master` branch of `kpkg-recipes`; files from `binfiles`, default its `binpkgs` release; verified with `binhost_key` and SHA256); `--bin-only` never compiles. Plain `kpkg install name` compiles from source. `--rebuild` builds the named packages again even when they are installed.

`kpkg.conf` keys `binhost` (an `https://` URL, empty by default) and `binhost_key` (minisign public key, default `/etc/kpkg/binhost.pub`) add a remote binary package server. When the local cache has no matching package, `kpkg` downloads `<name>.tar.gz`, `<name>.tar.gz.meta` and their `.minisig` signatures from `binhost`, and installs the package only if both signatures verify with `binhost_key`, the metadata says `arch=x86_64` on an `x86_64` host, the cache key (recipe, version, flags) matches and the SHA256 matches. If the package is missing, signed with another key, built for another architecture or flags, or `minisign` or the key is absent, `kpkg` builds from source. Publish a cache directory with `bash tools/binhost-sign.sh DIR`.
