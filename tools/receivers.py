"""One ordered receiver catalogue for firmware and all three interfaces."""
import json
import operator
from functools import reduce

def nmea(body):
    return "$%s*%02X" % (body, reduce(operator.xor, body.encode("ascii")))

items = []
def locosys(label, body):
    items.append(["RTK1010", label, nmea(body)])

def unicore(label, body):
    items.append(["UM960 family", label, body])

locosys("Read firmware version", "PLSC,VER")
locosys("Read fix interval", "PAIR051")
locosys("Read correction source", "PAIR401")
for ms in (1000, 500, 200, 100):
    locosys(f"Position fix every {ms} ms", f"PAIR050,{ms}")
for hz in (1, 5, 10):
    locosys(f"NMEA output at {hz} Hz", f"PLSC,FIXRATE,{hz}")
for i,source in enumerate(["Off","RTCM","SBAS","SLAS"]):
    locosys("Correction source · "+source, f"PAIR400,{i}")
locosys("Use as rover", "PLSC,MCBASE,0")
locosys("Use as base", "PLSC,MCBASE,1")

unicore("Read operating mode", "MODE")
unicore("Read configuration", "CONFIG")
unicore("Use as rover", "MODE ROVER")
unicore("Use as base · average position for 60 s", "MODE BASE TIME 60")
for port in ("COM2", "COM1", "COM3"):
    for code,period,label in [(1006,10,"Antenna position"),(1033,10,"Receiver description"),
                              (1074,1,"GPS"),(1084,1,"GLONASS"),(1094,1,"Galileo"),(1124,1,"BeiDou")]:
        unicore(f"{port} · {label} · RTCM {code} every {period} s", f"RTCM{code} {port} {period}")
    for rate in (115200,230400,460800,921600):
        unicore(f"{port} · Set receiver baud to {rate}",f"CONFIG {port} {rate}")
unicore("Save receiver settings to flash", "SAVECONFIG")

def panel(html):
    return html.replace("/*RECIPES*/[]", json.dumps(items,ensure_ascii=False))

def header():
    return "static const char *const gpsCommands[]={" + ",".join(json.dumps(s+"\r\n") for _,_,s in items) + "};\n"
