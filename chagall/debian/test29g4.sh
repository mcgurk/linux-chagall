#!/bin/bash
set -eu
ko=$(dirname "$0")/chagall_otg-test29g4.ko
dir=/sys/module/chagall_otg
unit=chagall-otg-g4.service
file=/etc/systemd/system/$unit
target=/usr/local/lib/chagall/chagall_otg-test29g4.ko
check(){
 [[ $(uname -r) == 6.12.121-chagalllte-v28* ]]
 [[ $(modinfo -F version "$ko") == 29.4 ]]
 [[ $(modinfo -F name "$ko") == chagall_otg ]]
 [[ $(modinfo -F vermagic "$ko") == "$(uname -r) "* ]]
 [[ ! -e $dir && ! -e /sys/module/chagall_supply && ! -e /sys/module/chagall_irq && ! -e /sys/module/chagall_muic ]] || { echo "Remove conflicting modules first"; exit 1; }
 sha256sum "$ko"
}
case ${1:-} in
start)
 check
 insmod "$ko"
 sleep 2
 cat "$dir/parameters/status"
 ;;
watch)
 while [[ -r $dir/parameters/status ]]; do
  printf '%s ' "$(date +%T)"
  cat "$dir/parameters/status"
  sleep 1
 done ;;
stop)
 [[ $(cat "$dir/version") == 29.4 ]]
 if systemctl is-active --quiet "$unit"; then systemctl stop "$unit"; else rmmod chagall_otg; fi
 sleep 1
 dmesg | grep TEST29G4 | tail -15
 cat /sys/kernel/debug/usb/12000000.usb/mode
 ls /sys/class/udc/
 ;;
enable)
 check
 if [[ -f $file && -f $target ]] && cmp -s "$ko" "$target"; then
  systemctl enable --now "$unit"
  exit 0
 fi
 [[ ! -e $file && ! -e $target ]] || { echo "Existing installation differs"; exit 1; }
 install -D -m 0644 "$ko" "$target"
 cat > "$file" <<UNIT
[Unit]
Description=Chagall Test29G4 OTG
After=systemd-modules-load.service
ConditionKernelVersion=$(uname -r)
StartLimitIntervalSec=60
StartLimitBurst=5

[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=$(command -v insmod) $target
ExecStop=$(command -v rmmod) chagall_otg
Restart=on-failure
RestartSec=3

[Install]
WantedBy=multi-user.target
UNIT
 systemctl daemon-reload
 systemctl enable --now "$unit"
 ;;
disable)
 systemctl disable --now "$unit"
 ;;
*) echo "Usage: bash test29g4.sh start|watch|stop|enable|disable"; exit 2 ;;
esac
