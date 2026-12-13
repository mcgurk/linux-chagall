#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${OUT:?absolute matching Test28 kernel build directory}"
[[ $OUT == /* && -s $OUT/Module.symvers ]]
release=$(cat "$OUT/include/config/kernel.release")
[[ $release == 6.12.121-chagalllte-v28* ]]
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
work=$(mktemp -d "$OUT/test29g4.XXXXXXXX")
cp chagall/otg/{Makefile,chagall_otg.c} "$work/"
make O="$OUT" M="$work" -j"${JOBS:-4}" modules
kit=$work/kit
mkdir "$kit"
cp "$work/chagall_otg.ko" "$kit/chagall_otg-test29g4.ko"
cp chagall/debian/test29g4.sh "$kit/"
cd "$kit"
[[ $(modinfo -F vermagic ./chagall_otg-test29g4.ko) == "$release "* ]]
[[ $(modinfo -F version ./chagall_otg-test29g4.ko) == 29.4 ]]
sha256sum *.ko test29g4.sh > SHA256SUMS
echo "Transfer directory: $kit"
