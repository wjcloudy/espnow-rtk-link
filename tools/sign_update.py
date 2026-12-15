"""Sign a release or check the bundled application against the compiled public key."""
import argparse
import hashlib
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
verifier = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), public)
version = int(re.search(r"RELEASE_ID\s*=\s*(\d+)", (src / "air_update.h").read_text())[1])
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--key", type=Path, help="Existing private P-256 PEM file outside the project")
parser.add_argument("--image", type=Path, help="Application-only firmware.bin")
targets = {"range": (0, b"RPO1"), "c3": (5, b"RPC3"), "s3": (9, b"RPS3"), "s3-usb": (9, b"RPN3"),
           "s3-n16r8": (9, b"R16W"), "s3-n16r8-usb": (9, b"R16U")}
parser.add_argument("--target", choices=targets, default="range")
args = parser.parse_args()
chip, magic = targets[args.target]
if bool(args.key) != bool(args.image):
    parser.error("Supply both --key and --image to sign, or neither to verify")
image = (args.image or assets / f"{args.target}.bin").read_bytes()
if not (1024 <= len(image) <= 0x140000 and image[0] == 0xe9):
    raise ValueError("Expected an ESP32 application for the existing slots")
marker = b"RANGEPAIR_BOARD=" + args.target.encode("ascii") + b"\0"
if struct.unpack_from("<H", image, 12)[0] != chip or marker not in image:
    parser.error("The firmware chip or build target does not match --target")
digest = hashlib.sha256(image).digest()
header = struct.pack("<4sII", magic, version, len(image)) + digest
if args.key:
    key = serialization.load_pem_private_key(args.key.read_bytes(), password=None)
    if key.public_key().public_numbers() != verifier.public_numbers():
        raise ValueError("Signing key does not match update_key.h")
    r, s = utils.decode_dss_signature(key.sign(header, ec.ECDSA(hashes.SHA256())))
    manifest = header + r.to_bytes(32, "big") + s.to_bytes(32, "big")
else:
    manifest = (assets / f"{args.target}.sig").read_bytes()
    if len(manifest) != 108 or manifest[:44] != header:
        raise ValueError("Release manifest differs from firmware")
    if (assets / f"{args.target}.sha256").read_text().strip().lower() != digest.hex():
        raise ValueError("USB digest differs from firmware")
r, s = (int.from_bytes(manifest[i:i+32], "big") for i in (44, 76))
verifier.verify(utils.encode_dss_signature(r, s), header, ec.ECDSA(hashes.SHA256()))
if args.key:
    (assets / f"{args.target}.bin").write_bytes(image)
    (assets / f"{args.target}.sig").write_bytes(manifest)
    (assets / f"{args.target}.sha256").write_text(digest.hex().upper(), encoding="ascii")
print("Verified release", version, len(image), "bytes", digest.hex())
