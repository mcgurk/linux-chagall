# Test16 on the SM-T805

Debian 13.8 armhf booted from microSD with systemd 257 as PID 1.
SSH, sudo and USB Ethernet worked. One boot took 44.429 seconds
with maxcpus=1 and no failed units. Five concurrent touches were observed.
At 50 MHz the SDHC card averaged 21.77 MiB/s over three 256 MiB reads.
The firmware Spectre v2 warning and RTC probe issue remain unresolved.

## Build notes

This is a development snapshot. The generalized build scripts have
not yet been verified on hardware. The original test used a local BusyBox
tree, a prebuilt wrapper and a card-specific init. Test16 boots only
the specified SD card and filesystem. Keep identifiers outside Git.

On Debian 13 amd64 install mmdebstrap, qemu-user-binfmt, qemu-user,
e2fsprogs, the arm-linux-gnueabihf toolchain and kernel build dependencies.
Run as root with ARM binfmt enabled and a private output directory.

    OUTPUT_DIR=/var/tmp/chagall-root chagall/debian/build-rootfs.sh

The 768 MiB image is a minimal base. Do not overwrite an installed system.
Prepare partition 1 separately and use resize2fs after imaging. The root
is expected at /dev/mmcblk2p1. In a working chroot install openssh-server
and sudo, configure a user and authentication, copy 10-usb0.network into
/etc/systemd/network/, enable systemd-networkd, ssh and getty@tty1.service,
and create /etc/chagall-test16. Record the filesystem UUID with blkid and
read the card CID from /sys/block/mmcblk2/device/cid on the tablet.

Supply SD_CID, ROOT_UUID, BUSYBOX (static armhf binary with switch_root,
mount, hexdump, telnetd and the other init applets) and OUT (new absolute
directory outside the source tree). Run chagall/scripts/configure-test16.sh
from the repository root. It builds zImage-dtb. For optional recovery packaging install mkbootimg and set
RECOVERY_BACKUP to the absolute path of your full recovery backup.
This also produces test16.tar. Installation is separate. Never flash zImage-dtb directly as recovery.

The rescue path starts an unauthenticated root Telnet shell on the USB
link. Only use an isolated development host. Rescue has not been tested
and cannot recover from failures after switch_root.
