# BCM4354 Wi-Fi on SM-T805

Test27 combines [Test24](TEST24.md) with a patched external brcmfmac
module. The tested kernel still reports 6.12.121-chagalllte-v23+.
Test25 stalled in an SDIO scatter-gather read during scanning.
Test26 bypassed RX scatter-gather and associated before another hang.
Test27 sets nosg=1, bypassing driver SG in both directions and skipping
host TX aggregation negotiation. Controller DMA remains available.
The root cause and long-term stability remain open.

## Rebuild and first installation

Use a clean checkout, the same exported OUT and matching kernel build.
Install patch and kmod on the build host. From the repository root run

    bash chagall/scripts/build-test25-modules.sh
    bash chagall/scripts/build-test27.sh

The second helper applies the patch to a private copy. Transfer only
the printed kit directory over a trusted connection. Keep generated
boot images, card identifiers and credentials private. These portable
helpers require hardware validation. Existing Test27 installations
can skip installation.

On Debian armhf install kmod, iw, wpasupplicant and wireless-regdb.
Use systemd-networkd and keep USB SSH available. Supply your own matching
BCM4354 A1 station firmware and board calibration under /lib/firmware/brcm/.

| Samsung file | Destination |
|---|---|
| bcmdhd_sta.bin | brcmfmac4354-sdio.bin |
| nvram_net.txt_4354_a1 | brcmfmac4354-sdio.txt |

Check the board identity, unique MAC and local regulatory settings.
The tested firmware reported 7.26.22 FWID 01-4b95d72e. Missing CLM
data may limit available channels. Firmware is external.

Create /etc/wpa_supplicant/wpa_supplicant-wlan0.conf privately as
root with mode 0600. Set ctrl_interface=/run/wpa_supplicant, your
country code and a network block from wpa_passphrase. Remove any
plaintext password comment. Keep the derived key private too.

On a fresh system with no conflicting modules or blacklist, run
bash install-wifi.sh as root inside the trusted kit, then reboot.
The minimal kit omits full kernel module metadata, so depmod can
warn about missing modules.order and modules.builtin files.
Check the following before unplugging USB.

    cat /sys/module/brcmfmac/parameters/nosg
    wpa_cli -i wlan0 status
    networkctl status wlan0
    systemctl --failed

Expect Y and COMPLETED. Open SSH to the WLAN address and verify a
second boot without USB. To disable automatic Wi-Fi on this setup,
disable wpa_supplicant@wlan0.service, add blacklist brcmfmac to a
separate file under /etc/modprobe.d/ and reboot using USB access.

## Observations

WPA2-CCMP on 5220 MHz, IPv4 DHCP, IPv6 SLAAC and DHCPv6 worked.
Scanning also found 2.4 GHz networks. All 1050 ICMP probes returned.
TCP receiver throughput in Mbit/s was measured against a LAN server.

| Streams | Seconds | Tablet upload | Tablet download |
|---|---:|---:|---:|
| 1 | 15 | 39.4 | 62.7 |
| 4 | 30 | 38.4 | 57.8 |

A reboot without USB reached systemd startup completion at 10.164 s.
SSH over WLAN worked. In a separate USB-connected boot WPA completed
at 12.814 s and DHCPv4 at 17.610 s, measured from kernel start.
