# Connections and IP routing

[← RangePair](../README.md)

Use the rover hotspot for first setup. Use USB serial for commands and flashing. Choose S3 USB Ethernet when the attached device needs an IP connection over a cable.

| Goal | What you need |
| --- | --- |
| Open the local rover dashboard | Rover hotspot or rover USB Ethernet |
| Open the rover dashboard from the base | Tunnel on and a connection to the base hotspot or base Ethernet |
| Give rover devices internet access | Base joined to home Wi-Fi and tunnel on |
| Open the base dashboard from home | S3 with home access enabled |
| Open a rover service from home | Base on home Wi-Fi, tunnel on and a saved port forward |

![Base and rover wiring, USB and wireless connections](connections.svg)

[Connections](#choose-a-connection) · [Join home Wi-Fi](#configure-the-base-from-either-end) · [IP addresses](#ip-addresses-and-dhcp) · [USB Ethernet](#s3-usb-modes-and-flashing) · [Troubleshooting](#check-one-hop-at-a-time)

## Optional HTTP access

HTTPS remains available on port 443. On an S3 N16R8 running v6.38 or later, open the HTTPS dashboard of the board you want to change. Go to **Connections → Allow HTTP on this board → Enable HTTP and save**. Confirm the warning. Both web listeners restart briefly. The radio, routing and walks continue running. Each board remembers its own setting.

- On the rover use `http://192.168.4.1/` from its hotspot or USB Ethernet. Other rovers use their own subnet.
- On the base use `http://192.168.5.1/` on its local network. From home use `http://<base-home-IP>/` if home dashboard access is enabled. This switch does not turn on home access or create a port forward.
- The HTTP login uses the same admin password as HTTPS. Anyone observing the connection can read that password and your commands. Use HTTP only on a trusted, isolated network. Keep firmware transfers, new Wi-Fi credentials, caster credentials and password changes on HTTPS. The apps still use pinned HTTPS or USB serial.
- To disable, select **Open HTTPS → Connections → Turn off HTTP and save**. Over USB serial, use `http on confirm` or `http off` on the chosen board. The setting defaults to off. Resetting the board to factory settings clears it.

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

## Configure the base from either end

1. Join the rover hotspot and open [Base Wi-Fi](https://192.168.4.1/rtk#wifi), or open **Menu → Base Wi-Fi** on Android. In Windows connect the base over USB and open **Tunnel + OTA → Wi-Fi uplink**.
2. Stop the IP tunnel. Select **Scan at the base**. A manual scan briefly interrupts corrections and pings. The base reports up to 12 SSID and channel combinations. Results expire after two minutes. Use a visible personal Wi-Fi network on a usable channel. The pair supports channels 1–11.
3. Choose the desired scan result. Choose a home subnet that does not overlap the base or any rover. The primary pair uses `192.168.4.0/24` and `192.168.5.0/24`.
4. Enter the password and select **Join and save**. If the channel differs, select **Move, join and save**, confirm the move and reconnect after the hotspot restarts. The master checks the network and local address before replacing its single saved profile. The diagram reports association, IP, RSSI and sharing status. Association alone does not guarantee internet access. Automatic retries back off up to 60 seconds. **Pause** persists across reboot, **Reconnect** re-enables retries, and **Forget** clears the stored profile. Pause the uplink for direct Wi-Fi OTA and client tests.
5. Start the encrypted tunnel to provide outbound IPv4 access through the base. The base can stay connected to your router when you switch the tunnel off. While the uplink is unavailable the two local networks can still communicate. The default mode uses IPv4 address translation (NAT). See [how to reach rover devices from home](#access-a-rover-device-from-home).
6. Join the rover hotspot, keep the phone on Wi-Fi despite any no-internet prompt, then run **Menu → Tunnel & IP tests → Check both IPs** and the echo tests. To test forwarding separately, open a known service by its numeric home LAN address. If Android chooses mobile data, temporarily disable it for this check. Confirm the service allows LAN clients.

Credentials travel over the local USB connection or pinned HTTPS in the app or browser HTTPS on the password-protected hotspot, then over the paired encrypted and authenticated radio link. Use trusted clients. SSIDs may be visible in diagnostics. The password is never included in telemetry. The base uses the ESP32 Preferences namespace in NVS. The standard build does not enable flash encryption. Keep physical access controlled. The Windows join QR is generated locally at build time from the provisioned pair settings. Never deploy old binaries to a newly provisioned pair.

## S3 base dashboard on home Wi-Fi

The S3 base can host its own dashboard. From v6.26 the N16R8 with working PSRAM serves the same pages as the rover, including setup, the live diagram, radio, tunnel, GPS, pins, LEDs, diagnostics and firmware. Other S3 builds have a compact control page. Home access runs independently of the tunnel, accepts clients on the home subnet and is off by default.

1. Save a trusted router in **Base Wi-Fi**. Change the public default passwords on the rover and let the boards synchronise over encrypted ESP-NOW.
2. Connect to the S3 base serial console at 115200 baud. Send `homeweb on`. The base remembers the choice for this Wi-Fi network. Send `homeweb off` to disable it. A saved forwarding rule is a separate setting.
3. Use the base address shown under **Base Wi-Fi**, for example `https://192.168.10.20/`. Include `https://`. Check the pair’s certificate fingerprint before entering the same admin login as on the rover. A browser may warn because this address was assigned by your router.
4. **Radio settings** sets the data rate, transmit power limit and ping interval. These sync over ESP-NOW with or without the IP tunnel. From v6.24 both boards can keep the tunnel up during a trial. Four missed pings restore the previous radio settings. With home Wi-Fi connected, the router controls the channel. Without an uplink, the N16R8 rover can pause the tunnel for a manual channel change and request it again after the pair confirms a link. Stop the tunnel before disabling encryption. An unencrypted link cannot carry the tunnel.
5. **Firmware** on the N16R8 or **Wireless update** on the compact base page accepts the private `.rpu` for this pair. Pause the tunnel on the base page and choose **Base only**, **Rover only** or **Both**. The base receives the file over Wi-Fi. With **Both**, it sends the update to the rover over ESP-NOW and verifies the rover restart before updating itself. Keep power connected. Restart the tunnel here when the boards have rejoined.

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

## Check one hop at a time

1. On the rover network, check for a `192.168.4.x` lease and open [the dashboard](https://192.168.4.1/).
2. Start the tunnel. On Android use **Menu → Tunnel & IP tests → Check both IPs**, then TCP or UDP echo to `192.168.5.1:5090`. This tests the radio path independently of home Wi-Fi.
3. For outbound sharing, verify **Shared** and open a known service on the home LAN by its numeric IP. Then test DNS. Guest Wi-Fi isolation or a device firewall may block access.
4. For inbound access, first test the service on the rover network. Then use a **different** home client and the displayed base IP and port. Check that the device still owns the configured IP and uses the rover as its gateway.

## IP addresses and DHCP

**Leave clients on automatic addressing (DHCP).** A phone on the rover receives a local address as soon as it joins, even without a home router. When you connect the base to home Wi-Fi, the base gets an extra address. The rover and its clients keep their own subnet.

![Example addressing with a home router, a base laptop and a rover phone on three separate networks](ip-routing.svg)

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

## Can the rover use home DHCP?

No. Each board gives its own clients local addresses. For access from a home laptop, use the base hotspot directly or forward the ports you need. RangePair does not provide a transparent Ethernet bridge.

## Choose a connection

### At the base

| Connect using | Why use it | What it needs |
| --- | --- | --- |
| USB serial | Run the Windows app, inspect radio statistics, configure either board or flash the base | A data cable and the base COM port. Console at 115200 baud. Use the UART bridge for flashing. |
| `RangePair-Base` hotspot | Access the rover's HTTPS dashboard from a laptop at the fixed end | Start the encrypted tunnel with the rover dashboard or base USB first. In Wi-Fi mode the base starts this hotspot for the tunnel. Join it with the pair hotspot password and browse to **192.168.4.1**, across the link. |
| Native USB Ethernet on S3 | Give the base laptop a wired route to the rover | Select Ethernet on the base and use the native USB port with an NCM-capable host. Check for a 192.168.5.x lease. Start the tunnel for remote access. |
| Base joins a router | Give devices at the rover outbound IPv4 access to home services or the internet | Configure [Base Wi-Fi](#configure-the-base-from-either-end) with the tunnel off, then start it. Requires a compatible 2.4 GHz network on the pair's channel and an upstream route. Works with either local interface. |
| Receiver UART | Read corrections at their source | Fixed receiver TX to base RX. Enable RTCM3 output and select the matching **Base RX** speed. Add the return wire for receiver commands. |

The base gateway is **192.168.5.1**. When its local network is active, the N16R8 serves the base dashboard there. In [recovery mode](updates.md#reset-and-recovery) this address opens Wi-Fi setup.

### At the rover

| Connect using | Why use it | What it needs |
| --- | --- | --- |
| Rover hotspot | Manage both boards, use Android GPS mapping or read local corrections | Stay connected even when the phone reports no internet. Open **192.168.4.1**. No tunnel required for local control. |
| Native USB Ethernet on S3 | Give a rover computer a wired dashboard, RTCM and IP connection | Native USB cable, NCM support and Ethernet selected on the rover. Check for a 192.168.4.x lease. The local hotspot is replaced. |
| USB serial | Run a local console, flash the board or use Android without Wi-Fi | Use a data cable and a USB host phone. The S3 app supports CH343 and native CDC. The classic app supports the rover’s CP210x. IP tests require a network connection. |
| Receiver UART | Inject corrections directly into the mobile receiver | Rover TX to receiver RX at **Rover TX** speed. Add receiver TX to rover RX for replies, GGA fix and satellite status. Match each receiver separately. |
| Raw TCP port 2101 | Let software read RTCM without a serial cable | Enable the correction link and connect one local 192.168.4.x client to `192.168.4.1:2101`. The stream is read-only. Choose **TCP only** to silence GPS serial output. |
| USB ↔ GPS with RTCM | Exchange host commands and GPS replies while injecting corrections | Enable both receiver wires, corrections and the [temporary bridge](hardware.md#rover-destinations). Use native CDC on S3. The serial console pauses, so keep Wi-Fi or Ethernet for control. |

### Which features can run together?

- **RTCM only** uses the encrypted ESP-NOW link and the receiver wires. You can switch the IP tunnel off independently.
- **RTCM and IP** share one radio. In **Link & corrections → Settings**, save the receiver speeds. Enable the tunnel in **IP routing**. Corrections get priority. The tunnel needs encryption and a rover hotspot or USB Ethernet. It can run without a router.
- **Mixed connections** work per end. For example, a laptop can join the base hotspot while a rover computer uses S3 USB Ethernet. Each board offers one local network at a time. USB serial stays available alongside either choice.
- **Test one hop at a time.** From the rover network, check HTTPS on 192.168.4.1, then TCP or UDP echo on 192.168.5.1 port 5090 with the tunnel running. Finally test a known LAN service by IP. Use separate hosts or check [host routes](#s3-usb-modes-and-flashing) if another connection takes priority.

## S3 USB modes and flashing

On a DUBEUYEW N16R8, with the antenna up and USB sockets facing you, the **left USB / OTG** socket carries USB serial and optional Ethernet on one cable. The **right UART / USB** socket is a separate serial bridge for flashing, recovery and commands. Follow the silkscreen if your revision differs.

| Connection | PC gets | How to reach the dashboard |
| --- | --- | --- |
| Base USB Ethernet | 192.168.5.x via DHCP | [Local N16R8 base](https://192.168.5.1/) or [rover](https://192.168.4.1/) through the tunnel |
| Rover USB Ethernet | 192.168.4.x via DHCP | Open [192.168.4.1](https://192.168.4.1/) directly |
| USB serial only | A COM port without an IP address | Use the paired app or join the rover hotspot for the dashboard |
| Home network | The base gets its own router-assigned IP | See **Base Wi-Fi** for that address. Access to rover services requires an appropriate forwarding rule or route. |

On an N16R8 with base Ethernet active, open [the local base dashboard](https://192.168.5.1/) even with routing off. Enabling the tunnel also makes the rover dashboard reachable.

Choose an image for the chip and flash layout. The 16 MB S3 build also enables octal PSRAM. Base and rover use the same image. Switching between Wi-Fi and Ethernet needs a restart, with no change of firmware.

- The default is Wi-Fi plus native USB serial (CDC). Under **Pins & USB** on the web or **Menu → Pins & USB** on Android, select the base or rover. Only boards that announce native USB support show the additional controls. Windows exposes them under **GPS receiver & pins**. Stop the tunnel and walks first. The console commands **lan usb** and **lan wifi** also save and restart the selected board.
- Ethernet mode exposes USB networking (CDC-NCM) and USB serial (CDC-ACM) together on the native connector at GPIO19/20. The UART bridge remains available for service. Rover GPS injection uses the native serial interface on an S3. Leave injection mode before issuing console commands. If the host lacks an NCM driver, select Wi-Fi.
- Prefer flashing through the separate **UART** port. Close the serial monitor and select the bridge COM port. If only the native **USB** port is available, hold BOOT, tap and release RESET or EN, release BOOT, then select the newly enumerated ROM download port. Flash the matching image, then tap RESET. The application COM port can have a different number from the download port. Do not select an Ethernet adapter as a serial device. See the [Espressif DevKitC guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
- BOOT reset on a running board selects Wi-Fi recovery. Use a USB data cable, verify the board markings, and leave the boot straps at valid levels.

A board uses one local interface at a time. The other end can use either transport. The base can still join upstream Wi-Fi. CDC-NCM requires host driver support. The rover serves DHCP and the dashboard at [192.168.4.1](https://192.168.4.1/). The base serves DHCP at 192.168.5.1. Use separate devices to test the link. Start the tunnel and check TCP/UDP port 5090 on the opposite board. A host with another default gateway may need a route for the opposite /24 via its local board. USB connected indicates enumeration only. Verify the DHCP lease and bidirectional traffic separately. On Windows 11, v6.19 was tested with two S3 N16R8 boards, connecting one native cable at a time. Both directions passed DHCP, authenticated rover HTTPS and TCP/UDP echo over the radio. Other hosts may handle DHCP routes differently.

**Quick USB test on Windows**

1. Choose **USB Ethernet** on the base. Keep the rover on its hotspot. Plug the base’s native USB/OTG connector into the laptop. The UART cable is optional. The COM number may change when switching USB mode.
2. Check for **RangePair Ethernet** and a DHCP address such as 192.168.5.2. Use the Windows console on the base serial port to start the tunnel. Open [the rover dashboard](https://192.168.4.1/). A 12 Mbps adapter speed describes the USB connection. Use TCP or UDP echo to measure the radio.
3. For the opposite direction, select USB Ethernet on the rover and plug only its native port into the laptop. The local dashboard is on 192.168.4.1 and the remote base echoes on 192.168.5.1 port 5090 with the tunnel running. Keeping both native ports on the same laptop can bypass the radio.
4. For an isolated USB network, DHCP supplies the opposite /24 as a classless static route (option 121) and leaves the laptop’s default gateway and DNS alone. When sharing starts or stops, the rover requests a fresh lease by reconnecting the adapter if the serial port is idle. Hosts ignoring option 121 may need a route added manually.
5. For older builds showing WinUSB or Code 10, update both boards via UART to v6.19 or later. Ethernet mode uses the Espressif TinyUSB CDC product ID and reports four-byte NCM alignment. Keep the USB Serial/JTAG driver for recovery.

## Test internet sharing with one USB cable

1. Power the rover through **USB / OTG** with a data cable. The UART cable is optional. Open [192.168.4.1](https://192.168.4.1/) on the connected device. The header identifies the **Rover dashboard**, even when you open it from the base.
2. Check **Base Wi-Fi**. Once connected, start **IP tunnel**. Both functions are needed for internet access. The status strip shows **Base Wi-Fi · Sharing** when the base reports routing enabled. This does not test the provider’s internet service.
3. Leave the cable connected. With v6.21 on both boards the rover briefly reconnects USB Ethernet to refresh DHCP. It advertises gateway `192.168.4.1` and the DNS server learned by the base. With a serial terminal or USB bridge active, renew the lease manually. In Windows run `ipconfig /renew "Ethernet 2"` with the correct adapter name. A new default route can change which connection your PC uses.
4. For a phone test, temporarily turn off Wi-Fi and mobile data. Open a small web page using its name and check the tunnel counters in both directions. Try a known home LAN service by IP to distinguish a DNS issue from a routing issue. Restore the other connections after the test.
5. Unplugging the only cable restarts the rover when power returns. The saved On setting restores routing when the pair reconnects. With session-only routing start it again after boot. Leave it off for standalone RTCM, local configuration and range walks. An isolated USB link deliberately has no default gateway.

## Channel following

The [S3 Wi-Fi driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/wifi-driver/overview.html) shares one home channel across station and AP. ESP-NOW must use that channel too. Native USB frees airtime on the local network but adds no second radio.

Select a personal network in the scan list and choose **Move, join and save**. The dialog names the old and new channels. Cancelling leaves the radios alone. Typed names use the current channel. Base recovery remains a local operation. Save the same channel on the rover before leaving recovery.

On loss of the saved network, the base first checks the current channel. If missing, it scans more widely and selects a supported matching SSID on channels 1–11. It pauses an active tunnel for a move and requests it again afterwards. Radio service and corrections may pause and existing TCP sessions may need reconnecting. The rover must agree before retuning. If the new link fails, both return to the old channel or resolve an interrupted commit using the saved channel pair. If association fails after a move, the base tries to move both back and keeps the previous credentials. A walk, update, busy radio or unreachable peer can delay the move. **Pause** disables automatic reconnect and following. A network that moves exclusively to channel 12 or 13 requires changing the router to a supported channel.
