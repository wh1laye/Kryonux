🌐 [English](TROUBLESHOOTING.md) · [Русский](TROUBLESHOOTING.ru.md)

# 🛠️ Сбои сборки и их причины

Причины падений CI и сборки и то, как каждое исправлено. Формат: симптом (строка из лога), причина, исправление. Каждый новый сбой добавляйте сюда.

## ISO (`iso.yml`, `tools/mkiso.sh`, `tools/iso/mkiso-inside.sh`)

| Симптом | Причина | Исправление |
| --- | --- | --- |
| `Dependency "libsystemd" not found` in `gnome-session` | Апстрим требует `systemd` | Заменён на скрипт запуска `gnome-shell` и демонов настроек |
| `Dependency "libecal-2.0" not found` | Календарному серверу нужен `evolution-data-server` | Календарный сервер вырезан в `prepare` |
| `Program 'cvt' not found` | У `mutter` не было `libxcvt` | Добавлен `libs/libxcvt` |
| `Dependency "mm-glib" not found` | У `gnome-control-center` не было ModemManager | Добавлен `network/modemmanager` |
| `ICU` not found in `plasma-workspace` | Не было зависимости | Добавлен `libs/icu` |
| `Program 'register-python-argcomplete' not found` | `mutter` по умолчанию ставит bash completion | Задан `-Dbash_completion=false` |
| `Dependency "ibus-1.0" not found` | Рецепта IBus нет | Задан `-Dibus=false` |
| `Program 'msgfmt' not found` in `nautilus` and `mutter` | Не было зависимости `gettext` | Добавлен `toolchain/gettext` |
| `CUPS 1.4 or newer not found` | У `gnome-control-center` не было CUPS | Добавлен `admin/cups` |
| `blueprint-compiler` `***** COMPILER BUG *****` in `nautilus` | Не было typelib GTK 4, introspection был выключен | Включён introspection в `graphene`, `gtk4`, `libadwaita` |
| `Git program not found, cannot download sysprof.wrap via git` | `mutter` по умолчанию включает профайлер sysprof | Задан `-Dprofiler=false` |
| `Dependency "pwquality" not found` | Не было рецептов `cracklib` и `libpwquality` | Добавлены оба |
| `Dependency "glib-2.0" not found` in `pipewire` | `pipewire` 1.6 требует GLib | Добавлен `libs/glib` |
| `Program 'gtk-update-icon-cache' not found` | У `gnome-online-accounts` не было `gtk3` | Добавлен `libs/gtk3` |
| `Program 'update-desktop-database' not found` | Не было рецепта `desktop-file-utils` | Добавлен `tools/desktop-file-utils` |
| `Unknown option: "systemd"` in `pipewire` | В 1.6 опция переименована | Заданы `libsystemd` и опции сервисов |
| `Program 'msgfmt' not found` in `glycin` | В рецепте не было `gettext` | Добавлен `toolchain/gettext` |
| `Git program not found, cannot download goa.wrap via git` | Не было рецепта GNOME Online Accounts | Добавлен `libs/gnome-online-accounts` |
| `Dependency "gnome-qr-gtk-4" not found` | `gnome-desktop` собирался с выключенным `qr` | `qr` включён, `qrcodegen` добавлен в источники |
| `Dependency "libwacom" not found` | У `mutter` не было `libwacom` | Добавлен `libs/libwacom` |
| `klipper/urlgrabber.cpp: fatal error: netwm.h` | klipper из `plasma-workspace` 6.8 требует X11 даже при `WITH_X11=OFF` | Пока не исправлено, нужен стек X11-библиотек |
| `Dependency "gl" not found` | `mutter` включает desktop OpenGL, а Mesa собрана без X11 | Задан `-Dopengl=false` |
| `Dependency "xfixes" not found` | `gnome-settings-daemon` по умолчанию включает Xwayland | Задан `-Dxwayland=false` |
| `Program 'msgfmt' not found` | У `gnome-control-center` не было `gettext` | Добавлен `toolchain/gettext` |
| `logout-greeter/CMakeLists.txt:13 (target_link_libraries)` target not found | `plasma-workspace` линкует `X11::X11` при выключенном X11 | Строка удаляется в `prepare` |
| `Dependency "xcomposite" not found` | `mutter` по умолчанию включает Xwayland | Задан `-Dxwayland=false` |
| `fatal error: KX11Extras: No such file or directory` | `plasma-nm` всегда подключает X11-заголовок | X11-строки удаляются в `prepare` |
| `kcms/colors/CMakeLists.txt:86 (target_link_libraries)` target not found | `plasma-workspace` линкует `X11::X11` при выключенном X11 | Строка удаляется в `prepare` |
| `Subproject gvc is buildable: NO`, `Subproject tecla is buildable: NO` | Meson-подпроектов нет в архивах GitHub | Добавлены вторыми источниками |
| `Dependency "libeis-1.0" not found` | У `mutter` не было зависимости `libei` | Добавлен `libs/libei` |
| `org.kde.kirigamiaddons.formcard-QMLModule` not found | У `plasma-nm` не было `kirigami-addons` | Добавлена зависимость |
| `Could NOT find XCB (missing: UTIL IMAGE ICCCM)` | `xembed-sni-proxy` требует X11 даже при `WITH_X11=OFF` | Задан `BUILD_xembed-sni-proxy=OFF` |
| `Dependency "libsystemd" not found` in `gnome-settings-daemon` | Флаги elogind не попали в рецепт | Добавлен `BUILD_FLAGS` |
| `Could not find a package configuration file provided by "Union"` | `plasma-workspace` 6.8 требует Union, рецепта не было | Добавлен `libs/union` без CSS- и SVG-входов |
| `Could NOT find KF6 (missing: NetworkManagerQt ModemManagerQt)` | У `plasma-nm` не было `networkmanager-qt`, а рецептов ModemManager не существовало | Добавлены `modemmanager`, `modemmanager-qt` и зависимости |
| `Git program not found, cannot download gvdb.wrap via git` | Meson-подпроектов `gvdb` и `libgxdp` нет в архивах GitHub | Добавлены вторым источником в `mutter` и `nautilus` |
| `Dependency "gweather4" not found` | У `gnome-settings-daemon` не хватало зависимостей, рецепта `geoclue` не было | Добавлены `libs/geoclue`, зависимости и флаги elogind |
| `sha256sum: kryonk-…-krel.txt: No such file` и `error: kryonk sha256 mismatch` | `build-kryonk.sh` вносит `-krel.txt` в `kryonk-*.sha256`, а `mkiso.sh` его не скачивал | `mkiso.sh` скачивает `-krel.txt` вместе с остальными файлами ядра |
| `error: no kernel config: kryonk-…-config` | `mkiso.sh` копировал в chroot только `vmlinuz` и модули, а `mkiso-inside.sh` нужен ещё конфиг | `-config` и `-krel.txt` копируются в `/var/tmp/isosrc` |
| `kernel config has no CONFIG_SECURITY_APPARMOR_BOOTPARAM_VALUE` | в конфиге ядра 6.x этого символа нет; AppArmor всё равно включается через `apparmor=1 security=apparmor` в командной строке | символ больше не обязателен; `SECURITY_APPARMOR=y` и `CONFIG_LSM` по-прежнему проверяются |
| `kernel config has no CONFIG_PAGE_TABLE_ISOLATION` | в новых ядрах символ переименован в `MITIGATION_PAGE_TABLE_ISOLATION` | принимаются оба имени |
| `Failed to read file //proc/…, creating empty file`, `mksquashfs` медленный и читает около 1 ГБ | `mksquashfs /` читал ещё и `proc`, `sys`, `dev` и `run` | их содержимое исключено (`'proc/*' 'sys/*' 'dev/*' 'run/*'`) |
| `error: no limine file: limine-bios-cd.bin` | каталога `tools/iso/limine/` нет, файлы Limine установлены в базе | если `tools/iso/limine/` нет, файлы берутся из `/usr/share/limine`; рецепт `limine` собирался без `--enable-bios-cd`, поэтому в базе не было `limine-bios-cd.bin`; рецепт исправлен, пересоберите базу stage 3 (новый релиз `base-*`), чтобы файл появился в `/usr/share/limine` |
| `mount: /mnt/sq: unknown filesystem type 'squashfs'` при загрузке в e2e | в ядре kryonk нет встроенных `SQUASHFS`/`SQUASHFS_XZ`, либо squashfs сжат zstd без `SQUASHFS_ZSTD` | образ сжимается xz; сборка ISO теперь рано падает, если в конфиге ядра нет `SQUASHFS`, `SQUASHFS_XZ`, `ISO9660_FS` или `BLK_DEV_LOOP` как `=y`; тогда пересоберите kryonk |
| `kernel config has no CONFIG_SQUASHFS=y` при сборке ISO | `build-kryonk.sh` собирает `x86_64_defconfig` плюс `kryonk.config` и не использует список обязательных опций из `kryonk-config.sh`, а в `kryonk.config` не было опций squashfs | `kryonk.config` включает `SQUASHFS`, `SQUASHFS_XZ`, `ISO9660_FS`, `OVERLAY_FS`, `BTRFS_FS`; `build-kryonk.sh` падает, если они не `=y`; запустите workflow `kryonk` заново и используйте новый релиз |
| `kryonux-smoke: ok` не печатается, qemu останавливается по таймауту после `Starting local` | `kryonux-e2e run` молча выходит без диска `E2EPLAN`, а строку, которую ждёт `iso.yml`, никто не печатал | сервис `kryonux-smoke` печатает `kryonux-smoke: ok` или `FAIL ...` и выключает машину, если в командной строке ядра есть `kryonux.smoke` |
| `kryonux-smoke: FAIL no installer` | `mkiso.sh` копирует `kryonux-install` в chroot, но `mkiso-inside.sh` не устанавливал его в `/usr/sbin` | `rescue_install` устанавливает `kryonux-install` в `/usr/sbin` |
| `в логе загрузки нет nftables` | в базе есть `nft`, но нет ни init-скрипта `nftables`, ни правил, ни ссылки в runlevel: сборка stage 3 их не ставила | `firewall_install` в `mkiso-inside.sh` ставит `nftables.initd`, `nftables.conf`, `nftables.local` и включает службу; `mkiso.sh` копирует эти три файла |
| `nft: /etc/nftables.conf:30:40-42: Error: Could not process rule: No such file or directory` на правиле `log prefix "nft-drop: "`, `nftables не принял правила` | выражению `log` нужен зарегистрированный логгер netfilter; в ядре kryonk был `NFT_LOG`, но не было `NF_LOG_SYSLOG`, поэтому `nf_tables` отвечал ENOENT | `kryonk.config` включает `NF_LOG_SYSLOG`, `build-kryonk.sh` проверяет его после `olddefconfig`; запустите workflow `kryonk` заново и используйте новый релиз (ядро старого `kryonk-0.0.1` эти правила загрузить не может) |
| `/lib/rc/sh/openrc-run.sh: 36: syslog-ng: not found` и `ERROR: syslog-ng failed to start` в логе живого ISO | `admin/syslog-ng` — необязательный дополнительный пакет и не был установлен, а init-скрипт включён в default runlevel | `syslog-ng.initd` теперь пропускает запуск и остановку с предупреждением, если `/usr/sbin/syslog-ng` отсутствует |
| `iso.yml`, `загрузка iso через загрузчик`: `bios: не дошла до openrc` или `uefi: не дошла до openrc` | путь к OVMF был жёстко задан, изменённый тестовый ISO не фиксировался явно; тихий сбой `limine bios-install` оставлял ISO без загрузки в BIOS | шаг ищет OVMF как `test-iso-e2e.sh`, использует `-commit` и выводит конец лога загрузки; `mkiso-inside.sh` завершается с ошибкой, если `limine bios-install` не прошёл |
| `qemu: could not load PC BIOS '/usr/share/OVMF/OVMF_CODE_4M.fd'` в `iso.yml` или `test-iso-e2e.sh` и `bios: не дошла до openrc` с пустым логом | `OVMF_CODE_4M.fd` содержит только код и не подходит для `-bios`; тестовый ISO пересобирался через `xorriso -outdev`, что сдвигает `limine-bios.sys` и ломает загрузочный сектор BIOS, пропатченный `limine bios-install` | UEFI запускается через `-drive if=pflash` с копией `OVMF_VARS`; тестовый ISO — копия ISO, изменённая на месте через `xorriso -dev` |
| `linux: KERNEL_PATH not specified`, `загрузка iso через загрузчик: failure` | в записях Limine был только `path` | в записях есть и `kernel_path` |
| снова `syslog-ng: not found` в ISO из старой stage 3 | init-скрипт брался из базы | `mkiso-inside.sh` ставит актуальный `syslog-ng.initd` |
| `Failed to connect to mirrors.edge.kernel.org port 443`, `download failed` для `system/kmod-33` | зеркало недоступно с машины сборки | в рецепте `kmod` в `kpkg-recipes` указать `cdn.kernel.org`, затем `RESUME=1` |
| `тест не пройден: fallback entry lost the cmdline` | тест читал только 4 строки записи, а в ней появился `kernel_path` | тест читает 5 строк и проверяет `kernel_path` |
| `error: no /usr/share/limine/BOOTIA32.EFI`, `install on ext4 failed` | установщик требовал загрузчик, который пакет `limine` не собирает | 32-битный загрузчик копируется, только если он есть |
| `SMARTCOLS_2.40' not found`, затем `/dev/vda is not a whole disk` | `lsblk` брал старую библиотеку базы из `x86_64-linux-gnu` | `mkiso-inside.sh` направляет её на библиотеку из `/usr/lib` |
| `stack smashing detected`, затем `group 'wheel' already exists` при установке | `getent` в образе аварийно завершается | установщик читает `/etc/passwd` и `/etc/group` |
| `warning: getent does not work`, `stack smashing detected` | новый загрузчик брал старую `libc.so.6` из `x86_64-linux-gnu` | `mkiso-inside.sh` направляет её на `/usr/lib` |
| `libreadline.so.8: cannot open shared object file`, `Attempted to kill init` | новый загрузчик без кэша не ищет в `x86_64-linux-gnu` | `mkiso-inside.sh` пишет `ld.so.cache` в initramfs и запускает в нём каждую программу |
| `dependency ioning must be category/name` | `DEPEND` обрезался на 1024 байтах | Увеличены буферы kpkg |
| `Could NOT find Qt6LinguistTools`, `Qt6Qml` | Не хватало зависимостей рецептов | Добавлены `libs/qttools` и `libs/qtdeclarative` |
| `Could NOT find X11`, `Shiboken6` | Были включены X11 и Python-биндинги | Отключены в KDE-рецептах |
| `No module named 'jinja2'` | Модули ставились в каталог Python 3.12 | Каталог берётся у текущего интерпретатора |
| `cannot stat ./../LICENSE` in `icu` | в архиве нет `LICENSE` | `prepare` создаёт файл |
| `OpenGL::OpenGL` target not found, `could not find git for clone of glaze` | нет libglvnd; нет рецепта `glaze` | линковка с `OpenGL::GLES3`; добавлен `glaze` |
| `libarchive`, `msgfmt`, `intltool`, `LibGcrypt` not found, `pango` subproject | нет зависимостей или они старые | зависимости добавлены и обновлены |
| `exit 139` in `ctypes` in `firefox`, `zen-browser` | вероятно, `_ctypes` собран с хостовой `libffi` | `toolchain/python` зависит от `libs/libffi` |
| `Meson version is 1.5.2 but project requires >= 1.8.0` | старый meson | meson 1.8.5 |
| `gdk/gdkx.h: No such file or directory` in `libcanberra` | gtk3 собран без X11 | патч закрывает код X11 |
| `geocode-glib-1.0 not found`, `systemd required but not found`, `Unknown options: "gcr, introspection, libnma_gtk4"`, `icu4c ... name resolution`, `NL`/`Sensors` not found, `append_range` | старая версия, неверные опции или нет зависимостей | рецепты исправлены, добавлены `icu` и `lm-sensors` |
| `src_compile failed (exit 139)` in `firefox`, `zen-browser` | пока не найдена | добавлен `PYTHONFAULTHANDLER=1` для трассировки |
| `REQUIRED packages have not been found`: `LibXslt`, `Xattr` | не было рецептов этих библиотек | добавлены `libs/libxslt` и `libs/attr` |
| `MOUNT_2_40 not found` в `glib-gir`, `Couldn’t recognize the image file format` в `gtk3` | загружалась хостовая `libmount`; не было базы MIME | `-Dlibmount=disabled`; `update-mime-database` в `shared-mime-info` |
| `conflicting declaration ... GEmblemClass` | glibmm 2.66 несовместим с новым GLib | Патч двух сгенерированных заголовков |
| `Program 'cargo-cbuild' not found` | Не было `cargo-c`, крейты не вендорены | Добавлен `toolchain/cargo-c`, крейты вендорятся |
| `Dependency "libsoup-2.4"/"gusb"/"gudev-1.0"/"libgcrypt" not found` | Не было рецептов или зависимостей | Добавлены, заданы опции meson |
| `cannot overwrite non-directory ... dtd/4.5/ent` | Путь уже занят системой сборки | Установка в `xml-dtd-4.5` |
| `local: can only be used in a function` | Тело фазы выполняется не как функция | Убран `local` |
| `undefined reference to gpgrt_logv_domain` | Линковалась старая `libgpg-error` хоста | Добавлен `-L/usr/lib` |
| `Couldn't recognize the image file format` | PNG-загрузчик не зарегистрирован | PNG-загрузчик встроен в `gdk-pixbuf` |
| `No module named 'distutils'` | Нет прослойки `distutils` | Ставится `distutils-precedence.pth` |
| `qlitehtml not found`, `duktape.h not found`, `missing modules: gi` | Нет сабмодуля или рецептов | Assistant отключён, добавлены `duktape` и `pygobject` |
| `version 'MOUNT_2_40' not found`, `gpgrt_logv_domain`, gtk3 PNG errors | Старые multiarch-библиотеки хоста грузились раньше `/usr/lib` | kpkg задаёт `LD_LIBRARY_PATH=/usr/lib` при сборке |
| `Program 'cargo' not found`, `No module named 'jinja2'` в binpkgs | зависимости сборки пропускались для бинарного пакета, который затем собирался из исходников | `kpkg` скачивает бинарный пакет на этапе планирования |
| `broken regex` in `index.katesyntax` | PCRE2 10.42 не умеет переменный lookbehind | Обновление до PCRE2 10.45 |
| `Dependency "libnm"` требует `>= 1.52.0` в `gnome-control-center` | `networkmanager` был 1.46 | Обновлён до 1.54.3 |
| `Dependency "libpulse" not found` и `Couldn't find include 'PolkitAgent-1.0.gir'` в `gnome-shell` | Не было зависимости, introspection выключен в `polkit` и `networkmanager` | Добавлен `libs/pulseaudio`, включён introspection |
| `fatal error: KWindowInfo`, `fixx11h.h` или `Target "X11::xkbfile" was not found` в Plasma | `kwindowsystem` собран без X11 | В `prepare` убраны код X11, `kfontinst`, `kaccess` и `tastenbrett` |
| `download failed: https://kerberos.org/...` для `krb5` | kerberos.org недоступен из CI | Берётся тег с GitHub и запускается `autoreconf` |
| `Unknown option: "man"` в `networkmanager` | В версии 1.54 такой опции нет | Опция убрана |
| `Dependency "iso-codes" not found` в `libnma` | Не было зависимости | Добавлен `libs/iso-codes` |

