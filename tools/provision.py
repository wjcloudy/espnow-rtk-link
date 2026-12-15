"""Create a unique local pairing. Never upload the generated files."""
import argparse
import management
import re
import secrets
from pathlib import Path
from cryptography.hazmat.primitives import serialization as ser
from cryptography.hazmat.primitives.asymmetric import ec

root = Path(__file__).resolve().parents[1]
src = root / "src"


def station(value):
    if not re.fullmatch(r"([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}", value):
        raise argparse.ArgumentTypeError("Specify a station MAC as six hex octets with colons")
    addr = bytes.fromhex(value.replace(":", ""))
    if addr[0] & 1 or not any(addr):
        raise argparse.ArgumentTypeError("Use a unicast station MAC")
    return addr


def const(name, data):
    values = ",".join(f"0x{x:02x}" for x in data)
    return f"constexpr uint8_t {name}[]={{ {values} }};\n"


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--base", type=station, required=True)
parser.add_argument("--rover", type=station, required=True)
parser.add_argument("--key", type=Path, help="Optional legacy P-256 PEM outside the repository")
args = parser.parse_args()
if args.base == args.rover:
    parser.error("Base and rover must differ")
if args.key and args.key.resolve().is_relative_to(root):
    parser.error("Choose a path outside the repository")
pair, pub = src / "pair_config.h", src / "update_key.h"
if any(f and f.exists() for f in (pair, pub, args.key, management.header)):
    parser.error("Refusing to overwrite pairing or signing material")
public = bytes(65)
if args.key:
    key = ec.generate_private_key(ec.SECP256R1())
    with args.key.open("xb") as f:
        f.write(key.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.PKCS8, ser.NoEncryption()))
    args.key.chmod(0o600)
    public = key.public_key().public_bytes(ser.Encoding.X962, ser.PublicFormat.UncompressedPoint)
pub.write_text(const("updateKey", public), encoding="ascii")
ssid = "RangePair-" + args.rover[-2:].hex().upper()
data = const("MASTER", args.base) + const("ROVER", args.rover)
for name, size in (("PMK", 16), ("LMK", 16), ("authKey", 32)):
    data += const(name, secrets.token_bytes(size))
data += f'constexpr char SSID[]="{ssid}", PASS[]="{secrets.token_hex(12)}";\n'
pair.write_text(data, encoding="ascii")
management.generate()
print("Pair created. Keep the three generated headers private. See pair_config.h for Wi-Fi credentials.")
