// Loaded only in the full base dashboard. All API text is displayed as textContent.
;(()=>{
 const $=id=>document.getElementById(id),panel=$('fleetPanel');
 if(!panel)return;
 panel.innerHTML=`
 <div role="group" class="viewSwitch" aria-label="Base services">
 <button data-view="fleet" aria-controls="membersPanel">Rovers</button>
 <button data-view="medium" aria-controls="mediumPanel">Link mode</button>
 <button data-view="caster" aria-controls="casterPanel">Caster</button>
 </div>
 <p id="fleetFeedback" role="status"></p>
 <article id="mediumPanel" hidden><div class="row"><h2>Radio link</h2><span class="chip" id="fleetMedium"></span></div>
 <p id="compareInfo"></p>
 <div class="form"><label>Connection between boards<select id="linkMode"><option value="espnow">ESP-NOW</option><option value="wifi">Direct Wi-Fi</option></select></label>
 <button class="primary" id="saveLink">Save link mode</button></div>
 <p>Both modes carry corrections and network traffic. Leave IP routing off for corrections alone.</p>
 <div class="form"><label>Maximum Wi-Fi rate<select id="wifiMax"><option value="0">Auto · 802.11b/g/n</option><option value="54">54 Mbps · 802.11b/g</option><option value="11">11 Mbps · 802.11b</option></select></label>
 <button id="saveMax">Save maximum</button></div>
 <p id="maxInfo" role="status"></p>
 <p>Wi-Fi can slow down as signal weakens. The maximum applies in both directions and to anyone using the base hotspot. Home Wi-Fi and ESP-NOW keep their own rates.</p>
 <p id="linkAdvice"></p>
 <details><summary>Try Wi-Fi without saving</summary>
 <div class="form"><label>Return to ESP-NOW after<select id="compareTime"><option value="60">1 minute</option><option value="300">5 minutes</option><option value="1800">30 minutes</option><option value="7200">2 hours</option></select></label>
 <button id="compare">Start timed test</button></div><p>Use the same route, power and traffic load to compare signal and delivery.</p></details>
 <a class="action" href="/#live">Live signal →</a></article>
 <article id="membersPanel" hidden><div class="row"><h2>Rovers</h2><span class="chip" id="rosterCount"></span></div>
 <p>Every connected rover gets a copy of the same RTCM frames. Tunnel traffic shares the remaining airtime.</p>
 <div id="roster"></div>
 <details><summary>Correction delivery</summary>
 <label>ESP-NOW correction delivery<select id="groupMode"><option value="1">Shared encrypted broadcast</option><option value="0">Individual encrypted delivery</option></select></label>
 <p id="groupState"></p><button id="saveGroup">Save correction delivery</button>
 <p>Broadcast uses less airtime. Individual delivery retries missed fragments. Choose it if corrections drop near the edge of coverage. IP traffic always stays separate.</p></details>

 <details><summary>Add or change a rover</summary>
 <p>Use the <a href="https://wjcloudy.github.io/espnow-rtk-link/" target="_blank" rel="noreferrer">browser installer ↗</a> with your primary pair backup. Choose the same slot here and enter the new board’s station MAC. <a href="/#tunnel">Pause IP routing</a> before saving.</p>
 <div class="form"><label>Slot<select id="slot"><option value="2">Rover 2 · 192.168.6.1</option><option value="3">Rover 3 · 192.168.7.1</option><option value="4">Rover 4 · 192.168.8.1</option></select></label>
 <label>Station MAC<input id="station" maxlength="17" placeholder="12 hex digits"></label>
 <label>Home HTTPS port · optional<input id="fleetPort" type="number" min="1024" max="49151" placeholder="Off"></label></div>
 <p>A port makes its password-protected dashboard available on your home subnet. Return to ESP-NOW and pause IP routing first. Registration restarts the base. Renew your USB Ethernet lease afterwards.</p>
 <div class="row"><button id="register" class="primary">Save rover</button><button id="unregister">Remove rover</button></div></details></article>
 <article id="casterPanel" hidden><div class="row"><h2>NTRIP caster</h2><span class="chip" id="castState"></span></div>
 <p>For MowgliNext or another NTRIP client. First set the <a href="/rtk#settings">base GNSS input</a> to your receiver’s baud rate. Only valid RTCM3 from the UART is served. Simulation frames stay off this stream.</p>
 <p id="casterAddress"></p><p id="casterTraffic"></p>
 <div class="form"><label>Mountpoint<input id="castMount" maxlength="32" value="RTCM"></label><label>User<input id="castUser" maxlength="24" value="mower" autocomplete="off"></label><label>New password<input type="password" id="castPass" minlength="10" maxlength="63" autocomplete="new-password"></label></div>
 <p>Use a dedicated password of 10–63 printable characters without spaces. NTRIP uses plain TCP on port 2101. Only use on trusted networks. Leave TLS off in MowgliNext.</p>
 <div class="row"><button class="primary" id="castSave">Enable and save</button><button id="castStop">Turn off</button></div><p id="castResult" role="status"></p></article>`;
 const tabs=panel.querySelectorAll('[data-view]');
 function selectView(){
  const key=location.hash.slice(1);
  for(const tab of tabs){
   const selected=key===tab.dataset.view;
   $(tab.getAttribute('aria-controls')).hidden=!selected;
   tab.setAttribute('aria-pressed',String(selected));
  }
  if(key!=='caster')$('castPass').value='';
 }
 for(const tab of tabs)tab.onclick=()=>location.hash=tab.dataset.view;
 window.addEventListener('hashchange',selectView);
 selectView();
 let state,reading=false,initial=true;
 function unavailable(){
  state=null;
  for(const button of panel.querySelectorAll('article button'))button.disabled=true;
 }
 unavailable();
 const say=(id,text)=>$(id).textContent=text;
 function slot(){const a=state?.peers[+$('slot').value-1];$('station').value=a&&+('0x'+a.mac)?a.mac:'';$('fleetPort').value=a?.port||''}
 $('slot').onchange=slot;
 function render(s){
  state=s;
  const temp=s.wifi&&!s.savedWifi&&!s.joining;
  say('fleetMedium',s.joining?'Verifying…':temp?'Wi-Fi · '+s.seconds+' s':s.wifi?'Direct Wi-Fi':'ESP-NOW');
  say('compareInfo',s.wifi?s.packets+' authenticated Wi-Fi packets · '+(s.savedWifi?'Reconnects after restart.':temp?'Temporary test.':'Checking all registered rovers.'):'ESP-NOW is active. Choose a saved mode or run a timed comparison.');
  say('linkAdvice',s.wired?'The base hosts a private Wi-Fi link. USB Ethernet stays available.':'Wi-Fi uses the base hotspot. Set a private hotspot password before switching. Home Wi-Fi shares its channel.');
  const members=s.peers.filter(a=>+('0x'+a.mac));
  const ready=members.length&&members.every(a=>a.up);
  const cap=Number(s.wifiMax||0);
  if(!$('wifiMax').dataset.edited)$('wifiMax').value=String(cap);
  const locked=!!(s.joining||s.checkingRate||temp);
  $('wifiMax').disabled=locked;
  $('saveMax').disabled=locked||+$('wifiMax').value===cap||!!(s.wifi&&!ready);
  say('maxInfo',s.checkingRate?'Verifying the new maximum with all rovers…':
    (s.wifi?'Active':'Saved for Wi-Fi')+' · '+(cap?cap+' Mbps':'Auto')+
    (temp?' · Finish the timed test before editing.':s.wifi&&!ready?' · Bring all rovers online to change this.':''));
  if(!$('linkMode').dataset.edited)$('linkMode').value=s.savedWifi?'wifi':'espnow';
  if(!$('groupMode').dataset.edited)$('groupMode').value=s.group?'1':'0';
  for(const id of ['register','unregister'])$(id).disabled=!!(s.wifi||locked);
  $('saveLink').disabled=!!(locked||($('linkMode').value==='wifi')===!!s.savedWifi);
  $('saveGroup').disabled=!!s.joining||!!s.checkingRate||+$('groupMode').value===+!!s.group;
  say('groupState',s.wifi?'Direct Wi-Fi uses a separate encrypted connection per rover. This preference applies on ESP-NOW.':
    s.broadcasting?'Broadcast active · '+s.broadcasts+' fragments sent once for all receivers.':
    !s.group?'Individual delivery enabled.':members.length<2?'Individual delivery until you add a second rover.':'Using individual delivery until multiple receivers confirm their group key.');
  say('compare',temp?'End timed test':'Start timed test');
  $('compare').disabled=!!(s.savedWifi||s.checkingRate||s.joining||(!temp&&!ready));
  $('compareTime').disabled=!!s.wifi;
  say('fleetFeedback',s.notice==='Ready'?'':s.notice);
  say('rosterCount',s.peers.filter(a=>a.up).length+' / '+members.length+' online');
  // Keep dashboard links focusable while telemetry changes.
  const roster=$('roster');
  s.peers.forEach((p,i)=>{
   let wrap=$('peer'+i);
   if(!+('0x'+p.mac)){wrap?.remove();return}
   if(!wrap){
    wrap=document.createElement('div');wrap.id='peer'+i;wrap.style.order=i;
    wrap.innerHTML='<strong></strong><p></p><a class="action"></a>';
    roster.append(wrap);
   }
   const [title,line,link]=wrap.children;
   title.textContent='Rover '+(i+1)+(i?'':' · primary')+'  /  '+(p.up?p.rssi+' dBm':'Offline');
   const ip='192.168.'+(i?i+5:4)+'.1',local=location.hostname==='192.168.5.1';
   line.textContent=ip+' · '+p.mac.match(/../g).join(':')+'\nRTCM · '+p.ack+' confirmed · '+p.lost+' dropped\n'+(p.route?'Tunnel on · ↑ '+p.rx+' ↓ '+p.tx:'Tunnel off');
   link.hidden=!(p.up&&p.route&&(local||p.port));
   if(!link.hidden){
    link.textContent='Open rover '+(i+1)+' ↗';link.href='https://'+(local?ip:location.hostname+':'+p.port)+'/';
   }

  });
  say('castState',s.listening?'Listening':s.caster?'Waiting for port':'Off');
  say('casterAddress',s.caster?'From a rover use 192.168.5.1:2101 / '+s.mount+' · user '+s.user+'. On the home LAN use the base’s Wi-Fi IP.':'Caster disabled');
  say('casterTraffic',(s.uart?s.uart+' baud · '+s.input+' input frames':'GNSS input off')+' · '+s.clients+'/4 clients · '+s.sent+' delivered · '+s.drops+' stalled');
  $('castSave').disabled=false;
  $('castStop').disabled=!s.caster;
  if(initial){initial=false;slot();if(s.caster){$('castMount').value=s.mount;$('castUser').value=s.user}}
 }
 async function read(){
  if(reading||panel.hidden||document.hidden)return;
  reading=true;
  const abort=new AbortController(),timeout=setTimeout(()=>abort.abort(),6000);
  try{const r=await fetch('/fleet',{cache:'no-store',signal:abort.signal});if(!r.ok)throw Error();render(await r.json())}
  catch{unavailable();say('fleetFeedback','Waiting for base…')}finally{clearTimeout(timeout);reading=false}
 }
 async function send(body,confirmText,where='fleetFeedback'){
  if(!state||!confirm(confirmText))return;
  try{
   const r=await fetch('/fleet',{method:'POST',headers:{'X-RangePair':'1'},body});
   if(!r.ok)throw Error(await r.text());
   say(where,'Waiting for confirmation…');
   if(where==='castResult')$('castPass').value='';
   setTimeout(async()=>{await read();say(where,state?.notice||'Check base status')},1100);
   return true;
  }catch(e){say(where,e.message)}
 }
 $('saveMax').onclick=async()=>{
  const value=$('wifiMax').value;
  const label=+value?value+' Mbps':'Auto';
  if(await send('wifimax '+value,'Set the direct Wi-Fi maximum to '+label+'? '+(state.wifi?
   'The base access point will reconnect all clients. If a rover fails to reply within 30 seconds the previous maximum returns.':
   'This will apply the next time you switch to Wi-Fi.')))delete $('wifiMax').dataset.edited;
 };
 for(const id of ['linkMode','groupMode','wifiMax'])$(id).onchange=()=>{$(id).dataset.edited='1';if(state)render(state)};
 $('saveLink').onclick=async()=>{
  const target=$('linkMode').value;
  if(await send('mode '+target,'Save '+(target==='wifi'?'direct Wi-Fi':'ESP-NOW')+' on the base and all rovers? Keep every rover nearby and powered. Connections may briefly drop.'))delete $('linkMode').dataset.edited;
 };
 $('saveGroup').onclick=async()=>{
  if(await send('group '+$('groupMode').value,'Save ESP-NOW correction delivery for all rovers?'))delete $('groupMode').dataset.edited;
 };
 $('compare').onclick=()=>send('wifi '+(state?.wifi?0:$('compareTime').value),'Change link type for connected rovers? Brief interruptions are expected.');
 $('register').onclick=()=>{
  const mac=$('station').value.replaceAll(':','').toLowerCase();
  if(!/^[a-f0-9]{12}$/.test(mac)||!+('0x'+mac)||!$('fleetPort').checkValidity())return say('fleetFeedback','Check MAC and home port.');
  send('peer '+$('slot').value+' '+mac+' '+($('fleetPort').value||0),'Register '+mac+' in slot '+$('slot').value+' and restart the base? This replaces any current assignment.');
 };
 $('unregister').onclick=()=>send('peer '+$('slot').value+' 000000000000 0','Remove rover '+$('slot').value+' and restart the base?');
 $('castSave').onclick=()=>send('caster '+$('castMount').value+' '+$('castUser').value+' '+$('castPass').value,'Start the password-protected caster on the base LAN, home subnet and routed rover networks?','castResult');
 $('castStop').onclick=()=>send('caster off','Stop all caster clients and remove the saved login?','castResult');
 window.addEventListener('hashchange',read);setInterval(read,2200);read();
})();
