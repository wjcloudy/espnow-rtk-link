#pragma once
static const char page[] PROGMEM=R"RP(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover"><meta name="theme-color" content="#0b141e"><title>RangePair · Rover</title>
<style>
:root{color-scheme:dark;--bg:#0b141e;--fg:#f3f7fa;--dim:#a2b6c8;--mint:#62e5bf;--sky:#7abaff;--amber:#ffbe72;--line:#2b3c4d;--card:#142231}
[hidden]{display:none!important}*{box-sizing:border-box}body{max-width:940px;margin:auto;background:var(--bg);color:var(--fg);font:15px/1.42 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;font-variant-numeric:tabular-nums;padding:0 15px 36px}
header,.row,nav,.legend{display:flex;align-items:center;justify-content:space-between;gap:10px}
header{height:66px}header strong{display:flex;align-items:center;gap:8px;font-size:22px;letter-spacing:-.7px}
header svg{width:29px;height:29px}small,.sub,label,p{font-size:13px;color:var(--dim)}h2,h3,p{margin:0}h2{font-size:17px;letter-spacing:-.25px}h3{font-size:14px}p{margin:9px 0}
.kicker{color:var(--dim);text-transform:uppercase;letter-spacing:1.3px;font-weight:650;font-size:11px}
#link{color:var(--amber);font-size:13px;font-weight:650;padding:5px 10px;background:#ffffff09;border-radius:40px}#link:before,.dot:before{content:"";display:inline-block;height:7px;width:7px;background:currentColor;border-radius:50%;margin-right:6px;vertical-align:1px}
nav{position:sticky;top:0;z-index:2;background:var(--bg);gap:18px;border-bottom:1px solid var(--line);margin-bottom:14px}
button,a,select,input{font:inherit;min-height:43px;border:0;border-radius:9px;color:var(--fg);background:#283c50;padding:10px 12px;touch-action:manipulation}
a,button{cursor:pointer;text-decoration:none;text-align:center;font-weight:650;font-size:14px}button:active{filter:brightness(1.35)}button:disabled,a[aria-disabled=true]{opacity:.38;pointer-events:none}nav a{flex:1;min-height:40px;background:none;color:var(--dim);border-radius:0;padding:8px 0;border-bottom:2px solid transparent}nav a.active{border-color:var(--mint);color:var(--mint)}
section{scroll-margin-top:58px}article,.box{border:1px solid #253648;border-radius:16px;background:var(--card);padding:16px;margin-bottom:13px}
.hero{display:grid;grid-template-columns:1fr 1fr;gap:1px;border-radius:14px;overflow:hidden;background:var(--line);margin:13px 0}
.metric{background:var(--card);padding:13px 15px}.metric b{font-size:clamp(27px,7vw,34px);line-height:1.25;letter-spacing:-1px}.metric span{margin-left:4px;color:var(--dim);font-size:12px}
.metric small{display:block;margin-bottom:4px}.mint{color:var(--mint)}.sky{color:var(--sky)}.amber{color:var(--amber)}
#settings,#details{font-size:13px;color:var(--dim)}.legend{justify-content:flex-start;flex-wrap:wrap;font-size:12px;gap:16px}
canvas{width:100%;height:148px;display:block;margin:12px 0}
.line{border-top:1px solid var(--line);padding-top:12px;margin-top:13px}
.flex,.form{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:13px}
.form select,.form input{font-size:16px;width:100%;min-width:0;margin-top:6px;background:#0e1a27;border:1px solid #33485e}
.form label{min-width:0}button.primary{background:var(--mint);color:#0c2628}button.danger{color:#ffc59c;background:#413331}button.wide{display:block;width:100%;margin-top:10px}
#note{font-size:13px;color:var(--mint);padding:0 1px 12px;min-height:29px}#warning{background:#442b21;color:#ffdfbb;padding:10px;border-radius:10px;margin-bottom:12px}
#results{margin-top:12px;border-collapse:collapse;width:100%;font-size:13px}td,th{text-align:right;padding:7px 0;border-top:1px solid var(--line)}td:first-child,th:first-child{text-align:left}th{font-weight:500;color:var(--dim)}
footer{text-align:center;color:var(--dim);font-size:12px;padding:12px}
@media(min-width:750px){main{display:grid;grid-template-columns:1.12fr 1fr;gap:15px}.hero{margin-top:15px}nav{justify-content:flex-start}nav a{flex:none;padding:9px 18px}canvas{height:173px}}
</style></head><body>
<header><strong><svg viewBox="0 0 32 32" fill="none" stroke="#62e5bf" stroke-width="2.7" stroke-linecap="round"><path d="M2 17h6l4-12 6 22 4-15 3 5h5"/></svg>RangePair</strong><span id="link" role="status">Connecting</span></header>
<nav><a href="#live" class="active">Live</a><a href="#walk">Walk</a><a href="#speed">Speed</a><a href="#radio">Radio</a></nav>
<div id="warning" hidden></div>
<main><div>
<section id="live"><div class="row"><span class="kicker">Rover · CH <span id="channel">–</span></span><strong id="settings">Waiting for radio</strong></div>
<div class="hero">
<div class="metric"><small>At rover</small><b class="mint" id="down">—</b><span>dBm</span></div>
<div class="metric"><small>At base</small><b class="sky" id="up">—</b><span>dBm</span></div>
<div class="metric"><small>Round trip</small><b id="rtt">—</b><span>ms</span></div>
<div class="metric"><small>Confirmed</small><b id="quality">—</b><span>%</span></div></div>
<article><div class="row"><h2>Signal history</h2><small id="age">—</small></div>
<canvas id="plot" aria-label="Last 45 received pings and gaps"></canvas>
<div class="legend"><span class="dot mint">Rover</span><span class="dot sky">Base</span><span class="dot amber">Gap / no reply</span></div>
<div class="row line"><span class="sub" id="totals">Waiting for pings</span><small id="number"></small></div>
</article></section>
<section id="walk"><article><div class="row"><h2>Range walk</h2><strong class="mint" id="count">0 samples</strong></div>
<p id="walkinfo">The rover keeps the latest 1,024 samples in memory, even with your screen locked.</p>
<p id="walkWhy" role="status"></p>
<div class="flex"><button id="record" aria-describedby="walkWhy" class="primary">Start walk</button><button id="mark">Mark point</button></div>
<a id="csv" download="RangePair-walk.csv" href="/walk.csv" style="display:block;margin-top:10px">Download walk CSV</a>
</article></section>
<section id="speed"><article><div class="row"><h2>Radio speed test</h2><span class="kicker">Master → rover</span></div>
<div class="form"><label>Seconds<input id="sec" type="number" min="1" max="60" value="5" inputmode="numeric"></label>
<label>Bytes per packet<input id="bytes" type="number" min="1" max="230" value="230" inputmode="numeric"></label></div>
<button id="run" aria-describedby="speednote" class="primary wide">Run test</button>
<p id="speednote">Pings pause during a transfer. Keep both boards powered.</p>
<p id="wifiDiag" hidden></p>
<table id="results" hidden><thead><tr><th>Rate</th><th>Enc.</th><th>Received</th><th>Loss</th><th>kbps</th></tr></thead><tbody id="rows"></tbody></table>
</article></section></div><div>
<div id="note" role="status">Connecting to the rover…</div>
<section id="radio"><article><div class="row"><h2>Radio settings</h2><small>Both boards</small></div>
<div class="form"><label>ESP-NOW rate<select id="mode"><option>1 Mbps</option><option>6 Mbps</option><option>18 Mbps</option><option>LR 500 kbps</option><option>LR 250 kbps</option></select></label>
<label>Transmit power limit<select id="power"><option>2 dBm</option><option>11 dBm</option><option>15 dBm</option><option>18 dBm</option></select></label></div>
<div class="form"><label>Ping interval (ms)<input id="interval" type="number" inputmode="numeric" min="250" max="2000" value="1000"></label><label>After applying<select id="persist"><option>Revert on restart</option><option>Save on both</option></select></label></div>
<button class="primary wide" id="apply">Apply settings</button>
<p id="radioWhy" role="status"></p>
<p>Both boards change together. Four missed pings restore the previous settings. Power also affects Wi-Fi.</p>
</article></section>
<article><div class="row"><h2>PWM brightness</h2><strong class="mint" id="lampNow">—</strong></div>
<p>Single LED only. RGB brightness is set separately.</p>
<div class="form"><label>Brightness (%)<input type="number" step="0.1" min="0" max="100" inputmode="decimal" id="lamp" value="5"></label>
<button id="lampSave" class="primary" style="align-self:end" disabled>Save on both</button></div>
<button id="lampLocal" class="primary wide" hidden>Save rover only</button><p id="lampHelp">0 switches off both LEDs. Try 1% at night. Saved across restarts.</p></article>
<article><div class="row"><h2>ESP-NOW encryption</h2><strong id="encState">—</strong></div>
<p id="encHint">Waiting for rover</p>
<button id="switchEnc" class="wide" disabled>Change encryption</button>
<p id="encNote" role="status"></p></article>
<article><div class="row"><h2>IP tunnel</h2><strong class="sky" id="airMode">—</strong></div>
<p>Turn on to reach the other board’s network or share the base’s internet connection. Corrections have priority.</p>
<p>Corrections and range walks work with routing off. Pausing disconnects remote clients.</p>
<p id="airInfo">Requires v6 on both boards. Use encrypted mode.</p>
<button class="wide" id="airSwitch" disabled>Start tunnel</button>
<p id="ipHelp">From the base USB Ethernet port or RangePair-Base hotspot, open the rover dashboard at 192.168.4.1 through the tunnel. The base at 192.168.5.1 offers TCP and UDP echo on port 5090. Its home Wi-Fi address is separate.</p>
<p id="airCounts"></p></article>
<article><h2>2.4 GHz channel</h2>
<p id="channelInfo">Waiting for rover</p>
<div class="form"><label>New channel<select id="newch"><option value="1">1</option><option value="2">2</option><option value="3">3</option><option value="4">4</option><option value="5">5</option><option value="6">6</option><option value="7">7</option><option value="8">8</option><option value="9">9</option><option value="10">10</option><option value="11">11</option></select></label><button id="move" style="align-self:end">Move pair</button></div>
<p>Finish walks first. Rejoin the hotspot after both boards confirm the move.</p></article>
<article id="hotspotPanel"><div class="row"><h2>Rover hotspot</h2><small class="mint" id="clients">Online</small></div>
<p>Rover hotspot · 192.168.4.1</p>
<p id="saved"></p>
<div class="flex"><button id="saveon">Keep on after restart</button><button id="off" class="danger">Off until restart</button></div>
<button class="danger wide" id="saveoff">Switch off and save</button>
<p>To turn Wi-Fi back on, hold BOOT on the running rover for 2 seconds, then release. Holding for 10 seconds resets this board on release. You can also use the Windows app.</p><p id="apWhy"></p></article>
<article><h2>Diagnostics</h2><p id="details"></p><button id="blink" class="wide">Light rover LED for 3 s</button>
<p>Confirmed shows full round trips since startup. Gaps are counted when the next ping arrives. Download before restarting.</p></article>
</div></main><footer>RangePair 6.37 · Local connection · No internet required</footer>
<script>
'use strict';
const $=id=>document.getElementById(id), text=(k,v)=>$(k).textContent=v, modes=['1M','6M','18M','LR500','LR250','Wi-Fi'];
let last=null, dirty=false, online=false, busy=false, lastTest='', hold=0, h=[], configKey='';
document.querySelectorAll('nav a').forEach(a=>a.onclick=()=>{document.querySelectorAll('nav a').forEach(b=>b.classList.toggle('active',a===b))});
function plot(){
 const el=$('plot'),w=el.clientWidth,z=el.clientHeight,d=window.devicePixelRatio||1;
 el.width=w*d;el.height=z*d;const c=el.getContext('2d');c.scale(d,d);c.font='11px system-ui';
 const palette=getComputedStyle(document.documentElement),ink=k=>palette.getPropertyValue('--'+k).trim();
 const x=i=>34+(w-40)*(45-h.length+i)/44,y=v=>6+(z-15)*Math.min(1,Math.abs(v)/100);
 for(let i=0;i<=100;i+=20){c.fillStyle=ink('dim');c.fillText(-i,0,y(i)+4);c.fillStyle=ink('line');c.fillRect(34,y(i),w-39,1)}
 h.forEach((a,i)=>{if(!a[2]||a[3]){c.fillStyle='#ffbe72';c.fillRect(x(i)-2,z-15,4,7)}});
 [ink('mint'),ink('sky')].forEach((color,k)=>{c.strokeStyle=c.fillStyle=color;c.lineWidth=2;c.beginPath();
 h.forEach((a,i)=>{if(!a[k])return;if(!i||a[3]||!h[i-1][k])c.moveTo(x(i),y(a[k]));else c.lineTo(x(i),y(a[k]));
 c.fillRect(x(i)-1.5,y(a[k])-1.5,3,3)});c.stroke()});
}
function update(s){
 window.showOta?.(s);window.showSecurity?.(s);
 if(!last||last.ch!==s.ch)$('newch').value=s.ch;
 text('channel',s.ch);text('channelInfo','Channel '+s.ch+(s.wState===3?' · Locked to base Wi-Fi. Disconnect it to move.':s.tunnel&&(s.isBase||s.rev<626)?' · Stop the tunnel to move.':' · ESP-NOW and Wi-Fi'));
 $('move').disabled=!!((s.tunnel&&s.isBase)||s.wState===3||s.busy||s.pending||s.logging||s.age>5000);
 if(s.lamp!=null&&(!last||s.lamp!==last.lamp)&&document.activeElement!==$('lamp'))$('lamp').value=s.lamp/10;
 last=s;online=true;h=s.history;plot();
 $('channel').parentNode.firstChild.data=(s.isBase?'Base':'Rover')+' · CH ';
 $('record').closest('article').querySelector('h2').textContent=s.isBase?'Base walk log':'Rover walk log';
 const live=s.age<=Math.max(1300,s.interval*2.5), ok=live&&!s.busy;
 text('link',s.busy?'Testing':live?'Confirmed':'No radio link');
 $('link').style.color=live&&!s.busy?'var(--mint)':'var(--amber)';
 text('lampNow',s.lamp==null?'Requires v5':s.lamp?s.lamp/10+'%':'Off');
 $('lampSave').disabled=s.lamp==null||!!(s.pending||s.busy);
 $('lampLocal').hidden=s.fw!==6;
 $('lampLocal').disabled=!!(s.busy||s.pending);
 text('lampSave',live?'Save on both':'Retry both');
 text('lampHelp',s.lamp==null?'Update the rover for LED control.':s.busy?'Finish the speed test first.':s.pending?'Waiting for the pair…':!live?(s.fw===6?'Master link stale. You can still save on this rover.':'Master link stale. Retry both or update rover to v6 for local saving.'):s.localLamp?'Rover has its own saved brightness. Save on both to resume following the master.':/LED/.test(s.note)?s.note:'Use 0 for off. Save on both requires a radio reply.');
 const supported=s.enc===0||s.enc===1;
 text('encState',!supported?'—':s.enc?'On':'Off');
 $('encState').className=s.enc?'mint':'amber';
 text('encHint',!supported?'Encryption control needs v5 on both boards.':s.enc?'AES-128 CCMP is on. Switching off makes radio traffic readable. The Wi-Fi hotspot stays password protected.':'ESP-NOW traffic is unencrypted. Use this mode only for testing.');
 text('switchEnc',!supported?'Update both boards':s.enc?'Turn off and save':'Turn on and save');
 $('switchEnc').className=s.enc?'wide danger':'wide primary';
 $('switchEnc').disabled=!supported||!live||!!(s.pending||s.busy||s.logging)||!!window.gpsBusy;
 text('encNote',s.pending?'Waiting for the pair…':s.logging||window.gpsBusy?'Finish your walk before changing encryption.':!live?'Move within range to change encryption.':(s.note||'').startsWith('Encryption')?s.note:'');
 text('settings',(s.wifiLink?(s.wifiMax?'Wi-Fi ≤ '+s.wifiMax+' Mbps':'Wi-Fi auto'):modes[s.mode])+'   /   '+s.cap/4+' dBm   /   '+s.interval+' ms'+(supported?(s.enc?'   /   Encrypted':'   /   Unencrypted'):''));
 text('down',ok?s.down:'—');text('up',ok?s.up:'—');text('rtt',ok?(s.us/1000).toFixed(2):'—');
 text('quality',s.ok+s.miss?(100*s.ok/(s.ok+s.miss)).toFixed(1):'—');
 text('age',s.age>4000000000?'No replies':(s.age/1000).toFixed(1)+' s ago');
 text('totals',s.ok+' confirmed   ·   '+s.miss+' unconfirmed');text('number',s.seq==null?'':'#'+s.seq);
 text('count',(s.logging?'● ':'')+Math.min(1024,s.count)+' samples');
 text('walkinfo',(s.logging?'Recording · Marker '+s.mark+'. ':'')+'Keeps the latest 1,024 received pings in RAM, even with your screen locked.'+(s.count>1024?' Older rows overwritten.':''));
 text('record',s.logging?'Finish walk':'Start walk');$('mark').disabled=!s.logging;
 $('csv').setAttribute('aria-disabled',s.count?'false':'true');
 const key=[s.boot,s.mode,s.power,s.interval].join('/');
 if(!dirty&&key!==configKey){$('mode').selectedIndex=s.mode;$('power').selectedIndex=s.power;$('interval').value=s.interval;configKey=key}
 $('hotspotPanel').hidden=!!s.usbLan||(!window.Phone&&location.hash!=='#hotspot');
 text('clients',s.ap===0?'Off':s.clients+' connected');text('saved','After restart: '+(s.saved?'on':'off'));
 text('details','Channel '+s.ch+' · '+Math.floor(s.ms/1000)+' s uptime · '+Math.round(s.heap/1024)+' KiB free · LED GPIO '+(s.ledPin??2)+(s.lamp==null?'':' at '+s.lamp/10+'% PWM'));
 $('apply').disabled=s.busy||s.pending||!live;$('run').disabled=!!s.pending||(!s.busy&&(!live||!!s.correcting||!!s.logging));
 text('run',s.busy?'Stop transfer':'Run test');text('speednote',s.busy?'Receiving packets…':s.correcting?'Pause RTCM in Link & corrections for a raw test. To keep corrections running, use TCP or UDP echo in the tunnel from Android or Windows.':s.logging?'Finish the rover walk first.':s.wifiLink?'Direct Wi-Fi uses receiver feedback to pace the transfer. Target loss is below 0.1%.':'Pings pause during a transfer. Results show delivered payload.');
 if(s.test&&s.elapsed&&s.sent&&lastTest!==s.boot+'/'+s.test){
   lastTest=s.boot+'/'+s.test;$('results').hidden=false;
   const d=s.testWifi;
   $('wifiDiag').hidden=!d;
   if(d)text('wifiDiag','Last Wi-Fi run · '+((s.sent-s.rx)*1000<s.sent?'Under 0.1% loss':'Loss at least 0.1%')+
     ' · Failed sends '+d.failed+' · Missing after queue '+Math.max(0,s.sent-d.failed-s.rx)+
     ' · Rover queue peak '+d.peak+'/256 · Overflow '+d.overflow+' · Authentication failures '+d.auth+
     ' · Old sequences '+d.stale+' · Invalid '+d.invalid+' · Socket errors '+d.errors);
   const row=$('rows').insertRow(0);
   [modes[s.testmode],s.testenc==null?'—':s.testenc?'On':'Off',s.rx+'/'+s.sent,(100*(s.sent-s.rx)/s.sent).toFixed(3)+'%',(s.rx*s.bytes*8000/s.elapsed).toFixed(1)].forEach(t=>row.insertCell().textContent=t);
   if($('rows').rows.length>8)$('rows').deleteRow(-1)
 }
 for(const id of ['off','saveoff','saveon','record','blink'])$(id).disabled=false;
 const upgrading=[1,2,3,4,5,8].includes(s.ota);
 text('airMode',s.tunnel?'On':'Off');text('airSwitch',s.tunnel?'Stop tunnel':'Start tunnel');
 text('airCounts',s.fw===6&&s.iptx!=null?'IP packets · '+s.iptx+' sent / '+s.iprx+' received / '+s.ipdrop+' dropped':'');
 text('airInfo',s.fw!==6?'Update both boards to v6.':!s.enc?'Enable ESP-NOW encryption first.':s.tunnel?(s.wShare?'Base Wi-Fi shared · Check internet access on your device.':'Local networks linked · Connect the base to Wi-Fi for internet.'):s.note&&s.note.toLowerCase().includes('tunnel')?s.note:'');
 $('airSwitch').classList.toggle('primary',!s.tunnel);$('airSwitch').classList.toggle('danger',!!s.tunnel);
 $('airSwitch').disabled=s.fw!==6||upgrading||s.busy||s.pending||s.logging||!s.enc||(!live&&!s.tunnel);
 if(upgrading||(s.tunnel&&(!(s.rev>=624)||!(s.baseRev>=624))))$('apply').disabled=true;
 text('radioWhy',upgrading?'Wait for the update.':s.busy?'Stop the speed test first.':s.pending?'Waiting for the pair…':!live?'Waiting for a fresh radio ping.':$('apply').disabled?'Stop the tunnel or update both boards to v6.24.':s.tunnel?'Rate, power and ping timing sync live. The tunnel requires encryption.':'');
 if(upgrading||s.tunnel&&(s.board!=='s3-n16r8'||s.rev<626))$('move').disabled=true;
 const canPause=window.canPauseTask?.(s);
 const block=s.tunnel&&!canPause;
 const away=s.viaPeer?'This page uses the tunnel. Open your local board from the board menu first.':
   s.subnet>4?'Start this task on the primary pair.':'Pause IP routing from the local dashboard first.';
 const otherBusy=upgrading?'Wait for the firmware update.':s.pending?'Waiting for the boards to finish the previous request.':'';
 const walkBlock=otherBusy||(s.busy?'Finish the speed test first.':block?away:s.roverWalk?'Finish the rover walk first.':s.tunnel&&!live?'Wait for a radio reply before pausing routing.':'');
 const speedBlock=otherBusy||(!live?'Waiting for a fresh radio ping.':s.subnet>4?'Run the test on the primary pair.':s.roverWalk?'Finish the rover walk first.':s.correcting||s.logging?$('speednote').textContent:block?away:'');
 $('record').disabled=s.logging?upgrading:!!walkBlock;
 $('mark').disabled=upgrading||!s.logging;
 $('run').disabled=s.busy?upgrading:!!speedBlock;
 text('walkWhy',s.logging?'Mark points as you go. Finish the walk to save the log in memory.'+((s.routeFlags&2)?' IP routing resumes automatically.':''):
   walkBlock||(s.tunnel?'Starting a walk pauses the IP tunnel for all clients. It resumes when you finish. ':'')+'Start recording to mark points.'+(s.count?'':' Download is available after the first sample.'));
 if(!s.busy&&speedBlock)text('speednote',speedBlock);
 else if(!s.busy&&s.tunnel)text('speednote','The IP tunnel pauses for this test and resumes automatically. '+$('speednote').textContent);
 if(upgrading||s.tunnel)for(const id of ['switchEnc','off','saveoff','saveon'])$(id).disabled=true;
 if(s.wifiLink||s.subnet>4)$('switchEnc').disabled=$('move').disabled=true;
 if(s.wifiLink||s.tunnel||upgrading||s.subnet>4)text('encNote',upgrading?'Wait for the firmware update.':s.subnet>4?'Use the primary pair.':s.wifiLink?'Return to ESP-NOW to change encryption.':'The tunnel requires encryption. Turn off IP routing first. It cannot resume with encryption off.');
 if(s.wifiLink)text('channelInfo','Direct Wi-Fi sets the channel. Return to ESP-NOW to change it.');
 else if($('move').disabled&&s.wState!==3)text('channelInfo',s.subnet>4?'Use the primary pair.':otherBusy||(s.logging?'Finish the walk first.':s.busy?'Wait for the speed test.':s.age>5000?'Waiting for the other board.':'Pause IP routing before changing the channel.'));
 if(s.tunnel||upgrading)text('apWhy',upgrading?'Wait for the firmware update.':'Changing the hotspot can disconnect this network. Pause IP routing from the local board first.');
 else text('apWhy',s.usbLan?'USB Ethernet is active. Switch the rover LAN to Wi-Fi to use its hotspot.':'');
 if(s.usbLan)for(const id of ['off','saveoff','saveon'])$(id).disabled=true;
 if(upgrading)for(const id of ['lampSave','lampLocal','blink'])$(id).disabled=true;
 if(/^(Base offline|Rover offline|No board connected)/.test($('warning').textContent))hold=0;
 if(Date.now()>hold){text('note',s.note);$('warning').hidden=true}
}
function warn(t){text('warning',t);$('warning').hidden=false;hold=Date.now()+3500}
async function request(path,init){const ac=new AbortController(),tm=setTimeout(()=>ac.abort(),3500);try{
 const res=await fetch(path,{...init,signal:ac.signal,cache:'no-store'});if(!res.ok)throw Error(await res.text());return await res.text()
}finally{clearTimeout(tm)}}
function offlineControls(){
 window.otaOffline?.();
 for(const id of ['airSwitch','lampSave','lampLocal','switchEnc','move','apply','run','record','mark','blink','off','saveoff','saveon'])$(id).disabled=true;
 $('csv').setAttribute('aria-disabled','true');
 text('details','Offline · reconnect to refresh device settings.');
 text('speednote','Reconnect to check the current test.');
 text('walkWhy','Reconnect to start or finish a walk.');text('walkinfo','Reconnect to check recording status.');
}
offlineControls();
async function poll(){if((document.hidden&&!window.Phone)||window.uploadingNow?.()){setTimeout(poll,900);return}try{update(JSON.parse(await request('/state')))}catch(e){
 online=false;offlineControls();text('lampHelp','Connect to the rover hotspot or Android USB dashboard to save.');$('switchEnc').disabled=true;text('link',window.baseDashboard?'Base offline':'Rover offline');$('link').style.color='var(--amber)';
 ['down','up','rtt','quality'].forEach(k=>text(k,'—'));warn(window.baseDashboard?'Base offline. Check home Wi-Fi.':window.Phone?'No board connected. Open Connections to choose USB or Wi-Fi.':'Rover offline. Check the hotspot or USB connection.')
}finally{setTimeout(poll,last&&last.busy?1300:600)}}
async function cmd(op,a=0,b=0,c=0,d=0){
 if(!online||busy)return warn(online?'Please wait for the current request.':'Rover offline. Reconnect and retry.');busy=true;
 try{await request('/cmd',{method:'POST',headers:{'X-RangePair':'1'},body:[op,a,b,c,d].join(' ')});
 text('note','Request queued');hold=Date.now()+420;
 if(op==11||op==12)text('lampHelp','Saving LED brightness…');
 if(op==1){dirty=false;configKey='';$('persist').selectedIndex=0}
 }catch(e){warn('Request failed. Check the live settings before retrying.')}finally{busy=false}
}
['power','mode','interval'].forEach(k=>$(k).oninput=()=>dirty=true);
function number(k){let e=$(k);return e.value&&e.checkValidity()&&Number.isInteger(+e.value)?+e.value:0}
$('apply').onclick=()=>{const p=$('power').selectedIndex,i=number('interval');if(!i)return warn('Use 250–2000 ms.');
 if(p>1&&!confirm('Check local power limits including antenna gain. Apply this cap to both boards?'))return;
 cmd(1,$('mode').selectedIndex,p,i,$('persist').selectedIndex)};
$('run').onclick=async()=>{if(!last)return;if(last.busy)return cmd(8);if(!number('sec')||!number('bytes'))return warn('Use 1–60 seconds and 1–230 bytes.');
 if(dirty)return warn('Apply the pending radio changes first.');
 const seconds=number('sec'),bytes=number('bytes');
 if(last.tunnel&&!await window.pauseForTask?.('speed test',warn))return;
 cmd(2,seconds,bytes)};
$('record').onclick=async()=>{
 if(!last)return;
 if(last.logging)return cmd(4);
 if(last.count&&!confirm('Replace the previous walk on this board?'))return;
 if(last.tunnel&&!await window.pauseForTask?.('walk',warn))return;
 cmd(3)
};
$('mark').onclick=()=>cmd(5);$('blink').onclick=()=>cmd(6);$('saveon').onclick=()=>cmd(7,1,1);
function off(save){if(confirm('This will disconnect your phone. Hold BOOT for 2 seconds to restore the hotspot.'+(save?' The hotspot will stay off after restart.':'')))cmd(7,0,save)}
$('off').onclick=()=>off(0);$('saveoff').onclick=()=>off(1);
$('airSwitch').onclick=()=>{
 if(!online||!last)return;
 if(confirm(last.tunnel?'Stop routing? Remote clients will disconnect.':'Connect both networks? USB Ethernet may reconnect and take over internet traffic when the base has Wi-Fi.'))cmd(13,last.tunnel?0:1)
};
$('lampLocal').onclick=()=>saveLamp(12);
$('lampSave').onclick=()=>saveLamp(11);
function saveLamp(op){
 const v=$('lamp');if(!v.value||!v.checkValidity())return text('lampHelp','Choose 0 to 100% in steps of 0.1%.');
 cmd(op,Math.round(+v.value*10))
};
$('switchEnc').onclick=()=>{
 if(!online||!last||$('switchEnc').disabled)return;
 const target=last.enc?0:1;
 const question=target?'Enable ESP-NOW encryption on both boards and save?':'Turn off ESP-NOW encryption on both boards and save? Nearby receivers could read test and control traffic. This persists after restart. The Wi-Fi password stays unchanged.';
 if(confirm(question)){ $('switchEnc').disabled=true;cmd(10,target,1) }
};
$('move').onclick=()=>{const dest=+$('newch').value;if(!last||last.ch===dest)return warn('Choose a different channel.');
 if(confirm('Move both boards from channel '+last.ch+' to '+dest+' and save? '+(last.tunnel?'The tunnel will pause and reconnect after confirmation. ':'')+'Rejoin the rover hotspot if needed.'))cmd(9,dest,1)};
window.addEventListener('resize',plot);poll();
</script></body></html>)RP";
