'use strict';
window.Station=(()=>{
 const panel=E('stationPanel'),input=E('masterCoords'),button=E('setMaster');
 let pending=null,tracking=false,expiry=0,selected=null,touch=null;
 const stored=()=>{
   const a=(fixInfo.master||'').split(',');
   return a.length===3?[+a[0],+a[1],a[2]?+a[2]:null]:null
 };
 const latlon=p=>p.slice(0,2).map(n=>n.toFixed(7)).join(', ');
 const distance=d=>Number.isFinite(d)?Math.round(d).toLocaleString()+' m':'—';
 const marker=()=>!panel.hidden?pending:recording||!file?stored():loggedMaster;
 const rover=()=>{
   if(recording)return fixInfo.lat!=null&&fixInfo.age<=3000?merc(fixInfo.lat,fixInfo.lon):null;
   const last=points[points.length-1];return last?last.xy:null
 };
 function reset(){
   selected=null;E('sampleInfo').hidden=true
 }
 function update(){
   const m=marker(),live=recording,hasWalk=!!file&&!live;
   const p=points[points.length-1],valid=live&&fixInfo.lat!=null&&fixInfo.age<=3000;
   const d=live?(valid?fixInfo.distance:null):p?p.metres:null;
   text('rangeLabel',!panel.hidden?'Master position':hasWalk?'Last logged distance':'Distance to master');
   text('rangeValue',!panel.hidden?(pending?'Preview':'Choose point'):m?(!file&&!live?'Ready':distance(d)):hasWalk?'No pin':'Not set');
   text('seeMaster',rover()?'Show both':'Show pin');
   E('seeMaster').hidden=!m||!panel.hidden;
   button.hidden=!panel.hidden;
   button.disabled=live;
   text('setMaster',live?'Locked':stored()?'Edit master':'Set master');
   E('startGPS').disabled=!panel.hidden;
   E('walks').disabled=live||!panel.hidden;
   E('locate').disabled=!panel.hidden;
   if(live&&!panel.hidden)close();
   repaint()
 }
 function stop(){
   if(tracking)Phone.photoGPS(false);
   tracking=false;clearTimeout(expiry);text('masterGPS','Use phone GPS')
 }
 function preview(p,message){
   pending=p;E('saveMaster').disabled=!p;
   input.value=p?latlon(p):'';
   text('masterStatus',message);update()
 }
 function choose(p,msg){
   stop();preview(p,msg||'Check the amber M, then save the master.')
 }
 function open(){
   if(recording)return;
   follow=false;reset();
   const p=stored();
   panel.hidden=false;
   E('masterAnchors').hidden=!PhotoMaps.anchors();
   E('clearMaster').disabled=!p;
   preview(p,p?'Current master'+(p[2]!=null?' · GPS ±'+p[2].toFixed(1)+' m':''):'No position saved yet.');
   panel.scrollIntoView({block:'nearest'})
 }
 function close(){
   stop();panel.hidden=true;pending=null;update()
 }
 function apply(p){
   if(recording||!Phone.setMaster(p?p.slice(0,2).join(',')+','+(p[2]==null?'':p[2]):'')){
     text('masterStatus','Unable to save. Stop the walk and check storage.');return
   }
   selectWalk('');close();mapTick();
   if(p){
     const pos=merc(...p),[x,y]=px(pos);
     if(x<12||y<35||x>w-12||y>hg-12)center=pos;
     repaint()
   }
   E('rangeBar').scrollIntoView({block:'start'})
 }
 function fix(v){
   if(!tracking)return false;
   clearTimeout(expiry);
   if(!v){
     stop();preview(null,'No GPS fix. Allow precise location and try outdoors.');return true
   }
   preview(v,'GPS ±'+v[2].toFixed(1)+' m · Save when the reading settles.');
   const pos=merc(...v),[x,y]=px(pos);
   if(x<12||y<35||x>w-12||y>hg-12)center=pos;
   expiry=setTimeout(()=>preview(null,'Waiting for a fresh GPS fix…'),4000);
   return true
 }
 function draw(){
   const p=marker();
   if(p){
     const a=px(merc(...p)),[x,y]=a,b=rover();
     ctx.save();
     if(b&&panel.hidden){
       ctx.strokeStyle='#ffbe72';ctx.lineWidth=2;ctx.setLineDash([6,5]);
       ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(...px(b));ctx.stroke();ctx.setLineDash([])
     }
     if(x>=-16&&x<=w+16&&y>=-16&&y<=hg+36){
       ctx.beginPath();ctx.moveTo(x,y);ctx.lineTo(x-8,y-14);ctx.lineTo(x+8,y-14);ctx.closePath();
       ctx.fillStyle='#ffbe72';ctx.strokeStyle='#101c2a';ctx.lineWidth=2;ctx.stroke();ctx.fill();
       circle(x,y-20,12,'#ffbe72','#101c2a');
       ctx.fillStyle='#101c2a';ctx.font='bold 14px sans-serif';ctx.textAlign='center';ctx.fillText('M',x,y-15)
     }
     ctx.restore()
   }
   if(selected)circle(...px(selected.xy),9,'#0000','#fff')
 }
 function tap(x,y){
   if(!panel.hidden){
     const pos=back(center[0]+(x-w/2)*scale,center[1]-(y-hg/2)*scale);
     if(Math.abs(pos[0])<=85.0511287&&Math.abs(pos[1])<=180)choose(pos);
     return
   }
   let near=20;reset();
   const max=parseInt(E('accuracy').value);
   for(const p of points){
     if(p.acc>max||rateScale&&p.protocol!==(E('direction').selectedIndex===3?'TCP':'UDP'))continue;
     const [u,v]=px(p.xy),d=Math.hypot(u-x,v-y);
     if(d<=near){near=d;selected=p}
   }
   if(selected){
     const r=v=>v?v+' dBm':'—';
     text('sampleInfo','Sample · '+distance(selected.metres)+'  /  Rover '+r(selected.down)+'  /  Master '+r(selected.up)+(selected.protocol?' · '+selected.protocol+' '+selected.speed+' kbps':''));
     E('sampleInfo').hidden=false
   }
   repaint()
 }
 mv.addEventListener('pointerdown',e=>{touch=fingers.size===1?[e.clientX,e.clientY]:null});
 mv.addEventListener('pointermove',e=>{
   if(touch&&Math.hypot(e.clientX-touch[0],e.clientY-touch[1])>6)touch=null
 });
 mv.addEventListener('pointercancel',()=>touch=null);
 mv.addEventListener('pointerup',e=>{
   if(!touch)return;
   touch=null;
   const r=mv.getBoundingClientRect();tap(e.clientX-r.left,e.clientY-r.top)
 });
 input.oninput=()=>{
   stop();pending=PhotoMaps.parse(input.value);
   E('saveMaster').disabled=!pending;
   text('masterStatus',pending?'Check coordinates and save.':'Enter decimal latitude, longitude. West is negative.');update()
 };
 button.onclick=open;E('cancelMaster').onclick=close;
 E('clearMaster').onclick=()=>{if(confirm('Clear the master for future walks? Saved walks stay unchanged.'))apply(null)};
 E('saveMaster').onclick=()=>{if(pending)apply(pending)};
 E('masterCenter').onclick=()=>tap(w/2,hg/2);
 E('masterGPS').onclick=()=>{
   if(tracking){stop();preview(stored(),'GPS cancelled.');return}
   tracking=true;preview(null,'Stand at the master. Waiting for GPS…');text('masterGPS','Cancel GPS');Phone.photoGPS(true)
 };
 for(const [i,key] of ['copyA','copyB'].entries())E(key).onclick=()=>{
   const anchors=PhotoMaps.anchors();
   if(anchors)choose(anchors[i],'Using the saved position of point '+(i?'B':'A')+
     (anchors[i][2]!=null?' · GPS ±'+anchors[i][2].toFixed(1)+' m':'.'));
 };
 E('seeMaster').onclick=()=>{
   const p=marker(),b=rover();if(!p)return;
   follow=false;const a=merc(...p);
   if(!b){center=a;scale=Math.min(scale,1);repaint();return}
   center=[(a[0]+b[0])/2,(a[1]+b[1])/2];
   scale=Math.max(.35,Math.abs(a[0]-b[0])/Math.max(w-135,50),Math.abs(a[1]-b[1])/Math.max(hg-100,50));repaint()
 };
 update();
 return {draw,fix,reset,update,back(){if(panel.hidden)return false;close();return true}}
})();
