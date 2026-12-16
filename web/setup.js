// One in-memory flow shared by the rover and Android. No credentials or coordinates.
function setupWizard(host,go,phone){
 const goals=[
  ['walk','Range walk',phone?'Record signal and GPS on the phone':'Log radio samples on this board'],
  ['speed','Speed test','Measure ESP-NOW throughput'],
  ['rtk','RTK corrections','Set GPS ports and baud rates'],
  ['tunnel','IP tunnel','Connect the two local networks'],
  ['both','RTK + IP tunnel','Send GPS corrections and network traffic together']
 ];
 host.innerHTML=`<article class="guide">
 <ol aria-label="Setup progress"><li>Task</li><li>Link</li><li>Radio</li><li>Review</li></ol>
 <div><h2 tabindex="-1">What are you setting up?</h2>
 <div class="goals">${[4,2,3,0,1].map(i=>{const [,label,detail]=goals[i];return '<button aria-pressed="false" type="button" value="'+i+'"><b>'+label+'</b><small>'+detail+'</small></button>'}).join('')}</div>
 <p>Choose a starting point. You can run RTK and the tunnel together at any time.</p>${phone?'':'<a href="/access">Set dashboard and hotspot passwords →</a>'}</div>
 <div hidden><h2 tabindex="-1">Check both boards</h2>
 <p>Power both boards with antennas attached. Keep them close together until you see a fresh radio reply.</p>
 <dl><dt>Rover</dt><dd></dd><dt>Base</dt><dd></dd><dt>Encryption</dt><dd></dd></dl>
 <button id="testLight">Blink rover LED</button> <button id="secureLink">Enable encryption</button>
 <p id="linkHelp"></p></div>
 <div hidden><h2 tabindex="-1">Choose the radio rate</h2>
 <p id="rateHelp"></p>
 <label>ESP-NOW rate<select id="pickRate"></select></label>
 <p id="kept"></p>
 <label class="saveRate"><input type="checkbox" id="keepRate"> Use this rate after restart</label>
 <p id="rateNote" role="status"></p></div>
 <div hidden><h2 tabindex="-1"></h2><dl><dt>Rate</dt><dd></dd><dt>Channel</dt><dd></dd><dt>Encryption</dt><dd></dd></dl>
 <p id="nextHelp"></p><button id="extraTask"></button></div>
 <p id="blocker" role="status"></p>
 <div class="guideFoot"><button id="prevStep">Back</button><button id="nextStep" class="primary">Continue</button></div>
 </article>`;
 const find=id=>host.querySelector('#'+id), steps=[...host.querySelectorAll('article>div:not(.guideFoot)')];
 const choices=[...host.querySelectorAll('.goals button')],rate=find('pickRate'),remember=find('keepRate'),next=find('nextStep');
 rate.innerHTML=$('mode').innerHTML;
 let step=0,goal=-1,pending=null,confirmed=null,picked=false;
 const put=(n,t)=>{if(n.textContent!==t)n.textContent=t};
 const key=()=>goals[goal]?.[0], needsKey=()=>['rtk','tunnel','both'].includes(key());
 const label=()=>key()==='walk'&&phone?'GPS map':goals[goal]?.[1];
 function ready(){
  const s=last;
  if(!online||!s)return phone?'Connect the rover by USB or join its hotspot.':'Join the rover hotspot and reopen this page.';
  if(s.busy||s.logging||window.gpsBusy||s.bootPending||[1,2,3,4,5,8].includes(s.ota)||window.uploadingNow?.())return 'Finish the active test, walk or update first.';
  if(key()==='speed'&&s.correcting)return 'Pause RTCM in RTK corrections for a raw speed test, or use TCP or UDP echo in the tunnel to keep corrections running.';
  if(s.tunnel&&!needsKey()&&!(phone&&key()==='walk'))return 'Stop the IP tunnel before configuring this task.';
  if(busy||s.pending)return 'Waiting for the boards…';
  if(!(s.age>=0&&s.age<=Math.max(1300,s.interval*2.5)))return 'Waiting for a fresh reply from the base.';
  if(needsKey()&&!s.enc)return 'This task needs encryption. Enable it in the link check.';
  return '';
 }
 function refresh(){
  if(step===0&&!pending){put(find('blocker'),'');next.disabled=goal<0;put(next,'Continue');return}
  const s=online&&last,why=ready(),enc=s?(s.enc?'On':'Off'):'—';
  const values=[s?'Connected':'Offline',s&&s.age>=0&&s.age<=Math.max(1300,s.interval*2.5)?(s.age/1000).toFixed(1)+' s ago':'No recent reply',enc,
   s?rate.options[s.mode]?.textContent:'—',s?s.ch:'—',enc];
  host.querySelectorAll('dd').forEach((n,i)=>put(n,String(values[i])));
  find('secureLink').hidden=!s||!!s.enc;
  find('secureLink').disabled=$('switchEnc').disabled||!!busy;
  find('testLight').disabled=!s||!!busy||$('blink').disabled||!s.lamp;
  put(find('linkHelp'),s&&!s.lamp?'The LED is off. Adjust it under PWM brightness.':'The optional LED check flashes for three seconds.');
  const matches=p=>s&&s.boot===p.boot&&s.baseBoot===p.baseBoot&&s.mode===p.rate&&s.power===p.before.power&&s.interval===p.before.interval;
  if(confirmed&&s&&!matches(confirmed)){
   confirmed=null;put(find('rateNote'),'The radio settings changed or a board restarted. Check the current rate.');
  }
  if(pending){
   const fresh=matches(pending)&&!s.pending&&!why&&s.confirmedSeq&&s.confirmedSeq!==pending.before.confirmedSeq;
   if(fresh&&s.rateRequest&&s.rateRequest!==pending.before.rateRequest){
    confirmed=pending;pending=null;remember.checked=false;picked=false;
    put(find('rateNote'),!confirmed.save?'Rate confirmed until restart.':s.rateSaved===1?'Rate confirmed and saved on the base.':'Rate active. Saving failed or was not confirmed. Check before restarting.');
   }else if(Date.now()>pending.end||s&&(s.boot!==pending.boot||s.baseBoot!==pending.baseBoot)){
    pending=null;put(find('rateNote'),'Change unconfirmed. Check the live rate and both firmware versions before retrying.');
   }
  }
  if(s&&!picked)rate.selectedIndex=s.mode;
  const changed=!!s&&rate.selectedIndex!==s.mode;
  rate.disabled=!!pending||!s||!!s.tunnel;
  remember.disabled=!changed||rate.disabled;
  put(find('kept'),s?.tunnel?'The tunnel is running. Keep the current rate to continue with both services.':s?'Current rate · '+rate.options[s.mode]?.textContent+' · '+s.cap/4+' dBm · '+s.interval+' ms. Power and ping interval stay unchanged.'+(s.tunnel?' Stop the tunnel to change rate.':''):'');
  const conflict=step===2&&changed&&(s.tunnel||dirty);
  put(find('blocker'),pending?'Checking the new rate…':why||(conflict?'Resolve pending radio edits or stop the tunnel before changing rate.':''));
  next.disabled=!!(pending||why||conflict||goal<0);
  put(next,step===3?(key()==='both'?'Set up both':'Open '+label()):step===2&&changed?'Apply rate':'Continue');
 }
 function show(n){
  step=n;steps.forEach((e,i)=>e.hidden=i!==n);
  host.querySelectorAll('li').forEach((e,i)=>{if(i===n)e.setAttribute('aria-current','step');else e.removeAttribute('aria-current');e.classList.toggle('done',i<n)});
  if(n===2)put(find('rateHelp'),['For distance try LR 250 kbps. A lower rate trades throughput for range.','Try 6 or 18 Mbps at short range. Test each rate separately.','Start with 1 Mbps. Allow enough capacity for corrections and network traffic.','Start with 6 Mbps at short range. Long range modes have less capacity for IP traffic.','Both services share one radio. Corrections get priority. Try 1 Mbps first, or 6 Mbps at short range.'][goal]);
  if(n===3){
   put(steps[3].querySelector('h2'),label());
   put(find('nextHelp'),[phone?'Allow location access. Start a GPS walk outside or use the rover log without GPS.':'Start a walk, mark points along the route and export the CSV before restarting the rover.','Choose the duration and packet size, then run the test. Pings pause during transfer.','Check both UART pin assignments and set each baud rate to match its receiver. Enable corrections and check the output counters.','Start the tunnel to reach the rover from the base. Base Wi-Fi is optional for internet access.','Save the GPS baud rates, then start the IP tunnel. Each has its own control. The live diagram shows both over one link.'][goal]);
   const extra=find('extraTask');extra.hidden=goal<2&&!(phone&&goal===0);
   put(extra,goal===2||goal===4?'Check receiver pins':goal===3?'Set up base Wi-Fi':'Use board log');
   extra.onclick=()=>go(goal===2||goal===4?'pins':goal===3?'wifi':'walk');
  }
  put(find('prevStep'),n?'Back':'Exit');refresh();
  if(n&&host.getClientRects().length){window.scrollTo(0,0);steps[n].querySelector('h2').focus({preventScroll:true})}
 }
 choices.forEach((b,i)=>b.onclick=()=>{
  goal=Number(b.value);choices.forEach(c=>c.setAttribute('aria-pressed',String(c===b)));refresh();
 });
 rate.onchange=()=>{confirmed=null;picked=true;remember.checked=false;put(find('rateNote'),'');refresh()};
 find('testLight').onclick=()=>{if(online&&last?.lamp)$('blink').click()};
 find('secureLink').onclick=()=>{if(online&&last?.enc===0)$('switchEnc').click()};
 find('prevStep').onclick=()=>step?show(step-1):go('live');
 next.onclick=()=>{
  refresh();if(next.disabled)return;
  if(step===2&&rate.selectedIndex!==last.mode){
   const s=last,i=rate.selectedIndex;
   if(!s.baseRev||s.baseRev<612){
    put(find('rateNote'),'Update both boards to v6.12 or later for verified setup, or use Radio to change rate manually.');return;
   }
   if(!confirm('Apply '+rate.options[i].textContent+' on both boards'+(remember.checked?' and save these radio settings':' until restart')+'? The link may pause.'))return;
   confirmed=null;put(find('rateNote'),'');
   pending={before:s,boot:s.boot,baseBoot:s.baseBoot,rate:i,save:remember.checked,end:Date.now()+12000};
   cmd(1,i,s.power,s.interval,+remember.checked);refresh();return;
  }
  if(step===3){const dest=phone&&goal===0?'gps':['both','rtk'].includes(key())?'settings':key();
   go(dest);confirmed=null;step=0;goal=-1;picked=false;remember.checked=false;
   choices.forEach(b=>b.setAttribute('aria-pressed','false'));put(find('rateNote'),'');put(find('blocker'),'');show(0);return}
  show(step+1);
 };
 find('prevStep').textContent='Exit';
 show(0);setInterval(()=>{if(host.getClientRects().length||pending)refresh()},500);
}
