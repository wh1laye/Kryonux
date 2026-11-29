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

Recipe phases `src_prepare`, `src_configure` and `src_compile` run as an unprivileged system user, `kpkg-build` by default. `src_install` also runs as that user, with `fakeroot` when it is installed, and `kpkg` then gives the staged image to `root:root` before the copy into `/`. Only `pkg_preinst`, `pkg_postinst` and the copy into `/` run as root. These settings live in `/etc/kpkg/kpkg.conf`, not in `config.kpkg`, because they are security settings.

| Key | Default | Meaning |
| :--- | :--- | :--- |
| `build_user` | `kpkg-build` | User for the unprivileged phases; `root` turns the drop off and prints a warning |
| `allow_root_build` | no | Build as root when the build user does not exist; meant for the stage 3 chroot only |
| `network_sandbox` | yes | Run prepare, configure and compile in new network, IPC and PID namespaces: no network except an empty loopback. Needs root; where namespaces are unavailable (a restricted container) `kpkg` prints a warning and continues with the privilege drop only |
| `install_root_fallback` | yes | If `src_install` fails as the build user (for example a recipe that needs `mknod` or `chown` to another owner without `fakeroot`), retry it once as root and print a warning; `no` makes such a build fail |

`kpkg --allow-root-build ...` and `KPKG_ALLOW_ROOT_BUILD=1` do the same as `allow_root_build=yes` for one run. Without the user and without one of these, `kpkg` refuses to build.

`kpkg --no-network-sandbox ...` turns the namespaces off for one run. Files owned by anyone other than root in a staged image are reset to `root:root` after an unprivileged `src_install`; a recipe that must install files with another owner needs the root fallback.
