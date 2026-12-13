#!/bin/bash
# First installation on a matching kernel, from a trusted private kit.
set -euo pipefail
cd "$(dirname "$0")"
test "$EUID" = 0
sha256sum -c SHA256SUMS
r=$(uname -r)
dest=/lib/modules/$r/extra
wpa=/etc/wpa_supplicant/wpa_supplicant-wlan0.conf
test -s "$wpa"
test ! -d /sys/module/brcmfmac
test -s /lib/firmware/brcm/brcmfmac4354-sdio.bin
test -s /lib/firmware/brcm/brcmfmac4354-sdio.txt
test ! -e /etc/modprobe.d/chagall-wifi-test.conf
test ! -e /etc/modprobe.d/chagall-wifi.conf
test ! -e /etc/systemd/network/10-chagall-wlan.network
mods=(cfg80211 brcmutil brcmfmac-wcc brcmfmac)
for m in "${mods[@]}"; do
    [[ $(modinfo -F vermagic "./$m.ko") == "$r "* ]]
    test ! -e "$dest/$m.ko"
    if modinfo -n "$m" >/dev/null 2>&1; then echo "Already installed: $m"; exit 1; fi
done
modinfo -F parm ./brcmfmac.ko | grep '^nosg:'
chmod 600 "$wpa"
install -D -m644 chagall-wifi.conf /etc/modprobe.d/chagall-wifi.conf
install -D -m644 10-chagall-wlan.network /etc/systemd/network/10-chagall-wlan.network
install -d "$dest"
for m in "${mods[@]}"; do install -m644 "$m.ko" "$dest/"; done
depmod -a "$r"
modprobe --resolve-alias sdio:c00v02D0d4354 | grep -x brcmfmac
systemctl enable wpa_supplicant@wlan0.service
sync
