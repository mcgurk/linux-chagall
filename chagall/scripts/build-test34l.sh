#!/bin/bash
# Test34L rebuild from local Test34G files. No device writes.
set -Eeuo pipefail
umask 077
here=$(cd "$(dirname "$0")" && pwd)
base=/opt/chagall
old=$base/images/linux-test34g-4
dt=exynos5420-chagall-lte.dtb
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
unset KBUILD_OUTPUT LOCALVERSION KBUILD_MODPOST_WARN
cd "$old"
sha256sum -c SHA256SUMS
sha256sum -c - <<'HASH'
90f8488cb3db7e485e2de6b96cd688a5db1ae23515f277fb49e7bbabeb4b4cec  kernel.config
c5d6d37c3ebd64886c727b5ca657660bf01c9436f87a6464dcd2660ae791e070  boot.img
b35894627ae0d4a9d1ad0b9630f15cf48888094e8614e6c7f67bac8a7c63080a  exynos5420-chagall-lte.dtb
002d4ea9b2202eca8be5e34b81bb7c654381e8f6af9cc71829ddcddaa66fbaef  test34g.patch
HASH
test -s "$base/images/linux-test23/initramfs/init"
test -s "$base/images/linux-test13/extra.list"
work=$(mktemp -d "$base/rebuild-test34l.XXXXXXXX")
echo "Work directory $work"
src=$work/src
OUT=$work/out
stage=$work/images
mkdir "$OUT" "$stage"
git clone -q --local --no-checkout "$base/src/linux-mainline" "$src"
cd "$src"
git checkout -q --detach 3dac092e98030c301a37b576ab6227f10a8995a0
git apply "$old/test34g.patch"

# Backport Dmitry Torokhov's enable GPIO ownership fix to .remove_new.
# https://lists.openwall.net/linux-kernel/2026/11/05/971
python3 - <<'FIX'
from pathlib import Path
import re
p = Path('drivers/regulator/arizona-ldo1.c')
s = p.read_text()
for pattern, count in [
    (r'^\s*struct gpio_desc \*ena_gpiod;$', 1),
    (r'^[ \t]*ldo1->ena_gpiod = config\.ena_gpiod;\n\n', 1),
    (r'^static void arizona_ldo1_remove\([^\n]*\n\{\n[\s\S]*?^\}\n\n', 1),
    (r'^[ \t]*\.remove_new\s*= arizona_ldo1_remove,\n', 2),
]:
    s, n = re.subn(pattern, '', s, flags=re.M)
    if n != count:
        raise SystemExit('Unexpected LDO1 source: ' + pattern)
if 'ldo1->ena_gpiod' in s or 'config.ena_gpiod = gpiod_get_optional' not in s:
    raise SystemExit('Check GPIO ownership')
p.write_text(s)
FIX
cp "$here/../audio/chagall_audio.c" sound/soc/
echo 'obj-$(CONFIG_CHAGALL_TEST33J) += chagall_audio.o' >> sound/soc/Makefile
git add -N sound/soc/chagall_audio.c
git diff --check
git diff HEAD > "$stage/test34l.patch"
sed 's/^CONFIG_MFD_ARIZONA_SPI=m$/CONFIG_MFD_ARIZONA_SPI=y/' "$old/kernel.config" > "$work/expected"
cp "$work/expected" "$OUT/.config"
make O="$OUT" olddefconfig
cmp "$work/expected" "$OUT/.config"
make O="$OUT" -j"${JOBS:-6}" zImage
cmp "$work/expected" "$OUT/.config"
grep -Fx '6.12.121-chagalllte-v28+' "$OUT/include/config/kernel.release"
for sym in exynos_pmu_irq_init chagall_audio_init arizona_spi_driver_init; do
    grep -w "$sym" "$OUT/System.map"
done
cp "$OUT/.config" "$stage/kernel.config"
cp "$OUT/arch/arm/boot/zImage" "$old/$dt" "$stage/"
cd "$stage"
python3 - "$old" "$dt" <<'PY'
from pathlib import Path
import struct,sys
old=Path(sys.argv[1])
dt=sys.argv[2]
w=bytearray((old/'zImage-dtb').read_bytes())
if w[4096:]!=(old/'zImage').read_bytes()+(old/dt).read_bytes() or struct.unpack_from('<III',w,36)!=(0x016f2818,0,len(w)):
    sys.exit('Unexpected Test34G wrapper')
w[4096:]=Path('zImage').read_bytes()+Path(dt).read_bytes()
struct.pack_into('<I',w,44,len(w))
Path('zImage-dtb').write_bytes(w)
PY
mkbootimg --header_version 0 --kernel zImage-dtb --base 0x10000000 \
  --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 \
  --second_offset 0x00f00000 --tags_offset 0x00000100 --pagesize 2048 \
  --board '' --cmdline '' --output boot.img
printf SEANDROIDENFORCE >> boot.img
test "$(stat -c %s boot.img)" -le 8388608
cmp -i 2048:0 -n "$(stat -c %s zImage-dtb)" boot.img zImage-dtb
pkg=chagall-linux-test34l-4-BOOT.tar
python3 "$src/chagall/scripts/package-test18.py" "$base/backup/BOOT.img" boot.img "$(sha256sum boot.img | cut -d' ' -f1)" "$pkg"
tar -xOf "$pkg" boot.img | cmp - boot.img
test "$(tar -tf "$pkg")" = boot.img
sha256sum kernel.config "$dt" zImage zImage-dtb boot.img "$pkg" test34l.patch > SHA256SUMS
sha256sum -c SHA256SUMS
echo "$stage/$pkg"
