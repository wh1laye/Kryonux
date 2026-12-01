# 🐚 Kryntal

Kryntal is the Kryonux command shell. This is stage 1.2A of 6: a source build, an interactive read-eval-print loop, the config reader, the language engine, a command line parser with variable expansion, pipes, redirects, command chains and the environment built-ins.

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

Built-ins: `help`, `exit [CODE]`, `cd [DIR|-]`, `pwd`, `export [NAME[=VALUE]...]`, `unset NAME...`, `env`, `echo [-n]`, `lang [en|ru]`, `config` and `version`. Any other command is started as an external program through `PATH`. `env` with arguments runs the external `env`. `Ctrl+C` returns to the prompt and `Ctrl+D` leaves the shell. The exit status of the last command is kept and returned by `exit`.

Options: `-c COMMAND`, `--lang LANG`, `-V`, `-h`.

### Words and quoting

- `'single'` quotes keep every character as it is
- `"double"` quotes keep everything except `$` expansion and the escapes `\$`, `\"`, `\\` and ``\` ``
- a `\` outside quotes escapes the next character
- `#` at the start of a word starts a comment
- `~` and `~/path` at the start of a word expand to `$HOME`
- an unterminated quote is a syntax error (status 2)

### Variables

- `$VAR` and `${VAR}` expand a variable; an unset variable is empty
- `$?` is the status of the last pipeline and `$$` is the shell process id
- an unquoted expansion is split on spaces, tabs and newlines; a quoted one is not
- `NAME=value` sets a shell variable that children do not see; `export NAME` or `export NAME=value` passes it to children
- `NAME=value command` sets the variable for that command only
- `unset NAME` removes a variable; `export` without arguments lists the exported variables
- `${` without a closing `}` or with an invalid name is reported as a bad substitution

### Pipes, redirects and chains

| Syntax | Meaning |
| :--- | :--- |
| `a \| b` | the output of `a` is the input of `b`; the status is the status of the last command |
| `> FILE`, `>> FILE` | write or append the standard output |
| `< FILE` | read the standard input |
| `N> FILE`, `N>> FILE`, `N< FILE` | the same for descriptor `N` (0 to 255), for example `2> err.log` |
| `N>&M` | make descriptor `N` a copy of `M`, for example `2>&1`; redirects apply from left to right |
| `a ; b` | run `b` after `a` |
| `a && b` | run `b` only if `a` succeeded |
| `a \|\| b` | run `b` only if `a` failed |

Built-ins work in a pipe and with redirects; in a pipe stage they run in a child process, so `cd`, `export` and `unset` there do not change the shell. A target that expands to nothing or to several words is an ambiguous redirect. Background jobs (`&`), here documents (`<<`) and file name patterns are not part of this stage.

## Adding a message

Every message lives once in `messages.h` with both translations, so a missing translation is a compile error.
