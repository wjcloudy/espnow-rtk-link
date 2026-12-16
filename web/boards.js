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
  if(s?.wifiLink&&el('settings'))el('settings').textContent='Direct Wi-Fi · automatic rate · channel '+s.ch;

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
  if(host)other.href='https://'+host+(location.pathname==='/rtk'?'/rtk':'/')+(location.hash==='#fleet'?'#live':location.hash);
  else other.removeAttribute('href');
  if(el('roverPage')){
   el('roverPage').hidden=!host;
   if(host)el('roverPage').href='https://'+host+'/';
  }
 }
 const previous=window.showSecurity;
 window.showSecurity=s=>{
  previous?.(s);
  picker.hidden=!!s?.setup;
  render(s);
  clearTimeout(timer);
  timer=setTimeout(()=>render(null),6500);
 };
})();
