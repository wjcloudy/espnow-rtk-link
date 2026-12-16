"""Pack the two complete, offline web dashboards."""
from pathlib import Path
import gzip
import receivers

root = Path(__file__).resolve().parents[1]
def web(file):
    return (root / "web" / file).read_text("utf8")

def asset(source, name):
    data = gzip.compress(source.encode(), mtime=0)
    return "static const uint8_t "+name+"[] PROGMEM={" + ",".join(map(str, data)) + "};\n"

shell = web("status.js")+"\n"+web("shell.js")
def pack(page, name, shared=False):
    page = page.replace("</head>", '<link rel="stylesheet" href="/layout.css"></head>')
    setup = web("setup.js") if name=="homePage" else ""
    if shared:
        script = ("<script>"+setup+"</script>" if setup else "")+'<script src="/shell.js"></script>'
    else:
        script = "<script>"+setup+"\n"+shell+"</script>"
    return asset(page.replace("</body>", script+"</body>"), name)

page = receivers.panel(web("rtk.html")).replace("/*THEME*/", web("style.css"))
home = (root/"src/dashboard.h").read_text("utf8").split('R"RP(')[1].split(')RP";')[0]
# C3 and S3 have tight OTA slots. Share one authenticated script across pages there.
# Elsewhere keep it inline to avoid an extra HTTPS round trip over the radio.
code = receivers.header()+"\n#if CONFIG_IDF_TARGET_ESP32C3 || RANGE_USB_NCM\n"
large=web("package.mjs").replace("export async function","async function")+"\n"+web("releases.js")+"\n"
full=shell+"\n"+web("boards.js")+"\n"+web("routing.js")
code += "#if RANGE_N16R8\n"+asset(large+full,"shellJS")
code += asset(large+web("home.js")+"\n"+full+"\n"+web("fleet.js"),"homeShellJS")
code += "#else\n"+asset(shell,"shellJS")+"#endif\n"
code += pack(page,"rtkPage",True)+pack(home,"homePage",True)
code += "#else\n"+pack(page,"rtkPage")+pack(home,"homePage")+"#endif\n"
code += asset(web("access.html"),"passwordPage")
code += "#if RANGE_N16R8\n"+asset(web("layout.css")+"\n"+web("boards.css"),"layoutCSS")
code += "#else\n"+asset(web("layout.css"),"layoutCSS")+"#endif\n"
code += "#if RANGE_USB_NCM\n"+asset(web("base.html"),"baseHomePage")+"#endif\n"
out = root / "src/rtk_page.h"
if not out.exists() or out.read_text("ascii") != code:
    out.write_text(code, encoding="ascii")
