(()=>{
const base=!!window.baseDashboard;
const el=id=>document.getElementById(id), body=document.body,rtk=!!el('rtkPanel');
body.classList.add('console');
const icons={
 live:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
 walk:'M4 4h12a4 4 0 0 1 0 8H8a4 4 0 0 0 0 8h12 M4 2v4m16 12v4',
 speed:'M3 18a10 10 0 1 1 18 0H3z M12 15l5-6',
 radio:'M12 12v10 M8 8a5 5 0 0 0 0 8 M16 8a5 5 0 0 1 0 8 M5 5a10 10 0 0 0 0 14 M19 5a10 10 0 0 1 0 14',
 tunnel:'M3 7h17l-4-4 M21 17H4l4 4',
 hotspot:'M2 8q10-10 20 0 M5 12q7-7 14 0 M8 16q4-4 8 0 M12 20h.1',
 light:'M9 18v-1a7 7 0 1 1 6 0v1z M10 22h4',
 receiver:'M12 2v5m0 10v5M2 12h5m10 0h5M20 12a8 8 0 1 1-16 0 8 8 0 1 1 16 0 M12 12h.1',
 pins:'M6 6h12v12H6z M9 3v3m6-3v3m-6 12v3m6-3v3M3 9h3m-3 6h3m12-6h3m-3 6h3',
 rtk:'M2 5h6v14H2z M16 5h6v14h-6z M8 10h8m-8 4h8',
 diagnose:'M2 12h5l3-9 4 18 3-9h5',update:'M12 16V3m-5 5 5-5 5 5M4 15v6h16v-6',menu:'M3 6h18M3 12h18M3 18h18',
 theme:'M21 13a9 9 0 1 1-10-10 8 8 0 0 0 10 10z'};
const icon=k=>'<svg aria-hidden="true" viewBox="0 0 24 24"><path d="'+icons[k]+'"/></svg>';
icons.indicators=icons.light;
icons.setup='M4 12l5 5L20 6 M21 12a9 9 0 1 1-7-9';
icons.wifi=icons.hotspot;
icons.hotspot='M8 3v6M16 3v6M5 9h14v3a7 7 0 0 1-14 0zM12 19v3';
const groups=[
 ['Overview',['live','Live signal'],['setup','Setup wizard'],['hotspot','Connections']],
 ['Field tests',['walk','Range walk'],['speed','Speed test']],
 ['Network',['rtk','Link & corrections'],['tunnel','IP routing'],['wifi','Base Wi-Fi']],
 ['Hardware',['radio','Radio settings'],['receiver','GPS receiver'],['pins','Pins & USB'],['indicators','Status LEDs']],
 ['System',['diagnose','Diagnostics'],['update','Firmware']]
];
if(base){icons.fleet=icons.tunnel;groups[2].push(['fleet','Rovers & caster'])}
const labels={};
let links='';
for(const [group,...pages] of groups){
 links+='<div class="eyebrow">'+group+'</div>';
 for(const [key,label] of pages){
  labels[key]=[group,label];
  links+='<a data-key="'+key+'" href="'+(['rtk','receiver','pins','indicators','wifi'].includes(key)?'/rtk':'/')+'#'+key+'">'+icon(key)+label+'</a>';
 }
}
body.insertAdjacentHTML('afterbegin','<div id="shade"></div><aside aria-label="RangePair menu"><div class="brand">'+icon('diagnose')+'<div>RangePair<small>ESP-NOW · 6.38</small></div></div>'+links+'</aside><div class="topline"><button id="menuButton" aria-label="Open menu" aria-expanded="false">'+icon('menu')+'</button><div><div class="eyebrow" id="crumb"></div><h1 id="title"></h1></div><div class="tools"><button id="theme" aria-label="Switch light and dark theme">'+icon('theme')+'</button></div></div>');
// A local HTTPS page must work even if the browser blocks site storage.
const root=document.documentElement.classList;
try{root.toggle('light',localStorage.getItem('rpTheme')==='light')}catch{}
el('theme').onclick=()=>{
 const light=root.toggle('light');
 try{localStorage.setItem('rpTheme',light?'light':'dark')}catch{}
 window.dispatchEvent(new Event('resize'));
};
if(el('link'))document.querySelector('.tools').prepend(el('link'));
const menu=open=>{body.classList.toggle('open',open);el('menuButton').setAttribute('aria-expanded',open);if(open)document.querySelector('aside a[aria-current]')?.focus()};
el('menuButton').onclick=()=>menu(true);
matchMedia('(max-width:840px)').addEventListener('change',()=>menu(false));
document.querySelector('aside').addEventListener('keydown',e=>{
 if(e.key!=='Tab'||!body.classList.contains('open'))return;
 const links=[...document.querySelectorAll('aside a')],i=links.indexOf(document.activeElement);
 if((i===0&&e.shiftKey)||(i===links.length-1&&!e.shiftKey)){e.preventDefault();links[e.shiftKey?links.length-1:0].focus()}
});el('shade').onclick=()=>menu(false);
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&body.classList.contains('open')){menu(false);el('menuButton').focus()}});
document.querySelector('aside').onclick=()=>menu(false);
const card=id=>el(id).closest('article'),main=document.querySelector('main');
let views;
installStatus(document.querySelector('.topline'));
window.showSecurity=s=>{
 window.showStrip(s);
 const parent=rtk?el('rtkPanel'):main;
 if(!parent||!s)return;
 if(!rtk&&!el('publicAccess')&&s.factoryAccess)el('live').insertAdjacentHTML('afterbegin',
  '<div id="publicAccess" role="status"><div><b>Default passwords are public</b><span>Protect the dashboard and hotspot before sharing access.</span></div><a href="/access">Change passwords ↗</a></div>');
 if(el('publicAccess'))el('publicAccess').hidden=!s.factoryAccess;
 window.baseStatus?.(s);
 if(!rtk){
  const local=location.hostname==='192.168.'+(s.subnet||4)+'.1';
  el('thisBoard').textContent=(base?'Base':'Rover')+' · this page';
  el('thisPath').textContent=location.host+(base||local?' · direct access':' · forwarded access needs the tunnel');
  el('localPath').textContent=s.usbLan?'USB / OTG Ethernet active. The hotspot is off.':s.ap?'Join the rover hotspot.':'Hotspot off. Use serial to restore access.';
 }
};
if(!rtk){
 main.insertAdjacentHTML('beforeend',`
 <section id="updatePanel">
  <article><div class="row"><h2>Private update file</h2><span class="chip" id="version">Reading rover…</span></div>
   <div class="steps">
    <div><div class="eyebrow">01 / Online</div><h3>Browser installer</h3>
     <p>Open the installer while connected to the internet. Load your private pair backup to prepare the latest build on this device.</p>
     <a class="action" href="https://wjcloudy.github.io/espnow-rtk-link/#update" target="_blank" rel="noreferrer">Open GitHub installer ↗</a>
    </div>
    <div><div class="eyebrow">02 / Rover network</div><h3>Receive the package</h3>
     <p>Connect by rover Wi-Fi or Ethernet and use <b>Open rover</b> in the installer, or select a private .rpu file here.</p>
     <label>Update package<input type="file" id="file" accept=".rpu"></label>
    </div>
   </div>
  </article>
  <article><div class="eyebrow">03 / Review</div><h2>Choose where to install</h2>
   <div class="form"><label>Install on<select id="target"><option value="3">Both boards · base first</option><option value="1">Base over ESP-NOW</option><option value="2">Rover only</option></select></label>
   <button id="install" class="primary" disabled>Review update</button></div>
   <p>Export walks, stop tests and pause routing, and keep both boards powered. For both boards, the base must restart and verify its image before the rover restarts.</p>
   <output id="report" role="status">Waiting for an update package.</output><progress id="progress" max="100" hidden></progress>
  </article>
 </section>`);
 const setup=document.createElement('section');setup.id='setupPanel';
 setupWizard(setup,k=>{location.href=(['rtk','settings','pins','wifi'].includes(k)?'/rtk':'/')+'#'+k},false);
 el('live').insertAdjacentHTML('beforeend','<div class="launch">'+['hotspot','setup','rtk','walk'].map(k=>'<a href="'+(k==='rtk'?'/rtk':'/')+'#'+k+'">'+icon(k)+labels[k][1]+'</a>').join('')+'</div>');
 const addresses=document.createElement('details');
 addresses.innerHTML='<summary>Addresses and test ports</summary>';
 el('ipHelp').before(addresses);addresses.append(el('ipHelp'));
 card('airSwitch').insertAdjacentHTML('beforeend','<a class="action" href="/rtk#diagram">View live link →</a>');
 const net=card('saveon');
 const routes=document.createElement('article');
 routes.id='routes';
 routes.innerHTML='<h2>Dashboard access</h2><div class="connections"><div><b id="thisBoard"></b><span id="thisPath"></span></div><div><b>Rover · local</b><span id="localPath"></span><a href="https://192.168.4.1/">192.168.4.1 ↗</a></div><div><b>Base · home Wi-Fi</b><span>Use the home IP with HTTPS when base access is enabled. No tunnel needed.</span><a href="/rtk#wifi">View base IP →</a></div><div><b>USB serial</b><span>Use Android or Windows. Serial carries commands, not network traffic.</span><a href="/rtk#pins">USB modes →</a></div></div>';
 net.before(routes);
 net.insertAdjacentHTML('afterend','<article id="homeWifi"><h2>Passwords</h2><p>Change the admin login or the password used by both hotspots.</p><a href="/access">Manage passwords →</a><h2>Base Wi-Fi</h2><p>Connect the base to your home network. Both boards must use the same 2.4 GHz channel.</p><a href="/rtk#wifi">Set up base Wi-Fi →</a></article>');
 views={setup:[setup],live:[el('live')],walk:[el('walk')],speed:[el('speed')],radio:[el('radio'),card('move'),card('switchEnc')],tunnel:[card('airSwitch')],hotspot:[routes,net,el('homeWifi')],diagnose:[card('details')],update:[el('updatePanel')]};
 card('lamp').hidden=true;
 main.replaceChildren(card('lamp'),...Object.values(views).flat(),el('note'));

 if(base){
  const panel=document.createElement('section');panel.id='fleetPanel';main.append(panel);views.fleet=[panel];
 }
 let uploading=false,watch=null,file=null,receiving=false,previouslyActive=false;
 const msg=(t,bad=false)=>{el('report').textContent=t;el('report').classList.toggle('error',bad)};
 const version=n=>'v'+Math.floor(n/100)+'.'+n%100;
 const active=s=>s&&((s.ota>=1&&s.ota<=5)||s.ota===8||s.bootPending);
 function controls(s){
  const lock=!!(!s||uploading||receiving||watch||active(s));
  el('file').disabled=el('target').disabled=lock;
  el('install').disabled=lock||!file;
 }
 const slotSize=()=>last?.board==='s3-n16r8'?0x640000:last?.board==='s3'?0x330000:0x140000;
 async function select(f){
  file=null;controls(last);
  if(!f)return msg('Waiting for an update package.');
  if(f.size<1132||f.size>slotSize()+108)return msg('Select a RangePair .rpu package.',true);
  const h=new DataView(await f.slice(0,12).arrayBuffer()),v=h.getUint32(4,true);
  if(h.getUint32(8,true)+108!==f.size||!v||v<last?.rev)return msg('Invalid package or older firmware.',true);
  file={body:f,v};controls(last);
  msg(version(v)+' · '+(f.size/1048576).toFixed(2)+' MB · Ready for review. The board verifies the package before installation.');
 }
 window.releasePanel?.({el,version,select,busy:()=>!!(receiving||uploading||watch||active(last)),lock:value=>{receiving=value;controls(last)}});
 el('file').onchange=()=>select(el('file').files[0]);
 // Only accept an encrypted package from the installer tab that opened this page.
 const origin='https://wjcloudy.github.io';
 if(window.opener&&location.hash==='#update'){
  const source=window.opener;
  const receive=async e=>{
   if(e.source!==source||e.origin!==origin||e.data?.type!=='range-package'||file||receiving||uploading||watch)return;
   window.removeEventListener('message',receive);
   receiving=true;controls(last);msg('Opening the update for this pair…');
   try{
    const {iv,data}=e.data;
    if(!(iv instanceof Uint8Array)||iv.length!==12||!(data instanceof ArrayBuffer)||data.byteLength>slotSize()+124)throw Error();
    const r=await fetch('/transfer',{method:'POST',headers:{'X-RangePair':'1'},cache:'no-store',redirect:'error'});
    if(!r.ok)throw Error();
    const key=await crypto.subtle.importKey('raw',await r.arrayBuffer(),'AES-GCM',false,['decrypt']);
    const raw=await crypto.subtle.decrypt({name:'AES-GCM',iv},key,data);
    await select(new Blob([raw],{type:'application/octet-stream'}));
    if(file)source.postMessage({type:'range-loaded'},origin);
   }catch{msg('Handoff failed. Check the pair backup, or use the private .rpu download.',true)}
   finally{receiving=false;controls(last);window.opener=null}
  };
  window.addEventListener('message',receive);
  source.postMessage({type:'range-ready'},origin);
 }
 el('install').onclick=async()=>{
  if(!file||el('install').disabled)return;
  const {v,body}=file,dest=Number(el('target').value);
  if(!online||!last||last.busy||last.pending||last.logging||active(last))return msg('Connect and finish tests or walks before updating.',true);
  if((dest&(base?2:1))&&(!last.enc||last.age>5000||last.roverWalk))return msg('Check encryption, range and walks on the other board.',true);
  if(v<last.rev)return msg('This package is older than local firmware.',true);
  if(!confirm('Install '+version(v)+' on '+el('target').selectedOptions[0].textContent+'? Unsaved walks will be lost. Keep both boards powered.'))return;
  if(last.tunnel&&(!window.pauseForTask||!await window.pauseForTask('firmware update',t=>msg(t,true))))return;
  const boot=last.boot;
  uploading=true;controls(last);msg('Uploading and verifying the firmware image…');
  try{
   const res=await fetch('/update',{method:'POST',headers:{'Content-Type':'application/octet-stream','X-RangePair':'1','X-Target':String(dest)},body,redirect:'error'});
   if(!res.ok)throw Error(await res.text());
   watch={v,dest,boot,start:Date.now()};file=null;el('file').value='';msg('Package verified. Waiting for the selected boards…');
  }catch(e){msg('Upload unconfirmed. '+e.message,true)}finally{uploading=false;controls(last)}
 };
 function overdue(){
  if(!watch||Date.now()-watch.start<=120000)return false;
  msg('Update unconfirmed. Reconnect and check both firmware versions before retrying.',true);
  return true;
 }
 setInterval(overdue,1000);
 window.showOta=s=>{
  const here=base?'Base':'Rover',peer=base?'Rover':'Base',remoteRev=base?s.roverRev:s.baseRev;
  el('version').textContent=here+' '+version(s.rev)+' · '+peer+' '+(remoteRev&&s.age<5000?version(remoteRev):'unconfirmed');
  if(el('cancelRelay'))el('cancelRelay').hidden=s.ota!==2;
  if(uploading)return;
  const bar=el('progress');
  bar.hidden=!active(s);bar.value=s.pct||0;
  if(active(s)){
   if(watch&&s.ota===2)watch.start=Date.now();
   const names=['','Uploading','Sending to '+peer,'Checking '+peer+' restart','Installing on '+here,'Restarting '+here,'','','Receiving from '+peer];
   msg(s.bootPending?'Checking the new boot…':names[s.ota]+' · '+(s.pct||0)+'%');
  }else if(watch){
   if(s.ota===7){msg('Update failed. Verify both boards before retrying.',true);watch=null}
   else if(s.ota===6&&watch.dest===(base?2:1)){msg(peer+' verified · '+version(watch.v));watch=null}
   else if(s.boot!==watch.boot&&(watch.dest&(base?1:2))){
    const ok=s.rev===watch.v;
    msg(ok?(watch.dest===3?'Both boards':here)+' verified · '+version(s.rev):here+' restarted on a different version. Check for rollback.',!ok);watch=null;
   }else if(overdue()){watch=null}
  }
  else if(previouslyActive){msg(s.ota===7?'Update failed. Check the link.':s.ota===6?'Peer verified.':here+' online · '+version(s.rev),s.ota===7)}
  previouslyActive=!!active(s);controls(s);
 };
 window.otaOffline=()=>controls(null);
 window.uploadingNow=()=>uploading;
}
function show(){
 let key=location.hash.slice(1);
 if(key==='light'){location.replace('/rtk#indicators');return}
 if(base&&!rtk&&['medium','caster'].includes(key))key='fleet';
 if(rtk){
  if(!['receiver','pins','indicators','wifi','diagram','settings','stats'].includes(key))key='rtk';
  window.openReceiver?.(key);
  if(['diagram','settings','stats'].includes(key))key='rtk';
 }
 else {if(!Object.prototype.hasOwnProperty.call(views,key))key='live';for(const [k,nodes] of Object.entries(views))for(const n of nodes)n.hidden=k!==key;requestAnimationFrame(()=>window.dispatchEvent(new Event('resize')))}
 const recovery=rtk&&!base&&location.hostname==='192.168.5.1';
 body.classList.toggle('recovery',recovery);
 const [group,name]=recovery?['Recovery','Base Wi-Fi setup']:labels[key]||['Connections','Base Wi-Fi'];
 document.querySelectorAll('aside a').forEach(a=>{if(a.dataset.key===key)a.setAttribute('aria-current','page');else a.removeAttribute('aria-current')});
 const host=recovery||base?'Base':'Rover';el('crumb').textContent=host+' dashboard / '+group;body.dataset.host=host;el('title').textContent=name;body.dataset.page=key;document.title=host+' · '+name+' · RangePair';
 menu(false);window.scrollTo(0,0);
}
window.addEventListener('hashchange',show);show();
if(body.dataset.page)document.documentElement.removeAttribute('data-loading');
})();
