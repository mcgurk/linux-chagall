# Test34L on the Samsung SM-T805

16 December 2026 · Debian armhf on microSD · Linux 6.12.121-chagalllte-v28+

The Debian BOOT image uses the Test34G initramfs and the audio changes
tested in Test34KR recovery. Keep Test34KR in RECOVERY. It provides an
unauthenticated root Telnet shell on isolated USB Ethernet.

## What changed

- Test34G brought up CPUs 0–3 with maxcpus=4 and suspend support compiled
  in. Suspend and resume still need testing.
- Test34HR exposed intermittent stalls with Arizona SPI built in. Reading
  GPIO debugfs triggered an SRCU Oops on one boot. Test34IR succeeded with
  verbose logging, which also changed timing.
- Test34JR backported [Dmitry Torokhov's LDO1 fix](https://lists.openwall.net/linux-kernel/2026/11/05/971)
  to the 6.12 remove_new API. The regulator core owns the enable GPIO.
  Removing the duplicate release was followed by four successful boots
  and 100 consecutive GPIO debugfs reads on one boot. The original stall
  has no confirmed root cause.
- Test34KR added the [machine driver](audio/chagall_audio.c) as a normal
  platform driver. It propagates deferred probe errors from ASoC. The
  Test33H card name and manual speaker/headphone controls are preserved.
- Test34L keeps the KR log prefix. Only MFD_ARIZONA_SPI changes from m
  to y relative to the Test34G kernel configuration. The DTB is unchanged.

## Measurements from one Debian boot

| Event | Seconds |
|---|---:|
| Audio platform device created | 0.540 |
| WM5102 revision C identified after seven DCVDD -517 messages | 1.150 |
| Chagall33H instantiated | 1.245 |
| Kernel ran /init | 1.341 |
| systemd-analyze total | 12.953 |

No deferred devices or failed systemd units remained. The GPIO read passed.
The old chagall-test33k service was enabled but skipped by its version
check. Keep that check intact if retaining Test34G for rollback.
Neither arizona_spi nor chagall_audio was loaded as a module.

## Playback

Use the existing [Test33 mixer and ALSA setup](TEST33M.md).
Both physical outputs start disabled. To repeat the speaker test run

```sh
chagall-audio speaker
chagall-audio volume 30
mpg123 -o alsa -a default http://relay1.slayradio.org:8000
# After stopping playback
chagall-audio mute
```

Speaker playback sounded clean. Hardware PCM ran at 48 kHz stereo S16_LE,
1024 frames per period and 8192 per buffer. The driver reported 24 MHz
CLKOUT and a successful 24.576 MHz SYSCLK request. Runtime PM was active
during playback and suspended after stopping. ASRC underclocked appeared
at playback startup. Its cause is open. Headphones were tested in the
earlier series; this run covered speakers only.

## Other hardware

- Wi-Fi was up with nosg=1, IPv4 and IPv6. USB Ethernet was up.
- [Test29G4 OTG](TEST29G4.md) remains an external kernel module loaded by
  chagall-otg-g4.service. The module polls the MUIC and controls USB roles.
  Test34L reported PC/device mode and kernel taint 4096. Powered host
  operation was verified on an earlier build.
- Panfrost initialized at 420 MHz with four of six shader cores in use.

## Rebuilding from the existing development workspace

The [rebuild script](scripts/build-test34l.sh) reconstructs the changes
from Test34G in a fresh checkout. The tablet run used the existing KR
source tree. This alternate build path has not been cross-compiled yet.
It packages BOOT only and never flashes the device.

Requires the original /opt/chagall workspace, including src/linux-mainline
at a repository containing commit 3dac092e98030c301a37b576ab6227f10a8995a0,
images/linux-test34g-4 with its manifest, images/linux-test23/initramfs,
images/linux-test13/extra.list and its referenced files, and backup/BOOT.img.
Use the same arm-linux-gnueabihf toolchain and mkbootimg as Test34G.
The local initramfs inputs and device backups are not included here.

```sh
bash chagall/scripts/build-test34l.sh
```

Check the generated SHA256SUMS and keep the previous BOOT package for
rollback. The shared v28+ release string does not identify a build.
