<h1 align="center">RangePair · ESP-NOW RTK Link</h1>

<p align="center">Send RTCM corrections to a rover, route IP traffic and measure radio range with two ESP32 boards.</p>

<p align="center">
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/ci.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/ci.yml/badge.svg?branch=main" alt="Firmware and dashboard builds"></a>
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml/badge.svg?branch=main" alt="Android and Windows builds"></a>
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml/badge.svg?branch=main" alt="Installer and firmware packages"></a>
  <img src="https://img.shields.io/badge/targets-ESP32%20%7C%20C3%20%7C%20S3-107e70" alt="ESP32, C3 and S3">
</p>

<p align="center"><a href="https://wjcloudy.github.io/espnow-rtk-link/">Install from browser</a> · <a href="#provision-a-new-pair">Build from source</a> · <a href="#configuration-apps">Get the apps</a> · <a href="#connect-the-receivers">Wire the receivers</a> · <a href="#bench-checks">Test the link</a></p>

## Guided setup

Start with **New pair** in the browser installer for two blank boards. Choose a hardware profile, identify the base and rover, then save your private backup. Verify each USB install before opening the rover wizard.

For boards already paired, open **Setup wizard** on the dashboard or in the Android app. Choose a range walk, speed test, RTK corrections or an IP tunnel. The wizard checks for a recent base reply. You can test the rover LED, enable encryption and try a radio rate. Keep the existing rate to skip changes. Saving also preserves the current power and ping interval across restarts. Review the live settings before opening your chosen task.

On Windows, **Setup wizard** connects to the base COM port and checks the rover reply. It opens the relevant monitor, RTK or tunnel controls. Apply radio changes in Monitor.

| Task | Where to go |
| --- | --- |
| Record distance and signal with GPS | Android → Map → Start GPS walk |
| Measure signal without a phone GPS fix | Range walk or Android → Rover walk |
| Change the source of corrections | RTK corrections → Correction settings |
| Wire a GPS or choose S3 USB Ethernet | Pins & USB |
| Join a home network | Base Wi-Fi |
| Change how the phone connects | Rover hotspot or Android → USB & hotspot |
| Compare radio rates or routed throughput | Speed test for ESP-NOW, IP tunnel for TCP and UDP |

## Browser setup and updates

