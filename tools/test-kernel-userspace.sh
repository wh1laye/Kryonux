#!/bin/bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
K=$HERE/kernel
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
fail() { printf 'тест не пройден: %s\n' "$*" >&2; exit 1; }
ok() { printf 'ok: %s\n' "$*"; }
command -v python3 >/dev/null || fail "нужен python3"

printf 'junk' > "$T/notk"
printf 'fake-busybox-binary' > "$T/bb"
python3 "$K/mkcpio.py" "$T/out.gz" "$T/bb" "$K/userspace-init.sh"
python3 - "$T/out.gz" "$K/userspace-init.sh" <<'EOP'
import gzip, sys
data = gzip.open(sys.argv[1]).read()
init = open(sys.argv[2], "rb").read()
pos = 0
seen = {}
while True:
    h = data[pos:pos + 110]
    assert h[:6] == b"070701", "magic"
    f = [int(h[6 + 8 * i:14 + 8 * i], 16) for i in range(13)]
    mode, size, rmaj, rmin, nsz = f[1], f[6], f[9], f[10], f[11]
    name = data[pos + 110:pos + 110 + nsz - 1].decode()
    assert data[pos + 110 + nsz - 1] == 0, "terminator"
    npos = pos + 110 + nsz
    npos += (4 - npos % 4) % 4
    body = data[npos:npos + size]
    pos = npos + size
    pos += (4 - pos % 4) % 4
    assert pos % 4 == 0
    if name == "TRAILER!!!":
        break
    seen[name] = (mode, body, rmaj, rmin)
assert pos == len(data), "хвост после trailer"
assert seen["init"][0] == 0o100755 and seen["init"][1] == init, "init"
assert seen["bin/busybox"][1] == b"fake-busybox-binary", "busybox"
assert seen["dev/console"][0] == 0o020600 and seen["dev/console"][2:] == (5, 1), "console"
assert seen["dev/null"][0] == 0o020666 and seen["dev/null"][2:] == (1, 3), "null"
for d in ("bin", "dev", "proc", "sys", "tmp"):
    assert seen[d][0] == 0o040755, d
EOP
ok "initramfs: формат newc, init, busybox, узлы console и null"

sh -n "$K/userspace-init.sh" || fail "userspace-init.sh с ошибкой синтаксиса"
for m in KRYONK-START KRYONK-UNAME KRYONK-PROC KRYONK-BORE KRYONK-LOCKDOWN KRYONK-LSM KRYONK-DONE; do
  grep -q "$m" "$K/userspace-init.sh" || fail "в init нет $m"
done
ok "init печатает все маркеры"

good() {
  printf 'boot noise\r\nKRYONK-START\r\nKRYONK-UNAME: 6.18.10-kryonk-0.4\r\nKRYONK-PROC: kryonk 0.4 release 6.18.10-kryonk-0.4 \r\nKRYONK-BORE: 1\r\nKRYONK-LOCKDOWN: none [integrity] confidentiality\r\nKRYONK-LSM: lockdown,capability,landlock,yama,apparmor,bpf\r\nKRYONK-GUARD: kptr=2 dmesg=1 oops=1\r\nKRYONK-LOCKTEST: ok\r\nKRYONK-LOCKED: 1\r\nKRYONK-DONE\r\n'
}
good > "$T/good.log"
bash "$K/userspace-verdict.sh" "$T/good.log" 6.18.10-kryonk-0.4 0.4 >/dev/null 2>&1 || fail "хороший лог отвергнут"
ok "хороший лог принят"

