"""Create a self-contained S3 installer using only an unprovisioned template."""
import base64
import hashlib
import json
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[1]
site = root / "flash"
source = Path(sys.argv[1])
target = "s3-n16r8"
meta = json.loads((source / (target + ".json")).read_bytes())
raw = (source / (target + ".template.bin")).read_bytes()
assert meta["target"] == target and meta["sha256"] == hashlib.sha256(raw).hexdigest()
start = 65536 + meta["offset"]
assert raw[start:start+27] == b"RangePairProvisioningAreaV1"
assert not any(raw[start+32:start+32+sum(meta["fields"].values())])
html = (site / "index.html").read_text(encoding="utf8")
start = html.index('<select id="target"')
i, j = html.index("<option", start), html.index("</select>", start)
html = html[:i] + '<option value="s3-n16r8">ESP32-S3 N16R8 · offline</option>' + html[j:]
html = html.replace("Check for updates", "Reload bundled firmware")
code = (site / "site/app.js").read_text(encoding="utf8")
assets = {target+".json": json.dumps(meta),target+".template.bin": base64.b64encode(raw).decode("ascii")}
script = """(()=>{
const files=%s;
window.fetch=async name=>{
 if(!Object.hasOwn(files,name))throw Error("Offline installer supports S3 N16R8 only.");
 return new Response(name.endsWith(".json")?files[name]:Uint8Array.from(atob(files[name]),c=>c.charCodeAt(0)));
};
})();
""" % json.dumps(assets)
script += code.replace("Latest ·", "Bundled ·").replace("</script", "<\\/script")
digest = base64.b64encode(hashlib.sha256(script.encode()).digest()).decode()
html = html.replace("script-src 'self'", "script-src 'sha256-"+digest+"'").replace("connect-src 'self'", "connect-src 'none'")
html = html.replace('<script src="app.js"></script>', "<script>"+script+"</script>")
html += "\n<!--\n" + (site / "site/app.js.LEGAL.txt").read_text(encoding="utf8").replace("-->", "-- >") + "\n-->\n"
Path(sys.argv[2]).write_text(html,encoding="utf8",newline="\n")
