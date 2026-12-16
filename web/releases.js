// Runs in the dashboard origin. Remote responses are data, never scripts.
// Only public, fixed URLs are requested. Never send backup bytes off device.
function releasePanel({el,version,select,busy,lock}){
 const repo='wjcloudy/espnow-rtk-link',site='https://wjcloudy.github.io/espnow-rtk-link/';
 const profile='s3-n16r8',cache='range-check-'+profile;
 const panel=document.createElement('article');
 panel.innerHTML='<div class="row"><h2>GitHub releases</h2><button id="checkRelease">Check now</button></div>'+
 '<p id="releaseNote" role="status">Your browser needs internet for this check. Offline updates still work below.</p>'+
 '<label><input type="checkbox" id="dailyCheck" style="width:auto;min-height:auto"> Check daily while this dashboard is open</label>'+
 '<div id="publicBuild" hidden><p>Choose the original private JSON backup. Your browser prepares this pair’s firmware locally. Nothing is installed until you confirm.</p>'+
 '<label>Pair backup<input id="backup" type="file" accept=".json"></label></div>';
 el('updatePanel').prepend(panel);
 el('progress').insertAdjacentHTML('afterend','<button id="cancelRelay" hidden>Stop transfer</button>');
 const say=t=>el('releaseNote').textContent=t;
 let meta=null,checking=false;
 const read=async(url,limit)=>{
  const r=await fetch(url,{credentials:'omit',referrerPolicy:'no-referrer',cache:'no-store',redirect:'error',signal:AbortSignal.timeout(45000)});
  if(!r.ok||Number(r.headers.get('Content-Length'))>limit)throw Error('Download unavailable.');
  const a=new Uint8Array(await r.arrayBuffer());
  if(a.length>limit)throw Error('Unexpected file size.');
  return a;
 };
 const json=async url=>JSON.parse(new TextDecoder().decode(await read(url,196608)));
 const digest=async a=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',a)),v=>v.toString(16).padStart(2,'0')).join('');
 async function check(){
  if(checking||busy())return;
  if(!last||last.board!==profile)return say('Waiting for the S3 dashboard. Try again when connected.');
  checking=el('checkRelease').disabled=true;el('publicBuild').hidden=true;meta=null;
  say('Checking the latest stable release…');
  try{
   localStorage.setItem(cache,Date.now());
   const release=await json('https://api.github.com/repos/'+repo+'/releases/latest');
   const m=await json(site+profile+'.json');
   if(release.prerelease||release.draft||!Number.isSafeInteger(m.version)||m.target!==profile||m.magic!=='R16W'||release.tag_name!==version(m.version)+'.0')
    return say('GitHub release and hosted template differ. Wait for publishing to finish.');
   if(m.version<last.rev)return say('Installed firmware is newer than the public release.');
   meta=m;
   say((m.version===last.rev?'Up to date · ':'Available · ')+version(m.version)+' · S3 N16R8. '+(m.version===last.rev?'You can reinstall or update the other board.':''));
   el('publicBuild').hidden=false;
  }catch{say('Could not check GitHub. Check internet access or use a private package.')}
  finally{checking=el('checkRelease').disabled=false}
 }
 el('backup').onchange=async e=>{
  const f=e.target.files[0];e.target.value='';
  if(!f||!meta||busy()||checking)return;
  checking=el('checkRelease').disabled=true;lock(true);await select(null);
  try{
   say('Downloading and checking the S3 template…');
   const m=meta,raw=await read(site+profile+'.template.bin',0x650000),app=raw.subarray(65536);
   if(f.size>32768||await digest(raw)!==m.sha256||!Number.isSafeInteger(m.offset)||m.offset<32||
     new TextDecoder().decode(app.slice(m.offset,m.offset+27))!=='RangePairProvisioningAreaV1'||
     app[0]!==233||app[12]!==9||app[13]!==0||app[23]!==1||
     await digest(app.subarray(0,-32))!==Array.from(app.slice(-32),x=>x.toString(16).padStart(2,'0')).join(''))
      throw Error();
   const pair=JSON.parse(await f.text());
   if(pair.target!==profile)throw Error();
   const expected=await fetch('/identity',{cache:'no-store',redirect:'error'});
   if(!expected.ok)throw Error();
   const proof=new Uint8Array(await expected.arrayBuffer());
   const update=await packageImage(pair,m,app,async area=>{
     const actual=new Uint8Array(await crypto.subtle.digest('SHA-256',area));
     if(proof.length!==32||proof.some((v,i)=>v!==actual[i]))throw Error();
   });
   await select(new Blob([update]));
   say('Private update ready. Choose the boards and review below.');
  }catch{say('Preparation failed. Check internet access and the original pair backup, or use a private .rpu.')}
  finally{checking=el('checkRelease').disabled=false;lock(false)}
 };
 el('checkRelease').onclick=check;
 const auto=el('dailyCheck');
 auto.checked=localStorage.getItem(cache+'-auto')==='1';
 const daily=()=>{if(auto.checked&&!document.hidden&&last&&Date.now()-Number(localStorage.getItem(cache))>=86400000)check()};
 auto.onchange=()=>{localStorage.setItem(cache+'-auto',Number(auto.checked));if(auto.checked)check()};
 setTimeout(daily,3000);setInterval(daily,60000);
 el('cancelRelay').onclick=async()=>{
  if(!confirm('Stop sending firmware? The current images will remain in use unless the peer has already committed.'))return;
  try{const r=await fetch('/cancel',{method:'POST',headers:{'X-RangePair':'1'},redirect:'error'});if(!r.ok)throw Error()}
  catch{say('Cannot confirm cancellation. Check both versions before retrying.')}
 };
}
