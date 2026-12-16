# RangePair

**Send RTK corrections and TCP/IP traffic over one ESP-NOW radio link.**

<p align="center">
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/ci.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/ci.yml/badge.svg?branch=main" alt="Firmware and dashboard builds"></a>
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/apps.yml/badge.svg?branch=main" alt="Android and Windows builds"></a>
  <a href="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml"><img src="https://github.com/wjcloudy/espnow-rtk-link/actions/workflows/installer.yml/badge.svg?branch=main" alt="Installer and firmware packages"></a>
  <img src="https://img.shields.io/badge/targets-ESP32%20%7C%20S3-107e70" alt="ESP32 and S3">
</p>

RangePair uses two ESP32 boards. The **base** stays with your fixed GPS receiver. The **rover** travels with your mower, robot or survey equipment.

The base sends GPS corrections (RTCM3) to the rover. The optional **IP tunnel** lets you reach the rover from home or give a field computer internet access. Both can run together. Corrections get priority.

[**Install a new pair**](https://wjcloudy.github.io/espnow-rtk-link/#setup) · [Update an existing pair](docs/updates.md) · [Releases](https://github.com/wjcloudy/espnow-rtk-link/releases)

| What you want to do | Where to start |
| --- | --- |
| Test the radio with two boards | **Live signal** shows automatic pings. |
| Map signal strength on a phone | **Android → Map → Layers** for [online satellite imagery](docs/field.md#google-satellite-on-android) or [offline images](docs/field.md#map-a-walk-offline-on-android) |
| Send corrections to a GPS receiver | **Link & corrections → Settings** |
| Reach the rover from the base network | **IP routing** |
| Give rover devices internet access | **Base Wi-Fi** first, then **IP routing** |

For a first test, you only need the boards and a browser. You can add GPS receivers later.

## Install two new boards

> **Already paired?** [Open the dashboard](#open-the-dashboard) or [update the pair](docs/updates.md). Creating a new pair changes the keys. A fresh USB install erases settings and walks.

1. Use two matching boards from the [supported profiles](docs/hardware.md#choose-a-board). Connect any external antennas, then both USB data cables. Use **UART** on a dual-port S3.
2. Open [New pair](https://wjcloudy.github.io/espnow-rtk-link/#setup) in desktop Chrome or Edge. Choose your board profile. Select **Identify base** and **Identify rover**, choosing a different port for each.
3. Select **Create pair and download backup**. Keep the JSON file private. You’ll need it for updates. Open **Show private login and certificate fingerprint** and save the fingerprint.
4. Confirm you saved the backup. Select **Install on base**, then **Install on rover**. Leave both powered.

## Open the dashboard

A new pair starts with one hotspot on the rover. Join it from a phone or laptop and stay connected if the device reports no internet.

| First connection | Factory setting |
| --- | --- |
| Wi-Fi name | `RangePair-XXXX` (the suffix identifies your rover) |
| Wi-Fi password | `RangePair-Setup` |
| Dashboard | [https://192.168.4.1/](https://192.168.4.1/) |
| Username | `admin` |
| Dashboard password | `RangePair-Admin` |

Before signing in, [check the certificate fingerprint](docs/updates.md#dashboard-login-and-upgrades) against the one you saved.

**Both default passwords are public.** Select **Change passwords** on the rover, set two different passwords and rejoin the hotspot.

The S3 N16R8 also offers [optional HTTP access](docs/networking.md#optional-http-access) under **Connections**. Leave it off on shared networks.

Check **Live signal**. If the confirmed ping count rises, the link is working. Choose **Setup wizard** for guided setup or **Link & corrections** for the live diagram.

![The live diagram shows corrections going to the rover and IP traffic moving both ways over the same radio. Readings are simulated.](docs/screens/link.png)

[See the phone layout](docs/screens/link-mobile.png) · Tap **Ports** to inspect either board.

## Send corrections

1. [Check the wiring](docs/hardware.md#connect-the-receivers). With the default pins, connect the fixed receiver’s TX to base **GPIO16** and rover **GPIO17** to the mobile receiver’s RX. Use 3.3 V serial and a shared ground at each end.
2. Enable RTCM3 output on the fixed receiver. In **Link & corrections → Settings**, match **Base RX** and **Rover TX** to their respective receivers’ baud rates. The rates can differ. Select **Save on both boards**.
3. Open **Statistics** and check that the frame counters increase. Check the mobile receiver itself for an RTK fix.

## Connect to your home network

**Give the rover internet access.** With routing off, open **Base Wi-Fi** and join your 2.4 GHz router. Confirm any channel change, then enable **IP routing**. The base gets an address from your router. Devices on the rover keep their own `192.168.4.x` addresses.

**Open a dashboard from home.** [Enable the S3 base dashboard](docs/networking.md#s3-base-dashboard-on-home-wi-fi) to reach the base directly. To reach the rover, [forward a port on the base](docs/networking.md#access-a-rover-device-from-home) and leave the tunnel on.

## Guides

These guides describe the current source. The hosted installer may have an earlier version.

| I want to… | Guide |
| --- | --- |
| Choose a board, wire a receiver or set LEDs | [Hardware and GPS](docs/hardware.md) |
| Choose between Wi-Fi, USB serial and USB Ethernet | [Connections and IP routing](docs/networking.md) |
| Use up to four rovers, host an NTRIP caster or try direct Wi-Fi | [S3 N16R8 features](docs/rovers.md) |
| Test range and speed or log a GPS walk | [Field tests, Android and Windows](docs/field.md) |
| Update firmware, change passwords or recover a board | [Updates and recovery](docs/updates.md) |
| Build firmware or private apps and run bench tests | [Developer guide](docs/development.md) |

**No hotspot?** If the S3 rover uses USB Ethernet, plug into **USB / OTG** and open the same dashboard address. [Troubleshoot connections](docs/networking.md#check-one-hop-at-a-time) · [Recover a board](docs/updates.md#reset-and-recovery)

[MIT licence](LICENSE) · [Credits](docs/development.md#attribution)
