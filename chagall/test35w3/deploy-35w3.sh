#!/bin/bash
# SPDX-License-Identifier: GPL-2.0
# Stages the next boot. Never stops a running driver.
set -Eeuo pipefail
umask 077
kernel=6.12.121-chagalllte-v28+
old=chagall-otg-g4.service
new=chagall-otg-w3.service
lib=/usr/local/lib/chagall
etc=/etc/systemd/system
ko=chagall_otg-test35w3.ko
me=$(realpath "$0")
unit(){
cat <<'UNIT'
[Unit]
Description=SM-T805 Test35W3 supervised OTG and charger input control
ConditionKernelVersion=6.12.121-chagalllte-v28+
After=systemd-modules-load.service
Before=multi-user.target

[Service]
Type=oneshot
RemainAfterExit=yes
WorkingDirectory=/usr/local/lib/chagall
ExecStart=/bin/bash /usr/local/lib/chagall/deploy-35w3.sh boot
TimeoutStartSec=50
Restart=no

[Install]
WantedBy=multi-user.target
UNIT
}
archive(){
 local src='' d
 for d in /opt/chagall/build-test35w3.*; do
   [[ -f $d/chagall_otg.ko && -f $d/power35w3 && -f $d/SHA256SUMS ]] || continue
   [[ $(modinfo -F version "$d/chagall_otg.ko") == 35.23.3 ]] || continue
   if [[ -n ${W3_SHA:-} ]]; then
     [[ $(sha256sum "$d/chagall_otg.ko" | cut -d' ' -f1) == "$W3_SHA" ]] || continue
   fi
   (cd "$d"; sha256sum --quiet -c SHA256SUMS) || continue
   if [[ -n $src ]] && ! cmp -s "$src/chagall_otg.ko" "$d/chagall_otg.ko"; then
     echo 'Multiple W3 builds. Set W3_SHA to the tablet module SHA256.' >&2
     return 1
   fi
   src=$d
 done
 [[ -n $src ]] || { echo 'No verified Test35W3 build found' >&2; return 1; }
 echo "W3 source: $src"
 local dst=/opt/chagall/images/test35w3-verified
 local tmp sha out hash
 cd "$src"
 sha256sum --quiet -c SHA256SUMS
 echo '6bf5e4b51003eda8d1b3fef81be6e14ea5dea10fb8df8be92a599c429b524a33  chagall-35w3.sh' | sha256sum -c -
 grep -Fq 'MODULE_VERSION("35.23.3")' chagall_otg.c
 sha=$(sha256sum chagall_otg.ko | cut -d' ' -f1)
 grep -Fq "$sha  " power35w3
 if [[ ! -e $dst ]]; then
   tmp=$(mktemp -d "$dst.XXXXXXXX")
   cp -p *.h *.c boot_test.inc Makefile source.diff chagall_otg.ko power35w3 chagall-35w3.sh SHA256SUMS "$tmp/"
   (cd "$tmp"; sha256sum --quiet -c SHA256SUMS)
   mv -T "$tmp" "$dst"
 fi
 cd "$dst"
 cmp "$src/SHA256SUMS" SHA256SUMS
 sha256sum --quiet -c SHA256SUMS
 echo "Archive verified: $dst"
: "${EXPORT_USER:?set EXPORT_USER}" "${BUILD_HOST:?set BUILD_HOST}"
 out=$(mktemp -d /home/"$EXPORT_USER"/deploy35w3.XXXXXXXX)
 install -m600 "$me" "$out/deploy-35w3.sh"
 # No binaries or generated mod.c in the source export.
 files=( *.h boot_test.inc Makefile chagall_otg.c *test.c cases.c replay.c )
 tar -czf "$out/test35w3-src.tar.gz" "${files[@]}"
 hash=$(sha256sum "$out/deploy-35w3.sh" | cut -d' ' -f1)
 chown "$EXPORT_USER" "$out"/* "$out"
 echo "Source export: $out/test35w3-src.tar.gz"
 echo 'Tablet / root / Bash:'
 echo "cd /root && scp $EXPORT_USER@$BUILD_HOST:$out/deploy-35w3.sh . && echo '$hash  deploy-35w3.sh' | sha256sum -c - && bash /root/deploy-35w3.sh install $sha"
}
boot(){
 cd "$lib"
 [[ $(uname -r) == "$kernel" && ! -d /sys/module/chagall_otg ]]
 sha256sum -c "$ko.sha256"
 for ((i=0;i<60;i++)); do
    if grep -Fxq i2c-ifpmic /sys/bus/i2c/devices/i2c-11/name 2>/dev/null &&
       [[ -r /sys/class/power_supply/max170xx_battery/present ]]; then break; fi
    sleep .5
 done
 [[ $i -lt 60 && ! -d /sys/module/chagall_otg ]]
 /usr/sbin/insmod "./$ko" ac_ceiling_ma=1200 ceiling_ma=900
 sleep 3
 [[ $(cat /sys/module/chagall_otg/version) == 35.23.3 ]]
 cat /sys/module/chagall_otg/parameters/status
}
switch_next(){
 local from=$1 to=$2
 if systemctl is-enabled --quiet "$to" && ! systemctl is-enabled --quiet "$from"; then
    echo "$to already enabled"; return
 fi
 systemctl is-enabled --quiet "$from"
 if systemctl is-enabled --quiet "$to"; then echo 'Both enabled, inspect units'; return 1; fi
 if ! systemctl enable "$to" || ! systemctl disable "$from" ||
    ! systemctl is-enabled --quiet "$to" || systemctl is-enabled --quiet "$from"; then
    systemctl disable "$to" || true
    systemctl enable "$from"
    return 1
 fi
 echo "NEXT BOOT: $to (current session unchanged)"
}
stage(){
 local sha=$1
 [[ $sha =~ ^[0-9a-f]{64}$ && $(uname -r) == "$kernel" ]]
 cd /root
 echo "$sha  $ko" | sha256sum -c -
 [[ $(modinfo -F name "./$ko") == chagall_otg && $(modinfo -F version "./$ko") == 35.23.3 ]]
 [[ $(modinfo -F vermagic "./$ko") == "$kernel "* ]]
 [[ -f $etc/$old && -f $lib/chagall_otg-test29g4.ko ]]
 if [[ -e $etc/$new ]]; then unit | cmp - "$etc/$new"; fi
 if [[ -e $lib/$ko ]]; then cmp "$ko" "$lib/$ko"; fi
 install -m644 "$ko" "$lib/$ko"
 install -m755 "$me" "$lib/deploy-35w3.sh"
 echo "$sha  $ko" >"$lib/$ko.sha256"
 (cd "$lib"; sha256sum -c "$ko.sha256")
 unit >"$etc/$new"
 chmod 644 "$etc/$new"
 systemd-analyze verify "$etc/$new"
 systemctl daemon-reload
 switch_next "$old" "$new"
}
case ${1:-} in
 unit) unit;;
 archive) archive;;
 boot) boot;;
 install) stage "${2:?missing module digest}";;
 rollback) [[ -f $lib/chagall_otg-test29g4.ko ]]; switch_next "$new" "$old";;
 status)
   systemctl is-enabled "$new" "$old" || :
   systemctl is-active "$new" "$old" || :
   cat /sys/module/chagall_otg/{version,parameters/status}
   grep -E '^(B7|input_limit_ma|profile|regulation_state|regulation_reason|uncertain|read_errors|limit_verified|battery_current_ua|battery_temp_decic)=' /sys/module/chagall_otg/parameters/charger || :
   ;;
 *) echo 'archive | install HASH | status | rollback'; exit 2;;
esac
