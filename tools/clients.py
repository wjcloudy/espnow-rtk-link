"""Stage pair-specific companions under ignored dist/clients after signing."""
import argparse
import json
from pathlib import Path
import shutil
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
src = root / "src"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--overview", type=Path, help="Optional local north-up PNG in geographic coordinates")
parser.add_argument("--bounds", nargs=4, type=float, metavar=("WEST","SOUTH","EAST","NORTH"))
parser.add_argument("--target",choices=("range","s3-n16r8"),default="range")
args = parser.parse_args()
if bool(args.overview) != bool(args.bounds):
    parser.error("Use --overview and --bounds together")
if args.bounds:
    west,south,east,north = args.bounds
    if not (-180 <= west < east <= 180 and -85 <= south < north <= 85):
        parser.error("Invalid map bounds")
subprocess.run([sys.executable, str(root/"tools/sign_update.py"),"--target",args.target], check=True)
config = (src / "pair_config.h").read_text()


def string(name):
    return re.search(name+r'\[\]\s*=\s*"([^"]+)"', config)[1]


values = {"@APP_TARGET@": args.target, "@SSID@": string("SSID"), "@PASSWORD@": string("PASS")}
for name in ("MASTER", "ROVER"):
    parts = re.search(name+r"\[\]\s*=\s*\{(.*?)\}", config)[1].split(",")
    mac = ":".join(f"{int(x, 0):02X}" for x in parts)
    values[f"@{name}@"] = mac
    values[f"@{name}_HEX@"] = mac.replace(":", "")

from reportlab.graphics.barcode.qrencoder import QRCode,QRErrorCorrectLevel
import base64,struct,zlib,hmac
key=bytes(int(x,0) for x in re.search(r"authKey\[\]\s*=\s*\{(.*?)\}",config,re.S)[1].split(","))
values["@DEVICE_TOKEN@"]=base64.b64encode(hmac.digest(key,b"RangePair paired HTTPS v1","sha256")).decode()
def qr(s):
 x=QRCode(5,QRErrorCorrectLevel.M)
 x.addData(s)
 x.make()
 assert len(x.modules)==37
 # Encode a fresh QR matrix as a lossless monochrome PNG.
 def chunk(tag,data):
  return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))
 n=45*4
 bits=b''.join((b'\x00'+b''.join((b'\x00' if cell else b'\xff')*4 for cell in [0]*4+row+[0]*4))*4 for row in [[0]*37]*4+x.modules+[[0]*37]*4)
 png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(bits,9))+chunk(b'IEND',b'')
 return base64.b64encode(png).decode("ascii")

values["@JOIN_QR@"] = qr("WIFI:T:WPA;S:"+values["@SSID@"]+";P:"+values["@PASSWORD@"]+";;")
values["@OPEN_QR@"] = qr("https://192.168.4.1/")
from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
tls = (src / "management_key.h").read_text()
cert = x509.load_pem_x509_certificate(re.search(r"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----", tls, re.S)[0].encode())
digest = cert.fingerprint(hashes.SHA256())
values.update({
    "@DASH_AUTH@": re.search(r'dashAuth\[\]="([^"]+)"',tls)[1],
    "@DASH_PASSWORD@": "RangePair-Admin" if string("PASS")=="RangePair-Setup" else re.search(r'dashPassword\[\]="([^"]+)"',tls)[1],
    "@DASH_PIN@": base64.b64encode(digest).decode(),
    "@DASH_FINGERPRINT@": digest.hex(":").upper(),
})
image = (root / f"dist/{args.target}.bin").read_bytes()
if (values["@DASH_AUTH@"].encode() not in image or digest not in image or
        cert.public_bytes(encoding=serialization.Encoding.PEM) not in image):
    raise ValueError("Firmware was built with a different management identity")
stage = root / "dist/clients"
for f in (root / "clients").rglob("*"):
    if not f.is_file():
        continue
    out = stage / f.relative_to(root / "clients")
    out.parent.mkdir(exist_ok=True, parents=True)
    if f.suffix.lower() not in {".js",".css",".java",".html",".cs",".xml",".ps1",".cmd"}:
        continue
    s = f.read_text("utf8")
    if args.target=="s3-n16r8" and f.name=="AndroidManifest.xml":
        # Isolate saved walks and certificate pins from the CP210x app.
        s=s.replace('package="uk.rangepair.field"', 'package="uk.rangepair.field.s3"')
        s=s.replace('android:name=".', 'android:name="uk.rangepair.field.')
        s=s.replace('android:label="RangePair"', 'android:label="RangePair S3"')
    if args.target=="s3-n16r8" and f.name=="device_filter.xml":
        # CH343 UART bridge, native CDC serial and composite CDC + NCM.
        ids=((0x1a86,0x55d3),(0x303a,0x1001),(0x303a,0x4001))
        s='<resources>\n'+''.join(f'    <usb-device vendor-id="{v}" product-id="{p}"/>\n' for v,p in ids)+'</resources>\n'
    if f.name == "map.js" and args.bounds:
        s = s.replace("const overview=null;", "const overview="+json.dumps(args.bounds)+";")
    for k, v in values.items():
        s = s.replace(k, v)
    out.write_text(s, encoding="utf-8-sig" if f.suffix == ".ps1" else "utf8")
(stage / "src").mkdir(exist_ok=True)
shutil.copy(src/"dashboard.h", stage/"src")
import receivers
with (stage/"android/assets/pages.css").open("a",encoding="utf8") as f:
    for name in ("layout.css","controls.css"):
        f.write("\n"+(root/"web"/name).read_text("utf8"))
pages = stage/"android/assets/pages.js"
pages.write_text((root/"web/setup.js").read_text("utf8")+"\n"+(root/"web/status.js").read_text("utf8")+"\n"+pages.read_text("utf8"),encoding="utf8")
if args.target=="s3-n16r8":
    with pages.open("a",encoding="utf8") as f:
        f.write("\n"+(root/"web/routing.js").read_text("utf8"))
    with (stage/"android/assets/pages.css").open("a",encoding="utf8") as f:
        f.write("\n"+(root/"web/boards.css").read_text("utf8"))
(stage/"android/rtk.html").write_text(receivers.panel((root/"web/rtk.html").read_text("utf8")),encoding="utf8")
(stage/"desktop/receivers.tsv").write_text("".join("\t".join(row)+"\n" for row in receivers.items),encoding="utf8")
for ext in ("bin", "sig", "sha256"):
    shutil.copy(root / f"dist/{args.target}.{ext}", stage / f"android/assets/range.{ext}")
overview = stage / "android/assets/overview.png"
if args.overview:
    shutil.copy(args.overview, overview)
elif overview.is_file():
    overview.unlink()
print("Staged private companion sources in dist/clients")