## Рецепты (`kpkg-recipes`)

| Симптом | Причина | Исправление |
| --- | --- | --- |
| `cp: cannot overwrite non-directory '/./var/run'` | `cups` кладёт `/var/run` в образ | Удаляется в `install` |
| `implicit declaration of function 'getipnodebyname'` | Флаг `--enable-wide-getaddrinfo` у `ruby` | Флаг убран |
| `ERROR: Unknown options` | `networkmanager`, `pango` передают несуществующие опции meson | Опции убраны |
| `'FF_PROFILE_UNKNOWN' undeclared` | FFmpeg 8 удалил `FF_PROFILE_*` | `mpv` использует `AV_PROFILE_*` |
| `Dependency "gl" not found` | Mesa собрана без GLX | `xwayland` `-Dglx=false` |
| `Program 'msgfmt' not found` | В дереве нет gettext | Добавлен `toolchain/gettext` |
| `gtk-update-icon-cache' not found` | У `adwaita-icon-theme` нет зависимости `gtk3` | Зависимость добавлена |
| `clang` or `cbindgen`: `*** stack smashing detected ***` | загрузчик и libc из разных сборок glibc: `RUNPATH` берёт `/usr/lib/libc.so.6`, загрузчик остаётся из seed | `tools/stage3/seed-glibc.sh` направляет glibc из seed в `/usr/lib` |
| `python3 is missing modules: setuptools`, `glib-mkenums not found`, `Dependency "gio-2.0" not found`, `Qt6Config.cmake` | в рецептах не было зависимостей | зависимости добавлены, новые `python-setuptools` и `glib-gir` |
| `Program 'dot' not found`, `docbook.sourceforge.net` load error | документация собирается без нужных программ | документация отключена |
| `implicit declaration of function 'getipnodebyaddr'` | `ruby` брал встроенный `getaddrinfo` | `--enable-wide-getaddrinfo` |
| `SHA256 is missing` в `test-recipes.sh` на Pull Request | у новых рецептов суммы потом заполняет workflow `fill-checksums` | в проверке PR отсутствие `SHA256` допускается; `release.yml` ставит `REQUIRE_SHA256=1` и по-прежнему падает на нём |
| `check-sources.sh` или `release` падает с `SHA256 is missing` | контрольные суммы не заполнены | запустите `fill-checksums`, дождитесь его коммита и перезапустите `release` |
| `fill-checksums`: `download failed … 404` | неверный URL источника; `gtk3` берётся из `sources/gtk+/3.24/gtk+-3.24.41.tar.xz`, `xorgproto` лежит в `individual/proto/` | URL в рецептах исправлены |
| `curl: (28) Connection timed out` в `check-sources.sh` | временный сбой сети у одного источника | перезапустите задачу; скрипт повторяет запрос и только предупреждает |
| `w: unbound variable` у `kryonux-uki build` или `kryonux-tpm2 enroll` | trap EXIT читал локальную переменную после выхода из функции (`set -u`) | путь подставляется при установке trap |
| `syslog-ng: not found` и `ERROR: syslog-ng failed to start` при загрузке live ISO | необязательный пакет `admin/syslog-ng` не установлен, а `checkconfig` всё равно запускал `syslog-ng` | `syslog-ng.initd`: `start`, `stop`, `checkconfig` и `reload` сразу выходят, если `/usr/sbin/syslog-ng` отсутствует |
| `загрузка iso через загрузчик` падает в `iso.yml`, хотя прямая smoke-загрузка ядра проходит | UEFI-образ правился на месте (`xorriso -dev`), из-за чего пропадал EFI-образ; OVMF подключался через `-bios` | UEFI-образ собирается через `-indev/-outdev ... -boot_image any replay`, с `kernel_path` и таймаутом 1 с; OVMF подключается как pflash |

