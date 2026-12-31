🌐 [English](README.md) · [Русский](README.ru.md)

<div align="center">

<img src="docs/logo.svg" alt="Логотип Kryonux" width="120" height="120">

# 💎 Kryonux

**Защищённый дистрибутив Linux на базе LFS-подобной основы.**

![version](https://img.shields.io/badge/version-v0.0.7-5fb4ff?style=flat-square)
![license](https://img.shields.io/badge/license-GPLv3-blue?style=flat-square)
![arch](https://img.shields.io/badge/arch-x86__64-informational?style=flat-square)
![init](https://img.shields.io/badge/init-OpenRC-success?style=flat-square)

[🌐 Сайт](https://wh1laye.github.io/Kryonux/) · [📖 Справочник](https://wh1laye.github.io/Kryonux/handbook/) · [📦 Релизы](https://github.com/wh1laye/Kryonux/releases) · [🍳 Рецепты](https://github.com/wh1laye/kpkg-recipes) · [💬 Форум](https://wh1laye.github.io/Kryonux/forum/)

</div>

---

## ✨ Обзор

Kryonux — независимый дистрибутив Linux, собранный с нуля на LFS-подобной основе с `glibc`, `OpenRC`, `Limine` и собственным ядром `kryonk`. Каждый пакет компилируется из исходников менеджером `kpkg`, самостоятельным менеджером пакетов на C.

| Компонент | Что это | Версия |
| :--- | :--- | :--- |
| 🐧 **Kryonux** | Дистрибутив | `v0.0.7` |
| 🧠 **kryonk** | Ядро Linux 6.18 LTS с усиленной конфигурацией (на основе KSPP) и серией патчей Kryonux | `kryonk-0.0.7` |
| 📦 **kpkg** | Менеджер пакетов на C, собирающий из исходников | `0.0.1` |
| 🍳 **kpkg-recipes** | Рецепты пакетов в формате `.kpkg` | [отдельный репозиторий](https://github.com/wh1laye/kpkg-recipes) |
| 🐚 **Kryntal** | Командная оболочка Kryonux: Flow, Context, Recovery, запасной вариант `/bin/sh` | [kryntal/README.md](kryntal/README.ru.md) |
| 🗜️ **Stage 3** | Минимальный архив корневой файловой системы | `kryonux-stage3-amd64-0.0.5.tar.xz` |
| 💿 **Live ISO** | Загрузочный образ с установщиком, опубликован в Релизах | `kryonux-live-amd64-0.0.7.iso` |

## 🛡️ Особенности

- 🔒 **Усиленное ядро**: `kryonk` — ядро Linux 6.18 LTS с усиленной конфигурацией на основе рекомендаций KSPP и небольшой серией патчей Kryonux. Исходники берутся с kernel.org и проверяются PGP-подписью kernel.org, затем применяются серия патчей Kryonux, параметры KSPP и встроенные драйверы дисков и файловых систем, поэтому система загружается без initramfs, если не используется LUKS2
- 🧱 **Строгие настройки по умолчанию**: nftables с политикой `drop`, усиление sysctl, ограниченные входы и непривилегированный пользователь с `doas`
- 🔐 **Шифрование всего диска**: необязательный `LUKS2` с разблокировкой через `TPM2` и собственные образы UKI для `Secure Boot`
- 🖥️ **UEFI и Legacy BIOS** с `ext4` или `btrfs`, загрузка через `Limine`
- 🗂️ **Без systemd**: службы `OpenRC` и параметры сборки для каждого рецепта
- ♻️ **Безопасные обновления**: автоматические снимки `btrfs` перед `kpkg upgrade` и откат одной командой `kpkg rollback`
- ✍️ **Подписанные релизы**: артефакты проверяются через `minisign` ключом `docs/kryonux.pub`

## 🚀 Быстрый старт

> **Последние отдельные релизы:** Live ISO 0.0.7, Stage 3 0.0.5, ядро `kryonk` 0.0.7.

> **Статус:** Live ISO 0.0.7 опубликован в [Релизах](https://github.com/wh1laye/Kryonux/releases). Его также можно собрать из исходников скриптами из `tools/iso/` (точка входа `tools/mkiso.sh`). Требования: x86_64, 2 ГБ ОЗУ, 10 ГБ диска (20 ГБ для сборки пакетов), UEFI или Legacy BIOS.

1. Скачайте готовый образ из [Релизов](https://github.com/wh1laye/Kryonux/releases) или соберите из исходников (`bash tools/mkiso.sh`).
2. Когда бинарный образ будет опубликован, скачайте `kryonux-live-amd64-0.0.7.iso` вместе с файлами `.sha256` и `.minisig` и проверьте его:

```sh
sha256sum -c kryonux-live-amd64-0.0.7.iso.sha256
minisign -V -p docs/kryonux.pub -m kryonux-live-amd64-0.0.7.iso
```

3. Загрузитесь с ISO и запустите установщик:

```sh
doas kryonux-install
```

[Справочник](https://wh1laye.github.io/Kryonux/handbook/) также описывает ручную установку шаг за шагом.

### 🛟 Аварийное восстановление

Если система не загружается или обновление было прервано, загрузитесь с live ISO и выберите в меню Limine пункт **Kryonux Rescue / Recovery Mode** (или выполните `doas kryonux-rescue` в обычной live-сессии). Скрипт находит раздел Kryonux, монтирует подтома `@`, `@home` и `@snapshots` и раздел EFI в `/mnt/kryonux`, затем предлагает `kpkg rollback`, `kpkg doctor --fix`, ремонт Limine и chroot. Выход по `q` размонтирует всё, после чего выполните `reboot`. После неудачного `kpkg update` команда `kpkg self-rollback` возвращает прежний бинарник `kpkg`.

## 📦 kpkg

```sh
kpkg sync
kpkg search editor
kpkg info nano
kpkg install -a nano
kpkg upgrade
kpkg snapshots
kpkg rollback
kpkg lint hello-1.0.kpkg
kpkg install ./hello-1.0.kpkg
kpkg doctor
```

Формы записи пакета: `name`, `category/name`, `name@version`. Рецепты — обычные файлы `.kpkg`, см. [kpkg/RECIPES.ru.md](kpkg/RECIPES.ru.md). Все команды и параметры показывает `kpkg help`.

Чтобы установить `kpkg` в другой системе:

```sh
curl -fsSL https://raw.githubusercontent.com/wh1laye/Kryonux/main/kpkg/install.sh | sh
```

Overlays, кэш исходников, sandbox и откат описаны в [kpkg/README.ru.md](kpkg/README.ru.md) и [kpkg/CONFIG.ru.md](kpkg/CONFIG.ru.md); руководство по рецептам — [kpkg/RECIPES.ru.md](kpkg/RECIPES.ru.md).

### Файлы `.deb` и пакеты Arch

```sh
doas kpkg install ./file.deb
doas kpkg install ./file.pkg.tar.zst
```

`kpkg` распаковывает файл и ставит его своей обычной транзакцией, поэтому работают `list`, `files` и `remove`; пакет записывается как `foreign/имя`. Это есть в ветке main, в ISO 0.0.7 этого нет.

- Юниты systemd и SysV-скрипты не ставятся, скрипты пакета не запускаются; OpenRC-скрипт напишите свой
- Зависимости не скачиваются. Если не хватает `.so` или glibc слишком старая, установка отклоняется со списком
- Чужие файлы не перезаписываются, ядро, glibc и OpenRC заменить нельзя, suid-биты снимаются
- Подпись локального файла не проверяется: сверьте SHA256, который показывает `kpkg`, до подтверждения
- Библиотеки Debian переносятся из `/usr/lib/x86_64-linux-gnu` в `/usr/lib`

## 🐚 Kryntal

`kryntal` — оболочка входа для новых пользователей и пользователя установщика с безопасным запасным вариантом: `kryntal-login` запускает её, только если работает `kryntal -c true`, иначе запускается `/bin/sh` (`KRYNTAL_FORCE_SH=1`, `~/.kryntal-disable` и `/etc/kryntal-disable` отключают её намеренно; `root` остаётся на `/bin/sh`). Она добавляет:

- **Flow**: именованные сценарии команд, `flow run NAME` останавливается на первом неудачном шаге
- **Context**: профили проектов, задающие переменные внутри каталогов проекта (`context`)
- **Recovery**: подсказки после неудачной команды и `retry`, который спрашивает перед повторным запуском

Скрипты с шебангом уходят своему интерпретатору и никогда не получают подсказок. См. [kryntal/README.md](kryntal/README.ru.md).

## 🧠 Ядро

`kryonk` следует серии Linux 6.18 LTS с kernel.org, собирается с усиленной конфигурацией на основе рекомендаций KSPP и добавляет патчи Kryonux: проверки целостности при загрузке, о которых сообщает `/proc/kryonk`, и односторонний sysctl `kernel.kryonk.lock`. Это меры усиления, а не гарантия безопасности: `kryonk` не проходило независимый аудит, и проект не утверждает, что он безопаснее других дистрибутивов. Список патчей, переменные сборки и настройку подписи в CI см. в [tools/kernel/README.md](tools/kernel/README.ru.md).

## 🗺️ Структура репозитория

| Путь | Содержимое |
| :--- | :--- |
| `kpkg/` | Исходники менеджера пакетов, конфигурация и установщик |
| `kryntal/` | Исходники оболочки Kryntal, темы, установщик и тесты |
| `tools/` | Скрипты сборки stage 3, ISO и ядра, тесты, SQL форума |
| `tools/kernel/` | Серия патчей `kryonk`, конфигурация, проверки загрузки и [README](tools/kernel/README.ru.md) |
| `docs/` | Исходники сайта (русский и английский) |
| `.github/` | Рабочие процессы CI, шаблоны issue и pull request |

## 🏗️ Конвейер сборки

1. 🧠 **kryonk**: дерево Linux 6.18 LTS с kernel.org с серией патчей Kryonux, проверка загрузки в QEMU
2. 🗜️ **Stage 3**: минимальная корневая файловая система, только набор компиляции, базовые утилиты и `kpkg` 0.0.1, собирается `kpkg` внутри chroot
3. 💿 **Live ISO 0.0.1**: stage 3, собранный `kpkg` 0.0.1, ядро `kryonk` и `Limine`, проверяется запуском и пробной установкой в QEMU
4. ✍️ **Подпись**: каждый артефакт получает файл `sha256` и подпись `minisign`

## 🌐 Сайт

Сайт статический и находится в `docs/`.

- 🔗 https://wh1laye.github.io/Kryonux/
- 🔗 https://kryonux.pages.dev/

Проверки сайта запускаются командой `node tools/test-site.js`.

## 🧪 Тесты

```sh
bash tools/test-kpkg.sh        # менеджер пакетов, рецепты, контрольные суммы
bash tools/test-iso.sh         # ISO, установщик, версии, список stage 3
bash tools/test-stage3-gate.sh # правила stage 3
bash tools/test-kernel-patches.sh # серия патчей ядра на последнем 6.18
make -C kryntal check          # оболочка Kryntal
node tools/test-site.js        # сайт
```

У дерева рецептов есть свои проверки в [kpkg-recipes](https://github.com/wh1laye/kpkg-recipes).

## ⚠️ Известные проблемы

- Secure Boot со своими ключами, подписанный UKI и LUKS2 с TPM2 не проверены на реальном оборудовании
- AppArmor встроен в ядро, профили не поставляются
- Снимки `kpkg` и `kpkg rollback` требуют btrfs; на ext4 используйте резервные копии
- Контроллеры накопителей, кроме SATA, NVMe, virtio и USB, могут потребовать собственного ядра
- `kryonk` не проходило независимый аудит

## 🖥️ Поддерживаемое оборудование

| Параметр | Статус |
| :--- | :--- |
| Процессор | любой `x86_64`, один образ для всех |
| Загрузка | UEFI и Legacy BIOS (диски до 2 ТБ в BIOS) |
| Диски | SATA, NVMe, virtio, USB-накопители; `ext4` и `btrfs` |
| Сеть | проводная DHCP, Wi-Fi через `iwctl` |
| Проверено | Ryzen 7 5700X, Radeon RX 9060 XT, SATA: работает |
| Остальное | `Untested` или `Known Issues`, см. [матрицу совместимости](https://wh1laye.github.io/Kryonux/hardware/) |

Добавьте своё оборудование на [странице оборудования](https://wh1laye.github.io/Kryonux/hardware/).

## 🤝 Участие в проекте

Вклад приветствуется: отчёты об ошибках, рецепты, улучшения ядра и `kpkg`. Сначала прочитайте [CONTRIBUTING.ru.md](CONTRIBUTING.ru.md). Об уязвимостях сообщайте приватно, как описано в [SECURITY.ru.md](SECURITY.ru.md). Причины сбоев сборки собраны в [TROUBLESHOOTING.ru.md](TROUBLESHOOTING.ru.md).

## 📜 Лицензия

Copyright © 2026 The Kryonux Project. Распространяется по [GNU General Public License v3.0](LICENSE).

Названия «Kryonux», «kryonk» и «kpkg» и официальный логотип-кристалл Kryonux — идентификаторы The Kryonux Project. Изменённые форки и неофициальные сборки, распространяемые публично, должны использовать другое название и логотип. Подробности в [NOTICE](NOTICE).

## ❤️ Поддержать проект

<a href="https://nowpayments.io/donation?api_key=1fb8d9d7-88e2-48db-b923-17868a27790e" target="_blank" rel="noreferrer noopener">
  <img src="https://nowpayments.io/images/embeds/donation-button-black.svg" alt="Кнопка пожертвования в криптовалюте от NOWPayments" width="220">
</a>

---

<div align="center">

📝 История релизов — в [CHANGELOG](CHANGELOG.md).

</div>
