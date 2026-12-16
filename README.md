<h1 align="center">RangePair · RTK corrections and TCP/IP over ESP-NOW</h1>

<p align="center">An ESP32 base sends RTK corrections and routes TCP/IP to field equipment over ESP-NOW. The S3 N16R8 build supports up to four rovers and an optional NTRIP caster.</p>

<p align="center">
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/ci.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/ci.yml/badge.svg?branch=main" alt="Firmware and dashboard builds"></a>
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml/badge.svg?branch=main" alt="Android and Windows builds"></a>
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml/badge.svg?branch=main" alt="Installer and firmware packages"></a>
  <img src="https://img.shields.io/badge/targets-ESP32%20%7C%20S3-107e70" alt="ESP32 and S3">
</p>

<p align="center"><a href="https://wjcloudy.github.io/espnow-rtk-link/">Install from browser</a> · <a href="https://github.com/wjcloudy/espnow-rtk-link/releases/tag/v6.28.0">v6.28 release</a> · <a href="#choose-the-right-update-path">Update a pair</a> · <a href="#configuration-apps">Android and Windows</a> · <a href="#provision-a-new-pair">Build from source</a></p>

The **base** takes RTCM3 corrections from a fixed GNSS receiver. The **rover** delivers them to a mobile receiver over serial or to a local TCP client on port 2101. An optional IPv4 tunnel shares the ESP-NOW radio link, with corrections taking priority.

Use a laptop at the base to open the rover dashboard, or let equipment in the field reach your home network through the base. You can test the radio and tunnel with just two ESP32 boards.

