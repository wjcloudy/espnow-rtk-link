import {ESPLoader,Transport} from 'esptool-js';
import SparkMD5 from 'spark-md5';
import {createRover,createPair,checkPair,assemble,profiles} from './core.js';
const $=id=>document.getElementById(id),tell=(s,error=false)=>{$('status').classList.toggle('error',error);$('status').textContent=s};
const roverOrigin='https://192.168.4.1';
let prepared=null,envelope=null,rover=null,timeout;
function tab(){
 const update=location.hash==='#update';
 $('setup').hidden=$('intro').hidden=update;$('update').hidden=!update;
 $('heading').textContent=update?'Update your pair':'Set up your pair';
 for(const id of ['newTab','updateTab']){
  if((id==='updateTab')===update)$(id).setAttribute('aria-current','page');else $(id).removeAttribute('aria-current');
 }
 window.scrollTo(0,0);
}
window.addEventListener('hashchange',tab);tab();
let pair=null,boards=['',''],busy=false,meta;
const role=i=>i?'rover':'base';
let step=0;
const panels=[...document.querySelectorAll('#setup>article,#setup>.cols')];
const installed=[false,false];
function showStep(n){
 step=n;
 panels.forEach((panel,i)=>panel.hidden=i!==step);
 [...$('steps').children].forEach((label,i)=>{
  label.classList.toggle('done',i<step);
  if(i===step)label.setAttribute('aria-current','step');else label.removeAttribute('aria-current');
 });
 $('goBack').hidden=step===0;
 $('advance').hidden=step===3;
 $('goBack').disabled=busy;
 $('advance').disabled=busy||meta?.target!==$('target').value||
    (step===1&&(!boards.every(Boolean)||boards[0]===boards[1]))||(step===2&&!pair);
 $('advance').textContent=['Identify boards','Review backup','Continue to installation',''][step];
 $('finish').hidden=!installed.every(Boolean);
}
function move(n){
 showStep(n);
 $('steps').scrollIntoView({block:'nearest'});
 const heading=panels[n].querySelector('h2');
 heading.tabIndex=-1;heading.focus({preventScroll:true});
}
$('goBack').onclick=()=>{if(!busy&&step>0)move(step-1)};
$('advance').onclick=()=>{if(!$('advance').disabled&&step<3)move(step+1)};
function draw(){
 showStep(step);
 const target=$('target').value;
 const slot=pair?.slot||0;
 $('addRover').disabled=busy||!!pair;
 $('flash0').hidden=!!slot;
 $('finish').href='https://192.168.'+(slot?slot+4:4)+'.1/#setup';
 if(slot)installed[0]=true;
 $('target').disabled=busy||!!pair;
 $('compat').hidden=!pair?.signing;$('legacy').disabled=busy;
 $('restore').disabled=$('refresh').disabled=busy;
 $('create').disabled=busy||!!pair||!boards.every(Boolean)||boards[0]===boards[1]||meta?.target!==target;
 $('backup').disabled=!pair||busy;
 $('ota').disabled=busy||!prepared;
 $('openRover').disabled=!!pair?.slot||busy||!envelope||location.origin!=='https://wjcloudy.github.io';
 for(const i of [0,1]){
  $('read'+i).disabled=busy||!!pair;
  $('flash'+i).disabled=busy||!pair||meta?.target!==target||!$('saved').checked;
  $('id'+i).textContent=boards[i]||'Waiting for USB';
 }
 $('credentials').textContent=pair?['Network  '+pair.SSID,'Initial Wi-Fi password  '+pair.PASS,'Initial dashboard  '+(pair.PASS==='RangePair-Setup'?'admin:RangePair-Admin':atob(pair.dashAuth.slice(6))),'Change both on first use at 192.168.'+(slot?slot+4:4)+'.1. Saved passwords survive updates.',slot?'Register rover '+slot+' on the base with station MAC '+pair.ROVER:'Primary pair','SHA-256  '+pair.dashPin.match(/../g).join(':').toUpperCase()].join('\n'):'Create or restore a pair first.';
}
async function run(fn){
 if(busy)return;
 busy=true;draw();
 try{await fn()}catch(e){tell(e.message||'Operation failed. Check the USB cable and try again.',true)}
 finally{busy=false;draw()}
}
function download(name,data){
 const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([data],{type:'application/octet-stream'}));a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);
}
const backup=()=>download('RangePair-private-'+pair.target+(pair.slot?'-rover'+pair.slot:'')+'.json',JSON.stringify({...pair,wiredUpgrade:undefined},null,2));
async function get(name){
 const r=await fetch(name,{cache:'no-store',credentials:'omit',redirect:'error'});
 if(!r.ok)throw Error('Firmware not available. Check the connection and profile.');
 return r;
}
async function refresh(){
 clearTimeout(timeout);rover=null;prepared=envelope=null;
 const t=$('target').value;meta=null;
 $('revision').textContent='Checking the latest published build…';
 const m=await (await get(t+'.json')).json();
 if(m.target!==t||!Number.isInteger(m.version))throw Error('Profile mismatch.');
 meta=m;$('revision').textContent='Latest · v'+Math.floor(m.version/100)+'.'+m.version%100+' · '+t;
 if(pair?.wiredUpgrade){
  tell('Use USB setup to reinstall both boards. After upgrading, save a new backup.');return;
 }
 if(pair){
  tell('Checking the package on this device…');
  const {update}=await build();
  const secret=Uint8Array.from(pair.authKey.match(/../g),x=>parseInt(x,16));
  const mac=await crypto.subtle.importKey('raw',secret,{name:'HMAC',hash:'SHA-256'},false,['sign']);
  const bytes=await crypto.subtle.sign('HMAC',mac,new TextEncoder().encode('RangePair transfer v1'));
  const key=await crypto.subtle.importKey('raw',bytes,'AES-GCM',false,['encrypt']);
  const iv=crypto.getRandomValues(new Uint8Array(12));
  const data=await crypto.subtle.encrypt({name:'AES-GCM',iv},key,update);
  envelope={type:'range-package',iv,data};prepared=update;
  $('transferHint').textContent='Join '+pair.SSID+' and keep this tab open. Open the rover, verify its certificate and log in. Select the destination there and confirm.';
  tell('Backup verified. Update ready. Switch to the rover hotspot.');
  return;
 }
 tell(navigator.serial?'Ready. Board identification does not erase flash.':'USB flashing needs desktop Chrome or Edge over HTTPS. You can still prepare a pair update.');
}
async function build(){
 const raw=await (await get(meta.target+'.template.bin')).arrayBuffer();
 return assemble(pair,meta,raw,$('legacy').checked);
}
$('legacy').onchange=()=>run(refresh);
$('refresh').onclick=()=>run(refresh);
$('target').onchange=()=>run(async()=>{boards=['',''];await refresh()});
$('restore').onchange=()=>run(async()=>{
 step=0;installed.fill(false);$('saved').checked=false;
 for(const i of [0,1])$('flash'+i).textContent='Install on '+role(i);
 pair=prepared=envelope=rover=null;boards=['',''];clearTimeout(timeout);
 $('transferHint').textContent='Select a valid pair backup first.';
 const file=$('restore').files[0];if(!file||file.size>30000)throw Error('Select a pair backup JSON.');
 $('legacy').checked=false;
 let p;try{
  p=JSON.parse(await file.text());
  if(p.target==='s3-usb'||p.target==='s3-n16r8-usb'){
   p.target=p.target.slice(0,-4);
   if(!confirm('This old Ethernet profile needs a USB reinstall on both boards to switch layouts. Reinstalling erases settings and walks. Continue preparing the pair?'))return;
   p.wiredUpgrade=true;
  }
  checkPair(p);
 }catch{throw Error('Invalid backup. Choose the original pair JSON.')}
 step=2;pair=p;boards=[p.MASTER,p.ROVER];$('target').value=p.target;$('saved').checked=false;
 await refresh();
});
$('addRover').onclick=()=>run(async()=>{
 const file=$('primaryFile').files[0];if(!file||file.size>30000)throw Error('Select your primary pair JSON.');
 const primary=checkPair(JSON.parse(await file.text()));
 if(primary.target!=='s3-n16r8'||primary.slot)throw Error('Choose the primary N16R8 pair.');
 $('target').value=primary.target;boards=[primary.MASTER,''];
 await usb(1,false);await refresh();
 if(meta.version<629)throw Error('This feature requires v6.29 or newer.');
 pair=await createRover(primary,boards[1],+$('newSlot').value);$('saved').checked=false;
 step=2;backup();tell('Register '+pair.ROVER+' as rover '+pair.slot+' on the base. Keep this new backup separately.');
});
$('create').onclick=()=>run(async()=>{
 $('saved').checked=false;
 pair=await createPair(meta.target,...boards);backup();tell('Store the JSON privately. Confirm the backup before flashing.');
});
$('backup').onclick=backup;$('saved').onchange=draw;
$('ota').onclick=()=>run(async()=>{
 if(prepared)download('RangePair-'+meta.target+'-'+meta.version+'.rpu',prepared);
 tell('Prepared locally. Connect to the rover and open Firmware to choose the destination.');
});
$('openRover').onclick=()=>{
 if(!envelope)return;
 clearTimeout(timeout);
 rover=window.open(roverOrigin+'/#update','_blank');
 if(!rover)return tell('Pop-up blocked. Allow it or download the update file.',true);
 tell('Waiting for the rover dashboard. Check the certificate and sign in.');
 timeout=setTimeout(()=>{rover=null;tell('Handoff not confirmed. Try again or download the .rpu file.',true)},120000);
};
window.addEventListener('message',e=>{
 if(!rover||e.source!==rover||e.origin!==roverOrigin||!envelope)return;
 if(e.data?.type==='range-ready')rover.postMessage(envelope,roverOrigin);
 if(e.data?.type==='range-loaded'){
  clearTimeout(timeout);rover=null;tell('Package received. Review the destination in the rover dashboard to install.');
 }
});
async function usb(i,install){
 if(install&&!i&&(pair?.slot||/^RangePair-R[234]-/.test(pair?.SSID)))throw Error('Install the primary image on the base.');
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
  installed[i]=false;showStep(step);reset=false;tell('Erasing '+role(i)+'…');
  await loader.writeFlash({fileArray:[{address:0,data:factory}],flashSize:'keep',flashMode:'keep',flashFreq:'keep',eraseAll:true,compress:true,
   calculateMD5Hash:a=>SparkMD5.ArrayBuffer.hash(a.slice().buffer),
   reportProgress:(_,n,total)=>tell('Writing '+role(i)+' · '+Math.floor(100*n/total)+'%')});
  installed[i]=true;reset=true;$('flash'+i).textContent='Reinstall on '+role(i);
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
