"""Package or verify a release using the pair secret. --key is for older devices."""
import argparse
import hashlib
import hmac
import re
import struct
from pathlib import Path

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils

root = Path(__file__).resolve().parent
src = root.parent / "src"
assets = root.parent / "dist"
assets.mkdir(exist_ok=True)
public = bytes(int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", (src / "update_key.h").read_text()))
def verifier():
    return ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), public)

pair = (src/"pair_config.h").read_text()
secret = bytes(int(b,16) for b in re.findall(r"0x[0-9a-fA-F]+", re.search(r"authKey\[\]\s*=\s*\{([^}]+)",pair)[1]))
if len(secret)!=32 or not any(secret):
    raise ValueError("Pairing material unavailable")
def pair_tag(header):
    return hmac.digest(secret,b"OTA\x02"+header,"sha256")+b"RP2"+bytes(29)

version = int(re.search(r"RELEASE_ID\s*=\s*(\d+)", (src / "air_update.h").read_text())[1])
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--key", type=Path, help="Existing private P-256 PEM file outside the project")
parser.add_argument("--image", type=Path, help="Application-only firmware.bin")
targets = {"range": (0, b"RPO1"), "s3": (9, b"RPS3"),
           "s3-n16r8": (9, b"R16W")}
parser.add_argument("--target", choices=targets, default="range")
args = parser.parse_args()
chip, magic = targets[args.target]
if args.key and not args.image:
    parser.error("Supply --image when using the legacy key")
image = (args.image or assets / f"{args.target}.bin").read_bytes()
if not (1024 <= len(image) <= 0x640000 and image[0] == 0xe9):
    raise ValueError("Expected an ESP32 application for the existing slots")
marker = b"RANGEPAIR_BOARD=" + args.target.encode("ascii") + b"\0"
if struct.unpack_from("<H", image, 12)[0] != chip or marker not in image:
    parser.error("The firmware chip or build target does not match --target")
if len(image)>{"range":0x140000,"s3":0x330000,"s3-n16r8":0x640000}[args.target]:
    parser.error("Image exceeds the target OTA slot")
digest = hashlib.sha256(image).digest()
header = struct.pack("<4sII", magic, version, len(image)) + digest
if args.key:
    key = serialization.load_pem_private_key(args.key.read_bytes(), password=None)
    if key.public_key().public_numbers() != verifier().public_numbers():
        raise ValueError("Signing key does not match update_key.h")
    r, s = utils.decode_dss_signature(key.sign(header, ec.ECDSA(hashes.SHA256())))
    manifest = header + r.to_bytes(32, "big") + s.to_bytes(32, "big")
elif args.image:
    manifest = header + pair_tag(header)
else:
    manifest = (assets / f"{args.target}.sig").read_bytes()
    if len(manifest) != 108 or manifest[:44] != header:
        raise ValueError("Release manifest differs from firmware")
    if (assets / f"{args.target}.sha256").read_text().strip().lower() != digest.hex():
        raise ValueError("USB digest differs from firmware")
if manifest[76:]==b"RP2"+bytes(29):
    if not hmac.compare_digest(manifest[44:],pair_tag(header)):
        raise ValueError("Package belongs to another pair or is damaged")
else:
    r, s = (int.from_bytes(manifest[i:i+32], "big") for i in (44, 76))
    verifier().verify(utils.encode_dss_signature(r, s), header, ec.ECDSA(hashes.SHA256()))
if args.image:
    (assets / f"{args.target}.bin").write_bytes(image)
    (assets / f"{args.target}.sig").write_bytes(manifest)
    (assets / f"{args.target}.sha256").write_text(digest.hex().upper(), encoding="ascii")
print("Verified release", version, len(image), "bytes", digest.hex())
