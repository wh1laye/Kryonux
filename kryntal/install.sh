#!/bin/sh
set -eu

here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
prefix=
destdir=

usage()
{
	cat <<'USAGE'
Usage: install.sh [--prefix DIR] [--destdir DIR]

Builds Kryntal from source and installs it together with the ready-made themes.

  --prefix DIR    installation prefix (default: /usr/local as root, ~/.local otherwise)
  --destdir DIR   stage the installation under DIR, for packaging
  -h, --help      show this help and exit
USAGE
}

die()
{
	printf 'install.sh: %s\n' "$*" >&2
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

[ "$(uname -s)" = Linux ] || die "only Linux is supported"
case $(uname -m) in
	x86_64 | amd64 | aarch64 | arm64) ;;
	*) die "only x86_64 and ARM64 are supported, this is $(uname -m)" ;;
esac

command -v make >/dev/null 2>&1 || die "make is required"
if [ -z "${CC:-}" ]; then
	command -v gcc >/dev/null 2>&1 || die "a C compiler is required: install gcc or set CC"
fi
[ -f "$here/Makefile" ] || die "Makefile not found in $here"

printf 'Building Kryntal\n'
make -C "$here" clean >/dev/null 2>&1 || true
make -C "$here" PREFIX="$prefix" kryntal || die "the build failed"

printf 'Installing to %s%s\n' "$destdir" "$prefix"
make -C "$here" PREFIX="$prefix" DESTDIR="$destdir" install || die "the installation failed"
make -C "$here" clean >/dev/null 2>&1 || true

bin=$destdir$prefix/bin/kryntal
[ -x "$bin" ] || die "$bin was not installed"
if [ -z "$destdir" ]; then
	"$bin" --version >/dev/null 2>&1 || die "the installed kryntal does not start"
fi

printf 'Installed: %s\n' "$bin"
[ -x "$destdir$prefix/bin/kryntal-login" ] || die "kryntal-login was not installed"
printf 'Themes:    %s%s/share/kryntal/themes\n' "$destdir" "$prefix"
printf 'Config:    mkdir -p ~/.config/kryntal && cp %s%s/share/kryntal/config.example ~/.config/kryntal/config\n' "$destdir" "$prefix"
case :${PATH:-}: in
	*:"$prefix/bin":*) ;;
	*) printf 'Note: %s/bin is not in PATH\n' "$prefix" ;;
esac
