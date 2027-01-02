🌐 [English](README.md) · [Русский](README.ru.md)

# 📦 kpkg 0.0.1

The standalone package manager of Kryonux. Written in C, it builds packages from source using its own `.kpkg` recipes. It is not related to Gentoo or any other package manager and does not wrap one.

## ✨ Features

- 🍳 Own recipe format: plain `.kpkg` files, see [RECIPES.md](RECIPES.md)
- 🔐 Sources are checked against the `SHA256` field of the recipe
- 📥 Install from the recipe tree or straight from a local `.kpkg` file
- 🧩 Dependency resolution with per-recipe build options
- ✍️ `minisign` is mandatory for the recipe tree and for self-updates; SHA256 is mandatory for every source and neither can be disabled
- ⚙️ Optional settings in `/etc/kpkg/config.kpkg`, empty by default, see [CONFIG.md](CONFIG.md)
- ✋ Asks for confirmation before changing the system (`-y` skips it), keeps your edited `/etc` files and can hold packages
- 📸 Automatic `btrfs` snapshots before upgrades, with `kpkg rollback`
- 🗂️ Overlays: several recipe trees by priority in `/etc/kpkg/repos.conf`
- 💾 Distfiles cache verified by SHA256 before every use and an optional binary package cache
- 🧱 Sandbox: unprivileged build user, no network and a read-only host during `prepare`, `configure` and `build`
- ↩️ Rollback: transaction journal, backups of replaced files, `kpkg rollback` and `kpkg self-rollback`
- 🩺 Environment diagnostics with `kpkg doctor` and `kpkg fix`

## 🏛️ Architecture

| File | Role |
| :--- | :--- |
| `kpkg.c` | command parsing, help, recovery of an interrupted transaction |
| `cmds.c` | install, remove, upgrade, clean, search, info, list |
| `recipe.c` | `.kpkg` parser without a shell, lint, recipe trees and overlays |
| `build.c` | distfiles cache, sandboxed build phases, staging, file conflicts |
| `binpkg.c` | binary package cache |
| `foreign.c` | `.deb` and Arch package files |
| `db.c`, `lock.c` | package database, lock, journal, battery check |
| `snap.c` | btrfs snapshots and rollback |
| `update.c` | self-update, minisign and `self-rollback` |
| `check.c`, `util.c` | tree check, processes, downloads, settings |

Guides: [RECIPES.md](RECIPES.md) for writing recipes, [CONFIG.md](CONFIG.md) for settings, overlays, cache, sandbox and rollback.

## 🔧 Build

```sh
make
```

## 📚 Commands

| Command | Purpose |
| :--- | :--- |
| `sync` | Download and verify the recipe tree (kpkg-recipes) |
| `check` | Lint a whole recipe tree |
| `update` | Update kpkg and rebuild Kryntal from signed source releases |
| `install` | Install packages by name or from a `.kpkg` file |
| `remove` | Remove packages |
| `upgrade` | Upgrade installed packages |
| `hold`, `unhold` | Keep a package at the installed version |
| `lint` | Check `.kpkg` files for errors |
| `checksum` | Download sources and write the `SHA256` field |
| `search`, `info`, `list` | Query recipes and installed packages |
| `files`, `owns` | Show package files or the package that owns a path |
| `snapshot`, `snapshots`, `rollback` | Manage `btrfs` snapshots |
| `snapshot-rm` | Delete a snapshot |
| `deptree`, `revdeps` | Dependency tree and reverse dependencies |
| `binpkgs` | `list`, `verify` and `clean` the binary package cache |
| `binkey` | Print the binary package key of a recipe |
| `repos` | List recipe trees by priority |
| `clean` | Remove what is no longer needed |
| `self-rollback` | Restore the previous `kpkg` binary |
| `doctor`, `fix` | Diagnose and repair the environment |

Run `kpkg help` for all options.

## 📜 License

Copyright © 2026 The Kryonux Project. Licensed under GNU GPLv3.
