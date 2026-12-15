"""Repository hygiene check. Never print matching lines or secret values."""
import hashlib
import re
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
forbidden = re.compile(
    r"(^|/)(dist|\.pio|build|\.env[^/]*)(/|$)|"
    r"(^|/)(pair_config|management_key|update_key|rtk_page)\.h$|"
    r"\.(apk|aab|exe|bin|sig|pem|key|keystore|p12|der|jks|zip|elf|hex|uf2|csv|log|"
    r"gpx|kml|kmz|geojson|mbtiles|sqlite\d*|db|png|jpe?g|webp|tiff?)$", re.I)
patterns = {
    "embedded image": rb"(?:iVBORw0KGgo|data:image/\w+;base64,)[a-zA-Z0-9+/]{32}",
    "provisioned login": rb'(?:dashPassword\[\]="[a-zA-Z0-9_-]{20,}"|Basic [A-Za-z0-9+/]{32,}={0,2})',
    "key material": rb"-----BEGIN [A-Z ]*PRIVATE KEY-----",
    "personal access token": rb"(?:github_pat_|gh[pousr]_)[a-zA-Z0-9_]{30,}",
    "provisioned SSID": rb"RangePair-[a-fA-F0-9]{4}\b",
    "coordinate pair": rb"(?<!\w)[+-]?\d{0,2}\.\d{3,}\s*,\s*[+-]?\d{0,3}\.\d{3,}\b",
    "station address": rb"(?i)(?<![0-9a-f])(?:[0-9a-f]{2}:){5}[0-9a-f]{2}(?![0-9a-f])",
}
# Only reviewed, exact, synthetic UI captures may bypass the binary guard.
screens = {
    "docs/screens/signal.png": "3c6f368628e543ed1877abc5ca8ffbf4831871e8f148481f0433d182852763a8",
    "docs/screens/link.png": "6c3191b8cf27b21ef15d4ce88674bc43d0f4e5074983b8743312f8617f437a41",
}
errors = []
paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=root).decode().split("\0")
for name in filter(None, paths):
    data = (root / name).read_bytes()
    if name in screens and hashlib.sha256(data).hexdigest() == screens[name]:
        continue
    if forbidden.search(name) or b"\x00" in data:
        errors.append(f"{name}: binary, personal or generated file")
    for label, regex in patterns.items():
        for m in re.finditer(regex, data):
            if label == "station address" and m.group().startswith(b"02:00:00:00:"):
                continue
            errors.append(f"{name}: {label}")
if b"const overview=null;" not in (root / "clients/android/assets/map.js").read_bytes():
    errors.append("Keep personal overview bounds outside source")
if errors:
    raise SystemExit("\n".join(errors))
print("Source hygiene checks passed")
