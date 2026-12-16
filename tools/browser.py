"""Build public, nonfunctional templates for local Web Serial provisioning."""
import argparse, hashlib, json, re, shutil
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = root/'src'
marker = b'RangePairProvisioningAreaV1'
fields = dict(MASTER=6,ROVER=6,PMK=16,LMK=16,authKey=32,SSID=33,PASS=65,
              updateKey=65,dashAuth=47,dashCert=1100,dashKey=420,dashPin=32)
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--template',action='store_true')
parser.add_argument('--pack',choices=('range','s3','s3-n16r8'))
args=parser.parse_args()
if args.template:
    files=[src/f for f in ('pair_config.h','management_key.h','update_key.h')]
    if any(f.exists() for f in files):
        parser.error("Use a fresh checkout without generated headers")
    # One read-only data segment. A pointer barrier prevents constant folding
    # the empty template into code when link-time optimization is enabled.
    lines=['#pragma once','#define RP_PROVISIONED_SLOT 1','struct Identity {','char marker[32];']
    for name,length in fields.items():
        kind='char' if name in ('SSID','PASS','dashAuth','dashCert','dashKey') else 'uint8_t'
        lines.append(f'{kind} {name}[{length}];')
    lines+=['};',f'static_assert(sizeof(Identity)=={32+sum(fields.values())});',
            'static const Identity blankIdentity={"'+marker.decode()+'"};',
            'static const Identity* identityPtr(){auto p=&blankIdentity; asm volatile("" : "+r"(p));return p;}',
            'static const Identity* const identity=identityPtr();']
    lines.extend(f'static const auto& {name}=identity->{name};' for name in fields)
    files[1].write_text('\n'.join(lines)+'\n',encoding='ascii')
    for f in (files[0],files[2]):f.write_text('#pragma once\n')
elif args.pack:
    target=args.pack
    build=root/'.pio/build'/target
    out=root/'dist/templates'
    out.mkdir(parents=True,exist_ok=True)
    app=(build/'firmware.bin').read_bytes()
    # ELF section totals can omit alignment padding in the final ESP image.
    # Verify the actual partition table, including the second OTA slot.
    import struct
    table=(build/'partitions.bin').read_bytes()
    capacity={"range":0x140000,"s3":0x330000,"s3-n16r8":0x640000}[target]
    slots={}
    for i in range(0,len(table)-31,32):
        magic,kind,sub,offset,size=struct.unpack_from("<HBBII",table,i)
        if magic==0x50aa and kind==0:slots[sub]=(offset,size)
    if slots!={16:(0x10000,capacity),17:(0x10000+capacity,capacity)}:
        parser.error(f"{target} OTA layout does not match the firmware limits")
    if not 1024<=len(app)<=capacity:
        parser.error(f"{target} image ({len(app)} bytes) outside the OTA size limits")
    factory=(build/'firmware.factory.bin').read_bytes()
    assert factory[65536:]==app and app.count(marker)==1
    assert app[23]==1 and app[-32:]==hashlib.sha256(app[:-32]).digest()
    offset=app.index(marker)
    assert not any(app[offset+32:offset+32+sum(fields.values())])
    assert b'RANGEPAIR_BOARD='+target.encode()+b'\0' in app
    magic={'range':'RPO1','s3':'RPS3','s3-n16r8':'R16W'}[target]
    rev=int(re.search(r"RELEASE_ID\s*=\s*(\d+)",(src/'air_update.h').read_text())[1])
    meta=dict(target=target,magic=magic,version=rev,offset=offset,fields=fields,sha256=hashlib.sha256(factory).hexdigest())
    (out/(target+'.json')).write_text(json.dumps(meta,indent=2)+'\n')
    (out/(target+'.template.bin')).write_bytes(factory)
else:
    parser.error("Choose --template or --pack")
