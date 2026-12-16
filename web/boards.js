// The address belongs to the current network. Never take a destination
// from a query parameter or forward credentials between origins.
;(()=>{
 const el=id=>document.getElementById(id),base=!!window.baseDashboard;
 const local=base?location.hostname==='192.168.5.1':/^192\.168\.[4678]\.1$/.test(location.hostname);
 const role=base?'Base':'Rover',peer=base?'Rover':'Base';
 const picker=document.createElement('div');
 picker.id='boards';
 picker.innerHTML='<button type="button" id="boardButton" aria-controls="boardMenu" aria-expanded="false" aria-label="Switch dashboard. Current board '+role+'">'+role+' <svg width="15" height="15" viewBox="0 0 20 20" stroke="currentColor" stroke-width="2" fill="none"><path d="m5 8 5 5 5-5"/></svg></button>'+
 '<div id="boardMenu" hidden><div class="eyebrow">Dashboard</div><div class="selected"><b>'+role+' · Current</b><span></span></div><a id="otherBoard" aria-disabled="true"><b>'+peer+'</b><span>Checking connection…</span></a><a href="/#tunnel">IP routing settings →</a></div>';
 document.querySelector('.topline .tools').insertBefore(picker,el('theme'));
 if(base&&el('radio')){
  el('radio').insertAdjacentHTML('afterbegin','<article><div class="row"><h2>Link mode</h2><span id="activeMedium" class="chip"></span></div><p>Choose ESP-NOW or ordinary Wi-Fi for all rovers. Corrections work in either mode.</p><a class="action" href="/#medium">Link mode and Wi-Fi maximum →</a></article>');
 }
 const button=el('boardButton'),panel=el('boardMenu'),other=el('otherBoard');
 panel.querySelector('.selected span').textContent=location.host;
 function open(on){panel.hidden=!on;button.setAttribute('aria-expanded',String(on))}
 button.onclick=()=>open(panel.hidden);
 document.addEventListener('click',e=>{if(!picker.contains(e.target))open(false)});
 document.addEventListener('focusin',e=>{if(!picker.contains(e.target))open(false)});
 picker.onkeydown=e=>{if(e.key==='Escape'){e.stopPropagation();open(false);button.focus()}};
 window.addEventListener('hashchange',()=>{open(false);render(snapshot)});
 let timer,snapshot,back='';
 function render(s){
  snapshot=s;
  if(s?.subnet>4&&!base){
   const name='Rover '+(s.subnet-4);
   button.firstChild.nodeValue=name+' ';panel.querySelector('.selected b').textContent=name+' · Current';
   const localLink=document.querySelector('#routes a[href="https://192.168.4.1/"]');
   if(localLink){localLink.href='https://192.168.'+s.subnet+'.1/';localLink.textContent=localLink.hostname+' ↗'}
   for(const id of ['saveRoute','pauseRoute','routeChoice','airSwitch'])if(el(id))el(id).disabled=true;
   if(el('routeInfo'))el('routeInfo').textContent='Routing follows the base. Manage all rovers there.';
   if(el('target')){el('target').value='2';for(const opt of el('target').options)opt.disabled=opt.value!=='2'}
  }
  if(s&&el('mode')){
   if(el('activeMedium'))el('activeMedium').textContent=s.wifiLink?'Direct Wi-Fi':'ESP-NOW';
   el('mode').disabled=!!s.wifiLink;
   if(s.wifiLink){
    el('mode').selectedIndex=s.mode;
    el('move').disabled=el('switchEnc').disabled=true;
    el('radioWhy').textContent='Wi-Fi maximum · '+(s.wifiMax?s.wifiMax+' Mbps':'Auto')+'. Change it on the base under Rovers & caster. Power and ping interval can still be changed.';
   }
  }

  const f=s?.routeFlags||0;
  const live=s&&(s.paired??(s.age<5000));
  let why='',host='';
  const crossed=local||base;
  if(!s&&back)host=back;
  else if(!s)why='Dashboard offline';
  else if(crossed&&!s.tunnel)why=f&2?'Tunnel paused':'Tunnel off';
  else if(crossed&&(!live||!s.enc))why='Waiting for radio link';
  else if(local){
   if(!base&&!(f&4))why='Base dashboard offline';
   else host=base?'192.168.4.1':'192.168.5.1';
  }else if(base){
   if(!Number.isInteger(s.forward)||s.forward<1||s.forward>65535)why='No dashboard forward';
   else host=location.hostname+':'+s.forward;
  }else if(!(f&8))why='Home access unavailable';
  else host=location.hostname;
  if(s)back=s.viaPeer?host:'';
  other.setAttribute('aria-disabled',String(!host));
  other.querySelector('b').textContent=host?'Open '+peer+' ↗':peer+' · Unavailable';
  other.querySelector('span').textContent=host||why;
  if(host)other.href='https://'+host+(location.pathname==='/rtk'?'/rtk':'/')+(['#fleet','#medium','#caster'].includes(location.hash)?'#live':location.hash);
  else other.removeAttribute('href');
  if(el('roverPage')){
   el('roverPage').hidden=!host;
   if(host)el('roverPage').href='https://'+host+'/';
  }
 }
 const insecure=location.protocol==='http:';
 const secure='https://'+location.hostname;
 if(insecure){
  const banner=document.createElement('div');
  banner.id='plainNotice';
  banner.innerHTML='<strong>HTTP · Unencrypted</strong> <a>Open HTTPS ↗</a>';
  banner.querySelector('a').href=secure+location.pathname+location.hash;
  (document.querySelector('main')||el('rtkPanel')).prepend(banner);
  document.addEventListener('DOMContentLoaded',()=>{
   for(const id of ['rKey','rJoin','castPass','castSave','castStop','updatePanel']){
    const node=el(id);if(!node)continue;
    if(id==='updatePanel'){
     const link=document.createElement('a');link.className='action';link.href=secure+'/#update';link.textContent='Open HTTPS for firmware updates ↗';
     node.prepend(link);
     for(const a of node.querySelectorAll('article'))a.hidden=true;
    }else{
     node.hidden=true;
     if(id==='rKey'||id==='castPass'){
      const link=document.createElement('a');link.href=secure+(id==='rKey'?'/rtk#wifi':'/#caster');
      link.textContent='Use HTTPS for passwords ↗';node.after(link);
     }
    }
   }
  });
  document.addEventListener('click',e=>{
   if(e.target.closest('a[href="/access"]')){e.preventDefault();location.href=secure+'/access'}
  },true);
 }
 let change=null;
 if(el('routes')){
  el('routes').insertAdjacentHTML('beforeend','<div id="httpMode" hidden><div class="row"><h3>Allow HTTP on this board</h3><span class="chip" id="httpLabel"></span></div><p>Optional port 80 for trusted networks. HTTP exposes the admin login and commands in transit. HTTPS stays available on port 443.</p><p id="httpScope"></p><button id="httpToggle" class="wide"></button><a id="httpLink" class="action"></a><p id="httpNote" role="status"></p></div>');
  el('httpScope').textContent=base?'Includes the base home Wi-Fi address when dashboard access there is enabled.':'Available to devices directly on the rover hotspot or USB Ethernet.';
  el('httpToggle').onclick=async()=>{
   if(insecure||!snapshot||change)return;
   const enable=!snapshot.httpSaved;
   if(!confirm((enable?'Enable unencrypted HTTP on this board? Anyone observing the network may read your admin password.':'Disable HTTP on this board?')+' Dashboard connections restart briefly.'))return;
   change={enable,until:Date.now()+13000};
   el('httpToggle').disabled=true;el('httpNote').textContent='Waiting for the dashboard to reconnect…';
   try{
    const resp=await fetch('/http-mode',{method:'POST',headers:{'X-RangePair':'1'},body:enable?'1':'0'});
    if(!resp.ok)throw Error();
   }catch{change=null;el('httpNote').textContent='Check the connection and saved setting.'}
  };
 }
 function updateMode(s){
  if(!el('httpMode')||s?.httpSaved==null)return;
  el('httpMode').hidden=false;
  if(change&&(change.enable===!!s.httpSaved||Date.now()>change.until)){
   el('httpNote').textContent=change.enable===!!s.httpSaved?'Saved on this board.':'Save unconfirmed. Check before retrying.';change=null;
  }
  el('httpLabel').textContent=s.httpActive?'On':s.httpSaved?'Unavailable':'Off';
  const link=el('httpLink'),b=el('httpToggle');
  b.hidden=insecure;b.disabled=!!change||!!s.busy||!!s.pending||[1,2,3,4,5,8].includes(s.ota);
  b.textContent=s.httpSaved?'Turn off HTTP and save':'Enable HTTP and save';
  if(!change&&b.disabled)el('httpNote').textContent='Wait for the current transfer or change to finish.';
  link.hidden=!insecure&&(!s.httpActive||s.viaPeer);
  link.href=(insecure?secure:'http://'+location.hostname)+'/#hotspot';
  link.textContent=insecure?'Manage in HTTPS ↗':'Open HTTP ↗';
 }
 const previous=window.showSecurity;
 window.showSecurity=s=>{
  previous?.(s);updateMode(s);
  picker.hidden=!!s?.setup;
  render(s);
  clearTimeout(timer);
  timer=setTimeout(()=>render(null),6500);
 };
})();
