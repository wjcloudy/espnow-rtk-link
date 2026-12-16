# Field tests, Android and Windows

[← RangePair](../README.md)

For a signal test, power both boards and open **Live signal** on the rover. A browser is enough for a basic walk. For a map with GPS positions, use the paired Android app.

![Signal and ping history with simulated readings](screens/signal.png)

[Radio tests](#test-range-and-speed) · [Map a walk](#map-a-walk-offline-on-android) · [Apps](#configuration-apps) · [Dashboard](#web-dashboard)

## Test range and speed

You can test the radio link with just the two ESP32 boards before connecting GNSS receivers. The base sends regular pings and the rover replies.

For a first walk, leave the base stationary and choose **Range walk → Start walk**. Use **Mark point** at landmarks. Select **Finish walk** and **Download walk CSV** before restarting or starting another walk. The rover keeps the most recent 1,024 samples in RAM. Set LED brightness under **Status LEDs**.

**When routing is on**, use the local board or the base dashboard on home Wi-Fi. On S3 N16R8 v6.36 and later, starting a board walk or speed test asks permission to pause the IP tunnel for everyone. The base restores it after the test or when you finish the walk. Closing the page leaves the walk running. Return to the same board to finish. A page reached through the tunnel cannot pause its own connection. For an uninterrupted IP connection, use the phone's GPS walk instead.

### Read more than one value on the RGB LED

Open **Status LEDs**, select the board and choose a background and an optional flash. Set their brightness separately, then save on that board.

| What you want to see | Background | Flash |
| --- | --- | --- |
| Range and connectivity | Signal + active services | Confirmed ping |
| Position and satellites used | Fix + satellite count | Correction age on ping |
| Radio and routed traffic | Signal strength | IP direction |

Signal blends from red at −95 dBm through yellow at −75 to green at −55. Every four seconds, dark ticks on the signal colour show corrections (one), routing (two) or both (three). With satellite count, each tick represents up to five satellites used, capped at five ticks. IP flashes are blue for sending, cyan for receiving and white for both. A firmware update takes priority and flashes purple.

For a raw radio test, finish walks, switch off RTCM, then set the duration and packet size in **Speed test**. Pings pause during a transfer. Compare delivered kilobits per second and packet loss at the same locations. Try **LR 250 kbps** for distance and a faster mode at short range.

Finish any rover walk before enabling the tunnel. To measure raw ESP-NOW throughput, pause RTCM first. For routed throughput, start **IP tunnel**, then use **TCP echo** or **UDP echo** in Android **Link → IP tests** or Windows **Tunnel + OTA**. These five-second checks use 480-byte messages. [Check both networks](networking.md#configure-the-base-from-either-end) before interpreting the results.

### Measure throughput below 0.1% loss

On a pair of S3 N16R8 boards running v6.35 or later, open **Speed test** on either dashboard. Direct Wi-Fi uses adaptive pacing by default. The rover sends progress reports every four sequence numbers. The base slows down if reports show gaps, or if the network cannot queue a message. A stalled sender can send occasional probes to restart feedback. Missed payloads still count against the result. The pacing control only affects the raw speed test. The receiver task and larger buffer also serve normal Wi-Fi traffic.

For an automated search, plug the base UART USB port into a computer and close other serial monitors. Select the link mode and radio setting first. Stop RTCM and walk logging. The tool pauses IP routing for each run and resumes an active tunnel afterwards, so use a direct USB connection. From the repository root, replace the port in these commands with your base port.

```sh
python -m pip install pyserial
python tools/sustain.py COM5
```

The tool tests the selected rate. It requires one 20-second confirmation on ESP-NOW or two consecutive 20-second confirmations at the same setting on direct Wi-Fi. Each must miss fewer than one message per thousand attempted. If adaptive Wi-Fi misses the target, five-second probes search for a lower ceiling, then the longer tests run again with some headroom. The result reports the lowest confirmed speed. Repeat at different distances and with your normal background traffic. To verify a specific ceiling, use `python tools/sustain.py COM5 --ceiling 500 --seconds 30`. The ceiling is in payload kb/s. It applies to that test only.

For individual tests, pause routing and send commands over USB serial at 115200 baud.

| Command | What it measures |
| --- | --- |
| `test 20 230` | 20 seconds of 230-byte payloads with normal pacing for the current link |
| `test 20 230 500` | Direct Wi-Fi with adaptive pacing and a 500 kb/s payload ceiling |
| `test 4 230 max` | Unpaced Wi-Fi saturation, useful for reproducing queue pressure |
| `linkstats` | Local Wi-Fi receive queue, rejected messages and socket counters on either board |

On direct Wi-Fi, a receive task on core 0 drains the socket into a 256-datagram PSRAM queue. The application checks each packet before accepting it. **Failed sends** never reached the network queue. **Missing after queue** counts queued messages the rover did not record. It can include lower-level network drops. **Overflow** counts full application queues. **Auth**, **old sequences**, **invalid** and **socket errors** count other events observed during the run. These are diagnostic clues and should not be added to the missing count. `linkstats` counters accumulate since boot, with queue peak reset at link startup and on the rover at the start of a run.

### S3 bench results

We tested two S3 N16R8 boards at close range with v6.35, encryption on, channel 6 and an 18 dBm power cap. The base stayed on its Wi-Fi uplink. RTCM was off. All speeds are in kb/s. The IP tunnel was paused for the payload tests and active for the echo tests.

| Mode | Payload pacing | Confirmed payload | Highest loss | TCP echo | UDP echo |
| --- | --- | ---: | ---: | ---: | ---: |
| ESP-NOW 18M | MAC completion | 2,061.5 | 0.0000% | 148.5 | 168.5 |
| ESP-NOW 6M | MAC completion | 1,489.6 | 0.0000% | 140.6 | 155.8 |
| ESP-NOW 1M | MAC completion | 397.7 | 0.0000% | 62.0 | 93.6 |
| ESP-NOW LR500 | MAC completion | 189.1 | 0.0000% | 59.3 | 65.2 |
| ESP-NOW LR250 | MAC completion | 106.2 | 0.0000% | 38.6 | 37.3 |
| Wi-Fi Auto | 700 ceiling | 594.2 | 0.0755% | 97.3 | 124.8 |
| Wi-Fi max 54M | 700 ceiling | 442.7 | 0.0826% | 111.0 | 107.1 |
| Wi-Fi max 11M | Adaptive | 565.2 | 0.0000% | 77.5 | 80.1 |

- **Confirmed payload** uses 230-byte messages. The table shows one 20-second confirmation for each ESP-NOW mode. For Wi-Fi, it shows the slower speed and higher loss from two passing 20-second confirmations at the same setting. Short exploratory runs are excluded.
- **TCP and UDP echo** each ran once for five seconds with no tunnel traffic limit. The base sent one 480-byte message at a time and waited for the reply. Each verified round trip counts 480 bytes. These figures depend on latency and can differ from streaming throughput.
- **Direct Wi-Fi** carries RangePair messages over encrypted UDP. The [Wi-Fi setting](rovers.md#set-the-maximum-direct-wi-fi-rate) limits which rates the radio can negotiate. A separate payload ceiling controls the raw test only. The fastest short run can exceed a rate that is repeatable under load.

Use these results as a starting point. For outdoor range, repeat the walk with each mode on the same route.

## Google satellite on Android

For a walk with internet access, plug the phone into the rover’s **USB to Serial** port using a data cable. Allow the app to use USB. The phone can stay on 5G or Wi-Fi. Serial carries board telemetry independently of IP routing. The separate USB Ethernet port can change the phone's internet route when sharing is on.

1. Enable [Google Map Tiles API](https://developers.google.com/maps/documentation/tile/get-api-key) in a Google Cloud project with billing. Restrict the key to the API, configure Android restrictions where supported and set a quota to limit usage. The key dialog shows the Android package and signing fingerprint.
2. Open **Map → Layers → Google satellite · online → Add Google key**. Enter the key on the phone. Select **Google satellite · online** as the map source.
3. Tap **Show map** and start a GPS walk outdoors or select a saved walk. Zoom in for more detail. The sensor overlay, distance and markers work on either map type.

**Privacy and costs** — Selecting this layer requests the visible map area and zoom from Google via the phone's internet connection. Google receives the requests, network address and API credentials. The app does not upload walk files or signal readings. It encrypts the key on the phone using Android Keystore. Use **Manage Google key → Remove key** to delete it. Map requests may incur charges. See [Google Maps terms](https://www.google.com/help/terms_maps/), [privacy policy](https://policies.google.com/privacy) and [tile usage and billing](https://developers.google.com/maps/documentation/tile/usage-and-billing).

This layer uses live imagery with provider attribution. It does not save Google imagery for offline use. Losing internet does not stop GPS recording. Switch to an imported image, MBTiles or the plain GPS plot if necessary.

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
3. For a phone GPS survey take the rover and open **Map → Start GPS walk**. The IP tunnel can stay on or off. **Rover walk** and **Base walk** record to the connected board without phone GPS. Accept the temporary routing pause for board walks or raw speed tests. Export board logs before rebooting. For USB serial export, accept a five-minute pause or export while the walk is still running. You can resume routing sooner under **IP routing** after saving the CSV.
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
