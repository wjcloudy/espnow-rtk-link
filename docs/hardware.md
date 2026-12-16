# Hardware and GPS

[← RangePair](../README.md)

For a first radio test, leave the receivers disconnected. When pings are working, wire the fixed receiver to the base and the mobile receiver to the rover.

[Boards](#choose-a-board) · [GPS wiring](#connect-the-receivers) · [Output options](#rover-destinations) · [Pin presets](#board-presets) · [LEDs](#status-leds) · [Diagnostics](#radio-scheduling-and-diagnostics)

## Choose a board

Read the chip, flash size and PSRAM size on your module before choosing a profile. The browser installer and PlatformIO use the same three profiles. For a retired C3 board, keep the older installer and its private backup.

| Environment | Board | GNSS RX / TX | BOOT | Local network |
| --- | --- | --- | --- | --- |
| range (default) | ESP32-WROOM-32U DevKitC | 16 / 17 | 0 | Wi-Fi |
| s3 | ESP32-S3-DevKitC-1, 8 MB | 16 / 17 | 0 | Wi-Fi or USB Ethernet |
| s3-n16r8 | ESP32-S3, 16 MB QIO flash and 8 MB octal PSRAM | 16 / 17 | 0 | Wi-Fi or USB Ethernet |

Choose the flash target in the installer. After installation, choose a wiring preset in **Pins & USB**. The preset only changes pin assignments.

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

Open [Link & corrections → Settings](https://192.168.4.1/rtk#settings) on the rover dashboard, or use **Link → Settings** in Android. Windows users can connect the base by USB and open **Tunnel + OTA → RTK + IP tunnel**. Under **RTK corrections**, set the base and rover baud rates independently and choose **Save on both boards**. The base stores the pair settings and advertises them to the rover, which confirms and saves the applied values. RTCM starts off. Rates range from 9600 through 1000000 baud, 8N1. A fast UART can overwhelm the radio. Filter the base output to the required corrections.

## Rover destinations

Choose a destination under **Rover output** and select **Apply output**.

* **GPS serial + TCP** sends validated frames to the configured rover TX pin. This is the default destination.
* **TCP only** suppresses GPS output. A single read-only raw TCP client can connect to 192.168.4.1 port 2101 on the local rover hotspot or S3 USB Ethernet in any enabled mode. No NTRIP or internet connection is needed. A slow client may be disconnected.
* **USB ↔ GPS + RTCM + TCP** is a temporary two-way serial bridge. Close the rover serial console and select it over Wi-Fi. USB stays at 115200. The rover inserts complete corrections after an 8 ms pause in host input. This is a byte-stream bridge. Leave gaps between commands, avoid uninterrupted host transfers and keep GPS replies within USB capacity. Heavy traffic can lose bytes. Return to a different output over Wi-Fi or reboot to restore the console. USB dashboard polling and GPS injection cannot share the rover USB port.

## Where to find RTCM settings

Open **Network → Link & corrections** in the web dashboard or tap **Link** on Android. **Diagram** opens first. On phones, tap a board to expand its ports. Desktop starts with both boards expanded. **Settings** controls the correction stream, **Diagram** shows the path through the radio, and **Statistics** shows delivery and errors. Bookmarks to `/rtk` still open this page. From v6.32, the menu and stylesheet travel with the page so they load together over a weak radio link.

## Run corrections and IP traffic together

1. Choose **Link → Settings** on Android or [Link & corrections → Settings](https://192.168.4.1/rtk#settings) in the rover dashboard. From Windows open **Tunnel + OTA → RTK + IP tunnel**.
2. Set **Base RX** and **Rover TX** to their receivers’ serial speeds. Choose **Save on both boards**. Open **Rover output** for TCP-only delivery or USB injection on the rover.
3. For internet access, configure **Base Wi-Fi** before starting the tunnel. You can skip this for local access between the two ends.
4. Open **IP routing** and confirm the tunnel setting. The RTK status and IP status are independent. You can change baud rates with the tunnel running. Use **Radio settings** to change the radio rate while connected. Pause routing before joining another Wi-Fi network.
5. On Android or web, check **Diagram** for the live path and **Statistics** for frame counts and packet drops. **IP bandwidth limit** under the tunnel has its own save button. Corrections retain priority.

On Windows, **Setup wizard** lets you select the base COM port, checks the rover reply and opens the relevant monitor, RTK or tunnel controls. Apply radio changes in **Monitor**.

## Board presets

First select the [correct flash target](#choose-a-board) for the chip and memory. The wiring preset is a separate, reversible setting. It does not change the firmware target, USB mode, network credentials, receiver baud rates or LED brightness.

1. With encryption enabled, stop USB injection and turn corrections off under **Link & corrections → Settings**. Leave both boards powered and in range.
2. Open **Hardware → Pins & USB** in the browser, **Menu → Pins & USB** on Android or **Tunnel + OTA → RTK + IP tunnel → GPS receiver & pins** on Windows.
3. Choose the **base** or **rover**. Only presets for that board family appear. Check the GPIO preview, choose **Apply preset** and confirm. Repeat for the other board if needed. Select **Custom pins** for different wiring.
4. Use **Status LEDs → Test saved LEDs** to check the pixel and indicator. Power off before changing wires. Restore the receiver speeds in **Link & corrections → Settings** afterwards.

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

For GPS modes, enable serial in **Link & corrections → Settings** and wire receiver TX to the selected board's RX. Enable NMEA GGA output at the configured speed. RangePair checks the sentence checksum and extracts only quality and satellites used. GPS and MSM readings turn dark after five seconds without valid data. A corrections-only wire to receiver RX cannot provide a GPS fix indication.

## Radio scheduling and diagnostics

The live diagram shows the two endpoints, ESP-NOW signal, the one-way correction stream and the two-way IP route. Active status reflects reported state. A UART frame count measures writes to the driver. It cannot establish that a GPS accepted an update or achieved RTK fix.

* Correction input has a 16 KiB UART driver buffer. The base queues 8 complete frames, or 24 in the expanded N16R8 profile. Overflow replaces the oldest. The rover has a 4-frame output queue (12 with expanded buffers) and a 4 KiB UART TX buffer. Frames older than 1.5 seconds are discarded before dispatch. Age on the rover page measures time since local CRC validation, independent of GNSS epoch time.
* The decoder checks sync, reserved bits, length and CRC-24Q. Frames up to 1029 bytes travel in signed fragments carrying up to 212 RTCM bytes. The rover verifies the assembled frame again. The acknowledgement timer includes queueing and return transit. Acknowledgements cover reassembly, not physical serial delivery.
* Under sustained correction load the base offers the IP queue one send after four correction fragments. Idle correction slots are available to IP. This policy assigns opportunities, with no guaranteed bandwidth ratio. Each direction has its own 6-packet IP queue (24 with expanded buffers). The optional IP limit paces 208-byte slices per direction, including small packets at a full slot cost. Zero disables the cap. Return traffic, acknowledgements, radio retransmissions and both Wi-Fi APs share the same channel.
* Start or stop routing under **IP routing** on the web, **Menu → Tunnel & IP tests** on Android or **Tunnel + OTA** on Windows. The base AP is 192.168.5.1 and the rover AP is 192.168.4.1. TCP/UDP echo runs on port 5090 while routing. The local rover dashboard uses HTTPS on port 443. The tunnel joins the two LANs. Use trusted clients and keep the pair password private. Turning off ESP-NOW encryption suspends corrections and routing. Raw benchmarks require RTCM and the tunnel off. Firmware updates interrupt radio service.
* The rover reports the UART backlog, UART drops and frames accepted by the driver separately. Radio ACKs confirm frame reassembly. Only the receiver can confirm correction use and an RTK fix.
* Counters are per boot. The base and rover can restart independently. Compare deltas across a test window. Simulation counters are separate from real data. The drop count covers local queue, transmit and assembly failures. Check both frame totals too.

## S3 N16R8 memory profile

The [N16R8 module](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) has 16 MB of flash and 8 MB of octal PSRAM. The N16R8 target checks PSRAM at startup. It moves the correction queue, IP packet buffers, rover log and CSV snapshot to external memory. From v6.37, the N16R8 profile also puts the large TLS record buffers in PSRAM. Small TLS allocations and handshake state still use internal RAM. See [Espressif’s external RAM guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/external-ram.html).

| Capacity | Standard | N16R8 with PSRAM |
|---|---:|---:|
| Base RTCM queue, frames | 8 | 24 |
| Rover UART queue, frames | 4 | 12 |
| Rover UART RX buffer | 4 KiB | 16 KiB |
| IP transmit queue, packets | 6 | 24 |
| HTTPS client sessions | 1 | Up to 5 |

The N16R8 layout has two 6.25 MiB application slots. The 8 MB S3 can now use both full 3.1875 MiB slots. Use USB for the first upgrade from an older build if the application exceeds its previous 1.25 MiB limit. The original 4 MB ESP32 keeps two 1.25 MiB slots. The boot console reports **expanded=1** when allocation succeeds. Otherwise the standard limits apply. Extra buffering helps absorb bursts. The radio rate and the 1.5-second correction expiry remain unchanged.

### Check HTTPS connections

With [optional HTTP access](networking.md#optional-http-access) enabled, the board limits HTTPS to two sessions to leave sockets for both protocols. Each open browser tab can use several HTTPS connections, especially during navigation. If all slots are in use, the server can close the least recently used connection. The N16R8 selects five slots with at least 112 KiB free internal RAM or two with 88 KiB. Both need a 24 KiB internal block and a 256 KiB PSRAM block when the server starts. Other configurations use one slot. Hidden browser tabs pause dashboard polling to leave room for active users.

On an N16R8, send `tlsstats` over the USB serial console at 115200 baud. Compare `active` with `slots` and check the cumulative number of successful sessions in `opened`. The `records_psram` counter tracks large buffer allocations. A rising `fallbacks` count means PSRAM requests failed and the firmware tried internal RAM. These counters describe dashboard connections. They do not measure IP tunnel traffic.
