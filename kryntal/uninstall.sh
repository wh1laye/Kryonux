#!/bin/sh
set -eu

die() {
	printf 'kryntal-uninstall: %s\n' "$1" >&2
	exit 1
}

usage() {
	cat <<'USAGE'
Usage: ./uninstall.sh [--prefix DIR] [--destdir DIR] [--purge] [--help]

Removes an installed Kryntal.

  --prefix DIR   install prefix (default: /usr/local as root, ~/.local otherwise)
  --destdir DIR  staging root used at install time
  --purge        also remove ~/.config/kryntal
  -h, --help     show this help
USAGE
}

main() {
	PREFIX=${PREFIX:-}
	DESTDIR=${DESTDIR:-}
	PURGE=0
	REMOVED=0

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
			--purge)
				PURGE=1
				shift
				;;
			-h | --help)
				usage
				exit 0
				;;
			*) die "unknown option: $1" ;;
		esac
	done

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

	BIN=$DESTDIR$PREFIX/bin/kryntal
	SHARE=$DESTDIR$PREFIX/share/kryntal

	if [ -e "$BIN" ] || [ -L "$BIN" ]; then
		rm -f "$BIN"
		printf 'Removed %s\n' "$BIN"
		REMOVED=1
	fi
	if [ -d "$SHARE" ]; then
		rm -f "$SHARE/config.example"
		if [ -d "$SHARE/themes" ]; then
			rm -f "$SHARE"/themes/*.theme
			rmdir "$SHARE/themes" 2>/dev/null || true
		fi
		rmdir "$SHARE" 2>/dev/null || true
		printf 'Removed %s\n' "$SHARE"
		REMOVED=1
	fi

	if [ "$PURGE" -eq 1 ]; then
		[ -n "${HOME:-}" ] || die "HOME is not set; cannot purge the config"
		CFG=${XDG_CONFIG_HOME:-$HOME/.config}/kryntal
		if [ -d "$CFG" ]; then
			rm -rf "$CFG"
			printf 'Removed %s\n' "$CFG"
			REMOVED=1
		fi
	fi

	[ "$REMOVED" -eq 1 ] || die "nothing to remove under $DESTDIR$PREFIX"
	printf 'Kryntal has been uninstalled.\n'
}

main "$@"
