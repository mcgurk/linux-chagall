# Test33H–M on SM-T805

Debian 13 armhf, Linux 6.12.121, Exynos 5420, WM5102 revision C.
The tested setup combines the J kernel, H machine module, I userspace,
K service, L drop-in and M loader. The service still has the K name.

## Playback

[Build H](scripts/build-test33h.sh) embeds the machine driver source.
Set `TEST33B_TREE` to the absolute B work directory containing src and out.
The published script leaves the module in its build directory.
[H tests](tools/test33h.sh) exercised stereo tones and SLAY Radio on
both outputs. The hardware path uses 48 kHz stereo S16_LE on I2S0/AIF1,
24 MHz CLKOUT and a 24.576 MHz SYSCLK request.

[I](tools/test33i.py) installed a manual output controller and ALSA
plug over dmix (1024-frame periods, 8192-frame buffer). A 44.1 kHz
radio stream and a mono WAV played concurrently under the same account.
Switching outputs during playback worked. Each user has separate saved
levels in `~/.local/state/chagall-audio/volume.json`. Both outputs start muted.

Run as the desktop user, selecting one output at a time.

```sh
chagall-audio status
chagall-audio speaker
chagall-audio volume 50
mpg123 http://relay1.slayradio.org:8000
# In another terminal
chagall-audio headphones
chagall-audio mute
```

## Boot stall and workaround

The [B combined image](TEST33G.md) repeatedly stalled near DCVDD -517.
Successful boots also printed this deferred-probe error. Its role remains
uncertain. The B display-only image booted repeatedly without audio and
served as the recovery image. Keep recovery access available.

[Build J](scripts/build-test33j.sh) retains the combined DTB and builds
MFD_ARIZONA_SPI as a module. SPI2 and I2S0 come up early. Keep arizona-spi.ko
outside /lib/modules to avoid modalias loading. Manual insertion at 47.69 s
followed by chagall_audio and radio playback worked.

These scripts record a specific upgrade path. I was installed on the exact
B build with H loaded. Its access test defaults to kurkku (override with
CHAGALL_USER). I cannot bootstrap a fresh J installation. J also checks the
original B package hashes. Review build timestamps and module hashes when
porting to another build. The shared v28+ release string alone is insufficient.

## Reproducing the service changes on the matching installation

On J with I files retained, disable chagall-test33i.service.
[K](tools/test33k.py) takes the Arizona module path for check and install.
It creates a 45-second timer. The loader persists a pending marker before
driver insertion, waits for binding and PCM registration, and mutes before
and after udev settle. ALSA restore also has a mute hook.

After verifying K on a reboot, apply [L](systemd/33l.conf) as root from
the chagall directory. This schedules the same service during boot after
udev trigger, with LDO1 and supplier prechecks.

```sh
install -Dm644 systemd/33l.conf /etc/systemd/system/chagall-test33k.service.d/33l.conf
systemctl daemon-reload
systemctl add-wants multi-user.target chagall-test33k.service
systemctl disable --now chagall-test33k.timer
systemd-analyze verify --man=no chagall-test33k.service multi-user.target
```

After a successful L reboot, [M](tools/test33m.py) checks the original K
loader hash, backs it up and replaces global sync calls with file and
directory fsync on creation and directory fsync after unlink. Ordering stays
unchanged. Use a root-owned checkout.

```sh
python3 -I tools/test33m.py check && python3 -I tools/test33m.py install
# After reboot
systemd-analyze
journalctl -b -u chagall-test33k.service -o short-monotonic --no-pager
aplay -l
chagall-audio status
```

## Measurements

One boot per configuration, seconds from kernel start.

| Test | Card registered | Audio service finished | graphical.target | Boot finished |
|---|---:|---:|---:|---:|
| K | 47.082 | 48.674 | 10.894 | 10.895 |
| L | 10.518 | 12.838 | 11.658 | 12.839 |
| M | 9.102 | 10.180 | 10.968 | 11.011 |

M finished 1.828 s earlier than L in these runs. Boot variability remains
unquantified. The service took 3.175 s including startup overhead. The
instrumented Python section took 1248 ms, including about 16 ms for sync
and marker removal and 873 ms for two mute calls. No DCVDD errors appeared
in the M check. ASRC underclock warnings during earlier playback and the
original early boot hang remain open issues.

## Recovery

If /var/lib/chagall-test33k/pending survives, the service skips initialization
on the next boot. Inspect the previous journal and marker before retrying.
The marker cannot prevent a kernel hang in the current boot.

For a normal rollback with no pending marker, run
`python3 -I tools/test33m.py rollback` to restore L. To return to K timing
after that, remove the L drop-in and wants link, then enable the timer for
the next boot.

```sh
rm -f /etc/systemd/system/chagall-test33k.service.d/33l.conf
rm -f /etc/systemd/system/multi-user.target.wants/chagall-test33k.service
systemctl daemon-reload
systemctl enable chagall-test33k.timer
```
