# Samsung Galaxy Tab S 10.5 LTE — Mainline Linux

Experimental mainline Linux port for the Samsung Galaxy Tab S 10.5 LTE.

## Hardware

| Component | Specification |
|---|---|
| Device | Samsung SM-T805 |
| Codename | chagalllte |
| SoC | Samsung Exynos 5420 |
| CPU | 4x Cortex-A15 + 4x Cortex-A7 |
| RAM | 3 GB |
| Display | 2560x1600 Super AMOLED |
| Display controller | Exynos FIMD1 |
| Panel | Samsung S6TNMR7 |
| PMIC | S2MPS11 |
| Fuel gauge | MAX17050 |
| Charger | MAX77888 |

## Current milestone

[v0.4.0 • Linux-test23](TEST23.md) — December 13, 2026

Linux 6.12.121 boots Debian 13 armhf from microSD via the Samsung
bootloader and an embedded BusyBox initramfs. SSH works over USB.
Normal power-on and systemctl reboot now start Debian automatically.
Test23 brought CPUs 1–3 online before systemd. In one measured boot,
SSH listened at 9.854 s and graphical.target was reached by 9.859 s.

## Hardware support

| Feature | Status |
|---|---|
| Kernel boot | Working |
| RAM | Working |
| CPU | 4 Cortex-A15 cores via initramfs hotplug |
| USB Ethernet / RNDIS | Working |
| Telnet | Rescue only, unverified |
| GPIO keys | Detected |
| Thermal sensors | Working |
| S2MPS11 regulators | Working |
| MAX17050 fuel gauge | Register access verified |
| MAX77888 charger | Register access verified |
| 2560x1600 framebuffer | Working |
| Framebuffer console | Working |
| Touchscreen | Synaptics S5710 multitouch |
| Internal eMMC | Pending |
| microSD | 4-bit SD High Speed |
| Wi-Fi | Pending |
| Bluetooth | Pending |
| Audio | Pending |
| GPU acceleration | Pending |
| CPU frequency scaling | Pending |
| Suspend and resume | Pending |

## Display bring-up

The current implementation preserves the display configuration
established by the Samsung bootloader.

The following changes were required during bring-up:

- Reserve bootloader framebuffer memory.
- Register a simple framebuffer device.
- Preserve the DISP power domain.
- Preserve FIMD display clocks.
- Prevent early display clock reconfiguration.
- Enable the FIMD hardware trigger.
- Enable the Terminus 16x32 console font.

### Framebuffer configuration

| Parameter | Value |
|---|---|
| Physical address | 0x67000000 |
| Size | 0x00FA0000 |
| Resolution | 2560x1600 |
| Format | x8r8g8b8 |
| Stride | 10240 bytes |
| Console | 160x50 |

The FIMD1 TRIGCON register at 0x144201A4 was observed to contain
0x80000008 before Linux started.

Setting bit 4 changes the register to 0x80000018 and enables
continuous display updates on the tested device.

This was verified through visible framebuffer updates and
hardware line counter measurements.

Full native display initialization remains a future goal.

## Boot process

1. Samsung SBOOT
2. Android boot image in BOOT
3. Custom ARM boot wrapper v11
4. Linux zImage with appended Device Tree
5. Embedded BusyBox initramfs
6. EXT4 microSD root and systemd

The boot wrapper handles the CPU state inherited from SBOOT,
including MMU and cache normalization.

## Development environment

- Debian
- arm-linux-gnueabihf GCC 14.2
- GNU Binutils 2.44
- Device Tree Compiler
- mkbootimg
- BusyBox 1.37.0

## Repository contents

- bootwrapper/ — ARM boot wrapper source
- configs/ — tested kernel configuration
- devicetree/ — tested DTB and decompiled reference DTS
- initramfs/ — early userspace initialization script

The tested DTB contains additional changes applied directly
using fdtput. The DTS in the kernel source tree does not yet
contain every runtime configuration change.

See [Test23](TEST23.md) for the current build and early CPU settings.
The BusyBox binary is external.

## USB networking

| Endpoint | Address |
|---|---|
| Host | 192.168.77.1/24 |
| Tablet | 192.168.77.2/24 |

## Security warning

The rescue path starts an unauthenticated root
Telnet shell over USB Ethernet.

Use only on an isolated development connection.

## Limitations

This is an experimental hardware bring-up project.

Power management, battery charging, thermal mitigation and
display initialization are incomplete.

Some kernel changes are hardware-specific experimental
workarounds and may affect other Exynos platforms.

This kernel is intended for development on the SM-T805 only.

## Recovery

Test18 replaces the Android BOOT image. Keep the known working
Test16 image in RECOVERY as a fallback.

Always maintain a working recovery backup.
