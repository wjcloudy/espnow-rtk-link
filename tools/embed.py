"""Pack the two complete, offline web dashboards."""
from pathlib import Path
import gzip
import receivers

root = Path(__file__).resolve().parents[1]
def web(file):
    return (root / "web" / file).read_text("utf8")

def pack(page, name):
    page = page.replace("</head>", '<link rel="stylesheet" href="/layout.css"></head>')
    page = page.replace("</body>", "<script>"+(web("setup.js") if name=="homePage" else "")+"\n"+web("status.js")+"\n"+web("shell.js")+"</script></body>")
    data = gzip.compress(page.encode(), mtime=0)
    return "static const uint8_t "+name+"[] PROGMEM={" + ",".join(map(str, data)) + "};\n"

page = receivers.panel(web("rtk.html")).replace("/*THEME*/", web("style.css"))
home = (root/"src/dashboard.h").read_text("utf8").split('R"RP(')[1].split(')RP";')[0]
code = receivers.header()+pack(page, "rtkPage")+pack(home, "homePage")
data = gzip.compress(web("access.html").encode(), mtime=0)
code += "static const uint8_t passwordPage[] PROGMEM={" + ",".join(map(str, data)) + "};\n"
data = gzip.compress(web("layout.css").encode(), mtime=0)
code += "static const uint8_t layoutCSS[] PROGMEM={" + ",".join(map(str, data)) + "};\n"
out = root / "src/rtk_page.h"
if not out.exists() or out.read_text("ascii") != code:
    out.write_text(code, encoding="ascii")
