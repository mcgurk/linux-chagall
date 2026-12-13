# Test23 on Samsung SM-T805

Linux 6.12.121 boots Debian 13 armhf from microSD. Test19 removed
lock debugging. Test20 reduced console output. Test22 moved Cortex-A15
hotplug into initramfs. Test23 polls for the SD partition every 20 ms
(up to 750 sleeps) and waits 100 ms between CPU activations.

## Measurements

Individual systemd-analyze samples in seconds, excluding Samsung firmware.
The kernel column includes initramfs. Reaching graphical.target does
not establish that a desktop is installed.

| Build | Kernel | Userspace | Total |
|---|---:|---:|---:|
| Test18 | 10.314 | 33.292 | 43.606 |
| Test19 | 9.055 | 16.439 | 25.495 |
| Test20 | 3.598 | 12.782 | 16.381 |
| Test22 | 5.853 | 7.184 | 13.037 |
| Test23 | 3.094 | 6.764 | 9.859 |

CPU3 reported its MPIDR at 3.034 s. SSH listened at 9.854 s.
No failed systemd units were reported. With armclk at 800 MHz,
four 64 MiB /dev/zero streams piped through sha256sum took 5.427,
2.724 and 1.422 s on one, two and four pinned cores respectively.
All twelve digests matched. The four-core speedup was 3.82x.

## Boot policy

Keep maxcpus=1. Test17 stalled with maxcpus=4 for unknown reasons.
On the Debian root, retain /etc/chagall-test16 and run as root

    echo 3 > /etc/chagall-early-smp
    sync

Values 1 through 3 request that many additional A15 cores. Zero or
a missing file skips early activation. The optional Test18 timer may
still enable all three later. The A7 cores remain offline. If early
activation hangs, use the known working Test16 recovery and set the
file to 0 on the Debian root before rebooting.

## Build

Follow [Test16](TEST16.md) for Debian setup and build dependencies.
Use a static armhf BusyBox with usleep and qemu-arm-static on the host.
From the kernel checkout export SD_CID, ROOT_UUID, BUSYBOX, OUT and
BOOT_BACKUP. Use absolute paths, a new private OUT outside the checkout
and a full 8 MiB SM-T805 BOOT dump. Then run

    bash chagall/scripts/configure-test23.sh

The helper builds a BOOT-only tar and never flashes it. Installing it
replaces Android boot. Keep a working recovery and backups. Rescue
provides an unauthenticated USB root shell. Use only an isolated host.

The config and init template come from the measured build with the
initramfs path and card identifiers removed. Keep generated files private.
The host reused the Test20 wrapper and Test16 BusyBox tree. This portable
helper assembles wrapper-v11.S and generates an initramfs list instead.
Its output still needs separate hardware validation. Firmware Spectre v2
warnings and the RTC probe issue remain unresolved.
