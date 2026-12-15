"""Build a self-contained page using the RTK1010 router theme."""
from pathlib import Path
import gzip

root = Path(__file__).resolve().parents[1]
page = (root / "web/rtk.html").read_text("utf8")
theme = (root / "web/style.css").read_text("utf8")
payload = gzip.compress(page.replace("/*THEME*/", theme).encode(), mtime=0)
code = "static const uint8_t rtkPage[] PROGMEM={" + ",".join(map(str, payload)) + "};"
out = root / "src/rtk_page.h"
if not out.exists() or out.read_text("ascii") != code:
    out.write_text(code, encoding="ascii")
