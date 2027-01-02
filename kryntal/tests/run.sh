#!/bin/sh
set -u

BIN=${1:-./kryntal}
TMP=$(mktemp -d)
FAILS=0
N=0
trap 'rm -rf "$TMP"' EXIT INT TERM

unset KRYNTAL_LANG KRYNTAL_CONFIG XDG_CONFIG_HOME
if [ -n "${LC_ALL:-}" ] && ! locale -a 2>/dev/null | grep -qix "$(printf '%s' "$LC_ALL" | sed 's/\.utf-\?8$//I')\(\.utf-\?8\)\?"; then
	LC_ALL=C
	export LC_ALL
fi
export HOME="$TMP/home"
mkdir -p "$HOME"
case ${TERM:-} in
	"" | dumb) TERM=xterm-256color ;;
esac
export TERM
unset NO_COLOR
GIT_AUTHOR_NAME=Kryntal GIT_AUTHOR_EMAIL=kryntal@example.invalid
GIT_COMMITTER_NAME=Kryntal GIT_COMMITTER_EMAIL=kryntal@example.invalid
export GIT_AUTHOR_NAME GIT_AUTHOR_EMAIL GIT_COMMITTER_NAME GIT_COMMITTER_EMAIL
export GIT_CONFIG_GLOBAL=/dev/null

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

