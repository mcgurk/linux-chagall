# Test24 on SM-T805

Follow [Test23](TEST23.md) for the boot policy, dependencies, backups
and private build variables. Run bash chagall/scripts/build-test24.sh
from the repository root with a fresh absolute OUT. Retain OUT for
[the Wi-Fi modules](TEST27.md). The helper builds a BOOT archive only.
The tested device reused the Test23 kernel and wrapper. This portable
rebuild still requires separate hardware validation.

The tested DTB was generated from the tracked Test23 DTB with

    fdtput -t s FILE.dtb /soc/mmc@12210000 status okay

Run this on a copy. See devicetree/test24.diff for the decompiled change.
MMC0 remains disabled, MMC2 serves microSD and USB stays peripheral.
The BCM4354 enumerated as 02d0:4354 at 50 MHz on four data lines.
