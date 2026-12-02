#!/bin/sh
set -eu

die() {
	printf 'kryntal-install: %s\n' "$1" >&2
	exit 1
}

usage() {
	cat <<'USAGE'
Usage: ./install.sh [--prefix DIR] [--destdir DIR] [--help]

Builds Kryntal from source and installs it.
Supported systems: Linux x86_64 and Linux ARM64 (aarch64).

  --prefix DIR   install prefix (default: /usr/local as root, ~/.local otherwise)
  --destdir DIR  staging root for packaging
  -h, --help     show this help
USAGE
}

main() {
	SELF=$(cd "$(dirname "$0")" && pwd)
	PREFIX=${PREFIX:-}
	DESTDIR=${DESTDIR:-}

	while [ $# -gt 0 ]; do
		case $1 in
			--prefix)
				[ $# -ge 2 ] || die "--prefix needs an argument"
				PREFIX=$2
				shift 2
				;;
			--prefix=*)
				PREFIX=${1#--prefix=}
				shift
				;;
			--destdir)
				[ $# -ge 2 ] || die "--destdir needs an argument"
				DESTDIR=$2
				shift 2
				;;
			--destdir=*)
				DESTDIR=${1#--destdir=}
				shift
				;;
			-h | --help)
				usage
				exit 0
				;;
			*) die "unknown option: $1" ;;
		esac
	done

	[ "$(uname -s)" = Linux ] || die "unsupported system $(uname -s): only Linux is supported"
	case $(uname -m) in
		x86_64 | amd64 | aarch64 | arm64) ;;
		*) die "unsupported architecture $(uname -m): only x86_64 and ARM64 are supported" ;;
	esac

	command -v make >/dev/null 2>&1 || die "make is required"
	command -v "${CC:-cc}" >/dev/null 2>&1 || die "a C compiler is required (set CC to choose one)"
	[ -f "$SELF/Makefile" ] && [ -f "$SELF/main.c" ] || die "sources not found next to install.sh"

	if [ -z "$PREFIX" ]; then
		if [ "$(id -u)" -eq 0 ]; then
			PREFIX=/usr/local
		else
			[ -n "${HOME:-}" ] || die "HOME is not set; pass --prefix"
			PREFIX=$HOME/.local
		fi
	fi
	case $PREFIX in
		/*) ;;
		*) die "the prefix must be an absolute path: $PREFIX" ;;
	esac

	printf 'Building Kryntal from source...\n'
	make -C "$SELF" clean >/dev/null
	make -C "$SELF" PREFIX="$PREFIX"
	printf 'Installing to %s%s...\n' "$DESTDIR" "$PREFIX"
	make -C "$SELF" install PREFIX="$PREFIX" DESTDIR="$DESTDIR"
	make -C "$SELF" clean >/dev/null

	printf 'Installed: %s%s/bin/kryntal\n' "$DESTDIR" "$PREFIX"
	printf 'Config: ~/.config/kryntal/config (example: %s/share/kryntal/config.example)\n' "$PREFIX"
	printf 'Themes: %s/share/kryntal/themes (your own go to ~/.config/kryntal/themes); set "theme = NAME" in the config.\n' "$PREFIX"
	printf 'Language: set "lang = en" or "lang = ru" in the config, or export KRYNTAL_LANG.\n'
	case :${PATH:-}: in
		*":$PREFIX/bin:"*) ;;
		*) printf 'Add %s/bin to PATH to run kryntal.\n' "$PREFIX" ;;
	esac
}

main "$@"
