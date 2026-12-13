# v0.3.0 • Automatic Debian boot on SM-T805

Test18 reused the working [Test16](TEST16.md) recovery image byte for byte
as boot.img in BOOT. The kernel still identifies as v16+. Normal startup
and systemctl reboot both reached Debian on microSD without a key combination.
RECOVERY retained Test16. Installing this package replaces Android boot.
Keep a full BOOT backup and a tested recovery route. The rescue shell
grants unauthenticated root access over USB. Use an isolated host.

## Packaging

Run from the kernel tree with a full 8 MiB BOOT dump and your own tested
Test16 image. Supply the digest saved during that successful test.

    python3 chagall/scripts/package-test18.py BOOT.img recovery.img "$SHA256" test18-BOOT.tar
    tar -tvf test18-BOOT.tar

The archive contains only boot.img. The helper does not flash the device.
The original tested image was 7,231,504 bytes. The published scripts
generalize the local procedure and need independent hardware validation.

## Cortex-A15 activation

Test17 with maxcpus=4 stalled at the Samsung logo without USB enumeration.
The failure point remains unknown. Keep maxcpus=1 and CCI disabled.
On the tablet, as root from a copy of chagall/debian, run

    install -m755 chagall-cpu-online /usr/local/sbin/
    install -m644 chagall-cpu.service chagall-cpu.timer /etc/systemd/system/
    systemctl daemon-reload
    systemctl enable chagall-cpu.timer

After reboot the timer starts activation at about 90 seconds of uptime.
Allow six more seconds for the checks. Only CPUs 1 through 3 are added.
The Cortex-A7 cluster remains offline.

    journalctl -b -u chagall-cpu.service
    cat /sys/devices/system/cpu/online

Expect 0-3. To restore single-core startup, disable the timer with
`systemctl disable --now chagall-cpu.timer` and reboot.

## Test16 hotplug measurements

Four SHA-256 jobs each hashed 64 MiB from /dev/zero. With taskset pinning,
elapsed times were 7.700 s on one core, 3.854 s on two and 2.000 s on four
(3.85x speedup). All digests matched. These are short individual runs.