## Рецепты (`release.yml`)

| Симптом | Причина | Решение |
| --- | --- | --- |
| `SHA256 mismatch for https://gitlab.freedesktop.org/…/shared-mime-info-2.4.tar.bz2` | архив, создаваемый GitLab, изменился | `SHA256` в рецепте заменён на значение из лога запуска |
| `FcConfigSetDefaultSubstitute` implicit declaration in `pango` | `pango` 1.58 требует fontconfig 2.17, в дереве 2.15 | Вызывать `FcDefaultSubstitute` в `prepare` |
| `Meson version is 1.5.2 but project requires >= 1.8.0` | в stage3 остаётся старый `meson`, так как зависимость по имени выполнена | `bin-build.sh` сначала переустанавливает `toolchain/meson` |
| `exit 139` in `firefox` and `zen-browser` while importing `ctypes` | в `python` из stage3 остался старый `_ctypes` от seed-системы | `bin-build.sh` сначала переустанавливает `toolchain/python` |
| `SQLite has no builtin FTS5` | `sqlite` собран без FTS5 | `BUILD_FLAGS="--enable-fts5"` |
| `libstemmer.h: No such file`, `xau`, `dconf`, `xcursor`, `libeis-1.0`, `sassc`, `libsecret-1`, `hyprwire` not found | нет рецептов или зависимостей | Добавить рецепты и записи `DEPEND` |
| `graphene-gobject-1.0 found: NO` | `graphene` собран без `glib` | Добавить `libs/glib` в его `DEPEND` |
| `append_range`, `insert_range`, `starts_with`, `subview`, `value_or`, `SPixelBuffer is ambiguous` in the Hyprland stack | исходникам нужна более новая библиотека C++, чем в GCC 14 | Заменить вызовы в `prepare` |
| `libpipewire-0.3>=1.1.82` not found | в базе PipeWire 1.0.5 | Ослабить версию в `prepare` |
| `cannot find -lOpenGL` in `hyprpaper` | без libglvnd нет `libOpenGL` | Убрать `OpenGL` из списка линковки |
| `kryonux-install` останавливается на `removing live traces and creating users`, `chpasswd` грузит CPU на 100% | shadow 4.16.0 вычисляет огромное число раундов из `SHA_CRYPT_MIN_ROUNDS` и `SHA_CRYPT_MAX_ROUNDS` | Убрать оба ключа из `login.defs`, установщик задаёт раунды через `chpasswd -s` |
| В live ISO есть только `lo`, сети нет | ни в одном runlevel не было службы udev, модули сетевых карт не загружались | Добавить службу OpenRC `udev` в `sysinit` |
| Сборка `firefox` и `zen-browser` падает с `This platform lacks a functioning sem_open implementation` | `python` настроен без POSIX-семафоров в сборочном chroot | Задать `ac_cv_posix_semaphores_enabled=yes` в рецепте `python` |
| `gcr`, `gnome-desktop`, `baloo`, `libplasma` падают на configure из-за отсутствующей зависимости | в рецептах не было `p11-kit`, `iso-codes`, `lmdb` и библиотек KDE | Добавить рецепты и записи `DEPEND` |
| `mesa` падает с `Python (3.x) mako module >= 0.8.0 required` | в Python 3.12 нет `distutils`, а `python-packaging` не был в зависимостях | Добавить `python-packaging` в `mesa`, собирать драйверы с `llvm18` |
| `p11-kit` падает с `Subproject exists but has no meson.build file` | в архиве тега GitHub нет подмодулей | Брать релизный архив |
| `vala` падает с `Unable to retrieve girdir`, `brightnessctl` с `systemd/sd-bus.h: No such file or directory` | нет `gobject-introspection`; `ENABLE_SYSTEMD=0` всё равно включает systemd | Добавить зависимость и убрать переменную |
| `mesa` падает с `unexpected EOF while looking for matching`, `libgee` с `-Wincompatible-pointer-types` | ошибка в кавычках в рецепте; в GCC 14 это предупреждение стало ошибкой | Заменить на двойные кавычки; добавить `-Wno-incompatible-pointer-types` |
| `mesa` падает с `Dependency "libdrm_amdgpu" not found` | `libdrm` собирался с выключенными бэкендами всех GPU | Включить `radeon`, `amdgpu` и `nouveau` в рецепте `libdrm` |
| `firefox` и `zen-browser` падают с `OSError: [Errno 30] Read-only file system` в `SemLock` | песочница сборки kpkg перемонтировала `/dev/shm` только для чтения | Монтировать в песочнице отдельный `tmpfs` на `/dev/shm` |
| `granite`, `gcr`, `gnome-desktop`, `libadwaita`, `kscreenlocker`, `zen-browser` не собираются | несуществующая опция meson, включённые по умолчанию документация и QR, нет `sassc`, X11-заголовки, пропущенный include | Исправить флаги и зависимости, поправить исходники в `prepare` |
| `libadwaita`, `libnma`, `gnome-desktop`, `kscreenlocker` не собираются | в GTK выключена GObject introspection, нет `itstool` и данных мобильных операторов, X11-заголовок `netwm.h` | Выключить эти функции в рецептах и убрать include |
| `swaync`, `gnome-desktop`, `gjs`, `kwin`, `plasma-*`, `network-manager-applet`, `gnome-bluetooth` не собираются | GTK собран без introspection, нет `mozjs`, Vulkan, gettext, `gsound`, `libwacom`, Qt Location | Включить introspection, добавить рецепты и записи `DEPEND` |
| `gdk/gdkx.h: No such file or directory`, `Couldn't find include 'GObject-2.0.gir'`, `No module named pip`, `unsafe distfile name` | `gtk3` собран без X11, нет `glib-gir`, Python без pip, `~` в именах архивов | Включить X11 в `gtk3` и GLX в `mesa`, добавить `glib-gir` и `python-pip`, переименовать архивы |
| `foreign.c: error: '%s' directive output may be truncated` | `-Werror=format-truncation` отклоняет `snprintf` без проверки в меньший буфер | Ограничить строку точностью или проверить результат `snprintf` |
| `tools/test-foreign.sh` падает с segfault на глубоко вложенном пакете, длинные имена молча обрезаются | `kpkg/foreign.c` обходил дерево без ограничения и обрезал поля заголовка | Отклоняются деревья глубже 96 каталогов и слишком длинные имя, версия и архитектура |
| `src_install produced no files` у `linux-firmware` и `edk2-ovmf` | Архивы Ubuntu оказались пустыми метапакетами | Взяты архив прошивок с kernel.org и `ovmf-generic` |
| Сборки рецептов в `binpkgs` падают без `xmlto`, `groff`, `cargo` или `cython` | Не объявленные инструменты сборки и Python-пакеты без метаданных | Исправлены рецепты в `kpkg-recipes`, Python-пакеты ставятся через `pip` |
| `KeyError: 'posix_local'` при сборке Python-пакета через `pip` | `setuptools` подхватывал Debian-модуль `_distutils_system_mod` из стартового Python | `setuptools` ставится из wheel, этот импорт убран |
| `Run-time dependency cairomm-1.16 found: NO` при сборке `pangomm-2.48` | `kpkg` отрезал `-1.16` от имени зависимости как версию | Версия отрезается только у атомов с оператором версии |
| `Dependency "xapp" not found`, не найден `cairo-fc`, старый `pixman-1`, `field_trial.h: No such file` в `binpkgs` | Не хватало рецептов и `DEPEND`, старый `pixman`, а `tg-owt` новее, чем ждёт AyuGram | Исправлены рецепты в `kpkg-recipes` |
| `binpkgs`: нет правила для `autoconf.rst` в `gsl`, `absl::Nullable has not been declared` в `webrtc-audio-processing-2`, `cannot find -lfftw3f` в `zita-convolver` | В архиве Debian нет документации, новый Abseil убрал шаблоны nullability, `fftw` собирал только статическую double-библиотеку | Пропустить `doc`, убрать шаблоны и добавить `<cstdint>`, собирать разделяемые double и float `fftw` |
| `binpkgs`: `Symbols NERD font`, `XML/Parser.pm`, `sqlite3.c`, `gtk+-2.0`, `libsasl2`, `help2man`, `Qt6NetworkAuth`, `libseat`, `systemd required` | Не хватает `DEPEND`, вырезаны встроенные исходники, значения по умолчанию требуют отсутствующих библиотек | Добавить зависимости и `cmark`, использовать системные библиотеки в `qt5-base`, отключить функции |
| `binpkgs`: `crc32c_config.h.in does not exist` в `tg-owt` | Архивы GitHub не содержат подмодули | Добавить исходники `crc32c` и `libyuv` и убрать MSA-файлы из списка |
| `release`: `tg-owt: 2 sources but 1 checksums` | `vendor-sources.sh` заменял обе суммы одной | Убрать `tg-owt` из `vendor.list` |
| `binpkgs`: `uintptr_t does not name a type`, нет `simde/x86/avx2.h`, нет файлов `untracked/` в `gtkmm`, `sqlite3_column_table_name16`, `HAVE_VALGRIND was never defined` | Нет include, библиотеки заголовков и метаданных колонок, выключен maintainer mode, условие задаётся только с тестами | Подключить `stdint.h`, добавить `simde`, включить maintainer mode и метаданные, задать условие |
| `binpkgs`: `Java_JAVADOC_EXECUTABLE` в `prismlauncher`, `meson: unrecognized arguments` в `qemu`, не найден `git` в `gamescope` | Не задан `JAVA_HOME`, `qemu` нужен собственный `configure`, нет инструмента сборки | Задать `JAVA_HOME`, вызывать `./configure`, добавить `tools/git` |
