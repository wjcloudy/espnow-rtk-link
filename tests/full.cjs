// Test the N16R8 pages against fixture endpoints. Never contacts the LAN.
const fs=require('fs'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const read=f=>fs.readFileSync(f,'utf8');
const unpack=require('./pages.cjs');
const rev=+read('src/air_update.h').match(/RELEASE_ID=(\d+)/)[1],tag='v'+Math.floor(rev/100)+'.'+rev%100+'.0';
const dir=process.env.TEMPLATES;
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined});
 try{
 let meta={version:rev,target:'s3-n16r8',magic:'R16W'},raw,identity,pair,pkg;
 if(dir){
  const {createPair,assemble}=await import('../flash/core.js');
  meta=JSON.parse(read(dir+'/s3-n16r8.json'));
  raw=fs.readFileSync(dir+'/s3-n16r8.template.bin');
  pair=await createPair(meta.target,'02:00:00:00:51:01','02:00:00:00:51:02');
  const {factory,update}=await assemble(pair,meta,raw);
  pkg=Buffer.from(update);
  const start=65536+meta.offset;
  identity=require('crypto').createHash('sha256').update(factory.slice(start,start+32+Object.values(meta.fields).reduce((a,b)=>a+b,0))).digest();
 }
 for(const base of [true,false]){
  const s={fw:6,rev,roverRev:rev,baseRev:rev,age:100,enc:1,boot:1,ch:6,interval:1000,cap:44,ok:12,miss:1,ms:9000,heap:89000,up:-70,down:-65,us:900,history:[],mode:0,power:1,note:'',factoryAccess:1,routeFlags:28,forward:8443,isBase:+base,board:'s3-n16r8',tunnel:0,ota:0,pct:0};
  const p=await b.newPage({viewport:{width:390,height:840}}),errors=[];p.setDefaultTimeout(5000);
  let ready=false,uploaded=false,cancelled=false;const capState={};const actions=[];
  p.on('pageerror',e=>{errors.push(e);console.error(e.message)});
  p.on('dialog',d=>d.accept());
  await p.route('**/*',route=>{
   const req=route.request(),u=new URL(req.url()),path=u.pathname;
   if(!['test.invalid','test.invalid:8443','192.168.4.1','192.168.5.1'].includes(u.host)){
    assert.equal(req.method(),'GET');assert(!req.headers().authorization&&!req.headers().referer);
    const headers={'Access-Control-Allow-Origin':'*'};
    if(u.host==='api.github.com')return route.fulfill({headers,json:{tag_name:ready?tag:'v1.0.0'}});
    assert.equal(u.host,'wjcloudy.github.io');
    if(path.endsWith('.json'))return route.fulfill({headers,json:meta});
    if(path.endsWith('.bin')&&raw)return route.fulfill({headers,body:raw});
    throw Error('Unexpected remote request');
   }
   if(path==='/'||path==='/rtk'){
    const view=base?(path==='/'?'baseHomePageFull':'baseRtkPage'):(path==='/'?'homePage':'rtkPage');
    return route.fulfill({contentType:'text/html',body:unpack(view)});
   }
   if(path==='/http-mode'){
    assert.equal(req.method(),'POST');assert.equal(req.headers()['x-rangepair'],'1');
    assert.equal(u.protocol,'https:');
    s.httpSaved=s.httpActive=Number(req.postData());
    return route.fulfill({body:'Queued'});
   }
   if(path==='/cmd'){
    actions.push(req.postData());
    if(req.postData().startsWith('3 '))s.logging=1;
    if(req.postData().startsWith('4 ')){s.logging=0;s.tunnel=1;s.routeFlags=29}
    if(!req.postData().startsWith('13 '))return route.fulfill({body:'Queued'});
    const v=+req.postData().split(' ')[1];
    s.tunnel=v&1;s.routeFlags=28+(v===4?3:v===2?0:1);
    return route.fulfill({body:'Queued'});
   }
   if(path==='/fleet'&&base){
    if(req.method()==='POST'){actions.push(req.postData());return route.fulfill({body:'Queued'})}
    return route.fulfill({json:{wired:1,wifi:0,savedWifi:0,...capState,group:1,joining:0,seconds:0,packets:0,notice:'Ready',caster:0,listening:0,clients:0,sent:0,drops:0,uart:0,input:0,
      peers:[0,1,2,3].map(i=>({mac:'02000000000'+(i+1),up:true,port:8443+i,rssi:-70,route:true,ack:10,lost:0,tx:22,rx:33}))}});
   }
   if(path==='/state')return route.fulfill({json:s});
   if(path==='/rtk/state')return route.fulfill({json:{...s,uartFrames:0,paired:1,wan:1,wRows:[],mode:'1m',baud:0,roverBaud:9600,sync:1,io:1,baseRSSI:-70,roverRSSI:-65}});
   if(path==='/identity')return route.fulfill({body:identity});
   if(path==='/update'){
    assert.equal(req.headers()['x-target'],'3');
    assert(req.postDataBuffer().equals(pkg));uploaded=true;s.ota=2;
    return route.fulfill({body:'Verified'});
   }
   if(path==='/cancel'){cancelled=true;return route.fulfill({body:'Requested'})}
   return route.fulfill({status:404});
  });
  await p.goto('https://test.invalid/#update');
  await p.waitForFunction(()=>window.showOta&&document.getElementById('version').textContent.includes(' · '));
  assert((await p.title()).startsWith(base?'Base':'Rover'));
  assert((await p.textContent('#target')).includes(base?'rover first':'base first'));
  await p.click('#boardButton');
  assert.equal(await p.getAttribute('#otherBoard','aria-disabled'),base?'true':'false');
  await p.click('#boardButton');
  await p.evaluate(()=>location.hash='tunnel');
  await p.waitForSelector('#routeChoice');
  assert(!await p.isVisible('#airSwitch'));
  await p.selectOption('#routeChoice','1');await p.click('#saveRoute');
  await p.waitForFunction(()=>document.getElementById('routeResult').textContent.includes('saved'));
  await p.click('#boardButton');
  assert.equal(await p.getAttribute('#otherBoard','href'),base?'https://test.invalid:8443/#tunnel':'https://test.invalid/#tunnel');
  await p.click('#boardButton');
  s.viaPeer=1;
  await p.waitForSelector('#localRoute');
  assert(await p.isDisabled('#pauseRoute'));
  assert(await p.isDisabled('#routeChoice'));
  s.viaPeer=0;await p.waitForSelector('#localRoute',{state:'hidden'});
  await p.click('#pauseRoute');
  await p.waitForFunction(()=>document.getElementById('pauseRoute').textContent==='Resume now');
  await p.click('#pauseRoute');await p.waitForFunction(()=>document.getElementById('routeResult').textContent.includes('resumed'));
  await p.selectOption('#routeChoice','0');await p.click('#saveRoute');
  await p.waitForFunction(()=>document.getElementById('routeResult').textContent.includes('saved'));
  assert.deepEqual(actions,[3,4,5,2].map(v=>'13 '+v+' 0 0 0'));
  await p.evaluate(()=>location.hash='live');
  await p.waitForSelector('#publicAccess');
  s.tunnel=1;s.routeFlags=29;s.viaPeer=1;
  await p.evaluate(()=>location.hash='walk');
  await p.waitForFunction(()=>document.querySelector('#walkWhy').textContent.includes('local board'));
  assert(await p.isHidden('#publicAccess'));
  assert(await p.isDisabled('#record'));
  s.viaPeer=0;
  await p.waitForFunction(()=>document.querySelector('#walkWhy').textContent.includes('pauses'));
  await p.click('#record');
  await p.waitForFunction(()=>document.querySelector('#record').textContent==='Finish walk');
  assert.deepEqual(actions.slice(-2),['13 4 0 0 0','3 0 0 0 0']);
  await p.click('#record');
  await p.waitForFunction(()=>document.querySelector('#record').textContent==='Start walk');
  s.tunnel=0;s.routeFlags=28;
  await p.waitForFunction(()=>!last.tunnel);
  await p.evaluate(()=>location.hash='update');
  await p.click('#checkRelease');
  await p.waitForFunction(()=>document.getElementById('releaseNote').textContent.includes('differ'));
  ready=true;await p.click('#checkRelease');await p.waitForSelector('#backup');
  if(dir){
   const upload=async data=>p.setInputFiles('#backup',{name:'profile.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(data))});
   await upload({...pair,SSID:'Unrelated'});
   await p.waitForFunction(()=>document.getElementById('releaseNote').textContent.includes('failed'));
   assert(await p.isDisabled('#install'));
   await upload(pair);
   await p.waitForFunction(()=>!document.getElementById('install').disabled);
   assert(!uploaded);await p.click('#install');
   await p.click('#cancelRelay');await p.waitForTimeout(160);assert(uploaded&&cancelled);s.ota=0;
  }
  if(base){
   await p.evaluate(()=>location.hash='fleet');
   await p.waitForSelector('#roster a');
   assert.equal(await p.locator('#roster a').count(),4);
   assert.equal(await p.locator('#roster a').nth(1).getAttribute('href'),'https://test.invalid:8444/');
   await p.click('[data-view=medium]');
   assert(await p.isDisabled('#saveMax'));
   for(const value of ['11','54']){
    await p.selectOption('#wifiMax',value);await p.click('#saveMax');await p.waitForTimeout(100);
    assert(actions.includes('wifimax '+value));
   }
   await p.selectOption('#linkMode','wifi');await p.click('#saveLink');await p.waitForTimeout(180);
   assert(actions.includes('mode wifi'));
   await p.click('[data-view=fleet]');
   await p.click('#membersPanel details:has(#groupMode) summary');
   await p.selectOption('#groupMode','0');await p.click('#saveGroup');await p.waitForTimeout(180);
   assert(actions.includes('group 0'));
   await p.click('[data-view=medium]');
   await p.click('#fleetPanel details:has(#compare) summary');
   await p.click('#compare');await p.waitForTimeout(180);
   assert(actions.includes('wifi 60'));
   await p.click('[data-view=caster]');
   await p.fill('#castPass','test-only-random-input');await p.click('#castSave');await p.waitForTimeout(180);
   assert(actions.includes('caster RTCM mower test-only-random-input'));
   assert.equal(await p.inputValue('#castPass'),'');
   await p.click('[data-view=fleet]');
   await p.click('#fleetPanel details:has(#slot) summary');await p.selectOption('#slot','3');await p.click('#register');await p.waitForTimeout(180);
   assert(actions.includes('peer 3 020000000003 8445'));
   await p.click('[data-view=medium]');
   Object.assign(capState,{wifi:1,savedWifi:1,wifiMax:11,checkingRate:1});
   await p.waitForFunction(()=>document.querySelector('#maxInfo').textContent.includes('Verifying'));
   assert(await p.isDisabled('#wifiMax')&&await p.isDisabled('#saveLink'));
   Object.assign(capState,{checkingRate:0,wifiMax:54});
   await p.waitForFunction(()=>document.querySelector('#maxInfo').textContent.includes('54 Mbps'));
   assert.equal(await p.inputValue('#wifiMax'),'54');
   await p.selectOption('#wifiMax','0');await p.click('#saveMax');
   await p.waitForTimeout(120);assert(actions.includes('wifimax 0'));
  }
  for(const width of [390,1280]){
   await p.setViewportSize({width,height:845});
   assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
  }
  await p.goto('https://test.invalid/rtk#diagram');await p.waitForSelector('#rDiagram');
  assert((await p.title()).startsWith(base?'Base':'Rover'));
  const here=base?'192.168.5.1':'192.168.4.1',there=base?'192.168.4.1':'192.168.5.1';
  s.tunnel=1;
  await p.goto('https://'+here+'/rtk#diagram');
  await p.waitForFunction(()=>document.getElementById('otherBoard')?.hasAttribute('href'));
  assert.equal(await p.getAttribute('#otherBoard','href'),'https://'+there+'/rtk#diagram');
  s.tunnel=0;
  await p.waitForFunction(()=>!document.getElementById('otherBoard').hasAttribute('href'));
  assert.match(await p.textContent('#otherBoard'),/Unavailable/);
  s.httpSaved=s.httpActive=0;
  await p.goto('https://test.invalid/#hotspot');
  await p.waitForSelector('#httpToggle');
  assert.match(await p.textContent('#httpToggle'),/Enable HTTP/);
  await p.click('#httpToggle');
  await p.waitForFunction(()=>document.getElementById('httpLabel').textContent==='On');
  assert.equal(await p.getAttribute('#httpLink','href'),'http://test.invalid/#hotspot');
  await p.goto('http://test.invalid/#hotspot');
  await p.waitForSelector('#plainNotice');
  assert(await p.isHidden('#httpToggle'));
  await p.evaluate(()=>location.hash='update');
  assert(await p.isHidden('#file'));
  await p.goto('http://test.invalid/rtk#wifi');
  await p.waitForSelector('#plainNotice');
  assert(await p.isHidden('#rKey'));
  assert.deepEqual(errors,[]);await p.close();
 }
 console.log('Full dashboard roles, release checks and responsive layouts passed'+(dir?' with private package parity, incorrect identity rejection and cancel':''));
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
