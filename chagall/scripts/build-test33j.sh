#!/bin/bash
# SM-T805: keep the Test33B combined DTB, isolate Arizona SPI registration.
set -euo pipefail
umask 077
trap 'echo "Test33J stopped at line $LINENO" >&2' ERR
base=/opt/chagall
old=$base/images/linux-test33b
dest=$base/images/linux-test33j
dt=exynos5420-chagall-lte.dtb
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
unset LOCALVERSION KBUILD_MODPOST_WARN KBUILD_OUTPUT
test ! -e "$dest"
cd "$old"
sha256sum -c SHA256SUMS
sha256sum -c - <<'SUM'
8195dc9e7c9bf17f6fa60bf549c4577e5ec706fef8064033c7c719b698db96fb  chagall-linux-test33b-combined-BOOT.tar
0c6720e78673905400ed05e96d51215997a6def5aadbbb4a205745fc83bbc227  display-only/chagall-linux-test33b-display-only-BOOT.tar
SUM
tar -xOf chagall-linux-test33b-combined-BOOT.tar boot.img | cmp - boot.img
cmp -i 2048:0 -n "$(stat -c %s zImage-dtb)" boot.img zImage-dtb
cmp zImage display-only/zImage
test "$(fdtget "$dt" /soc/spi@12d40000/codec@0 compatible)" = wlf,wm5102
for n in spi@12d40000 i2s@3830000 gpu@11800000; do
    test "$(fdtget "$dt" /soc/$n status)" = okay
done
work=$(mktemp -d "$base/build-test33j.XXXXXXXX")
echo "Work tree: $work"
src=$work/src
OUT=$work/out
stage=$(mktemp -d "$base/images/.test33j.XXXXXXXX")
mkdir "$OUT"
git clone -q --local --no-checkout "$base/src/linux-mainline" "$src"
cd "$src"
git checkout -q --detach 3dac092e98030c301a37b576ab6227f10a8995a0
git apply "$old/test33b.patch"
python3 - <<'PY'
from pathlib import Path
p=Path("drivers/mfd/Kconfig")
s=p.read_text()
key="config MFD_ARIZONA\n"
if s.count(key)!=1: raise SystemExit("Unexpected Arizona Kconfig")
p.write_text(s.replace(key, """# Test33J: keep the core and its SPI regmap backend built in.
config CHAGALL_TEST33J
    def_bool y
    depends on ARCH_EXYNOS && SPI_MASTER=y && SPI=y
    select MFD_ARIZONA
    select REGMAP_SPI

""".replace("    ", "\t")+key))
PY
git diff --check
git diff > "$stage/test33j.patch"
cp "$old/kernel.config" "$OUT/.config"
scripts/config --file "$OUT/.config" -m MFD_ARIZONA_SPI
make O="$OUT" olddefconfig
scripts/diffconfig "$old/kernel.config" "$OUT/.config" | tee "$stage/config.diff"
for k in CHAGALL_TEST33J MODULES MFD_ARIZONA REGMAP_SPI MFD_WM5102 GPIO_ARIZONA REGULATOR_ARIZONA_LDO1 REGULATOR_ARIZONA_MICSUPP SND_SOC_ARIZONA SND_SOC_WM5102 SND_SAMSUNG_I2S SPI_S3C64XX DRM_SIMPLEDRM DRM_PANFROST; do
    grep -Fxq "CONFIG_$k=y" "$OUT/.config" || { echo "Missing $k"; exit 1; }
done
grep -Fxq CONFIG_MFD_ARIZONA_SPI=m "$OUT/.config"
if grep -Ev '^(\+CHAGALL_TEST33J y| MFD_ARIZONA_SPI y -> m)$' "$stage/config.diff"; then
    echo 'Unexpected config changes'; exit 1
fi
make O="$OUT" -j"${JOBS:-6}" zImage modules
release=$(cat "$OUT/include/config/kernel.release")
test "$release" = '6.12.121-chagalllte-v28+'
ko=drivers/mfd/arizona-spi.ko
grep -Eq "^drivers/mfd/arizona-spi[.]k?o$" "$OUT/modules.order"
if grep -Fxq "$ko" "$OUT/modules.builtin"; then exit 1; fi
cp "$OUT/$ko" "$stage/"
cp "$OUT/.config" "$stage/kernel.config"
cp "$OUT/arch/arm/boot/zImage" "$old/$dt" "$stage/"
cd "$stage"
cmp "$old/$dt" "$dt"
arm-linux-gnueabihf-readelf -p .modinfo arizona-spi.ko | tee module.info
grep -Fq "vermagic=$release " module.info
grep -Eq 'depends=[[:space:]]*$' module.info
grep -Fq 'spi:wm5102' module.info
python3 - "$old" "$dt" <<'PY'
from pathlib import Path
import struct,sys
old=Path(sys.argv[1])
dt=sys.argv[2]
w=bytearray((old/'zImage-dtb').read_bytes())
if w[4096:]!=(old/'zImage').read_bytes()+(old/dt).read_bytes() or struct.unpack_from('<III',w,36)!=(0x016f2818,0,len(w)):
    sys.exit('Unexpected Test33B wrapper')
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
pkg=chagall-linux-test33j-manual-BOOT.tar
python3 "$src/chagall/scripts/package-test18.py" "$base/backup/BOOT.img" boot.img "$(sha256sum boot.img | cut -d' ' -f1)" "$pkg"
tar -xOf "$pkg" boot.img | cmp - boot.img
sha256sum kernel.config "$dt" zImage zImage-dtb boot.img "$pkg" test33j.patch config.diff arizona-spi.ko module.info > SHA256SUMS
sha256sum -c SHA256SUMS
mv -T "$stage" "$dest"
cd "$dest"
echo "$release $dest"
echo "Keep arizona-spi.ko outside /lib/modules. No automatic installation."
cat SHA256SUMS
