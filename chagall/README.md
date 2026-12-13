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

Linux-test12 — December 13, 2026

Linux 6.12.121 successfully boots through the original Samsung
bootloader using a custom ARM boot wrapper and an embedded BusyBox
initramfs.

The kernel displays its boot messages directly on the built-in
AMOLED panel using a 160x50 framebuffer console.

## Hardware support

| Feature | Status |
|---|---|
| Kernel boot | Working |
| RAM | Working |
| CPU | Single core enabled |
| USB Ethernet / RNDIS | Working |
| Telnet | Working |
| GPIO keys | Detected |
| Thermal sensors | Working |
| S2MPS11 regulators | Working |
| MAX17050 fuel gauge | Register access verified |
| MAX77888 charger | Register access verified |
| 2560x1600 framebuffer | Working |
| Framebuffer console | Working |
| Touchscreen | Pending |
| Internal eMMC | Pending |
| microSD | Pending |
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
2. Android recovery image
3. Custom ARM boot wrapper v11
4. Linux zImage with appended Device Tree
5. Embedded BusyBox initramfs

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

The current build configuration contains development-machine
paths. The BusyBox binary and complete initramfs filesystem
are not included.

## USB networking

| Endpoint | Address |
|---|---|
| Host | 192.168.77.1/24 |
| Tablet | 192.168.77.2/24 |

## Security warning

The experimental initramfs starts an unauthenticated root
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

Development images have been tested using the recovery
partition while preserving the original Android installation.

Always maintain a working recovery backup.
