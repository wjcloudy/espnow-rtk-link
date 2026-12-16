'use strict';
const E=id=>document.getElementById(id), mv=E('mapView'),ctx=mv.getContext('2d');
const R=6378137,rad=Math.PI/180,base=2*Math.PI*R;
const merc=(lat,lon)=>[R*lon*rad,R*Math.asinh(Math.tan(lat*rad))];
const back=(x,y)=>[Math.atan(Math.sinh(y/R))/rad,x/R/rad];
// Replaced only in private staging by tools/clients.py. No default site.
const overview=null;
const image=new Image();
if(overview)image.src='overview.png';
E('source').options[0].textContent=overview?'Overview':'GPS plot';
E('reference').hidden=!overview;
let w=0,hg=0,factor=1,center=[0,0],scale=1,follow=false;
let fixInfo={},pack=null,file='',offset=0,points=[],lastList='',recording=false,cache=new Map(),version=Date.now();
let loggedMaster=null;
let scheduled=false,pendingBounds=null;
function repaint(){if(!scheduled){scheduled=true;requestAnimationFrame(()=>{scheduled=false;draw()})}}
image.onload=repaint;
const px=p=>[w/2+(p[0]-center[0])/scale,hg/2-(p[1]-center[1])/scale];
const ground=()=>scale*Math.cos(back(...center)[0]*rad);
function fitBounds(west,south,east,north){
 if(!w||!hg){pendingBounds=[west,south,east,north];return}
 if(west>=east||south>=north||south<=-86||north>=86||west< -180||east>180)return;
 const a=merc(south,west),b=merc(north,east);
 center=[(a[0]+b[0])/2,(a[1]+b[1])/2];scale=Math.max(.35,1.07*Math.max((b[0]-a[0])/w,(b[1]-a[1])/hg));
 follow=false;repaint()
}
function home(){
 if(overview&&E('source').value!=='google')return fitBounds(...overview);
 if(fixInfo.lat!=null&&fixInfo.age<=3000){center=merc(fixInfo.lat,fixInfo.lon);scale=.9}
 else if(points.length){center=points[points.length-1].xy;scale=1}
 else if(fixInfo.master){const m=fixInfo.master.split(',').map(Number);center=merc(m[0],m[1]);scale=1}
 else text('mapmessage','Import a local map or start a GPS walk.');
 follow=false;repaint()
}
function packChanged(){
 const info=JSON.parse(Phone.status()).pack;
 if(!info)return;
 pack=JSON.parse(info);cache.clear();version=Date.now();E('source').selectedIndex=1;
 if(window.PhotoMaps)PhotoMaps.changed();
 let bbox=pack.bounds.split(',').map(Number);if(bbox.length===4&&bbox.every(Number.isFinite))fitBounds(...bbox);
 repaint()
}
function tiles(){
 if(!pack||E("source").selectedIndex!==1)return;
 let z=Math.max(pack.min,Math.min(pack.max,Math.round(Math.log2(base/(256*scale/factor)))));
 let d=base/2**z,side=d/scale;
 if(side<45){text('mapmessage','Zoom in to see your satellite tiles.');return}
 let startX=Math.floor((center[0]+base/2-w/2*scale)/d),startY=Math.floor((base/2-center[1]-hg/2*scale)/d);
 let visible=0;const maxCache=Math.max(100,(Math.ceil(w/side)+1)*(Math.ceil(hg/side)+1));
 for(let x=startX;x<=startX+Math.ceil(w/side);x++)for(let y=startY;y<=startY+Math.ceil(hg/side);y++){
   let name='t/'+z+'/'+x+'/'+y;
   let tile=cache.get(name);
   if(tile){cache.delete(name);cache.set(name,tile)}else{tile=new Image();tile.onload=repaint;tile.onerror=repaint;tile.src=name+'?v='+version;cache.set(name,tile)}
   if(tile.complete&&tile.naturalWidth){
     const p=px([x*d-base/2,base/2-y*d]);ctx.drawImage(tile,p[0],p[1],side+.6,side+.6);visible++
   }
 }
 while(cache.size>maxCache)cache.delete(cache.keys().next().value);
 if(!visible)text('mapmessage','No local detail at this zoom or location. Try a different zoom or location.')
}
const stops=[[252,96,115],[255,187,83],[204,232,85],[40,235,167]];
let rateScale=false;
function rgb(v){
 let u=Math.max(0,Math.min(2.999,rateScale?v*3/500:(v+95)*3/50)),i=Math.floor(u);
 return stops[i].map((a,j)=>Math.round(a+(stops[i+1][j]-a)*(u-i)))
}
// Weighted mean RSSI on a bounded grid. Never infer across unsampled regions.
function heat(arr,r){
 const step=5,W=Math.ceil(w/step),H=Math.ceil(hg/step),img=document.createElement('canvas');
 img.width=W;img.height=H;
 const g=img.getContext('2d'),data=g.createImageData(W,H),sum=new Float64Array(W*H),wt=new Float64Array(W*H);
 const cells=new Map();
 for(let [x,y,v] of arr){
  if(!v)continue;
  const k=Math.floor(x/step)+':'+Math.floor(y/step);
  const b=cells.get(k)||[x,y,0,0];b[2]+=v;b[3]++;cells.set(k,b);
 }
 for(let [x,y,total,n] of cells.values()){
  const v=total/n;
  for(let j=Math.max(0,Math.floor((y-r)/step));j<=Math.min(H-1,Math.ceil((y+r)/step));j++)
   for(let i=Math.max(0,Math.floor((x-r)/step));i<=Math.min(W-1,Math.ceil((x+r)/step));i++){
    const d=((i+.5)*step-x)**2+((j+.5)*step-y)**2;
    if(d>r*r)continue;
    const k=j*W+i,a=1/(4+d);wt[k]+=a;sum[k]+=v*a
   }
 }
 for(let k=0;k<sum.length;k++)if(wt[k]){data.data.set(rgb(sum[k]/wt[k]),4*k);data.data[4*k+3]=163}
 g.putImageData(data,0,0);ctx.drawImage(img,0,0,W*step,H*step)
}
function circle(x,y,r,fill,border){
 ctx.beginPath();ctx.arc(x,y,r,0,Math.PI*2);ctx.fillStyle=fill;ctx.fill();ctx.lineWidth=1.2;ctx.strokeStyle=border;ctx.stroke()
}
function draw(){
 const n=mv.clientWidth,m=mv.clientHeight;
 if(!n||!m)return;
 if(n!==w||m!==hg){w=n;hg=m;factor=Math.min(devicePixelRatio||1,3);mv.width=w*factor;mv.height=hg*factor}
 if(pendingBounds){const bounds=pendingBounds;pendingBounds=null;fitBounds(...bounds)}
 ctx.setTransform(factor,0,0,factor,0,0);ctx.clearRect(0,0,w,hg);
 text('mapmessage','');
 if(E('source').value!=='google'&&overview&&image.naturalWidth){
   const [west,south,east,north]=overview;
   const a=px(merc(north,west)),b=px(merc(south,east));
   ctx.drawImage(image,a[0],a[1],b[0]-a[0],b[1]-a[1]);
 }
 tiles();
 window.GoogleLayer?.draw();
 if(window.PhotoMaps)PhotoMaps.draw();
 if(!overview&&!E('source').selectedIndex&&!points.length&&fixInfo.lat==null)text('mapmessage','Import a local map or start a GPS walk.');
 const s=ground(),radius=parseInt(E('radius').value)/s,acc=parseInt(E('accuracy').value),dir=E('direction').selectedIndex;
 rateScale=dir>=3;
 text('scaleMin',rateScale?'0':'−95');text('scaleMax',rateScale?'500+ kbps':'−45 dBm');
 E('noLink').hidden=rateScale;
 let plotted=0,all=[];
 for(const p of points){
  if(p.acc>acc||rateScale&&(p.protocol!==(dir===3?'TCP':'UDP')||p.speed==null))continue;
  plotted++;
  const [x,y]=px(p.xy);
  if(x<-radius||x>w+radius||y<-radius||y>hg+radius)continue;
  all.push([x,y,rateScale?Math.max(.01,p.speed):dir===0?p.down:dir===1?p.up:(p.down&&p.up?Math.min(p.down,p.up):0)])
 }
 if(rateScale&&!plotted)text('mapmessage','Start an encrypted tunnel and run an echo test during a GPS walk.');
 const style=E('style').selectedIndex;
 if(style&&all.length)heat(all,radius);
 for(let [x,y,v] of all){
  if(v&&style!==2)circle(x,y,4,'rgb('+rgb(v).join(',')+')','#102233');
  if(!v){ctx.beginPath();ctx.moveTo(x-3,y-3);ctx.lineTo(x+3,y+3);ctx.moveTo(x+3,y-3);ctx.lineTo(x-3,y+3);ctx.strokeStyle='#fff';ctx.lineWidth=2;ctx.stroke()}
 }
 text('mapped',plotted);
 if(window.Station)Station.draw();
 if(fixInfo.lat!=null&&fixInfo.age<=3000){
    const [x,y]=px(merc(fixInfo.lat,fixInfo.lon));
    circle(x,y,fixInfo.acc/s,'#469cff20','#8bc8ff');circle(x,y,5,'#1879f7','white')
 }
 let bar=[1,2,5,10,20,50,100,200,500,1000,2000,5000,10000].filter(n=>n/s<w*.29).pop()||1;
 text('scale',bar+' m');E('scale').style.width=bar/s+'px'
}
function zoom(k,x=w/2,y=hg/2){
 const before=scale;
 scale=Math.max(.083,Math.min(1000,scale*k));
 center[0]+=(x-w/2)*(before-scale);center[1]-=(y-hg/2)*(before-scale);repaint()
}
const fingers=new Map();
mv.onpointerdown=e=>{mv.setPointerCapture(e.pointerId);fingers.set(e.pointerId,[e.clientX,e.clientY])};
mv.onpointerup=mv.onpointercancel=e=>fingers.delete(e.pointerId);
mv.onpointermove=e=>{
 const p=fingers.get(e.pointerId);if(!p)return;
 const q=[e.clientX,e.clientY];follow=false;
 if(fingers.size===1){center[0]-=(q[0]-p[0])*scale;center[1]+=(q[1]-p[1])*scale;repaint()}
 else{
  const b=[...fingers.values()].find(f=>f!==p),bounds=mv.getBoundingClientRect();
  const d=a=>Math.max(4,Math.hypot(a[0]-b[0],a[1]-b[1]));
  zoom(d(p)/d(q),(q[0]+b[0])/2-bounds.left,(q[1]+b[1])/2-bounds.top)
 }
 fingers.set(e.pointerId,q)
};
E('plus').onclick=()=>zoom(.5);E('minus').onclick=()=>zoom(2);
E('locate').onclick=()=>{follow=true;scale=Math.min(scale,.99);if(fixInfo.lat==null)alert('Start a GPS walk outdoors to centre on a live fix.');else center=merc(fixInfo.lat,fixInfo.lon);repaint()};
E('full').onclick=()=>{text('full',E('gps').classList.toggle('only')?'Close':'Expand');repaint()};
E('home').onclick=home;
E('fit').onclick=()=>{
 const valid=points.filter(p=>p.acc<=parseInt(E('accuracy').value));if(!valid.length)return alert('No points within your accuracy limit.');
 const xs=valid.map(p=>p.xy[0]),ys=valid.map(p=>p.xy[1]);
 if(loggedMaster){const m=merc(...loggedMaster);xs.push(m[0]);ys.push(m[1])}
 const bounds=a=>a.reduce((v,f)=>[Math.min(v[0],f),Math.max(v[1],f)],[Infinity,-Infinity]);
 const [l,r]=bounds(xs),[b,t]=bounds(ys);fitBounds(...back(l-22,b-22).reverse(),...back(r+22,t+22).reverse())
};
for(const k of ['style','direction','radius','accuracy','source'])E(k).onchange=repaint;
E('import').onclick=()=>Phone.load();
E('exportGPS').onclick=()=>{if(file)Phone.export(file)};
E('startGPS').onclick=()=>{
 if(!recording){if(!online)return alert('Connect to the rover by USB or hotspot before starting.');follow=true;scale=.9}
 Phone.gps(!recording)
};
function selectWalk(name){
 file=name;offset=0;points=[];loggedMaster=null;E('walks').value=name;
 if(window.Station)Station.reset();repaint()
}
E('walks').onchange=()=>selectWalk(E('walks').value);
function mapTick(){
 const s=JSON.parse(Phone.status());fixInfo=s;
 if(s.error)text('fix',s.error);
 else text('fix',s.record?s.lat==null?'Waiting for GPS…':s.age>3000?'GPS stale':'Recording · ±'+s.acc.toFixed(1)+' m':E('source').value==='google'?'Satellite · GPS stopped':'Offline map · GPS stopped');
 if(s.files&&lastList!==s.files.join()){
  lastList=s.files.join();E('walks').innerHTML='';
  E('walks').add(new Option('New walk',''));
  for(const f of s.files)E('walks').add(new Option(new Date(Number(f.slice(5,-4))).toLocaleString(),f));
  selectWalk((s.record||!s.master)&&s.files[0]||'')
 }
 if(s.record&&s.files&&s.files[0]&&file!==s.files[0])selectWalk(s.files[0]);
 recording=s.record;window.gpsBusy=recording;
 E('walks').disabled=recording;
 text('startGPS',recording?'Stop GPS walk':'Start GPS walk');E('exportGPS').disabled=!file;
 text('mapR',online?E('down').textContent:'—');text('mapM',online?E('up').textContent:'—');
 if(file){
   const firstBatch=!offset;
   const input=Phone.rows(file,offset);offset+=input.length;
   for(const line of input.split('\n')){
     const row=line.split(',');
     if(!loggedMaster&&row.length>=18&&row[14]&&row[15]&&Number.isFinite(+row[14])&&Number.isFinite(+row[15]))loggedMaster=[+row[14],+row[15]];
     if(row.length<14||!row[1]||!row[2]||!Number.isFinite(+row[1])||!Number.isFinite(+row[2])||Math.abs(+row[1])>85.06||Math.abs(+row[2])>180)continue;
     points.push({xy:merc(+row[1],+row[2]),acc:+row[3],down:+row[4],up:+row[5],metres:row[17]?+row[17]:null,protocol:row[19],speed:row[20]?+row[20]:null})
   }
   if(firstBatch&&!follow&&(!E('source').selectedIndex&&!overview||E('source').value==='google')&&points.length)home();
 }
 if(window.Station)Station.update();
 if(follow&&s.lat!=null&&s.age<=3000)center=merc(s.lat,s.lon);
 E('source').options[1].disabled=!s.pack;
 repaint()
}
window.addEventListener('resize',repaint);
draw();mapTick();home();packChanged();setInterval(mapTick,800);
// Online imagery is opt-in. Keep only the visible tiles in memory.
// Android handles the API key and HTTPS outside the local WebView.
window.GoogleLayer=(()=>{
 const source=E('source'),credit=E('satCredit'),notice=E('satNote');
 let epoch=0,seq=0,pending='',timer=0,visible=new Map(),attribution='',error='',enabled=false;
 function clear(){
  clearTimeout(timer);seq++;pending='';visible.clear();error='';attribution='';credit.hidden=true;
 }
 const active=()=>source.value==='google'&&enabled&&!document.hidden&&mv.getClientRects().length;
 function reset(){
  clear();epoch++;
  enabled=!!Phone.satelliteReady?.();
  E('satKey').textContent=enabled?'Manage Google key':'Add Google key';
  notice.textContent=enabled?'Key saved on this phone. Select Google satellite to go online.':'Google satellite needs a Map Tiles API key with billing enabled.';
  E('satRetry').hidden=!enabled||source.value!=='google';
  if(source.value==='google'&&!enabled)notice.textContent='Add a Google key below or choose an offline source.';
  repaint();
 }
 E('satTerms').onclick=()=>Phone.satelliteInfo(0);
 E('satPrivacy').onclick=()=>Phone.satelliteInfo(1);
 E('satKey').onclick=()=>Phone.configureSatellite?.();
 E('satRetry').onclick=reset;
 document.addEventListener('visibilitychange',reset);
 source.addEventListener('change',reset);
 function fail(){
  return Phone.satelliteError?.()||'Satellite unavailable. Check your connection or zoom out.';
 }
 function box(){
  const z=Math.max(0,Math.min(22,Math.round(Math.log2(base/(256*scale/Math.min(2,factor))))));
  const count=2**z,d=base/count;
  const limit=v=>Math.max(0,Math.min(count-1,v));
  const x0=limit(Math.floor((center[0]+base/2-w*scale/2)/d));
  const x1=limit(Math.ceil((center[0]+base/2+w*scale/2)/d)-1);
  const y0=limit(Math.floor((base/2-center[1]-hg*scale/2)/d));
  const y1=limit(Math.ceil((base/2-center[1]+hg*scale/2)/d)-1);
  const [north,west]=back(x0*d-base/2,base/2-y0*d);
  const [south,east]=back((x1+1)*d-base/2,base/2-(y1+1)*d);
  return {z,d,x0,x1,y0,y1,north,south,east:Math.min(180,east),west:Math.max(-180,west)};
 }
 async function load(b,id){
  if(seq!==id)return;
  if(!active()){clear();return}
  const {z,d,x0,x1,y0,y1,north,south,east,west}=b;
  try{
   const resp=await fetch('gm/view/'+[z,north,south,east,west].join('/')+'?v='+epoch,{cache:'no-store'});
   if(!resp.ok)throw Error();
   const v=await resp.json();
   if(seq!==id)return;
   if(!active()){clear();return}
   if(!v.copyright)throw Error();
   const rects=v.maxZoomRects||[],tiles=new Map();
   for(let x=x0;x<=x1;x++)for(let y=y0;y<=y1;y++){
    const [lat,lon]=back((x+.5)*d-base/2,base/2-(y+.5)*d);
    if(rects.length&&!rects.some(r=>r.maxZoom>=z&&lat<=r.north&&lat>=r.south&&lon>=r.west&&lon<=r.east))continue;
    const path='gm/tile/'+[z,x,y].join('/');
    let entry=visible.get(path);
    if(!entry){
     const img=new Image();entry={img,x,y,d};
     img.onload=repaint;img.onerror=()=>{if(visible.has(path)){error=fail();repaint()}};
     img.src=path+'?v='+epoch;
    }
    tiles.set(path,entry);
   }
   visible=tiles;attribution=v.copyright;error=tiles.size?'':'No tiles at this zoom. Try zooming out.';
  }catch(e){if(seq===id){visible.clear();error=fail();attribution=''}}
  repaint();
 }
 function draw(){
  if(source.value!=='google'){if(pending)clear();return}
  if(!enabled){text('mapmessage','Open Layers to add a Google Map Tiles API key.');return}
  if(!active()){clear();return}
  if(center[0]===0&&center[1]===0&&fixInfo.lat==null&&!points.length&&!fixInfo.master){
   text('mapmessage','Start a GPS walk or select a saved walk to load satellite imagery.');return
  }
  const b=box(),key=[b.z,b.x0,b.x1,b.y0,b.y1].join('/');
  if(key!==pending){
   pending=key;clearTimeout(timer);error='';const id=++seq;
   timer=setTimeout(()=>load(b,id),320);
  }
  let count=0;
  for(const {img,x,y,d} of visible.values()){
   if(!img.complete||!img.naturalWidth)continue;
   const p=px([x*d-base/2,base/2-y*d]),size=d/scale;
   ctx.drawImage(img,p[0],p[1],size+.6,size+.6);count++;
  }
  credit.hidden=!count;E('satAttribution').textContent=attribution;
  if(error||!count)text('mapmessage',error||'Loading satellite imagery…');
 }
 reset();return {draw,reset,clear};
})();
