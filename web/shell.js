(()=>{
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
const groups=[['Monitor',['live','Dashboard'],['rtk','RTK link'],['walk','Range walk'],['speed','Speed test']],['Configure',['radio','Radio settings'],['receiver','GPS receiver'],['pins','Pin assignments'],['tunnel','IP tunnel'],['hotspot','Wi-Fi networks']],['Device',['light','LED brightness'],['diagnose','Diagnostics'],['update','Firmware']]];
const labels={};
let links='';
for(const [group,...pages] of groups){
 links+='<div class="eyebrow">'+group+'</div>';
 for(const [key,label] of pages){
  labels[key]=[group,label];
  links+='<a data-key="'+key+'" href="'+(['rtk','receiver','pins'].includes(key)?'/rtk':'/')+'#'+key+'">'+icon(key)+label+'</a>';
 }
}
body.insertAdjacentHTML('afterbegin','<div id="shade"></div><aside aria-label="RangePair menu"><div class="brand">'+icon('diagnose')+'RangePair</div>'+links+'<div class="eyebrow">Firmware · 6.8</div></aside><div class="topline"><button id="menuButton" aria-label="Open menu" aria-expanded="false">'+icon('menu')+'</button><div><div class="eyebrow" id="crumb"></div><h1 id="title"></h1></div><div class="tools"><button id="theme" aria-label="Switch light and dark theme">'+icon('theme')+'</button></div></div>');
const theme=()=>document.documentElement.classList.toggle('light',localStorage.getItem('rpTheme')==='light');
theme();el('theme').onclick=()=>{localStorage.setItem('rpTheme',document.documentElement.classList.contains('light')?'dark':'light');theme();window.dispatchEvent(new Event('resize'))};
if(el('link'))document.querySelector('.tools').prepend(el('link'));
const menu=open=>{body.classList.toggle('open',open);el('menuButton').setAttribute('aria-expanded',open);if(open)document.querySelector('aside a[aria-current]')?.focus()};
el('menuButton').onclick=()=>menu(true);el('shade').onclick=()=>menu(false);
document.addEventListener('keydown',e=>{if(e.key==='Escape'){menu(false);el('menuButton').focus()}});
document.querySelector('aside').onclick=()=>menu(false);
const card=id=>el(id).closest('article'),main=document.querySelector('main');
let views;
if(!rtk){
 main.insertAdjacentHTML('beforeend','<article id="updatePanel"><h2>Install a signed update</h2><p>Open the <a href="https://wjcloudy.github.io/espnow-rtk-link/" target="_blank" rel="noreferrer">pair installer</a> while online to prepare an update. Then reconnect to the rover and choose the .rpu file. Stop the tunnel, save any walk and keep both boards powered.</p><label>Update file<input type="file" id="file" accept=".rpu"></label><label>Install on<select id="target"><option value="3">Both boards · base first</option><option value="1">Base over ESP-NOW</option><option value="2">Rover only</option></select></label><button id="install" class="primary wide" disabled>Review update</button><output id="report" role="status"></output></article>');
 const net=card('saveon');
 net.insertAdjacentHTML('afterend','<article id="homeWifi"><h2>Base Wi-Fi</h2><p>Connect the base to your home network. Both boards must use the same 2.4 GHz channel.</p><a href="/rtk#wifi">Set up base Wi-Fi →</a></article>');
 views={live:[el('live')],walk:[el('walk')],speed:[el('speed')],radio:[el('radio'),card('move'),card('switchEnc')],light:[card('lamp')],tunnel:[card('airSwitch')],hotspot:[net,el('homeWifi')],diagnose:[card('details')],update:[el('updatePanel')]};
 main.replaceChildren(...Object.values(views).flat(),el('note'));
 let uploading=false,watch=false;
 el('file').onchange=()=>el('install').disabled=!el('file').files.length;
 el('install').onclick=async()=>{
  const file=el('file').files[0];if(!file||uploading)return;
  const msg=t=>el('report').textContent=t;
  if(!online||!last||last.busy||last.tunnel||last.logging||!last.enc)return msg('Connect the pair, enable encryption, and stop tests, walks and the tunnel.');
  if(file.size<1132||file.size>0x140000+108)return msg('Select a RangePair update package.');
  const h=new DataView(await file.slice(0,12).arrayBuffer()),v=h.getUint32(4,true),dest=el('target').value;
  if(h.getUint32(8,true)+108!==file.size||v<last.rev)return msg('Invalid or older update.');
  if(!confirm('Install revision '+v+' on '+el('target').selectedOptions[0].textContent+'? Keep both boards powered.'))return;
  uploading=true;el('install').disabled=true;msg('Uploading and verifying the signed image…');
  try{
   const res=await fetch('/update',{method:'POST',headers:{'Content-Type':'application/octet-stream','X-RangePair':'1','X-Target':dest},body:file});
   if(!res.ok)throw Error(await res.text());watch=true;msg('Verified. Waiting for the selected boards…');
  }catch(e){msg('Upload unconfirmed. '+e.message)}finally{uploading=false;el('install').disabled=false}
 };
 window.showOta=s=>{if(s.ota>=1&&s.ota<=5)watch=true;if(!watch)return;
  el('report').textContent=s.bootPending?'Checking the new boot…':s.ota===7?'Update failed. Check the link.':s.ota===6?'Base reported the new firmware.':s.ota===0?'Rover online · revision '+s.rev:['','Uploading','Sending to base','Checking base restart','Installing on rover','Restarting rover'][s.ota]+' · '+s.pct+'%';
 };
 window.uploadingNow=()=>uploading;
}
function show(){
 let key=location.hash.slice(1);
 if(rtk){if(!['receiver','pins','wifi'].includes(key))key='rtk';window.openReceiver?.(key);}
 else {if(!Object.prototype.hasOwnProperty.call(views,key))key='live';for(const [k,nodes] of Object.entries(views))for(const n of nodes)n.hidden=k!==key;requestAnimationFrame(()=>window.dispatchEvent(new Event('resize')))}
 const [group,name]=labels[key]||['Configure','Base Wi-Fi'];
 document.querySelectorAll('aside a').forEach(a=>{if(a.dataset.key===key)a.setAttribute('aria-current','page');else a.removeAttribute('aria-current')});
 el('crumb').innerHTML=group+' / <strong>RangePair</strong>';el('title').textContent=name;document.title=name+' · RangePair';
 menu(false);window.scrollTo(0,0);
}
window.addEventListener('hashchange',show);show();
})();
