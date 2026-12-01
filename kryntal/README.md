# 🐚 Kryntal

Kryntal is the Kryonux command shell. This is stage 1.1 of 6: a source build, an interactive read-eval-print loop, the config reader and the language engine.

## Platforms

- Linux `x86_64`
- Linux ARM64 (`aarch64`)

Kryntal is built from source only. The build refuses any other target.

## Build and install

```sh
make -C kryntal
make -C kryntal check
./kryntal/install.sh
./kryntal/uninstall.sh
```

`install.sh` builds the sources and installs `kryntal` to `/usr/local` as root or to `~/.local` otherwise. Use `--prefix DIR` and `--destdir DIR` to change that. `uninstall.sh --purge` also removes `~/.config/kryntal`.

Requirements: a C compiler with C17 support (`gcc` or `clang`), `make` and `install`. Nothing else is needed.

## Language

The interface, prompts and messages are English (`en`) by default. Russian (`ru`) is available. The first match wins:

1. `--lang en|ru`
2. `KRYNTAL_LANG=en|ru`
3. `lang = en|ru` in the config file
4. `en`

An unsupported value is reported and ignored. The `lang` built-in switches the language for the current session.

## Config

The file is `~/.config/kryntal/config` (`$XDG_CONFIG_HOME/kryntal/config` when set; `KRYNTAL_CONFIG` selects another file). The format is `key = value`; empty lines and lines starting with `#` or `;` are skipped, and values may be quoted.

| Key | Values | Default |
| :--- | :--- | :--- |
| `lang` | `en`, `ru` | `en` |
| `prompt` | text up to 127 bytes | `kryntal> ` |

A prompt with trailing spaces needs quotes: `prompt = "kryntal> "`. See `config.example`.

## Shell

Built-ins: `help`, `exit [CODE]`, `cd [DIR|-]`, `pwd`, `echo [-n]`, `lang [en|ru]`, `config` and `version`. Any other command is started as an external program through `PATH`. Words support `'single'` and `"double"` quotes and `\` escapes; `#` starts a comment. `Ctrl+C` returns to the prompt and `Ctrl+D` leaves the shell. The exit status of the last command is kept and returned by `exit`.

Options: `-c COMMAND`, `--lang LANG`, `-V`, `-h`.

## Adding a message

Every message lives once in `messages.h` with both translations, so a missing translation is a compile error.
