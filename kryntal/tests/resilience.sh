#!/bin/sh
set -u

BIN=${1:-./kryntal}
BIN=$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")
TESTDIR=$(cd "$(dirname "$0")" && pwd)
TMP=$(mktemp -d)
FAILS=0
N=0
trap 'rm -rf "$TMP"' EXIT INT TERM

unset KRYNTAL_LANG KRYNTAL_CONFIG XDG_CONFIG_HOME NO_COLOR
export LC_ALL=C
export HOME="$TMP/home"
mkdir -p "$HOME" "$TMP/p" "$TMP/proj"
TERM=xterm-256color
export TERM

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

rb() {
	env KRYNTAL_CONFIG="$1" KRYNTAL_HISTORY="$2" KRYNTAL_PROFILES="$TMP/p" "$BIN" -c 'echo alive' 2>&1 | tr -c '[:print:]\n' '?'
}

head -c 4000 /dev/urandom > "$TMP/binary"
head -c 3000000 /dev/urandom > "$TMP/huge"
printf 'theme=' > "$TMP/cut"
printf 'prompt_style=\000\000\377\nhighlight=maybe\ntheme=nonexistent\nalias x =\nfn broken() {\n' > "$TMP/mixed"
head -c 200000 /dev/zero | tr '\0' 'a' > "$TMP/longline"
printf '\377\376\n12:x\n:::\n1\t2\t3\n9\t9\t0\techo ok\n' > "$TMP/badhist"
: > "$TMP/empty"
mkdir "$TMP/dir"

for c in binary huge cut mixed longline empty dir; do
	out=$(rb "$TMP/$c" "$TMP/hist")
	has "damaged config '$c' keeps the shell running" "$out" "alive"
done
out=$(rb "$TMP/binary" "$TMP/hist")
has "a binary config is reported" "$out" "ignored"
out=$(rb "$TMP/mixed" "$TMP/hist")
has "a damaged value is reported and skipped" "$out" "ignored"
out=$(env KRYNTAL_CONFIG="$TMP/mixed" "$BIN" -c 'echo $HOME >/dev/null; echo after-defaults' 2>&1)
has "damaged settings fall back to defaults" "$out" "after-defaults"
chmod 000 "$TMP/cut" 2>/dev/null
out=$(rb "$TMP/cut" "$TMP/hist")
has "an unreadable config keeps the shell running" "$out" "alive"
chmod 644 "$TMP/cut"

for h in binary huge badhist longline dir empty; do
	out=$(rb "$TMP/none" "$TMP/$h")
	has "damaged history '$h' keeps the shell running" "$out" "alive"
done
out=$(printf 'echo one\nexit\n' | env KRYNTAL_CONFIG="$TMP/none" KRYNTAL_HISTORY="$TMP/huge" "$BIN" 2>&1 | tr -c '[:print:]\n' '?')
has "stdin session over a binary history works" "$out" "one"
out=$(printf 'history\nexit\n' | env KRYNTAL_CONFIG="$TMP/none" KRYNTAL_HISTORY="$TMP/badhist" "$BIN" 2>&1 | tr -c '[:print:]\n' '?')
has "history lists the valid entry of a damaged file" "$out" "echo ok"

printf 'match = %s\nFOO=\377\376\nBAR = "unterminated\n\001\002\n' "$TMP/proj" > "$TMP/p/bad.profile"
head -c 3000 /dev/urandom > "$TMP/p/binary.profile"
printf 'match\nmatch =\n=\n' > "$TMP/p/junk.profile"
printf '\000\001\002\377' > "$TMP/proj/.kryntal"
out=$(cd "$TMP/proj" && env KRYNTAL_CONFIG="$TMP/none" KRYNTAL_HISTORY="$TMP/hist" KRYNTAL_PROFILES="$TMP/p" "$BIN" -c 'context; echo alive' 2>&1 | tr -c '[:print:]\n' '?')
has "damaged profiles and a binary .kryntal keep the shell running" "$out" "alive"
out=$(cd "$TMP/proj" && env KRYNTAL_CONFIG="$TMP/none" KRYNTAL_HISTORY="$TMP/hist" KRYNTAL_PROFILES="$TMP/p" "$BIN" -c 'context; echo alive' 2>&1 | tr -c '[:print:]\n' '?')
has "an invalid profile line is reported" "$out" "ignored"
out=$(cd "$TMP/proj" && env KRYNTAL_CONFIG="$TMP/none" KRYNTAL_HISTORY="$TMP/hist" KRYNTAL_PROFILES="$TMP/p" "$BIN" "$TMP/proj/.kryntal" 2>&1 | tr -c '[:print:]\n' '?'; echo done)
has "running a binary .kryntal file does not crash" "$out" "done"

if command -v python3 >/dev/null 2>&1; then
	out=$(env KRYNTAL_CONFIG="$TMP/none" KRYNTAL_HISTORY="$TMP/hist" python3 "$TESTDIR/resilience.py" "$BIN" 2>&1)
	printf '%s\n' "$out"
	case $out in
		*", 0 failed"*) ok "resilience.py passes" ;;
		*) bad "resilience.py passes" ;;
	esac
fi

printf '%s: %s tests, %s failed\n' "$0" "$N" "$FAILS"
[ "$FAILS" -eq 0 ]
