🌐 [English](TROUBLESHOOTING.md) · [Русский](TROUBLESHOOTING.ru.md)

# 🛠️ Сбои сборки и их причины

Причины падений CI и сборки и то, как каждое исправлено. Формат: симптом (строка из лога), причина, исправление. Каждый новый сбой добавляйте сюда.

## ISO (`iso.yml`, `tools/mkiso.sh`, `tools/iso/mkiso-inside.sh`)

| Симптом | Причина | Исправление |
| --- | --- | --- |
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
| `nftables не принял правила`, `правила в /etc/nftables.conf не проходят проверку` | `nft -c -f /etc/nftables.conf` падает в живой системе; причина была скрыта, наиболее вероятная: в ядре kryonk нет какой-то опции netfilter | init-скрипт теперь печатает первые строки ошибки `nft` (`nft: ...`), а `iso.yml` их показывает; `kryonk.config` включает опции netfilter, нужные правилам, а `build-kryonk.sh` проверяет `NF_TABLES`, `NF_TABLES_INET`, `NFT_CT`, `NFT_LIMIT`, `NFT_LOG`, `NF_CONNTRACK`; если в строке `nft:` будет другая причина, исправьте её и обновите эту строку |

## Рецепты (`kpkg-recipes`)

| Симптом | Причина | Исправление |
| --- | --- | --- |
| `SHA256 is missing` в `test-recipes.sh` на Pull Request | у новых рецептов суммы потом заполняет workflow `fill-checksums` | в проверке PR отсутствие `SHA256` допускается; `release.yml` ставит `REQUIRE_SHA256=1` и по-прежнему падает на нём |
| `check-sources.sh` или `release` падает с `SHA256 is missing` | контрольные суммы не заполнены | запустите `fill-checksums`, дождитесь его коммита и перезапустите `release` |
| `fill-checksums`: `download failed … 404` | неверный URL источника; `gtk3` берётся из `sources/gtk+/3.24/gtk+-3.24.41.tar.xz`, `xorgproto` лежит в `individual/proto/` | URL в рецептах исправлены |
| `curl: (28) Connection timed out` в `check-sources.sh` | временный сбой сети у одного источника | перезапустите задачу; скрипт повторяет запрос и только предупреждает |
