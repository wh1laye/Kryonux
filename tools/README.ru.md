🌐 [English](README.md) · [Русский](README.ru.md)

# 🛠️ Инструменты сборки Kryonux

Скрипты для сборки базовой системы (stage 3), live ISO и ядра `kryonk`, а также наборы тестов.

## 🗜️ Сборка stage 3

`build-stage3.sh` запускает chroot и выполняет `stage3/build-inside.sh`, который ставит пакеты через `kpkg` по списку из `stage3/kryonux-packages.list`.

У первого stage 3 нет предыдущей базы: без `BASE` (или `BASE_TAG` и `BASE_VERSION`) скрипт создаёт минимальное зерно через `debootstrap`, собирает всё через `kpkg` и перед упаковкой удаляет из зерна `apt` и `dpkg`. Последующие сборки могут выполняться внутри предыдущей базы: `BASE_TAG=base-0.0.5 BASE_VERSION=0.0.5 sudo -E bash tools/build-stage3.sh`.

## 💿 Сборка live ISO

`mkiso.sh` распаковывает архив stage 3 и ядро `kryonk`, после чего `iso/mkiso-inside.sh` собирает образ `squashfs` и загрузчик `Limine`.

## 🧠 Сборка ядра

`kernel/build-kryonk.sh` собирает `kryonk` из закреплённых исходников. `kernel/pin-kernel.sh` записывает закрепление и контрольные суммы в `kernel/kernel-pin.txt`; пока релиз не закреплён, этого файла в репозитории нет.

## 📊 Бенчмарки и бинарный хост

`benchmark.sh` измеряет время установки базового набора, время сборки пакета, пиковую RAM и время загрузки live ISO в QEMU и печатает таблицу Markdown; метрики, которые нельзя измерить на хосте, выводятся как `n/a`. `binhost-sign.sh КАТАЛОГ` подписывает кэш бинарных пакетов `kpkg` через `minisign` для использования как `binhost`.

```sh
sudo bash tools/benchmark.sh --base --build toolchain/make --iso kryonux-live-amd64-0.0.4.iso --runs 3
```

## 🧪 Тесты

Скрипты `test-*.sh` покрывают `kpkg` (`test-kpkg.sh` также запускает `kpkg-stress-test.sh` — восемь разрушающих сценариев в отдельном пространстве имён монтирования, от root), файлы пакетов `.deb` и Arch (`test-foreign.sh`), межсетевой экран, харденинг, снимки, политики форума и подпись обновлений. `test-site.js` проверяет сайт и документацию.

```sh
node tools/test-site.js
```

## 📜 Лицензия

Copyright © 2026 The Kryonux Project. Лицензия GNU GPLv3. Рецепты пакетов находятся в [kpkg-recipes](https://github.com/wh1laye/kpkg-recipes).
