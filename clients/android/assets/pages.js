'use strict';
window.Pages=(()=>{
 document.body.classList.add('app68');
 const controls=new Map(Array.from(document.querySelectorAll("[id]"),n=>[n.id,n]));
 const el=id=>controls.get(id)||document.getElementById(id),qs=s=>document.querySelector(s);
 const paths={
 live:'M2 12h5l3-9 4 18 3-9h5',
 gps:'M3 6l6-3 6 3 6-3v15l-6 3-6-3-6 3z M9 3v15M15 6v15',
 tunnel:'M3 8h17l-4-4M21 16H4l4 4',
 radio:'M12 12v9m0-9a2 2 0 1 0 0-4 2 2 0 1 0 0 4M7.8 5.8a6 6 0 0 0 0 8.4M16.2 5.8a6 6 0 0 1 0 8.4M5 3a10 10 0 0 0 0 14M19 3a10 10 0 0 1 0 14',
 menu:'M4 4h6v6H4zM14 4h6v6h-6zM4 14h6v6H4zM14 14h6v6h-6z',
 speed:'M3 18a10 10 0 1 1 18 0H3zM12 15l5-6 M7 11l-1-1M12 8V6',
 walk:'M6 6h11a3 3 0 0 1 0 6H7a3 3 0 0 0 0 6h11M6 6a2 2 0 1 1-4 0 2 2 0 1 1 4 0M22 18a2 2 0 1 1-4 0 2 2 0 1 1 4 0',
 connect:'M8 3v6M16 3v6M5 9h14v3a7 7 0 0 1-14 0zM12 19v3',
 light:'M9 21h6M9 17h6c0-3 4-3 4-8a7 7 0 1 0-14 0c0 5 4 5 4 8z',
 security:'M5 10h14v11H5zM8 10V7a4 4 0 0 1 8 0v3M12 14v3',
 channel:'M4 6h5m4 0h7M4 12h10m4 0h2M4 18h3m4 0h9M9 4v4m7 2v4m-7 2v4',
 firmware:'M12 2v13M7 10l5 5 5-5M4 15v5h16v-5',
 diagnose:'M5 20v-6M12 20V9M19 20V4',
 layers:'M2 8l10-5 10 5-10 5zM2 12l10 5 10-5M2 16l10 5 10-5',
 tracks:'M3 5h7l2 3h9v12H3z',
 back:'M19 12H5m6-6-6 6 6 6',next:'M9 6l6 6-6 6'
 };
 const icon=id=>'<svg aria-hidden="true" viewBox="0 0 24 24"><path d="'+paths[id]+'"/></svg>';
 const make=(tag,cls,html='')=>{const n=document.createElement(tag);n.className=cls;n.innerHTML=html;return n};
 paths.rtk='M7 7H4a3 3 0 0 0 0 6h3m10 0h3a3 3 0 1 0 0-6h-3M6 10h12M4 18h16';
 paths.receiver='M4 12a8 8 0 1 0 16 0 8 8 0 0 0-16 0M12 1v6m0 10v6M1 12h6m10 0h6';
 paths.setup='M4 12l5 5L20 6 M21 12a9 9 0 1 1-7-9';
 paths.wifi='M2 8q10-10 20 0 M5 12q7-7 14 0 M8 16q4-4 8 0 M12 20h.1';
 paths.pins='M5 5h14v14H5zM9 9h6v6H9zM8 2v3m8-3v3M8 19v3m8-3v3M2 8h3m14 0h3M2 16h3m14 0h3';
 paths.indicators=paths.light;
 paths.diagram=paths.rtk;
 paths.light='M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.5 1.5m11 11L19 19M5 19l1.5-1.5m11-11L19 5M17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0';
 paths.moon='M20.5 14a9 9 0 0 1-10.6-11A9.2 9.2 0 1 0 20.5 14z';
 paths.screen='M3 4h18v13H3zM8 21h8M12 17v4';
 const labels={indicators:'Status LEDs',setup:'Setup wizard',wifi:'Base Wi-Fi',pins:'Pins & USB',receiver:'GPS receiver',rtk:'Link & corrections',diagram:'Link diagram',settings:'Link settings',stats:'Link statistics',live:'Live signal',gps:'Signal map',tunnel:'Tunnel & IP tests',radio:'Radio',menu:'Menu',speed:'Radio speed test',walk:'Rover walk',connect:'Connections',light:'PWM brightness',security:'Encryption',channel:'Wi-Fi channel',firmware:'Firmware',diagnose:'Diagnostics',layers:'Map layers',tracks:'Saved GPS walks'};
 const tabs={live:'Live',rtk:'Link',gps:'Map',radio:'Radio',menu:'Menu'};
 const main=qs('main'),bar=qs('nav'),header=qs('header'),gps=el('gps');
 const screens={},stack=[],positions={};
 let current='';
 const row=(id,hint='')=>'<button class="item" data-go="'+id+'">'+icon(id)+'<span>'+labels[id]+'</span><small>'+hint+'</small>'+icon('next')+'</button>';
 const group=(label,items)=>make('div','group','<h3>'+label+'</h3><div>'+items.map(k=>row(k)).join('')+'</div>');
 const card=id=>el(id).closest('article');
 const box=(title,...items)=>{const n=make('article','',title?'<h2>'+title+'</h2>':'');n.append(...items);return n};
 const add=(key,...nodes)=>{
   const n=make('div','screen');
   n.dataset.page=key;n.setAttribute('aria-label',labels[key]);n.append(...nodes);
   screens[key]=n;
 };
 const groups=[
  ['Overview',['live','connect','setup']],
  ['Network',['rtk','tunnel','wifi']],
  ['Hardware',['pins','indicators','receiver']],
  ['Radio',['radio','channel','security']],
  ['Field tests',['speed','walk']],
  ['GPS mapping',['gps','tracks','layers']],
  ['System',['diagnose','firmware']]
 ];
 const parentOf=id=>groups.find(([,items])=>items.includes(id))?.[0]||'Overview';
 const title=make('div','pageTitle','<button id="pageBack" aria-label="Go back">'+icon('back')+'</button><div class="heading"><small></small><h1 tabindex="-1"></h1></div>');
 const transport=el('transport').closest('.serialPanel'),offline=el('warning'),note=el('note');
 const mapHelp=gps.querySelector('details');
 document.body.append(el('alignPanel'));
 const version=header.querySelector('.appVersion');
 version.textContent=version.textContent.replace('Android ','');
 header.querySelector('strong').append(version);
 const status=make('button','deviceBadge','<span id="transportShort"></span>');
 status.dataset.go='connect';status.setAttribute('aria-label','Connections and passwords');
 header.insertBefore(status,el('link'));
 bar.setAttribute('aria-label','Main pages');
 bar.innerHTML=Object.keys(tabs).map(id=>'<button data-go="'+id+'">'+icon(id)+tabs[id]+'</button>').join('');
 const lobby=make('div','quickLinks',row('connect')+row('setup')+row('diagram')+row('walk'));
 const rail=make('aside','rail',groups.map(([name,items])=>'<h3>'+name+'</h3>'+items.map(id=>row(id)).join('')).join('')+row('menu'));
 rail.setAttribute('aria-label','All pages');
 document.body.append(rail);
 add('live',el('live'),lobby);
 add('setup');
 setupWizard(screens.setup,go,true);
 const accessLink=make('button','','Dashboard & Wi-Fi passwords');
 accessLink.onclick=()=>{go('connect');passwords.open=true;passwords.scrollIntoView()};
 screens.setup.append(accessLink);
 add('gps',gps);
 add('layers',box('Signal display',el('layerControls')),box('Offline background',el('sourceControls')),make('button','primary wide','Show map'),mapHelp);
 screens.layers.querySelector('button.primary.wide').dataset.go='gps';
 add('tracks',box('Phone recordings',el('trackControls')),make('button','primary wide','Show map'));
 screens.tracks.querySelector('button.primary.wide').dataset.go='gps';
 ['fit','home','fitPhoto'].forEach(id=>el(id).addEventListener('click',()=>go('gps')));
 const air=card('airSwitch'),counts=el('airCounts');
 air.querySelector('h2').textContent='IP tunnel';
 const hint=el('ipHelp');
 const help=make('details','tip','<summary>Connecting a second device</summary>');
 help.append(hint);
 const guide=make('p','networkGuide','IP tests need a connection to the rover network.');
 add('rtk',el('rtkPanel'));
 add('tunnel',air,guide,card('checkIPs'),card('tcpProbe'),group('Link settings',['rtk','wifi']),help);
 air.insertBefore(counts,el('airSwitch'));
 add('radio',el('radio'),group('Pair settings',['channel','security','indicators']));
 add('channel',card('move'));
 add('security',card('switchEnc'));
 const flash=el('blink');
 el('rBrightness').hidden=true;
 el('rLights').append(card('lamp'),flash);
 add('connect',box('Control this pair',transport,el('cableNote')),
   box('Network access',make('p','','The app uses the rover network for updates, IP checks and passwords. Serial controls and GPS walks work without the IP tunnel.'),make('button','wide','Pins & USB mode')),
   card('saveon'));
 screens.connect.querySelector('article:nth-child(2) button').dataset.go='pins';
 screens.connect.append(box('Secure dashboard',make('p','','The app verifies the board automatically. For browser access, check the certificate fingerprint before entering your dashboard password.'),make('details','tip','<summary>Show private web login</summary><p>https://192.168.4.1/</p><p>User · admin</p><p style="overflow-wrap:anywhere">Initial password · @DASH_PASSWORD@</p><p>Initial Wi-Fi password · @PASSWORD@</p><p>Saved passwords replace these defaults.</p><p style="overflow-wrap:anywhere">SHA-256 · @DASH_FINGERPRINT@</p>')));
 const passwords=make('details','tip','<summary>Change passwords</summary><p>Connect to rover Wi-Fi or USB Ethernet. Set both passwords on first use. Later, leave a section blank to keep its password. Use 8–63 printable ASCII characters.</p>');
 const fields=['Dashboard · admin','Confirm dashboard password','Both Wi-Fi hotspots','Confirm Wi-Fi password'].map(t=>{
  const label=make('label','',t),input=make('input','');
  input.type='password';input.autocomplete='new-password';input.maxLength=63;
  label.append(input);passwords.append(label);return input;
 });
 const applyPass=make('button','primary','Save passwords'),passNote=make('p','','The rover shares changes over encrypted ESP-NOW.');
 passwords.append(passNote,applyPass);
 applyPass.onclick=()=>{
  const [a,b,c,d]=fields.map(i=>i.value);
  if(a!==b||c!==d)return passNote.textContent='Check both confirmations.';
  if(a===c||[a,c].some(v=>v&&(!/^[ -~]{8,63}$/.test(v)||['RangePair-Setup','RangePair-Admin'].includes(v))))return passNote.textContent='Choose distinct new passwords of 8–63 printable ASCII characters.';
  if(!confirm(c?'Save and reconnect using the new hotspot password?':'Change the dashboard password?'))return;
  Phone.savePasswords(a,c);
  fields.forEach(i=>i.value='');passNote.textContent='Check the confirmation on your phone.';
 };
 screens.connect.lastElementChild.append(passwords);
 add('firmware',card('otaStart'),card('usbFlash'));
 add('diagnose',card('details'),make('p','mint','<span id="revision"></span>'),group('Tools',['connect','indicators','firmware']));
 add('speed',el('speed'),group('Other tests',['tunnel','walk']));
 add('walk',el('walk'),group('Record with phone GPS',['gps','tracks']));
 const awake=make('button','item','<span>Keep screen on</span><small></small>');
 awake.id='awake';awake.setAttribute('role','switch');
 const display=make('div','group','<h3>Display</h3><div></div>');
 const light=make('button','item','<span>Light theme</span><small></small>');
 light.id='dayMode';light.setAttribute('role','switch');
 const toggle=make('button','themeToggle');
 header.append(toggle);
 awake.insertAdjacentHTML('afterbegin',icon('screen'));
 light.insertAdjacentHTML('afterbegin',icon('light'));
 const theme=on=>{
  toggle.innerHTML=icon(on?'moon':'light');
  toggle.setAttribute('aria-label',on?'Use dark theme':'Use light theme');
  Phone.displayTheme?.(on);
  document.documentElement.classList.toggle('light',on);
  light.setAttribute('aria-checked',String(on));light.querySelector('small').textContent=on?'On':'Off';
  requestAnimationFrame(()=>window.dispatchEvent(new Event('resize')));
 };
 theme(localStorage.getItem('rpTheme')==='light');
 light.onclick=()=>{const on=light.getAttribute('aria-checked')!=='true';localStorage.setItem('rpTheme',on?'light':'dark');theme(on)};
 toggle.onclick=()=>light.click();
 display.querySelector('div').append(awake,light);
 const showAwake=on=>{awake.setAttribute('aria-checked',String(on));awake.querySelector('small').textContent=on?'On':'Off';awake.querySelector('small').style.color=on?'var(--mint)':''};
 showAwake(!!Phone.keepScreen?.());
 awake.onclick=()=>{const enabled=awake.getAttribute('aria-checked')!=='true';Phone.setKeepScreen(enabled);showAwake(enabled)};
 add('menu',...groups.map(([name,items])=>group(name,items.filter(id=>id!=='live'))),display);
 main.replaceChildren(title,...Object.values(screens),note);
 installStatus(title,go);
 window.showSecurity=s=>window.showStrip(s);
 const restriction=make('button','lockHint','Tunnel active · Stop it to change these settings '+icon('next'));
 restriction.dataset.go='tunnel';restriction.hidden=true;title.after(restriction);
 const fix=el('fix');title.append(fix);
 gps.querySelector('h2').parentElement.remove();
 for(const k of ['radio','security','channel','walk','speed']){
   const heading=screens[k].querySelector('h2');
   if(heading)heading.textContent=({radio:'ESP-NOW settings',light:'PWM brightness',security:'ESP-NOW',channel:'2.4 GHz',walk:'On the rover',speed:'ESP-NOW'})[k];
 }
 function summary(){
   const t=Phone.transport?JSON.parse(Phone.transport()):{};
   const base=!!(t.usb&&t.base);
   const transportText=t.busy?'USB…':t.usb?(base?'Base':'Rover')+' · Serial':online?(last?.usbLan?'Rover · ETH':'Rover · Wi-Fi'):'Connect';
   if(t.usb)delete status.dataset.tip;
   if(t.note?.startsWith('Base detected.')&&!status.dataset.tip){
     status.dataset.tip='1';go('connect');
   }
   const walkLabel=base?'Base walk':'Rover walk';
   if(labels.walk!==walkLabel){
     labels.walk=walkLabel;
     document.querySelectorAll('.item[data-go="walk"] > span').forEach(e=>e.textContent=walkLabel);
     screens.walk.setAttribute('aria-label',walkLabel);
     if(current==='walk'){title.querySelector('h1').textContent=walkLabel;document.title=walkLabel+' · RangePair'}
   }
   status.dataset.go='connect';
   if(el('transportShort').textContent!==transportText)text('transportShort',transportText);
   status.classList.toggle('connected',online);
   bar.querySelector('[data-go=gps]').classList.toggle('running',!!window.gpsBusy);
   bar.querySelector('[data-go=rtk]').classList.toggle('running',!!(last&&online&&(last.tunnel||last.correcting)));
   restriction.hidden=!(online&&last&&last.tunnel&&(['security','walk','speed','firmware'].includes(current)||current==='channel'&&(base||last.rev<626)));
   if(current==='diagnose'&&online&&last){
    const v=n=>n?'v'+Math.floor(n/100)+'.'+n%100:'unknown';
    text('revision','Base '+v(base?last.rev:last.baseRev)+' · Rover '+v(base?last.roverRev:last.rev));
   }
   if(current==='tunnel'){
     if(last?.iptx==null)counts.textContent='';
     el('airSwitch').classList.toggle('primary',online&&last&&!last.tunnel);
     el('airSwitch').classList.toggle('danger',!!(online&&last&&last.tunnel));
     if(!online){text('airMode','Unknown');text('airInfo','Connect a board to see tunnel status.');counts.textContent=''}
     const transportKey=String(!!t.usb)+'/'+String(!!last?.usbLan)+'/'+t.network;
     if(guide.dataset.usb!==transportKey){
       guide.dataset.usb=transportKey;
       guide.textContent=t.network?'IP tests via rover '+t.network+'.':'IP tests need rover Wi-Fi or USB Ethernet. Serial alone carries no IP traffic.';
     }
   }
 }
 function render(id){
   if(current)positions[current]=window.scrollY;
   current=id;
   el('linkHealth').hidden=['gps','layers','tracks','menu','connect','setup'].includes(id);
   const shared=['rtk','diagram','settings','stats','wifi','receiver','pins','indicators'].includes(id);
   for(const k of Object.keys(screens))screens[k].hidden=k!==(shared?'rtk':id);
   if(shared)window.openReceiver(id);
   const selected=['rtk','diagram','settings','stats','wifi','tunnel'].includes(id)?'rtk':tabs[id]?id:['layers','tracks'].includes(id)?'gps':['channel','security'].includes(id)?'radio':'menu';
   for(const b of bar.children){
      if(b.dataset.go===selected)b.setAttribute('aria-current','page');else b.removeAttribute('aria-current')
   }
   const root=['diagram','settings','stats'].includes(id)?'rtk':id;
   title.querySelector('h1').textContent=labels[root];
   title.querySelector('small').textContent=id==='menu'?'RangePair':parentOf(root)===labels[id]?'Pair settings':parentOf(root);
   for(const b of rail.querySelectorAll('button')){
     if(b.dataset.go===root)b.setAttribute('aria-current','page');else b.removeAttribute('aria-current')
   }
   document.title=labels[id]+' · RangePair';
   el('pageBack').hidden=!!tabs[id]||['diagram','settings','stats'].includes(id);fix.hidden=id!=='gps';
   note.hidden=shared||['gps','layers','tracks','menu','firmware'].includes(id);
   offline.classList.toggle('compact',id==='menu'||id==='firmware'||id==='layers'||id==='tracks');
   summary();window.scrollTo(0,0);
   if(id==='gps')repaint();
   if(id==='live')plot()
 }
 function go(id){
   if(id==='light')id='indicators';
   if(!screens[id]&&!['diagram','settings','stats','wifi','receiver','pins','indicators'].includes(id))return;
   if(!el('stationPanel').hidden&&id!=='gps')Station.back();
   const links=['rtk','diagram','settings','stats'];
   if(id!==current&&!(links.includes(current)&&links.includes(id))){
      if(tabs[id])stack.length=0;
      else if(stack.includes(id))stack.splice(stack.indexOf(id));
      else if(current)stack.push(current);
   }
   render(id)
 }
 function goBack(){
   if(gps.classList.contains('only')){el('full').click();return true}
   if(stack.length){const target=stack.pop();render(target);window.scrollTo(0,positions[target]||0);return true}
   if(['settings','stats'].includes(current)){go('rtk');return true}
   if(current!=='live'){go('live');return true}
   return false
 }
 document.addEventListener('click',ev=>{
   const b=ev.target.closest('button[data-go]');if(b)go(b.dataset.go)
 });
 el('pageBack').onclick=goBack;
 document.addEventListener('keydown',e=>{
    if(e.key==='Escape'&&(PhotoMaps.back()||Station.back()||goBack()))e.preventDefault()
 });
 go('live');setInterval(summary,600);
 return {go,back:goBack};
})();