try() {
  local name=$1 filter=$2 krel=${3:-6.18.10-kryonk-0.4} cver=${4:-0.4}
  good | eval "$filter" > "$T/bad.log"
  if bash "$K/userspace-verdict.sh" "$T/bad.log" "$krel" "$cver" >/dev/null 2>&1; then fail "принят лог: $name"; fi
}
try "нет DONE" "grep -v KRYONK-DONE"
try "нет START" "grep -v KRYONK-START"
try "чужой uname" "cat" 6.18.9-kryonk-0.4
try "чужая версия kryonk" "cat" 6.18.10-kryonk-0.4 0.3
try "нет lockdown" "sed 's/^KRYONK-LOCKDOWN: .*/KRYONK-LOCKDOWN: none\r/'"
try "паника" "cat; printf 'Kernel panic - not syncing\r\n'"
try "guard не выставлен" "sed 's/^KRYONK-GUARD: .*/KRYONK-GUARD: kptr=0 dmesg=0 oops=0\r/'"
try "lock не односторонний" "sed 's/^KRYONK-LOCKTEST: .*/KRYONK-LOCKTEST: fail\r/'"
try "lock не включён" "sed 's/^KRYONK-LOCKED: .*/KRYONK-LOCKED: 0\r/'"
try "нет проверки lock" "grep -v KRYONK-LOCKTEST"
try "oops в логе" "cat; printf 'Oops: 0002 [#1] PREEMPT SMP\r\n'"
try "BUG в логе" "cat; printf 'BUG: unable to handle page fault\r\n'"
try "Call Trace в логе" "cat; printf 'Call Trace:\r\n'"
try "пустой лог" "cat >/dev/null"
try "нет /proc/kryonk" "sed 's/^KRYONK-PROC: .*/KRYONK-PROC: \r/'"
if bash "$K/userspace-verdict.sh" "$T/nonexistent.log" >/dev/null 2>&1; then fail "принят отсутствующий лог"; fi
ok "плохие логи отвергаются: нет done, start, чужие версии, lockdown, паника, /proc/kryonk"

for m in KRYONK-GUARD KRYONK-LOCKTEST KRYONK-LOCKED; do
  grep -q "$m" "$K/userspace-init.sh" || fail "в init нет $m"
done
ok "init проверяет guard и одностороннюю блокировку"

python3 "$K/mkcpio.py" "$T/out2.gz" "$T/bb" "$K/userspace-init.sh"
cmp -s "$T/out.gz" "$T/out2.gz" || fail "сборка initramfs не воспроизводима"
ok "initramfs собирается воспроизводимо"
head -c 3000000 /dev/zero > "$T/bigbb"
python3 "$K/mkcpio.py" "$T/big.gz" "$T/bigbb" "$K/userspace-init.sh" || fail "большой busybox не упакован"
[ "$(python3 -c "import gzip,sys; print(len(gzip.open(sys.argv[1]).read()) > 3000000)" "$T/big.gz")" = True ] || fail "большой busybox потерян"
ok "большой файл попадает в initramfs"
if python3 "$K/mkcpio.py" "$T/x.gz" "$T/nonexistent" "$K/userspace-init.sh" >/dev/null 2>&1; then fail "mkcpio принял отсутствующий busybox"; fi
ok "mkcpio отвергает отсутствующий busybox"
for f in boot-check.sh userspace-check.sh userspace-verdict.sh build-kryonk.sh kryonk-source.sh lib.sh pin-kernel.sh; do bash -n "$K/$f" || fail "$f: синтаксис"; done
ok "скрипты ядра проходят bash -n"

