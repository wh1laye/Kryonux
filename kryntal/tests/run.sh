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

run() {
	"$BIN" -c "$1" 2>&1
}

out=$(run 'echo "a  b" '"'"'c  $HOME'"'"' d\ e')
eq "single, double quotes and escape" "$out" 'a  b c  $HOME d e'

out=$(run 'echo "q\"x" "b\\c" "\$HOME" "t\n"')
eq "escapes inside double quotes" "$out" 'q"x b\c $HOME t\n'

out=$(run 'echo ""x"" a""b '"''"'')
eq "adjacent quoted parts and empty words" "$out" 'x ab '

out=$(HOME=/h run 'echo $HOME ${HOME}x "$HOME" ~ ~/d')
eq "variable expansion" "$out" '/h /hx /h /h /h/d'

out=$(run 'echo $KRY_UNSET_1 [$KRY_UNSET_1] "$KRY_UNSET_1" a$KRY_UNSET_1')
eq "unset variable expands to nothing" "$out" '[]  a'

out=$(KT='a   b' run 'echo $KT; echo "$KT"')
eq "unquoted expansion is split, quoted is not" "$out" 'a b
a   b'

out=$(run 'false; echo $?; true; echo $?; echo "$?"')
eq "last status variable" "$out" '1
0
0'

out=$(run 'echo $$ | grep -c "^[0-9][0-9]*$"')
eq "pid variable" "$out" '1'

out=$(run 'echo $ a$ "$" $-')
eq "lone dollar stays literal" "$out" '$ a$ $ $-'

out=$(run 'echo ${1x}')
has "bad substitution is reported" "$out" "bad substitution"

out=$(run 'echo ${HOME')
has "unterminated brace is reported" "$out" "bad substitution"

out=$(run "echo 'it''s'")
eq "adjacent single quotes" "$out" 'its'

out=$(run 'echo a # comment')
eq "comment is skipped" "$out" 'a'

out=$(run 'echo a#b')
eq "hash inside a word is literal" "$out" 'a#b'

out=$(run 'echo a | tr a b')
eq "pipe" "$out" 'b'

out=$(run 'echo abc | tr a x | tr b y | tr c z')
eq "three stage pipe" "$out" 'xyz'

out=$(run 'echo one | cat | cat | cat | cat')
eq "long pipe" "$out" 'one'

out=$(run 'echo a|tr a b')
eq "pipe without spaces" "$out" 'b'

out=$(run 'echo "a|b" '"'"';'"'"' x')
eq "operators inside quotes are literal" "$out" 'a|b ; x'

out=$(run 'false | true; echo $?')
eq "pipe status is the last command" "$out" '0'

out=$(run 'true | false; echo $?')
eq "pipe status failure of the last command" "$out" '1'

out=$(run 'echo x | cd /tmp; pwd | grep -c .')
eq "builtin in a pipe stage does not leak state" "$out" '1'

out=$(run 'nosuchcmd_kryntal | cat; echo $?')
has "unknown command inside a pipe" "$out" "command not found"

F="$TMP/r1"
run "echo hi > $F; echo more >> $F" >/dev/null
out=$(cat "$F")
eq "output and append redirect" "$out" 'hi
more'

run "echo new > $F" >/dev/null
out=$(cat "$F")
eq "output redirect truncates" "$out" 'new'

out=$(run "cat < $F")
eq "input redirect" "$out" 'new'

out=$(run "tr n N < $F | cat > $F.2; cat $F.2")
eq "redirect combined with a pipe" "$out" 'New'

out=$(run "echo ok>$F; cat<$F")
eq "redirects without spaces" "$out" 'ok'

out=$(run "ls /kryntal_missing_dir 2> $F; cat $F")
has "stderr redirect" "$out" "kryntal_missing_dir"

out=$(run "ls /kryntal_missing_dir 2>&1 | tr a-z A-Z")
has "2>&1 joins stderr to the pipe" "$out" "KRYNTAL_MISSING_DIR"