Open the [RangePair installer](https://wjcloudy.github.io/espnow-rtk-link/) on a computer with Chrome or Edge. Connect two matching boards over USB. Select the hardware profile, identify each role and save the private JSON backup. Each USB install erases the selected board after confirmation. Use the UART connector on dual-port boards. The USB Ethernet profiles require a compatible host. Confirm PSRAM and flash specifications from the module label.

The browser generates a separate Wi-Fi password, dashboard login, certificate and radio keys for each pair. Keep the backup offline. Only open it in an installer you trust. The blank firmware templates are unusable until the installer fills in the pair identity and rebuilds the image digest.

### Update an existing pair

1. While online, open [Update a pair](https://wjcloudy.github.io/espnow-rtk-link/#update) in Chrome or Edge. Choose your private JSON backup. The installer reads the latest successful main build from GitHub Pages, checks its digest and prepares a private package locally. **Check for updates** refreshes the build.
2. Keep the tab open, switch to the rover hotspot and choose **Open rover**. Check the certificate, then log in. The two tabs transfer an encrypted package. This handoff requires the hosted installer and rover v6.9 or newer.
3. In **Firmware**, choose **Rover only**, **Base over ESP-NOW** or **Both boards**. Save walks and stop tests and the tunnel. Confirm the selection and keep both powered. With both selected, the rover waits for the base to restart and verify its image before it installs locally. The boards must share a build profile. Installation always requires confirmation.

If the browser blocks the handoff, or for a v6.8 rover, download the **.rpu** file while online. Choose the file in the rover dashboard or in Android under **Menu → Firmware**. The Android app also offers its bundled WROOM image. Keep the .rpu file private because it contains pair credentials.

### Copy firmware between boards

Windows **Tunnel + OTA → Rover firmware** offers a choice of ESP-NOW or hotspot. **ESP-NOW** uses the USB-connected base as the source, even when the rover hotspot is off. **Hotspot** uses a direct Wi-Fi connection from the base. This option requires the rover hotspot on and the base uplink off. The Windows build must contain the manifest for the exact firmware running on the base. **GitHub updates** opens the online installer for a newer build.

For v6.9 and later, the USB command `relay confirm <manifest-hex>` on either board sends its verified running image to the other board over ESP-NOW. Supply the matching 108-byte .sig as 216 hexadecimal characters. Keep the encrypted link active and stop the tunnel, walks and tests first. Check the destination version and resumed pings after reboot.

### Pair authentication and older firmware

Starting with v6.10, updates use HMAC-SHA256 with the existing pair secret. There is no separate firmware signing key to create or store. Both boards check the target, revision and firmware digest. Anyone with the pairing secret can prepare firmware, so protect the backup, trust the build source and keep customised images private.

A v6.9 or older installation that supports wireless updates still requires its original signature for the transition. Load its old JSON backup and select **Updating a board still on v6.9 or earlier** for that update only. For source builds, pass the original PEM with the optional --key argument. Older S3 Ethernet-only profiles need a wired reinstall when changing firmware profiles. Export walks and settings before erasing flash.

[CI packages](https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml) contain all four profiles. Version tags also publish a ZIP on [Releases](https://github.com/wjcloudy/espnow-rtk-link/releases). Serve the extracted installer from localhost or HTTPS for offline use. Website assets and JavaScript dependencies are bundled locally. Public app previews use separate disposable credentials.

## GPS receiver and pin assignments

Select **GPS receiver** in the web menu or **Menu → RTK link & GPS → GPS receiver** on Android. On Windows open **Tunnel + OTA → RTK + Wi-Fi → GPS receiver & pins**. Choose base or rover, receiver model and current baud. Check the exact command and destination before confirming. The pin menu controls GPS RX, GPS TX and the PWM LED separately on each board. Disable corrections before editing pins. Physical BOOT, serial console, USB and memory pins are reserved. Use the available pins for the selected module and avoid other attached hardware.

Connect ESP TX to receiver RX as well as receiver TX to ESP RX for commands and replies. Select the correct current baud when corrections are off. An active stream uses its configured baud. Stop USB injection before sending. The paired control path authenticates requests, rejects stale requests and reports UART delivery separately from the first matching reply. A receiver may ignore a command. Verify the actual receiver state before relying on it.

The [RTK1010 presets](https://github.com/wjcloudy/rtk1010-router) cover queries, fix and output rates, role and correction source. No power-cycle or factory reset is issued. [Unicore N4 commands](https://en.unicore.com/uploads/file/20241219/Unicore_Reference_Commands_Manual_For_N4_High_Precision_Products_V2_EN_R1.4.pdf) include mode, RTCM message selection, COM port baud and explicit save. Supported commands vary by module and firmware. Changing a receiver baud may require updating the matching ESP serial speed. Averaging a base position starts a new local reference and does not provide a surveyed position.

## Web dashboard

See the base and rover together. Follow RTCM frames from the base UART to the rover, check the Wi-Fi uplink and see which network ports are active.

![RTK dashboard showing the base and rover, ESP-NOW path, UARTs, uplink and IP tunnel](docs/screens/link.png)

Compare signal strength in both directions, check round-trip time and change the rate, power or LED brightness. These screenshots use simulated telemetry.

![Live signal history and radio controls in the rover dashboard](docs/screens/signal.png)

## Configuration apps

* [Android source](clients/android) includes USB and hotspot control, offline maps, GPS walks, two-point image alignment, signal heatmaps and the firmware installer.
* [Windows source](clients/desktop) includes the USB console, range and speed tests, live RTK status, Wi-Fi settings and the rover updater.
* [Download CI previews](https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml?query=branch%3Amain) from **Artifacts** on a successful run. Sign in to GitHub and choose **RangePair-Android-demo** or **RangePair-Windows-demo**. Extract the ZIP before installing the APK or running the EXE. Artifacts expire after 14 days.

The preview apps use synthetic board addresses and disposable identities. They cannot authenticate to a real pair. The Android preview has a separate package name and an ephemeral signing key. Remove only the previous **RangePair Demo** before installing a newer demo. To control your boards, [build a private copy](#provision-a-new-pair) with their own keys. Keep the Android signing key for in-place upgrades.

## Private builds

This repository contains source templates. Provision your own boards before flashing. Never publish a generated app, QR code, firmware image, signing key, map or survey. The firmware and companion packages contain credentials specific to the pair. The sample MACs are synthetic. The device SSID and password are generated locally.

### Dashboard login and upgrades

Join the rover hotspot and open [the dashboard](https://192.168.4.1/). Base recovery uses [192.168.5.1](https://192.168.5.1/). Both require HTTPS and a separate login. Use **admin** and the generated dashboard password. Find it and the certificate SHA-256 fingerprint under **Menu → USB & hotspot → Show private web login** on Android or **Web login** in the Windows hotspot dialog. Verify the entire fingerprint in your browser before accepting the self-signed certificate or entering credentials. If the browser hides it, use the paired app. Close the private browsing session to clear cached credentials. BOOT reset retains this identity.

Android and the master relay verify the provisioned certificate before sending credentials, settings or firmware. Windows uses USB for control. The classic ESP32 serves one HTTPS session at a time. A second client can displace an idle connection. The optional raw RTCM subscriber on port 2101 and diagnostic echo on 5090 are separate data services. Keep both LANs private.

To upgrade a pre-6.7 pair, restore its original pairing and signing material, run `python tools/management.py` once, and back up the new header securely. Build both boards and clients together. Install 6.7 by USB on each board first. Older HTTP clients and updaters cannot manage 6.7. The Android USB installer checks the paired WROOM identity and the classic partition table before writing. Use wired PlatformIO for different boards or layouts. For a paired wireless update, the new boot must pass local checks and receive authenticated peer traffic within 40 seconds or request rollback. A standalone rover update with no active peer can validate locally. Keep both units powered throughout.

## Choose a PlatformIO target

| Environment | Board | GNSS RX / TX | BOOT | Local network |
| --- | --- | --- | --- | --- |
| range (default) | ESP32-WROOM-32U DevKitC | 16 / 17 | 0 | Wi-Fi |
| c3 | ESP32-C3-DevKitM-1 | 4 / 5 on UART1 | 9 | Wi-Fi |
| s3 | ESP32-S3-DevKitC-1, 8 MB | 16 / 17 | 0 | Wi-Fi or USB Ethernet |
| s3-n16r8 | ESP32-S3, 16 MB QIO flash and 8 MB octal PSRAM | 16 / 17 | 0 | Wi-Fi or USB Ethernet |

### S3 USB modes and flashing

Choose an image for the chip and flash layout. The 16 MB S3 build also enables octal PSRAM. Base and rover use the same image. Switching between Wi-Fi and Ethernet needs a restart, with no change of firmware.

- The default is Wi-Fi plus native USB serial (CDC). Under **RTK link → Pins**, select the base or rover. Only boards that announce native USB support show the additional controls. Windows exposes them under **GPS receiver & pins**. Stop the tunnel and walks first. The console commands **lan usb** and **lan wifi** also save and restart the selected board.
- Ethernet mode exposes USB networking (CDC-NCM) and USB serial (CDC-ACM) together on the native connector at GPIO19/20. The UART bridge remains available for service. Rover GPS injection uses the native serial interface on an S3. Leave injection mode before issuing console commands. If the host lacks an NCM driver, select Wi-Fi.
- Prefer flashing through the separate **UART** port. Close the serial monitor and select the bridge COM port. If only the native **USB** port is available, hold BOOT, tap and release RESET or EN, release BOOT, then select the newly enumerated ROM download port. Flash the matching image, then tap RESET. The application COM port can have a different number from the download port. Do not select an Ethernet adapter as a serial device. See the [Espressif DevKitC guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
- BOOT reset on a running board selects Wi-Fi recovery. Use a USB data cable, verify the board markings, and leave the boot straps at valid levels.

A board uses one local interface at a time. The other end can use either transport. The base can still join upstream Wi-Fi. CDC-NCM requires host driver support. The rover serves DHCP and the dashboard at [192.168.4.1](https://192.168.4.1/). The base serves DHCP at 192.168.5.1. Use separate hosts to test the link. Start the tunnel and check TCP/UDP port 5090 on the opposite board. A host with another default gateway may need a route for the opposite /24 via its local board. USB connected indicates enumeration only. Verify the DHCP lease and bidirectional traffic separately. The native device implementation needs physical testing on each hardware and OS combination.

### S3 N16R8 memory profile

The [N16R8 module](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) has 16 MB of flash and 8 MB of octal PSRAM. The N16R8 target checks PSRAM at startup. It moves the correction queue, IP packet buffers, rover log and CSV snapshot to external memory. The ESP-IDF build still uses internal RAM for TLS. See [Espressif’s external RAM guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/external-ram.html).

| Capacity | Standard | N16R8 with PSRAM |
|---|---:|---:|
| Base RTCM queue, frames | 8 | 24 |
| Rover UART queue, frames | 4 | 12 |
| Rover UART RX buffer | 4 KiB | 16 KiB |
| IP transmit queue, packets | 6 | 24 |
| HTTPS client sessions | 1 | Up to 2 |

The boot console reports **expanded=1** when allocation succeeds. Otherwise the standard limits apply. A second TLS session requires at least 160 KiB of internal free memory and an 80 KiB contiguous block when the server starts. Extra buffering helps absorb bursts. The radio rate and the 1.5-second correction expiry remain unchanged. Both profiles still need physical S3 testing.

## Channel following

The [S3 Wi-Fi driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/wifi-driver/overview.html) shares one home channel across station and AP. ESP-NOW must use that channel too. Native USB frees airtime on the local network but adds no second radio.

Select a personal network in the scan list and choose **Move, join and save**. The dialog names the old and new channels. Cancelling leaves the radios alone. Typed names use the current channel. Base recovery remains a local operation. Save the same channel on the rover before leaving recovery.

On loss of the saved network, the base first checks the current channel. If missing, it scans more widely and selects a supported matching SSID on channels 1–11. It pauses an active tunnel for a move and requests it again afterwards. Radio service and corrections may pause and existing TCP sessions may need reconnecting. The rover must agree before retuning. If the new link fails, both return to the old channel or resolve an interrupted commit using the saved channel pair. If association fails after a move, the base tries to move both back and keeps the previous credentials. A walk, update, busy radio or unreachable peer can delay the move. **Pause** disables automatic reconnect and following. A network that moves exclusively to channel 12 or 13 requires changing the router to a supported channel.

## Configure the base from either end

1. Join the rover hotspot and open [the configuration page](https://192.168.4.1/rtk), or open **Menu → RTK link & GPS** on Android. In Windows connect the master over USB and open **Tunnel + OTA → Wi-Fi uplink**.
2. Stop the IP tunnel. Select **Configure base Wi-Fi → Scan at the base**. A manual scan briefly interrupts corrections and pings. The master reports up to 12 SSID and channel combinations. Results expire after two minutes. Use a visible personal Wi-Fi network on a usable channel. The pair supports channels 1–11.
3. Choose the desired scan result. If its channel differs, confirm the pair move when joining. Reconnect after the hotspot restarts. Use an upstream subnet that does not overlap 192.168.4.0/24 or 192.168.5.0/24.
4. Enter the password and select **Join and save**. The master checks the network and local address before replacing its single saved profile. The diagram reports association, IP, RSSI and sharing status. Association alone does not guarantee internet access. Automatic retries back off up to 60 seconds. **Pause** persists across reboot, **Reconnect** re-enables retries, and **Forget** clears the stored profile. Pause the uplink for direct Wi-Fi OTA and client tests.
5. Start the encrypted tunnel to provide outbound IPv4 access through the base. The base AP is separate from its upstream station. Turning the tunnel off leaves the upstream station connected. While the uplink is unavailable the two local networks can still communicate. The master uses IPv4 address translation. Unsolicited connections from a home LAN to rover clients are not provided.
6. Join the rover hotspot, keep the phone on Wi-Fi despite any no-internet prompt, then run **Tunnel → Check both IPs** and the echo tests. To test forwarding separately, open a known service by its numeric home LAN address. If Android chooses mobile data, temporarily disable it for this check. Confirm the service allows LAN clients.

Credentials travel over the local USB connection or pinned HTTPS in the app or browser HTTPS on the password-protected hotspot, then over the paired encrypted and authenticated radio link. Use trusted clients. SSIDs may be visible in diagnostics. The password is never included in telemetry. The base uses the ESP32 Preferences namespace in NVS. The standard build does not enable flash encryption. Keep physical access controlled. The Windows join QR is generated locally at build time from the provisioned pair settings. Never deploy old binaries to a newly provisioned pair.

## Reset and recovery

Hold BOOT on a running board for 10 seconds and release after the LED starts flashing. Do this while idle. The action clears that board's application settings, restarts it and clears its in-memory logs. It keeps the installed firmware, paired identity, hotspot password and dashboard login. Android maps and files are on the phone. To completely reset both ends, reset the base first and then the rover. A rover can receive current settings again from a running base.

* Rover reset restores the normal hotspot and [dashboard](https://192.168.4.1/). In Wi-Fi mode a short 2–5 second hold and release toggles Wi-Fi while the tunnel is off. A 5–10 second hold cancels the short action.
* Base reset opens **RangePair-Base** with the existing hotspot password and [base recovery](https://192.168.5.1/). Use the Wi-Fi controls, then choose **Finish setup and restart**, or hold BOOT for two seconds and release. Recovery mode persists until exited. Changing channel in recovery applies only to the base. Resetting both boards restores channel 6, encrypted radio, default ping and RTCM off. To enter and exit recovery without clearing settings use the base USB console commands **wifi setup** and **wifi finish** with the tunnel off.
* Android **Menu → Display → Keep screen on** remembers its choice. The flag only applies while the app is visible.

## Connect the receivers

The wiring below applies to WROOM and S3. Substitute the UART1 pins above on C3.

Use a 3.3 V UART and a common ground at each end. Check the receiver's actual COM2 voltage and pinout before wiring. Attach antennas before powering the radios.

| End | ESP32 | Connect to |
| --- | --- | --- |
| Base | GPIO16, UART2 RX | GNSS TX with RTCM3 enabled |
| Rover | GPIO17, UART2 TX | GNSS COM2 RX configured for RTCM3 |
| Rover, optional | GPIO16, UART2 RX | GNSS COM2 TX for USB replies |
| Both | GPIO2 | Optional external LED with series resistor |

Open the rover hotspot dashboard at [192.168.4.1/rtk](https://192.168.4.1/rtk), or use **Menu → RTK link & GPS** in Android. Windows users can connect the base by USB and open **Tunnel + OTA → RTK + Wi-Fi**. Select the base and rover baud rates separately and save. The base stores the pair settings and advertises them to the rover, which confirms and saves the applied values. RTCM starts off. Rates range from 9600 through 1000000 baud, 8N1. A fast UART can overwhelm the radio. Filter the base output to the required corrections.

### Rover destinations

* **GPS COM2 + TCP** sends validated frames to GPIO17. This is the default destination.
* **TCP only** suppresses GPS output. A single read-only raw TCP client can connect to 192.168.4.1 port 2101 on the local rover hotspot in any enabled mode. No NTRIP or internet connection is needed. A slow client may be disconnected.
* **USB ↔ GPS + RTCM + TCP** is a temporary two-way serial bridge. Close the rover serial console and select it over Wi-Fi. USB stays at 115200. The rover inserts complete corrections after an 8 ms pause in host input. This is a byte-stream bridge. Leave gaps between commands, avoid uninterrupted host transfers and keep GPS replies within USB capacity. Heavy traffic can lose bytes. Return to a different output over Wi-Fi or reboot to restore the console. USB dashboard polling and GPS injection cannot share the rover USB port.

### Radio scheduling and diagnostics

The live diagram shows the two endpoints, ESP-NOW signal, the one-way correction stream and the two-way IP route. Active status reflects reported state. A UART frame count measures writes to the driver. It cannot establish that a GPS accepted an update or achieved RTK fix.

* Correction input has a 16 KiB UART driver buffer. The base queues 8 complete frames, or 24 in the expanded N16R8 profile. Overflow replaces the oldest. The rover has a 4-frame output queue (12 with expanded buffers) and a 4 KiB UART TX buffer. Frames older than 1.5 seconds are discarded before dispatch. Age on the rover page measures time since local CRC validation, independent of GNSS epoch time.
* The decoder checks sync, reserved bits, length and CRC-24Q. Frames up to 1029 bytes travel in signed fragments carrying up to 212 RTCM bytes. The rover verifies the assembled frame again. The acknowledgement timer includes queueing and return transit. Acknowledgements cover reassembly, not physical serial delivery.
* Under sustained correction load the base offers the IP queue one send after four correction fragments. Idle correction slots are available to IP. This policy assigns opportunities, with no guaranteed bandwidth ratio. Each direction has its own 6-packet IP queue (24 with expanded buffers). The optional IP limit paces 208-byte slices per direction, including small packets at a full slot cost. Zero disables the cap. Return traffic, acknowledgements, radio retransmissions and both Wi-Fi APs share the same channel.
* Start or stop routing under **Network** or **Tunnel**. The base AP is 192.168.5.1 and the rover AP is 192.168.4.1. TCP/UDP echo runs on port 5090 while routing. The local rover dashboard uses HTTPS on port 443. The tunnel joins the two LANs. Use trusted clients and keep the pair password private. Turning off ESP-NOW encryption suspends corrections and routing. Raw benchmarks require RTCM and the tunnel off. Firmware updates interrupt radio service.
* The rover reports the UART backlog, UART drops and frames accepted by the driver separately. Radio ACKs confirm frame reassembly. Only the receiver can confirm correction use and an RTK fix.
* Counters are per boot. The base and rover can restart independently. Compare deltas across a test window. Simulation counters are separate from real data. The drop count covers local queue, transmit and assembly failures. Check both frame totals too.

## CI and verification

GitHub Actions runs native C++ tests with AddressSanitizer and UndefinedBehaviorSanitizer, checks the dashboard and Android scripts, then checks all four firmware profiles in independent jobs. Each job creates disposable test credentials. It checks package authentication, wrong target rejection and tampering. The firmware workflow publishes no images. A separate Windows runner builds the two preview apps using disposable credentials and verifies the APK signature. The disposable preview inputs are retained for one day for the Windows build. The APK and EXE previews remain available for 14 days. Run the host tests on Linux with the commands in .github/workflows/ci.yml. The simulated uplink test uses the production scheduler with fake time, station, storage and peer responses.

To regenerate the screenshots, install Playwright with Chromium and run `node tools/screenshots.cjs` from the repository root. Inspect both images before updating their SHA-256 entries in `tests/privacy.py`. The check rejects other binary files and unreviewed screenshots.

## Provision a new pair

Use Python 3.10+, cryptography, PlatformIO and the pinned pioarduino platform. Run from the project root. Replace example addresses with actual station MACs and replace BASE_PORT and ROVER_PORT with the actual serial ports.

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

For other boards, specify the environment on both build and upload, for example `pio run -e s3-n16r8` and `pio run -e s3-n16r8 -t upload --upload-port BASE_PORT`. Package it with python tools/sign_update.py --target s3-n16r8 --image .pio/build/s3-n16r8/firmware.bin. To verify, supply just the target. Use wired flashing for mixed-target pairs or changing profiles. The bundled Android and Windows updater assets are for the original range target.

Keep the generated src/pair_config.h, src/update_key.h and src/management_key.h private and backed up. Restore them for an existing pair. The hotspot details are in pair_config.h. Updates and staged apps live in ignored dist/. Bump RELEASE_ID, reported revision and app versions for subsequent releases. Rerun embed.py after changing the web UI.

On Windows run dist/clients/desktop/build.cmd with .NET Framework 4. For Android use the staged android/build.ps1 with -Sdk and -Keystore, a JDK on PATH, Android platform 35 and build tools 35.0.0. Supply RANGEPAIR_STORE_PASS through the local environment. Keep the same Android signing identity for updates. Local photo maps work offline. The default GPS plot has no preset location. Import a photo or MBTiles pack on the phone. To bundle an optional north-up, geographic PNG locally, pass `--overview FILE --bounds WEST SOUTH EAST NORTH` to tools/clients.py. Bounds are decimal degrees. Keep staged clients and logs private.

## Bench checks

USB console at 115200. Run these commands individually on the base. Wait for changes to synchronise. On boot both processors run CRC, resynchronisation, maximum frame length and MSM mask checks. tests/rtcm.cpp provides an additional host test.

| Command | Result |
| --- | --- |
| status / rtk | Radio status or detailed correction telemetry, one command per line |
| rtk set 115200 48 1000000 | Base 115200, IP cap 48 kbit/s per direction, rover 1 Mbaud |
| rtk set 0 0 | Disable RTCM and uncap IP |
| rtk test 28 | With real input off, send 28 CRC-valid synthetic frames at 2 Hz alternating 188 and 1029 bytes. They never reach the GPS or RTCM TCP client. |
| tunnel on / tunnel off | Enable or disable the IP route |
| probe auth | Check closed port 80, rejected dashboard and upload logins, rejected certificate mismatch and successful authenticated HTTPS. Pause uplink and tunnel first. |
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
