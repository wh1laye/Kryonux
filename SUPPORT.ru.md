🌐 [English](SUPPORT.md) · [Русский](SUPPORT.ru.md)

# Поддержка Kryonux

## Где получить помощь

Если вам нужна помощь с Kryonux, воспользуйтесь одним из ресурсов:

- **Сайт:** https://wh1laye.github.io/Kryonux/
- **Справочник:** https://wh1laye.github.io/Kryonux/handbook/
- **Форум сообщества:** https://wh1laye.github.io/Kryonux/forum/
- **GitHub Issues:** https://github.com/wh1laye/Kryonux/issues

## Сообщения об ошибках

Если вы столкнулись с ошибкой, откройте GitHub Issue.

Укажите:
- Версию Kryonux.
- Оборудование и архитектуру.
- Шаги воспроизведения проблемы.
- Сообщения об ошибках или журналы.

## Версионирование

Релизы нумеруются `MAJOR.MINOR.PATCH` и помечаются тегами `MAJOR.MINOR.PATCH` (live ISO), `kryonk-VERSION` (ядро) и `base-VERSION` (stage 3). У каждого компонента свой номер, `kpkg` имеет версию `0.0.1`. Артефакты называются `kryonux-live-amd64-VERSION.iso`, `kryonux-stage3-amd64-VERSION.tar.xz` и `kryonk-VERSION`, у каждого есть файл `.sha256` и подпись `.minisig`. Каждое изменение записывается в [CHANGELOG.md](CHANGELOG.md). Поддерживается только самый новый релиз.

## Обновление между релизами

1. Прочитайте записи [CHANGELOG.md](CHANGELOG.md) после вашей версии
2. `doas kpkg sync`, затем `doas kpkg upgrade` (сначала делается снимок btrfs)
3. Если что-то сломалось, выполните `doas kpkg rollback` или загрузитесь с live ISO и запустите `doas kryonux-rescue`
4. Проверьте состояние командой `doas kpkg doctor`

## Шаблон отчёта об ошибке

Используйте форму **Bug report** в issue. Текстовый вариант:

```text
Version: 0.0.7 (ISO, stage 3 or kryonk)
Hardware and boot mode: model, UEFI or BIOS
Steps to reproduce: exact commands from a fresh boot
Expected and actual result: command output
Logs: kpkg doctor output, last log lines
```

## Проблемы безопасности

Пожалуйста, не сообщайте об уязвимостях публично.

Следуйте инструкциям в [SECURITY.ru.md](SECURITY.ru.md).

## Правила сообщества

Будьте вежливы, задавая вопросы и помогая другим пользователям.

Перед участием прочитайте наш [Кодекс поведения](CODE_OF_CONDUCT.ru.md).

## Прежде чем просить о помощи

Сначала проверьте справочник и существующие issue. Это помогает избежать дублирующих сообщений и упрощает поиск решений.
