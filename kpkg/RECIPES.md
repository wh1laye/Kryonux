🌐 [English](RECIPES.md) · [Русский](RECIPES.ru.md)

# 🍳 How to write a kpkg recipe

A recipe is a plain text file with the `.kpkg` extension. `kpkg` parses it itself, so the header is never executed as shell code. Only the build functions run in a shell.

## 📁 Location and name

```text
category/name/name-version/name-version.kpkg
```

- Use lowercase names with letters, digits, `-`, `+` and `.`
- The directory and file name must match `PACKAGE` and `VERSION`
- Pick the category from: `system`, `fs`, `network`, `toolchain`, `build`, `tools`, `libs`, `boot`, `init`, `admin`

## 🧾 Header fields

| Field | Required | Meaning |
| :--- | :--- | :--- |
| `PACKAGE` | yes | Package name |
| `VERSION` | yes | Package version |
| `DESCRIPTION` | yes | One line description |
| `LICENSE` | yes | License of the packaged program |
| `SRC_URI` | yes | Source URLs separated by spaces. `url -> file` renames the download |
| `SHA256` | yes, never optional | One SHA-256 per source, in the same order as `SRC_URI`, separated by spaces |
| `HOMEPAGE` | no | Project website |
| `DEPEND` | no | Build dependencies as `category/name` separated by spaces |
| `RDEPEND` | no | Runtime dependencies |
| `SLOT` | no | Slot name for parallel versions |
| `BUILD_FLAGS` | no | Extra flags passed by the default configure step |
| `ROOT_INSTALL` | no | `"1"` runs `src_install` as root; by default it runs as `kpkg-build` and the staged image is checked for owners and permissions |

Write values in double quotes. A quoted value may span several lines. Lines that start with `#` are ignored by `kpkg`, but recipes in this repository do not use comments.

## 🔧 Build functions

All functions are optional. `kpkg` supplies defaults: `./configure --prefix=/usr`, CMake or Meson depending on the source tree, then a parallel build.

| Function | Runs |
| :--- | :--- |
| `prepare` | After unpacking, before configuring |
| `configure` | Configures the build |
| `build` | Compiles |
| `install` | Installs into `$DESTDIR` |
| `pre_install`, `post_install` | Before and after files reach the system |
| `pre_remove`, `post_remove` | Before and after removal |

Available variables: `DESTDIR`, `JOBS`, `BUILD_FLAGS`, `FILESDIR` (the `files/` directory next to the recipe), and `CFLAGS`, `CXXFLAGS`, `LDFLAGS` when set in `/etc/kpkg/config.kpkg`. The old names `src_prepare`, `src_configure`, `src_compile`, `src_install`, `pkg_preinst`, `pkg_postinst`, `pkg_prerm` and `pkg_postrm` are accepted but should not be used in new recipes.

## 📚 Reference recipes

`libs/json-c/json-c-0.19.20260627/json-c-0.19.20260627.kpkg` shows a library: a CMake project, a dependency list, flags passed through `BUILD_FLAGS`, and custom `build` and `install` functions.

`tools/fastfetch/fastfetch-2.70.0/fastfetch-2.70.0.kpkg` shows an application: every function in order, `configure` written explicitly, and a `post_install` message.

## 🗂️ Overlays

Recipes can come from several trees. `/etc/kpkg/repos.conf` lists extra trees as `name = /absolute/path [priority]`: the priority is 1 to 1000, default 10, a higher number wins, and the main tree has priority 0. A recipe for `category/name` is taken from the first tree, by priority, that has the directory `category/name`, so an overlay can shadow a package of the main tree or add a new one. Relative paths, missing directories, unsafe directories and duplicates are skipped. An empty or absent file changes nothing. `kpkg repos` prints the trees by priority.

To test your own recipe without an overlay, install it from the file: `doas kpkg install ./name-1.0.kpkg`.

## 🧪 How a recipe is built

1. Sources are fetched over `https` into `/var/cache/kpkg/distfiles`. A cached file is checked against its `SHA256` before every use and is not downloaded again; a damaged one is removed and fetched again
2. `prepare`, `configure` and `build` run as the unprivileged user `kpkg-build` in new network, IPC, PID and mount namespaces: no network, the host filesystem is read-only except `/tmp` and the work directory
3. `install` fills `$DESTDIR` as `kpkg-build` (as root only with `ROOT_INSTALL="1"`); the image is checked for owners and permissions
4. File conflicts are checked, replaced files are saved to `/var/lib/kpkg/backup/`, files are copied, the database is committed. A failure restores the backup; `kpkg rollback` returns a btrfs snapshot taken before `kpkg upgrade`
5. With `--binpkg` the staged image is cached and reused while the recipe directory and the flags are unchanged

Never fetch anything in `prepare`, `configure` or `build`: the sandbox has no network. Put every source into `SRC_URI` with its `SHA256`. Details: [CONFIG.md](CONFIG.md).

## 🔐 Getting the checksum

```sh
curl -fLO https://example.org/name-1.0.tar.gz
sha256sum name-1.0.tar.gz
```

Always hash the exact file the `SRC_URI` downloads, after any rename.

## ✅ Checklist

1. Create the directory and file as shown above
2. Fill every required field
3. Run `kpkg lint path/to/name-version.kpkg` and fix every message
4. Run `doas kpkg install ./path/to/name-version.kpkg` on a Kryonux system and confirm it builds
5. Run `kpkg deptree name` and `kpkg revdeps name` to check the dependencies
6. Add a line to `CHANGELOG.md`

## 🔒 Verification

A source without a matching `SHA256` is never built. `SRC_URI` must use `https`. Unknown header fields are errors, so a recipe cannot add a switch to skip a check. Run `kpkg check path/to/tree` to lint a whole tree.
