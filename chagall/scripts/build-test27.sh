#!/bin/bash
set -euo pipefail
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
: "${OUT:?absolute Test24 build directory after Test25}"
[[ $OUT == /* && -s $OUT/Module.symvers ]]
release=$(cat "$OUT/include/config/kernel.release")
src=drivers/net/wireless/broadcom/brcm80211
echo "b542aa83c06764d8d4414a80e9aa4a3e0fc501b1e50baba453b343e0d362f87f  $src/brcmfmac/bcmsdh.c" | sha256sum -c -
tmp=$(mktemp -d "$OUT/test27.XXXXXXXX")
cp -a "$src" "$tmp/brcm80211"
mod=$tmp/brcm80211/brcmfmac
patch --batch --fuzz=0 -p7 -d "$mod" < chagall/patches/brcmfmac-sdio-nosg.patch
make O="$OUT" M="$mod" -j"${JOBS:-6}" modules
kit=$tmp/kit
mkdir "$kit"
cp "$OUT/net/wireless/cfg80211.ko" "$OUT/$src/brcmutil/brcmutil.ko" "$mod/brcmfmac.ko" "$mod/wcc/brcmfmac-wcc.ko" "$kit/"
cp chagall/debian/{install-wifi.sh,10-chagall-wlan.network,chagall-wifi.conf} "$kit/"
cd "$kit"
for f in *.ko; do
    arm-linux-gnueabihf-strip --strip-debug "$f"
    [[ $(modinfo -F vermagic "./$f") == "$release "* ]]
done
modinfo -F parm ./brcmfmac.ko | grep '^nosg:'
sha256sum *.ko *.network *.conf install-wifi.sh > SHA256SUMS
echo "Private transfer directory: $kit"
