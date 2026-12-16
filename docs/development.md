# Build and test RangePair

[← RangePair](../README.md)

Run commands from the repository root. [Choose the hardware target](hardware.md#choose-a-board) first. To use the browser installer instead, follow the [quick start](../README.md#install-two-new-boards).

[New pair](#provision-a-new-pair) · [Update](#build-an-update-for-a-source-provisioned-pair) · [Apps](#build-the-paired-apps) · [Bench checks](#bench-checks) · [CI](#ci-and-verification)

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

## Build an update for a source-provisioned pair

Restore the original headers and run `python tools/embed.py` and `pio run`. For a wireless update, skip the USB uploads. Run both `sign_update.py` commands above using your board profile. When upgrading from v6.9 or earlier, add `--key PATH_TO_ORIGINAL_PEM` to the command with `--image` for that transition only. The verifier checks the resulting package against the original identity.

The dashboard accepts a single `.rpu` file containing the 108-byte manifest followed by the application image. After verification, assemble it locally. Replace `range` with the matching target name if needed.

```sh
python -c "from pathlib import Path; p = Path('dist/range'); p.with_suffix('.rpu').write_bytes(p.with_suffix('.sig').read_bytes() + p.with_suffix('.bin').read_bytes())"
```

Select the file in [Firmware](https://192.168.4.1/#update). Never send a factory image through this uploader.

## Build the paired apps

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

## CI and verification

GitHub Actions runs native C++ tests with AddressSanitizer and UndefinedBehaviorSanitizer, checks the dashboard and Android scripts, exercises the setup wizard and responsive navigation in Chrome, and builds all three firmware profiles in independent jobs. Each job creates disposable test credentials. It checks package authentication, wrong target rejection and tampering. The firmware workflow publishes no images. A separate Windows runner builds the two preview apps using disposable credentials and verifies the APK signature. The disposable preview inputs are retained for one day for the Windows build. The APK and EXE previews remain available for 14 days. Run the host tests on Linux with the commands in [ci.yml](../.github/workflows/ci.yml). Generate the embedded dashboard with `python tools/embed.py`. With Playwright and Chromium installed, run `node tests/setup.cjs` from the project root. Set `RANGEPAIR_TEST_ASSETS` to a built Android assets directory to repeat the checks against the app pages. The simulated uplink test uses the production scheduler with fake time, station, storage and peer responses.

To regenerate the screenshots, install Playwright with Chromium and run `node tools/screenshots.cjs` from the repository root. Inspect all three images before updating their SHA-256 entries in `tests/privacy.py`. The check rejects other binary files and unreviewed screenshots.

## Attribution

The visual design takes inspiration from [Homestead](https://github.com/homestead-lab/homestead). RangePair renders its own offline controls with system fonts.

The RTCM CRC and satellite mask logic and web theme derive from [wjcloudy/rtk1010-router](https://github.com/wjcloudy/rtk1010-router/tree/7fe8102e5a4160c1198b8d116c14e7e634867185) under its MIT licence. The remaining firmware and companion code build on RangePair 6.3.
