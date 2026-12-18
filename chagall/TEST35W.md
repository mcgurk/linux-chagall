# Test35W — powered USB OTG and charger input limits

December 18, 2026 · Samsung SM-T805 · `6.12.121-chagalllte-v28+`

**Test35V (35.22.0) is the latest build tested on the tablet.** Test35W
(35.23.0) has passed local policy simulations. Its ARM build and hardware
validation are pending. These experiments use a separate chagall_otg
module on the Test34L system. This report does not change the boot image,
the Test29G4 startup service or the recovery image.

## Measurements

The first column is the configured charger input limit. The other columns
show mean battery current reported by the fuel gauge in separate runs.
Positive values mean the battery gained charge during that sample period.
Display content and CPU load affect the result. The tests used a Samsung
5 V / 2 A supply, directly connected for AC and feeding a Y cable for OTG.

| Input limit (mA) | Test35T powered OTG (mA) | Test35V direct AC (mA) |
| ---: | ---: | ---: |
| 500 | -342 | -306 |
| 600 | -222 | -184 |
| 700 | -113 | -75 |
| 800 | -21 | +24 |
| 825 | +2 | +46 |
| 850 | +20 | +59 |
| 875 | +48 | +100 |
| 900 | +66 | +125 |
| 950 | — | +175 |
| 1000 | — | +230 |
| 1050 | — | +270 |
| 1100 | — | +327 |
| 1150 | — | +368 |
| 1200 | — | +416 |

Test35V reached 1200 mA about 53 seconds after AC detection. It spent
about seven seconds there (23 samples, including the ramp) before the
60-second timer returned the limit to 500 mA. Readback confirmed C0=20
after 14 writes. The final connected sample showed 29.5 °C, no read
errors and no uncertain write. Test35U previously measured +131 mA at
900 mA on direct AC.

## What changed on the tablet

- Test35Q observed B3=0 and B5=8 with the powered adapter at C0=72.
  The driver refused host mode. The cause remains unresolved.
- Test35R reduced C0 to 20 with the cable disconnected. The Logitech
  receiver (046d:c52b) enumerated and both keyboard and mouse worked.
  The setting persisted across module unload.
- Test35S lost valid input at the 800 to 900 mA step and restored 500 mA.
  Test35T used 25 mA increments above 800 mA and reached 900 mA in one
  run without losing host mode. After disconnect it returned to device
  mode and verified 500 mA. Cable and load sensitivity remain open.
- Test35U and V selected separate AC and OTG profiles. Both direct AC
  trials kept the OTG ceiling at 500 mA. Test35V used 50 mA increments
  above 900 mA on AC only. The charger writes adjust C0. USB role and
  MUIC routing are handled separately. B7=5 was already present.

## Experimental Test35W plan

The manual launcher requests 1200 mA on direct AC and 900 mA on powered
OTG. Both module defaults remain 500 mA. The proposed AC window is 30
minutes per attachment, with a return to 500 mA on timeout. OTG has no
equivalent 30-minute timer. The elapsed-time check runs in the poller.
The local model exercised the longer timeout and fallback paths.
No sustained 1200 mA hardware run has been recorded.

**Supervised development only.** Returning to 500 mA can leave charging
enabled. Stopping a userspace monitor does not stop kernel regulation.
Disconnect power before leaving the tablet unattended. The build scripts
depend on local kernel outputs and module snapshots. This status update
contains no deployable kernel or module.

## Remaining work

1. Check sustained temperature, battery current and input stability under
   real workloads. Repeat powered OTG with a better characterized cable.
2. Investigate charger termination, restart from B7=4, watchdog behavior
   and thermal protection. The RAM restart model does not enable charging.
3. Verify suspend, reboot, supply loss and boot-time register state.
   Test35Q2 exercised synthetic notifier vetoes in freezer test mode.
   Full suspend with live regulation remains unverified.
4. Review startup and rollback before enabling any new service by default.

Test35V module SHA-256 for comparison with the tested build

`0e22625484a050db56284f04a3e35b4567e4c2d62da944e24bc21e90a392d74e`
