#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${SD_CID:?32 lowercase hex digits}" "${ROOT_UUID:?ext4 UUID}" "${BUSYBOX:?static armhf BusyBox}" "${OUT:?absolute new build directory}"
uuid=${ROOT_UUID//-/}
[[ $SD_CID =~ ^[0-9a-f]{32}$ && $uuid =~ ^[0-9a-f]{32}$ ]]
[[ $OUT == /* && ! -e $OUT && $OUT != *[[:space:]]* && -f $BUSYBOX ]]
src=$PWD
: "${BOOT_BACKUP:?absolute path to full SM-T805 BOOT dump}"
[[ $BOOT_BACKUP == /* && -f $BOOT_BACKUP ]]
[[ $(stat -c %s "$BOOT_BACKUP") == 8388608 ]]
mkdir -p "$OUT"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
cp chagall/configs/test23.config "$OUT/.config"
cp "$BUSYBOX" "$OUT/busybox"
sed -e "s/@SD_CID@/$SD_CID/g" -e "s/@ROOT_UUID@/$uuid/g" chagall/initramfs/test23.in > "$OUT/init"
qemu-arm-static "$OUT/busybox" sh -n "$OUT/init"
qemu-arm-static "$OUT/busybox" --list > "$OUT/applets"
for app in sh head sleep usleep cat mount umount chroot switch_root hexdump mkdir hostname ip telnetd uname; do
    grep -qx "$app" "$OUT/applets" || { echo "Missing BusyBox applet $app"; exit 1; }
done
cp chagall/initramfs/touch-auto "$OUT/"
arm-linux-gnueabihf-gcc -static -O2 chagall/tools/touch-test-v1.c -o "$OUT/touch-test"
{
for d in bin sbin dev proc sys run root etc tmp; do echo "dir /$d 0755 0 0"; done
echo "nod /dev/console 0600 0 0 c 5 1"
echo "nod /dev/null 0666 0 0 c 1 3"
echo "slink /bin/sh busybox 0777 0 0"
echo "file /init $OUT/init 0755 0 0"
for f in busybox touch-auto touch-test; do echo "file /bin/$f $OUT/$f 0755 0 0"; done
} > "$OUT/init.list"
scripts/config --file "$OUT/.config" --set-str INITRAMFS_SOURCE "$OUT/init.list"
dtb=$src/chagall/devicetree/exynos5420-chagall-lte-test24.dtb
variant=test24
if [[ ${1:-} == test30e || ${1:-} == test32f ]]; then
    variant=test30e
    dtb=$OUT/test30e.dtb
    bash chagall/scripts/test30e-dtb.sh "$dtb"
    if [[ $1 == test32f ]]; then
        variant=test32f
        git apply --reverse --check chagall/patches/test32f-mali.patch || {
            echo "Apply chagall/patches/test32f-mali.patch first (see TEST32F.md)" >&2
            exit 1
        }
        mv "$dtb" "$OUT/test32f.dtb"
        dtb=$OUT/test32f.dtb
        gpu=/soc/gpu@11800000
        [[ $(fdtget "$dtb" "$gpu" status) == disabled ]]
        fdtput -t s "$dtb" "$gpu" status okay
        [[ $(fdtget "$dtb" "$gpu" status) == okay ]]
        scripts/config --file "$OUT/.config" -e DRM_PANFROST
    fi
    scripts/config --file "$OUT/.config" --set-str LOCALVERSION -chagalllte-v28 \
        -d USB_DWC3_GADGET -d USB_DWC3_HOST -e USB_DWC3_DUAL_ROLE
fi
make O="$OUT" olddefconfig
if [[ $variant == test32f ]]; then
    grep -qx CONFIG_DRM_PANFROST=y "$OUT/.config"
fi
if [[ $variant == test30e || $variant == test32f ]]; then
    for opt in USB_DWC3_DUAL_ROLE USB_ROLE_SWITCH USB_DWC3_EXYNOS USB_XHCI_PLATFORM USB_ETH USB_ETH_RNDIS USB_HID DEBUG_FS EXYNOS_ADC BATTERY_MAX17042; do
        grep -qx "CONFIG_$opt=y" "$OUT/.config"
    done
fi
make O="$OUT" -j"${JOBS:-4}" zImage
cd "$OUT"
# Use the wrapper source in this checkout, with our kernel and DTB as payload.
cat arch/arm/boot/zImage "$dtb" > payload
sed '/^[[:space:]]*\.incbin /c\    .incbin "payload"' "$OLDPWD/chagall/bootwrapper/wrapper-v11.S" > wrapper.S
grep -q 'incbin "payload"' wrapper.S
arm-linux-gnueabihf-as -march=armv7-a -o wrapper.o wrapper.S
arm-linux-gnueabihf-ld -Ttext=0x20008000 -e _start -o wrapper.elf wrapper.o
arm-linux-gnueabihf-objcopy -O binary -j .text wrapper.elf zImage-dtb
python3 - <<'END'
from pathlib import Path
import struct
p=Path('zImage-dtb')
b=p.read_bytes()
k=Path('payload').read_bytes()
n=4096+len(k)
if struct.unpack_from('<III',b,36)!=(0x016f2818,0,n) or b[4096:n]!=k or any(b[n:]):
    raise SystemExit('Invalid wrapper')
p.write_bytes(b[:n])
END

mkbootimg --header_version 0 --kernel zImage-dtb --base 0x10000000 \
    --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 \
    --second_offset 0x00f00000 --tags_offset 0x00000100 --pagesize 2048 \
    --board '' --cmdline '' --output boot.img
printf SEANDROIDENFORCE >> boot.img
dd if=boot.img bs=2048 skip=1 status=none | cmp -n "$(stat -c %s zImage-dtb)" - zImage-dtb
pkg=chagall-linux-${variant}-BOOT.tar
python3 "$src/chagall/scripts/package-test18.py" "$BOOT_BACKUP" boot.img \
    "$(sha256sum boot.img | cut -d' ' -f1)" "$pkg"
tar -xOf "$pkg" boot.img | cmp - boot.img
sha256sum .config init zImage-dtb boot.img "$pkg" > SHA256SUMS
sha256sum -c SHA256SUMS
