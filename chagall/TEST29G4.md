# Local console login with externally powered USB OTG

On 14 December 2026 the SM-T805 booted Debian 13 armhf with a Logitech
K400 connected through an externally powered micro-USB OTG adapter.
After reboot the keyboard could log in directly on the tablet display.
The systemd service loads the external module. SSH remains useful for
recovery and monitoring while the USB port is in host mode.

## Tested configuration

- Test28 enabled DWC3 dual role on Linux 6.12.121-chagalllte-v28+.
  Test30D enabled the Exynos ADC with VDD_ADC_1V8.
  Test30E added the MAX17050 at 0x36 with a 10 milliohm sense resistor.
  The gauge reports voltage, signed current, temperature and capacity
  through max170xx_battery. The SM-T805 uses the gauge for battery
  temperature. ADC4 is used in the vendor battery ID check.
- Test29G4 uses the [external module](otg/chagall_otg.c) with the
  Test30E boot image. It polls the MAX77888 MUIC and PMIC on i2c-ifpmic
  (bus 11, addresses 0x25 and 0x66) every 250 ms in normal operation.
  It only writes MUIC CTRL1 and CTRL2. It also registers chagall_usb
  and chagall_ac as supplies for max170xx_battery.
- The Logitech Unifying receiver 046d:c52b enumerated at 12 Mbit/s on
  xHCI. All three interfaces bound to usbhid. Linux registered keyboard,
  mouse, consumer and system controls. Keyboard input was confirmed.
  Mouse registration alone does not establish touchpad functionality.

| Observed connection | MUIC S1/S2 | Target role |
|---|---|---|
| Empty | 3f/00 | Device |
| PC with USB Ethernet | 3f/41 | Device |
| Wall charger | 3f/43 | Device |
| Grounded ID without VBUS | 20/00 | Device |
| Tested powered OTG adapter | 20/41 | Host |

Host entry requires three matching polls, valid CHGIN, B7=05, C2=00,
clear bypass detail and the expected MUIC baseline. The module requests
host before routing the data lines (00/33/b1 to 09/36/b1). Loss of the
powered signature triggers restoration. If blocked, unplug the adapter
completely and check the log. Unsupported signatures stay out of host mode.

The receiver worked again after cycling external power. G4 also loaded
with the adapter already powered and restored device mode on module removal
while active. A manual run logged two starts, two restores and zero faults.
PC USB Ethernet returned after OTG testing.

## Power and scope

SM-T805 only. Use a suitable externally powered adapter with backfeed
protection. The dry host test showed no outgoing VBUS on the tested unit.
The module never enables boost or programs charging current. It cannot
control firmware behavior before Linux starts. USB online reports external
power availability. The battery continued to discharge under the tested
load. Charging policy, self-powered host operation and suspend/resume
remain outside this milestone.

## Build from the repository root

Use a full clean checkout. Follow [Test23](TEST23.md) for private build
variables, dependencies and recovery. Install device-tree-compiler and
kmod. Export a fresh absolute OUT and keep it for all four commands.

    bash chagall/scripts/build-test24.sh test30e
    bash chagall/scripts/build-test25-modules.sh
    bash chagall/scripts/build-test27.sh
    bash chagall/scripts/build-test29g4.sh

The first command selects the new variant of the existing packaging
helper. Without an argument the Test24 workflow is unchanged. The new
DTB is generated from the pinned Test24 DTB. For an existing Test30E
installation with its original matching Test28 OUT and Module.symvers,
run only the last command. Never mix modules from different kernel builds.
Keep generated boot archives and private identifiers off GitHub.

Use the [Test27 Wi-Fi instructions](TEST27.md) with the matching kernel.
For an existing Wi-Fi configuration retain the network files and install
the four rebuilt Wi-Fi modules under the new kernel release before
rebooting. Run depmod for that release. Keep a working recovery image.
The portable build path needs independent hardware validation. The
original tablet test reused a local Test28 build directory and initramfs.

## Test and install on the tablet

Copy the final printed kit directory over a trusted connection. From
that directory as root, using Wi-Fi SSH, run

    sha256sum -c SHA256SUMS
    bash test29g4.sh start
    cat /sys/module/chagall_otg/parameters/status
    lsusb -t
    bash test29g4.sh watch

Stop the monitor with Ctrl+C. Check that the K400 works, remove and
restore external power, then verify the keyboard again. Test unloading
and inspect the final counters before enabling automatic startup.

    bash test29g4.sh stop
    dmesg | grep TEST29G4
    bash test29g4.sh enable
    systemctl status chagall-otg-g4.service --no-pager

The oneshot service stays active (exited). After reboot verify local
login, the status file and journalctl -b -u chagall-otg-g4.service.
The service is tied to the installed kernel release. For rollback run

    systemctl disable --now chagall-otg-g4.service

This leaves the installed files in place. Do not run older MUIC, IRQ or
supply modules, forced I2C tools or manual role switches concurrently.
