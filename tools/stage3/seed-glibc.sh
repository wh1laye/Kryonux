#!/bin/bash
set -eu
root=${1:-}
root=${root%/}
ld=$root/usr/lib/ld-linux-x86-64.so.2
[ -x "$ld" ] && [ -e "$root/usr/lib/libc.so.6" ] || exit 0
to=()
at=()
old=()
for n in ld-linux-x86-64.so.2 libc.so.6 libm.so.6 libmvec.so.1 libdl.so.2 libpthread.so.0 librt.so.1 libutil.so.1 \
  libresolv.so.2 libanl.so.1 libnss_files.so.2 libnss_dns.so.2 libnss_compat.so.2 libthread_db.so.1; do
  [ -e "$root/usr/lib/$n" ] || continue
  new=$(readlink -f "$root/usr/lib/$n")
  for d in "$root/lib/x86_64-linux-gnu" "$root/usr/lib/x86_64-linux-gnu" "$root/usr/lib64"; do
    [ -e "$d/$n" ] || [ -L "$d/$n" ] || continue
    [ "$d" -ef "${new%/*}" ] && continue
    [ "$d/$n" -ef "$new" ] && continue
    to+=("${new#"$root"}")
    at+=("$d/$n")
    for f in "$d/$n".*; do
      [ -e "$f" ] || [ -L "$f" ] || continue
      old+=("$f")
    done
  done
done
[ ${#at[@]} != 0 ] || exit 0
ln_bin=$(PATH=$root/usr/bin:$root/bin:$PATH type -P ln)
rm_bin=$(PATH=$root/usr/bin:$root/bin:$PATH type -P rm)
for i in "${!at[@]}"; do
  "$ld" --library-path "$root/usr/lib" "$ln_bin" -sfn "${to[i]}" "${at[i]}"
done
[ ${#old[@]} = 0 ] || "$ld" --library-path "$root/usr/lib" "$rm_bin" -f "${old[@]}"
if [ -n "$root" ]; then ldconfig -r "$root"; else ldconfig; fi
echo "seed glibc now points to /usr/lib (${#at[@]} links)"
