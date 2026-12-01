#!/bin/sh
set -u

BIN=${1:-./kryntal}
TMP=$(mktemp -d)
FAILS=0
N=0
trap 'rm -rf "$TMP"' EXIT INT TERM

unset KRYNTAL_LANG KRYNTAL_CONFIG XDG_CONFIG_HOME
export HOME="$TMP/home"
mkdir -p "$HOME"

ok() {
	N=$((N + 1))
	printf 'ok   %s\n' "$1"
}

bad() {
	N=$((N + 1))
	FAILS=$((FAILS + 1))
	printf 'FAIL %s\n' "$1"
}

has() {
	case $2 in
		*"$3"*) ok "$1" ;;
		*) bad "$1" ;;
	esac
}

lacks() {
	case $2 in
		*"$3"*) bad "$1" ;;
		*) ok "$1" ;;
	esac
}

eq() {
	if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 (got '$2', want '$3')"; fi
}

out=$("$BIN" --version)
has "version flag" "$out" "Kryntal 0.0.1"

out=$("$BIN" --help)
has "help is English by default" "$out" "Usage: kryntal"

out=$(printf 'help\n' | "$BIN")
has "builtin help in English by default" "$out" "Built-in commands:"

out=$(printf 'lang\n' | "$BIN")
eq "default language is en" "$out" "Language: en"

out=$(printf 'lang\n' | KRYNTAL_LANG=ru "$BIN")
eq "KRYNTAL_LANG=ru switches the language" "$out" "Язык: ru"

out=$(printf 'help\n' | KRYNTAL_LANG=RU "$BIN")
has "language value is case insensitive" "$out" "Встроенные команды:"

out=$(printf 'lang\n' | "$BIN" --lang ru)
eq "--lang ru switches the language" "$out" "Язык: ru"

mkdir -p "$HOME/.config/kryntal"
printf '# comment\n\nlang = ru\nprompt = "k> "\n' > "$HOME/.config/kryntal/config"
out=$(printf 'lang\n' | "$BIN")
eq "config lang = ru is read from ~/.config/kryntal/config" "$out" "Язык: ru"

out=$(printf 'lang\n' | KRYNTAL_LANG=en "$BIN")
eq "KRYNTAL_LANG overrides the config" "$out" "Language: en"

out=$(printf 'lang\n' | KRYNTAL_LANG=en "$BIN" --lang ru)
eq "--lang overrides KRYNTAL_LANG" "$out" "Язык: ru"

out=$(printf 'config\n' | "$BIN")
has "config shows the prompt" "$out" "prompt = k> "
has "config shows the source" "$out" "файл конфигурации"

printf 'lang = fr\nbogus = 1\nnonsense\n' > "$HOME/.config/kryntal/config"
err=$(printf 'lang\n' | "$BIN" 2>&1 >/dev/null)
has "invalid config value is reported" "$err" "config:1: invalid value, ignored"
has "unknown config key is reported" "$err" "config:2: unknown key, ignored"
has "invalid config line is reported" "$err" "config:3: invalid line, ignored"
out=$(printf 'lang\n' | "$BIN" 2>/dev/null)
eq "invalid config value falls back to en" "$out" "Language: en"

rm -f "$HOME/.config/kryntal/config"
out=$(printf 'config\n' | "$BIN")
has "missing config is reported" "$out" "Config file not found"

printf 'lang = ru\n' > "$TMP/alt"
out=$(printf 'lang\n' | KRYNTAL_CONFIG="$TMP/alt" "$BIN")
eq "KRYNTAL_CONFIG selects the file" "$out" "Язык: ru"

err=$(printf 'lang\n' | KRYNTAL_LANG=fr "$BIN" 2>&1)
has "bad KRYNTAL_LANG is reported" "$err" "unsupported value 'fr'"
has "bad KRYNTAL_LANG falls back to en" "$err" "Language: en"

"$BIN" --lang fr >/dev/null 2>&1
eq "bad --lang exits with 2" "$?" "2"

"$BIN" --bogus >/dev/null 2>&1
eq "unknown option exits with 2" "$?" "2"

out=$(printf 'lang ru\nlang\nlang en\nlang\n' | "$BIN")
has "lang command switches to ru" "$out" "Язык: ru"
has "lang command switches back to en" "$out" "Language: en"

out=$(printf "echo 'a  b' \"c d\" e\\\\ f\n" | "$BIN")
eq "quoting and escapes" "$out" "a  b c d e f"

out=$(printf 'echo -n x\n' | "$BIN")
eq "echo -n" "$out" "x"

out=$("$BIN" -c 'echo hello')
eq "-c runs a command" "$out" "hello"

"$BIN" -c 'exit 7'
eq "exit code from exit" "$?" "7"

printf 'nosuchcmd_kryntal\nexit\n' | "$BIN" >/dev/null 2>&1
eq "unknown command status is 127" "$?" "127"

"$BIN" -c 'sh -c "exit 3"'
eq "external command status is propagated" "$?" "3"

out=$("$BIN" -c 'echo "unterminated' 2>&1)
has "unterminated quote is reported" "$out" "unterminated quote"

out=$(printf 'cd /tmp\npwd\ncd -\n' | "$BIN" | head -1)
eq "cd and pwd" "$out" "/tmp"

out=$(printf 'echo one\n/bin/echo two\n' | "$BIN")
eq "builtin and external output order" "$out" "one
two"

out=$(printf 'echo hi' | "$BIN")
eq "last line without a newline is executed" "$out" "hi"

out=$(printf '' | "$BIN" 2>&1)
lacks "no prompt on a non interactive stdin" "$out" "kryntal>"

printf '%s: %s tests, %s failed\n' "$0" "$N" "$FAILS"
[ "$FAILS" -eq 0 ]
