# Test35W3 — SM-T805 powered OTG cold boot

December 18, 2026 · kernel 6.12.121-chagalllte-v28+ · external module 35.23.3

## Hardware observations

| Experiment | Observation |
| --- | --- |
| W1, started unplugged, AC attached later | B9=12, C0=48, battery +420 mA |
| W2, booted from a direct AC charger | About 1.7 A at the external meter before manual start. B9=45, C0=48 and battery +436 mA afterwards |
| W3, booted with externally powered Y cable and Logitech receiver | G4 had failed. Manual W3 insertion brought up xHCI and three HID interfaces. Keyboard input confirmed. C0=36, B9=12, 29.3 °C and battery +49 mA at HOLD |

Battery readings are snapshots. The last run reached 900 mA in about 29 s
after host entry, with zero reported faults or read errors. It did not
test automatic startup during early boot. See [earlier measurements](../TEST35W.md).

G4 saw powered OTG but could not establish its expected device baseline.
MUIC CTRL1/CTRL2/CTRL3 read 3f/33/b1. W3 checks the exact observed
cold signature three times, including device role, configuration and
PMIC readings. It sets CTRL1 to 00, checks readback and then follows the
existing host path (09/36/b1). This worked without unplugging the adapter.
W3 accepts B9=12 or 45 at entry and tracks that value. It does not write B9.

## Sources and tests

The files here cover input regulation, startup checks, the model and
its test fixtures. Run from this directory on a development host:

```sh
gcc -std=c11 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable utest.c -o /tmp/w3test
/tmp/w3test
```

The build recipe applies the W3 changes to a locally verified Test35V
snapshot. It requires the original build tree and cross compiler. The
complete board-specific chagall_otg.c translation unit is still on the
build host. The policy tests above are self-contained. No module binaries
or boot images are included.

## Next-boot deployment

The deployment helper is specific to the original build host and tablet.
The archive step checks the W3 manifest, saves a copy and exports the full
source set. The tablet stage checks the installed candidate against the
build host digest, kernel and module version. It enables the W3 oneshot
unit and disables G4 for the next boot. It leaves the running session
alone. Never run both loaders at once. The service waits for the I2C
adapter and battery interface, then attempts module insertion once.
There is no automatic retry or fallback after an ambiguous hardware failure.

On the tablet use `bash /root/deploy-35w3.sh status` and
`journalctl -b -u chagall-otg-w3.service`. To select G4 for the next
boot use `bash /root/deploy-35w3.sh rollback`, then shut down and boot
unplugged. G4 alone failed the powered OTG cold boot above. Switching
units does not restore PMIC registers. Do not unload a live USB host.

Supervised experiments only. The launcher requests input ceilings of
1200 mA for direct AC and 900 mA for powered OTG. The AC window is
30 minutes, followed by a 500 mA limit. That limit can still allow
charging. OTG has no equivalent 30-minute timer. Long-duration operation,
full charge handling, suspend, other cable types and automatic boot
remain unverified. Disconnect power before leaving the device unattended.

Public scripts use EXPORT_USER and BUILD_HOST in place of local account
details. The archive helper pins the original private build script digest
and directory. A new build needs its own verified provenance and paths.
