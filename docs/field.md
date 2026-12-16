# Field tests, Android and Windows

[← RangePair](../README.md)

For a signal test, power both boards and open **Live signal** on the rover. A browser is enough for a basic walk. For a map with GPS positions, use the paired Android app.

![Signal and ping history with simulated readings](screens/signal.png)

[Radio tests](#test-range-and-speed) · [Map a walk](#map-a-walk-offline-on-android) · [Apps](#configuration-apps) · [Dashboard](#web-dashboard)

## Test range and speed

You can test the radio link with just the two ESP32 boards before connecting GNSS receivers. The base sends regular pings and the rover replies.

For a first walk, leave the base stationary and choose **Range walk → Start walk**. Use **Mark point** at landmarks. Select **Finish walk** and **Download walk CSV** before restarting or starting another walk. The rover keeps the most recent 1,024 samples in RAM. The optional external LEDs flash on successful pings. Set their brightness under **PWM brightness**.

For a raw radio test, stop walks and the tunnel, switch off RTCM, then set the duration and packet size in **Speed test**. Pings pause during a transfer. Compare delivered kilobits per second and packet loss at the same locations. Try **LR 250 kbps** for distance and a faster mode at short range.

Finish any rover walk before enabling the tunnel. To measure raw ESP-NOW throughput, pause RTCM first. For routed throughput, start **IP tunnel**, then use **TCP echo** or **UDP echo** in Android **Link → IP tests** or Windows **Tunnel + OTA**. These five-second checks use 480-byte messages. [Check both networks](networking.md#configure-the-base-from-either-end) before interpreting the results.

### S3 bench results

Two S3 N16R8 boards running v6.34 at close range, with encryption on, channel 6 and an 18 dBm power cap. The base remained on its Wi-Fi uplink. RTCM was off. All speeds are in kb/s.

| Mode | Payload | Missing | TCP echo | UDP echo |
| --- | ---: | ---: | ---: | ---: |
| ESP-NOW 18M | 2,019.1 | 0.00% | 130.2 | 174.1 |
| ESP-NOW 6M | 1,543.4 | 0.00% | 143.7 | 163.6 |
| ESP-NOW 1M | 487.0 | 0.00% | 95.7 | 107.3 |
| ESP-NOW LR500 | 221.9 | 0.00% | 59.6 | 66.4 |
| ESP-NOW LR250 | 130.7 | 0.00% | 38.4 | 42.8 |
| Wi-Fi auto | 1,018.0 | 9.38% | 106.3 | 112.8 |
| Wi-Fi max 54M | 701.7 | 10.15% | 112.3 | 122.6 |
| Wi-Fi max 11M | 805.8 | 21.13% | 74.1 | 123.8 |

- **Payload** is the median delivered speed of three four-second runs using 230-byte messages, with the IP tunnel paused. **Missing** counts all messages the rover did not receive across those runs. This includes full transmit queues and receiver overload as well as radio losses.
- **TCP and UDP echo** each ran once for five seconds with the tunnel active and no traffic limit. The base sent one 480-byte message at a time and waited for the reply. Each verified round trip counts 480 bytes. These figures depend on latency and can differ from streaming throughput.
- **Direct Wi-Fi** carries RangePair messages over encrypted UDP. The [Wi-Fi setting](rovers.md#set-the-maximum-direct-wi-fi-rate) limits which rates the radio can negotiate. The actual payload speed also depends on packet handling at each end.

Use these numbers to compare short-range performance. For outdoor range, repeat the walk with each mode on the same route.

## Map a walk offline on Android

1. Open **Map → Layers**. Use the blank GPS plot, **Import MBTiles** for an offline tile pack, or **Add image** for a local overhead image. The public build has no preset location or bundled map.
2. For an image, choose point A and tap the matching landmark on the image. Stand there, select **Use GPS for A**, wait for a fresh fix and choose **Set point A**. Repeat for B at a widely separated landmark. Choose **Save alignment**. You can also enter coordinates manually.
3. Before recording, stand beside the base and choose **Set base → Use phone GPS → Save base**. The app can also use a point on the map or one of the alignment anchors. The base position is locked during a walk.
4. Connect the rover, grant precise location access and select **Start GPS walk**. Wait for a fix before moving. Distance is horizontal separation from the saved base position. Tap a sample to see its recorded signal and distance.
5. In **Layers**, choose **Signal dots**, **Heat + dots** or **Heat only**. The heat layer estimates values from nearby samples within the chosen radius. Gaps beyond that radius stay blank. Open **Walks → Export GPS CSV** to save the data.

Imported maps and phone logs live on the phone. Keep the original imagery and export walks before clearing app data or uninstalling. Use the same Android package and signing key for in-place upgrades.

## Configuration apps

Android uses the dashboard's light and dark themes. Use the sun or moon in the header to switch. Phones have bottom tabs and a grouped **Menu**. Wider screens show the full navigation on the left. **Menu → Display → Keep screen on** is useful for a walk.

* [Android source](../clients/android) includes USB and hotspot control, offline maps, GPS walks, two-point image alignment, signal heatmaps and the firmware installer.
* [Windows source](../clients/desktop) includes the USB console, range and speed tests, live RTK status, Wi-Fi settings and the rover updater.
* [Download CI previews](https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml?query=branch%3Amain) from **Artifacts** on a successful run. Sign in to GitHub and choose **RangePair-Android-demo** or **RangePair-Windows-demo**. Extract the ZIP before installing the APK or running the EXE. Artifacts expire after 14 days.

The preview apps use synthetic board addresses and disposable identities. They cannot authenticate to a real pair. The Android preview has a separate package name and an ephemeral signing key. Remove only the previous **RangePair Demo** before installing a newer demo. To control your boards, [build a private copy](development.md#provision-a-new-pair) with their own keys. Keep the Android signing key for in-place upgrades.

## Which connection should I use?

| Task | Connect here | What to expect |
| --- | --- | --- |
| Configure the pair from home | Base dashboard at the base’s home Wi-Fi address | Enable home access first. The base serves its own pages with the tunnel off. A forwarded port on that same IP opens the **rover** and requires the tunnel. |
| Control the rover over a network | Rover hotspot **or** S3 **USB / OTG** in Ethernet mode | Open **https://192.168.4.1/** or use the paired Android app. Ethernet replaces the hotspot. A local Ethernet connection needs no default gateway. |
| Configure or map signal without an IP connection | S3 **USB / UART** (CH343) or **USB / OTG** (CDC) | Use the paired S3 Android app. Serial and Ethernet can share the native port. The phone must support NCM to use Ethernet. |
| Use the Windows app | Base COM port | Use **USB / UART** for the independent console or **USB / OTG** for native serial. The console runs at 115200. |
| Check IPs, run echo tests or update over the air from Android | Rover hotspot or USB Ethernet | Serial alone carries control traffic. Enable the tunnel for cross-link tests. Stop it before updates. Use the browser installer for S3 flashing over USB. |

### S3 phone setup and walks

1. Install your paired **RangePair S3** APK over the existing S3 app to keep maps and walks. Connect one board using a USB data cable. Allow USB access when Android asks. If already plugged in, tap the connection badge or open **Menu → Connections → Connect serial**.
2. Check the board name and transport in the header. The separate **Confirmed** indicator reports the ESP-NOW link. Base serial control needs N16R8 firmware v6.27 with working PSRAM. Older bases can use the home dashboard if enabled. For the classic ESP32 use the WROOM app and the rover’s CP210x bridge.
3. For a phone GPS survey take the rover and open **Map → Start GPS walk**. The IP tunnel can stay on or off. **Rover walk** and **Base walk** record to the connected board without phone GPS. Stop the tunnel before board walks or raw speed tests. Export board logs before rebooting.
4. If serial is unavailable, check USB host mode and the data cable. Exit USB GPS injection first. If using USB Ethernet, disconnecting serial in the app leaves the network available.

The source build tools create a new identity when you run `tools/provision.py`. They do not import an installer JSON backup. Use the rover web dashboard for a browser-provisioned pair. If you need paired native apps, [provision from source](development.md#provision-a-new-pair) and build the firmware and apps with the same private headers.

## Check the link and choose a task

On an installed pair, open [Setup wizard](https://192.168.4.1/#setup) from the dashboard or choose **Menu → Setup wizard** on Android. The wizard is optional and can be reopened at any time.

- **Task** — choose **RTK + IP tunnel** for both services, or start with corrections, the tunnel, a range walk or a speed test.
- **Link** — check for a recent base reply. If you have a status LED, try **Blink rover LED**. RTK and tunnelling require encryption.
- **Radio** — keep the current rate or choose a different one. **Apply rate** asks for confirmation. Select **Use this rate after restart** to save it with the current power and ping interval.
- **Review** — check the live rate, channel and encryption, then open the chosen tool. For simultaneous operation choose **Set up both**.

## Web dashboard

Open the dashboard directly over the rover hotspot or S3 USB Ethernet. With the tunnel active, you can also view it from the base’s local network. Use a direct connection when changing Wi-Fi settings. Pausing the tunnel disconnects a forwarded dashboard.

| Task | Where to go |
| --- | --- |
| Check signal, latency and replies | [Live signal](https://192.168.4.1/#live) |
| Record pings without phone GPS | [Range walk](https://192.168.4.1/#walk) or Android → Rover walk |
| Log position, signal and distance | [Android → Map](#map-a-walk-offline-on-android) |
| Measure ESP-NOW payload throughput | [Speed test](https://192.168.4.1/#speed) |
| View both ends and set serial speeds | [Link & corrections → Settings](https://192.168.4.1/rtk#settings) |
| Connect the base to a router | [Base Wi-Fi](https://192.168.4.1/rtk#wifi) |
| Set dashboard and hotspot passwords | [Manage passwords](https://192.168.4.1/access) |
| Reach a rover device from home | [Base Wi-Fi → Port forwarding](networking.md#access-a-rover-device-from-home) |
| Manage the rover’s local Wi-Fi | [Connections](https://192.168.4.1/#hotspot) |
| Route traffic between networks | [IP routing](https://192.168.4.1/#tunnel) |
| Change rate, power, channel or encryption | [Radio settings](https://192.168.4.1/#radio) |
| Preview commands for an RTK1010 or UM960 | [GPS receiver](https://192.168.4.1/rtk#receiver) |
| Select GPS and LED pins or enable S3 Ethernet | [Pins & USB](https://192.168.4.1/rtk#pins) |
| Set RGB, blink patterns or brightness | [Status LEDs](https://192.168.4.1/rtk#indicators) |
| Inspect connection details | [Diagnostics](https://192.168.4.1/#diagnose) |
| Install a prepared package | [Firmware](https://192.168.4.1/#update) |

## Read the link diagram

The [live diagram](https://192.168.4.1/rtk#diagram) shows one radio link. On phones, tap **Ports** on either board to see the connections. The green arrow carries priority RTCM corrections from base to rover. The blue double arrow carries IP traffic both ways on that same radio. The speed next to the channel is the configured radio rate. **To rover** counts received ESP-NOW bytes and **To base** counts acknowledged sends at the rover between samples. These include RangePair headers, authentication and control traffic. They exclude Wi-Fi overhead and are not a measurement of spare capacity. Ping success counts confirmed round trips against expected pings since the pair last started. A failed link clears the live speed readings.

The diagram also shows both USB ports and their modes. Select **Pins & USB** on either board to change its mode. USB host status depends on bus activity. A suspended host can look unplugged. The UART bridge only reports input received within ten seconds.
