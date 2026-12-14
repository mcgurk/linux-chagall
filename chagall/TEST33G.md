# Test33B–G — SimpleDRM and WM5102 stereo playback

On 14 December 2026 the SM-T805 played SLAY Radio through both built-in
speakers under Debian 13 armhf. Wired headphones also passed a separate
left/right test. Use one machine module at a time. Both register as
`chagall_audio`. There is no automatic jack switching or capture yet.

## What ran on the tablet

| Test | Result |
|---|---|
| B combined | SimpleDRM fb0 at 2560×1600, Panfrost renderD128, WM5102 revision C on spi2.0 and I2S0 detected |
| C | ALSA registered 536 mixer controls. PCM open deliberately returned -13 |
| D | Five seconds of stereo silence passed. CLKOUT enable count went 0 → 1 → 0 |
| E | Wired stereo confirmed at 440 Hz left and 660 Hz right through HPOUT1 |
| F–F5 | Internal stereo confirmed at 660 Hz left and 880 Hz right through OUT4. No audible distortion reported at F4 or F5 |
| G | mpg123 converted 44.1 kHz MP3 to 48 kHz stereo. PCM RUNNING, period 3200 frames, buffer 9600 frames |

The combined image replaces FB_SIMPLE with DRM_SIMPLEDRM and fbdev
emulation. It retains the bootloader display setup and the guarded FIMD1
trigger change from 0x80000008 to 0x80000018. On this boot card0 was
SimpleDRM and card1 was Panfrost. The [Test32F](TEST32F.md) Mali patch
remains in the build. Native panel initialization and accelerated X11
remain open.

## Reproducing the lab build

These scripts depend on the original /opt/chagall build layout. The
repository alone lacks the local BOOT backup and exact Test32F image set.
Keep a working recovery path. The combined image intermittently stalled
early in boot. Avoid relying on it for unattended startup.

1. [Build Test33B](scripts/build-test33b.sh) with Bash on the cross-build
   host. It checks the original Test32F hashes, clones src/linux-mainline
   at 3dac092e98030c301a37b576ab6227f10a8995a0 and uses backup/BOOT.img.
   It needs ARM hard-float cross tools, dtc/fdt tools, Python 3 and mkbootimg.
   Save the printed work directory. The script packages images without flashing.
2. The combined DTB enables SPI2 CS0, the WM5102 and I2S0. The display-only
   package uses the same kernel with the previous DTB. Only the combined
   image was confirmed running here. It needs a machine module for ALSA.
3. Build the desired module against that exact tree. The published scripts
   replace the original host-specific paths with TEST33B_TREE and print the
   module path and hash inside a private work directory. Copy the selected
   module to the tablet under its printed filename.

```sh
# From the repository root on the build host, substitute the actual path
export TEST33B_TREE=/opt/chagall/build-test33b.XXXXXXXX
bash chagall/scripts/build-test33f.sh
```

[Registration only](scripts/build-test33c.sh) and
[digital only](scripts/build-test33d.sh) are intermediate diagnostics.
For headphones use [build-test33e.sh](scripts/build-test33e.sh) and
[test33e.sh](tools/test33e.sh). For speakers use the F build above and
[test33f.sh](tools/test33f.sh). Stop playback before changing modules.

```sh
# On the tablet with the F module and test script in the current directory
# If another chagall_audio variant is loaded, unload it first with rmmod.
insmod ./chagall_audio-test33f.ko
aplay -l
bash ./test33f.sh
```

The tests use alsa-utils and Python 3. Disconnect headphones for F.
The scripts mute and disconnect their routes on exit. The F script waits
for PCM RUNNING before sampling DAPM. A fixed two-second delay in E2
captured idle widgets while Python was still generating the WAV.

| Speaker test | Digital raw value per channel | Digital gain | Sine peak |
|---|---:|---:|---:|
| F | 56 | −36 dB | −24 dBFS |
| F2 | 80 | −24 dB | −24 dBFS |
| F3 | 104 | −12 dB | −24 dBFS |
| F4 | 128 | 0 dB | −24 dBFS |
| F5 | 128 | 0 dB | −18 dBFS |

Input 1 stayed at 26 (−6 dB). F and F2 were difficult to hear.
F3 confirmed stereo. F5 used peak sample 4125 instead of 2067.
Music can peak much higher. Start with the lower G setting below.

## Test33G on the F module

The codec supplies I2S bit and frame clocks. CLKOUT selects fin_pll at
24 MHz and the module requests 24.576 MHz SYSCLK from FLL1.
The module accepts only 48000 Hz, two channels and S16_LE. Direct
44100 Hz playback failed at hw_params (-22). Force conversion in mpg123.

Run after the F test with the PCM idle. The commands below include an
exit handler to mute and disconnect the speakers after playback.

```bash
(
    set -e
    mix() { amixer -q -c Chagall33F cset "name=$1" "$2"; }
    stop_audio() {
        mix 'Speaker Digital Switch' off,off
        mix 'SPKOUTL Input 1' None
        mix 'SPKOUTR Input 1' None
    }
    trap stop_audio EXIT
    mix 'Speaker Digital Switch' off,off
    mix 'Speaker Digital Volume' 92,92
    mix 'SPKOUTL Input 1 Volume' 26
    mix 'SPKOUTR Input 1 Volume' 26
    mix 'SPKOUTL Input 1' AIF1RX1
    mix 'SPKOUTR Input 1' AIF1RX2
    mix 'Speaker Digital Switch' on,on
    mpg123 -o alsa -a hw:Chagall33F,0 -r 48000 --stereo -e s16 http://relay1.slayradio.org:8000
)
```

## Open issues

- Early boot sometimes stopped with Arizona GPIO defaults (-22) and DCVDD
  (-517) messages visible. They also appeared on a successful boot.
  WM5102 subsequently registered and only the RTC remained deferred.
  The cause of the stalls is unknown.
- ASRC underclocked appeared around playback startup on E and F.
  G showed a short clock release and restart. No thermal warnings or
  shutdowns were counted in the sample. Long-term stability is unverified.
- Panfrost job timeouts occurred earlier in the same boot, before C loaded.
  The successful audio test does not resolve GPU stability.

## Original lab SHA-256 values

These identify the tested artifacts. Rebuilds can differ.

```text
8195dc9e7c9bf17f6fa60bf549c4577e5ec706fef8064033c7c719b698db96fb  chagall-linux-test33b-combined-BOOT.tar
0c6720e78673905400ed05e96d51215997a6def5aadbbb4a205745fc83bbc227  chagall-linux-test33b-display-only-BOOT.tar
5bbe81d602df4f5c8e36e54cceb376fdaa968b423032f555af175e706f97442b  chagall_audio-test33d.ko
10dc1f54b380f36e0f1a48c80b9e75521a300b3678f045aa4e8e13992b2c0cb7  chagall_audio-test33e.ko
fe017159c039c55ce1f309c616535904cf6a98c59c2360bb01811ef8b64355ed  chagall_audio-test33f.ko
```
