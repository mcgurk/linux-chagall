#!/bin/bash
set -euo pipefail
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
: "${OUT:?absolute Test24 kernel build directory}"
[[ $OUT == /* && -s $OUT/.config && -s $OUT/arch/arm/boot/zImage ]]
release=$(cat "$OUT/include/config/kernel.release")
make O="$OUT" -j"${JOBS:-6}" modules
test "$release" = "$(cat "$OUT/include/config/kernel.release")"
test -s "$OUT/Module.symvers"
