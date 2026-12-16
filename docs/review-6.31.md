# RangePair v6.31 code review

The review covered firmware, radio transitions, RTCM and IP delivery, the caster, setup and recovery, the two dashboards, Android, Windows, the browser installer and the build workflows. The changes were checked locally with synthetic boards and generated test identities. No physical radio test or GitHub deployment was part of this review.

## Findings and fixes

| Area | Finding | Change |
| --- | --- | --- |
| Rover RTCM server | The raw TCP server assumed all local clients were on the primary rover subnet. | Accept clients on that rover’s own LAN, including slots 2 to 4. Show its own IP on the diagram. |
| GNSS input | The simulation used the live UART decoder. An incomplete frame could interfere with a test or a real correction. | Validate the generated frame separately and keep synthetic data off the caster and receiver outputs. |
| NTRIP | A malformed mountpoint with a valid login could leave a stream open after a 404. | Use the same exact mountpoint check for the response and for admission to the stream. |
| Multi-rover routing | A primary request timeout could remove other active routes. A rebooted extra rover could inherit queued traffic. | Preserve active secondary leases when the saved route is on. Clear partial and pending IP traffic when a peer restarts. |
| Direct Wi-Fi | An immediate reconnect could interrupt initial association. A failed tunnel allocation could close the radio AP. | Allow the first scan to finish before retrying. Preserve Wi-Fi when starting routing fails. |
| Concurrent operations | Direct hotspot diagnostics could reconfigure the station during a Wi-Fi link. Rapid UDP tests could starve background work. | Block conflicting diagnostics, reject transfers during a rate check and yield during long Wi-Fi speed tests. |
| Setup and identity | Newly created secondary rover certificates listed the primary IP. Inconsistent slot metadata could mislabel a restored device. | Include the correct local IP in new certificates and check the role marker when restoring backups. Existing private keys and certificates stay unchanged. |
| User interface and logs | The previous PHY selection could be mistaken for the Wi-Fi link maximum. Saved walks were difficult to compare. | Show the active ceiling, separate the controls for Wi-Fi and ESP-NOW, and record the Wi-Fi limit in walk logs. |

## Verification

* Built ESP32, C3, S3 and S3 N16R8. Checked all four packed application sizes, dashboard identities, update authentication and damaged package rejection.
* Ran the 14 native test programs, including rate validation, a missing rover, a non-contiguous roster, timer wrap, replay rejection, RTCM parsing, group selection, routing, DHCP options and NTRIP requests. Host tests substitute selected hardware and cryptographic operations. They do not establish on-air delivery or cryptographic assurance.
* Exercised both dashboard roles in headless Chrome, the Android USB parser, Windows controls and the offline installer with generated identities. Checked that new secondary certificates match the assigned IPs. Tested the GitHub update flow against simulated responses.
* Checked the source tree for accidentally included credentials and location data. The local package for an existing pair is private. CI uses generated demonstration identities.

## Remaining risks and hardware checks

1. **Wi-Fi rate negotiation.** A successful protocol readback and authenticated ping confirm the configured mode and a working link. They do not measure the PHY of each transmitted frame. Check Auto, 54 and 11 Mbps in each direction with real hardware. A base hotspot client that cannot use 802.11b can lose access at 11 Mbps. Recovery uses the USB console or home Wi-Fi.
2. **Interrupted changes.** Power loss during a multi-board link-mode commit can strand a rover in the other mode. Use `link espnow` locally on affected boards. On a bench, test a failed association and a missed final message before relying on unattended changes.
3. **Multiple rovers.** Check every rover’s UART and TCP output against real GNSS frames while running simultaneous IP traffic. Disconnect one rover and check that the others keep receiving data. Broadcast lacks individual radio retries. Only enable group delivery with trusted rovers.
4. **Credentials.** Replace public setup passwords before exposing dashboards on a shared LAN. Use NTRIP Basic only on trusted networks. An existing secondary certificate keeps its old subject addresses until reprovisioned. Verify its fingerprint independently.
5. **Flash space.** The packed C3 application occupies 1,309,952 of 1,310,720 bytes. Keep the packed-image check in CI. The N16R8 application occupies 1,368,384 of 6,553,600 bytes.
