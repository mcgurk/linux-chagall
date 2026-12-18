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

[Test35W3](test35w3/README.md) — December 18, 2026

A powered OTG cold boot followed by manual W3 insertion brought up the
Logitech keyboard and reached the 900 mA input limit. W2 reached 1200 mA
on a direct AC boot. The W3 service is enabled for the next boot. Automatic
startup and sustained charging remain unverified. Supervised use only.

### Earlier power experiments

[Test35T–W](TEST35W.md) — December 18, 2026

Test35T held a 900 mA input limit on externally powered OTG. On direct AC,
Test35V measured +416 mA mean battery current at a 1200 mA input limit
for about seven seconds, then verified the return to 500 mA. The longer
Test35W window has only been simulated. Charging requires supervision.

### Current boot image

[Test34L](TEST34L.md) — December 16, 2026

Debian boots with four Cortex-A15 cores and built-in WM5102 audio.
The card registered before /init. SLAY Radio played through the speakers.
Test34KR is the current BusyBox recovery. OTG remains a separate module.

### Earlier audio milestones

[Test33H–M](TEST33M.md) — December 14, 2026

One WM5102 machine module supports manual switching between speakers
and headphones. ALSA plug and dmix handle rate conversion and concurrent
playback. On Test33J with the Test33M loader, the card registered at
9.10 s and boot completed in 11.01 s in one measured run.

### [Test33B–G](TEST33G.md)

Debian 13 armhf played SLAY Radio through the built-in stereo speakers.
Wired stereo headphones also worked with a separate WM5102 machine module.
SimpleDRM drove the framebuffer console. Intermittent boot stalls,
ASRC warnings and Panfrost timeouts remain under investigation.

### [Test32F + Test32H](TEST32F.md)

Panfrost renders OpenGL ES 2.0 on the Mali-T628 MP6. A memory mapping
change fixed reproducible JOB_READ_FAULT failures on this tablet.
The gears demo copies GPU-rendered frames to an Openbox window.
Ordinary GLX applications on Xorg fbdev still use llvmpipe.

### [Test30E + Test29G4](TEST29G4.md)

Debian 13 armhf boots from microSD with four Cortex-A15 cores.
A Logitech K400 on externally powered USB OTG works at the local
login prompt after reboot. The external module switches back to USB
device mode when the powered adapter is removed.

See [Test27](TEST27.md) for Wi-Fi and SSH, [Test24](TEST24.md) for
SDIO and [Test23](TEST23.md) for early SMP.

## Hardware support

| Feature | Status |
|---|---|
| Kernel boot | Working |
| RAM | Working |
| CPU | 4 Cortex-A15 cores during kernel SMP startup |
| USB Ethernet / RNDIS | Working |
| Telnet | Verified on Test34KR recovery over isolated USB |
| Externally powered USB OTG | Test35W3 manual startup after powered OTG cold boot, keyboard working |
| Local keyboard login | Logitech K400 via 046d:c52b |
| Exynos ADC | IIO raw readings verified |
| GPIO keys | Detected |
| Thermal sensors | Working |
| S2MPS11 regulators | Working |
| MAX17050 fuel gauge | power_supply and hwmon |
| MAX77888 charger | Test35W2 direct AC boot at 1200 mA input limit, supervised only |
| 2560x1600 framebuffer | SimpleDRM verified on Test33B |
| Framebuffer console | Working |
| Touchscreen | Synaptics S5710 multitouch |
| Internal eMMC | Pending |
| microSD | 4-bit SD High Speed |
| Wi-Fi | BCM4354 SDIO, WPA2, 5 GHz tested with nosg=1 |
| Bluetooth | Pending |
| Audio | WM5102 stereo playback, switchable speakers and headphones, dmix, 48 kHz S16_LE |
| GPU rendering | Panfrost, four of six shader cores, offscreen GLES 2.0 verified |
| X11 desktop | Openbox on fbdev, K400 and touch working, GLX software rendering |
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

See [Test33H–M](TEST33M.md) for audio startup, [Test33B–G](TEST33G.md) for display and early audio, [Test32F](TEST32F.md) for the GPU build and [Test29G4](TEST29G4.md) for OTG setup.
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

Test34L replaces BOOT only. Keep the working Test34KR in RECOVERY.

Always maintain a working recovery backup.
