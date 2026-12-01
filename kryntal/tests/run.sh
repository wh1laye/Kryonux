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

out=$("$BIN" -c 'help')
has "help lists history" "$out" "history [N|clear]"
has "help mentions Ctrl+R" "$out" "Ctrl+R"

"$BIN" -c 'history clear'
eq "history clear exits with 0" "$?" "0"
out=$("$BIN" -c 'history')
eq "history clear empties the file" "$out" "History is empty."
if [ -s "$HF" ]; then bad "history clear truncates the file"; else ok "history clear truncates the file"; fi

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
else
	printf 'skip interactive history tests (python3 not found)\n'
fi

printf '%s: %s tests, %s failed\n' "$0" "$N" "$FAILS"
[ "$FAILS" -eq 0 ]
