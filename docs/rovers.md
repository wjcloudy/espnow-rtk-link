# Multiple rovers, direct Wi-Fi and NTRIP

[← RangePair](../README.md)

These controls need an **S3 N16R8 base with working PSRAM**. Open **Rovers & caster** on the [base dashboard](networking.md#switch-dashboards-and-save-routing). Use matching firmware on every board.

| Tab | Use it to |
| --- | --- |
| [Rovers](#multiple-rovers) | Check each rover, register another one or change correction delivery |
| [Link mode](#choose-esp-now-or-direct-wi-fi) | Choose ESP-NOW or direct Wi-Fi, set the Wi-Fi rate limit or try a timed comparison |
| [Caster](#mowglinext-ntrip-caster) | Let MowgliNext or another NTRIP client receive corrections from the base |

## Multiple rovers

The S3 N16R8 build from v6.29 supports **one base and up to four rovers** with PSRAM. Keep the original pair as the base and primary rover. The smaller profiles still use one pair.

~~~text
Fixed GNSS → base UART → CRC-checked RTCM3
                          ├─ optional NTRIP caster → MowgliNext
                          └─ shared radio channel
                               ├─ RTCM →  + IP ↔  Rover 1   192.168.4.1
Base LAN 192.168.5.1           ├─ RTCM →  + IP ↔  Rover 2   192.168.6.1
Home Wi-Fi ↔ base NAT          ├─ RTCM →  + IP ↔  Rover 3   192.168.7.1
                               └─ RTCM →  + IP ↔  Rover 4   192.168.8.1
~~~

### Add a rover

1. Upgrade the original N16R8 pair together. Keep its private JSON. Leave encryption on. On the base, select **Rovers & caster**. Use the direct base dashboard for changes.
2. In the matching browser installer, open **Set up your pair → Add a rover**. Select the original private backup, choose slot 2, 3 or 4, and connect only the new board's USB-to-serial port. The installer identifies its station MAC, derives independent radio keys locally, and generates a separate dashboard identity. Save the new JSON. Install on that rover only.
3. In **IP routing** pause the tunnel. In **Rovers & caster → Rovers → Add or change a rover** select the same slot and enter its station MAC. Optionally set a unique home HTTPS port. This exposes the new rover login to the home subnet when sharing is active. Set a private dashboard password on that rover before enabling forwarding. Saving restarts the base. Renew the USB Ethernet lease to get the extra subnet routes.
4. Check online status, RSSI, acknowledgements and drop counters for each rover. Choose **IP routing → On → Save on base**. Each rover network serves its own DHCP leases. Avoid overlaps with the home LAN. Field networks use 192.168.4.0/24 through 192.168.8.0/24. Direct Wi-Fi with USB Ethernet reserves 192.168.253.0/24.
5. Configure the common UART rates on the base. Choose the GPS output and pin mapping locally at each rover. Check an actual correction count at each receiver before relying on the link. Turn off the tunnel to test RTCM alone.

### Choose how to deliver corrections on ESP-NOW

From v6.30, **Rovers & caster → Rovers → Correction delivery** defaults to **Shared encrypted broadcast**. With at least two synchronized rovers including the primary, the base sends each RTCM fragment once. It first gives each ready rover a temporary group key over that rover's encrypted connection and waits for key acknowledgements. It falls back to individual delivery while waiting or when shared delivery is unavailable. Check the delivery status and each rover's correction counters.

[ESP-NOW has no native encrypted broadcast](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/network/esp_now.html). RangePair protects shared correction and test frames with AES-256-GCM. Trust everyone with access to a group receiver, since a group key holder could also generate valid correction packets. IP traffic, commands and updates keep their separate per-rover keys. Keep each private backup.

Broadcast saves airtime, especially at LR250. It has no per-rover radio acknowledgement or retry. A lost fragment costs that rover the whole RTCM frame. Choose **Individual encrypted delivery** to favor retries near the range limit. Direct Wi-Fi always uses separate encrypted connections.

### Sharing bandwidth and managing rovers

All rovers follow the base radio settings and global routing preference. Each has separate IP reassembly, send queues and correction deadlines. The scheduler rotates between active peers, gives corrections priority and discards correction frames older than 1.5 seconds. The configured IP limit is shared. A weak peer consumes airtime even with separate queues. More rovers reduce the available IP throughput, particularly at LR250. Under **Base Wi-Fi**, forward TCP or UDP to a registered rover device using its full IP, such as 192.168.6.20 for rover 2. Remove its rules before replacing or deleting that rover. The primary pair retains radio negotiation, remote control and coordinated OTA. Additional rovers have independent dashboard forwarding and use their own local update file or USB. The paired phone and Windows apps still target the primary pair. Use a browser for fleet settings. Removing a slot revokes that board's access. Factory reset of the base clears its roster.

## MowgliNext NTRIP caster

Select **Link & corrections → Settings** and set the input baud for the fixed receiver wired to base RX (default GPIO16, shared ground). Configure the receiver to produce RTCM3 with station position and observations. Then open **Rovers & caster → Caster**, set a mountpoint and a dedicated username and password, and choose **Enable and save**. The caster starts disabled. It distributes valid UART frames to up to four simultaneous clients. It excludes simulation packets and requires no external caster.

| MowgliNext NTRIP setting | Value |
| --- | --- |
| Server on a rover LAN | 192.168.5.1 with IP routing on |
| Server on the home network | Base's home Wi-Fi address |
| Port and transport | TCP 2101, TLS off |
| Mountpoint | RTCM by default, case sensitive |
| Credentials | Dedicated caster username and password |

NTRIP v1 and v2 clients can request the source table at `/`. The stream requires Basic authentication. Use trusted LANs only. NTRIP Basic sends reusable credentials over plain TCP. Do not forward this service from the internet. A stalled client is disconnected to protect radio delivery. The rover's local raw TCP server on 2101 is a separate service. Use either NTRIP injection or direct rover serial injection for each GNSS receiver. Using both for the same receiver duplicates the corrections and consumes additional bandwidth.

## Choose ESP-NOW or direct Wi-Fi

On S3 N16R8 from v6.30, the saved link mode controls the radio between the boards. **IP routing** separately controls whether devices on their LANs can reach across that link. Leave routing off for corrections alone. The optional base NTRIP caster can run in either mode.

1. Update the base and every registered rover to the same version while still on encrypted ESP-NOW. Power them all nearby. Open **Rovers & caster → Link mode** on the direct base dashboard.
2. Choose **Direct Wi-Fi** or **ESP-NOW** and press **Save link mode**. Confirm the change. Connections may drop briefly. Allow about a minute for all boards to verify the new link. Check the saved mode and each rover's status.
3. The base waits for every registered rover to join before telling the rovers to save Wi-Fi. It saves its own setting after their confirmations. If the initial join fails the boards return to ESP-NOW. Once saved, Wi-Fi reconnects after restarts and temporary signal loss. Bring all rovers online before switching back.

In direct Wi-Fi the base hosts a WPA2 access point. Each rover connects directly to the base and still serves its own hotspot or USB Ethernet. With base USB Ethernet, the link uses a private network at 192.168.253.0/24. With the base hotspot, the link shares RangePair-Base at 192.168.5.1. Set a private hotspot password first. The base can also join home Wi-Fi on the same 2.4 GHz channel.

Authenticated UDP carries RTCM, pings, control messages and routed IP packets. The separate LANs, DHCP, NAT and port forwarding still apply. The boards select the Wi-Fi data rate up to the configured maximum. Fixed rates including LR250 and LR500 apply only on ESP-NOW. Return to ESP-NOW before editing the roster, encryption, base LAN mode or hotspot credentials. Pause IP routing for paired updates and use a direct connection. Finish any timed comparison first.

### Set the maximum direct Wi-Fi rate

See [S3 bench results](field.md#s3-bench-results) for a comparison of delivered payload and tunnel speeds across all eight settings.

On the S3 N16R8 with v6.31 or later, use the direct base dashboard and choose **Rovers & caster → Link mode → Maximum Wi-Fi rate → Save maximum**. On Windows with the base attached and direct Wi-Fi active, use **Wi-Fi maximum**. The base USB console also accepts `wifimax 0`, `wifimax 54` and `wifimax 11`.

| Selection | Modes offered by the base access point | When to use it |
| --- | --- | --- |
| Auto (default) | 802.11b/g/n | Normal operation and a baseline walk |
| 54 Mbps | 802.11b/g | Compare range without 802.11n |
| 11 Mbps | 802.11b | Compare the legacy rates with ESP-NOW |

These are ceilings on both directions of the radio link. Wi-Fi still adapts to reception. Actual delivered speeds depend on packet sizes, retries, encryption, processing and the number of rovers. The [ESP-IDF protocol settings](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/api-guides/wifi.html) select a family of rates. The separate IP traffic limit controls the tunnel bandwidth.

* In ESP-NOW mode the base stores the ceiling for the next Wi-Fi connection, including timed comparisons. Home Wi-Fi and the rover hotspot retain their own protocol settings.
* On a saved Wi-Fi link, finish walks first. Bring every registered rover online. Changing the maximum reconnects clients on the base access point, including any laptop using RangePair-Base. The base saves the new maximum only after fresh replies from all rovers. After 30 seconds without confirmation it restores the previous maximum. If a device cannot join 802.11b, use USB or home Wi-Fi to select Auto.
* Use the same power and traffic load on each walk. Firmware and Windows walk CSVs use `wifi`, `wifi54` and `wifi11`. Android adds `wifi_max_mbps` to the end of the CSV, leaving existing columns and older walks intact. Check the active maximum before recording.

**Compare range without saving** under **Try Wi-Fi without saving**. Choose 1, 5, 30 or 120 minutes. Run a separate walk for each mode along the same path with the same power, channel, antenna orientation, ping interval and traffic. Compare successful round trips and when corrections stop. Wi-Fi uses associated-station RSSI, which is sampled differently from ESP-NOW packet RSSI. A timed test ends on expiry or restart. A rover out of range when you stop early returns on its timer.

**Recovery** • Power loss or lost final messages during a save can leave boards in different modes. Use the USB-to-serial console on each affected board and send `link espnow` to restore ESP-NOW locally. Verify all rovers are back before retrying. On the base, `fleet` shows status, `link wifi` requests saved Wi-Fi and `compare 300` starts a five-minute trial.