KK=$HERE/iso/kryonux-kernel
KB=$T/boot
mkdir -p "$KB/limine"
mkk() { head -c 514 /dev/zero > "$1"; printf 'HdrS%s' "$2" >> "$1"; }
mkk "$T/kA" A; mkk "$T/kB" B; mkk "$T/kC" C; printf 'iA' > "$T/iA"; printf 'iB' > "$T/iB"; printf 'iC' > "$T/iC"
printf 'timeout: 3\n\n/Kryonux\n    protocol: linux\n    path: boot():/vmlinuz\n    module_path: boot():/initramfs.img\n    cmdline: root=PARTUUID=x rw\n' > "$KB/limine/limine.conf"
kk() { KRYONUX_BOOT=$KB KRYONUX_SBDIR=$T/nosb bash "$KK" "$@"; }
entries() { grep -c '^/.*(previous kernel)' "$KB/limine/limine.conf"; }
kk install "$T/kA" "$T/iA" >/dev/null || fail "first kernel install"
[ "$(entries)" = 0 ] || [ ! -s "$KB/vmlinuz.old" ] || fail "fallback entry without a previous kernel"
ok "first install has no previous kernel and no dangling fallback entry"
kk install "$T/kB" "$T/iB" >/dev/null || fail "update to kernel B"
[ "$(entries)" = 1 ] && cmp -s "$KB/vmlinuz.old" "$T/kA" && cmp -s "$KB/initramfs.img.old" "$T/iA" || fail "update does not keep the previous kernel entry"
grep -A5 'previous kernel' "$KB/limine/limine.conf" | grep -q 'path: boot():/vmlinuz.old' || fail "fallback entry does not point to vmlinuz.old"
grep -A5 'previous kernel' "$KB/limine/limine.conf" | grep -q 'kernel_path: boot():/vmlinuz.old' || fail "fallback entry has no kernel_path"
grep -A5 'previous kernel' "$KB/limine/limine.conf" | grep -q 'module_path: boot():/initramfs.img.old' || fail "fallback entry has no previous initramfs"
grep -A5 'previous kernel' "$KB/limine/limine.conf" | grep -q 'cmdline: root=PARTUUID=x rw' || fail "fallback entry lost the cmdline"
ok "update keeps a fallback Limine entry for the previous working kernel"
kk install "$T/kB" "$T/iB" >/dev/null || fail "repeated install of the same kernel"
cmp -s "$KB/vmlinuz.old" "$T/kA" && cmp -s "$KB/initramfs.img.old" "$T/iA" || fail "repeated install overwrote the previous working kernel"
ok "installing the same kernel again does not destroy the previous working kernel"
kk install "$T/kC" "$T/iC" >/dev/null || fail "update to kernel C"
[ "$(entries)" = 1 ] && cmp -s "$KB/vmlinuz.old" "$T/kB" || fail "second update lost the fallback"
ok "a second update moves the fallback forward and keeps exactly one entry"
kk install "$T/notk" "$T/iA" >/dev/null 2>&1 && fail "a broken kernel was installed"
cmp -s "$KB/vmlinuz" "$T/kC" && cmp -s "$KB/vmlinuz.old" "$T/kB" && [ "$(entries)" = 1 ] || fail "a failed update changed the boot files"
ok "a failed update leaves the current kernel, the fallback kernel and the entry intact"
kk install "$T/kA" "$T/nosuchinitramfs" >/dev/null 2>&1 && fail "a missing initramfs was accepted"
cmp -s "$KB/vmlinuz" "$T/kC" && cmp -s "$KB/initramfs.img" "$T/iC" && cmp -s "$KB/vmlinuz.old" "$T/kB" || fail "a missing initramfs changed the boot files"
ok "a missing initramfs does not leave a kernel and initramfs mismatch"
[ -z "$(find "$KB" -name '*.new')" ] || fail "temporary files left in /boot"
ok "no temporary files are left after failed updates"
if [ "$(id -u)" = 0 ] && command -v mount >/dev/null && unshare -m true >/dev/null 2>&1; then
  SB=$T/smallboot
  mkdir -p "$SB"
  { head -c 514 /dev/zero; printf 'HdrS'; head -c 3000000 /dev/zero; } > "$T/kBig"
  if unshare -m bash -c "mount -t tmpfs -o size=2m tmpfs '$SB' 2>/dev/null || exit 3; mkdir -p '$SB/limine'; cp -a '$KB/limine/limine.conf' '$SB/limine/'; cp -a '$KB/vmlinuz' '$KB/vmlinuz.old' '$KB/initramfs.img' '$KB/initramfs.img.old' '$SB/'; b=\$(cd '$SB' && find . -type f | LC_ALL=C sort | xargs sha256sum | sha256sum); if KRYONUX_BOOT='$SB' KRYONUX_SBDIR='$T/nosb' bash '$KK' install '$T/kBig' '$T/iA' >/dev/null 2>&1; then exit 4; fi; a=\$(cd '$SB' && find . -type f | LC_ALL=C sort | xargs sha256sum | sha256sum); [ \"\$a\" = \"\$b\" ] || exit 5; exit 0"; then
    ok "a full /boot aborts the update without damaging the current kernel, fallback kernel or Limine config"
  else
    rc=$?
    [ "$rc" = 3 ] && printf 'skip: cannot mount a small tmpfs for the full /boot check\n' || fail "full /boot scenario failed (code $rc)"
  fi
fi
kk rollback >/dev/null || fail "rollback after a bad update"
cmp -s "$KB/vmlinuz" "$T/kB" && [ "$(entries)" = 1 ] || fail "rollback lost the fallback entry"
ok "rollback restores the previous kernel and the fallback entry stays in Limine"
printf 'timeout: 3\n\n/Kryonux\n    protocol: linux\n    path: boot():/vmlinuz\n    cmdline: root=PARTUUID=y rw\n\n/Kryonux (previous kernel)\n    protocol: linux\n    path: boot():/vmlinuz.old\n    cmdline: root=PARTUUID=y rw\n' > "$KB/limine/limine.conf"
kk install "$T/kA" "$T/iA" >/dev/null || fail "install over a config with an entry without initramfs"
grep -A5 'previous kernel' "$KB/limine/limine.conf" | grep -q 'module_path: boot():/initramfs.img.old' && [ "$(entries)" = 1 ] || fail "existing fallback entry was not given the previous initramfs"
ok "an existing fallback entry gets the previous initramfs without duplicating"

echo "все тесты пройдены"