[First connection](#first-connection) · [IP addresses and DHCP](#ip-addresses-and-dhcp) · [Access a rover device from home](#access-a-rover-device-from-home) · [Connection options](#choose-a-connection) · [Receiver wiring](#connect-the-receivers) · [Recovery](#reset-and-recovery)

## Guided setup

**Already have a working pair?** Go to [First connection](#first-connection). For v6.17 networking features, [update both boards](#choose-the-right-update-path) using the original pairing material. Creating a new pair erases settings and changes the pairing keys.

### Install two new boards

1. **Board** — Fit antennas where required, connect both boards with USB data cables and close serial monitors. Open [New pair](https://wjcloudy.github.io/espnow-rtk-link/#setup) in desktop Chrome or Edge. Choose the [hardware profile](#choose-a-platformio-target) matching both modules. On dual-port boards, use **UART**. Check the module label for flash and PSRAM sizes.
2. **Identify** — Select **Identify base** and choose its port. Repeat with **Identify rover** and the other port. Label the boards so you can tell them apart later. Identification leaves flash intact.
3. **Backup** — Select **Create pair and download backup**. Keep the JSON offline and private. Open **Show private login and certificate fingerprint** and note the Wi-Fi details, dashboard login and fingerprint before continuing. The backup contains the keys needed to prepare future updates.
4. **Install** — Confirm that you have saved the backup, then use **Install on base** and **Install on rover**. **Each installation erases the selected board, including settings and walks.** For an existing pair, see [Choose the right update path](#choose-the-right-update-path) instead.

### First connection

1. Power both boards. On a fresh pair the rover hotspot is on, the base waits for the rover, and the IP tunnel and RTCM output are off. Expect **one** hotspot.
2. Join **`RangePair-XXXX`** from a phone or laptop. The final four characters identify your rover. On new pairs created with v6.16 or later, the initial Wi-Fi password is **`RangePair-Setup`**. Stay connected if the device reports no internet.
3. Type **`192.168.4.1`** in a browser. The rover redirects to [HTTPS](https://192.168.4.1/). [Compare the certificate fingerprint](#dashboard-login-and-upgrades) before signing in. The new-pair login is **`admin`** with **`RangePair-Admin`**. Existing pairs keep their own passwords.
4. You can open the dashboard immediately after signing in. The amber warning stays visible while you use public defaults. Select **Change passwords**, choose two different passwords and rejoin Wi-Fi if using it. Keep both boards powered, in range and encrypted so the base can receive the changes.
5. Open **Dashboard**. Check for recent replies from the base. This works without a router, GNSS receiver, app or tunnel. Public app builds are demos. [Paired app builds](#configuration-apps) use your own board credentials.

| What you want to do next | Where to start | How to tell it works |
| --- | --- | --- |
| Walk with the rover | [Range walk](#test-range-and-speed) or [Android map](#map-a-walk-offline-on-android) | Signal readings and sample count update |
| Send corrections | [Wire the receivers](#connect-the-receivers) and set both serial speeds | The rover counts received RTCM frames |
| Open the rover dashboard from the base | In [IP routing](https://192.168.4.1/#tunnel) choose **On → Save on base** on N16R8, or **Start tunnel** on earlier boards. Join `RangePair-Base` with the hotspot password. | [192.168.4.1](https://192.168.4.1/) opens across the radio link |
| Give rover devices home or internet access | [Join base Wi-Fi](#configure-the-base-from-either-end) with the tunnel off. Then start the tunnel. | The uplink changes from **Base only** to **Shared**. Test a known service by IP. |
| Reach a field device from home Wi-Fi | [Set up access from home](#access-a-rover-device-from-home) | Connect to the selected service from a second device on your home network |

![Base and rover connections for RTCM, ESP-NOW, Wi-Fi and USB](docs/connections.svg)

[Board presets](#board-presets) · [Dashboard pages](#web-dashboard) · [S3 USB modes](#s3-usb-modes-and-flashing) · [Bench checks](#bench-checks)

### Check the link and choose a task

On an installed pair, open [Setup wizard](https://192.168.4.1/#setup) from the dashboard or choose **Menu → Setup wizard** on Android. The wizard is optional and can be reopened at any time.

- **Task** — choose **RTK + IP tunnel** for both services, or start with corrections, the tunnel, a range walk or a speed test.
- **Link** — check for a recent base reply. If you have a status LED, try **Blink rover LED**. RTK and tunnelling require encryption.
- **Radio** — keep the current rate or choose a different one. **Apply rate** asks for confirmation. Select **Use this rate after restart** to save it with the current power and ping interval.
- **Review** — check the live rate, channel and encryption, then open the chosen tool. For simultaneous operation choose **Set up both**.

### Run corrections and IP traffic together

![Live diagram showing the base and rover, UARTs, Wi-Fi uplink and tunnel](docs/screens/link.png)

[Preview the phone layout](docs/screens/link-mobile.png) · Tap **Ports** on the base or rover for wiring and network details.

1. Choose **Link → Settings** on Android or [RTK + IP tunnel](https://192.168.4.1/rtk#rtk) in the rover dashboard. From Windows open **Tunnel + OTA → RTK + IP tunnel**.
2. Set **Base RX** and **Rover TX** to their receivers’ serial speeds. Choose **Save on both boards**. Open **Rover output** for TCP-only delivery or USB injection on the rover.
3. For internet access, configure **Base Wi-Fi** before starting the tunnel. You can skip this for local access between the two ends.
4. Open **IP routing** and confirm the tunnel setting. The RTK status and IP status are independent. You can change baud rates with the tunnel running. Use **Radio settings** to change the radio rate while connected. Pause routing before joining another Wi-Fi network.
5. On Android or web, check **Diagram** for the live path and **Statistics** for frame counts and packet drops. **IP bandwidth limit** under the tunnel has its own save button. Corrections retain priority.

On Windows, **Setup wizard** lets you select the base COM port, checks the rover reply and opens the relevant monitor, RTK or tunnel controls. Apply radio changes in **Monitor**.

## IP addresses and DHCP

**Leave clients on automatic addressing (DHCP).** A phone on the rover receives a local address as soon as it joins, even without a home router. When you connect the base to home Wi-Fi, the base gets an extra address. The rover and its clients keep their own subnet.

![Example addressing with a home router, a base laptop and a rover phone on three separate networks](docs/ip-routing.svg)

| Connection | Who assigns the address? | Example client address | Client gateway |
| --- | --- | --- | --- |
| Base joins home Wi-Fi | Home router | `192.168.10.20` on the base’s Wi-Fi station | `192.168.10.1` |
| Laptop joins `RangePair-Base` or uses base USB Ethernet | Base | `192.168.5.2` | `192.168.5.1` |
| Phone or computer joins `RangePair-XXXX` or uses rover USB Ethernet | Rover | `192.168.4.2` | `192.168.4.1` |

The gateway addresses on the two boards are fixed. Client leases can change. Each local network has mask `255.255.255.0` (/24). Keep `.1` for the board and `.254` for the tunnel. The home subnet must avoid both `192.168.4.0/24` and `192.168.5.0/24`. The home addresses above are examples. Find the actual base address under **Diagram → Uplink**.

| Current state | What works |
| --- | --- |
| Tunnel off | Rover clients can open the local dashboard and receive local RTCM. The base can be on home Wi-Fi (**Base only**) without sharing it. |
| Tunnel on, no home Wi-Fi | Base and rover clients can contact the opposite subnet by IPv4 address. Local access works in the field with no router. |
| Tunnel on, base connected (**Shared**) | The same local access plus outbound IPv4 from the rover through the base. Saved port forwards can accept connections from the base’s home subnet. |

For example, a rover phone at `192.168.4.2` can open a home service at `192.168.10.50`. The base translates the source address and port ([ESP lwIP NAT](https://github.com/espressif/esp-lwip/blob/2.1.3-esp/src/core/ipv4/ip4_napt.c)), so that service sees the base at `192.168.10.20`. Replies return over ESP-NOW automatically. The home router needs no route to `192.168.4.x` for this. The base hotspot is intended for traffic to the rover. Sharing applies to traffic arriving over the radio from the rover.

**Will devices show up on my home LAN?** Only the base gets a lease there. RangePair routes IPv4 packets. It does not bridge Ethernet, relay home DHCP, carry IPv6 or repeat broadcast and multicast discovery such as mDNS. Use numeric addresses first. The rover has no DNS proxy. With sharing active, the USB Ethernet DHCP server passes the base’s DNS server to clients. The Wi-Fi hotspot uses its own DHCP defaults. If numeric IPs work but names fail, configure a reachable DNS resolver on the client, such as your home router if it serves DNS. A phone may prefer mobile data and a laptop may prefer another gateway. Disable the competing connection for the test.

### Can the rover use home DHCP?

The base connects to the router as an ordinary Wi-Fi station. [Standard three-address Wi-Fi frames](https://help.mikrotik.com/docs/spaces/ROS/pages/122388518/Wireless%20Station%20Modes) cannot preserve the individual Ethernet source addresses of multiple devices behind that station. A true transparent bridge would need a compatible uplink at both ends, such as a wired bridge or four-address Wi-Fi. An IPv4 proxy could relay DHCP and answer ARP for rover clients, but it would have different broadcast and discovery behaviour. RangePair does not implement either mode. For access without router changes, use the base hotspot directly or forward selected ports.

## Switch dashboards and save routing

On S3 N16R8 pairs running v6.28 or later, open the **Base** or **Rover** menu at the top of a dashboard page. The menu marks the current board. Selecting the other one opens the same page there. The browser may ask for the login again. Check the certificate for each address.

| Connected network | Base dashboard | Rover dashboard |
| --- | --- | --- |
| Home Wi-Fi | Base’s home IP with home access enabled | Same IP with the saved HTTPS forwarding port and the tunnel active |
| Rover hotspot or USB Ethernet | [192.168.5.1](https://192.168.5.1/) through the tunnel | [192.168.4.1](https://192.168.4.1/) directly |
| Base USB Ethernet or running base hotspot | [192.168.5.1](https://192.168.5.1/) directly | [192.168.4.1](https://192.168.4.1/) through the tunnel |

The switcher shows **Unavailable** when the required path is missing. The base hotspot is created by the tunnel in Wi-Fi mode. Base USB Ethernet can serve the local page independently. Local access uses the pair login. Home access requires separate opt-in. Change passwords on the rover.

**IP routing → On → Save on base** remembers the choice on the base. The rover can request it over encrypted ESP-NOW. After either end restarts or the radio link recovers, the base requests a new tunnel lease. **Off → Save on base** disables reconnect. Both changes ask for confirmation. New pairs start with routing off.

**Pause for 5 minutes** keeps the saved setting. Use it from a direct connection before a speed test or firmware transfer. A paused tunnel resumes after the test or update, on restart, or when the pause expires and the link is idle. **Resume now** ends a pause early. A forwarded page shows a link to the local dashboard for changes that would disconnect it. On Windows use **Tunnel + OTA**. The N16R8 serial commands are `tunnel enable`, `tunnel disable`, `tunnel pause` and `tunnel resume`. Older profiles retain session controls.

### Multiple rovers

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

**Add a receiver**

1. Upgrade the original N16R8 pair together. Keep its private JSON. Leave encryption on. On the base, select **Rovers & caster**. Use the direct base dashboard for changes.
2. In the matching browser installer, open **Set up your pair → Add a rover**. Select the original private backup, choose slot 2, 3 or 4, and connect only the new board's USB-to-serial port. The installer identifies its station MAC, derives independent radio keys locally, and generates a separate dashboard identity. Save the new JSON. Install on that rover only.
3. In **IP routing** pause the tunnel. In **Rovers & caster → Rovers → Add or change a rover** select the same slot and enter its station MAC. Optionally set a unique home HTTPS port. This exposes the new rover login to the home subnet when sharing is active. Set a private dashboard password on that rover before enabling forwarding. Saving restarts the base. Renew the USB Ethernet lease to get the extra subnet routes.
4. Check online status, RSSI, acknowledgements and drop counters for each rover. Choose **IP routing → On → Save on base**. Each rover network serves its own DHCP leases. Avoid overlaps with the home LAN. Field networks use 192.168.4.0/24 through 192.168.8.0/24. Direct Wi-Fi with USB Ethernet reserves 192.168.253.0/24.
5. Configure the common UART rates on the base. Choose the GPS output and pin mapping locally at each rover. Check an actual correction count at each receiver before relying on the link. Turn off the tunnel to test RTCM alone.

**Choose how to deliver corrections on ESP-NOW**

From v6.30, **Rovers & caster → Rovers → Correction delivery** defaults to **Shared encrypted broadcast**. With at least two synchronized rovers including the primary, the base sends each RTCM fragment once. It first gives each ready rover a temporary group key over that rover's encrypted connection and waits for key acknowledgements. It falls back to individual delivery while waiting or when shared delivery is unavailable. Check the delivery status and each rover's correction counters.

[ESP-NOW has no native encrypted broadcast](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/network/esp_now.html). RangePair protects shared correction and test frames with AES-256-GCM. Trust everyone with access to a group receiver, since a group key holder could also generate valid correction packets. IP traffic, commands and updates keep their separate per-rover keys. Keep each private backup.

Broadcast saves airtime, especially at LR250. It has no per-rover radio acknowledgement or retry. A lost fragment costs that rover the whole RTCM frame. Choose **Individual encrypted delivery** to favor retries near the range limit. Direct Wi-Fi always uses separate encrypted connections.

**Sharing bandwidth and managing rovers**

All rovers follow the base radio settings and global routing preference. Each has separate IP reassembly, send queues and correction deadlines. The scheduler rotates between active peers, gives corrections priority and discards correction frames older than 1.5 seconds. The configured IP limit is shared. A weak peer consumes airtime even with separate queues. More rovers reduce the available IP throughput, particularly at LR250. Under **Base Wi-Fi**, forward TCP or UDP to a registered rover device using its full IP, such as 192.168.6.20 for rover 2. Remove its rules before replacing or deleting that rover. The primary pair retains radio negotiation, remote control and coordinated OTA. Additional rovers have independent dashboard forwarding and use their own local update file or USB. The paired phone and Windows apps still target the primary pair. Use a browser for fleet settings. Removing a slot revokes that board's access. Factory reset of the base clears its roster.

### Where to find RTCM settings

Open **Network → Link & corrections** in the web dashboard or tap **Link** on Android. **Diagram** opens first. On phones, tap a board to expand its ports. Desktop starts with both boards expanded. **Settings** controls the correction stream, **Diagram** shows the path through the radio, and **Statistics** shows delivery and errors. Bookmarks to `/rtk` still open this page. From v6.32, the menu and stylesheet travel with the page so they load together over a weak radio link.

### MowgliNext NTRIP caster

Select **Link & corrections → Settings** and set the input baud for the fixed receiver wired to base RX (default GPIO16, shared ground). Configure the receiver to produce RTCM3 with station position and observations. Then open **Rovers & caster → Caster**, set a mountpoint and a dedicated username and password, and choose **Enable and save**. The caster starts disabled. It distributes valid UART frames to up to four simultaneous clients. It excludes simulation packets and requires no external caster.

| MowgliNext NTRIP setting | Value |
| --- | --- |
| Server on a rover LAN | 192.168.5.1 with IP routing on |
| Server on the home network | Base's home Wi-Fi address |
| Port and transport | TCP 2101, TLS off |
| Mountpoint | RTCM by default, case sensitive |
| Credentials | Dedicated caster username and password |

NTRIP v1 and v2 clients can request the source table at `/`. The stream requires Basic authentication. Use trusted LANs only. NTRIP Basic sends reusable credentials over plain TCP. Do not forward this service from the internet. A stalled client is disconnected to protect radio delivery. The rover's local raw TCP server on 2101 is a separate service. Use either NTRIP injection or direct rover serial injection for each GNSS receiver. Using both for the same receiver duplicates the corrections and consumes additional bandwidth.

### Choose ESP-NOW or direct Wi-Fi

On S3 N16R8 from v6.30, the saved link mode controls the radio between the boards. **IP routing** separately controls whether devices on their LANs can reach across that link. Leave routing off for corrections alone. The optional base NTRIP caster can run in either mode.

1. Update the base and every registered rover to v6.31 while still on encrypted ESP-NOW. Power them all nearby. Open **Rovers & caster → Link mode** on the direct base dashboard.
2. Choose **Direct Wi-Fi** or **ESP-NOW** and press **Save link mode**. Confirm the change. Connections may drop briefly. Allow about a minute for all boards to verify the new link. Check the saved mode and each rover's status.
3. The base waits for every registered rover to join before telling the rovers to save Wi-Fi. It saves its own setting after their confirmations. If the initial join fails the boards return to ESP-NOW. Once saved, Wi-Fi reconnects after restarts and temporary signal loss. Bring all rovers online before switching back.

In direct Wi-Fi the base hosts a WPA2 access point. Each rover connects directly to the base and still serves its own hotspot or USB Ethernet. With base USB Ethernet, the link uses a private network at 192.168.253.0/24. With the base hotspot, the link shares RangePair-Base at 192.168.5.1. Set a private hotspot password first. The base can also join home Wi-Fi on the same 2.4 GHz channel.

Authenticated UDP carries RTCM, pings, control messages and routed IP packets. The separate LANs, DHCP, NAT and port forwarding still apply. The boards select the Wi-Fi data rate up to the configured maximum. Fixed rates including LR250 and LR500 apply only on ESP-NOW. Return to ESP-NOW before editing the roster, encryption, base LAN mode or hotspot credentials. Pause IP routing for paired updates and use a direct connection. Finish any timed comparison first.

#### Set the maximum direct Wi-Fi rate

On the S3 N16R8 with v6.31, use the direct base dashboard and choose **Rovers & caster → Link mode → Maximum Wi-Fi rate → Save maximum**. On Windows with the base attached and direct Wi-Fi active, use **Wi-Fi maximum**. The base USB console also accepts `wifimax 0`, `wifimax 54` and `wifimax 11`.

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

## S3 base dashboard on home Wi-Fi

The S3 base can host its own dashboard. From v6.26 the N16R8 with working PSRAM serves the same pages as the rover, including setup, the live diagram, radio, tunnel, GPS, pins, LEDs, diagnostics and firmware. Other S3 builds have a compact control page. Home access runs independently of the tunnel, accepts clients on the home subnet and is off by default.

1. Save a trusted router in **Base Wi-Fi**. Change the public default passwords on the rover and let the boards synchronise over encrypted ESP-NOW.
2. Connect to the S3 base serial console at 115200 baud. Send `homeweb on`. The base remembers the choice for this Wi-Fi network. Send `homeweb off` to disable it. A saved forwarding rule is a separate setting.
3. Use the base address shown under **Base Wi-Fi**, for example `https://192.168.10.20/`. Include `https://`. Check the pair’s certificate fingerprint before entering the same admin login as on the rover. A browser may warn because this address was assigned by your router.
4. **Radio settings** sets the data rate, transmit power limit and ping interval. These sync over ESP-NOW with or without the IP tunnel. From v6.24 both boards can keep the tunnel up during a trial. Four missed pings restore the previous radio settings. With home Wi-Fi connected, the router controls the channel. Without an uplink, the N16R8 rover can pause the tunnel for a manual channel change and request it again after the pair confirms a link. Stop the tunnel before disabling encryption. An unencrypted link cannot carry the tunnel.
5. **Wireless update** accepts the private `.rpu` for this pair. Pause the tunnel on the base page and choose **Base only**, **Rover only** or **Both**. The base receives the file over Wi-Fi. With **Both**, it sends the update to the rover over ESP-NOW and verifies the rover restart before updating itself. Keep power connected. Restart the tunnel here when the boards have rejoined.

| Example URL | Served by | Available when |
| --- | --- | --- |
| `https://192.168.10.20/` | S3 base on home Wi-Fi | Direct base page enabled, even with the tunnel off |
| `https://192.168.10.20:8443/` | Rover through the base | TCP 8443 forwarded to rover 443, tunnel and sharing active |
| `https://192.168.4.1/` | Rover on local Ethernet or hotspot | Local control works without the tunnel |

The base and rover share credentials. Change passwords on the rover. The N16R8 base serves pages from local flash. Each ping reply adds eight bytes for the rover version, PWM level, USB and walk status. Existing encrypted telemetry carries GPS, RGB, port and correction counters. Each board keeps its own walk log. Export the CSV from the board that started it. Phone GPS and maps stay on Android. Stopping the tunnel closes the forwarded session. If the router changes the base IP, use its new address for both home URLs.

## Access a rover device from home

**From `RangePair-Base` or base USB Ethernet**, start the tunnel and go directly to the device IP and service port, for example `http://192.168.4.20:80/`. Use [192.168.4.1](https://192.168.4.1/) for RangePair itself. The base’s home Wi-Fi address and port forwarding are unnecessary on this path.

**From home Wi-Fi or wired home LAN**, use the base’s home address and a forwarded port. Forwarding is off by default. Upgrade both boards to v6.17 or later.

1. Put the field device on the rover network and verify its service from a second rover client. Check its IP in the device’s own network settings. Use a stable, unused address outside the DHCP pool for long-term use and set its gateway to `192.168.4.1`. A reassigned lease could send traffic to the wrong device.
2. Stop the tunnel, [join the base to home Wi-Fi](#configure-the-base-from-either-end) and note the base’s home address. A DHCP reservation for the base keeps this address predictable.
3. On the rover network open [Base Wi-Fi](https://192.168.4.1/rtk#wifi) → **Port forwarding** in the browser, or **Menu → Base Wi-Fi → Port forwarding** in Android. With Windows and base USB, open **Tunnel + OTA → Wi-Fi uplink → Port forwarding**.
4. Pick one of four slots. For a field web server choose **TCP**, base port **8080**, device IP **192.168.4.20** and device port **80**. Choose **Save rule** and wait for confirmation. To forward a UDP service, select **UDP** and the ports that application uses.
5. Start the tunnel. Check **Shared** on the diagram and **Active** beside the rule. On a computer on the same subnet as the base’s home address, open `http://192.168.10.20:8080/` using the actual base IP. There is no need to open a port on the home router.

| Example | Connect from home | Destination on the rover side |
| --- | --- | --- |
| Rover dashboard | HTTPS `192.168.10.20:8443` | TCP `192.168.4.1:443` |
| Web server on a field computer | TCP `192.168.10.20:8080` | `192.168.4.20:80` |
| UDP telemetry endpoint | UDP `192.168.10.20:6000` | `192.168.4.20:5000` |

For the **rover dashboard**, use v6.22 or newer on both ends. Choose **TCP**, enter **8443**, **192.168.4.1** and **443**, then start the tunnel. Open HTTPS on the base’s home address and port 8443. The live diagram shows the home URL when the rule is active. The browser still talks to the rover. Stopping the tunnel or losing the radio link interrupts that session. Use the rover network or the base console to make changes to the uplink.

Only forward services you trust. **Any device on the same home subnet can use an active rule.** Forwarding adds no login or application encryption. The base port can be 1024–49151 except 5090. For each protocol, use each base port and destination IP/port combination once. The rover board itself only accepts a rule for TCP 443. Its certificate identifies the rover address, so a browser opening the base IP may warn about a name mismatch. Verify the fingerprint or use the direct dashboard path. Port 2101 is for local rover clients.

Stop the tunnel to suspend forwarding immediately. Choose **Remove rule** to delete a saved entry. Rules survive restarts with the saved network and resume when the tunnel and uplink are both active. Recheck the base address if its lease changes. Forgetting the network or saving a different SSID clears the rules.

### Check one hop at a time

1. On the rover network, check for a `192.168.4.x` lease and open [the dashboard](https://192.168.4.1/).
2. Start the tunnel. On Android use **Menu → Tunnel & IP tests → Check both IPs**, then TCP or UDP echo to `192.168.5.1:5090`. This tests the radio path independently of home Wi-Fi.
3. For outbound sharing, verify **Shared** and open a known service on the home LAN by its numeric IP. Then test DNS. Guest Wi-Fi isolation or a device firewall may block access.
4. For inbound access, first test the service on the rover network. Then use a **different** home client and the displayed base IP and port. Check that the device still owns the configured IP and uses the rover as its gateway.

## Choose a connection

### At the base

| Connect using | Why use it | What it needs |
| --- | --- | --- |
| USB serial | Run the Windows app, inspect radio statistics, configure either board or flash the base | A data cable and the base COM port. Console at 115200 baud. Use the UART bridge for flashing. |
| `RangePair-Base` hotspot | Access the rover's HTTPS dashboard from a laptop at the fixed end | Start the encrypted tunnel with the rover dashboard or base USB first. In Wi-Fi mode the base starts this hotspot for the tunnel. Join it with the pair hotspot password and browse to **192.168.4.1**, across the link. |
| Native USB Ethernet on S3 | Give the base laptop a wired route to the rover | Select Ethernet on the base and use the native USB port with an NCM-capable host. Check for a 192.168.5.x lease. Start the tunnel for remote access. |
| Base joins a router | Give devices at the rover outbound IPv4 access to home services or the internet | Configure [Base Wi-Fi](#configure-the-base-from-either-end) with the tunnel off, then start it. Requires a compatible 2.4 GHz network on the pair's channel and an upstream route. Works with either local interface. |
| Receiver UART | Read corrections at their source | Fixed receiver TX to base RX. Enable RTCM3 output and select the matching **Base RX** speed. Add the return wire for receiver commands. |

The base address **192.168.5.1** is the local gateway. Its [recovery page](https://192.168.5.1/) runs only in [setup mode](#reset-and-recovery), which uses the same hotspot name. From v6.28 the N16R8 also serves the base dashboard here when the base local network is active. Joining a home router provides outbound sharing through NAT. For connections initiated from home, see [Access a rover device from home](#access-a-rover-device-from-home).

### At the rover

| Connect using | Why use it | What it needs |
| --- | --- | --- |
| Rover hotspot | Manage both boards, use Android GPS mapping or read local corrections | Stay connected even when the phone reports no internet. Open **192.168.4.1**. No tunnel required for local control. |
| Native USB Ethernet on S3 | Give a rover computer a wired dashboard, RTCM and IP connection | Native USB cable, NCM support and Ethernet selected on the rover. Check for a 192.168.4.x lease. The local hotspot is replaced. |
| USB serial | Run a local console, flash the board or use Android without Wi-Fi | Use a data cable and a USB host phone. The S3 app supports CH343 and native CDC. The classic app supports the rover’s CP210x. IP tests require a network connection. |
| Receiver UART | Inject corrections directly into the mobile receiver | Rover TX to receiver RX at **Rover TX** speed. Add receiver TX to rover RX for replies, GGA fix and satellite status. Match each receiver separately. |
| Raw TCP port 2101 | Let software read RTCM without a serial cable | Enable the correction link and connect one local 192.168.4.x client to `192.168.4.1:2101`. The stream is read-only. Choose **TCP only** to silence GPS serial output. |
| USB ↔ GPS with RTCM | Exchange host commands and GPS replies while injecting corrections | Enable both receiver wires, corrections and the [temporary bridge](#rover-destinations). Use native CDC on S3. The serial console pauses, so keep Wi-Fi or Ethernet for control. |

### Which features can run together?

- **RTCM only** uses the encrypted ESP-NOW link and the receiver wires. You can switch the IP tunnel off independently.
- **RTCM and IP** share one radio. In **Link → Settings**, save the receiver speeds and start the tunnel. Corrections get priority. The tunnel needs encryption and a rover hotspot or USB Ethernet. It can run without a router.
- **Mixed connections** work per end. For example, a laptop can join the base hotspot while a rover computer uses S3 USB Ethernet. Each board offers one local network at a time. USB serial stays available alongside either choice.
- **Test one hop at a time.** From the rover network, check HTTPS on 192.168.4.1, then TCP or UDP echo on 192.168.5.1 port 5090 with the tunnel running. Finally test a known LAN service by IP. Use separate hosts or check [host routes](#s3-usb-modes-and-flashing) if another connection takes priority.

## Web dashboard

Open the dashboard directly over the rover hotspot or S3 USB Ethernet. With the tunnel active, you can also view it from the base’s local network. To change the base Wi-Fi settings through the dashboard, connect directly to the rover.

| Task | Where to go |
| --- | --- |
| Check signal, latency and replies | [Dashboard](https://192.168.4.1/#live) |
| Record pings without phone GPS | [Range walk](https://192.168.4.1/#walk) or Android → Rover walk |
| Log position, signal and distance | [Android → Map](#map-a-walk-offline-on-android) |
| Measure ESP-NOW payload throughput | [Speed test](https://192.168.4.1/#speed) |
| View both ends and set serial speeds | [RTK + IP tunnel](https://192.168.4.1/rtk#rtk) → Setup |
| Connect the base to a router | [Base Wi-Fi](https://192.168.4.1/rtk#wifi) |
| Set dashboard and hotspot passwords | [Manage passwords](https://192.168.4.1/access) |
| Reach a rover device from home | [Base Wi-Fi → Port forwarding](#access-a-rover-device-from-home) |
| Manage the rover’s local Wi-Fi | [Rover hotspot](https://192.168.4.1/#hotspot) |
| Route traffic between networks | [RTK + IP tunnel](https://192.168.4.1/rtk#rtk) |
| Change rate, power, channel or encryption | [Radio settings](https://192.168.4.1/#radio) |
| Preview commands for an RTK1010 or UM960 | [GPS receiver](https://192.168.4.1/rtk#receiver) |
| Select GPS and LED pins or enable S3 Ethernet | [Pins & USB](https://192.168.4.1/rtk#pins) |
| Set RGB, blink patterns or brightness | [Status LEDs](https://192.168.4.1/rtk#indicators), [PWM brightness](https://192.168.4.1/#light) or [Diagnostics](https://192.168.4.1/#diagnose) |
| Install a prepared package | [Firmware](https://192.168.4.1/#update) |

The dashboard shows signal strength in both directions, round-trip time and the percentage of confirmed pings. Both screenshots use simulated data.

![RangePair dashboard with simulated signal readings, reply rate and round-trip time](docs/screens/signal.png)

### Test range and speed

You can test the radio link with just the two ESP32 boards before connecting GNSS receivers. The base (also called the master) sends regular pings and the rover replies.

For a first walk, leave the base stationary and choose **Range walk → Start walk**. Use **Mark point** at landmarks. Select **Finish walk** and **Download walk CSV** before restarting or starting another walk. The rover keeps the most recent 1,024 samples in RAM. The optional external LEDs flash on successful pings. Set their brightness under **PWM brightness**.

For a raw radio test, stop walks and the tunnel, switch off RTCM, then set the duration and packet size in **Speed test**. Pings pause during a transfer. Compare delivered kilobits per second and packet loss at the same locations. Try **LR 250 kbps** for distance and a faster mode at short range.

Finish any rover walk before enabling the tunnel. To measure raw ESP-NOW throughput, pause RTCM first. For routed throughput, start **IP tunnel**, then use **TCP echo** or **UDP echo** in Android **Link → IP tests** or Windows **Tunnel + OTA**. These five-second checks use 480-byte messages. [Check both networks](#configure-the-base-from-either-end) before interpreting the results.

## Browser setup and updates

The [hosted installer](https://wjcloudy.github.io/espnow-rtk-link/) serves the latest successful installer build from the main branch. [Tagged releases](https://github.com/wjcloudy/espnow-rtk-link/releases) provide a fixed version. The firmware templates need your pair identity before they can run. Keep generated images, app packages and backups private.

### Check GitHub from either N16R8 dashboard

Open **Firmware → GitHub releases → Check now** on a device with internet. Optionally enable daily checks in this browser while the dashboard is open. The browser checks the latest stable release against the published board template. Checks send no pair credentials to GitHub. If the release and the installer differ, wait for publishing to finish.

Select your original private JSON backup from the browser installer. The page checks the downloaded template and compares the reconstructed identity with the board. It builds the private update locally. The JSON stays in the browser. Source-provisioned pairs should use a private package instead.

Choose one board or both and confirm. **Both** updates the opposite board first and verifies it after restart before updating the board serving the page. Use the direct base page or connect locally at the rover. Keep the pair close together with stable power. Export walks and stop the tunnel before installing. A forwarded dashboard disappears when the tunnel stops. A purple flash indicates an active wireless update. **Stop transfer** is available during relay. A relay without forward progress stops after 45 seconds. Reconnect and verify both versions before starting the tunnel again.

### Choose the right update path

**N16R8 upgrade from v6.24 or earlier** — Install [v6.25.0](https://github.com/wjcloudy/espnow-rtk-link/releases/tag/v6.25.0) on both boards first. Use the tagged installer ZIP with the original pair backup to prepare that version. This one-time step enables the larger OTA slots already on the 16 MB profile. Then install v6.26 or newer. A fresh USB installation can go directly to the current version.

| Existing installation | What to use |
| --- | --- |
| Both boards on v6.10 or later | Load the original browser JSON backup. Leave the legacy option clear. The installer uses the existing pair secret. |
| v6.9 or earlier with supported wireless updates | Load the original backup with its signing key and select **Updating a board still on v6.9 or earlier** for this transition. Use the file route for a v6.8 rover. |
| Provisioned from source | Restore the original private headers and [build the update locally](#build-an-update-for-a-source-provisioned-pair). |
| Changing hardware profiles, including an older S3 Ethernet-only profile | Export walks and settings, then reinstall over USB with the matching profile. |

### Update an existing pair

1. While online, open [Update a pair](https://wjcloudy.github.io/espnow-rtk-link/#update). Choose the private JSON backup and check the displayed version. The browser verifies the template digest and prepares the package locally. **Check for updates** refreshes the build.
2. Keep the installer tab open, join the rover hotspot and choose **Open rover**. Verify the certificate and log in. The two tabs transfer the encrypted package. Automatic handoff requires the hosted installer and a rover running v6.9 or later.
3. In **Firmware**, choose **Rover only**, **Base over ESP-NOW** or **Both boards**. Export walks, stop tests and the tunnel, and keep both boards powered. Updating the base requires a live encrypted link. With **Both boards**, the base restarts and verifies its image before the rover installs locally.
4. Confirm the update. Reconnect after restart, check the reported version and confirm that pings resume.

If handoff is unavailable, use **Download update** while online. Select the private `.rpu` file in **Firmware** on the rover, or **Menu → Firmware → Choose a private .rpu file** on Android. The Android app also offers the firmware bundled for its own board target. The file contains pair credentials.

### Copy firmware between boards

Windows **Tunnel + OTA → Rover firmware** offers a choice of ESP-NOW or hotspot. **ESP-NOW** uses the USB-connected base as the source, even when the rover hotspot is off. **Hotspot** uses a direct Wi-Fi connection from the base. This option requires the rover hotspot on and the base uplink off. The Windows build must contain the manifest for the exact firmware running on the base. **GitHub updates** opens the online installer for a newer build.

For v6.9 and later, the USB command `relay confirm <manifest-hex>` on either board sends its verified running image to the other board over ESP-NOW. Supply the matching 108-byte `.sig` as 216 hexadecimal characters. Keep the encrypted link active and stop the tunnel, walks and tests first. Check the destination version and resumed pings after reboot.

### Pair authentication

Starting with v6.10, updates use HMAC-SHA256 with the existing pair secret. There is no separate firmware signing key to create or store. Both boards check the target, revision and firmware digest. Anyone with the pairing secret can prepare firmware, so protect the backup, trust the build source and keep customised images private.

### Use the installer offline

To use a tagged installer offline, extract `RangePair-installer.zip`, open a terminal in the folder containing `index.html` and run `python -m http.server 8000 --bind 127.0.0.1`. Open [localhost](http://localhost:8000/) in Chrome or Edge. Use **Download update** and the rover’s file picker for wireless updates. The JavaScript and all three hardware templates are included. To generate a single offline HTML file after building the installer and packing all three templates, run `python tools/offline.py dist/templates RangePair-Installer.html --all`.

## Board presets

First select the [correct flash target](#choose-a-platformio-target) for the chip and memory. The wiring preset is a separate, reversible setting. It does not change the firmware target, USB mode, network credentials, receiver baud rates or LED brightness.

1. With v6.15 or later on both ends and ESP-NOW encryption enabled, stop USB injection and turn corrections off under **Link → Settings**. Leave both boards powered and in range.
2. Open **Hardware → Pins & USB** in the browser, **Menu → Pins & USB** on Android or **Tunnel + OTA → RTK + IP tunnel → GPS receiver & pins** on Windows.
3. Choose the **base** or **rover**. Only presets for that board family appear. Check the GPIO preview, choose **Apply preset** and confirm. Repeat for the other board if needed. Select **Custom pins** for different wiring.
4. Use **Status LEDs → Test saved LEDs** to check the pixel and indicator. Power off before changing wires. Restore the receiver speeds in **Link → Settings** afterwards.

| Preset | GPS RX | GPS TX | Single LED | Addressable RGB |
| --- | ---: | ---: | ---: | --- |
| WROOM-32U | 16 | 17 | 2 | Disabled |
| DUBEUYEW S3 N16R8 | 16 | 17 | 2 | GPIO 48 |
| S3 DevKitC v1.1 | 16 | 17 | 2 | GPIO 38 |
| S3 without a pixel | 16 | 17 | 2 | Disabled |

The numbers are ESP GPIOs. The single LED flashes on confirmed pings. An external LED is optional. The S3 pixel presets select GRB and signal strength. If the physical revision differs, verify the data pin before applying. Saved custom wiring survives an update. If the new pixel pin already drives PWM, move PWM first. If RGB occupies GPIO 2, disable the pixel before applying a preset.

## GPS receiver and pin assignments

Select **GPS receiver** in the web menu or **Menu → GPS receiver** on Android. On Windows open **Tunnel + OTA → RTK + IP tunnel → GPS receiver & pins**. Choose base or rover, receiver model and current baud. Check the command preview and destination, then choose **Review and send**. **Pins & USB** controls GPS RX, GPS TX and the PWM LED separately on each board. Disable corrections before editing pins. Physical BOOT, serial console, USB and memory pins are reserved. Use the available pins for the selected module and avoid other attached hardware.

Connect ESP TX to receiver RX as well as receiver TX to ESP RX for commands and replies. Select the correct current baud when corrections are off. An active stream uses its configured baud. Stop USB injection before sending. The paired control path authenticates requests, rejects stale requests and reports UART delivery separately from the first matching reply. A receiver may ignore a command. Verify the actual receiver state before relying on it.

The [RTK1010 presets](https://github.com/wjcloudy/rtk1010-router) cover queries, fix and output rates, role and correction source. No power-cycle or factory reset is issued. [Unicore N4 commands](https://en.unicore.com/uploads/file/20241219/Unicore_Reference_Commands_Manual_For_N4_High_Precision_Products_V2_EN_R1.4.pdf) include mode, RTCM message selection, COM port baud and explicit save. Supported commands vary by module and firmware. Changing a receiver baud may require updating the matching ESP serial speed. Averaging a base position starts a new local reference and does not provide a surveyed position.

## Status LEDs

Choose **Menu → Status LEDs** on Android, **Hardware → Status LEDs** in the [web dashboard](https://192.168.4.1/rtk#indicators), or **LEDs** on Windows. Select **Base** or **Rover**. Each board saves its own settings. The two indicators can run different modes simultaneously. Use v6.14 on both boards, enable ESP-NOW encryption and exit USB injection to edit settings.

- **Single LED** defaults to GPIO 2 and blinks on confirmed pings. Change its pin in **Pins & USB**. **PWM brightness** retains the paired brightness control and the rover override. Use a series resistor with an external LED.
- **Addressable RGB pixel** uses the ESP32 RMT peripheral for one WS2812-compatible LED. The S3 N16R8 profile starts with signal strength, GPIO 48, GRB and 5% brightness. Other profiles start with no pixel. Check your board before enabling a pin. [Espressif's DevKitC-1 revisions](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) use GPIO 48 or 38. Third-party boards can differ. Choose **No RGB pixel** to release the pin.
- **Flash over colour** adds an independent 90 ms white flash (cyan over white). Choose **Confirmed ping** for a heartbeat, **Packet received** for all accepted ESP-NOW traffic including telemetry, or **Off**. At most four flashes per second leave the underlying colour visible. Set **Base brightness** and **Flash brightness** separately in 0.1% steps. The new N16R8 default is a 5% ping flash. Existing saved LED settings keep the overlay off until you enable it.
- **Colour order** supports GRB, RGB, RBG, GBR, BRG and BGR. Use the test sequence to identify the correct order for each board.
- **Save** on the selected board, then choose **Test saved LEDs**. For three seconds the PWM LED lights and the pixel cycles red, green and blue. If red and green are swapped, change GRB to RGB. Zero brightness disables that layer. Power and USB activity LEDs are wired to hardware.

| Mode | RGB indication | Single LED |
| --- | --- | --- |
| Confirmed ping | Green blink | One blink per reply |
| Signal strength | Blends from red at −95 through yellow at −75 to green at −55 dBm. Dark after lost pings. Wireless updates override RGB with a 5 Hz purple flash at the configured brightness | 1, 2 or 3 flashes |
| Operating mode | White link only, green RTK serial enabled, blue IP tunnel, cyan both, purple busy, red link lost | 1 link only or lost, 2 tunnel, 3 RTK or both, steady while busy |
| RTCM freshness | Green under 2 seconds, amber from 2 to under 5, red waiting or stale, dark when disabled | 3 fresh, 2 ageing, 1 stale |
| GPS fix | Green RTK fixed, amber float, blue standard or differential, red no fix or other quality | 3 fixed, 2 float, 1 other |
| GPS satellites | Satellites used by the receiver. Red below 6, amber 6–11, green 12 or more | 1, 2 or 3 flashes |
| RTCM satellites | Satellites in the most recent MSM message for a single constellation, same colour thresholds | 1, 2 or 3 flashes |
| Tunnel traffic | Blue pulses on IP traffic | Blink with traffic |
| Off | Dark | Dark |

Flash groups repeat every two seconds. Signal strength uses the selected board's last confirmed inbound ping or reply. RTCM freshness counts real, CRC-checked corrections only. Simulated frames do not light it. The base measures input and the rover measures reassembled frames. These indicators cannot confirm that the receiver has applied corrections.

For GPS modes, enable serial in **Link → Settings** and wire receiver TX to the selected board's RX. Enable NMEA GGA output at the configured speed. RangePair checks the sentence checksum and extracts only quality and satellites used. GPS and MSM readings turn dark after five seconds without valid data. A corrections-only wire to receiver RX cannot provide a GPS fix indication.

## Configuration apps

Android uses the dashboard's light and dark themes. Use the sun or moon in the header to switch. Phones have bottom tabs and a grouped **Menu**. Wider screens show the full navigation on the left. **Menu → Display → Keep screen on** is useful for a walk.

* [Android source](clients/android) includes USB and hotspot control, offline maps, GPS walks, two-point image alignment, signal heatmaps and the firmware installer.
* [Windows source](clients/desktop) includes the USB console, range and speed tests, live RTK status, Wi-Fi settings and the rover updater.
* [Download CI previews](https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml?query=branch%3Amain) from **Artifacts** on a successful run. Sign in to GitHub and choose **RangePair-Android-demo** or **RangePair-Windows-demo**. Extract the ZIP before installing the APK or running the EXE. Artifacts expire after 14 days.

The preview apps use synthetic board addresses and disposable identities. They cannot authenticate to a real pair. The Android preview has a separate package name and an ephemeral signing key. Remove only the previous **RangePair Demo** before installing a newer demo. To control your boards, [build a private copy](#provision-a-new-pair) with their own keys. Keep the Android signing key for in-place upgrades.

### Which connection should I use?

| Task | Connect here | What to expect |
| --- | --- | --- |
| Configure the pair from home | Base dashboard at the base’s home Wi-Fi address | Enable home access first. The base serves its own pages with the tunnel off. A forwarded port on that same IP opens the **rover** and requires the tunnel. |
| Control the rover over a network | Rover hotspot **or** S3 **USB / OTG** in Ethernet mode | Open **https://192.168.4.1/** or use the paired Android app. Ethernet replaces the hotspot. A local Ethernet connection needs no default gateway. |
| Configure or map signal without an IP connection | S3 **USB / UART** (CH343) or **USB / OTG** (CDC) | Use the paired S3 Android app. Serial and Ethernet can share the native port. The phone must support NCM to use Ethernet. |
| Use the Windows app | Base COM port | Use **USB / UART** for the independent console or **USB / OTG** for native serial. The console runs at 115200. |
| Check IPs, run echo tests or update over the air from Android | Rover hotspot or USB Ethernet | Serial alone carries control traffic. Enable the tunnel for cross-link tests. Stop it before updates. Use the browser installer for S3 flashing over USB. |

**S3 phone setup and walks**

1. Install your paired **RangePair S3** APK over the existing S3 app to keep maps and walks. Connect one board using a USB data cable. Allow USB access when Android asks. If already plugged in, tap the connection badge or open **Menu → Connections → Connect serial**.
2. Check the board name and transport in the header. The separate **Confirmed** indicator reports the ESP-NOW link. Base serial control needs N16R8 firmware v6.27 with working PSRAM. Older bases can use the home dashboard if enabled. For the classic ESP32 use the WROOM app and the rover’s CP210x bridge.
3. For a phone GPS survey take the rover and open **Map → Start GPS walk**. The IP tunnel can stay on or off. **Rover walk** and **Base walk** record to the connected board without phone GPS. Stop the tunnel before board walks or raw speed tests. Export board logs before rebooting.
4. If serial is unavailable, check USB host mode and the data cable. Exit USB GPS injection first. If using USB Ethernet, disconnecting serial in the app leaves the network available.

The source build tools create a new identity when you run `tools/provision.py`. They do not import an installer JSON backup. Use the rover web dashboard for a browser-provisioned pair. If you need paired native apps, [provision from source](#provision-a-new-pair) and build the firmware and apps with the same private headers.

### Map a walk offline on Android

1. Open **Map → Layers**. Use the blank GPS plot, **Import MBTiles** for an offline tile pack, or **Add image** for a local overhead image. The public build has no preset location or bundled map.
2. For an image, choose point A and tap the matching landmark on the image. Stand there, select **Use GPS for A**, wait for a fresh fix and choose **Set point A**. Repeat for B at a widely separated landmark. Choose **Save alignment**. You can also enter coordinates manually.
3. Before recording, stand beside the base and choose **Set base → Use phone GPS → Save base**. The app can also use a point on the map or one of the alignment anchors. The base position is locked during a walk.
4. Connect the rover, grant precise location access and select **Start GPS walk**. Wait for a fix before moving. Distance is horizontal separation from the saved master position. Tap a sample to see its recorded signal and distance.
5. In **Layers**, choose **Signal dots**, **Heat + dots** or **Heat only**. The heat layer estimates values from nearby samples within the chosen radius. Gaps beyond that radius stay blank. Open **Walks → Export GPS CSV** to save the data.

Imported maps and phone logs live on the phone. Keep the original imagery and export walks before clearing app data or uninstalling. Use the same Android package and signing key for in-place upgrades.

## Dashboard access and privacy

Never publish a generated app, QR code, firmware image, signing key, map or survey. The firmware and companion packages contain credentials specific to the pair. The sample MACs are synthetic. The hotspot name comes from the rover MAC. Replace the public setup passwords during first login.

### Dashboard login and upgrades

Join the rover hotspot and open [the dashboard](https://192.168.4.1/). Base recovery uses [192.168.5.1](https://192.168.5.1/). Typing just the IP works. Port 80 redirects GET and HEAD to the local HTTPS root. It never asks for credentials or accepts commands. Use HTTPS directly for API requests. A browser may still warn about the self-signed certificate.

| First login | Wi-Fi password | Dashboard user | Dashboard password |
|---|---|---|---|
| New pair created with v6.16 or later | `RangePair-Setup` | `admin` | `RangePair-Admin` |
| Existing pair or restored older backup | Original pair password or your saved replacement | `admin` | Original dashboard password or your saved replacement |

The new defaults are public. Complete setup in a trusted area. The dashboard requires authentication even on USB Ethernet. When replacing the public defaults, choose two different passwords (8–63 printable ASCII characters). To change them later, select **Setup wizard → Set dashboard and hotspot passwords**, **Connections → Manage passwords** or [open password settings](https://192.168.4.1/access). Leave either section blank to keep that password. On Android, join the rover Wi-Fi and use **Menu → Connections → Change passwords**. Finish tests, updates and logging first. With v6.20 on both boards, you can save passwords over the encrypted tunnel. Rejoin after a Wi-Fi change and sign in again after a web password change.

The rover saves the settings locally. Keep both boards powered, in range and encrypted. If either is older than v6.20, turn off the tunnel before changing passwords. The base receives changes over the encrypted radio link outside recovery mode. Until then it retains its previous settings. Both hotspots use the same Wi-Fi password after sync. The home network password is independent. Paired Android and base clients use a separate token over pinned HTTPS. Update them before changing passwords. The initial QR, app login hints and provisioning backup do not track custom passwords.

For a browser install, see **Show private login and certificate fingerprint** in the backup step. For paired apps, find the login and SHA-256 fingerprint under **Menu → Connections → Show private web login** on Android or **Web login** in the Windows hotspot dialog. Verify the entire fingerprint in your browser before accepting the self-signed certificate or entering credentials. If the browser hides it, use the paired app. Close the private browsing session to clear cached credentials. A BOOT reset restores the initial login on that board. Keep the backup private because it contains the pairing keys.

Android and the master relay verify the provisioned certificate before sending credentials, settings or firmware. Windows uses USB for control. The classic ESP32 serves one HTTPS session at a time. A second client can displace an idle connection. The optional raw RTCM subscriber on port 2101 and diagnostic echo on 5090 are separate data services. Keep both LANs private.

For a pre-6.7 source build, restore the original pairing and signing material, generate the missing management header with `python tools/management.py` once and back it up. Upgrade both boards by USB and rebuild the clients together. The older HTTP clients cannot manage the HTTPS dashboard. The Android USB installer checks the paired WROOM identity and the classic partition table before writing. Use wired PlatformIO for different boards or layouts. For a paired wireless update, the new boot must pass local checks and receive authenticated peer traffic within 40 seconds or request rollback. A standalone rover update with no active peer can validate locally. Keep both units powered throughout.

## Choose a PlatformIO target

Starting with v6.32, RangePair supports the original ESP32 and the two S3 profiles below. The C3 build was retired because its OTA slot had less than 1 KiB free. Each chip uses its own firmware. Keep the matching installer and private backup for any older device.

| Environment | Board | GNSS RX / TX | BOOT | Local network |
| --- | --- | --- | --- | --- |
| range (default) | ESP32-WROOM-32U DevKitC | 16 / 17 | 0 | Wi-Fi |
| s3 | ESP32-S3-DevKitC-1, 8 MB | 16 / 17 | 0 | Wi-Fi or USB Ethernet |
| s3-n16r8 | ESP32-S3, 16 MB QIO flash and 8 MB octal PSRAM | 16 / 17 | 0 | Wi-Fi or USB Ethernet |

### S3 USB modes and flashing

On a DUBEUYEW N16R8, with the antenna up and USB sockets facing you, the **left USB / OTG** socket carries USB serial and optional Ethernet on one cable. The **right UART / USB** socket is a separate serial bridge for flashing, recovery and commands. Follow the silkscreen if your revision differs.

| Connection | PC gets | How to reach the dashboard |
| --- | --- | --- |
| Base USB Ethernet | 192.168.5.x via DHCP | Start the tunnel, then open [192.168.4.1](https://192.168.4.1/) |
| Rover USB Ethernet | 192.168.4.x via DHCP | Open [192.168.4.1](https://192.168.4.1/) directly |
| USB serial only | A COM port without an IP address | Join the rover hotspot for the dashboard |
| Home network | The base gets its own router-assigned IP | See **Base Wi-Fi** for that address. Access to rover services requires an appropriate forwarding rule or route. |

The full dashboard runs on the rover. **192.168.5.1** is the base’s local address. It serves a limited Wi-Fi setup page in recovery mode. A home Wi-Fi connection adds another address to the base and leaves both local subnets intact.

The [live diagram](https://192.168.4.1/rtk#diagram) shows one **ESP-NOW** link. The green arrow carries priority RTCM corrections from base to rover. The blue double arrow carries IP traffic both ways on that same radio. The speed next to the channel is the configured radio rate. **To rover** counts received ESP-NOW bytes and **To base** counts acknowledged sends at the rover between samples. These include RangePair headers, authentication and control traffic. They exclude Wi-Fi overhead and are not a measurement of spare capacity. Ping success counts confirmed round trips against expected pings since the pair last started. A failed link clears the live speed readings.

The diagram also shows both USB ports and their modes. Select **Pins & USB** on either board to change its mode. USB host status depends on bus activity. A suspended host can look unplugged. The UART bridge only reports input received within ten seconds.

### Test internet sharing with one USB cable

1. Power the rover through **USB / OTG** with a data cable. The UART cable is optional. Open [192.168.4.1](https://192.168.4.1/) on the connected device. The header identifies the **Rover dashboard**, even when you open it from the base.
2. Check **Base Wi-Fi**. Once connected, start **IP tunnel**. Both functions are needed for internet access. The status strip shows **Base Wi-Fi · Sharing** when the base reports routing enabled. This does not test the provider’s internet service.
3. Leave the cable connected. With v6.21 on both boards the rover briefly reconnects USB Ethernet to refresh DHCP. It advertises gateway `192.168.4.1` and the DNS server learned by the base. With a serial terminal or USB bridge active, renew the lease manually. In Windows run `ipconfig /renew "Ethernet 2"` with the correct adapter name. A new default route can change which connection your PC uses.
4. For a phone test, temporarily turn off Wi-Fi and mobile data. Open a small web page using its name and check the tunnel counters in both directions. Try a known home LAN service by IP to distinguish a DNS issue from a routing issue. Restore the other connections after the test.
5. Unplugging the only cable restarts the rover when power returns. The saved On setting restores routing when the pair reconnects. With session-only routing start it again after boot. Leave it off for standalone RTCM, local configuration and range walks. An isolated USB link deliberately has no default gateway.

Choose an image for the chip and flash layout. The 16 MB S3 build also enables octal PSRAM. Base and rover use the same image. Switching between Wi-Fi and Ethernet needs a restart, with no change of firmware.

- The default is Wi-Fi plus native USB serial (CDC). Under **Pins & USB** on the web or **Menu → Pins & USB** on Android, select the base or rover. Only boards that announce native USB support show the additional controls. Windows exposes them under **GPS receiver & pins**. Stop the tunnel and walks first. The console commands **lan usb** and **lan wifi** also save and restart the selected board.
- Ethernet mode exposes USB networking (CDC-NCM) and USB serial (CDC-ACM) together on the native connector at GPIO19/20. The UART bridge remains available for service. Rover GPS injection uses the native serial interface on an S3. Leave injection mode before issuing console commands. If the host lacks an NCM driver, select Wi-Fi.
- Prefer flashing through the separate **UART** port. Close the serial monitor and select the bridge COM port. If only the native **USB** port is available, hold BOOT, tap and release RESET or EN, release BOOT, then select the newly enumerated ROM download port. Flash the matching image, then tap RESET. The application COM port can have a different number from the download port. Do not select an Ethernet adapter as a serial device. See the [Espressif DevKitC guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
- BOOT reset on a running board selects Wi-Fi recovery. Use a USB data cable, verify the board markings, and leave the boot straps at valid levels.

A board uses one local interface at a time. The other end can use either transport. The base can still join upstream Wi-Fi. CDC-NCM requires host driver support. The rover serves DHCP and the dashboard at [192.168.4.1](https://192.168.4.1/). The base serves DHCP at 192.168.5.1. Use separate hosts to test the link. Start the tunnel and check TCP/UDP port 5090 on the opposite board. A host with another default gateway may need a route for the opposite /24 via its local board. USB connected indicates enumeration only. Verify the DHCP lease and bidirectional traffic separately. On Windows 11, v6.19 was tested with two S3 N16R8 boards, connecting one native cable at a time. Both directions passed DHCP, authenticated rover HTTPS and TCP/UDP echo over the radio. Other hosts may handle DHCP routes differently.

**Quick USB test on Windows**

1. Choose **USB Ethernet** on the base. Keep the rover on its hotspot. Plug the base’s native USB/OTG connector into the laptop. The UART cable is optional. The COM number may change when switching USB mode.
2. Check for **RangePair Ethernet** and a DHCP address such as 192.168.5.2. Use the Windows console on the base serial port to start the tunnel. Open [the rover dashboard](https://192.168.4.1/). A 12 Mbps adapter speed describes the USB connection. Use TCP or UDP echo to measure the radio.
3. For the opposite direction, select USB Ethernet on the rover and plug only its native port into the laptop. The local dashboard is on 192.168.4.1 and the remote base echoes on 192.168.5.1 port 5090 with the tunnel running. Keeping both native ports on the same laptop can bypass the radio.
4. For an isolated USB network, DHCP supplies the opposite /24 as a classless static route (option 121) and leaves the laptop’s default gateway and DNS alone. When sharing starts or stops, the rover requests a fresh lease by reconnecting the adapter if the serial port is idle. Hosts ignoring option 121 may need a route added manually.
5. For older builds showing WinUSB or Code 10, update both boards via UART to v6.19 or later. Ethernet mode uses the Espressif TinyUSB CDC product ID and reports four-byte NCM alignment. Keep the USB Serial/JTAG driver for recovery.

### S3 N16R8 memory profile

The [N16R8 module](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) has 16 MB of flash and 8 MB of octal PSRAM. The N16R8 target checks PSRAM at startup. It moves the correction queue, IP packet buffers, rover log and CSV snapshot to external memory. The ESP-IDF build still uses internal RAM for TLS. See [Espressif’s external RAM guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/external-ram.html).

| Capacity | Standard | N16R8 with PSRAM |
|---|---:|---:|
| Base RTCM queue, frames | 8 | 24 |
| Rover UART queue, frames | 4 | 12 |
| Rover UART RX buffer | 4 KiB | 16 KiB |
| IP transmit queue, packets | 6 | 24 |
| HTTPS client sessions | 1 | Up to 2 |

The N16R8 layout has two 6.25 MiB application slots. The 8 MB S3 can now use both full 3.1875 MiB slots. Use USB for the first upgrade from an older build if the application exceeds its previous 1.25 MiB limit. The original 4 MB ESP32 keeps two 1.25 MiB slots. The boot console reports **expanded=1** when allocation succeeds. Otherwise the standard limits apply. A second TLS session requires at least 160 KiB of internal free memory and an 80 KiB contiguous block when the server starts. Extra buffering helps absorb bursts. The radio rate and the 1.5-second correction expiry remain unchanged.

## Channel following

The [S3 Wi-Fi driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/wifi-driver/overview.html) shares one home channel across station and AP. ESP-NOW must use that channel too. Native USB frees airtime on the local network but adds no second radio.

Select a personal network in the scan list and choose **Move, join and save**. The dialog names the old and new channels. Cancelling leaves the radios alone. Typed names use the current channel. Base recovery remains a local operation. Save the same channel on the rover before leaving recovery.

On loss of the saved network, the base first checks the current channel. If missing, it scans more widely and selects a supported matching SSID on channels 1–11. It pauses an active tunnel for a move and requests it again afterwards. Radio service and corrections may pause and existing TCP sessions may need reconnecting. The rover must agree before retuning. If the new link fails, both return to the old channel or resolve an interrupted commit using the saved channel pair. If association fails after a move, the base tries to move both back and keeps the previous credentials. A walk, update, busy radio or unreachable peer can delay the move. **Pause** disables automatic reconnect and following. A network that moves exclusively to channel 12 or 13 requires changing the router to a supported channel.

## Configure the base from either end

1. Join the rover hotspot and open [Base Wi-Fi](https://192.168.4.1/rtk#wifi), or open **Menu → Base Wi-Fi** on Android. In Windows connect the master over USB and open **Tunnel + OTA → Wi-Fi uplink**.
2. Stop the IP tunnel. Select **Scan at the base**. A manual scan briefly interrupts corrections and pings. The master reports up to 12 SSID and channel combinations. Results expire after two minutes. Use a visible personal Wi-Fi network on a usable channel. The pair supports channels 1–11.
3. Choose the desired scan result. Use an upstream subnet that does not overlap 192.168.4.0/24 or 192.168.5.0/24.
4. Enter the password and select **Join and save**. If the channel differs, select **Move, join and save**, confirm the move and reconnect after the hotspot restarts. The master checks the network and local address before replacing its single saved profile. The diagram reports association, IP, RSSI and sharing status. Association alone does not guarantee internet access. Automatic retries back off up to 60 seconds. **Pause** persists across reboot, **Reconnect** re-enables retries, and **Forget** clears the stored profile. Pause the uplink for direct Wi-Fi OTA and client tests.
5. Start the encrypted tunnel to provide outbound IPv4 access through the base. The base AP is separate from its upstream station. Turning the tunnel off leaves the upstream station connected. While the uplink is unavailable the two local networks can still communicate. The default mode uses IPv4 address translation (NAT). See [how to reach rover devices from home](#access-a-rover-device-from-home).
6. Join the rover hotspot, keep the phone on Wi-Fi despite any no-internet prompt, then run **Menu → Tunnel & IP tests → Check both IPs** and the echo tests. To test forwarding separately, open a known service by its numeric home LAN address. If Android chooses mobile data, temporarily disable it for this check. Confirm the service allows LAN clients.

Credentials travel over the local USB connection or pinned HTTPS in the app or browser HTTPS on the password-protected hotspot, then over the paired encrypted and authenticated radio link. Use trusted clients. SSIDs may be visible in diagnostics. The password is never included in telemetry. The base uses the ESP32 Preferences namespace in NVS. The standard build does not enable flash encryption. Keep physical access controlled. The Windows join QR is generated locally at build time from the provisioned pair settings. Never deploy old binaries to a newly provisioned pair.

## Reset and recovery

Hold BOOT on a running board for 10 seconds and release after the LED starts flashing. Do this while idle. The action clears that board's application settings, restarts it and clears its in-memory logs. It keeps the installed firmware and pairing keys. It clears password overrides on that board. After resetting the rover, set new passwords again to update the base. Android maps and files are on the phone. To completely reset both ends, reset the base first and then the rover. A rover can receive current settings again from a running base.

* Rover reset restores the normal hotspot and [dashboard](https://192.168.4.1/). In Wi-Fi mode a short 2–5 second hold and release toggles Wi-Fi while the tunnel is off. A 5–10 second hold cancels the short action.
* Base reset opens **RangePair-Base** with the initial hotspot password and [base recovery](https://192.168.5.1/). Use the Wi-Fi controls, then choose **Finish setup and restart**, or hold BOOT for two seconds and release. Recovery mode persists until exited. Changing channel in recovery applies only to the base. Resetting both boards restores channel 6, encrypted radio, default ping and RTCM off. To enter and exit recovery without clearing settings use the base USB console commands **wifi setup** and **wifi finish** with the tunnel off.
* Android remembers **Menu → Display → Keep screen on** across launches. It only affects the screen while the app is visible. **Light theme** is in the same group.

## Connect the receivers

These are the default WROOM and S3 assignments. Follow your saved **Pins & USB** assignments. Signal directions are from the ESP32’s perspective.

Use a 3.3 V UART and a common ground at each end. Check the receiver's actual COM2 voltage and pinout before wiring. Attach antennas before powering the radios.

| End | ESP32 | Connect to |
| --- | --- | --- |
| Base | GPIO16, UART2 RX | GNSS TX with RTCM3 enabled |
| Base, for receiver commands | GPIO17, UART2 TX | GNSS RX on the same serial port |
| Rover | GPIO17, UART2 TX | GNSS COM2 RX configured for RTCM3 |
| Rover, optional | GPIO16, UART2 RX | GNSS COM2 TX for USB replies |
| Both | GPIO2 | Optional external LED with series resistor |

Open the rover hotspot dashboard at [192.168.4.1/rtk](https://192.168.4.1/rtk), or use **Link → Settings** in Android. Windows users can connect the base by USB and open **Tunnel + OTA → RTK + IP tunnel**. Under **RTK corrections**, set the base and rover baud rates independently and choose **Save on both boards**. The base stores the pair settings and advertises them to the rover, which confirms and saves the applied values. RTCM starts off. Rates range from 9600 through 1000000 baud, 8N1. A fast UART can overwhelm the radio. Filter the base output to the required corrections.

### Rover destinations

Choose a destination under **Rover output** and select **Apply output**.

* **GPS serial + TCP** sends validated frames to the configured rover TX pin. This is the default destination.
* **TCP only** suppresses GPS output. A single read-only raw TCP client can connect to 192.168.4.1 port 2101 on the local rover hotspot or S3 USB Ethernet in any enabled mode. No NTRIP or internet connection is needed. A slow client may be disconnected.
* **USB ↔ GPS + RTCM + TCP** is a temporary two-way serial bridge. Close the rover serial console and select it over Wi-Fi. USB stays at 115200. The rover inserts complete corrections after an 8 ms pause in host input. This is a byte-stream bridge. Leave gaps between commands, avoid uninterrupted host transfers and keep GPS replies within USB capacity. Heavy traffic can lose bytes. Return to a different output over Wi-Fi or reboot to restore the console. USB dashboard polling and GPS injection cannot share the rover USB port.

### Radio scheduling and diagnostics

The live diagram shows the two endpoints, ESP-NOW signal, the one-way correction stream and the two-way IP route. Active status reflects reported state. A UART frame count measures writes to the driver. It cannot establish that a GPS accepted an update or achieved RTK fix.

* Correction input has a 16 KiB UART driver buffer. The base queues 8 complete frames, or 24 in the expanded N16R8 profile. Overflow replaces the oldest. The rover has a 4-frame output queue (12 with expanded buffers) and a 4 KiB UART TX buffer. Frames older than 1.5 seconds are discarded before dispatch. Age on the rover page measures time since local CRC validation, independent of GNSS epoch time.
* The decoder checks sync, reserved bits, length and CRC-24Q. Frames up to 1029 bytes travel in signed fragments carrying up to 212 RTCM bytes. The rover verifies the assembled frame again. The acknowledgement timer includes queueing and return transit. Acknowledgements cover reassembly, not physical serial delivery.
* Under sustained correction load the base offers the IP queue one send after four correction fragments. Idle correction slots are available to IP. This policy assigns opportunities, with no guaranteed bandwidth ratio. Each direction has its own 6-packet IP queue (24 with expanded buffers). The optional IP limit paces 208-byte slices per direction, including small packets at a full slot cost. Zero disables the cap. Return traffic, acknowledgements, radio retransmissions and both Wi-Fi APs share the same channel.
* Start or stop routing under **IP routing** on the web, **Menu → Tunnel & IP tests** on Android or **Tunnel + OTA** on Windows. The base AP is 192.168.5.1 and the rover AP is 192.168.4.1. TCP/UDP echo runs on port 5090 while routing. The local rover dashboard uses HTTPS on port 443. The tunnel joins the two LANs. Use trusted clients and keep the pair password private. Turning off ESP-NOW encryption suspends corrections and routing. Raw benchmarks require RTCM and the tunnel off. Firmware updates interrupt radio service.
* The rover reports the UART backlog, UART drops and frames accepted by the driver separately. Radio ACKs confirm frame reassembly. Only the receiver can confirm correction use and an RTK fix.
* Counters are per boot. The base and rover can restart independently. Compare deltas across a test window. Simulation counters are separate from real data. The drop count covers local queue, transmit and assembly failures. Check both frame totals too.

## CI and verification

GitHub Actions runs native C++ tests with AddressSanitizer and UndefinedBehaviorSanitizer, checks the dashboard and Android scripts, exercises the setup wizard and responsive navigation in Chrome, and builds all three firmware profiles in independent jobs. Each job creates disposable test credentials. It checks package authentication, wrong target rejection and tampering. The firmware workflow publishes no images. A separate Windows runner builds the two preview apps using disposable credentials and verifies the APK signature. The disposable preview inputs are retained for one day for the Windows build. The APK and EXE previews remain available for 14 days. Run the host tests on Linux with the commands in [ci.yml](.github/workflows/ci.yml). Generate the embedded dashboard with `python tools/embed.py`. With Playwright and Chromium installed, run `node tests/setup.cjs` from the project root. Set `RANGEPAIR_TEST_ASSETS` to a built Android assets directory to repeat the checks against the app pages. The simulated uplink test uses the production scheduler with fake time, station, storage and peer responses.

To regenerate the screenshots, install Playwright with Chromium and run `node tools/screenshots.cjs` from the repository root. Inspect both images before updating their SHA-256 entries in `tests/privacy.py`. The check rejects other binary files and unreviewed screenshots.

## Provision a new pair

**These commands generate a new pair.** To retain an existing source-built identity, restore the private headers and skip `provision.py`. Use Python 3.10+, cryptography, PlatformIO and the pinned pioarduino platform. Run from the project root. Replace example addresses with actual station MACs and replace BASE_PORT and ROVER_PORT with the actual serial ports.

```text
python -m pip install cryptography platformio reportlab
python tools/provision.py --base 02:00:00:00:01:01 --rover 02:00:00:00:01:02
python tools/embed.py
pio run
pio run -t upload --upload-port BASE_PORT
pio run -t upload --upload-port ROVER_PORT
python tools/sign_update.py --image .pio/build/range/firmware.bin
python tools/sign_update.py
python tools/clients.py
```

The commands above target WROOM. For other boards, skip the WROOM packaging and app steps and specify the environment on both build and upload, for example `pio run -e s3-n16r8` and `pio run -e s3-n16r8 -t upload --upload-port BASE_PORT`. Package it with `python tools/sign_update.py --target s3-n16r8 --image .pio/build/s3-n16r8/firmware.bin`. To verify, supply just the target. Use wired flashing for mixed-target pairs or changing profiles. Choose the same target when staging Android and Windows below so their update packages match.

Keep `src/pair_config.h`, `src/update_key.h` and `src/management_key.h` backed up privately. The hotspot details are in `pair_config.h`. Builds and staged apps live in the ignored `dist/` directory. Rerun `python tools/embed.py` before compiling after web changes.

### Build an update for a source-provisioned pair

Restore the original headers and run `python tools/embed.py` and `pio run`. For a wireless update, skip the USB uploads. Run both `sign_update.py` commands above using your board profile. When upgrading from v6.9 or earlier, add `--key PATH_TO_ORIGINAL_PEM` to the command with `--image` for that transition only. The verifier checks the resulting package against the original identity.

The dashboard accepts a single `.rpu` file containing the 108-byte manifest followed by the application image. After verification, assemble it locally. Replace `range` with the matching target name if needed.

```sh
python -c "from pathlib import Path; p = Path('dist/range'); p.with_suffix('.rpu').write_bytes(p.with_suffix('.sig').read_bytes() + p.with_suffix('.bin').read_bytes())"
```

Select the file in [Firmware](https://192.168.4.1/#update). Never send a factory image through this uploader.

### Build the paired apps

Run `python tools/clients.py` for WROOM or `python tools/clients.py --target s3-n16r8` for the S3 N16R8 pair after packaging the matching firmware. The S3 Android app installs alongside the original and supports serial, USB Ethernet and hotspot access. Its walks and maps are separate. Use the browser installer for S3 USB flashing. The Windows app connects to the base UART port. The scripts below run on Windows from the repository root.

| App | Build | Output |
| --- | --- | --- |
| Windows | Run `dist\clients\desktop\build.cmd` with .NET Framework 4 | `dist/clients/RangePair.exe` |
| Android | Run `.\dist\clients\android\build.ps1 -Sdk SDK_PATH -Keystore KEYSTORE_PATH` in PowerShell | `dist/clients/RangePair.apk` |

Android needs a JDK on PATH, Android platform 35 and build tools 35.0.0. Supply `RANGEPAIR_STORE_PASS` through the local environment. Keep the same signing identity for updates. To bundle a private north-up geographic PNG, pass `--overview FILE --bounds WEST SOUTH EAST NORTH` to `tools/clients.py`. Bounds are in decimal degrees.

## Bench checks

USB console at 115200. Run these commands individually on the base. Wait for changes to synchronise. On boot both processors run CRC, resynchronisation, maximum frame length and MSM mask checks. tests/rtcm.cpp provides an additional host test.

| Command | Result |
| --- | --- |
| status / rtk | Radio status or detailed correction telemetry, one command per line |
| rtk set 115200 48 1000000 | Base 115200, IP cap 48 kbit/s per direction, rover 1 Mbaud |
| rtk set 0 0 | Disable RTCM and uncap IP |
| rtk test 28 | With real input off, send 28 CRC-valid synthetic frames at 2 Hz alternating 188 and 1029 bytes. They never reach the GPS or RTCM TCP client. |
| tunnel on / tunnel off | Enable or disable the IP route |
| wifi forward 1 6 8080 20 80 | With the tunnel off and Wi-Fi saved, set slot 1 to TCP (6) port 8080 → 192.168.4.20 port 80. Use 17 for UDP. |
| wifi forward 1 0 0 0 0 | Clear slot 1. Use slots 1–4. Check `rtk` for `pf` rules and the `pfActive` bit mask (bit 0 is slot 1). |
| probe auth | Check the HTTP redirect, blocked HTTP writes, rejected dashboard and upload logins, rejected certificate mismatch and successful authenticated HTTPS. Pause uplink and tunnel first. |
| probe tcp / probe udp | Run 5-second 480-byte echo checks with the tunnel up |
| probe rtk | Read the rover's correction page telemetry through the IP tunnel |
| probe rtktcp | With RTCM on and the tunnel off, temporarily join rover Wi-Fi and verify the TCP subscriber |
| mode 6m / mode lr250 | Change rate with the tunnel down. Use save to persist. |
| wifi scan | Scan for Wi-Fi networks at the base, with the tunnel stopped |
| wifi pause / wifi resume / wifi forget | Manage the upstream profile |
| probe scan | Use the USB base to request a scan via the rover HTTPS handler. Requires the tunnel and upstream connection off. |
| help | Additional radio, range and LED commands |

## Attribution

The visual design takes inspiration from [Homestead](https://github.com/homestead-lab/homestead). RangePair renders its own offline controls with system fonts.

The RTCM CRC and satellite mask logic and web theme derive from [wjcloudy/rtk1010-router](https://github.com/wjcloudy/rtk1010-router/tree/7fe8102e5a4160c1198b8d116c14e7e634867185) under its MIT licence. The remaining firmware and companion code build on RangePair 6.3.