out=$(run "ls /kryntal_missing_dir > $F 2>&1; cat $F")
has "output and 2>&1 to a file" "$out" "kryntal_missing_dir"

out=$(run "ls /kryntal_missing_dir 2>&1 > $F" 2>/dev/null)
has "redirect order is respected" "$out" "kryntal_missing_dir"

out=$(run "echo err >&2 2> $F; cat $F")
eq "builtin stderr redirect" "$out" 'err'

out=$(run "echo a 1> $F; cat $F")
eq "explicit fd 1" "$out" 'a'

out=$(run "> $F.e; ls $F.e")
eq "redirect without a command creates the file" "$out" "$F.e"

out=$(run "echo a > $F; echo b; cat $F")
eq "builtin redirect is restored afterwards" "$out" 'b
a'

out=$(run 'cat < /kryntal_missing_file; echo $?')
has "missing input file is reported" "$out" "kryntal_missing_file"
has "missing input file status is 1" "$out" "1"

out=$(run 'echo x > /kryntal_missing_dir/f; echo $?')
has "unwritable target is reported" "$out" "kryntal_missing_dir"

out=$(run "echo x > \$KRY_UNSET_2")
has "empty redirect target is ambiguous" "$out" "ambiguous redirect"

out=$(run "echo x > $F; echo y > ${F}z w")
eq "extra word after a redirect is an argument" "$out" ''

out=$(run 'echo x >&9')
has "bad descriptor is reported" "$out" "bad file descriptor"

out=$(run 'echo a && echo b')
eq "and runs the next command on success" "$out" 'a
b'

out=$(run 'false && echo no; echo end')
eq "and skips on failure" "$out" 'end'

out=$(run 'false || echo yes')
eq "or runs on failure" "$out" 'yes'

out=$(run 'true || echo no; echo end')
eq "or skips on success" "$out" 'end'

out=$(run 'false && echo a || echo b')
eq "and then or" "$out" 'b'

out=$(run 'true || echo a && echo b')
eq "or then and" "$out" 'b'

out=$(run 'echo a; echo b ; echo c;')
eq "semicolon sequence and trailing semicolon" "$out" 'a
b
c'

out=$(run 'echo a | cat && echo b | cat')
eq "pipelines in a chain" "$out" 'a
b'

out=$(run 'exit 3; echo no')
eq "exit stops the rest of the line" "$out" ''

"$BIN" -c 'false || exit 4'
eq "exit inside a chain" "$?" "4"

for bad in 'echo a &&' '&& echo a' 'echo a ||' '| echo a' 'echo a |' 'echo a ; ; echo b' 'echo >' 'echo a && ; echo b' 'echo a >> | cat' 'echo a &' 'cat << x'; do
	out=$(run "$bad")
	has "syntax error: $bad" "$out" "syntax error"
	"$BIN" -c "$bad" >/dev/null 2>&1
	eq "syntax error status: $bad" "$?" "2"
done

out=$(run 'echo x' )
eq "plain command still works" "$out" 'x'

out=$(run 'pwd; cd /tmp; pwd; cd /; pwd; cd -')
eq "cd, pwd and cd -" "$out" "$(pwd)
/tmp
/
/tmp"

out=$(run 'cd /kryntal_missing_dir; echo $?')
has "cd to a missing directory fails" "$out" "kryntal_missing_dir"

out=$(run 'cd /tmp /; echo $?')
has "cd rejects extra arguments" "$out" "too many arguments"

out=$(HOME=/usr run 'cd; pwd')
eq "cd without arguments goes home" "$out" '/usr'

out=$(HOME=/usr run 'cd ~; pwd; cd /tmp; echo $PWD $OLDPWD')
eq "cd updates PWD and OLDPWD" "$out" '/usr
/tmp /usr'

