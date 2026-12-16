// One strip for the browser and Android. Never imply a verified internet
// connection just because the station has associated with an access point.
function installStatus(anchor,go){
 const strip=document.createElement('nav');
 strip.id='linkHealth';strip.setAttribute('aria-label','Pair status');
 anchor.after(strip);
 const items=['live','radio','rtk','tunnel','wifi','pins'].map(key=>{
  const a=document.createElement('a');
  a.href=(['rtk','wifi','pins'].includes(key)?'/rtk':'/')+'#'+key;
  if(go)a.onclick=e=>{e.preventDefault();go(key)};
  strip.append(a);return a;
 });
 let timer;
 window.showStrip=s=>{
  clearTimeout(timer);
  const link=s&&(s.paired??(s.age<=Math.max(1300,s.interval*2.5)));
  const up=(link||s?.isBase)&&s.wState===3&&s.wan!==0;
  const usb=s&&(s.usbLan??(s.roverUsb===2));
  const data=s&&[
   ['Radio',link?'CH '+s.ch:'Lost',link?1:-1],
   ['Encryption',s.enc?'On':'Off',s.enc?1:-1],
   ['RTCM',s.baud==null?(s.correcting?'On':'Off'):!s.baud?'Off':s.age>=0&&s.age<=3000?'Live':'Waiting',s.baud?Number(s.age>=0&&s.age<=3000):s.correcting],
   ['Tunnel',s.tunnel?(link?'On':'Lost'):s.routeFlags&2?'Paused':s.routeFlags&1?'Waiting':'Off',s.tunnel?(link?1:-1):0],
   ['Base Wi-Fi',up?(s.tunnel&&s.wShare?'Sharing':'On'):!link||s.wState<0||s.wan===0?'—':s.wState===2?'Joining':'Off',up?1:0],
   ['Rover',usb?'Ethernet':(s.ap??s.roverAP)?'Hotspot':'Local',usb||s.ap||s.roverAP?1:0]
  ];
  items.forEach((a,i)=>{
   const [name,value,state]=data?data[i]:[['Radio','Encryption','RTCM','Tunnel','Base Wi-Fi','Rover'][i],'—',0];
   const label=name+' · '+value;
   if(a.textContent!==label)a.textContent=label;
   a.dataset.state=state>0?'ok':state<0?'warn':'off';
  });
  if(s)timer=setTimeout(()=>window.showStrip(null),4800);
 };
 window.showStrip(null);
}
