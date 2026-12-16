'use strict';
window.PhotoMaps=(()=>{
 const src=E('source'),panel=E('alignPanel'),canvas=E('alignCanvas'),g=canvas.getContext('2d');
 const field=E('anchorCoords'),label=E('imageName'),names=['A','B'];
 src.options[0].value='overview';src.options[1].value='tiles';
 let library={},active=null,editing='',draft,photo,idx=0,ref=false;
 let camera,original,baseView,tracking=false,latest=null,expiry=0;
 const touches=new Map();
 const tell=(id,s)=>E(id).textContent=s;
 const clamp=(n,a,b)=>Math.max(a,Math.min(n,b));
 const xy=(x,y)=>[x,y];
 function parse(s){
   const v=s.trim().split(/\s*,\s*|\s+/);
   if(v.length!==2||!v.every(k=>/^[+-]?(?:\d+\.?\d*|\.\d+)$/.test(k)))return null;
   const [lat,lon]=v.map(Number);
   return Math.abs(lat)<=85.0511287&&Math.abs(lon)<=180?[lat,lon]:null
 }
 // Image pixels and canvas axes both point down. Negate northing before
 // solving the 2D similarity transform so a rotated image stays unmirrored.
 function solve(d){
   const [p,q]=d.points,u=parse(p.coords),v=parse(q.coords);
   if(!p.pin||!q.pin||!u||!v)return null;
   const [x,y]=p.pin,dx=q.pin[0]-x,dy=q.pin[1]-y,n=dx*dx+dy*dy;
   const [X,Y]=merc(...u),[U,V]=merc(...v),east=U-X,south=Y-V;
   const distance=Math.hypot(east,south)*Math.cos((u[0]+v[0])*rad/2);
   if(n<1||distance<.1||Math.abs(u[1]-v[1])>180)return null;
   const a=(dx*east+dy*south)/n,b=(dx*south-dy*east)/n;
   const world=(i,j)=>[X+a*(i-x)-b*(j-y),Y-b*(i-x)-a*(j-y)];
   return {a,b,world,distance,spacing:Math.sqrt(n)}
 }
 function refresh(id){
   library=JSON.parse(Phone.photoList());
   while(src.options.length>3)src.remove(3);
   let i=0;
   for(const [key,d] of Object.entries(library)){
     i++;
     src.add(new Option((d.saved?'':'Draft · ')+(d.name||'Image '+i),key))
   }
   src.value=library[id]||id==='tiles'&&pack?id:'overview';
   changed()
 }
 function changed(){
   const key=src.value,d=library[key];
   E('editPhoto').disabled=!d;E('fitPhoto').hidden=!d||!d.saved;
   active=null;
   if(d&&!d.saved){open(key);repaint();return}
   if(key==='google'){
     E('satOptions').open=true;
     if(!center[0]&&!center[1])home();
   }else Phone.photoSelect(key);
   if(d){
     const img=new Image();
     active={img,t:solve(d),ready:false};
     img.onload=()=>{if(active&&active.img===img){active.ready=true;if(!follow)fitPhoto();repaint()}};
     img.onerror=()=>alert('Image unavailable. Try a smaller still image.');
     img.src='photo/'+key
   }else if(key==='tiles'&&pack&&!follow){
     const bounds=pack.bounds.split(',').map(Number);
     if(bounds.length===4&&bounds.every(Number.isFinite))fitBounds(...bounds)
   }else if(key==='overview'&&!follow)home();
   repaint()
 }
 function fitPhoto(){
   if(!active||!active.img.naturalWidth||!active.t)return;
   const {img,t}=active,W=img.naturalWidth,H=img.naturalHeight;
   center=t.world(W/2,H/2);
   scale=Math.max(.083,1.04*Math.max((Math.abs(t.a)*W+Math.abs(t.b)*H)/w,(Math.abs(t.b)*W+Math.abs(t.a)*H)/hg));
   follow=false;repaint()
 }
 function draw(){
   if(!active||!active.ready||!active.t||!active.img.naturalWidth)return;
   const {img,t}=active,[left,top]=px(t.world(0,0));
   ctx.save();ctx.transform(t.a/scale,t.b/scale,-t.b/scale,t.a/scale,left,top);
   ctx.drawImage(img,0,0);ctx.restore()
 }
 function open(id){
   if(window.Station)Station.back();
   library=JSON.parse(Phone.photoList());
   editing=id;draft=library[id];
   if(!draft)return;
   if(!draft.points)draft.points=names.map(()=>({coords:'',pin:null}));
   label.value=draft.name||'Site '+Object.keys(library).length;
   panel.hidden=false;panel.scrollTop=0;document.body.classList.add('aligning');
   ref=false;tell('reference','Tap overview');camera=null;original=null;baseView=null;touches.clear();
   photo=new Image();
   photo.onload=()=>{if(editing===id)fit()};
   photo.onerror=()=>tell('alignStatus','Image cannot be displayed. Delete it and choose a smaller image.');
   photo.src='photo/'+id;
   select(draft.points[0].pin&&parse(draft.points[0].coords)&&!draft.points[1].pin?1:0);
   tell('closeAlign',draft.saved?'Cancel':'Keep draft');
   tell('saveAlign','Save alignment')
 }
 function close(saveDraft=true){
   stop();
   if(saveDraft&&!draft.saved){
     draft.name=label.value.trim();
     if(!Phone.photoSave(editing,JSON.stringify(draft))){alert('Unable to keep draft. Check storage.');return}
   }
   const was=editing;
   panel.hidden=true;editing='';photo=null;camera=null;touches.clear();
   document.body.classList.remove('aligning');
   if(!draft.saved&&saveDraft)refresh(Phone.photoSelected()===was?'overview':Phone.photoSelected())
 }
 function select(n){
   stop();idx=n;tell('takeFix','Set point '+names[idx]);tell('useFix','Use GPS for '+names[idx]);field.value=draft.points[idx].coords;
   tell('coordLabel','Point '+names[idx]+' · latitude, longitude');
   if(ref)toggleRef();
   update()
 }
 function update(){
   const p=draft.points[idx];
   for(let i=0;i<2;i++){
     const pt=draft.points[i],b=E('anchor'+names[i]);
     b.classList.toggle('primary',i===idx);
     b.textContent='Point '+names[i]+(pt.pin&&parse(pt.coords)?'  ✓':'')
   }
   tell('alignHint',ref?'Tap the same landmark on the local overview. Zoom for a closer view.':'Tap landmark '+names[idx]+' on your image. Pinch to zoom or drag to pan.');
   tell('pinInfo',ref?'Local overview':p.pin?'Pin '+names[idx]+' · '+p.pin.map(Math.round).join(', ')+' px':'Pin '+names[idx]+' not placed');
   const t=solve(draft);
   let msg='';
   if(t)msg=t.distance.toFixed(1)+' m between points'+(t.distance<30||t.spacing<50?' · Wider spacing improves accuracy.':'');
   else if(!p.pin)msg='Mark the landmark on the image.';
   else if(!parse(p.coords))msg='Set latitude and longitude in decimal degrees.';
   else if(draft.points.every(pt=>pt.pin&&parse(pt.coords)))msg='Choose two distinct landmarks and coordinates.';
   else msg='Select point '+names[1-idx]+' to finish.';
   tell('alignStatus',msg);
   E('saveAlign').disabled=!t||!photo||!photo.naturalWidth||!label.value.trim();
   render()
 }
 function save(){
   if(!solve(draft))return;
   const id=editing;
   const data=JSON.stringify({name:label.value.trim(),points:draft.points,saved:true});
   if(!Phone.photoSave(id,data))return alert('Unable to save. Check storage.');
   close(false);follow=false;refresh(id);if(window.Pages)Pages.go("gps")
 }
 function remove(){
   if(!confirm('Delete this local image and its alignment? The original and walk logs will remain.'))return;
   if(!Phone.photoRemove(editing))return alert('Unable to remove image.');
   close(false);refresh(Phone.photoSelected())
 }
 function fit(){
   const im=ref?image:photo;
   if(!im||!im.naturalWidth||panel.hidden)return;
   const x=im.naturalWidth/2,y=im.naturalHeight/2;
   const min=.96*Math.min(canvas.clientWidth/(2*x),canvas.clientHeight/(2*y));
   camera={x,y,k:min,min};update()
 }
 function toggleRef(){
   if(!ref&&!image.naturalWidth)return alert('Overview is loading.');
   stop();touches.clear();
   if(ref)baseView=camera;else original=camera;
   ref=!ref;camera=ref?baseView:original;
   tell('reference',ref?'Back to image':'Tap overview');
   if(!camera)fit();else update()
 }
 function render(){
   if(panel.hidden)return;
   const W=canvas.clientWidth,H=canvas.clientHeight,f=Math.min(devicePixelRatio||1,3);
   canvas.width=Math.round(W*f);canvas.height=Math.round(H*f);
   if(!camera)return;
   g.setTransform(f,0,0,f,0,0);
   const {x,y,k}=camera,im=ref?image:photo;
   const l=W/2-x*k,t=H/2-y*k;
   g.drawImage(im,l,t,im.naturalWidth*k,im.naturalHeight*k);
   draft.points.forEach((p,i)=>{
     let pos=p.pin;
     if(ref){
       const c=parse(p.coords);
       const [west,south,east,north]=overview;
       pos=c?[(c[1]-west)/(east-west)*im.naturalWidth,(north-c[0])/(north-south)*im.naturalHeight]:null
     }
     if(!pos)return;
     const a=l+pos[0]*k,b=t+pos[1]*k;
     const col=i?'#ffbd68':'#62e5bf';
     g.beginPath();g.arc(a,b,7,0,Math.PI*2);g.strokeStyle='#07101a';g.lineWidth=5;g.stroke();
     g.lineWidth=2.5;g.strokeStyle=col;g.stroke();g.fillStyle=col;g.fillRect(a-1,b-1,2,2);
     g.beginPath();g.arc(a,b-22,10,0,Math.PI*2);g.fill();
     g.fillStyle='#07101a';g.font='bold 13px sans-serif';g.textAlign='center';g.fillText(names[i],a,b-17)
   });
   g.beginPath();
   for(const s of [-1,1]){g.moveTo(W/2+4*s,H/2);g.lineTo(W/2+15*s,H/2);g.moveTo(W/2,H/2+4*s);g.lineTo(W/2,H/2+15*s)}
   g.strokeStyle='#000';g.lineWidth=3;g.stroke();g.strokeStyle='#fff';g.lineWidth=1.5;g.stroke()
 }
 function pin(a=0,b=0){
   if(!camera)return;
   const im=ref?image:photo,x=camera.x+a/camera.k,y=camera.y+b/camera.k;
   if(x<0||y<0||x>im.naturalWidth||y>im.naturalHeight)return;
   if(ref){
     const [west,south,east,north]=overview;
     setCoords(north-y/im.naturalHeight*(north-south),west+x/im.naturalWidth*(east-west));toggleRef()
   }else{draft.points[idx].pin=[x,y];update()}
 }
 function resize(k,a=0,b=0){
   if(!camera)return;
   const prev=camera.k;
   camera.k=clamp(prev*k,camera.min,Math.max(32,camera.min*12));
   camera.x+=a*(1/prev-1/camera.k);camera.y+=b*(1/prev-1/camera.k);render()
 }
 let tapping=false,startAt;
 function pointer(e){const r=canvas.getBoundingClientRect();return xy(e.clientX-r.left-r.width/2,e.clientY-r.top-r.height/2)}
 canvas.onpointerdown=e=>{
   if(!camera)return;
   canvas.setPointerCapture(e.pointerId);startAt=pointer(e);
   tapping=!touches.size;touches.set(e.pointerId,startAt)
 };
 canvas.onpointermove=e=>{
   const p=touches.get(e.pointerId);if(!p||!camera)return;
   const q=pointer(e),dist=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1]);
   if(tapping&&dist(startAt,q)<5)return;
   tapping=false;
   if(touches.size===1){camera.x-=(q[0]-p[0])/camera.k;camera.y-=(q[1]-p[1])/camera.k;render()}
   else{
     const o=[...touches.values()].find(r=>r!==p);
     resize(Math.max(1,dist(q,o))/Math.max(1,dist(p,o)),...o)
   }
   touches.set(e.pointerId,q)
 };
 canvas.onpointerup=e=>{if(touches.delete(e.pointerId)&&tapping)pin(...pointer(e));tapping=false};
 canvas.onpointercancel=e=>{touches.delete(e.pointerId);tapping=false};
 function setCoords(lat,lon,accuracy=null){
   draft.points[idx].accuracy=accuracy;
   field.value=lat.toFixed(7)+', '+lon.toFixed(7);
   draft.points[idx].coords=field.value;update()
 }
 function stop(){
   if(tracking)Phone.photoGPS(false);
   tracking=false;latest=null;clearTimeout(expiry);
   E('gpsReadout').hidden=true;E('takeFix').disabled=true;tell('useFix','Use GPS for '+names[idx])
 }
 function fix(v){
   if(window.Station&&Station.fix(v))return;
   if(!tracking)return;
   if(!v){stop();tell('alignStatus','No GPS fix. Allow precise location and try outdoors.');return}
   latest={v,at:Date.now()};E('takeFix').disabled=false;
   tell('fixQuality','GPS ±'+v[2].toFixed(1)+' m · '+names[idx]);
   clearTimeout(expiry);
   expiry=setTimeout(()=>{E('takeFix').disabled=true;tell('fixQuality','Waiting for a fresh fix…')},4000)
 }
 E('takeFix').onclick=()=>{
   if(!latest||Date.now()-latest.at>4000)return;
   setCoords(...latest.v);stop()
 };
 E('useFix').onclick=()=>{
   if(tracking)return stop();
   if(!draft.points[idx].pin){tell('alignStatus','Tap landmark '+names[idx]+' on the image first.');return}
   if(ref)toggleRef();
   tracking=true;E('gpsReadout').hidden=false;
   tell('useFix','Cancel GPS');tell('fixQuality','Waiting for GPS…');Phone.photoGPS(true)
 };
 E('reference').onclick=toggleRef;E('centrePin').onclick=()=>pin();
 E('alignIn').onclick=()=>resize(2);E('alignOut').onclick=()=>resize(.5);E('alignFit').onclick=fit;
 E('anchorA').onclick=()=>select(0);E('anchorB').onclick=()=>select(1);
 field.oninput=()=>{draft.points[idx].accuracy=null;draft.points[idx].coords=field.value;update()};
 label.oninput=update;
 E('saveAlign').onclick=save;E('removePhoto').onclick=remove;E('closeAlign').onclick=()=>close();
 E('editPhoto').onclick=()=>open(src.value);E('fitPhoto').onclick=fitPhoto;
 E('addPhoto').onclick=()=>Phone.pickPhoto();
 src.onchange=()=>{follow=false;changed()};
 window.addEventListener('resize',render);
 if(typeof Phone.photoList==='function')refresh(Phone.photoSelected()||(pack?'tiles':'overview'));
 return {open,draw,changed,fix,parse,anchors(){
   const d=library[src.value];return d&&d.saved?d.points.map(p=>[...parse(p.coords),p.accuracy]):null
 },back(){if(panel.hidden)return false;if(ref)toggleRef();else close();return true}}
})();
