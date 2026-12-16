// Loaded only from the authenticated S3 home-LAN server.
window.baseDashboard=true;
window.baseStatus=s=>{
 const el=id=>document.getElementById(id);
 const remote=location.hostname!=='192.168.5.1'&&s.forward?'https://'+location.hostname+':'+s.forward:'https://192.168.4.1';
 document.querySelectorAll('a[href="/access"],a[data-password]').forEach(a=>{
  a.dataset.password='1';a.href=remote+'/access';
  a.textContent=s.forward?'Change on rover ↗':'Change on rover LAN ↗';
 });
 if(el('live')){
  const peer=el('roverPage');
  peer.hidden=!s.tunnel||!s.forward;
  peer.href=remote+'/';
  const note=el('baseNote');
  if(location.hostname==='192.168.5.1'){note.textContent='Local base network. Use the tunnel to reach the rover.';return}
  note.textContent=s.forward?'The rover page uses the IP tunnel. This base page works independently.':
   'Connect directly to the rover to manage passwords, or start the tunnel with a dashboard forward.';
  if(s.usbLan)note.textContent+=' USB Ethernet replaces the rover hotspot.';
 }
};
document.addEventListener('DOMContentLoaded',()=>{
 const el=id=>document.getElementById(id);
 if(!el('live'))return;
 el('channel').parentNode.firstChild.data='Base · CH ';
 el('live').insertAdjacentHTML('beforeend','<article><div class="row"><h2>Base dashboard</h2><a id="roverPage" hidden>Open rover ↗</a></div><p id="baseNote"></p><a class="action" href="/rtk#diagram">View live link →</a></article>');
 el('walk').querySelector('h2').textContent='Range walk · base log';
 el('walkinfo').before(Object.assign(document.createElement('p'),{textContent:'These samples stay on the base. The rover and Android keep separate logs.'}));
 const o=el('target').options;
 o[0].textContent='Both boards · rover first';o[1].textContent='Base only';o[2].textContent='Rover over ESP-NOW';
 el('target').closest('article').querySelector('p').textContent='Pause routing and finish walks first. Keep both boards powered and nearby. The base checks the rover’s new firmware before restarting itself.';
 el('file').closest('div').querySelector('p').textContent='Select a private .rpu from this pair or prepare one above.';
 el('file').closest('div').querySelector('.eyebrow').textContent=location.hostname==='192.168.5.1'?'02 / Base network':'02 / Home Wi-Fi';
 el('version').textContent='Reading base…';
});
