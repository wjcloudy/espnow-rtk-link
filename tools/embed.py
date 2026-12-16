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

# Include layout and navigation in each document. A weak link or a busy
# single TLS socket should never leave the user with only the raw form.
shell = web("status.js")+"\n"+web("shell.js")
layout = web("layout.css")+"\n"+web("controls.css")
def pack(page, name, script, css):
    assert "</script" not in script.lower()
    page = page.replace("</head>", "<style>"+css+"</style></head>")
    return asset(page.replace("</body>", "<script>"+script+"</script></body>"), name)

page = receivers.panel(web("rtk.html")).replace("/*THEME*/", web("style.css"))
home = (root/"src/dashboard.h").read_text("utf8").split('R"RP(')[1].split(')RP";')[0]
setup = web("setup.js")+"\n"
large = web("package.mjs").replace("export async function","async function")+"\n"+web("releases.js")+"\n"
full = shell+"\n"+web("boards.js")+"\n"+web("routing.js")
base = large+web("home.js")+"\n"+full+"\n"+web("fleet.js")
rich = layout+"\n"+web("boards.css")
def standard_console():
    # The original ESP32 and standard S3 share one OTA-compatible document.
    # Templates stay inert until the selected view is moved into the body.
    # Only script text from the firmware image is executed.
    def view(source, key):
        css = source.split("<style>",1)[1].split("</style>",1)[0]
        body = source.split("<body>",1)[1].split("</body>",1)[0]
        assert body.count("<script>") == 1
        return f'<template id="{key}"><style>{css}</style>{body}</template>'
    start = home.split("<style>",1)[0]
    choose = """<script>
    (()=>{
      const corrections=location.pathname==='/rtk'||location.hostname==='192.168.5.1';
      const fragment=document.getElementById(corrections?'correctionsView':'homeView').content;
      const source=fragment.querySelector('script');
      const script=document.createElement('script');
      script.textContent=source.textContent;
      source.remove();
      document.body.append(fragment);
      document.getElementById('homeView').remove();
      document.getElementById('correctionsView').remove();
      document.body.append(script);
    })();
    </script>"""
    # Append the common stylesheet after the view's original CSS.
    return (start+'</head><body>'+view(home,'homeView')+view(page,'correctionsView')+
            choose+'<style>'+layout+'</style><script>'+setup+shell+'</script></body></html>')

code = receivers.header()+"\n#if RANGE_N16R8\n"
code += pack(page,"baseRtkPage",base,rich)+pack(home,"baseHomePageFull",setup+base,rich)
code += pack(page,"rtkPage",large+full,rich)+pack(home,"homePage",setup+large+full,rich)
code += "#else\n"+asset(standard_console(),"homePage")
code += "static const auto& rtkPage=homePage;\n#endif\n"
code += asset(web("access.html"),"passwordPage")
# Only the password form still fetches theme tokens separately.
code += asset(layout.split("html:has(.console)",1)[0],"layoutCSS")
code += "#if RANGE_USB_NCM\n"+asset(web("base.html"),"baseHomePage")+"#endif\n"
out = root / "src/rtk_page.h"
if not out.exists() or out.read_text("ascii") != code:
    out.write_text(code, encoding="ascii")
