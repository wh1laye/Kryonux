🌐 [English](SUPPORT.md) · [Русский](SUPPORT.ru.md)

# Kryonux Support

## Getting Help

If you need help with Kryonux, use one of the following resources:

- **Website:** https://wh1laye.github.io/Kryonux/
- **Handbook:** https://wh1laye.github.io/Kryonux/handbook/en/
- **Community Forum:** https://wh1laye.github.io/Kryonux/forum/
- **GitHub Issues:** https://github.com/wh1laye/Kryonux/issues

## Reporting Bugs

If you encounter a bug, please open a GitHub Issue.

Include:
- Kryonux version.
- Hardware and architecture.
- Steps to reproduce the problem.
- Relevant error messages or logs.

## Versioning

Releases are numbered `MAJOR.MINOR.PATCH` and tagged `MAJOR.MINOR.PATCH` (live ISO), `kryonk-VERSION` (kernel) and `base-VERSION` (stage 3). Each component has its own number; `kpkg` is `0.0.1`. Artifacts are named `kryonux-live-amd64-VERSION.iso`, `kryonux-stage3-amd64-VERSION.tar.xz` and `kryonk-VERSION`, each with a `.sha256` file and a `.minisig` signature. Every change is recorded in [CHANGELOG.md](CHANGELOG.md). Only the newest release is supported.

## Updating Between Releases

1. Read the [CHANGELOG.md](CHANGELOG.md) entries since your version
2. `doas kpkg sync`, then `doas kpkg upgrade` (a btrfs snapshot is taken first)
3. If something breaks, `doas kpkg rollback`, or boot the live ISO and run `doas kryonux-rescue`
4. Check the state with `doas kpkg doctor`

## Bug Report Template

Use the **Bug report** issue form. Plain text version:

```text
Version: 0.0.7 (ISO, stage 3 or kryonk)
Hardware and boot mode: model, UEFI or BIOS
Steps to reproduce: exact commands from a fresh boot
Expected and actual result: command output
Logs: kpkg doctor output, last log lines
```

## Security Issues

Please do not report security vulnerabilities publicly.

Follow the instructions in [SECURITY.md](SECURITY.md).

## Community Guidelines

Please be respectful when asking questions and helping other users.

Read our [Code of Conduct](CODE_OF_CONDUCT.md) before participating.

## Before Asking for Help

Please check the handbook and existing issues first. This helps avoid duplicate reports and makes it easier to find solutions.
