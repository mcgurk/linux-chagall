#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${SD_CID:?32 lowercase hex digits}" "${ROOT_UUID:?ext4 UUID}" "${BUSYBOX:?static armhf BusyBox}" "${OUT:?absolute new build directory}"
uuid=${ROOT_UUID//-/}
[[ $SD_CID =~ ^[0-9a-f]{32}$ && $uuid =~ ^[0-9a-f]{32}$ ]]
[[ $OUT == /* && ! -e $OUT && $OUT != *[[:space:]]* && -f $BUSYBOX ]]
mkdir -p "$OUT"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
cp chagall/configs/kernel.config "$OUT/.config"
cp "$BUSYBOX" "$OUT/busybox"
sed -e "s/@SD_CID@/$SD_CID/g" -e "s/@ROOT_UUID@/$uuid/g" chagall/initramfs/init.in > "$OUT/init"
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
make O="$OUT" olddefconfig
make O="$OUT" -j"${JOBS:-4}" zImage
cd "$OUT"
# Use the wrapper source in this checkout, with our kernel and DTB as payload.
cat arch/arm/boot/zImage "$OLDPWD/chagall/devicetree/exynos5420-chagall-lte.dtb" > payload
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
if [[ -n ${RECOVERY_BACKUP:-} ]]; then
    [[ -s "$RECOVERY_BACKUP" ]]
    mkbootimg --header_version 0 --kernel zImage-dtb --base 0x10000000 \
      --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 \
      --second_offset 0x00f00000 --tags_offset 0x00000100 --pagesize 2048 \
      --board '' --cmdline '' --output recovery.img
    printf SEANDROIDENFORCE >> recovery.img
    python3 - "$RECOVERY_BACKUP" <<'VERIFY'
import sys,struct,tarfile
from pathlib import Path
b=Path('recovery.img').read_bytes()
k=Path('zImage-dtb').read_bytes()
if (len(b)>Path(sys.argv[1]).stat().st_size or b[:8]!=b'ANDROID!' or
    b[2048:2048+len(k)]!=k or struct.unpack_from('<3I',b,8)!=(len(k),0x10008000,0)
    or struct.unpack_from('<2I',b,32)!=(0x10000100,2048)):
    raise SystemExit('Invalid recovery')
with tarfile.open('test16.tar','w',format=tarfile.USTAR_FORMAT) as f:
    f.add('recovery.img')
VERIFY
    sha256sum zImage-dtb recovery.img test16.tar
fi
