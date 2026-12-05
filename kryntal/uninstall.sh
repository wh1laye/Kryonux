#!/bin/sh
set -eu

here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
prefix=
destdir=
purge=0

usage()
{
	cat <<'USAGE'
Usage: uninstall.sh [--prefix DIR] [--destdir DIR] [--purge]

Removes Kryntal and the themes that came with it.

  --prefix DIR    installation prefix (default: /usr/local as root, ~/.local otherwise)
  --destdir DIR   remove from a staged installation under DIR
  --purge         also remove ~/.config/kryntal (config, history and your own themes)
  -h, --help      show this help and exit
USAGE
}

die()
{
	printf 'uninstall.sh: %s\n' "$*" >&2
	exit 1
}

check_path()
{
	case $2 in
		/*) ;;
		*) die "$1 must be an absolute path: $2" ;;
	esac
	case $2 in
		*[!A-Za-z0-9_./+@:-]*) die "$1 contains unsupported characters: $2" ;;
	esac
}

while [ $# -gt 0 ]; do
	case $1 in
		--prefix)
			[ $# -ge 2 ] || die "option requires an argument: $1"
			prefix=$2
			shift 2
			;;
		--prefix=*)
			prefix=${1#--prefix=}
			shift
			;;
		--destdir)
			[ $# -ge 2 ] || die "option requires an argument: $1"
			destdir=$2
			shift 2
			;;
		--destdir=*)
			destdir=${1#--destdir=}
			shift
			;;
		--purge)
			purge=1
			shift
			;;
		-h | --help)
			usage
			exit 0
			;;
		*)
			die "unknown option: $1"
			;;
	esac
done

if [ -z "$prefix" ]; then
	if [ "$(id -u)" -eq 0 ]; then
		prefix=/usr/local
	else
		[ -n "${HOME:-}" ] || die "HOME is not set, use --prefix"
		prefix=$HOME/.local
	fi
fi

check_path prefix "$prefix"
while [ "${prefix%/}" != "$prefix" ]; do
	prefix=${prefix%/}
done
[ -n "$prefix" ] || die "prefix must not be the filesystem root"
if [ -n "$destdir" ]; then
	check_path destdir "$destdir"
	while [ "${destdir%/}" != "$destdir" ]; do
		destdir=${destdir%/}
	done
fi

bin=$destdir$prefix/bin/kryntal
share=$destdir$prefix/share/kryntal

rm -f -- "$bin" "$share/config.example"
for t in "$here"/themes/*.theme; do
	[ -e "$t" ] || continue
	rm -f -- "$share/themes/$(basename -- "$t")"
done
rmdir "$share/themes" 2>/dev/null || true
rmdir "$share" 2>/dev/null || true
printf 'Removed Kryntal from %s%s\n' "$destdir" "$prefix"

if [ "$purge" -eq 1 ]; then
	case ${XDG_CONFIG_HOME:-} in
		/*) cfg=$XDG_CONFIG_HOME/kryntal ;;
		*)
			[ -n "${HOME:-}" ] || die "HOME is not set, cannot purge"
			cfg=$HOME/.config/kryntal
			;;
	esac
	case $cfg in
		/?*/kryntal) ;;
		*) die "refusing to remove $cfg" ;;
	esac
	if [ -d "$cfg" ] && [ ! -L "$cfg" ]; then
		rm -rf -- "$cfg"
		printf 'Removed %s\n' "$cfg"
	fi
fi
