#!/bin/bash
# Build on the original SM-T805 Test16 host. No flashing or device writes.
set -euo pipefail
cd "$(dirname "$0")/../.."
src=$PWD
base=/opt/chagall
old=$base/images/linux-test16
out=$base/images/linux-test19
build=$base/build-test19
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
for t in mkbootimg make arm-linux-gnueabihf-gcc python3; do command -v "$t"; done
git diff --quiet HEAD -- || { echo "Tracked files changed"; exit 1; }
git diff --exit-code 59eca961ea13195bf09e9d819bbe2ace6550cb21 HEAD -- . ':(exclude)chagall'
(
    cd "$old"
    sha256sum -c SHA256SUMS
    echo '1ff23a395507fc48c6e8448489c5f991528ddbc83b860d6a116f47d4d0a5b202  recovery.img' | sha256sum -c -
)
test -x "$old/initramfs/bin/busybox"
test -f "$base/images/linux-test13/extra.list"
grep -q 'maxcpus=1 ' "$old/kernel.config"
test ! -e "$out"
mkdir -p "$build"
cfg=$build/.config
cp "$old/kernel.config" "$cfg"
off=(PROVE_LOCKING LOCK_STAT DEBUG_LOCK_ALLOC DEBUG_SPINLOCK DEBUG_MUTEXES
     DEBUG_RT_MUTEXES DEBUG_WW_MUTEX_SLOWPATH DEBUG_RWSEMS DEBUG_ATOMIC_SLEEP)
args=()
for n in "${off[@]}"; do args+=(-d "$n"); done
scripts/config --file "$cfg" --set-str LOCALVERSION -chagalllte-v19 "${args[@]}"
make O="$build" olddefconfig
scripts/diffconfig "$old/kernel.config" "$cfg" | tee "$build/test19.diff"
for n in "${off[@]}" LOCKDEP PROVE_RCU; do
    if grep -qx "CONFIG_$n=y" "$cfg"; then echo "$n still enabled"; exit 1; fi
done
for n in SMP HOTPLUG_CPU DEBUG_FS EXT4_FS USB_ETH MMC_DW_EXYNOS FB_SIMPLE RMI4_I2C CMDLINE_FORCE; do
    grep -qx "CONFIG_$n=y" "$cfg" || { echo "Missing $n"; exit 1; }
done
diff <(grep -E '^CONFIG_(CMDLINE|INITRAMFS_SOURCE)=' "$old/kernel.config") \
     <(grep -E '^CONFIG_(CMDLINE|INITRAMFS_SOURCE)=' "$cfg")
make O="$build" -j"${JOBS:-4}" zImage
mkdir "$out"
cd "$out"
cp "$cfg" kernel.config
cp "$build/test19.diff" .
cp "$build/arch/arm/boot/zImage" .
cp "$old/exynos5420-chagall-lte.dtb" .
python3 - "$old" <<'PY'
from pathlib import Path
import struct,sys
old = Path(sys.argv[1])
w = bytearray((old/'zImage-dtb').read_bytes())
dt = Path('exynos5420-chagall-lte.dtb').read_bytes()
if w[4096:] != (old/'zImage').read_bytes()+dt or struct.unpack_from('<III',w,36)!=(0x016f2818,0,len(w)):
    sys.exit('Unexpected Test16 wrapper')
w[4096:] = Path('zImage').read_bytes()+dt
struct.pack_into('<I',w,44,len(w))
Path('zImage-dtb').write_bytes(w)
PY
mkbootimg --header_version 0 --kernel zImage-dtb --base 0x10000000 \
  --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 \
  --second_offset 0x00f00000 --tags_offset 0x00000100 --pagesize 2048 \
  --board '' --cmdline '' --output boot.img
printf SEANDROIDENFORCE >> boot.img
python3 - <<'PY'
from pathlib import Path
import sys
k=Path('zImage-dtb').read_bytes()
if Path('boot.img').read_bytes()[2048:2048+len(k)] != k:
    sys.exit('Payload mismatch')
PY
tarname=chagall-linux-test19-BOOT.tar
python3 "$src/chagall/scripts/package-test18.py" "$base/backup/BOOT.img" \
    boot.img "$(sha256sum boot.img | cut -d' ' -f1)" "$tarname"
tar -xOf "$tarname" boot.img | cmp - boot.img
sha256sum kernel.config test19.diff *.dtb zImage zImage-dtb boot.img "$tarname" > SHA256SUMS
sha256sum -c SHA256SUMS
echo "TEST19 READY $out/$tarname"
