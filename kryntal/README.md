🌐 [English](README.md) · [Русский](README.ru.md)

# 🐚 Kryntal

Kryntal is the Kryonux command shell. All stages are done (6 of 6): a source build, an interactive read-eval-print loop, the config reader, the language engine, a command line parser with variable expansion, pipes, redirects, command chains, the environment built-ins, aliases, functions, script mode with POSIX and Bash hand-off, a persistent command history and an interactive line editor with incremental history search, live syntax highlighting, `Tab` completion, history suggestions, a live Git indicator in the prompt, colour themes, named flows and project contexts.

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

`install.sh` builds the sources and installs `kryntal` to `/usr/local` as root or to `~/.local` otherwise. Use `--prefix DIR` and `--destdir DIR` to change that. `uninstall.sh --purge` also removes `~/.config/kryntal` (config, history and your own themes). The ready-made themes are installed to `PREFIX/share/kryntal/themes`.

Requirements: a C compiler with C17 support (`gcc` or `clang`), `make` and `install`. Nothing else is needed; the Git indicator uses `git` when it is installed and is empty otherwise.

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
| `prompt` | prompt format, up to 255 bytes (see [Prompt](#prompt)) | `%{dir}%d%{/}%g%s%T %{state}%p%{/} ` |
| `theme` | name of a colour theme (see [Themes](#themes)) | none |
| `highlight` | `on` or `off` (also `yes`, `no`, `true`, `false`, `1`, `0`) | `on` |
| `suggest` | `on` or `off` (same values) | `on` |
| `context` | `on` or `off`: pick a project profile from the directory automatically | `on` |
| `recovery` | `on` or `off`: hints after failed commands (see [Recovery](#recovery)) | `on` |

A value with trailing spaces needs quotes: `prompt = "kryntal> "`. See `config.example`. Prompt keys are listed in [Prompt](#prompt).

The config file can also define aliases and functions, which are loaded for interactive sessions, `-c` and commands read from standard input (a script file does not load them, so scripts behave the same for every user):

```
alias ll = "ls -l"
alias gs='git status'

fn up() {
	cd ..
}
mkcd() { mkdir -p "$1" && cd "$1"; }
```

`alias NAME = VALUE` (or `alias NAME=VALUE`) defines an alias; `fn NAME() { ... }`, `fn NAME { ... }`, `function NAME { ... }` and `NAME() { ... }` define a function, and the body may span several lines. Only definitions are read from the config, nothing is executed at start. An invalid alias line or an unfinished function is reported with its line number and skipped.

## Prompt

`prompt` is a format string: plain text plus `%` tokens. It is rendered again before every line, so the directory, the exit code and the duration always describe the last command. Without any `%` token the text is printed as it is, so `prompt = "kryntal> "` still works. A bad token or colour makes the line invalid: it is reported with its line number and the default is kept. `prompt` (with `-c` for colours) prints the rendered prompt, and `config` lists every value.

| Token | Meaning |
| :--- | :--- |
| `%d` | current directory, `$HOME` as `~`, shortened to `dir_max` columns |
| `%D` | full current directory, never shortened |
| `%u`, `%h` | user and host name (host up to the first dot), coloured with the `user` and `host` roles |
| `%t` | time as `HH:MM`, coloured with the `time` role |
| `%s` | status segment: separator and `status_error` plus the exit code after a failure (`rc=1`); `status_ok` after success (empty by default) |
| `%T` | duration segment: separator and the run time of the last command, only when it took at least `duration_min` ms |
| `%e`, `%r` | exit code and run time of the last command, always printed |
| `%g` | Git segment: separator, branch and the change indicators (see [Git](#git)); empty outside a repository |
| `%G` | only the Git change indicators |
| `%b` | only the branch name, never coloured |
| `%p` | prompt symbol |
| `%\|` | the separator |
| `%%` | a percent sign |
| `%{COLOR}` | start a colour, `%{/}` or `%{reset}` ends it |

Run times read `850ms`, `3.2s`, `42s`, `2m05s`, `1h02m` and `1d03h`. Control characters in directory, user and host names are shown as `?`, so a hostile directory name cannot inject escape sequences.

Colours are written as roles, names or specs and are joined with `+`: `%{dir}`, `%{state}` (green after success, red after a failure), `%{red}`, `%{bright_cyan}`, `%{gray}`, `%{208}` (256 colours), `%{#ff8800}` (truecolor), `%{bold+red}`, `%{on_blue}` for a background, plus `dim`, `italic`, `underline`, `reverse` and `none`. Roles are `dir`, `ok`, `err`, `time`, `user`, `host`, `sep`, `dur`, `git`, `git_dirty`, `git_staged` and `git_untracked`. Colours are dropped when `NO_COLOR` is set, `TERM` is empty or `dumb`, or the output is not a terminal.

| Key | Values | Default |
| :--- | :--- | :--- |
| `prompt_cont` | format of the continuation prompt | `> ` |
| `palette` | `default`, `solarized`, `nord`, `dracula`, `mono`, `none` | `default` |
| `color_dir`, `color_ok`, `color_err`, `color_time`, `color_user`, `color_host`, `color_sep`, `color_dur`, `color_git`, `color_git_dirty`, `color_git_staged`, `color_git_untracked` | a colour spec; overrides the theme and the palette for one role | from the theme or palette |
| `symbol` | text up to 31 bytes | `>` |
| `symbol_error` | symbol after a failed command, empty keeps `symbol` | empty |
| `symbol_root` | symbol for root, empty keeps `symbol` | `#` |
| `separator` | text between segments | one space |
| `status_ok`, `status_error` | text before the exit code or shown after success | empty, `rc=` |
| `duration_min` | milliseconds, `0` shows every duration | `1000` |
| `dir_max` | columns, `0` turns shortening off, otherwise at least 8 | `40` |
| `dir_keep` | trailing components that are kept | `2` |
| `dir_style` | `truncate` (`~/.../src/kryntal`) or `fish` (`~/p/k/src/kryntal`) | `truncate` |
| `dir_ellipsis` | text for the omitted part | `...` |

A long path is shortened by components first. `truncate` keeps `~` or `/`, the ellipsis and the last `dir_keep` components, then fewer, and as the last step cuts a single huge component from the left; counting is in characters, so UTF-8 names are safe. `fish` shortens the leading components to their first character (a dot stays with it) and falls back to `truncate` when that is still too long.

```
palette = nord
prompt = "%u@%h %{dir}%d%{/}%s%T %{state}%p%{/} "
symbol = "λ"
symbol_error = "✗"
status_error = "✘ "
separator = " · "
dir_max = 32
dir_style = fish
duration_min = 2000
```

## Git

`%g` shows the current branch and what changed in the working tree, and is rendered again before every line, so it is always live. Outside a Git repository it is empty and costs only a few `stat` calls. Inside one, the branch comes from `HEAD` and the indicators from one `git status --porcelain=v2` run with a timeout; linked worktrees, submodules, a repository without commits and a detached `HEAD` (shown as `@` and the short hash) work too.

```
~/src/kryntal main +*?
```

| Indicator | Meaning | Key | Default |
| :--- | :--- | :--- | :--- |
| staged | changes added to the index | `git_staged` | `+` |
| dirty | unstaged changes to tracked files, deletions and merge conflicts | `git_dirty` | `*` |
| untracked | files Git does not know yet | `git_untracked` | `?` |
| clean | nothing changed, shown only when set | `git_clean` | empty |

An empty symbol hides that indicator; an empty `git_untracked` also stops Git from scanning for untracked files, which is the cheapest way to speed up a huge repository.

| Key | Values | Default |
| :--- | :--- | :--- |
| `git` | `on` or `off` (also `yes`, `no`, `true`, `false`, `1`, `0`) | `on` |
| `git_timeout` | milliseconds to wait for `git status`, 20 to 10000; on timeout only the branch is shown | `500` |
| `git_max` | columns for the branch name, `0` turns shortening off, otherwise at least 4; cut with `dir_ellipsis` | `24` |
| `git_prefix` | text before the branch name, up to 31 bytes | empty |
| `git_staged`, `git_dirty`, `git_untracked`, `git_clean` | indicator text, up to 31 bytes | `+`, `*`, `?`, empty |

Colours come from the roles `git` (prefix and branch), `git_staged`, `git_dirty`, `git_untracked` and `ok` (the clean mark). Kryntal never runs hooks or helper programs from the repository: `git` is started with `core.fsmonitor=false`, without optional locks, without a terminal prompt and with `/dev/null` as input, so entering an untrusted repository cannot run its code through the prompt. A missing `git` binary only removes the indicators.

```
prompt = "%u@%h %{dir}%d%{/}%g%s%T %{state}%p%{/} "
git_prefix = "on "
git_dirty = "!"
git_clean = "="
```

## Themes

A theme is a small file with colour roles. Themes are looked up by name, so `theme = ocean` reads `ocean.theme` from the first of these places:

1. `~/.config/kryntal/themes/` (`$XDG_CONFIG_HOME/kryntal/themes/` when set; `KRYNTAL_THEMES` selects another directory)
2. `PREFIX/share/kryntal/themes/`, where `install.sh` puts the ready-made themes
3. the built-in palettes `default`, `solarized`, `nord`, `dracula`, `mono` and `none`

Your own file wins over a system file and over a built-in palette of the same name. To change a ready-made theme, copy it into your themes directory and edit the copy.

A theme file uses the config syntax (`key = value`, `#` and `;` start a comment, values may be quoted) with two kinds of keys: `color_ROLE` for every role (`dir`, `ok`, `err`, `time`, `user`, `host`, `sep`, `dur`, `git`, `git_dirty`, `git_staged`, `git_untracked`) and optionally `palette` as the base for the roles the file does not set:

```
palette = nord
color_dir = bold+#88c0d0
color_git = "#b48ead"
color_git_dirty = bold+red
```

A colour is any spec from the Prompt section. The order of strength is: `color_ROLE` in the config, then the theme, then the base palette. The base palette is the `palette` of the config when it is set there, otherwise the one of the theme, otherwise `default`. Problems are reported with the theme file name and line number, bad lines are skipped and the rest of the file still applies; an unknown theme name or one with a path in it is reported with the config line and ignored.

Ready-made themes: `catppuccin`, `forest`, `gruvbox`, `high-contrast`, `light` (for light backgrounds), `monokai`, `ocean`, `one-dark`, `sunset` and `tokyo-night`.

The built-in `theme` lists every theme with its source (built-in, system or user) and marks the active one with `*`; `theme NAME` switches the theme for the current session only, and `Tab` completes theme names. `config` shows the active theme.

## Shell

Built-ins: `help`, `exit [CODE]`, `cd [DIR|-]`, `pwd`, `export [NAME[=VALUE]...]`, `unset [-v|-f] NAME...`, `env`, `alias`, `unalias`, `return`, `local`, `:`, `command`, `builtin`, `echo [-n]`, `lang [en|ru]`, `config`, `history [N|clear]`, `prompt [-c]`, `theme [NAME]`, `version`, `type NAME...`, `source FILE`, `logout`, `reboot`, `poweroff`, `halt`, `suspend` and `hibernate`. Any other command is started as an external program through `PATH`. `env` with arguments runs the external `env`. `Ctrl+C` returns to the prompt and `Ctrl+D` on an empty line leaves the shell. The exit status of the last command is kept and returned by `exit`.

Options: `-c COMMAND [NAME [ARGS...]]`, `--lang LANG`, `-V`, `-h`, and `SCRIPT [ARGS...]` (see Scripts). `--` ends the options.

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

### Aliases

- `alias NAME=VALUE` defines an alias, `alias NAME` prints one, `alias` or `alias -p` lists all of them sorted as `alias NAME='VALUE'`; `unalias NAME...` removes aliases and `unalias -a` removes all
- an alias is replaced only when it is the first word of a command: at the start of a line and after `|`, `&&`, `||` and `;` (and after variable assignments)
- an alias never expands itself and a loop of aliases stops after one pass; a quoted word (`\ls`, `'ls'`) is not expanded
- an alias value that ends with a blank or `;` also lets the next word be checked
- an alias takes effect from the next line, so define it on its own line (the same rule as in Bash)
- alias names may not contain blanks, quotes or any of `| & ; < > ( ) $ ` \ = / # ~ * ? [ ] { }`

### Functions

- definitions: `name() { cmd; cmd; }`, `fn name() { ... }`, `fn name { ... }`, `function name { ... }`; the opening brace may be on the next line and a body may span many lines, in the shell and in scripts; `}` closes a body only when it is a word at the start of a command, so quoted braces, `${VAR}` and comments are safe
- a definition may follow other commands on a line (`cd /; f() { :; }; f`); only `;` or the end of the line may follow the closing brace
- a function is called like a command: in a pipe, with redirects and with `NAME=value f` prefix assignments; it takes priority over a built-in of the same name, and `builtin NAME` or `command NAME` skips the function
- parameters: `$1` to `$9` and `${10}`, `$#`, `$*`, `$@`, and `"$@"` keeps one word per parameter; `$0` is the shell or script name
- `return [CODE]` leaves a function (without a code it keeps the last status), `local NAME[=VALUE]` makes a variable that is restored when the function ends, `unset -f NAME` removes a function
- nesting is limited to 200 calls
- not part of this stage: `if`, `for`, `while`, `case`, `[[ ]]`, `$(...)` and `${VAR:-x}`; use a POSIX or Bash script for those

### Scripts

`kryntal SCRIPT [ARGS...]` reads the first line of `SCRIPT`:

| First line or name | What runs it |
| :--- | :--- |
| `#!/bin/sh`, `#!/bin/bash`, `#!/usr/bin/env bash`, any other `#!INTERPRETER [ARG]` | that interpreter, started as the kernel would start it (`INTERPRETER [ARG] SCRIPT ARGS...`) |
| `#!/usr/bin/env kryntal`, `#!/path/to/kryntal` | Kryntal |
| a shebang that points back at the running Kryntal binary | Kryntal (no loop) |
| no shebang, name ends with `.sh` | `/bin/sh` |
| no shebang, name ends with `.bash` | `/bin/bash` |
| no shebang, any other name | Kryntal |

A script is handed over before the config file is read, so no Kryntal message or alias touches a POSIX or Bash script, and its exit status, standard input and environment pass through unchanged. A missing interpreter gives `bad interpreter` and status 127 (126 when it cannot be run), a missing script gives 127 and an unreadable one 126, and a binary file is refused with 126.

Scripts started from the shell as commands (`./deploy.sh`) are executed by the system as before: the kernel honours the shebang, and a file without one falls back to `/bin/sh`, so existing system scripts are not affected. `kryntal -c COMMAND NAME ARGS...` sets `$0` to `NAME` and `$1...` to `ARGS`.

A Kryntal script uses the same syntax as the shell: one command per line, functions, `exit CODE`, `$1...` for the arguments and `#` comments. Its exit status is the status of the last command.

### History and line editing

Every command line you run in an interactive session is appended to `~/.config/kryntal/history` (`$XDG_CONFIG_HOME/kryntal/history` when set; `KRYNTAL_HISTORY` selects another file). Scripts, `-c COMMAND` and commands read from a pipe are never recorded. The directory is created with mode `0700` and the file with `0600`.

The file has one entry per line with four tab separated fields: the start time (Unix seconds), the duration in milliseconds, the exit status and the command. Backslash, newline, tab and carriage return inside a command are written as `\\`, `\n`, `\t` and `\r`, so a multi-line function definition is one entry. An entry is written after the command finishes, so `history` does not list itself until the next command, and a failed write is reported once per session. Lines that do not parse are skipped, blank lines are not recorded, and when the file grows past 10000 entries it is cut to the newest 10000 when an interactive session starts.

| Command | Result |
| :--- | :--- |
| `history` | all entries as `NUMBER  DATE TIME  rc=STATUS  DURATION  COMMAND`; the duration reads `12ms`, `1.5s`, `1m05s` or `1h02m` and the time is local |
| `history N` | the last `N` entries with their real numbers |
| `history clear` | empties the file and the session list; the `history clear` command itself is not recorded |

`history` reads the file each time, so it also shows what other sessions wrote. A usage error gives status 2.

In a terminal (`TERM` set and not `dumb`) the prompt uses a built-in line editor; without one, input is read line by line as before and is still recorded.

| Key | Action |
| :--- | :--- |
| `Left`, `Right`, `Ctrl+B`, `Ctrl+F` | move by one character (UTF-8 aware); at the end of the line `Right` and `Ctrl+F` accept the history suggestion |
| `Ctrl+Left`, `Ctrl+Right`, `Alt+B`, `Alt+F` | move by one word; at the end of the line `Ctrl+Right` and `Alt+F` accept one word of the suggestion |
| `Tab` | complete the word under the cursor (see below) |
| `Home`, `End`, `Ctrl+A`, `Ctrl+E` | go to the start or the end of the line |
| `Backspace`, `Delete`, `Ctrl+D` | delete a character (`Ctrl+D` on an empty line leaves the shell) |
| `Ctrl+K`, `Ctrl+U`, `Ctrl+W`, `Ctrl+Y` | cut to the end, cut to the start, cut the previous word, paste |
| `Up`, `Down`, `Ctrl+P`, `Ctrl+N` | browse the history; the line you were typing comes back after the newest entry |
| `Ctrl+L` | clear the screen |
| `Ctrl+C` | drop the current line |
| `Ctrl+R` | incremental reverse history search |

Long lines wrap and are redrawn correctly. In the search, the prompt reads `(reverse-i-search)`TEXT': MATCH` and the first match is the newest entry that contains `TEXT`:

- typing extends `TEXT` and `Backspace` shortens it; `Ctrl+R` again jumps to the next older entry with a different command line, and `Ctrl+S` goes forward again; `Ctrl+R` on an empty search reuses the previous search text
- when nothing matches the prompt reads `(failed reverse-i-search)` and the last match stays on the line
- `Enter` runs the match; any editing or arrow key puts the match on the line and acts on it, with the cursor at the start of the matched text
- `Esc`, `Ctrl+G` and `Ctrl+C` leave the search and keep the line as it was

The search and `Up` / `Down` skip entries that contain a newline or another control character (such as a multi-line function); `history` still lists them. The search is case sensitive.

### Syntax highlighting

While you type, the line is coloured in real time (`highlight = off` in the config or a non-empty `NO_COLOR` turns it off):

| Part | Colour |
| :--- | :--- |
| built-in command, `fn`, `function`, `{`, `}` | bold green |
| external program found in `PATH` (or an executable path) | green |
| alias | bold cyan |
| function (also the name in a definition) | bold magenta |
| command that does not exist | red |
| flag such as `-f` or `--flag` | cyan |
| `'text'`, `"text"` | yellow |
| `$VAR`, `${VAR}`, `$?` | blue |
| an argument or redirect target that exists as a path | underlined |
| `\|`, `&&`, `\|\|`, `;`, `<`, `>`, `>>`, `2>&1` | magenta |
| `# comment` | grey |

The command word is checked as you type, so it stays red until the name is complete. A command word that contains `$` is not checked. Aliases are looked up in command position, functions before built-ins, and `PATH` last; `command` and `builtin` keep the next word in command position.

### Tab completion

`Tab` completes the word before the cursor and keeps the text after it:

- command position: built-ins, `command`, `builtin`, `fn`, `function`, aliases, functions and the executables of every `PATH` directory; a word with `/` or `~` completes executables and directories instead
- a word that starts with `-`: the flags of the built-ins, a table of common tools (`ls`, `cp`, `mv`, `rm`, `mkdir`, `cat`, `grep`, `head`, `tail`, `sort`, `wc`, `touch`, `ln`, `du`, `df`, `chmod`, `chown`, `tar`, `find`, `ps`, `diff`, `kryntal`), `--help` and `--version` for programs, and every flag you used with that command before (read from the history); programs are never run to find their flags
- arguments: files and directories (`~/` works; hidden names only after a leading `.`), directories only for `cd`, `en` / `ru` for `lang`, `clear` for `history`, alias names for `unalias` and `alias`, variable names for `unset` and `export`, function names for `unset -f`, and redirect targets are files
- `$NAME` and `${NAME}` complete variable names from the environment and the shell variables
- special characters in a name are escaped with a backslash (`my\ file`); inside `'...'` or `"..."` the text is kept in the quotes and the closing quote is added
- one match is inserted with a trailing space (a directory gets `/` instead); several matches insert their common prefix, and when nothing more can be added the variants are listed in columns and the line is redrawn below; more than 100 variants ask `Display all N possibilities? (y or n)` first; no match rings the bell

### History suggestions

When the cursor is at the end of a non-empty line, the newest history entry that starts with the typed text is shown after the cursor in grey (`suggest = off` in the config turns it off; without colour the text is dim). `Right` or `Ctrl+F` appends all of it, `Ctrl+Right` or `Alt+F` appends the next word, and any other key edits the line and recomputes the suggestion. `Enter` runs only what you typed. Entries with a newline or another control character, such as multi-line functions, are never suggested.

### Flow

A flow is a named scenario of command lines. `flow run NAME` runs the steps in order in the current shell, prints the progress and the time of every step and stops at the first step that fails.

```
flow build {
	# lines starting with # are skipped
	make
	make check
	echo built
}
```

A flow can also be a file `~/.config/kryntal/flows/NAME.flow` (`KRYNTAL_FLOWS` selects another directory) with one step per line. Flow names start with a letter or digit and may contain letters, digits, `_`, `-` and `.`. A flow in the config file wins over a file of the same name, and the last of two config flows with one name wins. A step is a whole command line, so `;`, `&&`, pipes and redirects work inside a step; steps share variables, aliases, functions and the working directory, and a step may run another flow (up to 8 levels).

| Command | Effect |
| :--- | :--- |
| `flow`, `flow list` | list the flows with their step count and source |
| `flow show NAME` | print the source and the numbered steps |
| `flow run NAME` | run the flow |

```
Flow build (steps: 3)
[1/3] make
      ok  1.2s
[2/3] make check
      failed (rc=2)  4.8s
Flow failed: build, step 2/3, rc=2, 6.0s
```

The status of `flow run` is 0 when every step succeeded and the status of the failing step otherwise. A block that is not closed with `}` or has a bad name is reported with its line number and ignored.

### Context

A profile is a file `~/.config/kryntal/profiles/NAME.profile` (`KRYNTAL_PROFILES` selects another directory) that ties environment variables to project directories:

```
description = Kryonux tree
match = ~/src/Kryonux
match = ~/src/kpkg-recipes
CC = gcc
PATH += ~/src/Kryonux/tools
GREETING = '$literal'
```

- `match = DIR` may be repeated; the profile applies inside `DIR` and its subdirectories, and the longest matching directory wins
- `NAME = VALUE` sets an exported variable; `~`, `$VAR` and `${VAR}` are expanded unless the value is in single quotes; `NAME += VALUE` adds `VALUE` to the **beginning** (prepend) of the current value, joined with `:`, so `PATH += ~/bin` puts `~/bin` before the existing `PATH` entries; it does not append
- `description` is shown by `context`; other lines are reported with their line number and ignored

The profile is chosen at start and after every `cd`. Leaving the project restores the earlier values of the variables, and an interactive session prints a line when the profile changes. `context = off` in the config switches the automatic choice off. Scripts do not read profiles.

`context` shows the project (the Git root; outside Git the profile directory, else the nearest parent directory holding a project marker such as `.kryntal`, `Makefile`, `Cargo.toml`, `go.mod`, `pyproject.toml`, `package.json`, `CMakeLists.txt`, `meson.build`, `setup.py`, `requirements.txt`, `pom.xml` or `build.gradle`, else the current directory; the search stops at the home directory and never reaches `/`), the directory, the Git branch and state (modified, staged and untracked files; it works without a Git segment in the prompt), the active profile with its variable names and the last five commands from the history with their status and time.

| Command | Effect |
| :--- | :--- |
| `context` | show the context |
| `context list` | list the profiles and their directories (`*` marks the active one) |
| `context use NAME` | switch to a profile by hand; `cd` no longer changes it |
| `context auto` | go back to the automatic choice |
| `context off` | drop the profile and stop choosing one |

## Recovery

When a command fails in an interactive session, Kryntal adds a dimmed `hint:` line under the error. Hints never change the command, its output or its exit status, and scripts, `-c` and piped input never get them. They are English by default and Russian with `lang = ru`; `recovery = off` in the config switches them off.

| Situation | Example hint |
| :--- | :--- |
| Mistyped command | `gti` suggests `git`; `cd..` suggests `cd ..` |
| Unknown command | the package search command for Kryonux, `kpkg search NAME` |
| Not executable | `chmod u+x ./script.sh`, then `retry` |
| Directory used as a command | `cd NAME` |
| Mistyped path | `cd Documnts` suggests `Documents`; `cat notes.tx` suggests `notes.txt` |
| Missing directory | `mkdir -p DIR` for `cd` and for redirects |
| No permission | `ls -l` to inspect, `doas` or `sudo` for system files, `cmd \| doas tee FILE` for redirects |
| Failed build | missing `Makefile` and the project file that is there, missing `Cargo.toml`, `go.mod`, `package.json` or `pom.xml`, and the cause of a known error in the tool output (see below) |
| Crash | segmentation fault and other signals, out-of-memory kill |

Names are compared with the Damerau-Levenshtein distance over built-ins, aliases, functions and every `PATH` program, so swapped letters are found first.

### How failures reach the shell

A child process that cannot start a program or open a redirect target sends a structured record (kind, `errno`, exit code and the name or path involved) through a close-on-exec pipe to the shell, and the shell prints the hint. The exit status is unchanged: `127` for a missing program, `126` for one that cannot be run. This also works for every stage of a pipeline.

### Build errors

For `make`, `ninja`, `cmake`, `gcc`, `cc`, `g++`, `clang`, `cargo`, `go`, `npm`, `yarn`, `pnpm`, `mvn`, `gradle` and `configure` (also behind `sudo`, `doas` and `env`) the shell keeps the last 16 KiB of the tool's error output while still passing it to the terminal unchanged. Only that output is analysed, and only specific messages are recognised:

| Message in the output | Explanation |
| :--- | :--- |
| `fatal error: x.h: No such file or directory` | missing header, install the development package |
| `undefined reference to 'sym'` | link error, add `-lNAME` or the object file |
| `cannot find -lNAME` | missing library, install its development package |
| `No rule to make target 'x'` | `make` needs a file that does not exist |
| `missing separator` | a recipe line must start with a Tab |
| `[-Werror=flag]` | a warning treated as an error |
| `implicit declaration of function`, `'x' undeclared` | missing `#include` or a typo |
| `internal compiler error` | compiler bug |
| `No package 'x' found`, `Could NOT find X` | missing dependency for `pkg-config` or CMake |
| `No space left on device`, `Cannot allocate memory` | full disk, out of memory |
| `Permission denied`, `EACCES` | access to a file or directory was denied |
| `Could not resolve host`, `Network is unreachable` | no network |
| `x: command not found`, no working C compiler, npm `ERESOLVE` | missing tool, compiler or conflicting dependencies |

When nothing matches, Recovery says that the cause was not recognised and gives no guess; the word `error` alone never produces a cause. Because the error output goes through a pipe while this is active, some compilers print without colours; `recovery = off` disables the capture. A redirect such as `2>file` or a pipeline stage other than a single command is not captured.

### Retry

Kryntal stores the last failed command line together with its directory, exit status, the project profile that was active, the reason when the program could not be started and the variables the profile had set. `retry` prints all of that (values of names containing `KEY`, `TOKEN`, `SECRET`, `PASS`, `AUTH` or `CRED` are hidden), adds a note when the profile or those variables changed since the failure, and asks `Run it again? [y/N]`. Only `y` or `yes` runs the command, exactly as typed, in the directory where it first ran; anything else, including the end of input, cancels it and keeps the command. With `lang = ru` the answers `д` and `да` also work. In piped input the answer is the next input line.

If you changed the directory meanwhile, `retry` enters it for the run and returns afterwards, unless the command itself moved the shell. A success forgets the command, another failure keeps it, and the hints appear again.

| Form | Effect |
| :--- | :--- |
| `retry` | show the command and context, ask `[y/N]`, run on `y` |
| `retry -y`, `retry --yes` | run at once without the question |
| `retry -s`, `retry --show` | only show the stored command and context |

### Help

`help` lists the built-ins. `help COMMAND` (for example `help cd`, `help flow`, `help context`, `help retry`, `help config`) shows a page with usage, behaviour and examples; `help syntax`, `help editing`, `help functions` and `help recovery` cover the topics. The overview, the pages and `Tab` completion all come from one catalogue in `help.c`, so a command is described once. Aliases, functions and external programs are explained, a misspelled name gets a suggestion, and `Tab` completes the names. Pages follow `lang`.

## Adding a message

Every message lives once in `messages.h` with both translations, so a missing translation is a compile error.
