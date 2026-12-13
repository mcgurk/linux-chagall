#!/bin/bash
set -euo pipefail
src=$(dirname "$0")/../devicetree/exynos5420-chagall-lte-test24.dtb
dt=${1:?new output DTB}
[[ ! -e $dt && ! -L $dt ]]
# Pin the input tree because the unused phandle below is specific to it.
echo "ae7ab1ecf1fc8992a6fe88130469c1912be58406f724088ffedb7c4f8b5d6462  $src" | sha256sum -c -
usb=/soc/usb@12000000/usb@0
adc=/soc/adc@12d10000
ldo=/soc/i2c@12cd0000/pmic@66/regulators/LDO4
fg=/i2c-fuelgauge/battery@36
cp "$src" "$dt"
fdtput -t s "$dt" "$usb" dr_mode otg
fdtput "$dt" "$usb" usb-role-switch
fdtput -t s "$dt" "$usb" role-switch-default-mode peripheral
[[ $(fdtget "$dt" "$ldo" regulator-name) == VDD_ADC_1V8 ]]
fdtput -t x "$dt" "$ldo" phandle 76
fdtput -t x "$dt" "$adc" vdd-supply 76
fdtput -t s "$dt" "$adc" status okay
fdtput -c "$dt" "$fg"
fdtput -t s "$dt" "$fg" compatible maxim,max17050
fdtput -t x "$dt" "$fg" reg 36
fdtput -t u "$dt" "$fg" maxim,rsns-microohm 10000
[[ $(fdtget "$dt" "$usb" dr_mode) == otg ]]
fdtget "$dt" "$usb" usb-role-switch
[[ $(fdtget "$dt" "$adc" status) == okay ]]
[[ $(fdtget -t u "$dt" "$fg" maxim,rsns-microohm) == 10000 ]]