out=$(run 'export KRY_A=1; env | grep "^KRY_A="')
eq "export with a value" "$out" 'KRY_A=1'

out=$(run 'export KRY_A="x y" KRY_B=2; env | grep "^KRY_[AB]=" | sort')
eq "export several variables" "$out" 'KRY_A=x y
KRY_B=2'

out=$(run 'export KRY_A=$HOME/x; sh -c "echo \$KRY_A"')
eq "exported variable reaches children" "$out" "$HOME/x"

out=$(run 'export KRY_A=a b; echo $KRY_A')
eq "export with an unquoted space exports the next word" "$out" 'a'

out=$(KT='p q' run 'export KRY_A=$KT; env | grep "^KRY_A="')
eq "export value is not split" "$out" 'KRY_A=p q'

out=$(run 'KRY_L=local; echo $KRY_L; env | grep -c "^KRY_L="')
eq "plain assignment is not exported" "$out" 'local
0'

out=$(run 'KRY_L=local; export KRY_L; env | grep "^KRY_L="')
eq "export promotes a shell variable" "$out" 'KRY_L=local'

out=$(run 'export KRY_N; KRY_N=late; env | grep "^KRY_N="')
eq "export before assignment" "$out" 'KRY_N=late'

out=$(run 'KRY_P=1 sh -c "echo \$KRY_P"; echo "[$KRY_P]"')
eq "prefix assignment is temporary" "$out" '1
[]'

out=$(run 'KRY_X=a; KRY_X=b; echo $KRY_X')
eq "assignment overwrites" "$out" 'b'

out=$(run 'export KRY_Q=q; unset KRY_Q; echo "[$KRY_Q]"; env | grep -c "^KRY_Q="')
eq "unset removes an exported variable" "$out" '[]
0'

out=$(run 'KRY_U=u; unset KRY_U; echo "[$KRY_U]"')
eq "unset removes a shell variable" "$out" '[]'

out=$(run 'unset KRY_NEVER_SET; echo $?')
eq "unset of a missing variable succeeds" "$out" '0'

out=$(run 'unset 1x; echo $?')
has "unset rejects a bad name" "$out" "not a valid identifier"

out=$(run 'export 1x=2; echo $?')
has "export rejects a bad name" "$out" "not a valid identifier"

out=$(run 'export -z a')
has "export rejects an unknown option" "$out" "invalid option"

out=$(run 'export KRY_E="a\"b"; export -p | grep KRY_E')
eq "export listing quotes values" "$out" 'export KRY_E="a\"b"'

out=$(run 'export KRY_Z=1; export | grep -c "^export KRY_Z="')
eq "export without arguments lists variables" "$out" '1'

out=$(run 'env | grep -c "^PATH="')
eq "env lists the environment" "$out" '1'

out=$(run 'env | head -1 | grep -c =')
eq "env output is readable by pipes" "$out" '1'

out=$(run 'env KRY_W=1 sh -c "echo \$KRY_W"')
eq "env with arguments runs the external env" "$out" '1'

out=$(run 'exit 5 6')
has "exit rejects extra arguments" "$out" "too many arguments"

out=$(run 'exit abc')
has "exit rejects a non numeric code" "$out" "numeric argument required"

"$BIN" -c 'exit abc' >/dev/null 2>&1
eq "exit with a bad code returns 2" "$?" "2"

printf 'export KRY_S=1\necho $KRY_S\nfalse\necho $?\n' > "$TMP/script"
out=$("$BIN" < "$TMP/script")
eq "variables persist across lines" "$out" '1
1'

out=$(run 'help')
has "help lists export" "$out" "export"
has "help lists the syntax" "$out" "2>&1"

out=$(KRYNTAL_LANG=ru run 'echo a &&')
has "syntax error is translated" "$out" "синтаксическая ошибка"

printf '%s: %s tests, %s failed\n' "$0" "$N" "$FAILS"
[ "$FAILS" -eq 0 ]
