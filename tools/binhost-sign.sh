#!/bin/bash
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)

[ $# -eq 1 ] && [ -d "$1" ] || { echo "usage: MINISIGN_KEY=file-or-key [MINISIGN_PASSWORD=...] $0 binpkg-dir" >&2; exit 1; }
DIR=$1
n=0
for f in "$DIR"/*.tar.gz; do
  [ -f "$f" ] || continue
  [ -f "$f.meta" ] || { echo "no metadata for $f" >&2; exit 1; }
  grep -q '^arch=x86_64$' "$f.meta" || { echo "$f.meta is not an x86_64 package" >&2; exit 1; }
  bash "$HERE/sign.sh" "$f" "$f.meta"
  [ -s "$f.minisig" ] && [ -s "$f.meta.minisig" ] || { echo "signing skipped or failed for $f" >&2; exit 1; }
  n=$((n+1))
done
[ "$n" -gt 0 ] || { echo "no binary packages in $DIR" >&2; exit 1; }
echo "signed $n binary packages in $DIR, publish the whole directory as BINHOST"
