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

The tablet build host exported all 38 source and test files, including
[chagall_otg.c](chagall_otg.c) and the external module Makefile. The
original build script remains for provenance. To build directly from
this directory, set KDIR to the matching prepared ARM kernel output
directory with the correct configuration and Module.symvers.

```sh
make -C "$KDIR" M="$PWD" ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
```

All 15 host programs passed against the exported sources. Run them with

```bash
set -e
out=$(mktemp -d)
for t in cases replay htest itest ktest ltest mtest ntest otest ptest qtest rtest stest ttest utest; do
    gcc -std=c11 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable "$t.c" -o "$out/$t"
    "$out/$t"
done
```

SHA-256 identifiers for this snapshot

- Source archive `c1ded88dbe76f1be1532b67a8a5dba27c575d02be87e535e39864018dbfcf026`
- Installed module `bc1ffae65cd22a367e0f59080b538235a132255afd7838087df88de706457cd4`

The tablet verified the module digest and enabled W3 for the next boot.
G4 was disabled. The live session still used the manually inserted module.
At a later 900 mA HOLD sample the battery supplied 44.5 mA at 30.4 °C.
Net charging therefore varied with operating conditions.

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
