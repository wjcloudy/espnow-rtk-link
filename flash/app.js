import {ESPLoader,Transport} from 'esptool-js';
import SparkMD5 from 'spark-md5';
import {createPair,checkPair,assemble,profiles} from './core.js';
const $=id=>document.getElementById(id),tell=s=>$('status').textContent=s;
let pair=null,boards=['',''],busy=false,meta;
const role=i=>i?'rover':'base';
function draw(){
 const target=$('target').value;
 $('target').disabled=busy||!!pair;
 $('restore').disabled=$('refresh').disabled=busy;
 $('create').disabled=busy||!!pair||!boards.every(Boolean)||boards[0]===boards[1]||meta?.target!==target;
 $('backup').disabled=!pair||busy;
 $('ota').disabled=busy||pair?.target!==target||meta?.target!==target;
 for(const i of [0,1]){
  $('read'+i).disabled=busy||!!pair;
  $('flash'+i).disabled=busy||!pair||meta?.target!==target||!$('saved').checked;
  $('id'+i).textContent=boards[i]||'Waiting for USB';
 }
 $('credentials').textContent=pair?['Network  '+pair.SSID,'Wi-Fi password  '+pair.PASS,'Dashboard  '+atob(pair.dashAuth.slice(6)),'SHA-256  '+pair.dashPin.match(/../g).join(':').toUpperCase()].join('\n'):'Create or restore a pair first.';
}
async function run(fn){
 if(busy)return;
 busy=true;draw();
 try{await fn()}catch(e){tell(e.message||'Operation failed. Check the USB cable and try again.')}
 finally{busy=false;draw()}
}
function download(name,data){
 const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([data],{type:'application/octet-stream'}));a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);
}
const backup=()=>download('RangePair-private-'+pair.target+'.json',JSON.stringify(pair,null,2));
async function get(name){
 const r=await fetch(name,{cache:'no-store',credentials:'omit',redirect:'error'});
 if(!r.ok)throw Error('Firmware not available. Check the connection and profile.');
 return r;
}
async function refresh(){
 const t=$('target').value;meta=null;
 $('revision').textContent='Checking the latest published build…';
 const m=await (await get(t+'.json')).json();
 if(m.target!==t||!Number.isInteger(m.version))throw Error('Profile mismatch.');
 meta=m;$('revision').textContent='Latest build · '+m.version+' · '+t;
 tell(navigator.serial?'Ready. Board identification does not erase flash.':'USB flashing needs desktop Chrome or Edge over HTTPS. You can still prepare a signed update.');
}
async function build(){
 const raw=await (await get(meta.target+'.template.bin')).arrayBuffer();
 return assemble(pair,meta,raw);
}
$('refresh').onclick=()=>run(refresh);
$('target').onchange=()=>run(async()=>{boards=['',''];await refresh()});
$('restore').onchange=()=>run(async()=>{
 const file=$('restore').files[0];if(!file||file.size>30000)throw Error('Select a pair backup JSON.');
 let p;try{p=checkPair(JSON.parse(await file.text()))}catch{throw Error('Invalid backup. Choose the original pair JSON.')}
 pair=p;boards=[p.MASTER,p.ROVER];$('target').value=p.target;$('saved').checked=false;
 await refresh();await build();tell('Backup verified. Download a signed update for this pair or reinstall by USB.');
});
$('create').onclick=()=>run(async()=>{
 pair=await createPair(meta.target,...boards);backup();tell('Store the JSON privately. Confirm the backup before flashing.');
});
$('backup').onclick=backup;$('saved').onchange=draw;
$('ota').onclick=()=>run(async()=>{
 const {update}=await build();download('RangePair-'+meta.target+'-'+meta.version+'.rpu',update);
 tell('Signed locally. Connect to the rover and open Firmware to choose the destination.');
});
async function usb(i,install){
 if(!navigator.serial)throw Error('Open in desktop Chrome or Edge over HTTPS.');
 const port=await navigator.serial.requestPort(),transport=new Transport(port);
 const loader=new ESPLoader({transport,baudrate:460800,terminal:{clean(){},write(){},writeLine(){}}});
 const target=$('target').value;
 let reset=false;
 try{
  tell('Reading '+role(i)+' identity…');await loader.main();reset=true;
  if(loader.secureDownloadMode||loader.chip.CHIP_NAME!==profiles[target])throw Error('Incorrect chip or restricted download mode. Nothing written.');
  const size=await loader.detectFlashSize();
  const needs=target.includes('n16r8')?16:target.startsWith('s3')?8:4;
  if(!size||!/^\d+MB$/.test(size)||parseInt(size)<needs)throw Error('This profile needs at least '+needs+' MB of flash.');
  const mac=(await loader.chip.readMac(loader)).toLowerCase();
  if(!install){
   if(boards[1-i]===mac)throw Error('That board is already assigned to the other end.');
   boards[i]=mac;tell('Identified '+role(i)+' · '+size);return;
  }
  if(!pair||boards[i]!==mac||pair.target!==target)throw Error('Wrong board for this role. Nothing written.');
  const {factory}=await build();
  if(!confirm('Erase all flash on the '+role(i)+' ('+mac+') and install RangePair '+meta.version+'? All previous firmware, settings and logs on this board will be lost.')){tell('Cancelled. Nothing written.');return}
  reset=false;tell('Erasing '+role(i)+'…');
  await loader.writeFlash({fileArray:[{address:0,data:factory}],flashSize:'keep',flashMode:'keep',flashFreq:'keep',eraseAll:true,compress:true,
   calculateMD5Hash:a=>SparkMD5.ArrayBuffer.hash(a.slice().buffer),
   reportProgress:(_,n,total)=>tell('Writing '+role(i)+' · '+Math.floor(100*n/total)+'%')});
  reset=true;$('flash'+i).textContent='Reinstall on '+role(i);
  tell('Verified '+role(i)+' firmware. Press EN if it does not restart.');
 }finally{
  if(reset)try{await loader.after('hard_reset')}catch{}
  try{await transport.disconnect()}catch{}
 }
}
for(const i of [0,1]){
 $('read'+i).onclick=()=>run(()=>usb(i,false));
 $('flash'+i).onclick=()=>run(()=>usb(i,true));
}
run(refresh);
