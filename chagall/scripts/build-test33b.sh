#!/bin/bash
set -euo pipefail
umask 077
trap 'echo "Test33B failed at $LINENO" >&2' ERR
base=/opt/chagall
old=$base/images/linux-test32f
dest=$base/images/linux-test33b
dt=exynos5420-chagall-lte.dtb
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
unset LOCALVERSION
test ! -e "$dest"
cd "$old"
sha256sum -c SHA256SUMS
sha256sum -c - <<'SUM'
3512260f1ea07edc7201235429c77a2c85f8391c60d31bb7637fb5eb5be81730  chagall-linux-test32f-BOOT.tar
b22f8eadfad121824df34eed2570fbd45ff61c90ae18a913f273d7f740b7cde5  test32f-mali.patch
2d9a3e8008cae1e1e38aecc32ed8694c4094943491812b45c29d9e2277f6e5e2  exynos5420-chagall-lte.dtb
e9ccf28e1080075d7e2c780f10cd93bb6bc1d71be762975f038ee4f2b26fed2e  kernel.config
SUM
tar -xOf chagall-linux-test32f-BOOT.tar boot.img | cmp - boot.img
cmp -i 2048:0 -n "$(stat -c %s zImage-dtb)" boot.img zImage-dtb
work=$(mktemp -d "$base/build-test33b.XXXXXXXX")
echo "$work"
src=$work/src
OUT=$work/out
stage=$(mktemp -d "$base/images/.test33b.XXXXXXXX")
mkdir "$OUT" "$stage/display-only"
cp "$old/$dt" "$stage/display-only/"
cp "$old/$dt" "$stage/"
cd "$stage"
# DT-BEGIN
spi=/soc/spi@12d40000
c=$spi/codec@0
ldo=/soc/i2c@12cd0000/pmic@66/regulators/LDO2
test "$(fdtget "$dt" "$ldo" regulator-name)" = VDD_APIO_1V8
test "$(fdtget "$dt" "$ldo" regulator-min-microvolt)" = 1800000
test "$(fdtget "$dt" "$spi" status)" = disabled
test -z "$(fdtget -l "$dt" "$spi")"
handle() {
    local node=$1 h
    if ! h=$(fdtget -t u "$dt" "$node" phandle 2>/dev/null); then
        fdtget "$dt" "$node" gpio-controller >/dev/null
        fdtput -t u "$dt" "$node" phandle "$2"
        h=$2
    fi
    echo "$h"
}
b=$(handle /soc/pinctrl@14010000/gpb1-gpio-bank 33001)
g=$(handle /soc/pinctrl@14000000/gpg0-gpio-bank 33002)
x=$(handle /soc/pinctrl@13400000/gpx2-gpio-bank 33003)
v=$(fdtget -t u "$dt" "$ldo" phandle)
fdtput -t s "$dt" "$spi" status okay
fdtput -t u "$dt" "$spi" cs-gpios "$b" 2 1
fdtput -c "$dt" "$c"
fdtput -t s "$dt" "$c" compatible wlf,wm5102
put() { fdtput -t u "$dt" "$c" "$@"; }
put reg 0
put spi-max-frequency 10000000
put interrupt-parent "$x"
put interrupts 5 4
put reset-gpios "$g" 6 0
put wlf,ldoena-gpios "$g" 1 0
put '#sound-dai-cells' 1
for supply in AVDD LDOVDD DBVDD1 DBVDD2 DBVDD3 CPVDD SPKVDDL SPKVDDR; do
    put "$supply-supply" "$v"