runl() {
	printf '%s\n' "$1" | "$BIN" 2>&1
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

out=$("$BIN" -c "echo hi 3> $F.c; echo x >&3" 3>&- 2>&1)
has "a closed descriptor is closed again after a builtin redirect" "$out" "bad file descriptor"
out=$("$BIN" -c "echo hi 3>> $F.c; echo x >&3" 3>&- 2>&1)
has "a closed descriptor is closed again after an append redirect" "$out" "bad file descriptor"
out=$("$BIN" -c ": 3< $F.c; echo x >&3" 3>&- 2>&1)
has "a closed descriptor is closed again after an input redirect" "$out" "bad file descriptor"
out=$("$BIN" -c "f() { echo hi; }; f 3> $F.c; echo x >&3" 3>&- 2>&1)
has "a closed descriptor is closed again after a function redirect" "$out" "bad file descriptor"
out=$("$BIN" -c "echo hi 3>&1; echo x >&3" 3>&- 2>&1)
has "a closed descriptor is closed again after a descriptor copy" "$out" "bad file descriptor"
out=$("$BIN" -c "echo a > $F.d; echo x >&3; echo y" 3>&- 2>&1)
has "a failed redirect leaves the shell usable" "$out" "y"
out=$("$BIN" -c "echo hi 3> /kryntal_missing_dir/x; echo x >&3" 3>&- 2>&1)
has "a failed redirect keeps the descriptor closed" "$out" "bad file descriptor"
out=$("$BIN" -c "echo hi 3> $F.c; echo x >&3" 3>"$F.keep" 2>&1)
lacks "an open descriptor is restored after a redirect" "$out" "bad file descriptor"
eq "the restored descriptor keeps its file" "$(cat "$F.keep")" "x"
rm -f "$F.c" "$F.d" "$F.keep"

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

out=$(run 'f() { echo "${10}-${11}-${12}-$10"; }; f 1 2 3 4 5 6 7 8 9 A B C')
eq "positional arguments above nine in functions" "$out" 'A-B-C-10'

out=$(run 'f() { echo "${1}0|$10|$#"; }; f a b c d e f g h i j k l')
eq "dollar ten is the first argument followed by zero" "$out" 'a0|a0|12'

out=$(run 'f() { echo "[${10}][${11}][${123456789}]"; }; f a b')
eq "missing multi-digit positional arguments are empty" "$out" '[][][]'

out=$(run 'X=5; X=1 Y=$X Z=${Y}2 sh -c '\''echo "$X $Y $Z"'\''; echo "$X"')
eq "prefix assignments see earlier ones" "$out" '1 1 12
5'

out=$(run 'X=5; X=1 Y=$X; echo "$X $Y"')
eq "assignment only line sees earlier ones" "$out" '1 1'

out=$(run 'X=5; X=1 echo "$X"')
eq "command words ignore prefix assignments" "$out" '5'

out=$(run 'unset A; A=1 B=$A C=$B sh -c '\''echo "$A$B$C"'\''; echo "[$A]"')
eq "prefix assignment chain is temporary" "$out" '111
[]'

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

out=$(runl 'alias hi="echo hello"
hi there')
eq "alias expands the first word" "$out" 'hello there'

out=$(runl 'alias hi="echo hello"
hi there | cat')
eq "alias expands in a pipeline" "$out" 'hello there'

out=$(runl 'alias e=echo
\e z' | head -1)
has "alias is skipped for a quoted word" "$out" 'not found'

out=$(runl 'alias e="echo E"
false || e ok; true && e ok2')
eq "alias expands after || and &&" "$out" 'E ok
E ok2'

out=$(runl 'alias echo="echo pre"
echo x')
eq "alias does not expand itself" "$out" 'pre x'

out=$(runl 'alias a1=b1
alias b1=echo
a1 chain')
eq "aliases chain" "$out" 'chain'

out=$(runl 'alias a1=a2
alias a2=a1
a1' | head -1)
has "alias loop is stopped" "$out" 'not found'

out=$(run 'alias x="echo q"; alias x; alias nope; echo $?')
eq "alias prints one alias and reports a missing one" "$out" "alias x='echo q'
kryntal: alias: nope: not found
1"

out=$(run "alias z=\"echo it's\"; alias z")
eq "alias listing escapes single quotes" "$out" "alias z='echo it'\\''s'"

out=$(run 'alias b=echo; alias a=echo; alias')
eq "alias without arguments is sorted" "$out" "alias a='echo'
alias b='echo'"

out=$(runl 'alias x=echo
unalias x
x hi' | head -1)
has "unalias removes an alias" "$out" 'not found'

out=$(run 'alias x=echo; alias y=echo; unalias -a; alias; echo end')
eq "unalias -a removes everything" "$out" 'end'

out=$(run 'unalias nope; echo $?')
eq "unalias reports a missing alias" "$out" 'kryntal: unalias: nope: not found
1'

out=$(run 'alias "a/b=x"; echo $?')
has "alias rejects an invalid name" "$out" "invalid alias name"

out=$(runl 'alias ..="echo up"
..')
eq "alias names may contain dots" "$out" 'up'

out=$(runl 'alias w="echo"
echo w')
eq "alias is not expanded in argument position" "$out" 'w'

out=$(run 'f() { echo "f:$1:$#"; }; f a b')
eq "function with positional parameters" "$out" 'f:a:2'

out=$(run 'fn g { echo gee; }; g')
eq "fn keyword without parentheses" "$out" 'gee'

out=$(run 'fn g() { echo gee; }; g')
eq "fn keyword with parentheses" "$out" 'gee'

out=$(printf 'f()\n{\n\techo multi\n\techo line\n}\nf\n' | "$BIN" 2>&1)
eq "multi line function with the brace on the next line" "$out" 'multi
line'

out=$(printf 'f() {\n\techo a\n\n\t# note }\n\techo "}"\n}\nf\n' | "$BIN" 2>&1)
eq "braces in quotes and comments do not end a function" "$out" 'a
}'

out=$(printf 'f() {\n\techo a\n' | "$BIN" 2>&1)
has "unfinished function is a syntax error" "$out" 'unexpected end of line'

out=$(run 'f() { echo x; } junk')
has "text after a function is a syntax error" "$out" "syntax error near unexpected token 'junk'"

out=$(run 'f() { return 7; echo no; }; f; echo $?')
eq "return stops the function with a status" "$out" '7'

out=$(run 'f() { false && return 4; echo cont; }; f')
eq "return in a chain is skipped on failure" "$out" 'cont'

out=$(run 'f() { return; }; false; f; echo $?')
eq "return without a code keeps the last status" "$out" '1'

out=$(run 'return 2; echo $?')
has "return outside a function is an error" "$out" 'can only return from a function'

out=$(run 'x=outer; f() { local x=inner; echo $x; }; f; echo $x')
eq "local restores the shell variable" "$out" 'inner
outer'

out=$(run 'f() { local n; echo "[$n]"; }; n=set; f; echo $n')
eq "local without a value is empty and restored" "$out" '[]
set'

out=$(run 'export E=1; f() { local E=2; sh -c "echo \$E"; }; f; sh -c "echo \$E"')
eq "local restores an exported variable" "$out" '2
1'

out=$(run 'local x=1')
has "local outside a function is an error" "$out" 'can only be used in a function'

out=$(run 'f() { echo "$@"; }; f "a b" c')
eq "unquoted at-sign joins the parameters" "$out" 'a b c'

out=$(run 'f() { for_n=0; echo "$1|$2"; }; g() { f "$@"; }; g "a b" c')
eq "quoted at-sign keeps the fields apart" "$out" 'a b|c'

out=$(run 'f() { sh -c "echo \$#" x "$@"; }; f 1 "2 3" 4')
eq "quoted at-sign passes one word per parameter" "$out" '3'

out=$(run 'f() { sh -c "echo \$#" x "$@"; }; f')
eq "quoted at-sign with no parameters passes nothing" "$out" '0'

out=$(run 'f() { echo "$*"; echo ${1} ${#}; }; f p q')
eq "star, braced numbers and count" "$out" 'p q
p 2'

out=$(run 'f() { echo "$1"; g y; echo "$1"; }; g() { echo "$1"; }; f x')
eq "parameters are restored after a nested call" "$out" 'x
y
x'

out=$(run 'f() { echo in | cat; }; f | cat')
eq "function in a pipeline" "$out" 'in'

out=$(run 'f() { echo out; }; f > /dev/null; echo done')
eq "function redirects" "$out" 'done'

out=$(run 'f() { echo "$V"; }; V=tmp f; echo "[$V]"')
eq "prefix assignment applies to a function" "$out" 'tmp
[]'

out=$(run 'cd() { echo wrapped; builtin cd /; }; cd; pwd')
eq "builtin bypasses a function" "$out" 'wrapped
/'

out=$(run 'echo() { command echo wrapped "$@"; }; echo a')
eq "command bypasses a function" "$out" 'wrapped a'

out=$(run 'builtin ls')
has "builtin rejects a non built-in" "$out" 'not a shell builtin'

out=$(run 'f() { f; }; f' | head -1)
has "runaway recursion is stopped" "$out" 'maximum function nesting depth exceeded'

out=$(run 'f() { echo a; }; unset -f f; f' | head -1)
has "unset -f removes a function" "$out" 'not found'

out=$(run 'f() { echo 1; }; f() { echo 2; }; f')
eq "a function can be redefined" "$out" '2'

out=$(run 'f() { exit 5; echo no; }; f; echo no'; echo "rc=$?")
has "exit inside a function leaves the shell" "$out" 'rc='

"$BIN" -c 'f() { exit 5; }; f; echo no' >/dev/null 2>&1
eq "exit inside a function sets the status" "$?" '5'

out=$(run ': ; echo $?')
eq "colon built-in" "$out" '0'

out=$("$BIN" -c 'echo "$0 $1 $2 $#"' name a b)
eq "-c keeps the name and the parameters" "$out" 'name a b 2'

out=$(printf 'echo $#\n' | "$BIN" -s 2>&1)
has "unknown option is still rejected" "$out" 'unknown option: -s'

mkdir -p "$HOME/.config/kryntal"
cat > "$HOME/.config/kryntal/config" <<'EOF'
lang = en
alias ll='echo long'
alias la = "echo all"
fn hello() {
	echo "hello $1"
}
bye() { echo bye; }
function two {
	# comment with }
	echo two
}
EOF
out=$(printf 'll\nla\nhello w\nbye\ntwo\n' | "$BIN" 2>&1)
eq "aliases and functions load from the config" "$out" 'long
all
hello w
bye
two'

out=$(printf 'config\n' | "$BIN" 2>&1)
has "config counts aliases" "$out" 'aliases = 2'
has "config counts functions" "$out" 'functions = 3'

out=$("$BIN" -c 'hello c' 2>&1)
eq "-c sees the config definitions" "$out" 'hello c'

printf 'echo "[$(alias ll 2>&1 | head -c 0)]"\nhello s\n' > "$TMP/native.ks"
out=$("$BIN" "$TMP/native.ks" 2>&1)
has "a script file does not load config definitions" "$out" 'not found'

printf 'lang = en\nalias bad\nf() {\n\techo x\n' > "$HOME/.config/kryntal/config"
err=$("$BIN" -c 'true' 2>&1)
has "bad alias line in the config is reported" "$err" 'config:2: invalid line, ignored'
has "unfinished function in the config is reported" "$err" 'config:3: invalid line, ignored'

printf 'lang = en\nalias x=y\nf() { echo x; } junk\n' > "$HOME/.config/kryntal/config"
err=$("$BIN" -c 'true' 2>&1)
has "text after a config function is reported" "$err" 'config:3: invalid line, ignored'

rm -f "$HOME/.config/kryntal/config"

ABS="$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")"
S="$TMP/scripts"
mkdir -p "$S"

printf '#!/usr/bin/env kryntal\necho native "$0" "$1" "$#"\nf() { echo "fn $1"; }\nf z\nexit 3\n' > "$S/n.ks"
out=$("$BIN" "$S/n.ks" a b 2>&1)
eq "native script runs with parameters" "$out" "native $S/n.ks a 2
fn z"
"$BIN" "$S/n.ks" >/dev/null 2>&1
eq "native script exit status" "$?" '3'

printf 'echo no shebang "$1"\n' > "$S/plain"
out=$("$BIN" "$S/plain" q 2>&1)
eq "file without a shebang and extension runs natively" "$out" 'no shebang q'

printf '#!/bin/sh\nif [ "$1" = a ]; then echo posix-if; fi\nfor i in 1 2; do printf "%%s" "$i"; done; echo\n' > "$S/p.sh"
out=$("$BIN" "$S/p.sh" a 2>&1)
eq "#!/bin/sh script goes to the system shell" "$out" 'posix-if
12'

printf '#!/bin/sh\nexit 9\n' > "$S/x.sh"
"$BIN" "$S/x.sh" >/dev/null 2>&1
eq "delegated script exit status" "$?" '9'

if [ -x /bin/bash ]; then
	printf '#!/bin/bash\n[[ a == a ]] && echo dbl; arr=(1 2 3); echo "${#arr[@]}"; echo "$0" | grep -c b.sh\n' > "$S/b.sh"
	out=$("$BIN" "$S/b.sh" 2>&1)
	eq "#!/bin/bash script uses bash features" "$out" 'dbl
3
1'

	printf '#!/usr/bin/env bash\necho "$BASH_VERSION" | grep -c .\n' > "$S/e"
	out=$("$BIN" "$S/e" 2>&1)
	eq "#!/usr/bin/env bash script goes to bash" "$out" '1'

	printf 'arr=(1 2); echo "${arr[1]}"\n' > "$S/nosb.bash"
	out=$("$BIN" "$S/nosb.bash" 2>&1)
	eq "*.bash without a shebang goes to bash" "$out" '2'
fi

printf 'echo "$1" "$#"\n' > "$S/nosb.sh"
out=$("$BIN" "$S/nosb.sh" a b 2>&1)
eq "*.sh without a shebang goes to /bin/sh" "$out" 'a 2'

printf '#!/bin/sh\necho "$1"\n' > "$S/-dash.sh"
out=$(cd "$S" && "$ABS" -- -dash.sh arg 2>&1)
eq "a script name starting with a dash is passed safely" "$out" 'arg'

printf '#!/bin/sh -e\nfalse\necho unreachable\n' > "$S/opt.sh"
out=$("$BIN" "$S/opt.sh" 2>&1)
eq "interpreter argument of the shebang is kept" "$out" ''

printf '#!/nonexistent/interp\necho x\n' > "$S/bad"
out=$("$BIN" "$S/bad" 2>&1)
has "missing interpreter is reported" "$out" 'bad interpreter: /nonexistent/interp'
"$BIN" "$S/bad" >/dev/null 2>&1
eq "missing interpreter status" "$?" '127'

out=$("$BIN" "$S/missing.ks" 2>&1)
has "missing script is reported" "$out" 'missing.ks: No such file or directory'
"$BIN" "$S/missing.ks" >/dev/null 2>&1
eq "missing script status" "$?" '127'

out=$("$BIN" "$S" 2>&1)
has "directory as a script is reported" "$out" 'Is a directory'

out=$("$BIN" /bin/sh 2>&1)
has "binary file is refused" "$out" 'cannot execute binary file'

head -c 2000 /dev/zero | tr '\0' 'a' > "$S/late.ks"
printf 'echo late\n' >> "$S/late.ks"
printf '\0\n' >> "$S/late.ks"
out=$("$BIN" "$S/late.ks" 2>&1)
has "a NUL byte after the first 512 bytes is refused" "$out" 'cannot execute binary file'
lacks "a script with a late NUL byte does not run" "$out" 'not found'
"$BIN" "$S/late.ks" >/dev/null 2>&1
eq "a script with a late NUL byte returns 126" "$?" "126"

printf '#!/bin/sh\necho "$0"\n' > "$S/selfref.sh"
ln -sf "$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")" "$S/sh"
printf '#!%s/sh\necho selfref-native\n' "$S" > "$S/loop"
out=$("$BIN" "$S/loop" 2>&1)
eq "a shebang that points back at kryntal runs natively" "$out" 'selfref-native'

printf '#!/bin/sh\necho launched "$1"\n' > "$S/run1.sh"
chmod +x "$S/run1.sh"
out=$(printf '%s/run1.sh arg\necho $?\n' "$S" | "$BIN" 2>&1)
eq "executable POSIX script started from the shell" "$out" 'launched arg
0'

printf 'echo noshebang-exec\n' > "$S/run2"
chmod +x "$S/run2"
out=$(printf '%s/run2\n' "$S" | "$BIN" 2>&1)
eq "executable file without a shebang falls back to /bin/sh" "$out" 'noshebang-exec'

out=$(printf '#!/usr/bin/env kryntal\necho viaenv\n' > "$S/envk"; PATH="$(cd "$(dirname "$BIN")" && pwd):$PATH" "$BIN" "$S/envk" 2>&1)
eq "#!/usr/bin/env kryntal runs natively" "$out" 'viaenv'

out=$("$BIN" --help)
has "usage mentions scripts" "$out" 'SCRIPT'

out=$(KRYNTAL_LANG=ru "$BIN" -c 'alias nope' 2>&1)
has "alias errors are translated" "$out" 'не найден'

out=$(run 'help')
has "help lists alias" "$out" 'alias'
has "help lists return" "$out" 'return'

HF="$HOME/.config/kryntal/history"
rm -f "$HF"

out=$(printf 'history\n' | "$BIN")
eq "history with no file is empty" "$out" "History is empty."

out=$(KRYNTAL_LANG=ru "$BIN" -c 'history')
eq "history empty message is translated" "$out" "История пуста."

printf 'echo piped\nhistory\n' | "$BIN" >/dev/null
if [ -e "$HF" ]; then bad "non-interactive input is not recorded"; else ok "non-interactive input is not recorded"; fi
"$BIN" -c 'echo c' >/dev/null
if [ -e "$HF" ]; then bad "-c is not recorded"; else ok "-c is not recorded"; fi

mkdir -p "$HOME/.config/kryntal"
printf '0\t1500\t0\tls -la\n86400\t12\t1\tfalse\njunk\n172800\t61000\t127\tnope\n5\t5\t9\ta\\nb\\\\c\n' > "$HF"
out=$(TZ=UTC "$BIN" -c 'history')
has "history lists the first entry" "$out" "    1  1970-01-01 00:00:00  rc=0        1.5s  ls -la"
has "history shows the exit code" "$out" "rc=127"
has "history shows a short duration" "$out" "12ms"
has "history shows minutes" "$out" "1m01s"
has "history numbers skip bad lines" "$out" "    4  "
has "history unescapes and shows newlines as \\n" "$out" 'a\nb\c'
lacks "history skips malformed lines" "$out" "junk"

out=$(TZ=UTC "$BIN" -c 'history 2')
lacks "history N hides older entries" "$out" "ls -la"
has "history N keeps the last entries" "$out" "nope"
has "history N keeps real numbers" "$out" "    3  "

for a in 0 abc -1 "1 2" "clear now"; do
	err=$("$BIN" -c "history $a" 2>&1 >/dev/null)
	has "history $a is a usage error" "$err" "usage: history [N | clear]"
done
"$BIN" -c 'history abc' >/dev/null 2>&1
eq "history usage error exits with 2" "$?" "2"

err=$(KRYNTAL_LANG=ru "$BIN" -c 'history abc' 2>&1)
has "history usage error is translated" "$err" "использование: history"

out=$("$BIN" -c 'config')
has "config shows the history file" "$out" "History file: $HF"

printf '7\t1\t0\tviaenv\n' > "$TMP/hist-alt"
out=$(KRYNTAL_HISTORY="$TMP/hist-alt" "$BIN" -c 'history')
has "KRYNTAL_HISTORY selects the file" "$out" "viaenv"
out=$(XDG_CONFIG_HOME="$TMP/xdg" "$BIN" -c 'config')
has "XDG_CONFIG_HOME moves the history file" "$out" "History file: $TMP/xdg/kryntal/history"
out=$(XDG_CONFIG_HOME="relative/dir" "$BIN" -c 'config')
has "a relative XDG_CONFIG_HOME falls back to ~/.config for the history file" "$out" "History file: $HOME/.config/kryntal/history"
out=$(XDG_CONFIG_HOME="" "$BIN" -c 'config')
has "an empty XDG_CONFIG_HOME falls back to ~/.config for the history file" "$out" "History file: $HOME/.config/kryntal/history"

out=$("$BIN" -c 'help')
has "help lists history" "$out" "history [N|clear]"
has "help mentions Ctrl+R" "$out" "Ctrl+R"

"$BIN" -c 'history clear'
eq "history clear exits with 0" "$?" "0"
out=$("$BIN" -c 'history')
eq "history clear empties the file" "$out" "History is empty."
if [ -s "$HF" ]; then bad "history clear truncates the file"; else ok "history clear truncates the file"; fi

PE=$(printf '\033')
PCFG="$HOME/.config/kryntal/config"
mkdir -p "$HOME/.config/kryntal"
pcfg() { printf '%s\n' "symbol_root = >" "$@" > "$PCFG"; }
ABSBIN=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
pr() { (cd "$1" && "$ABSBIN" -c "$2" 2>&1); }

mkdir -p "$HOME/projects/alpha/beta/gamma/delta"
DEEP="$HOME/projects/alpha/beta/gamma/delta"

pcfg 'prompt = "%d %p "'
eq "prompt shows ~ in the home directory" "$(pr "$HOME" prompt)" "~ > "
eq "prompt shows a path below home" "$(pr "$HOME/projects/alpha" prompt)" "~/projects/alpha > "
eq "prompt shows the root directory" "$(pr / prompt)" "/ > "
eq "prompt shows a path outside home in full" "$(pr /usr prompt)" "/usr > "

pcfg 'prompt = "%d"' 'dir_max = 20'
eq "a long path keeps the tail behind an ellipsis" "$(pr "$DEEP" prompt)" "~/.../gamma/delta"
eq "a short path is not touched with dir_max" "$(pr "$HOME/projects" prompt)" "~/projects"
pcfg 'prompt = "%d"' 'dir_max = 20' 'dir_keep = 1'
eq "dir_keep = 1 keeps one component" "$(pr "$DEEP" prompt)" "~/.../delta"
pcfg 'prompt = "%d"' 'dir_max = 20' 'dir_ellipsis = "~~"'
eq "dir_ellipsis changes the ellipsis" "$(pr "$DEEP" prompt)" "~/~~/gamma/delta"
pcfg 'prompt = "%d"' 'dir_max = 20' 'dir_style = fish'
eq "dir_style = fish abbreviates the leading components" "$(pr "$DEEP" prompt)" "~/p/a/b/gamma/delta"
mkdir -p "$HOME/wide/日本語日本語日本語"
pcfg 'prompt = "%d"' 'dir_max = 10'
eq "wide characters count as two columns in dir_max" "$(pr "$HOME/wide/日本語日本語日本語" prompt)" "...日本語"

pcfg 'prompt = "%d"' 'dir_max = 0'
eq "dir_max = 0 disables shortening" "$(pr "$DEEP" prompt)" "~/projects/alpha/beta/gamma/delta"
pcfg 'prompt = "%D"' 'dir_max = 10'
eq "%D is never shortened" "$(pr "$DEEP" prompt)" "~/projects/alpha/beta/gamma/delta"

LONGN=$(printf 'x%.0s' $(seq 1 50))
mkdir -p "$HOME/$LONGN"
pcfg 'prompt = "%d"' 'dir_max = 12'
eq "one huge component is cut from the left" "$(pr "$HOME/$LONGN" prompt)" "...xxxxxxxxx"
mkdir -p "$HOME/каталог-очень-длинный"
eq "shortening counts UTF-8 characters" "$(pr "$HOME/каталог-очень-длинный" prompt)" "...ь-длинный"

ESCD=$(printf 'e\033[31mx')
mkdir -p "$HOME/$ESCD"
pcfg 'prompt = "%d"' 'dir_max = 0'
out=$(pr "$HOME/$ESCD" prompt)
lacks "control characters in a path are neutralised" "$out" "$PE"

pcfg 'prompt = "[%s]"'
eq "no status indicator after success" "$(pr / 'true; prompt')" "[]"
eq "status indicator after failure" "$(pr / 'false; prompt')" "[ rc=1]"
eq "status indicator shows the exit code" "$(pr / 'exit_code() { return 7; }; exit_code; prompt')" "[ rc=7]"
eq "command not found is shown as 127" "$(pr / 'nonexistent_cmd_zz 2>/dev/null; prompt')" "[ rc=127]"
pcfg 'prompt = "[%s]"' 'status_error = "x"' 'status_ok = "ok"'
eq "status_error is configurable" "$(pr / 'false; prompt')" "[ x1]"
eq "status_ok is configurable" "$(pr / 'true; prompt')" "[ ok]"
pcfg 'prompt = "[%s]"' 'separator = " | "'
eq "separator is configurable" "$(pr / 'false; prompt')" "[ | rc=1]"
pcfg 'prompt = "%e/%r/%|/%%"'
eq "%e %r %| and %% expand" "$(pr / 'false; prompt')" "1/0ms/ /%"
pcfg 'prompt = "%p"' 'symbol = ">>"' 'symbol_root = ""' 'symbol_error = "!!"'
eq "symbol is configurable" "$(pr / 'true; prompt')" ">>"
eq "symbol_error replaces the symbol after a failure" "$(pr / 'false; prompt')" "!!"
pcfg 'prompt = "%p"' 'symbol = ">>"' 'symbol_root = "#"'
if [ "$(id -u)" = 0 ]; then
	eq "symbol_root is used by root" "$(pr / prompt)" "#"
else
	eq "symbol is used by a regular user" "$(pr / prompt)" ">>"
fi
pcfg 'prompt = "%T."'
eq "duration segment is empty for an instant command" "$(pr / 'true; prompt')" "."

pcfg 'prompt = "%t"'
out=$(pr / prompt)
case $out in [0-9][0-9]:[0-9][0-9]) ok "%t prints HH:MM" ;; *) bad "%t prints HH:MM (got '$out')" ;; esac
pcfg 'prompt = "%u@%h"'
out=$(pr / prompt)
case $out in ?*@?*) ok "%u and %h are filled" ;; *) bad "%u and %h are filled (got '$out')" ;; esac

pcfg 'prompt = "%{dir}%d%{/}"'
eq "palette default colours the directory" "$(pr / 'prompt -c')" "${PE}[1;36m/${PE}[0m"
eq "colours are off without -c on a pipe" "$(pr / prompt)" "/"
pcfg 'prompt = "%{dir}%d%{/}"' 'palette = nord'
eq "palette nord uses truecolor" "$(pr / 'prompt -c')" "${PE}[38;2;136;192;208m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'palette = mono'
eq "palette mono uses attributes only" "$(pr / 'prompt -c')" "${PE}[1m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'palette = none'
eq "palette none emits no colour" "$(pr / 'prompt -c')" "/"
pcfg 'prompt = "%{dir}%d%{/}"' 'palette = solarized'
eq "palette solarized uses 256 colours" "$(pr / 'prompt -c')" "${PE}[38;5;37m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'palette = dracula'
has "palette dracula is known" "$(pr / 'prompt -c')" "${PE}[38;2;139;233;253m"
pcfg 'prompt = "%{dir}%d%{/}"' 'palette = nord' 'color_dir = "bold+red"'
eq "color_dir overrides the palette" "$(pr / 'prompt -c')" "${PE}[1;31m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'color_dir = none'
eq "color_dir = none removes the colour" "$(pr / 'prompt -c')" "/"
pcfg 'prompt = "%{bold+#ff8800}%p%{/}"' 'symbol = x' 'symbol_root = ""'
eq "inline colours accept bold and hex" "$(pr / 'prompt -c')" "${PE}[1;38;2;255;136;0mx${PE}[0m"
pcfg 'prompt = "%{208}%p%{on_blue}%p"' 'symbol = x' 'symbol_root = ""'
eq "inline colours accept 256 colours and backgrounds, and the prompt is closed" "$(pr / 'prompt -c')" "${PE}[38;5;208mx${PE}[44mx${PE}[0m"
pcfg 'prompt = "%{state}%p%{/}"' 'symbol = x' 'symbol_root = ""'
eq "state colour is green after success" "$(pr / 'true; prompt -c')" "${PE}[32mx${PE}[0m"
eq "state colour is red after failure" "$(pr / 'false; prompt -c')" "${PE}[1;31mx${PE}[0m"
pcfg 'prompt = "%s"'
eq "status segment is coloured with the error colour" "$(pr / 'false; prompt -c')" " ${PE}[1;31mrc=1${PE}[0m"
pcfg 'prompt = "%{bright_green}%p"' 'symbol = x' 'symbol_root = ""'
eq "bright colours are known" "$(pr / 'prompt -c')" "${PE}[92mx${PE}[0m"

pcfg 'prompt = "%z"' 'palette = nothing' 'color_dir = nope' 'dir_max = 3' 'dir_keep = 0' 'dir_style = zig' 'duration_min = x' 'symbol = ""' 'prompt_cont = "%{bogus}"' 'prompt = "%{red"'
err=$("$BIN" -c 'true' 2>&1)
has "bad prompt token is reported" "$err" "config:2: invalid value, ignored"
has "unknown palette is reported" "$err" "config:3: invalid value, ignored"
has "bad colour is reported" "$err" "config:4: invalid value, ignored"
has "too small dir_max is reported" "$err" "config:5: invalid value, ignored"
has "bad dir_keep is reported" "$err" "config:6: invalid value, ignored"
has "bad dir_style is reported" "$err" "config:7: invalid value, ignored"
has "bad duration_min is reported" "$err" "config:8: invalid value, ignored"
has "empty symbol is reported" "$err" "config:9: invalid value, ignored"
has "bad prompt_cont colour is reported" "$err" "config:10: invalid value, ignored"
has "unterminated colour brace is reported" "$err" "config:11: invalid value, ignored"
out=$("$BIN" -c 'config' 2>/dev/null)
has "bad values fall back to the default prompt" "$out" 'prompt = %{dir}%d%{/}%g%s%T %{state}%p%{/} '
has "config shows the palette" "$out" "palette = default"
has "config shows dir_max" "$out" "dir_max = 40"
has "config shows dir_style" "$out" "dir_style = truncate"
has "config shows duration_min" "$out" "duration_min = 1000"

pcfg 'prompt = "100%%"'
eq "a literal percent sign works" "$(pr / prompt)" "100%"
out=$("$BIN" -c 'prompt x' 2>&1)
has "prompt rejects an unknown argument" "$out" "usage: prompt [-c]"
"$BIN" -c 'prompt x' >/dev/null 2>&1
eq "prompt usage error is status 2" "$?" "2"
out=$("$BIN" -c 'help')
has "help lists prompt" "$out" "prompt [-c]"
out=$(KRYNTAL_LANG=ru "$BIN" -c 'help')
has "help lists prompt in Russian" "$out" "показать приглашение"

rm -f "$PCFG"
rm -rf "$HOME/projects" "$HOME/$LONGN" "$HOME/каталог-очень-длинный" "$HOME/$ESCD"

if command -v python3 >/dev/null 2>&1; then
	TESTDIR=$(cd "$(dirname "$0")" && pwd)
	PBIN=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
	pty() { python3 "$TESTDIR/ptydrive.py" "$PBIN" "$@" 2>&1; }
	fields() { awk -F'\t' -v f="$1" '{ printf "%s%s", (NR > 1 ? "|" : ""), $f }' "$HF"; }

	rm -rf "$HOME/.config/kryntal"
	pty 'true\r' 'false\r' 'echo hi\r' 'sleep 0.3\r' 'exit 3\r' >/dev/null
	eq "interactive commands are recorded" "$(fields 4)" "true|false|echo hi|sleep 0.3|exit 3"
	eq "exit codes are recorded" "$(fields 3)" "0|1|0|0|3"
	out=$(awk -F'\t' '$4 == "sleep 0.3" && $2 >= 250 && $2 < 5000 { print "ok" }' "$HF")
	eq "duration is recorded in milliseconds" "$out" "ok"
	out=$(awk -F'\t' '$1 > 1700000000 { n++ } END { print n }' "$HF")
	eq "start time is recorded" "$out" "5"
	eq "history file is private" "$(stat -c %a "$HF")" "600"
	eq "history directory is private" "$(stat -c %a "$HOME/.config/kryntal")" "700"

	out=$(TZ=UTC "$BIN" -c 'history 1')
	has "history shows what the session recorded" "$out" "rc=3"

	rm -f "$HF"
	out=$(pty 'echo hi\r' 'history\r' '\004')
	has "history shows earlier commands in the session" "$out" "echo hi"
	has "history shows the exit code in the session" "$out" "rc=0"

	rm -f "$HF"
	out=$(pty 'echo alpha1\r' 'echo beta2\r' 'echo alpha3\r' '\022alp\r' '\004')
	has "Ctrl+R shows the search prompt" "$out" "(reverse-i-search)\`alp': echo alpha3"
	eq "Ctrl+R then Enter runs the match" "$(fields 4)" "echo alpha1|echo beta2|echo alpha3|echo alpha3"

	rm -f "$HF"
	pty 'echo alpha1\r' 'echo alpha2\r' '\022alp\022\r' '\004' >/dev/null
	eq "a second Ctrl+R finds an older match" "$(fields 4)" "echo alpha1|echo alpha2|echo alpha1"

	rm -f "$HF"
	pty 'echo alpha1\r' 'echo alpha2\r' '\022alp\022\022\r' '\004' >/dev/null
	eq "Ctrl+R past the oldest match keeps the last one" "$(fields 4)" "echo alpha1|echo alpha2|echo alpha1"

	rm -f "$HF"
	out=$(pty 'echo one\r' '\022zzz' '\033' '\r' '\004')
	has "Ctrl+R reports a failed search" "$out" "(failed reverse-i-search)\`zzz'"
	eq "Esc cancels the search and the empty line is not recorded" "$(fields 4)" "echo one"

	rm -f "$HF"
	pty 'echo one\r' '\022on' '\007' 'echo two\r' '\004' >/dev/null
	eq "Ctrl+G cancels the search" "$(fields 4)" "echo one|echo two"

	rm -f "$HF"
	pty 'echo one\r' 'echo two\r' '\022on\033[D\033[C\r' '\004' >/dev/null
	eq "an arrow key leaves the search with the match" "$(fields 4)" "echo one|echo two|echo one"

	rm -f "$HF"
	pty 'echo one\r' '\022on\177\177\177\177\177' '\033' 'echo x\r' '\004' >/dev/null
	eq "Backspace in the search keeps the shell alive" "$(fields 4)" "echo one|echo x"

	rm -f "$HF"
	out=$(KRYNTAL_LANG=ru pty 'echo one\r' '\022one' '\033' '\004')
	has "the search prompt is translated" "$out" "(поиск-назад)"

	rm -f "$HF"
	out=$(pty 'echo привет\r' '\022прив\r' '\004')
	eq "Ctrl+R matches UTF-8 text" "$(fields 4)" "echo привет|echo привет"

	rm -f "$HF"
	pty 'echo up1\r' 'echo up2\r' '\033[A\033[A\r' '\033[A\033[A\033[A\033[B\r' '\004' >/dev/null
	eq "Up and Down browse the history" "$(fields 4)" "echo up1|echo up2|echo up1|echo up2"

	rm -f "$HF"
	out=$(pty 'echo bcd\001\033[C\033[C\033[C\033[C\033[Ca\r' 'echo xyz\033[D\033[D\013\031\r' 'echo abя\177\r' 'echo no\003echo yes\r' '\004')
	eq "line editing keys" "$(fields 4)" "echo abcd|echo xyz|echo ab|echo yes"

	rm -f "$HF"
	pty 'f() {\r' 'echo in-f\r' '}\r' 'f\r' '\004' >/dev/null
	eq "a multi-line definition is one entry" "$(fields 4)" 'f() {\necho in-f\n}|f'

	rm -f "$HF"
	out=$(pty 'echo keep\r' 'history clear\r' 'history\r' '\004')
	eq "history clear in a session leaves only later commands" "$(fields 4)" "history"
	has "history is empty after clear" "$out" "History is empty."

	rm -f "$HF"
	out=$(PTY_COLS=20 pty 'echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\033[D\033[D\177\r' '\004')
	eq "long lines wrap and edit correctly" "$(fields 4)" "echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"

	E=$(printf '\033')
	BEL=$(printf '\007')
	TD="$TMP/tabdir"
	mkdir -p "$TD/subdir"
	: > "$TD/alpha_one.txt"
	: > "$TD/alpha_two.txt"
	: > "$TD/beta file.txt"

	rm -f "$HF"
	out=$(pty 'echo "a b" -x $HOME | ls\r' '\004')
	has "a built-in is highlighted bold green" "$out" "${E}[1;32mecho${E}[0m"
	has "a quoted string is highlighted yellow" "$out" "${E}[33m\"a b\""
	has "a flag is highlighted cyan" "$out" "${E}[36m-x"
	has "a variable is highlighted blue" "$out" "${E}[34m\$HOME"
	has "a pipe is highlighted magenta" "$out" "${E}[35m|"
	has "an external command is highlighted green" "$out" "${E}[32mls${E}[0m"

	out=$(pty 'nosuchcmd_zq\r' '\004')
	has "an unknown command is highlighted red" "$out" "${E}[31mnosuchcmd_zq"

	out=$(pty 'alias zzq=ls\r' 'zzq' '\003' 'zq_fn() { :; }\r' 'zq_fn' '\003' '\004')
	has "an alias is highlighted bold cyan" "$out" "${E}[1;36mzzq"
	has "a function is highlighted bold magenta" "$out" "${E}[1;35mzq_fn"

	out=$(pty 'echo /tmp "x y" # note\r' '\004')
	has "an existing path is underlined" "$out" "${E}[4m/tmp"
	has "a comment is highlighted grey" "$out" "${E}[90m# note"

	out=$(pty "cd $TD\r" 'echo subdir nothere\r' '\004')
	has "a relative path is underlined" "$out" "${E}[4msubdir"
	lacks "a missing path is not underlined" "$out" "${E}[4mnothere"

	out=$(pty 'echo "unterminated' '\003' '\004')
	has "an unterminated quote is highlighted" "$out" "${E}[33m\"unterminated"

	out=$(pty 'echo привет "мир"\r' '\004')
	has "UTF-8 words survive highlighting" "$out" "привет"

	out=$(NO_COLOR=1 pty 'echo hi\r' '\004')
	lacks "NO_COLOR disables highlighting" "$out" "${E}[1;32m"

	printf 'highlight = off\n' > "$HOME/.config/kryntal/config"
	out=$(pty 'echo hi\r' '\004')
	lacks "highlight = off disables highlighting" "$out" "${E}[1;32m"
	out=$(printf 'config\n' | "$BIN")
	has "config shows highlight off" "$out" "highlight = off"
	has "config shows suggest on" "$out" "suggest = on"
	printf 'highlight = maybe\nsuggest = 2\n' > "$HOME/.config/kryntal/config"
	err=$(printf 'lang\n' | "$BIN" 2>&1 >/dev/null)
	has "bad highlight value is reported" "$err" "config:1: invalid value, ignored"
	has "bad suggest value is reported" "$err" "config:2: invalid value, ignored"
	rm -f "$HOME/.config/kryntal/config"

	rm -f "$HF"
	pty 'ech\thi\r' '\004' >/dev/null
	eq "Tab completes a command name" "$(fields 4)" "echo hi"

	rm -f "$HF"
	pty 'histo\t5\r' '\004' >/dev/null
	eq "Tab completes a Kryntal built-in" "$(fields 4)" "history 5"

	rm -f "$HF"
	pty 'alias zzq=true\r' 'zz\tX\r' 'zq_fn() { :; }\r' 'zq_f\tX\r' '\004' >/dev/null
	eq "Tab completes aliases and functions" "$(fields 4)" 'alias zzq=true|zzq X|zq_fn() { :; }|zq_fn X'

	rm -f "$HF"
	out=$(pty 'echo zzzqq_none\t' '\003' '\004')
	has "Tab with no match rings the bell" "$out" "$BEL"

	rm -f "$HF"
	pty "cd $TD\r" 'echo alpha_o\tX\r' 'echo sub\tX\r' 'echo be\tX\r' '\004' >/dev/null
	eq "Tab completes files, directories and escapes spaces" "$(fields 4)" "cd $TD|echo alpha_one.txt X|echo subdir/X|echo beta\\\\ file.txt X"

	rm -f "$HF"
	pty "cd $TD\r" 'echo "be\tX\r' "echo 'be\tX\r" '\004' >/dev/null
	eq "Tab completes inside quotes and closes them" "$(fields 4)" "cd $TD|echo \"beta file.txt\" X|echo 'beta file.txt' X"

	rm -f "$HF"
	out=$(pty "cd $TD\r" 'echo alp\t' '\t' '\003' '\004')
	has "a second Tab lists the variants" "$out" "alpha_one.txt  alpha_two.txt"

	rm -f "$HF"
	pty "cd $TD\r" 'echo alp\to\tX\r' '\004' >/dev/null
	eq "Tab extends the common prefix first" "$(fields 4)" "cd $TD|echo alpha_one.txt X"

	rm -f "$HF"
	pty "cd $TD\r" ': < alpha_o\tX\r' 'cd su\t\r' '\004' >/dev/null
	eq "cd completes directories and redirects complete files" "$(fields 4)" "cd $TD|: < alpha_one.txt X|cd subdir/"

	rm -f "$HF"
	pty 'ls --versi\tX\r' 'echo -\tX\r' '\004' >/dev/null
	eq "Tab completes flags" "$(fields 4)" "ls --version X|echo -n X"

	rm -f "$HF"
	pty 'true --learned-flag\r' 'true --lea\tX\r' '\004' >/dev/null
	eq "Tab completes flags seen in the history" "$(fields 4)" "true --learned-flag|true --learned-flag X"

	rm -f "$HF"
	KRYNTAL_TVARX=1 pty 'echo $KRYNTAL_TV\t/x\r' 'echo ${KRYNTAL_TV\tX\r' '\004' >/dev/null
	eq "Tab completes variable names" "$(fields 4)" 'echo $KRYNTAL_TVARX/x|echo ${KRYNTAL_TVARX}X'

	rm -f "$HF"
	pty 'lang e\tX\r' 'export KRYNTAL_ZQV=1\r' 'unset KRYNTAL_ZQ\tX\r' '\004' >/dev/null
	eq "Tab completes built-in arguments" "$(fields 4)" 'lang en X|export KRYNTAL_ZQV=1|unset KRYNTAL_ZQV X'

	PB="$TMP/pbin"
	mkdir -p "$PB"
	n=100
	while [ "$n" -le 210 ]; do
		: > "$PB/kzq$n"
		chmod 755 "$PB/kzq$n"
		n=$((n + 1))
	done
	out=$(PATH="$PB:$PATH" pty 'kzq\t' 'n' '\004')
	has "many variants ask before listing" "$out" "Display all 111 possibilities? (y or n)"
	lacks "answering n does not list" "$out" "kzq150"
	out=$(PATH="$PB:$PATH" pty 'kzq\t' 'y' '\004')
	has "answering y lists the variants" "$out" "kzq150"
	out=$(PATH="$PB:$PATH" KRYNTAL_LANG=ru pty 'kzq\t' 'n' '\004')
	has "the list question is translated" "$out" "Показать все варианты (111)"

	rm -f "$HF"
	out=$(pty 'echo alpha-beta\r' 'echo al' '\003' '\004')
	has "a history suggestion is shown in grey" "$out" "${E}[90mpha-beta"

	rm -f "$HF"
	pty 'echo alpha-beta\r' 'echo al\033[C\r' '\004' >/dev/null
	eq "Right accepts the suggestion" "$(fields 4)" "echo alpha-beta|echo alpha-beta"

	rm -f "$HF"
	pty 'echo alpha-beta\r' 'echo al\006\r' '\004' >/dev/null
	eq "Ctrl+F accepts the suggestion" "$(fields 4)" "echo alpha-beta|echo alpha-beta"

	rm -f "$HF"
	pty 'echo alpha-beta\r' 'echo al\r' '\004' >/dev/null
	eq "Enter does not take the suggestion" "$(fields 4)" "echo alpha-beta|echo al"

	rm -f "$HF"
	pty 'echo alpha-beta\r' 'echo al\033[D\033[C\r' '\004' >/dev/null
	eq "Right inside the line only moves the cursor" "$(fields 4)" "echo alpha-beta|echo al"

	rm -f "$HF"
	pty 'echo alpha-beta gamma\r' 'echo al\033[1;5C\r' '\004' >/dev/null
	eq "Ctrl+Right accepts one word of the suggestion" "$(fields 4)" "echo alpha-beta gamma|echo alpha-beta"

	rm -f "$HF"
	pty 'echo one\r' 'echo two\r' 'echo \033[C\r' '\004' >/dev/null
	eq "the newest matching entry is suggested" "$(fields 4)" "echo one|echo two|echo two"

	rm -f "$HF"
	pty 'echo alpha-beta\r' 'zzz\033[C\r' '\004' >/dev/null
	eq "Right without a suggestion does nothing" "$(fields 4)" "echo alpha-beta|zzz"

	printf 'suggest = off\n' > "$HOME/.config/kryntal/config"
	rm -f "$HF"
	out=$(pty 'echo alpha-beta\r' 'echo al' '\003' '\004')
	lacks "suggest = off hides the suggestion" "$out" "${E}[90m"
	rm -f "$HOME/.config/kryntal/config"

	rm -f "$HF"
	out=$(PTY_COLS=20 pty 'echo aaaaaaaaaaaaaaaaaaaaaaaaaa\r' 'echo aaaaaaaaaaaaaaaaaa\033[C\r' '\004')
	eq "a wrapped suggestion is accepted" "$(fields 4)" "echo aaaaaaaaaaaaaaaaaaaaaaaaaa|echo aaaaaaaaaaaaaaaaaaaaaaaaaa"

	pcfg 'prompt = "%d %s%T%p "' 'palette = none' 'duration_min = 100'
	out=$(pty 'cd\r' '\004')
	has "interactive prompt shows the directory" "$out" "~ >"
	out=$(pty 'false\r' '\004')
	has "interactive prompt shows the exit code after a failure" "$out" "rc=1>"
	out=$(pty 'true\r' '\004')
	lacks "interactive prompt hides the exit code after success" "$out" "rc="
	out=$(pty 'sleep 0.3\r' '\004')
	if printf '%s' "$out" | grep -Eq ' [0-9]{3}ms>'; then ok "interactive prompt shows the duration in ms"; else bad "interactive prompt shows the duration in ms"; fi
	out=$(pty 'sleep 1.2\r' '\004')
	if printf '%s' "$out" | grep -Eq ' 1\.[2-4]s>'; then ok "interactive prompt shows the duration in seconds"; else bad "interactive prompt shows the duration in seconds"; fi
	out=$(pty 'true\r' '\004')
	lacks "a fast command shows no duration" "$out" "ms>"
	pcfg 'prompt = "%d %T%p "' 'palette = none'
	out=$(pty 'sleep 0.3\r' '\004')
	lacks "duration_min hides a short duration" "$out" "ms>"

	pcfg 'prompt = "%{dir}%d%{/} %p "'
	out=$(pty 'true\r' '\004')
	has "interactive prompt is coloured" "$out" "${PE}[1;36m"
	out=$(NO_COLOR=1 pty 'true\r' '\004')
	lacks "NO_COLOR disables prompt colours" "$out" "${PE}[1;36m"

	pcfg 'prompt = "%d> "' 'prompt_cont = "..> "'
	out=$(pty 'f() {\r' '\003' '\004')
	has "prompt_cont sets the continuation prompt" "$out" "..> "
	pcfg 'prompt = "%{red}%d%{/}> "'
	rm -f "$HF"
	out=$(PTY_COLS=20 pty 'echo aaaaaaaaaaaaaaaaaaaaaaaaaa\r' '\004')
	eq "a coloured prompt does not disturb wrapped lines" "$(fields 4)" "echo aaaaaaaaaaaaaaaaaaaaaaaaaa"
	rm -f "$PCFG"
else
	printf 'skip interactive history tests (python3 not found)\n'
fi

THEMES_SRC=$(cd "$(dirname "$0")/../themes" 2>/dev/null && pwd)
TD="$HOME/.config/kryntal/themes"
mkdir -p "$TD"

pcfg 'prompt = "%{dir}%d%{/}"' 'theme = mine'
printf 'color_dir = bold+red\n' > "$TD/mine.theme"
eq "a user theme sets a role colour" "$(pr / 'prompt -c')" "${PE}[1;31m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = mine' 'palette = nord'
eq "a theme beats the palette" "$(pr / 'prompt -c')" "${PE}[1;31m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = mine' 'color_dir = "#00ff00"'
eq "color_dir in the config beats the theme" "$(pr / 'prompt -c')" "${PE}[38;2;0;255;0m/${PE}[0m"
pcfg 'prompt = "%{ok}x%{/}"' 'theme = mine'
eq "roles missing from a theme come from the palette" "$(pr / 'prompt -c')" "${PE}[32mx${PE}[0m"
printf 'palette = nord\n' > "$TD/based.theme"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = based'
eq "a theme can pick a base palette" "$(pr / 'prompt -c')" "${PE}[38;2;136;192;208m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = based' 'palette = dracula'
eq "an explicit palette beats the base palette of a theme" "$(pr / 'prompt -c')" "${PE}[38;2;139;233;253m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = nord'
eq "a built-in palette name works as a theme" "$(pr / 'prompt -c')" "${PE}[38;2;136;192;208m/${PE}[0m"
printf 'color_dir = red\n' > "$TD/nord.theme"
eq "a user theme shadows the built-in one" "$(pr / 'prompt -c')" "${PE}[31m/${PE}[0m"
rm -f "$TD/nord.theme"
pcfg 'prompt = "%{git_dirty}x%{/}"' 'theme = gitc'
printf 'color_git_dirty = "#ff0000"\n' > "$TD/gitc.theme"
eq "a theme can set the git roles" "$(pr / 'prompt -c')" "${PE}[38;2;255;0;0mx${PE}[0m"

pcfg 'theme = nosuchtheme'
err=$("$BIN" -c 'true' 2>&1)
has "a missing theme is reported with its line" "$err" "config:2: theme not found, ignored"
out=$("$BIN" -c 'config' 2>/dev/null)
has "a missing theme is dropped" "$out" "theme = "
lacks "a missing theme is not kept" "$out" "nosuchtheme"
pcfg 'theme = ../evil'
err=$("$BIN" -c 'true' 2>&1)
has "a theme name with a path is rejected" "$err" "config:2: invalid value, ignored"
pcfg 'theme = ""'
err=$("$BIN" -c 'true' 2>&1)
has "an empty theme name is rejected" "$err" "config:2: invalid value, ignored"
pcfg 'theme = ru-test'
printf '# note\n\ncolor_dir = nope\nbogus = 1\njunk\npalette = nothing\ncolor_ok = red\n' > "$TD/ru-test.theme"
err=$("$BIN" -c 'true' 2>&1)
has "a bad theme value is reported with the theme file" "$err" "ru-test.theme:3: invalid value, ignored"
has "an unknown theme key is reported" "$err" "ru-test.theme:4: unknown key, ignored"
has "an invalid theme line is reported" "$err" "ru-test.theme:5: invalid line, ignored"
has "a bad theme palette is reported" "$err" "ru-test.theme:6: invalid value, ignored"
pcfg 'prompt = "%{ok}x%{/}"' 'theme = ru-test'
eq "valid lines of a damaged theme still apply" "$(cd / && "$ABSBIN" -c 'prompt -c' 2>/dev/null)" "${PE}[31mx${PE}[0m"
err=$(KRYNTAL_LANG=ru "$BIN" -c 'true' 2>&1)
has "theme warnings are translated" "$err" "ru-test.theme:3: некорректное значение, пропущено"
pcfg 'theme = gone'
err=$(KRYNTAL_LANG=ru "$BIN" -c 'true' 2>&1)
has "a missing theme is reported in Russian" "$err" "тема не найдена, пропущена"

mkdir -p "$TMP/othertheme" "$TMP/xdg/kryntal/themes"
printf 'color_dir = cyan\n' > "$TMP/othertheme/envt.theme"
printf 'color_dir = magenta\n' > "$TMP/xdg/kryntal/themes/xdgt.theme"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = envt'
eq "KRYNTAL_THEMES selects the directory" "$(cd / && KRYNTAL_THEMES="$TMP/othertheme" "$ABSBIN" -c 'prompt -c' 2>&1)" "${PE}[36m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = xdgt'
eq "XDG_CONFIG_HOME moves the themes directory" "$(cd / && KRYNTAL_CONFIG="$PCFG" XDG_CONFIG_HOME="$TMP/xdg" "$ABSBIN" -c 'prompt -c' 2>&1)" "${PE}[35m/${PE}[0m"
pcfg 'prompt = "%{dir}%d%{/}"' 'theme = envt'
err=$(cd / && "$ABSBIN" -c 'true' 2>&1)
has "a theme outside the themes directory is not found" "$err" "theme not found"

pcfg 'prompt = "%{dir}%d%{/}"' 'theme = mine'
out=$("$BIN" -c 'theme' 2>&1)
has "theme lists the built-in themes" "$out" "nord"
has "theme lists user themes" "$out" "mine"
has "theme marks the active theme" "$out" "* mine"
has "theme labels the source" "$out" "user"
has "theme shows a header" "$out" "Themes (* marks the active one):"
out=$(KRYNTAL_LANG=ru "$BIN" -c 'theme' 2>&1)
has "theme list is translated" "$out" "пользовательская"
out=$(pr / 'theme nord; prompt -c')
has "theme NAME switches the theme for the session" "$out" "${PE}[38;2;136;192;208m/${PE}[0m"
has "theme NAME confirms the switch" "$out" "Theme switched to nord for this session."
out=$(KRYNTAL_LANG=ru "$BIN" -c 'theme nord' 2>&1)
has "the theme switch message is translated" "$out" "Тема переключена на nord для текущего сеанса."
out=$(pr / 'theme nord; theme' )
has "the session theme is the active one in the list" "$out" "* nord"
out=$(pr / 'theme nosuch; echo rc=$?; prompt -c')
has "an unknown theme is reported" "$out" "kryntal: theme: unknown theme: nosuch"
has "an unknown theme gives status 1" "$out" "rc=1"
has "an unknown theme keeps the active theme" "$out" "${PE}[1;31m/${PE}[0m"
out=$(pr / 'theme a b; echo rc=$?')
has "theme with too many arguments is a usage error" "$out" "usage: theme [NAME]"
has "theme usage gives status 2" "$out" "rc=2"
out=$(pr / 'theme ../x; echo rc=$?')
has "a bad theme name is unknown" "$out" "unknown theme: ../x"
out=$("$BIN" -c 'help')
has "help lists theme" "$out" "theme [NAME]"
out=$("$BIN" --help)
has "usage lists KRYNTAL_THEMES" "$out" "KRYNTAL_THEMES"
out=$("$BIN" -c 'config' 2>/dev/null)
has "config shows the theme" "$out" "theme = mine"

if [ -n "$THEMES_SRC" ]; then
	N_SHIPPED=0
	for f in "$THEMES_SRC"/*.theme; do
		[ -f "$f" ] || continue
		name=$(basename "$f" .theme)
		N_SHIPPED=$((N_SHIPPED + 1))
		pcfg 'prompt = "%d"' "theme = $name"
		err=$(KRYNTAL_THEMES="$THEMES_SRC" "$BIN" -c 'true' 2>&1)
		eq "shipped theme $name loads without warnings" "$err" ""
		roles=$(grep -c '^color_' "$f")
		eq "shipped theme $name sets all 12 roles" "$roles" "12"
	done
	if [ "$N_SHIPPED" -ge 8 ]; then ok "at least 8 shipped themes"; else bad "at least 8 shipped themes"; fi
	pcfg 'prompt = "%{dir}%d%{/}"' 'theme = gruvbox'
	eq "a shipped theme colours the prompt" "$(cd / && KRYNTAL_THEMES="$THEMES_SRC" "$ABSBIN" -c 'prompt -c' 2>&1)" "${PE}[38;2;131;165;152m/${PE}[0m"
fi

pcfg 'prompt = "[%g]"' 'separator = ""' 'git = maybe' 'git_timeout = 5' 'git_max = 2'
err=$("$BIN" -c 'true' 2>&1)
has "a bad git switch is reported" "$err" "config:4: invalid value, ignored"
has "a too small git_timeout is reported" "$err" "config:5: invalid value, ignored"
has "a too small git_max is reported" "$err" "config:6: invalid value, ignored"
pcfg 'git_prefix = "0123456789012345678901234567890123"' 'git_dirty = ""' 'git_clean = "a"'
err=$("$BIN" -c 'true' 2>&1)
has "a too long git_prefix is reported" "$err" "config:2: invalid value, ignored"
lacks "an empty git_dirty is a valid value" "$err" "config:3:"
pcfg 'prompt = "x"'
out=$("$BIN" -c 'config' 2>/dev/null)
has "config shows git" "$out" "git = on"
has "config shows git_timeout" "$out" "git_timeout = 500"
has "config shows git_max" "$out" "git_max = 24"
has "config shows git_dirty" "$out" "git_dirty = *"
has "config shows git_staged" "$out" "git_staged = +"
has "config shows git_untracked" "$out" "git_untracked = ?"

if command -v git >/dev/null 2>&1; then
	export GIT_CONFIG_NOSYSTEM=1
	GR="$TMP/repo"
	mkdir -p "$GR/sub/deep"
	git init -q "$GR" 2>/dev/null
	git -C "$GR" symbolic-ref HEAD refs/heads/main
	printf 'one\n' > "$GR/a.txt"
	git -C "$GR" add a.txt
	git -C "$GR" -c user.name=t -c user.email=t@t commit -qm init

	pcfg 'prompt = "[%g]"' 'separator = ""'
	eq "no git segment outside a repository" "$(pr "$TMP" prompt)" "[]"
	eq "a clean repository shows the branch" "$(pr "$GR" prompt)" "[main]"
	eq "a subdirectory shows the branch" "$(pr "$GR/sub/deep" prompt)" "[main]"
	pcfg 'prompt = "%b"'
	eq "%b prints only the branch name" "$(pr "$GR" prompt)" "main"
	eq "%b is empty outside a repository" "$(pr "$TMP" prompt)" ""
	pcfg 'prompt = "[%g]"' 'separator = ""'

	printf 'two\n' >> "$GR/a.txt"
	eq "an unstaged change is dirty" "$(pr "$GR" prompt)" "[main *]"
	git -C "$GR" add a.txt
	eq "a staged change is staged" "$(pr "$GR" prompt)" "[main +]"
	printf 'three\n' >> "$GR/a.txt"
	eq "staged and dirty are shown together" "$(pr "$GR" prompt)" "[main +*]"
	printf 'x\n' > "$GR/new.txt"
	eq "an untracked file is shown after the others" "$(pr "$GR" prompt)" "[main +*?]"
	pcfg 'prompt = "%G"'
	eq "%G prints only the indicators" "$(pr "$GR" prompt)" "+*?"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_dirty = "!"' 'git_staged = "S"' 'git_untracked = "U"'
	eq "indicator symbols are configurable" "$(pr "$GR" prompt)" "[main S!U]"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_dirty = ""'
	eq "an empty symbol hides the indicator" "$(pr "$GR" prompt)" "[main +?]"
	git -C "$GR" checkout -q -- a.txt 2>/dev/null
	git -C "$GR" reset -q
	git -C "$GR" checkout -q -- a.txt
	eq "only an untracked file is shown" "$(pr "$GR" prompt)" "[main ?]"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_untracked = ""'
	eq "git_untracked empty skips untracked files" "$(pr "$GR" prompt)" "[main]"
	pcfg 'prompt = "[%g]"' 'separator = ""'
	rm -f "$GR/new.txt"
	eq "the repository is clean again" "$(pr "$GR" prompt)" "[main]"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_clean = "ok"'
	eq "git_clean marks a clean repository" "$(pr "$GR" prompt)" "[main ok]"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_prefix = "on "'
	eq "git_prefix goes before the branch" "$(pr "$GR" prompt)" "[on main]"
	pcfg 'prompt = "[%g]"' 'git = off'
	eq "git = off removes the segment" "$(pr "$GR" prompt)" "[]"
	pcfg 'prompt = "[%g]"'
	eq "the segment starts with the separator" "$(pr "$GR" prompt)" "[ main]"
	pcfg 'prompt = "[%g]"' 'separator = " | "'
	eq "a custom separator precedes the segment" "$(pr "$GR" prompt)" "[ | main]"

	printf 'two\n' >> "$GR/a.txt"
	pcfg 'prompt = "%g"' 'separator = ""' 'palette = default'
	eq "the git segment is coloured by role" "$(pr "$GR" 'prompt -c')" "${PE}[34mmain${PE}[0m ${PE}[31m*${PE}[0m"
	pcfg 'prompt = "%g"' 'separator = ""' 'palette = default' 'color_git = red' 'color_git_dirty = blue'
	eq "git colours can be overridden" "$(pr "$GR" 'prompt -c')" "${PE}[31mmain${PE}[0m ${PE}[34m*${PE}[0m"
	pcfg 'prompt = "%{git}x%{/}%{git_staged}y%{/}%{git_untracked}z%{/}"' 'palette = default'
	eq "git roles work as colour markers" "$(pr "$GR" 'prompt -c')" "${PE}[34mx${PE}[0m${PE}[32my${PE}[0m${PE}[33mz${PE}[0m"
	pcfg 'prompt = "%g"' 'separator = ""' 'palette = none'
	eq "palette none leaves the segment plain" "$(pr "$GR" 'prompt -c')" "main *"
	pcfg 'prompt = "%g"' 'separator = ""'
	eq "colours are dropped without a terminal" "$(pr "$GR" prompt)" "main *"
	git -C "$GR" checkout -q -- a.txt

	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_max = 6'
	git -C "$GR" checkout -q -b feature-long-name
	eq "a long branch name is shortened" "$(pr "$GR" prompt)" "[fea...]"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_max = 0'
	eq "git_max = 0 keeps the whole branch name" "$(pr "$GR" prompt)" "[feature-long-name]"
	git -C "$GR" checkout -q -b 'ветка-очень-длинная'
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_max = 8'
	eq "branch shortening counts UTF-8 characters" "$(pr "$GR" prompt)" "[ветка...]"
	git -C "$GR" checkout -q main

	git -C "$GR" checkout -q --detach
	pcfg 'prompt = "[%g]"' 'separator = ""'
	out=$(pr "$GR" prompt)
	if printf '%s' "$out" | grep -Eq '^\[@[0-9a-f]{7}\]$'; then ok "a detached HEAD shows a short hash"; else bad "a detached HEAD shows a short hash (got '$out')"; fi
	git -C "$GR" checkout -q main

	git -C "$GR" worktree add -q -b side "$TMP/wt" 2>/dev/null
	eq "a linked worktree shows its branch" "$(pr "$TMP/wt" prompt)" "[side]"
	printf 'w\n' > "$TMP/wt/w.txt"
	pcfg 'prompt = "[%g]"' 'separator = ""'
	eq "a linked worktree shows its own state" "$(pr "$TMP/wt" prompt)" "[side ?]"

	mkdir -p "$TMP/fresh"
	git init -q "$TMP/fresh" 2>/dev/null
	git -C "$TMP/fresh" symbolic-ref HEAD refs/heads/trunk
	eq "a repository without commits shows its branch" "$(pr "$TMP/fresh" prompt)" "[trunk]"
	printf 'u\n' > "$TMP/fresh/u.txt"
	eq "a repository without commits shows untracked files" "$(pr "$TMP/fresh" prompt)" "[trunk ?]"

	mkdir -p "$TMP/fakebin" "$TMP/nobin"
	printf '#!/bin/sh\nsleep 5\n' > "$TMP/fakebin/git"
	chmod +x "$TMP/fakebin/git"
	pcfg 'prompt = "[%g]"' 'separator = ""' 'git_timeout = 100'
	T0=$(date +%s)
	out=$(cd "$GR" && PATH="$TMP/fakebin:$PATH" "$ABSBIN" -c prompt 2>&1)
	T1=$(date +%s)
	eq "a hung git still shows the branch" "$out" "[main]"
	if [ $((T1 - T0)) -le 3 ]; then ok "a hung git is stopped by git_timeout"; else bad "a hung git is stopped by git_timeout"; fi
	out=$(cd "$GR" && PATH="$TMP/nobin" "$ABSBIN" -c prompt 2>&1)
	eq "a missing git binary still shows the branch" "$out" "[main]"

	printf 'two\n' >> "$GR/a.txt"
	git -C "$GR" config core.fsmonitor "touch $TMP/pwned"
	pcfg 'prompt = "[%g]"' 'separator = ""'
	eq "a hostile core.fsmonitor does not break the prompt" "$(pr "$GR" prompt)" "[main *]"
	if [ -e "$TMP/pwned" ]; then bad "a hostile core.fsmonitor is not executed"; else ok "a hostile core.fsmonitor is not executed"; fi
	git -C "$GR" config --unset core.fsmonitor
	git -C "$GR" checkout -q -- a.txt

	printf 'q\n' > "$GR/conflict.txt"
	pcfg 'prompt = "%d%g" ' 'separator = ""' 'dir_max = 0'
	out=$(pr "$GR/sub" prompt)
	has "the directory and the git segment combine" "$out" "main"
	rm -f "$GR/conflict.txt"

	if [ -n "${TESTDIR:-}" ]; then
		pcfg 'prompt = "%g> "' 'separator = ""' 'palette = none'
		out=$(cd "$GR" && python3 "$TESTDIR/ptydrive.py" "$PBIN" 'printf x >> a.txt\r' '\004' 2>&1)
		has "the interactive prompt shows the branch" "$out" "main> "
		has "the interactive prompt updates after a change" "$out" "main *> "
		git -C "$GR" checkout -q -- a.txt
	fi

	out=$(printf 'prompt\n' | (cd "$GR" && "$ABSBIN" 2>&1))
	has "a piped session renders the git segment on demand" "$out" "main"
else
	printf 'skip git prompt tests (git not found)\n'
fi
if [ -n "${TESTDIR:-}" ]; then
	pcfg 'prompt = "%d> "' 'palette = none'
	printf 'color_dir = red\n' > "$TD/zzmine.theme"
	out=$(python3 "$TESTDIR/ptydrive.py" "$PBIN" 'theme zzm\t' '\003' '\004' 2>&1)
	has "Tab completes theme names" "$out" " zzmine "
fi
rm -f "$PCFG"

FC="$TMP/flowcfg"
FD="$TMP/flowdir"
PD="$TMP/profdir"
FH="$TMP/flowhist"
rm -rf "$FD" "$PD" "$FC" "$FH"
mkdir -p "$FD" "$PD" "$TMP/ctx/a/b" "$TMP/ctx/c" "$TMP/ctx/none"
fb() { env KRYNTAL_CONFIG="$FC" KRYNTAL_FLOWS="$FD" KRYNTAL_PROFILES="$PD" KRYNTAL_HISTORY="$FH" "$ABSBIN" "$@"; }

printf '%s\n' 'flow build {' '  # a comment' '  echo compile' '  sleep 0.3' '  echo linked' '}' \
	'flow broken {' '  echo first' '  sh -c "exit 3"' '  echo NEVER' '}' \
	'flow empty {' '}' \
	'flow chain {' '  X=5' '  echo x=$X' '  flow run build' '}' \
	'flow dup {' '  echo old' '}' \
	'flow dup {' '  echo new' '}' > "$FC"
printf '%s\n' '# file flow' 'echo file-one' '' 'echo file-two' > "$FD/fromfile.flow"

out=$(fb -c 'flow' 2>&1)
has "flow lists config flows" "$out" "build"
has "flow lists file flows" "$out" "fromfile"
has "flow list shows the step count" "$out" "steps: 3"
out=$(fb -c 'flow list' 2>&1)
has "flow list is the same as flow" "$out" "broken"
out=$(fb -c 'flow show build' 2>&1)
has "flow show prints the steps" "$out" "2  sleep 0.3"
lacks "flow show skips comments" "$out" "a comment"
out=$(fb -c 'flow run build' 2>&1)
has "flow run prints progress" "$out" "[1/3] echo compile"
has "flow run prints the last step" "$out" "[3/3] echo linked"
has "flow run reports success" "$out" "Flow completed: build, steps: 3/3"
case $out in *"[2/3] sleep 0.3"*"ms"*) ok "flow run shows step times" ;; *) bad "flow run shows step times" ;; esac
out=$(fb -c 'flow run build' 2>&1 | grep -c ' ok ')
eq "flow run reports every step" "$out" "3"
out=$(fb -c 'flow run broken' 2>&1)
has "flow run reports the failed step" "$out" "failed (rc=3)"
has "flow run reports the failure summary" "$out" "Flow failed: broken, step 2/3, rc=3"
lacks "flow run stops at the first error" "$out" "NEVER"
fb -c 'flow run broken' >/dev/null 2>&1
eq "flow run returns the failing status" "$?" "3"
fb -c 'flow run build' >/dev/null 2>&1
eq "flow run returns 0 on success" "$?" "0"
out=$(fb -c 'flow run fromfile' 2>&1)
has "flow run reads flow files" "$out" "file-two"
lacks "flow files skip comments" "$out" "file flow"
out=$(fb -c 'flow run chain' 2>&1)
has "flow steps share the shell state" "$out" "x=5"
has "flows can run other flows" "$out" "Flow completed: build"
out=$(fb -c 'flow run dup' 2>&1)
has "the last definition of a flow wins" "$out" "new"
lacks "an earlier definition is replaced" "$out" "old"
out=$(fb -c 'flow run nope' 2>&1)
has "flow run reports a missing flow" "$out" "'nope': no such flow"
fb -c 'flow run nope' >/dev/null 2>&1
eq "a missing flow returns 1" "$?" "1"
out=$(fb -c 'flow run empty' 2>&1)
has "flow run refuses an empty flow" "$out" "has no steps"
out=$(fb -c 'flow run ../x' 2>&1)
has "flow run refuses a bad name" "$out" "invalid flow name"
fb -c 'flow run ../x' >/dev/null 2>&1
eq "a bad flow name returns 2" "$?" "2"
out=$(fb -c 'flow run' 2>&1)
has "flow run needs a name" "$out" "usage: flow"
out=$(fb -c 'flow bogus' 2>&1)
has "an unknown flow name reports flow not found" "$out" "'bogus': flow not found"
lacks "an unknown flow name does not print the usage" "$out" "usage: flow"
fb -c 'flow bogus' >/dev/null 2>&1
eq "an unknown flow name returns 1" "$?" "1"
out=$(KRYNTAL_LANG=ru fb -c 'flow bogus' 2>&1)
has "flow not found is translated" "$out" "сценарий не найден"
out=$(fb -c 'flow bog/us' 2>&1)
has "an invalid flow name prints the usage" "$out" "usage: flow"
printf '%s\n' 'echo r1' 'return 7' 'echo NEVER' > "$FD/retflow.flow"
printf '%s\n' 'echo r1' 'return' 'echo NEVER' > "$FD/retzero.flow"
out=$(fb -c 'f() { flow run retflow; echo AFTER; }; f; echo END' 2>&1)
lacks "return in a flow ends the calling function" "$out" "AFTER"
has "return in a flow does not stop the shell" "$out" "END"
lacks "return in a flow skips the later steps" "$out" "NEVER"
fb -c 'f() { flow run retflow; echo AFTER; }; f' >/dev/null 2>&1
eq "return in a flow gives the function its status" "$?" "7"
out=$(fb -c 'f() { flow run retzero; echo AFTER; }; f; echo END' 2>&1)
lacks "return 0 in a flow ends the calling function" "$out" "AFTER"
has "return 0 in a flow completes the flow" "$out" "Flow completed: retzero"
out=$(fb -c 'flow run retflow; echo AFTER' 2>&1)
has "return in a top-level flow does not end the shell line" "$out" "AFTER"
rm -f "$FD/retflow.flow" "$FD/retzero.flow"
printf '%s\n' 'echo hi' 'ls | grep x | wc -l' 'alias zq=ls' 'zq' 'cd /' 'f() { echo a; }' 'f' 'command ls' 'A=1 echo b' > "$FD/chkok.flow"
printf '%s\n' 'echo hi | kzq_nosuch_p | cat' > "$FD/chkpipe.flow"
printf '%s\n' 'echo a' 'kzq_nosuch_a arg' 'X=1 kzq_nosuch_b' 'command kzq_nosuch_c' > "$FD/chkcmd.flow"
printf '%s\n' 'g() { echo a; kzq_nosuch_f; }' 'g' > "$FD/chkfn.flow"
printf '%s\n' 'g() { echo a | kzq_nosuch_f; }' 'echo x' > "$FD/chkfnunused.flow"
printf '%s\n' 'h() { :; }' 'h' '$UNSET_CMD' '"quoted"' './local-script' > "$FD/chkskip.flow"
printf '%s\n' 'h() { k() { :; }; k; }' 'h' > "$FD/chknestfn.flow"
printf '%s\n' 'flow run chkcmd' > "$FD/chknest.flow"
out=$(fb -c 'flow check chkok' 2>&1)
has "flow check accepts builtins, aliases, functions and programs" "$out" "Flow chkok is valid, steps: 9"
fb -c 'flow check chkok' >/dev/null 2>&1
eq "a valid flow check returns 0" "$?" "0"
out=$(fb -c 'flow check chkpipe' 2>&1)
has "flow check finds a missing command in a pipeline" "$out" "command not found: 'kzq_nosuch_p'"
has "flow check names the step of a pipeline" "$out" "step 1"
out=$(fb -c 'flow check chkcmd' 2>&1)
has "flow check finds a missing command" "$out" "step 2: command not found: 'kzq_nosuch_a'"
has "flow check looks past prefix assignments" "$out" "step 3: command not found: 'kzq_nosuch_b'"
has "flow check looks past command" "$out" "step 4: command not found: 'kzq_nosuch_c'"
fb -c 'flow check chkcmd' >/dev/null 2>&1
eq "a flow check with missing commands returns 1" "$?" "1"
out=$(fb -c 'flow check chkfn' 2>&1)
has "flow check finds a missing command inside a function" "$out" "'kzq_nosuch_f' in function 'g'"
has "flow check reports the calling step of a function" "$out" "step 2"
out=$(fb -c 'flow check chkfnunused' 2>&1)
has "flow check checks functions that are never called" "$out" "step 1: command not found: 'kzq_nosuch_f' in function 'g'"
fb -c 'flow check chkfnunused' >/dev/null 2>&1
eq "an uncalled function with a missing command returns 1" "$?" "1"
out=$(fb -c 'flow check chkskip' 2>&1)
has "flow check skips words it cannot resolve statically" "$out" "is valid"
out=$(fb -c 'flow check chknest' 2>&1)
has "flow check reports missing commands of nested flows" "$out" "'chkcmd': step 2"
out=$(KRYNTAL_LANG=ru fb -c 'flow check chkcmd' 2>&1)
has "flow check messages are translated" "$out" "команда не найдена: 'kzq_nosuch_a'"
printf '%s\n' 'zf' > "$FD/chksess.flow"
printf '%s\n' 'echo a' 'builtin kzq_nosuch_bi' 'builtin cd /' > "$FD/chkbi.flow"
printf '%s\n' 'g() { builtin kzq_nosuch_bf; }' 'g' > "$FD/chkbifn.flow"
printf '%s\n' 'echo x' 'g() { echo "open; }' > "$FD/chkbadbody.flow"
printf '%s\n' 'echo x' '$KZQ_CMD arg' 'g() { $KZQ_INNER; }' 'g' > "$FD/chkdyn.flow"
printf '%s\n' 'u() { echo a; }' 'v() { echo b; }' 'u' > "$FD/chkunusedok.flow"
out=$(fb -c 'flow check chkbi' 2>&1)
has "flow check reports a builtin that does not exist" "$out" "step 2: not a shell builtin: 'kzq_nosuch_bi'"
lacks "flow check accepts an existing builtin after builtin" "$out" "'cd'"
fb -c 'flow check chkbi' >/dev/null 2>&1
eq "a missing builtin returns 1" "$?" "1"
out=$(fb -c 'flow check chkbifn' 2>&1)
has "flow check reports a missing builtin inside a function" "$out" "not a shell builtin: 'kzq_nosuch_bf' in function 'g'"
out=$(KRYNTAL_LANG=ru fb -c 'flow check chkbi' 2>&1)
has "the missing builtin message is translated" "$out" "не встроенная команда оболочки: 'kzq_nosuch_bi'"
out=$(fb -c 'flow check chknestfn' 2>&1)
has "flow check reports a function body it cannot parse" "$out" "invalid syntax in the body of function 'h'"
fb -c 'flow check chknestfn' >/dev/null 2>&1
eq "an invalid function body returns 1" "$?" "1"
out=$(fb -c 'flow check chkbadbody' 2>&1)
has "flow check reports invalid syntax of a function body" "$out" "syntax error"
out=$(fb -c 'flow check chkdyn' 2>&1)
has "flow check reports a dynamic command name" "$out" "command name '\$KZQ_CMD' is dynamic and cannot be checked statically"
has "flow check reports a dynamic command name in a function" "$out" "command name '\$KZQ_INNER' is dynamic"
has "a dynamic command name is not an error" "$out" "is valid"
out=$(KRYNTAL_LANG=ru fb -c 'flow check chkdyn' 2>&1)
has "the dynamic command message is translated" "$out" "динамическое"
out=$(fb -c 'flow check chkunusedok' 2>&1)
has "uncalled valid functions pass flow check" "$out" "is valid"
lacks "uncalled valid functions are not reported" "$out" "not found"
printf '%s\n' 'flow kzqinl { echo a # c; kzq_nosuch_i; echo b }' 'flow kzqinm { echo a; echo "x # y; z"; echo b # c; d }' > "$TMP/flowinl"
fq() { env KRYNTAL_CONFIG="$TMP/flowinl" KRYNTAL_FLOWS="$FD" KRYNTAL_PROFILES="$PD" KRYNTAL_HISTORY="$FH" "$ABSBIN" "$@"; }
out=$(fq -c 'flow show kzqinl' 2>&1)
has "a semicolon in an inline comment does not split steps" "$out" "1  echo a # c; kzq_nosuch_i; echo b"
lacks "a semicolon in an inline comment adds no second step" "$out" "2  "
out=$(fq -c 'flow check kzqinl' 2>&1)
has "flow check ignores commands inside an inline comment" "$out" "is valid, steps: 1"
out=$(fq -c 'flow show kzqinm' 2>&1)
has "a quoted hash does not start a comment" "$out" "2  echo \"x # y; z\""
has "steps after an inline comment keep their own lines" "$out" "3  echo b # c; d"
out=$(fb -c 'zf() { kzq_nosuch_u; }; flow check chksess' 2>&1)
has "flow check checks functions defined in the session" "$out" "'kzq_nosuch_u' in function 'zf'"
out=$(fb -c 'export PATH=/kzq_nodir; flow check chkpipe' 2>&1)
has "flow check searches PATH" "$out" "command not found: 'cat'"
rm -f "$FD"/chk*.flow
out=$(fb --lang ru -c 'flow run build' 2>&1)
has "flow messages are translated" "$out" "Сценарий выполнен: build"
out=$(printf 'flow run broken\necho rc=$?\n' | fb 2>&1)
has "flow works in piped sessions" "$out" "rc=3"
out=$(fb -c 'flow run build; flow run broken' 2>&1)
has "flows run one after another" "$out" "Flow failed: broken"

printf '%s\n' 'flow ok {' '  echo a' '}' 'flow bad name {' 'flow open {' '  echo x' > "$FC"
out=$(fb -c 'flow' 2>&1)
has "an invalid flow header is reported with its line" "$out" "$FC:4: invalid line, ignored"
has "an unfinished flow block is reported" "$out" "$FC:5: invalid line, ignored"
has "valid flows still load after errors" "$out" "ok"
lacks "an unfinished flow is not defined" "$out" "open"
printf '%s\n' 'flow bad%name {' '  echo x' '}' > "$FC"
out=$(fb -c 'flow' 2>&1)
has "a flow block with a bad name is reported" "$out" "$FC:1: invalid line, ignored"
rm -f "$FC" "$FD"/*.flow
out=$(fb -c 'flow' 2>&1)
has "flow explains how to define flows" "$out" "No flows defined."
has "flow names the flows directory" "$out" "$FD"
printf '%s\n' "description = demo project" "match = $TMP/ctx/a" 'FOO = alpha' 'LIT = '"'"'$HOME'"'"'' 'EXP = "$HOME/x"' 'PATH += /opt/ctxtest' > "$PD/demo.profile"
printf '%s\n' "match = $TMP/ctx/a/b" 'FOO = deep' > "$PD/deep.profile"
printf '%s\n' "match = $TMP/ctx/c" "match = $TMP/ctx/none" 'FOO = gamma' 'bad line here' > "$PD/gamma.profile"
: > "$FC"

out=$(cd "$TMP/ctx/a" && fb -c 'echo $FOO' 2>&1)
eq "a profile is picked up from the start directory" "$out" "alpha"
out=$(cd "$TMP/ctx/a/b" && fb -c 'echo $FOO' 2>&1)
eq "the longest matching directory wins" "$out" "deep"
out=$(cd "$TMP/ctx/a/b/" && fb -c 'echo $FOO' 2>&1)
eq "a subdirectory of the match uses the profile" "$out" "deep"
out=$(cd "$TMP/ctx" && fb -c 'echo [$FOO]' 2>&1)
eq "no profile outside the matched directories" "$out" "[]"
out=$(cd "$TMP/ctx/a" && fb -c 'echo $LIT $EXP' 2>&1)
eq "single quotes keep a value literal and others expand" "$out" "\$HOME $HOME/x"
out=$(cd "$TMP/ctx/a" && fb -c 'echo $PATH' 2>&1)
has "NAME += VALUE prepends to the current value" "$out" "/opt/ctxtest:"
out=$(cd "$TMP/ctx/a" && fb -c 'env' 2>&1)
has "profile variables are exported" "$out" "FOO=alpha"
out=$(fb -c "cd $TMP/ctx/a; echo \$FOO; cd $TMP/ctx/none/..; echo [\$FOO]" 2>&1)
eq "cd into and out of a project switches the profile" "$out" "alpha
[]"
out=$(fb -c "cd $TMP/ctx/a; cd $TMP/ctx/a/b; echo \$FOO; cd ..; echo \$FOO" 2>&1)
eq "cd between nested projects switches profiles" "$out" "deep
alpha"
out=$(FOO=orig fb -c "cd $TMP/ctx/a; echo \$FOO; cd /; echo \$FOO" 2>&1)
eq "leaving a project restores the earlier value" "$out" "alpha
orig"
out=$(env -u PATH_TEST FOO=orig "$ABSBIN" -c 'echo ok' 2>&1)
eq "the shell works without profiles" "$out" "ok"
out=$(cd "$TMP/ctx/c" && fb -c 'echo $FOO' 2>&1)
has "a profile with several match lines applies" "$out" "gamma"
has "an invalid profile line is reported on activation" "$out" "gamma.profile:4: invalid profile line, ignored"
out=$(cd "$TMP/ctx/a" && fb -c 'context' 2>&1)
has "context shows the profile and its mode" "$out" "Profile:    demo (auto) - demo project"
has "context lists the variable names" "$out" "Variables:  FOO, LIT, EXP, PATH"
has "context shows the directory" "$out" "Directory:  $TMP/ctx/a"
has "context shows the project" "$out" "Project:    a ($TMP/ctx/a)"
has "context shows recent commands" "$out" "Recent commands:"
out=$(cd "$TMP/ctx" && fb -c 'context' 2>&1)
has "context shows no profile when none matches" "$out" "Profile:    none"
has "context outside a repository says so" "$out" "not a repository"
out=$(cd "$TMP/ctx/a" && fb --lang ru -c 'context' 2>&1)
has "context is translated" "$out" "Профиль:     demo (авто)"
out=$(fb -c 'context list' 2>&1)
has "context list shows the profiles" "$out" "deep"
has "context list shows the match directories" "$out" "match: $TMP/ctx/a/b"
out=$(cd "$TMP/ctx/a" && fb -c 'context list' 2>&1)
has "context list marks the active profile" "$out" "* demo"
out=$(fb -c "context use gamma; echo \$FOO; cd $TMP/ctx/a; echo \$FOO; context" 2>&1)
has "context use activates a profile by name" "$out" "Profile active: gamma, variables: 1"
has "a manual profile is not replaced by cd" "$out" "gamma (manual)"
out=$(fb -c "context use gamma; context auto; cd $TMP/ctx/a; echo \$FOO" 2>&1)
has "context auto resumes automatic selection" "$out" "alpha"
out=$(cd "$TMP/ctx/a" && fb -c 'context off; echo [$FOO]; cd ../c; echo [$FOO]; context' 2>&1)
has "context off drops the profile" "$out" "[]"
has "context off stops automatic selection" "$out" "Profile:    off"
out=$(fb -c 'context use nothere' 2>&1)
has "context use reports a missing profile" "$out" "'nothere': no such profile"
fb -c 'context use nothere' >/dev/null 2>&1
eq "a missing profile returns 1" "$?" "1"
out=$(fb -c 'context use ../x' 2>&1)
has "context use refuses a bad name" "$out" "invalid profile name"
out=$(fb -c 'context bogus' 2>&1)
has "context rejects unknown subcommands" "$out" "usage: context"
printf 'context = off\n' > "$FC"
out=$(cd "$TMP/ctx/a" && fb -c 'echo [$FOO]; config' 2>&1)
has "context = off disables automatic profiles" "$out" "[]"
has "config shows the context switch" "$out" "context = off"
printf 'context = maybe\n' > "$FC"
out=$(fb -c 'true' 2>&1)
has "a bad context value is reported" "$out" "$FC:1: invalid value, ignored"
: > "$FC"
printf '%s\n' 'echo kone' > "$FD/kfile.kryntal"
printf '%s\n' 'echo ftwo' > "$FD/ffile.flow"
printf '%s\n' 'echo bad' > "$FD/bad%name.kryntal"
out=$(cd "$TMP/ctx/a" && fb -c 'context' 2>&1)
has "context lists a .kryntal flow" "$out" "kfile"
has "context still lists a .flow flow" "$out" "ffile"
lacks "context skips an invalid .kryntal flow name" "$out" "bad%name"
rm -f "$FD/kfile.kryntal" "$FD/ffile.flow" "$FD/bad%name.kryntal"
mkdir -p "$TMP/ctx/r1" "$TMP/ctx/r2"
printf '%s\n' "match = $TMP/ctx/r1" 'RFOO = alpha' > "$PD/rdemo.profile"
printf '%s\n' "match = $TMP/ctx/r2" 'RFOO = gamma' > "$PD/rgam.profile"
out=$(cd "$TMP/ctx/r1" && printf 'sh -c '"'"'test "$RFOO" = alpha; exit 4'"'"'\nretry -s\n' | fb 2>&1)
has "retry shows the profile variables" "$out" "RFOO=alpha"
out=$(cd "$TMP/ctx/r1" && printf 'sh -c '"'"'echo got=$RFOO; exit 4'"'"'\ncd %s\nretry -y\necho [$RFOO]\n' "$TMP/ctx/r2" | fb 2>&1)
has "retry restores the profile variables of the failure" "$out" "got=alpha"
has "retry keeps the current profile afterwards" "$out" "[gamma]"
out=$(cd "$TMP/ctx/r1" && printf 'sh -c '"'"'echo got=$RFOO; exit 4'"'"'\ncontext off\nretry -y\necho [$RFOO]\n' | fb 2>&1)
has "retry brings the profile back when it was switched off" "$out" "got=alpha"
has "retry puts the switched-off state back" "$out" "[]"
out=$(cd "$TMP/ctx/r1" && printf 'sh -c '"'"'echo got=$RFOO; exit 4'"'"'\nexport RFOO=changed\nretry -y\necho [$RFOO]\n' | fb 2>&1)
has "retry restores a variable changed after the failure" "$out" "got=alpha"
has "retry puts the changed variable back" "$out" "[changed]"
rm -f "$PD"/rdemo.profile "$PD"/rgam.profile
: > "$FC"
mkdir -p "$TMP/ctx/home/proj/src/deep" "$TMP/ctx/home/bare/x" "$TMP/ctx/home/kdir/.kryntal" "$TMP/ctx/home/kdir/sub"
: > "$TMP/ctx/home/proj/Cargo.toml"
out=$(cd "$TMP/ctx/home/proj/src/deep" && HOME="$TMP/ctx/home" fb -c 'context' 2>&1)
has "context finds a project root by marker without Git" "$out" "Project:    proj ($TMP/ctx/home/proj)"
out=$(cd "$TMP/ctx/home/kdir/sub" && HOME="$TMP/ctx/home" fb -c 'context' 2>&1)
has "context accepts .kryntal as a root marker" "$out" "Project:    kdir ($TMP/ctx/home/kdir)"
out=$(cd "$TMP/ctx/home/bare/x" && HOME="$TMP/ctx/home" fb -c 'context' 2>&1)
has "context falls back to the current directory without a marker" "$out" "Project:    x ($TMP/ctx/home/bare/x)"
: > "$TMP/ctx/Makefile"
out=$(cd "$TMP/ctx/home/bare/x" && HOME="$TMP/ctx/home" fb -c 'context' 2>&1)
has "the marker search stops at the home directory" "$out" "Project:    x ($TMP/ctx/home/bare/x)"
rm -f "$TMP/ctx/Makefile"
printf '%s\n' "match = $TMP/ctx/p1" 'PFOO = one' 'PATH += /opt/p1bin' > "$PD/pone.profile"
printf '%s\n' "match = $TMP/ctx/p2" 'PFOO = two' > "$PD/ptwo.profile"
mkdir -p "$TMP/ctx/p1" "$TMP/ctx/p2" "$TMP/ctx/p3"
out=$(fb -c "cd $TMP/ctx/p1; echo \$PFOO; context use ptwo; echo \$PFOO; cd $TMP/ctx/p3; echo \$PFOO; context use pone; echo \$PFOO" 2>&1)
has "context use switches between profiles" "$out" "one
Profile active: ptwo, variables: 1
two
two"
has "a pinned profile survives cd and can be replaced" "$out" "Profile active: pone, variables: 2
one"
out=$(PFOO=orig fb -c "cd $TMP/ctx/p1; echo \$PFOO; context use ptwo; echo \$PFOO; context auto; echo \$PFOO; cd /; echo \$PFOO" 2>&1)
has "switching profiles and leaving restores the original value" "$out" "orig"
out=$(PFOO=orig fb -c "context use pone; echo \$PFOO; context off; echo \$PFOO" 2>&1)
has "context off restores the earlier environment" "$out" "Profiles are off for this session.
orig"
out=$(fb -c "context use pone; echo \$PATH" 2>&1)
has "PATH += prepends at the start of PATH" "$out" "/opt/p1bin:"
out=$(fb -c "context use pone; context off; echo \$PATH" 2>&1)
lacks "PATH is restored after context off" "$out" "/opt/p1bin"
out=$(fb -c "cd $TMP/ctx/p1; context use ptwo; context" 2>&1)
has "context shows a manual pin" "$out" "Profile:    ptwo (manual)"
out=$(fb -c "context use ptwo; cd $TMP/ctx/p1; echo \$PFOO; context auto; echo \$PFOO" 2>&1)
has "manual pin is kept inside another project's directory" "$out" "two
Automatic profile selection is on.
one"
rm -f "$PD"/pone.profile "$PD"/ptwo.profile
: > "$FC"
rm -f "$PD"/*.profile
out=$(fb -c 'context list' 2>&1)
has "context list explains an empty directory" "$out" "No profiles found in $PD"

if command -v git >/dev/null 2>&1; then
	CG="$TMP/ctx/repo"
	mkdir -p "$CG"
	printf '%s\n' "match = $CG" 'REPOVAR = 1' > "$PD/repo.profile"
	git -C "$CG" init -q -b main . >/dev/null 2>&1
	printf 'a\n' > "$CG/a.txt"
	git -C "$CG" add a.txt
	git -C "$CG" -c user.email=t@t -c user.name=t commit -qm init >/dev/null 2>&1
	mkdir -p "$CG/sub"
	out=$(cd "$CG/sub" && fb -c 'context' 2>&1)
	has "context shows the Git root as the project" "$out" "Project:    repo ($CG)"
	has "context shows the branch" "$out" "Git:        main"
	has "context shows a clean tree" "$out" "clean"
	printf 'b\n' >> "$CG/a.txt"
	printf 'n\n' > "$CG/new.txt"
	out=$(cd "$CG" && fb -c 'context' 2>&1)
	has "context shows modified files" "$out" "modified"
	has "context shows untracked files" "$out" "untracked files"
	git -C "$CG" add a.txt
	out=$(cd "$CG" && fb -c 'context' 2>&1)
	has "context shows staged files" "$out" "staged"
	out=$(cd "$CG" && fb -c 'echo $REPOVAR' 2>&1)
	eq "a profile applies inside a Git project" "$out" "1"
	printf 'prompt = "%%d> "\n' > "$FC"
	out=$(cd "$CG" && fb -c 'context' 2>&1)
	has "context shows Git even when the prompt has no Git segment" "$out" "Git:        main"
	: > "$FC"
	rm -rf "$CG"
else
	printf 'skip context git tests (git not found)\n'
fi

if command -v python3 >/dev/null 2>&1; then
	TESTDIR=$(cd "$(dirname "$0")" && pwd)
	PBIN=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
	printf '%s\n' "match = $TMP/ctx/a" 'PTYVAR = 1' > "$PD/demo.profile"
	rm -f "$FH"
	out=$(cd "$TMP/ctx" && env KRYNTAL_CONFIG="$FC" KRYNTAL_PROFILES="$PD" KRYNTAL_HISTORY="$FH" KRYNTAL_FLOWS="$FD" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'echo markerone\r' 'false\r' 'cd a\r' 'context\r' 'cd ..\r' '\004' 2>&1)
	has "context lists recent commands" "$out" "echo markerone"
	has "context shows failed commands" "$out" "rc=1"
	has "an interactive cd announces the profile" "$out" "Profile active: demo, variables: 1"
	has "leaving the project announces the change" "$out" "Profile inactive: demo"
	printf '%s\n' 'flow ptyflow {' '  echo stepone' '  false' '  echo steptwo' '}' > "$FC"
	out=$(env KRYNTAL_CONFIG="$FC" KRYNTAL_PROFILES="$PD" KRYNTAL_HISTORY="$FH" KRYNTAL_FLOWS="$FD" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'flow run ptyflow\r' '\004' 2>&1)
	has "flow runs in an interactive session" "$out" "Flow failed: ptyflow, step 2/3"
	lacks "an interactive flow stops at the error" "$out" "[3/3]"
	: > "$FC"
	printf '%s\n' 'echo one' > "$FD/zqflow.flow"
	printf '%s\n' 'echo two' > "$FD/zqother.kryntal"
	printf '%s\n' 'PTYB = 1' > "$PD/zqbeta.profile"
	cpty() { env KRYNTAL_CONFIG="$FC" KRYNTAL_PROFILES="$PD" KRYNTAL_HISTORY="$FH" KRYNTAL_FLOWS="$FD" KRYNTAL_TRUSTED="$TMP/ctxtrusted" KRYNTAL_TVARX=1 python3 "$TESTDIR/ptydrive.py" "$PBIN" "$@" >/dev/null 2>&1; }
	hist() { awk -F'\t' '{ printf "%s%s", (NR > 1 ? "|" : ""), $4 }' "$FH"; }

	rm -f "$FH"
	cpty 'flow sho\tX\r' 'flow show zqf\tX\r' 'flow check zqo\tX\r' 'flow run --d\tX\r' 'flow run zqf\tX\r' '\004'
	eq "Tab completes Flow subcommands, flow names and options" "$(hist)" "flow show X|flow show zqflow X|flow check zqother X|flow run --dry-run X|flow run zqflow X"

	rm -f "$FH"
	cpty 'flow show zqflow zqo\tX\r' 'flow list zqf\tX\r' '\004'
	eq "Tab offers no flow name after the name or after list" "$(hist)" "flow show zqflow zqoX|flow list zqfX"

	rm -f "$FH"
	cpty 'context us\tX\r' 'context use zqb\tX\r' 'context doc\tX\r' 'context r\tX\r' 'context of\tX\r' 'context au\tX\r' 'context li\tX\r' 'context untr\tX\r' '\004'
	eq "Tab completes Context subcommands and profile names" "$(hist)" "context use X|context use zqbeta X|context doctor X|context refresh X|context off X|context auto X|context list X|context untrust X"

	rm -f "$FH"
	cpty 'context tru\tX\r' 'context use zqbeta zqb\tX\r' 'context list zqb\tX\r' '\004'
	eq "Tab completes trust and offers no profile after the name" "$(hist)" "context trust X|context use zqbeta zqbX|context list zqbX"

	rm -f "$FH"
	cpty 'echo ${KRYNTAL_TV\tX\r' 'echo ${KRYNTAL_TV}\x1b[D\tY\r' '\004'
	eq "Tab closes an unfinished \${ once and keeps an existing brace" "$(hist)" 'echo ${KRYNTAL_TVARX}X|echo ${KRYNTAL_TVARXY}'
	rm -f "$FD/zqflow.flow" "$FD/zqother.kryntal" "$PD/zqbeta.profile"
fi
RD="$TMP/rec"
mkdir -p "$RD/Documents"
out=$(printf 'help cd\n' | "$BIN")
has "help COMMAND shows the page title" "$out" "cd - change the working directory"
has "help COMMAND shows usage" "$out" "Usage: cd [DIR | -]"
out=$(printf 'help cd\n' | "$BIN" --lang ru)
has "help COMMAND is translated" "$out" "cd - сменить рабочий каталог"
has "help COMMAND usage is translated" "$out" "Использование: cd [КАТАЛОГ | -]"
out=$(printf 'help retry history\n' | "$BIN")
has "help takes several names" "$out" "history - show or clear the command history"
has "help shows retry" "$out" "retry - repeat the last failed command"
out=$(printf 'help\n' | "$BIN")
has "overview lists retry" "$out" "retry [-s]"
has "overview points to help COMMAND" "$out" "Type 'help COMMAND' for details"
has "overview describes help COMMAND" "$out" "help [COMMAND]"
out=$(printf 'help\n' | "$BIN" --lang ru)
has "overview hint is translated" "$out" "Введите 'help КОМАНДА'"
out=$(printf 'help nosuchthing\n' | "$BIN" 2>&1)
eq "unknown help topic" "$out" "kryntal: help: no help for 'nosuchthing'"
out=$(printf 'help nosuchthing\necho $?\n' | "$BIN" 2>/dev/null)
eq "unknown help topic fails" "$out" "1"
out=$(printf 'help hlep\n' | "$BIN" 2>&1)
has "help suggests a close topic" "$out" "did you mean 'help'?"
out=$(printf 'help hlep\n' | "$BIN" --lang ru 2>&1)
has "help suggestion is translated" "$out" "возможно, имелось в виду 'help'?"
out=$(printf 'alias ll="ls -l"\nhelp ll\n' | "$BIN")
eq "help explains an alias" "$out" "ll is an alias for 'ls -l'."
out=$(printf 'f() { echo x; }\nhelp f\n' | "$BIN")
eq "help explains a function" "$out" "f is a shell function."
out=$(printf 'help ls\n' | "$BIN")
has "help explains an external program" "$out" "ls is an external program:"
has "help points to --help and man" "$out" "Try 'ls --help' or 'man ls'"
for t in syntax editing functions recovery; do
	out=$(printf 'help %s\n' "$t" | "$BIN" 2>&1)
	case $out in
		*"no help"*|"") bad "help topic $t" ;;
		*) ok "help topic $t" ;;
	esac
done
names=$(printf 'help\n' | "$BIN" | awk 'NR>1 && /^  [a-z:]/ {print $1}')
for t in $names; do
	out=$(printf 'help %s\n' "$t" | "$BIN" 2>&1)
	rc=$(printf 'help %s\n' "$t" | "$BIN" >/dev/null 2>&1; echo $?)
	outru=$(printf 'help %s\n' "$t" | "$BIN" --lang ru 2>&1)
	case $out in
		*"Usage:"*|*": - do nothing"*) ok "builtin $t has an English page" ;;
		*) bad "builtin $t has an English page" ;;
	esac
	case $outru in
		*"Использование:"*|*": - ничего не делать"*) ok "builtin $t has a Russian page" ;;
		*) bad "builtin $t has a Russian page" ;;
	esac
	eq "help $t succeeds" "$rc" "0"
done
out=$(printf 'config\n' | "$BIN")
has "config shows recovery on by default" "$out" "recovery = on"
printf 'recovery = off\n' > "$TMP/rec.cfg"
out=$(printf 'config\n' | KRYNTAL_CONFIG="$TMP/rec.cfg" "$BIN")
has "config shows recovery off" "$out" "recovery = off"
printf 'recovery = maybe\n' > "$TMP/rec.cfg"
out=$(printf 'config\n' | KRYNTAL_CONFIG="$TMP/rec.cfg" "$BIN" 2>&1)
has "bad recovery value is reported" "$out" "rec.cfg:1: invalid value, ignored"
out=$(printf 'retry\n' | "$BIN" 2>&1)
eq "retry without a failure" "$out" "kryntal: retry: no failed command to repeat"
out=$(printf 'retry\necho $?\n' | "$BIN" 2>/dev/null)
eq "retry without a failure fails" "$out" "1"
out=$(printf 'retry x\necho $?\n' | "$BIN" 2>&1)
has "retry usage error" "$out" "usage: retry [-s | --show]"
out=$(printf 'retry x\necho $?\n' | "$BIN" 2>/dev/null)
eq "retry usage error status" "$out" "2"
out=$(printf 'retry x\n' | "$BIN" --lang ru 2>&1)
has "retry usage is translated" "$out" "использование: retry"
out=$(printf 'true\nretry\n' | "$BIN" 2>&1)
has "a successful command is not repeated" "$out" "no failed command"
out=$(printf 'sh -c "exit 3"\nretry\ny\necho $?\n' | "$BIN" 2>&1)
has "retry runs the failed command again" "$out" "retry: sh -c \"exit 3\""
has "retry returns the status of the command" "$out" "3"
out=$(printf 'sh -c "exit 3"\nretry -s\n' | "$BIN" 2>&1)
has "retry -s shows the command" "$out" "Last failed command: sh -c \"exit 3\""
has "retry -s shows the status" "$out" "Exit status 3, directory "
out=$(printf 'false\nretry --show\n' | "$BIN" --lang ru 2>&1)
has "retry -s is translated" "$out" "Последняя неудачная команда: false"
out=$(printf 'false\nretry\ny\nretry -s\n' | "$BIN" 2>&1)
has "a failed retry keeps the command" "$out" "Last failed command: false"
out=$(printf 'false\nretry\ny\nretry -s\n' | "$BIN" 2>&1)
lacks "retry does not store itself" "$out" "Last failed command: retry"
out=$(printf 'cd %s\ntest -f marker\ncd /\ntouch %s/marker\nretry\ny\npwd\nretry\n' "$RD" "$RD" | "$BIN" 2>&1)
has "retry enters the original directory" "$out" "retry: using the directory $RD"
has "retry returns to the current directory" "$out" "
/
"
has "a successful retry forgets the command" "$out" "no failed command to repeat"
rm -f "$RD/marker"
out=$(printf 'cd %s\ntest -f marker\ncd /\nretry\ny\npwd\n' "$RD" | "$BIN" 2>&1)
eq "a failed retry returns to the current directory" "$(printf '%s\n' "$out" | tail -1)" "/"
out=$(printf 'true && false\nretry -s\n' | "$BIN" 2>&1)
has "a failed chain is stored whole" "$out" "Last failed command: true && false"
out=$(printf 'gti\n' | "$BIN" 2>&1)
lacks "piped input gets no hints" "$out" "hint:"
out=$("$BIN" -c 'gti' 2>&1)
lacks "-c gets no hints" "$out" "hint:"
out=$(printf 'retry\n' | "$BIN" -c 'retry' 2>&1)
has "-c has nothing to retry" "$out" "no failed command"
out=$(printf 'false\nretry\ny\n' | "$BIN" 2>&1)
has "retry asks for confirmation" "$out" "Run it again? [y/N]"
has "retry shows the command before asking" "$out" "Last failed command: false"
has "retry shows the profile" "$out" "Profile: (none)"
out=$(printf 'false\nretry\nyes\n' | "$BIN" 2>&1)
has "yes confirms the retry" "$out" "retry: false"
out=$(printf 'false\nretry\nY\n' | "$BIN" 2>&1)
has "Y confirms the retry" "$out" "retry: false"
rm -f "$TMP/count"
out=$(printf 'sh -c "echo ran >> %s/count; exit 1"\nretry\nn\nretry\n\nretry\nmaybe\n' "$TMP" | "$BIN" 2>&1)
eq "declining never runs the command" "$(wc -l < "$TMP/count" | tr -d ' ')" "1"
has "declining cancels the retry" "$out" "retry: cancelled"
out=$(printf 'false\nretry\nn\necho $?\n' | "$BIN" 2>/dev/null)
has "a cancelled retry fails" "$out" "1"
out=$(printf 'false\nretry\n' | "$BIN" 2>&1)
has "end of input cancels the retry" "$out" "retry: cancelled"
out=$(printf 'sh -c "echo ran >> %s/count; exit 1"\nretry -y\n' "$TMP" | "$BIN" 2>&1)
lacks "retry -y does not ask" "$out" "[y/N]"
eq "retry -y runs the command at once" "$(wc -l < "$TMP/count" | tr -d ' ')" "3"
out=$(printf 'false\nretry --yes\n' | "$BIN" 2>&1)
has "retry --yes runs the command" "$out" "retry: false"
out=$(printf 'false\nretry -s\n' | "$BIN" 2>&1)
lacks "retry -s does not ask" "$out" "[y/N]"
out=$(printf 'false\nretry -s -y\n' | "$BIN" 2>&1)
has "retry -s -y is a usage error" "$out" "usage: retry [-s | --show] [-y | --yes]"
out=$(printf 'false\nretry -s -y\necho $?\n' | "$BIN" 2>/dev/null)
eq "retry -s -y status" "$out" "2"
out=$(printf 'false\nretry\ny\n' | "$BIN" --lang ru 2>&1)
has "the retry question is translated" "$out" "Запустить снова? [y/N]"
has "retry is translated after confirmation" "$out" "retry: false"
out=$(printf 'false\nretry\nд\n' | "$BIN" --lang ru 2>&1)
has "the Russian answer confirms the retry" "$out" "retry: false"
out=$(printf 'false\nretry\nn\n' | "$BIN" --lang ru 2>&1)
has "the cancel message is translated" "$out" "retry: отменено"
out=$(printf 'help retry\n' | "$BIN")
has "help retry describes the confirmation" "$out" "Run it again? [y/N]"
has "help retry describes -y" "$out" "-y, --yes"
out=$(printf 'help retry\n' | "$BIN" --lang ru)
has "help retry is translated" "$out" "Запустить снова? [y/N]"
out=$(printf 'help recovery\n' | "$BIN")
has "help recovery mentions undetermined causes" "$out" "reported as undetermined"
for hc in help exit cd pwd export unset env alias unalias return local : echo lang config history retry prompt theme flow context version; do
	out=$(printf 'help %s\n' "$hc" | "$BIN")
	has "help $hc has usage" "$out" "Usage:"
	case $out in
		*"Example:"*|*"Examples:"*) ok "help $hc has examples" ;;
		*) bad "help $hc has examples" ;;
	esac
	out=$(printf 'help %s\n' "$hc" | "$BIN" --lang ru)
	has "help $hc has usage in Russian" "$out" "Использование:"
	case $out in
		*"Пример:"*|*"Примеры:"*) ok "help $hc has examples in Russian" ;;
		*) bad "help $hc has examples in Russian" ;;
	esac
done
out=$(printf 'help\n' | "$BIN")
for hc in help exit cd pwd export unset env alias unalias return local : echo lang config history retry prompt theme flow context version; do
	case $out in
		*"  $hc "*|*"  $hc
"*) ok "overview lists $hc" ;;
		*) bad "overview lists $hc" ;;
	esac
done

if command -v python3 >/dev/null 2>&1; then
	TESTDIR=$(cd "$(dirname "$0")" && pwd)
	PBIN=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
	: > "$TMP/rec.cfg"
	rpty() { (cd "$RD" && env KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" "$@" 2>&1); }
	printf 'echo planted\n' > "$RD/plain.sh"
	chmod 644 "$RD/plain.sh"
	printf 'x\n' > "$RD/notes.txt"
	out=$(rpty 'ecoh hi\r' '\004')
	has "a typo gets a suggestion" "$out" "did you mean 'echo'?"
	out=$(rpty 'cd..\r' '\004')
	has "a missing space is found" "$out" "did you mean 'cd ..'? (a space is missing)"
	out=$(rpty 'zzqqxxwwvv\r' '\004')
	has "an unknown command points to the package manager" "$out" "kpkg search zzqqxxwwvv"
	out=$(rpty 'cd Documnts\r' '\004')
	has "cd suggests a close directory" "$out" "'Documnts' does not exist; did you mean 'Documents'?"
	out=$(rpty 'cd nowhere\r' '\004')
	has "cd explains how to create a directory" "$out" "mkdir -p nowhere"
	out=$(rpty 'cd notes.txt\r' '\004')
	has "cd explains that a file is not a directory" "$out" "is a file, not a directory"
	out=$(rpty 'cat notes.tx\r' '\004')
	has "a failed tool gets a path suggestion" "$out" "did you mean 'notes.txt'?"
	out=$(rpty 'cat ./nothing/here\r' '\004')
	has "a failed tool gets a missing path hint" "$out" "'./nothing/here' does not exist"
	out=$(rpty 'echo x > nodir/out.txt\r' '\004')
	has "a redirect into a missing directory is explained" "$out" "to create it run: mkdir -p nodir"
	out=$(rpty './plain.sh\r' '\004')
	has "a file without execute permission is explained" "$out" "chmod u+x ./plain.sh"
	out=$(rpty 'plain.sh\r' '\004')
	has "a file in the current directory is found" "$out" "is in the current directory but is not executable"
	out=$(rpty 'Documents\r' '\004')
	has "a directory used as a command is explained" "$out" "to enter it use: cd Documents"
	out=$(rpty 'sh -c "kill -SEGV \$\$"\r' '\004')
	has "a crash is explained" "$out" "crashed"
	out=$(rpty 'sh -c "exit 3"\r' '\004')
	lacks "a plain failure gets no hint" "$out" "hint:"
	out=$(rpty 'false\r' 'retry\r' 'y\r' '\004')
	has "retry runs inside a terminal session" "$out" "retry: false"
	has "retry asks inside a terminal session" "$out" "Run it again? [y/N]"
	out=$(rpty 'false\r' 'retry\r' 'n\r' '\004')
	has "answering n in a terminal cancels the retry" "$out" "retry: cancelled"
	lacks "answering n in a terminal does not run the command" "$out" "retry: false"
	out=$(KRYNTAL_LANG=ru rpty 'false\r' 'retry\r' 'y\r' '\004')
	has "the retry question is translated in a terminal" "$out" "Запустить снова? [y/N]"
	out=$(rpty 'zzqqxxwwvv | cat\r' '\004')
	has "a pipeline child reports the failed program to the shell" "$out" "kpkg search zzqqxxwwvv"
	out=$(rpty 'echo x > nodir/o | cat\r' '\004')
	has "a pipeline child reports the failed redirect to the shell" "$out" "to create it run: mkdir -p nodir"
	out=$(rpty 'zzqqxxwwvv\r' 'retry -s\r' '\004')
	has "retry keeps the reason of the failure" "$out" "Reason: No such file or directory"
	has "retry keeps the exit status of the failure" "$out" "Exit status 127"
	out=$(KRYNTAL_LANG=ru rpty 'ecoh hi\r' '\004')
	has "hints are translated" "$out" "подсказка: возможно, вы имели в виду 'echo'?"
	printf 'lang = ru\n' > "$TMP/rec.cfg"
	out=$(rpty 'cd nowhere\r' '\004')
	has "lang = ru translates the hints" "$out" "подсказка: 'nowhere' не существует"
	printf 'recovery = off\n' > "$TMP/rec.cfg"
	out=$(rpty 'ecoh hi\r' 'cd nowhere\r' '\004')
	lacks "recovery = off silences the hints" "$out" "hint:"
	has "recovery = off keeps the error" "$out" "command not found"
	: > "$TMP/rec.cfg"
	out=$(rpty 'help rec\t' '\003' '\004')
	has "help completes topics" "$out" "recovery"
	if command -v make >/dev/null 2>&1; then
		mkdir -p "$RD/nomake" "$RD/failmake"
		printf 'all:\n\t@false\n' > "$RD/failmake/Makefile"
		out=$(cd "$RD/nomake" && env KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'make\r' '\004' 2>&1)
		has "make without a Makefile is explained" "$out" "no Makefile in this directory"
		out=$(cd "$RD/failmake" && env KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'make\r' '\004' 2>&1)
		has "a failed build is explained" "$out" "build failed (exit status 2)"
		out=$(cd "$RD/failmake" && env KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'make -j4\r' '\004' 2>&1)
		has "a parallel build failure suggests -j1" "$out" "repeat with: make -j1"
		out=$(cd "$RD" && env KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'cd failmake\r' 'make\r' 'cd ..\r' 'retry\r' 'y\r' '\004' 2>&1)
		has "retry repeats a build in its directory" "$out" "retry: using the directory $RD/failmake"
		has "retry explains a repeated build failure" "$out" "build failed (exit status 2)"
		lacks "retry does not report a missing Makefile" "$out" "no Makefile in this directory"

		mkb() {
			mkdir -p "$RD/$1"
			printf 'all:\n\t@echo "%s" >&2; false\n' "$2" > "$RD/$1/Makefile"
		}
		mrun() {
			(cd "$RD/$1" && env LC_ALL=C KRYNTAL_LANG="${MLANG:-en}" KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'make\r' '\004' 2>&1)
		}
		mkdir -p "$TMP/wrapbin"
		printf '#!/bin/sh\nwhile [ $# -gt 0 ]; do\n\tcase "$1" in\n\t\t-u|-g|-h|-p|-C|-D|-R|-T|-U|-r|-t|-c) shift 2 ;;\n\t\t--user|--group|--chdir) shift 2 ;;\n\t\t-*) shift ;;\n\t\t*=*) export "$1"; shift ;;\n\t\t*) break ;;\n\tesac\ndone\nexec "$@"\n' > "$TMP/wrapbin/sudo"
		chmod +x "$TMP/wrapbin/sudo"
		wrun() {
			(cd "$RD/$1" && env LC_ALL=C PATH="$TMP/wrapbin:$PATH" KRYNTAL_LANG=en KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" "$2"'\r' '\004' 2>&1)
		}
		for wcmd in 'sudo make' 'sudo -u root make' 'sudo -E -u root -g root make' 'sudo --user root make' 'sudo -u root FOO=1 make' 'nice make' 'nice -n 10 make' 'nice -10 make' 'nice --adjustment=5 make' 'env make' 'env -u VARIABLE make' 'env VAR=val make' 'env -i VAR=val make' 'env -u A -u B C=1 make' 'sudo nice -n 10 make' 'sudo -u root env -u VARIABLE VAR=val nice -n 5 make' 'nohup make' 'command make'; do
			out=$(wrun nomake "$wcmd")
			has "wrapper '$wcmd' finds make" "$out" "no Makefile in this directory"
			out=$(wrun failmake "$wcmd")
			has "wrapper '$wcmd' explains the build failure" "$out" "build failed (exit status 2)"
		done
		out=$(wrun failmake 'sudo -u root make -j4')
		has "a wrapped parallel build suggests -j1" "$out" "repeat with: make -j1"
		out=$(wrun failmake 'nice -n 10 sh -c "exit 3"')
		lacks "a wrapped non-build command gets no build hint" "$out" "build failed"

		mkb be1 "x.c:1:10: fatal error: nosuch.h: No such file or directory"
		out=$(mrun be1)
		has "a missing header is explained" "$out" "the header 'nosuch.h' is missing"
		has "the build output is shown unchanged" "$out" "fatal error: nosuch.h: No such file or directory"
		out=$(MLANG=ru mrun be1)
		has "a missing header is explained in Russian" "$out" "не найден заголовочный файл 'nosuch.h'"
		mkb be2 "main.c:(.text+0x5): undefined reference to 'frobnicate'"
		out=$(mrun be2)
		has "an undefined reference is explained" "$out" "the code of 'frobnicate' is not linked in"
		mkdir -p "$RD/be3"
		printf 'all: missing.o\n' > "$RD/be3/Makefile"
		out=$(mrun be3)
		has "a missing make target is explained" "$out" "make needs 'missing.o'"
		mkdir -p "$TMP/fakemake" "$RD/fm"
		fakemake() {
			printf '#!/bin/sh\nprintf "%%s\\n" "$FAKEMSG" >&2\nexit 2\n' > "$TMP/fakemake/make"
			chmod +x "$TMP/fakemake/make"
			(cd "$RD/fm" && env FAKEMSG="$1" PATH="$TMP/fakemake:$PATH" KRYNTAL_LANG=en KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'make\r' '\004' 2>&1)
		}
		out=$(fakemake "make: *** No rule to make target 'missing.o', needed by 'all'.  Stop.")
		has "GNU make quoting with apostrophes is parsed" "$out" "make needs 'missing.o'"
		out=$(fakemake "make: *** No rule to make target \`missing.o', needed by \`all'.  Stop.")
		has "older GNU make quoting is parsed" "$out" "make needs 'missing.o'"
		out=$(fakemake "make: *** No rule to make target ‘missing.o’, needed by ‘all’.  Stop.")
		has "GNU make curly quotes are parsed" "$out" "make needs 'missing.o'"
		out=$(fakemake "make: *** Нет правила для сборки цели «missing.o», требуемой для «all».  Останов.")
		has "Russian GNU make output is parsed" "$out" "make needs 'missing.o'"
		out=$(fakemake "make: don't know how to make missing.o. Stop")
		has "BSD make output is parsed" "$out" "make needs 'missing.o'"
		mkb be4 "a.c:3:5: error: unused variable 'x' [-Werror=unused-variable]"
		out=$(mrun be4)
		has "a -Werror warning is explained" "$out" "the warning 'unused-variable' is treated as an error"
		mkb be5 "a.c:4:5: error: 'bar' undeclared (first use in this function)"
		out=$(mrun be5)
		has "an undeclared name is explained" "$out" "'bar' is not declared"
		mkb be6 "ld: cannot find -lfoobar"
		out=$(mrun be6)
		has "a missing library is explained" "$out" "cannot find the library 'foobar'"
		mkb be7 "something odd happened"
		out=$(mrun be7)
		has "an unknown build failure is reported as undetermined" "$out" "the cause was not recognised"
		lacks "an unknown build failure gets no invented cause" "$out" "is missing"
		mkb be8 "error: something went wrong"
		out=$(mrun be8)
		has "the word error alone does not give a cause" "$out" "the cause was not recognised"
		lacks "the word error alone gets no header hint" "$out" "the header"
		out=$(MLANG=ru mrun be7)
		has "an undetermined cause is reported in Russian" "$out" "причина не определена"
		out=$(cd "$RD" && env KRYNTAL_CONFIG="$TMP/rec.cfg" KRYNTAL_HISTORY="$TMP/rec.hist" python3 "$TESTDIR/ptydrive.py" "$PBIN" 'cd be1\r' 'make\r' 'cd ..\r' 'retry -s\r' '\004' 2>&1)
		has "retry keeps the exit status of a build" "$out" "Exit status 2"
	fi
fi

rm -rf "$FD" "$PD" "$FC" "$FH" "$TMP/ctx"

ST="$TMP/stress"
rm -rf "$ST"
mkdir -p "$ST/flows" "$ST/home"
sb() { env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_FLOWS="$ST/flows" KRYNTAL_PROFILES="$ST/prof" KRYNTAL_HISTORY="$ST/hist" "$ABSBIN" "$@"; }

i=0
: > "$ST/deep.sh"
while [ $i -lt 150 ]; do
	printf 'f%s() { f%s; echo x; }\n' "$i" $((i + 1)) >> "$ST/deep.sh"
	i=$((i + 1))
done
printf 'f150() { echo bottom; }\nf0\necho rc=$?\n' >> "$ST/deep.sh"
out=$(sb < "$ST/deep.sh" 2>&1)
has "nested functions work at a large depth" "$out" "bottom"
has "nested functions return their status" "$out" "rc=0"

i=0
: > "$ST/over.sh"
while [ $i -lt 300 ]; do
	printf 'g%s() { g%s; echo x; }\n' "$i" $((i + 1)) >> "$ST/over.sh"
	i=$((i + 1))
done
printf 'g300() { echo bottom; }\ng0\necho after\n' >> "$ST/over.sh"
out=$(sb < "$ST/over.sh" 2>&1)
rc=$?
has "functions past the depth limit are refused" "$out" "maximum function nesting depth exceeded"
has "the shell continues after a depth overflow" "$out" "after"
eq "a depth overflow does not crash the shell" "$rc" "0"

out=$(sb -c 'r() { r; }; r; echo alive' 2>&1)
has "unbounded recursion is stopped and the shell survives" "$out" "alive"

i=0
while [ $i -lt 8 ]; do
	printf 'echo level%s\nflow run sl%s\n' "$i" $((i + 1)) > "$ST/flows/sl$i.flow"
	i=$((i + 1))
done
printf 'echo level8\n' > "$ST/flows/sl8.flow"
out=$(sb -c 'flow run sl0' 2>&1)
rc=$?
has "flows nest to the depth limit without a crash" "$out" "level7"
lacks "flows deeper than the limit do not run" "$out" "level8"
[ "$rc" -lt 128 ] && ok "flow depth overflow ends with a normal status" || bad "flow depth overflow ends with a normal status"
printf 'flow run selfrec\n' > "$ST/flows/selfrec.flow"
out=$(sb -c 'flow run selfrec; echo alive' 2>&1)
has "a flow that runs itself is stopped" "$out" "alive"

LONG=$(printf 'a%.0s' $(seq 1 5000))
out=$(sb -c "echo $LONG" 2>&1)
eq "a very long argument is passed through" "$out" "$LONG"
out=$(sb -c "echo $LONG | wc -c" 2>&1)
eq "a very long argument goes through a pipe" "$out" "5001"
out=$(sb -c "x=$LONG; echo \$x | wc -c" 2>&1)
eq "a very long variable value is accepted" "$out" "5001"
i=0
ARGS=
while [ $i -lt 1000 ]; do ARGS="$ARGS x"; i=$((i + 1)); done
out=$(sb -c "echo $ARGS" 2>&1)
has "too many words are reported without a crash" "$out" "too many words"
ARGS=
i=0
while [ $i -lt 200 ]; do ARGS="$ARGS x"; i=$((i + 1)); done
out=$(sb -c "echo $ARGS | wc -w" 2>&1)
eq "a command with many words runs" "$out" "200"

DEEPP=$ST
i=0
while [ $i -lt 40 ]; do DEEPP="$DEEPP/dir$i"; i=$((i + 1)); done
mkdir -p "$DEEPP"
out=$(sb -c "cd $DEEPP; pwd" 2>&1)
eq "a deep path works with cd" "$out" "$DEEPP"
LP=$(printf 'd/%.0s' $(seq 1 3000))
out=$(sb -c "cd /$LP; echo rc=\$?" 2>&1)
has "an over-long path fails cleanly" "$out" "rc=1"
out=$(sb -c "ls /$LP; echo alive" 2>&1)
has "an over-long path argument does not crash the shell" "$out" "alive"
out=$(sb -c "cat > /$LP/x; echo alive" 2>&1)
has "an over-long redirect target fails cleanly" "$out" "alive"

: > "$ST/many.sh"
i=0
while [ $i -lt 5000 ]; do printf 'echo ok\n' >> "$ST/many.sh"; i=$((i + 1)); done
out=$(sb < "$ST/many.sh" 2>&1 | wc -l)
eq "a script with many commands runs completely" "$out" "5000"

for bad_line in 'echo "unterminated' 'echo (' 'echo a | | b' 'echo > ' 'f() { echo' 'echo $(' 'echo ${' 'echo a &&' '| x' 'echo >&99'; do
	out=$(printf '%s\n' "$bad_line" | sb 2>&1)
	rc=$?
	[ "$rc" -lt 128 ] && ok "syntax error '$bad_line' ends normally" || bad "syntax error '$bad_line' ends normally"
done
out=$(printf 'echo a > %s/fdx |\ncat < /nonexistent\nls -l /proc/self/fd | wc -l\n' "$ST" | sb 2>&1 | tail -1)
before=$(sb -c 'ls -l /proc/self/fd | wc -l' 2>&1)
eq "syntax errors do not leak descriptors" "$out" "$before"

out=$(env -u HOME "$ABSBIN" -c 'echo ok; cd; echo rc=$?' 2>&1)
has "the shell starts without HOME" "$out" "ok"
out=$(env -u HOME -u TERM -u XDG_CONFIG_HOME -u KRYNTAL_CONFIG "$ABSBIN" -c 'context; prompt; theme; history; config; echo done' 2>&1)
has "built-ins work without HOME, TERM and XDG_CONFIG_HOME" "$out" "done"
out=$(env -i "$ABSBIN" -c 'echo ok; ls / >/dev/null; echo rc=$?' 2>&1)
has "the shell works with an empty environment" "$out" "rc=0"
out=$(env -i "$ABSBIN" -c 'echo $PATH' 2>&1)
eq "an empty environment gives an empty or default PATH without a crash" "$(printf '%s' "$out" | wc -l)" "0"
out=$(env -i TERM= HOME= "$ABSBIN" -c 'cd ~; echo rc=$?' 2>&1)
has "an empty HOME and TERM are tolerated" "$out" "rc="
out=$(printf 'echo piped\n' | env -i "$ABSBIN" 2>&1)
has "piped input works with an empty environment" "$out" "piped"
out=$(env -u PATH "$ABSBIN" -c 'echo ok; nonexistentcmd; echo rc=$?' 2>&1)
has "a missing PATH gives a normal not found status" "$out" "rc=127"
out=$(env HOME=/nonexistent XDG_CONFIG_HOME=/nonexistent "$ABSBIN" -c 'config; context list; echo done' 2>&1)
has "a missing configuration directory is tolerated" "$out" "done"

out=$(sb -c 'yes | head -n 1; yes | true; echo status=$?' 2>&1)
has "SIGPIPE in a pipeline ends it normally" "$out" "status=0"
sigrun() {
	python3 - "$1" "$2" "$ABSBIN" "$ST" <<'PYEOF'
import os, signal, subprocess, sys, time
sig = signal.SIGINT if sys.argv[1] == "INT" else signal.SIGTERM
env = dict(os.environ, KRYNTAL_CONFIG=sys.argv[4] + "/cfg", KRYNTAL_FLOWS=sys.argv[4] + "/flows", KRYNTAL_HISTORY=sys.argv[4] + "/hist")
out = open(sys.argv[4] + "/sig.out", "w")
p = subprocess.Popen([sys.argv[3], "-c", sys.argv[2]], env=env, stdout=out, stderr=out,
	preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_DFL))
time.sleep(1)
p.send_signal(sig)
try:
	rc = p.wait(timeout=10)
except subprocess.TimeoutExpired:
	p.kill()
	rc = -99
print(128 - rc if rc < 0 else rc)
PYEOF
}
if command -v python3 >/dev/null 2>&1; then
	printf 'sleep 5\necho never\n' > "$ST/flows/sigflow.flow"
	eq "SIGTERM ends a running pipeline with status 143" "$(sigrun TERM 'sleep 5 | cat')" "143"
	eq "SIGINT ends a running pipeline with status 130" "$(sigrun INT 'sleep 5 | cat')" "130"
	eq "SIGINT ends a running flow with status 130" "$(sigrun INT 'flow run sigflow')" "130"
	lacks "SIGINT stops the flow before the next step" "$(cat "$ST/sig.out")" "never"
	eq "SIGTERM ends a running flow with status 143" "$(sigrun TERM 'flow run sigflow')" "143"
else
	printf 'skip signal stress tests (python3 not found)\n'
fi
printf 'yes | head -n 1\nyes | true\necho after\n' > "$ST/flows/pipeflow.flow"
out=$(sb -c 'flow run pipeflow' 2>&1)
has "a flow with SIGPIPE pipelines completes" "$out" "Flow completed: pipeflow, steps: 3/3"

WR=$(cd "$(dirname "$0")/.." && pwd)/kryntal-login
if [ -x "$WR" ]; then
	d=$(dirname "$ABSBIN")
	out=$(KRYNTAL_BIN="$ABSBIN" "$WR" -c 'echo via=kryntal; echo $KRYNTAL_VERSION' 2>&1)
	has "kryntal-login starts kryntal when it works" "$out" "via=kryntal"
	printf '#!/bin/sh\nexit 7\n' > "$ST/badk"; chmod +x "$ST/badk"
	out=$(KRYNTAL_BIN="$ST/badk" "$WR" -c 'echo fallback-ok' 2>&1)
	has "kryntal-login falls back to /bin/sh when kryntal fails" "$out" "fallback-ok"
	has "kryntal-login warns about the fallback" "$out" "kryntal-login: kryntal is unavailable"
	out=$(KRYNTAL_BIN="$ST/nonexistent" "$WR" -c 'echo missing-ok' 2>&1)
	has "kryntal-login falls back when kryntal is missing" "$out" "missing-ok"
	printf '#!/bin/sh\nsleep 30\n' > "$ST/hangk"; chmod +x "$ST/hangk"
	if command -v timeout >/dev/null 2>&1; then
		out=$(KRYNTAL_BIN="$ST/hangk" "$WR" -c 'echo hang-ok' 2>&1)
		has "kryntal-login falls back when kryntal hangs" "$out" "hang-ok"
	fi
	out=$(KRYNTAL_FORCE_SH=1 KRYNTAL_BIN="$ABSBIN" "$WR" -c 'echo forced-$0' 2>&1)
	lacks "KRYNTAL_FORCE_SH=1 skips kryntal" "$out" "kryntal-login:"
	mkdir -p "$ST/h"; : > "$ST/h/.kryntal-disable"
	out=$(HOME="$ST/h" KRYNTAL_BIN="$ABSBIN" "$WR" -c 'echo disabled-ok' 2>&1)
	has "~/.kryntal-disable switches to /bin/sh" "$out" "disabled-ok"
	out=$(env -i KRYNTAL_BIN="$ABSBIN" "$WR" -c 'echo envi-ok' 2>&1)
	has "kryntal-login works with an empty environment" "$out" "envi-ok"
	out=$(KRYNTAL_BIN="$ABSBIN" "$WR" -c 'exit 5' 2>&1; echo rc=$?)
	has "kryntal-login passes the exit status" "$out" "rc=5"
	out=$(printf 'echo piped-login\n' | KRYNTAL_BIN="$ABSBIN" "$WR" 2>&1)
	has "kryntal-login reads commands from stdin" "$out" "piped-login"
fi

if command -v python3 >/dev/null 2>&1; then
	TD=$(cd "$(dirname "$0")" && pwd)
	for tm in xterm-256color linux vt100 ""; do
		out=$(env TERM="$tm" KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'echo term-ok\r' 'false\r' 'echo rc=$?\r' '\004' 2>&1)
		has "interactive session works with TERM='$tm'" "$out" "rc=1"
		has "interactive output arrives with TERM='$tm'" "$out" "term-ok"
	done
	out=$(env PTY_COLS=20 PTY_ROWS=5 KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'echo narrow-ok\r' '\004' 2>&1)
	has "a very narrow terminal works" "$out" "narrow-ok"
	out=$(env PTY_COLS=300 PTY_ROWS=100 KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'echo wide-ok\r' '\004' 2>&1)
	has "a very wide terminal works" "$out" "wide-ok"
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'cat\r' 'hello-cat\r' '\004' 'echo after-cat\r' '\004' 2>&1)
	has "an interactive program (cat) reads from the terminal" "$out" "hello-cat"
	has "the shell continues after an interactive program ends" "$out" "after-cat"
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'sleep 30\r' '\003' 'echo alive-after-int rc=$?\r' '\004' 2>&1)
	has "Ctrl+C stops a foreground command and the shell lives" "$out" "alive-after-int rc=130"
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'sleep 30 | cat\r' '\003' 'echo pipe-int rc=$?\r' '\004' 2>&1)
	has "Ctrl+C stops a pipeline and the shell lives" "$out" "pipe-int rc=130"
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'echo partial\003' 'echo after-line-int\r' '\004' 2>&1)
	has "Ctrl+C on an edited line keeps the shell alive" "$out" "after-line-int"
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'kill -TERM $$\r' 'echo x\r' 2>&1; echo rc=$?)
	has "SIGTERM to an interactive shell ends it" "$out" "rc="
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'yes | head -n 2 > /dev/null\r' 'yes | true; echo pipe-rc=$?\r' '\004' 2>&1)
	has "SIGPIPE in an interactive pipeline ends normally" "$out" "pipe-rc=0"
	out=$(env KRYNTAL_CONFIG="$ST/cfg" KRYNTAL_HISTORY="$ST/hist" python3 "$TD/ptydrive.py" "$ABSBIN" 'echo redir-out > '"$ST"'/r.txt\r' 'cat < '"$ST"'/r.txt\r' 'echo err 2>&1 >/dev/null | cat\r' '\004' 2>&1)
	has "redirects work in an interactive session" "$out" "redir-out"
	out=$(python3 - "$ABSBIN" "$ST" <<'PYW'
import fcntl, os, pty, select, signal, struct, sys, termios, time
prog, st = sys.argv[1], sys.argv[2]
pid, fd = pty.fork()
if pid == 0:
    os.environ.update(KRYNTAL_CONFIG=st + "/cfg", KRYNTAL_HISTORY=st + "/hist", TERM="xterm-256color")
    os.execv(prog, [prog])
def rd(t):
    buf = b""
    end = time.time() + t
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.1)
        if r:
            try:
                d = os.read(fd, 65536)
            except OSError:
                break
            if not d:
                break
            buf += d
    return buf
out = rd(1)
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 30, 40, 0, 0))
os.kill(pid, signal.SIGWINCH)
out += rd(0.5)
os.write(fd, b"stty size\r")
out += rd(1)
os.write(fd, b"sleep 1\r")
time.sleep(0.2)
fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", 50, 120, 0, 0))
os.killpg(os.getpgid(pid), signal.SIGWINCH)
out += rd(1.5)
os.write(fd, b"stty size\r")
out += rd(1)
os.write(fd, b"echo winch-alive\r")
out += rd(1)
os.write(fd, b"\004")
out += rd(1)
try:
    os.waitpid(pid, os.WNOHANG)
except OSError:
    pass
sys.stdout.write(out.decode("utf-8", "replace"))
PYW
)
	has "SIGWINCH at the prompt keeps the shell alive" "$out" "30 40"
	has "SIGWINCH during a command is passed on the new size" "$out" "50 120"
	has "the shell works after SIGWINCH" "$out" "winch-alive"
	L=$(i=0; while [ $i -lt 300 ]; do printf 'echo n%d\\r ' "$i"; i=$((i + 1)); done)
	# shellcheck disable=SC2086
	out=$(eval "env KRYNTAL_CONFIG='$ST/cfg' KRYNTAL_HISTORY='$ST/hist' python3 '$TD/ptydrive.py' '$ABSBIN' $(printf '%s' "$L" | sed "s/echo n\([0-9]*\)\\\\r/'echo n\1\\\\r'/g") '\\004'" 2>&1)
	has "a long session with 300 commands completes" "$out" "n299"
fi

printf 'false\necho second\n' > "$ST/flows/failflow.flow"
out=$(sb -c 'flow run failflow; echo flow-rc=$?; echo shell-alive' 2>&1)
has "a failing flow leaves the shell alive" "$out" "shell-alive"
has "a failing flow reports a failure" "$out" "flow-rc="
lacks "a failing flow stops before the next step" "$out" "second"
out=$(printf 'false\nretry -n\necho still-here\n' | sb 2>&1)
has "recovery after an error keeps the session alive" "$out" "still-here"

out=$(sb -c 'type cd' 2>&1)
has "type reports a built-in" "$out" "cd is a built-in command"
out=$(sb -c 'type no-such-cmd-zz; echo rc=$?' 2>&1)
has "type fails for an unknown name" "$out" "rc=1"

printf 'SRC_VAR=from-source\n' > "$ST/src.sh"
out=$(sb -c "source $ST/src.sh; echo \$SRC_VAR" 2>&1)
has "source keeps variables in the shell" "$out" "from-source"
out=$(sb -c 'source /no/such/file-zz; echo rc=$?' 2>&1)
has "source fails for a missing file" "$out" "rc=1"
out=$(KRYNTAL_POWER_DRYRUN=1 sb -c 'reboot' 2>&1)
has "reboot asks for a restart" "$out" "reboot"
out=$(KRYNTAL_POWER_DRYRUN=1 sb -c 'poweroff' 2>&1)
has "poweroff asks for power off" "$out" "off"
out=$(KRYNTAL_POWER_DRYRUN=1 sb -c 'reboot now; echo rc=$?' 2>&1)
has "reboot refuses arguments" "$out" "rc=2"
for c in reboot poweroff halt suspend hibernate logout source; do
	out=$(sb -c "type $c" 2>&1)
	has "$c is a built-in" "$out" "built-in"
done
out=$(sb -c 'logout; echo after' 2>&1)
lacks "logout leaves the shell" "$out" "after"

rm -rf "$ST"

printf '%s: %s tests, %s failed\n' "$0" "$N" "$FAILS"
[ "$FAILS" -eq 0 ]
