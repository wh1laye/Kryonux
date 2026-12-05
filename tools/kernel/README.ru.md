🌐 [English](README.md) · [Русский](README.ru.md)

# 🧠 kryonk

`kryonk` — форк ядра Linux 6.18 LTS в Kryonux. Это не отдельное дерево: сборка скачивает свежий релиз `linux-6.18.y` с kernel.org, проверяет его PGP-подпись, применяет серию патчей Kryonux и собирает ядро с усиленным `kryonk.config`.

## 🔧 Серия патчей

Серия лежит в `patches/` и перечислена в `patches/series`. Патчи применяются по порядку через `patch -p1`.

| Патч | Что делает |
| :--- | :--- |
| `0001-security-add-kryonk-guard.patch` | Добавляет `security/kryonk`. При загрузке выставляет `kptr_restrict=2`, `dmesg_restrict=1` и `panic_on_oops=1` и создаёт `/proc/kryonk`. Загрузка с `kryonk.guard=0` отключает защиту |
| `0002-security-kryonk-add-lock-sysctl.patch` | Добавляет односторонний sysctl `kernel.kryonk.lock`. Запись `1` повторно выставляет значения защиты под мьютексом. После этого любая запись завершается ошибкой `EPERM`, в том числе при гонке нескольких писателей |
| `0003-security-kryonk-report-lock-state.patch` | Показывает состояние блокировки в `/proc/kryonk` |

Используйте после загрузки, например в конце init-последовательности:

```sh
sysctl -w kernel.kryonk.lock=1
cat /proc/kryonk
```

Помимо патчей, `kryonk-source.sh` подключает `security/kryonk` к сборке ядра и меняет несколько значений по умолчанию (`kptr_restrict`, доли «грязных» страниц, swappiness). В строгом режиме (`STRICT=1`) сборка завершается ошибкой, если одна из этих правок не применилась.

## ⚙️ Конфигурация

`kryonk.config` накладывается поверх `x86_64_defconfig`. Он включает харденинг в духе KSPP, подписанные модули, Landlock, Yama и AppArmor и отключает рискованные устаревшие интерфейсы: `kexec`, гибернацию, `/proc/kcore` и `TIOCSTI`.

## 🏗️ Сборка

```sh
bash tools/kernel/build-kryonk.sh
```

Полезные переменные:

| Переменная | Значение |
| :--- | :--- |
| `KERNEL_SERIES` | Серия ядра, за которой следить, по умолчанию `6.18` |
| `KVER` | Точная версия, по умолчанию последняя в серии |
| `KRYONK_VER` | Версия `kryonk`, по умолчанию `0.0.1` |
| `MARCH` | Уровень CPU, например `x86-64-v3` |
| `STRICT` | `1` завершает сборку ошибкой при незакреплённых исходниках и не применившихся значениях по умолчанию |
| `MINISIGN_KEY` | Путь к файлу секретного ключа minisign или текст ключа для подписи артефактов |
| `MINISIGN_PASSWORD` | Пароль ключа, пустой для ключа без пароля |

Закрепить релиз можно через `tools/kernel/pin-kernel.sh`.

## 🔎 Проверки

| Скрипт | Что проверяет |
| :--- | :--- |
| `boot-check.sh vmlinuz [version]` | загружает ядро в QEMU и проверяет `/proc/kryonk` |
| `userspace-check.sh vmlinuz [version] [kryonk version]` | запускает проверки пользовательского пространства в QEMU с тестовым initramfs, собранным `mkcpio.py` |
| `userspace-init.sh`, `userspace-verdict.sh` | init-скрипт этого образа и вердикт по его выводу |
| `pin-kernel.sh` | закрепляет релиз ядра |

## 🧪 Тесты

`tools/test-kernel-patches.sh` скачивает свежее ядро серии, проверяет PGP-подпись, применяет всю серию и проверяет результат.

## ✍️ Подпись в CI

Workflow `kryonk` подписывает каждый артефакт. Добавьте секрет репозитория `MINISIGN_KEY` с полным содержимым файла секретного ключа minisign. Для ключа с паролем добавьте также `MINISIGN_PASSWORD`. Ключ без пароля создаётся командой `minisign -G -W`.
