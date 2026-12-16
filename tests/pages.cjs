// Run python tools/embed.py first, or point RANGEPAIR_HEADER at a staged build.
const fs=require('node:fs'),assert=require('node:assert/strict'),zlib=require('node:zlib');
const header=fs.readFileSync(process.env.RANGEPAIR_HEADER||'src/rtk_page.h','utf8');
function unpack(name,index=0){
 const matches=header.split('\n').filter(line=>line.startsWith('static const uint8_t '+name+'[] PROGMEM={'));
 const bytes=Buffer.from(matches[index].split('={')[1].split('}')[0].split(',').map(Number));
 const html=zlib.gunzipSync(bytes).toString();
 assert(!html.includes('Open RTCM dashboard'));
 assert(!/<(?:link\b[^>]*stylesheet|script\b[^>]*\bsrc=)/i.test(html));
 return html;
}
module.exports=unpack;
