// Shared by the full web dashboard and the paired S3 Android app.
;(()=>{
 const el=id=>document.getElementById(id),primary=el('airSwitch'),quick=el('rToggle');
 let state,waitFor,expires=0,fresh=0;
 if(primary){
  primary.insertAdjacentHTML('beforebegin','<div id="routeOptions" hidden><label>IP tunnel preference<select id="routeChoice"><option value="0">Off</option><option value="1">On · reconnect automatically</option></select></label><button class="primary wide" id="saveRoute">Save on base</button><p id="routeInfo"></p><a class="action" id="localRoute" hidden>Open local dashboard →</a><button id="pauseRoute" class="wide">Pause for 5 minutes</button><p id="routeResult" role="status"></p></div>');
  el('routeChoice').onchange=()=>{el('routeChoice').dataset.edited='1';draw()};
  el('saveRoute').onclick=()=>change(+el('routeChoice').value+2);
  el('pauseRoute').onclick=()=>change(state.tunnel?4:5);
 }
 function direct(){
  return !state?.viaPeer&&(!window.Phone||!JSON.parse(Phone.transport?.()||'{}').busy);
 }
 let pausing=false;
 window.canPauseTask=s=>!!(s&&(s.routeFlags&16)&&!s.viaPeer&&!(s.subnet>4)&&s.enc&&s.rev>=636&&s.baseRev>=636&&!pausing);
 // Submit the action only after a fresh snapshot confirms the pause.
 // The base owns resumption, including after the browser is closed.
 window.pauseForTask=async(task,notify)=>{
  if(!window.canPauseTask(state)||!direct()||waitFor!=null||Date.now()-fresh>5000){
   notify(state?.viaPeer?'Use the local dashboard. This connection needs the tunnel.':'Connect both updated boards and wait for radio contact.');return false;
  }
  if(!confirm('Pause the IP tunnel for this '+task+'? All routed connections will stop. Routing resumes automatically afterwards.'))return false;
  pausing=true;
  const boot=state.boot;
  try{
   notify('Waiting for both boards to pause routing…');
   await request('/cmd',{method:'POST',headers:{'X-RangePair':'1'},body:'13 4 0 0 0'});
   const end=Date.now()+16000;
   while(Date.now()<end){
    await new Promise(resolve=>setTimeout(resolve,240));
    if(!online||state.boot!==boot||state.viaPeer)break;
    if(!state.tunnel&&(state.routeFlags&2)&&!state.pending&&state.age<4500)return true;
   }
  }catch{}finally{pausing=false}
  notify('Pause unconfirmed. Check IP routing before retrying.');return false;

 };
 function draw(){
  if(!primary||!state)return;
  const f=state.routeFlags||0,on=!!(f&1),paused=!!(f&2),active=!!state.tunnel;
  const enabled=!!(f&16),choice=el('routeChoice');
  const current=online&&Date.now()-fresh<5000;
  const live=current&&state.age<5000&&state.enc;
  if(!enabled)return;
  primary.hidden=true;
  el('routeOptions').hidden=false;
  if(waitFor!=null){
   const ok=waitFor===2?!on&&!active:waitFor===3?on&&!paused:waitFor===4?paused&&!active:active&&!paused;
   if(ok||Date.now()>expires){
    el('routeResult').textContent=ok?(waitFor<4?'Preference saved on base.':paused?'Tunnel paused.':'Tunnel resumed.'):'No confirmation. Check the link.';
    if(ok)delete choice.dataset.edited;
    waitFor=null;
   }
  }
  if(!choice.dataset.edited)choice.value=String(+on);
  const remote=!!state.viaPeer;
  const link=el('localRoute'),other=el('otherBoard');
  link.hidden=!(remote&&other?.hasAttribute('href'));
  if(!link.hidden){
   link.href=other.origin+'/#tunnel';
   link.textContent='Manage routing on the '+(state.isBase?'rover':'base')+' →';
  }
  const locked=state.subnet>4||remote||!current||waitFor!=null||state.pending||state.busy||state.logging||state.roverWalk||state.bootPending||[1,2,3,4,5,8].includes(state.ota);
  choice.disabled=!!locked;
  el('saveRoute').disabled=!!locked||(!state.isBase&&!live)||(+choice.value===+on&&(on||!active))||(+choice.value&&!live);
  const pause=el('pauseRoute');
  pause.hidden=!on;
  pause.disabled=!!locked||!live;
  pause.textContent=active?'Pause for 5 minutes':'Resume now';
  el('airMode').textContent=active?'On':paused?'Paused':on?'Waiting':'Off';
  el('routeInfo').textContent=state.subnet>4?'Manage routing from the base.':state.logging||state.roverWalk?'Finish the walk to restore routing.':state.busy?'The transfer is running. Routing resumes afterwards.':state.pending?'Waiting for the boards to confirm.':remote?'This page uses the tunnel. Change routing on your local board to stay connected.':!current?'Reconnect to read the saved setting.':!live?'Waiting for encrypted radio contact.':on?
   (paused?'Paused. Restarts after the test, update or timeout.':'Saved on. Walks, tests and updates can pause routing temporarily. Change the selection to save a different preference.'):
   active?'Running for this session only. Save On to reconnect automatically.':'Saved off. Radio control, pings and RTCM still work. Select On to enable routing.';
 }
 async function change(code){
  if(!state||state.viaPeer||waitFor!=null||Date.now()-fresh>=5000)return;
  const action=['','','Save Off and disconnect both networks? Automatic reconnect will be disabled.','Save On? This shares the base connection and activates saved port forwards after reboot.','Pause routing for up to five minutes? The saved setting stays on.','Resume routing now?'][code];
  if(!confirm(action))return;
  waitFor=code;expires=Date.now()+16500;
  el('routeResult').textContent='Waiting for confirmation…';draw();
  try{await request('/cmd',{method:'POST',headers:{'X-RangePair':'1'},body:'13 '+code+' 0 0 0'})}
  catch{waitFor=null;el('routeResult').textContent='No reply. Check the saved setting on the base.'}
 }
 function show(s){
  if(!s)return;
  if(quick&&(s.routeFlags&16)){
   quick.hidden=true;
   const link=el('rChecks');
   if(link)link.textContent='IP routing settings';
  }
  if(!primary||!('history' in s))return;
  state=s;fresh=Date.now();
  if(!(s.routeFlags&16)){
   primary.hidden=false;el('routeOptions').hidden=true;return;
  }
  queueMicrotask(draw);
 }
 const previous=window.showSecurity;
 window.showSecurity=s=>{previous?.(s);show(s)};
 if(primary){
  setInterval(draw,750);
  const panel=el('updatePanel');
  if(panel){
   const note=document.createElement('p');
   note.id='updateWhy';panel.prepend(note);
   setInterval(()=>{
    note.textContent=!online?'Connect to a board to update firmware.':state?.viaPeer?'Open a local dashboard to update. The tunnel carries this page.':
      state?.logging||state?.roverWalk?'Finish walks and export your data first.':state?.busy?'Finish the speed test first.':
      state?.tunnel?'Installing firmware temporarily pauses the IP tunnel. Saved routing resumes afterwards.':
      el('install')?.disabled?'Choose a compatible firmware file or check for an update first.':'';
   },600);
  }
 }
})();
