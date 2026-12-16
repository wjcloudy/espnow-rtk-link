# Updates and recovery

[← RangePair](../README.md)

**Keep the original pair backup.** If you installed with the browser, use the JSON you saved at setup. If you built from source, use the original private headers. Export walks before restarting either board.

| Situation | Start here |
| --- | --- |
| Update a working pair | [Choose the right update path](#choose-the-right-update-path) |
| Forgot a password or changed Wi-Fi | [Login and passwords](#dashboard-login-and-upgrades) |
| No hotspot on the rover | [Check USB Ethernet first](networking.md#s3-usb-modes-and-flashing) |
| A board needs its defaults restored | [Reset and recovery](#reset-and-recovery) |

## Browser setup and updates

The [hosted installer](https://wjcloudy.github.io/espnow-rtk-link/) serves the latest successful installer build from the main branch. [Tagged releases](https://github.com/wjcloudy/espnow-rtk-link/releases) provide a fixed version. The firmware templates need your pair identity before they can run. Keep generated images, app packages and backups private.

## Choose the right update path

**N16R8 upgrade from v6.24 or earlier** — Install [v6.25.0](https://github.com/wjcloudy/espnow-rtk-link/releases/tag/v6.25.0) on both boards first. Use the tagged installer ZIP with the original pair backup to prepare that version. This one-time step enables the larger OTA slots already on the 16 MB profile. Then install v6.26 or newer. A fresh USB installation can go directly to the current version.

| Existing installation | What to use |
| --- | --- |
| Both boards on v6.10 or later | Load the original browser JSON backup. Leave the legacy option clear. The installer uses the existing pair secret. |
| v6.9 or earlier with supported wireless updates | Load the original backup with its signing key and select **Updating a board still on v6.9 or earlier** for this transition. Use the file route for a v6.8 rover. |
| Provisioned from source | Restore the original private headers and [build the update locally](development.md#build-an-update-for-a-source-provisioned-pair). |
| Changing hardware profiles, including an older S3 Ethernet-only profile | Export walks and settings, then reinstall over USB with the matching profile. |

## Update an existing pair

1. While online, open [Update a pair](https://wjcloudy.github.io/espnow-rtk-link/#update). Choose the private JSON backup and check the displayed version. The browser verifies the template digest and prepares the package locally. **Check for updates** refreshes the build.
2. Keep the installer tab open, join the rover hotspot and choose **Open rover**. Verify the certificate and log in. The two tabs transfer the encrypted package. Automatic handoff requires the hosted installer and a rover running v6.9 or later.
3. In **Firmware**, choose **Rover only**, **Base over ESP-NOW** or **Both boards**. Export walks, stop tests and the tunnel, and keep both boards powered. Updating the base requires a live encrypted link. With **Both boards**, the base restarts and verifies its image before the rover installs locally.
4. Confirm the update. Reconnect after restart, check the reported version and confirm that pings resume.

If handoff is unavailable, use **Download update** while online. Select the private `.rpu` file in **Firmware** on the rover, or **Menu → Firmware → Choose a private .rpu file** on Android. The Android app also offers the firmware bundled for its own board target. The file contains pair credentials.

## Check GitHub from either N16R8 dashboard

Open **Firmware → GitHub releases → Check now** on a device with internet. Optionally enable daily checks in this browser while the dashboard is open. The browser checks the latest stable release against the published board template. Checks send no pair credentials to GitHub. If the release and the installer differ, wait for publishing to finish.

Select your original private JSON backup from the browser installer. The page checks the downloaded template and compares the reconstructed identity with the board. It builds the private update locally. The JSON stays in the browser. Source-provisioned pairs should use a private package instead.

Choose one board or both and confirm. **Both** updates the opposite board first and verifies it after restart before updating the board serving the page. Use the direct base page or connect locally at the rover. Keep the pair close together with stable power. Export walks and stop the tunnel before installing. A forwarded dashboard disappears when the tunnel stops. A purple flash indicates an active wireless update. **Stop transfer** is available during relay. A relay without forward progress stops after 45 seconds. Reconnect and verify both versions before starting the tunnel again.

## Copy firmware between boards

Windows **Tunnel + OTA → Rover firmware** offers a choice of ESP-NOW or hotspot. **ESP-NOW** uses the USB-connected base as the source, even when the rover hotspot is off. **Hotspot** uses a direct Wi-Fi connection from the base. This option requires the rover hotspot on and the base uplink off. The Windows build must contain the manifest for the exact firmware running on the base. **GitHub updates** opens the online installer for a newer build.

For v6.9 and later, the USB command `relay confirm <manifest-hex>` on either board sends its verified running image to the other board over ESP-NOW. Supply the matching 108-byte `.sig` as 216 hexadecimal characters. Keep the encrypted link active and stop the tunnel, walks and tests first. Check the destination version and resumed pings after reboot.

## Pair authentication

Starting with v6.10, updates use HMAC-SHA256 with the existing pair secret. There is no separate firmware signing key to create or store. Both boards check the target, revision and firmware digest. Anyone with the pairing secret can prepare firmware, so protect the backup, trust the build source and keep customised images private.

## Use the installer offline

To use a tagged installer offline, extract `RangePair-installer.zip`, open a terminal in the folder containing `index.html` and run `python -m http.server 8000 --bind 127.0.0.1`. Open [localhost](http://localhost:8000/) in Chrome or Edge. Use **Download update** and the rover’s file picker for wireless updates. The JavaScript and all three hardware templates are included. To generate a single offline HTML file after building the installer and packing all three templates, run `python tools/offline.py dist/templates RangePair-Installer.html --all`.

## Dashboard access and privacy

Never publish a generated app, QR code, firmware image, signing key, map or survey. The firmware and companion packages contain credentials specific to the pair. The sample MACs are synthetic. The hotspot name comes from the rover MAC. Replace the public setup passwords during first login.

## Dashboard login and upgrades

Join the rover hotspot and open [the dashboard](https://192.168.4.1/). Base recovery uses [192.168.5.1](https://192.168.5.1/). Typing just the IP works. Port 80 redirects GET and HEAD to the local HTTPS root. It never asks for credentials or accepts commands. Use HTTPS directly for API requests. A browser may still warn about the self-signed certificate.

| First login | Wi-Fi password | Dashboard user | Dashboard password |
|---|---|---|---|
| New pair created with v6.16 or later | `RangePair-Setup` | `admin` | `RangePair-Admin` |
| Existing pair or restored older backup | Original pair password or your saved replacement | `admin` | Original dashboard password or your saved replacement |

The new defaults are public. Complete setup in a trusted area. The dashboard requires authentication even on USB Ethernet. When replacing the public defaults, choose two different passwords (8–63 printable ASCII characters). To change them later, select **Setup wizard → Set dashboard and hotspot passwords**, **Connections → Manage passwords** or [open password settings](https://192.168.4.1/access). Leave either section blank to keep that password. On Android, join the rover Wi-Fi and use **Menu → Connections → Change passwords**. Finish tests, updates and logging first. With v6.20 on both boards, you can save passwords over the encrypted tunnel. Rejoin after a Wi-Fi change and sign in again after a web password change.

The rover saves the settings locally. Keep both boards powered, in range and encrypted. If either is older than v6.20, turn off the tunnel before changing passwords. The base receives changes over the encrypted radio link outside recovery mode. Until then it retains its previous settings. Both hotspots use the same Wi-Fi password after sync. The home network password is independent. Paired Android and base clients use a separate token over pinned HTTPS. Update them before changing passwords. The initial QR, app login hints and provisioning backup do not track custom passwords.

For a browser install, see **Show private login and certificate fingerprint** in the backup step. For paired apps, find the login and SHA-256 fingerprint under **Menu → Connections → Show private web login** on Android or **Web login** in the Windows hotspot dialog. Verify the entire fingerprint in your browser before accepting the self-signed certificate or entering credentials. If the browser hides it, use the paired app. Close the private browsing session to clear cached credentials. A BOOT reset restores the initial login on that board. Keep the backup private because it contains the pairing keys.

Android and the master relay verify the provisioned certificate before sending credentials, settings or firmware. Windows uses USB for control. The original ESP32 and standard S3 serve one HTTPS session at a time. The S3 N16R8 supports [up to five sessions](hardware.md#check-https-connections) from v6.37. At capacity, a new client can displace an idle connection. The optional raw RTCM subscriber on port 2101 and diagnostic echo on 5090 are separate data services. Keep both LANs private.

For a pre-6.7 source build, restore the original pairing and signing material, generate the missing management header with `python tools/management.py` once and back it up. Upgrade both boards by USB and rebuild the clients together. The older HTTP clients cannot manage the HTTPS dashboard. The Android USB installer checks the paired WROOM identity and the classic partition table before writing. Use wired PlatformIO for different boards or layouts. For a paired wireless update, the new boot must pass local checks and receive authenticated peer traffic within 40 seconds or request rollback. A standalone rover update with no active peer can validate locally. Keep both units powered throughout.

## Reset and recovery

Hold BOOT on a running board for 10 seconds and release after the LED starts flashing. Do this while idle. The action clears that board's application settings, restarts it and clears its in-memory logs. It keeps the installed firmware and pairing keys. It clears password overrides on that board. After resetting the rover, set new passwords again to update the base. Android maps and files are on the phone. To completely reset both ends, reset the base first and then the rover. A rover can receive current settings again from a running base.

* Rover reset restores the normal hotspot and [dashboard](https://192.168.4.1/). In Wi-Fi mode a short 2–5 second hold and release toggles Wi-Fi while the tunnel is off. A 5–10 second hold cancels the short action.
* Base reset opens **RangePair-Base** with the initial hotspot password and [base recovery](https://192.168.5.1/). Use the Wi-Fi controls, then choose **Finish setup and restart**, or hold BOOT for two seconds and release. Recovery mode persists until exited. Changing channel in recovery applies only to the base. Resetting both boards restores channel 6, encrypted radio, default ping and RTCM off. To enter and exit recovery without clearing settings use the base USB console commands **wifi setup** and **wifi finish** with the tunnel off.
