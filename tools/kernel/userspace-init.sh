#!/bin/busybox sh
/bin/busybox --install -s /bin
export PATH=/bin
mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev 2>/dev/null
mount -t securityfs securityfs /sys/kernel/security 2>/dev/null
echo "KRYONK-START"
echo "KRYONK-UNAME: $(uname -r)"
echo "KRYONK-PROC: $(cat /proc/kryonk 2>/dev/null | tr '\n' ' ')"
echo "KRYONK-BORE: $(cat /proc/sys/kernel/sched_bore 2>/dev/null || echo none)"
echo "KRYONK-LOCKDOWN: $(cat /sys/kernel/security/lockdown 2>/dev/null || echo none)"
echo "KRYONK-LSM: $(cat /sys/kernel/security/lsm 2>/dev/null || echo none)"
echo "KRYONK-GUARD: kptr=$(cat /proc/sys/kernel/kptr_restrict 2>/dev/null) dmesg=$(cat /proc/sys/kernel/dmesg_restrict 2>/dev/null) oops=$(cat /proc/sys/kernel/panic_on_oops 2>/dev/null)"
if [ -e /proc/sys/kernel/kryonk/lock ]; then
  echo 1 > /proc/sys/kernel/kryonk/lock 2>/dev/null
  if echo 0 > /proc/sys/kernel/kryonk/lock 2>/dev/null; then echo "KRYONK-LOCKTEST: fail"; else echo "KRYONK-LOCKTEST: ok"; fi
  echo "KRYONK-LOCKED: $(grep '^locked:' /proc/kryonk 2>/dev/null | cut -d' ' -f2)"
else
  echo "KRYONK-LOCKTEST: none"
fi
echo "KRYONK-DONE"
sync
poweroff -f
echo o > /proc/sysrq-trigger
sleep 30