done
fdtput -c "$dt" "$c/controller-data"
fdtput -t u "$dt" "$c/controller-data" samsung,spi-feedback-delay 2
fdtput -t s "$dt" /soc/i2s@3830000 status okay
test "$(fdtget "$dt" "$c" compatible)" = wlf,wm5102
# DT-END
test "$(fdtget "$dt" /soc/gpu@11800000 status)" = okay
dtc -q -I dtb -O dts -s "$old/$dt" > "$work/old.dts"
dtc -q -I dtb -O dts -s "$dt" > "$work/new.dts"
diff -u "$work/old.dts" "$work/new.dts" > audio.diff || test $? = 1
cat audio.diff
git clone -q --local --no-checkout "$base/src/linux-mainline" "$src"
cd "$src"
git checkout -q --detach 3dac092e98030c301a37b576ab6227f10a8995a0
git apply "$old/test32f-mali.patch"
python3 - <<'PY'
from pathlib import Path
p=Path('drivers/gpu/drm/tiny/simpledrm.c')
s=p.read_text()
a=Path('drivers/video/fbdev/simplefb.c').read_text()
a=a[a.index('static void chagall_enable_display'):].split('\n}',1)[0]+'\n}\n'
a=a[:a.index('struct fb_info *info')] + """struct simpledrm_device *sdev)
{
        struct resource r;
        void __iomem *trigcon;
        u32 old, val;

        if (!of_machine_is_compatible("samsung,chagall-lte") ||
            !pdev->dev.of_node)
                return;
        if (of_address_to_resource(pdev->dev.of_node, 0, &r) ||
            r.start != 0x67000000 || resource_size(&r) != 0xfa0000 ||
            sdev->mode.hdisplay != 2560 || sdev->mode.vdisplay != 1600 ||
            sdev->format->format != DRM_FORMAT_XRGB8888 ||
            sdev->pitch != 10240) {
""" + a[a.index('                dev_warn('):]
a=a.replace('CHAGALL_TEST12','CHAGALL_TEST33B')
mark='static int simpledrm_probe('
assert s.count(mark)==1 and s.count('ret = drm_dev_register(dev, 0);')==1
s=s.replace(mark,'#include <drm/drm_fourcc.h>\n#include <linux/of_address.h>\n#include <linux/io.h>\n\n'+a+'\n'+mark)
p.write_text(s.replace('ret = drm_dev_register(dev, 0);','chagall_enable_display(pdev, sdev);\n\tret = drm_dev_register(dev, 0);'))
p=Path('sound/soc/codecs/Kconfig')
s=p.read_text()
k='config SND_SOC_WM5102\n\ttristate\n'
assert s.count(k)==1
p.write_text(s.replace(k,k+'\tdefault y if ARCH_EXYNOS && MFD_WM5102=y && MFD_ARIZONA=y\n'))
PY
git diff --check
git diff > "$stage/test33b.patch"
cp "$old/kernel.config" "$OUT/.config"
opts=(DRM_SIMPLEDRM DRM_FBDEV_EMULATION FRAMEBUFFER_CONSOLE MFD_ARIZONA_SPI MFD_WM5102 GPIO_ARIZONA REGULATOR_ARIZONA_LDO1 REGULATOR_ARIZONA_MICSUPP)
scripts/config --file "$OUT/.config" -d FB_SIMPLE
for k in "${opts[@]}"; do scripts/config --file "$OUT/.config" -e "$k"; done
make O="$OUT" olddefconfig
scripts/diffconfig "$old/kernel.config" "$OUT/.config" | tee "$stage/config.diff"
for k in "${opts[@]}" SND_SOC_ARIZONA SND_SOC_WM5102 DRM_PANFROST SND_SAMSUNG_I2S SPI_S3C64XX; do
    grep -qx "CONFIG_$k=y" "$OUT/.config" || { echo "Missing $k"; exit 1; }
done
make O="$OUT" -j"${JOBS:-6}" zImage
release=$(cat "$OUT/include/config/kernel.release")
test "$release" = '6.12.121-chagalllte-v28+'
cp "$OUT/.config" "$stage/kernel.config"
cp "$OUT/arch/arm/boot/zImage" "$stage/"
for variant in display-only combined; do
cd "$stage"
if [[ $variant == display-only ]]; then cd display-only; cp ../zImage .; fi
python3 - "$old" "$dt" <<'PY'
from pathlib import Path
import struct,sys
old=Path(sys.argv[1])
dt=sys.argv[2]
w=bytearray((old/'zImage-dtb').read_bytes())
if w[4096:]!=(old/'zImage').read_bytes()+(old/dt).read_bytes() or struct.unpack_from('<III',w,36)!=(0x016f2818,0,len(w)):
    sys.exit('Unexpected Test32F wrapper')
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
pkg=chagall-linux-test33b-$variant-BOOT.tar
python3 "$src/chagall/scripts/package-test18.py" "$base/backup/BOOT.img" boot.img "$(sha256sum boot.img | cut -d' ' -f1)" "$pkg"
tar -xOf "$pkg" boot.img | cmp - boot.img
done
cd "$stage"
sha256sum kernel.config "$dt" zImage zImage-dtb boot.img *.tar test33b.patch audio.diff config.diff display-only/* > SHA256SUMS
sha256sum -c SHA256SUMS
mv -T "$stage" "$dest"
echo "$release $dest"
grep BOOT.tar "$dest/SHA256SUMS"
