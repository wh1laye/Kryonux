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

Recipe phases `src_prepare`, `src_configure` and `src_compile` run as an unprivileged system user, `kpkg-build` by default. `src_install`, `pkg_preinst` and `pkg_postinst` run as root. These settings live in `/etc/kpkg/kpkg.conf`, not in `config.kpkg`, because they are security settings.

| Key | Default | Meaning |
| :--- | :--- | :--- |
| `build_user` | `kpkg-build` | User for the unprivileged phases; `root` turns the drop off and prints a warning |
| `allow_root_build` | no | Build as root when the build user does not exist; meant for the stage 3 chroot only |

`kpkg --allow-root-build ...` and `KPKG_ALLOW_ROOT_BUILD=1` do the same as `allow_root_build=yes` for one run. Without the user and without one of these, `kpkg` refuses to build.
