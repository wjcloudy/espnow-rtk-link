// Run with Playwright from the repository root. All radio requests are intercepted.
const fs=require('node:fs'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const read=f=>fs.readFileSync(f,'utf8');
const home=read('src/dashboard.h').split('R"RP(')[1].split(')RP";')[0];
const phone=process.env.RANGEPAIR_TEST_ASSETS;
const state={fw:6,rev:612,boot:111,baseBoot:222,baseRev:612,rateRequest:10,confirmedSeq:91,ota:0,enc:1,interval:1000,power:1,cap:44,mode:4,lamp:5,ch:6,age:200,up:-61,down:-62,seq:91,history:Array.from({length:45},(_,i)=>[-64+Math.round(Math.sin(i/4)*6),-68+Math.round(Math.cos(i/5)*4),5000,0]),us:5000,ok:90,miss:1,clients:1,ms:68000,heap:176000,count:0,note:'Radio link confirmed'};
const rtk={logging:0,uartFrames:10,sync:1,age:80,tunnel:0,paired:1,enc:1,mode:'lr250',ch:6,baseRSSI:-65,roverRSSI:-62,baud:0,roverBaud:115200,io:1,wan:1,wRows:[],gps0:[123,0,1,16,17,2,0,''],gps1:[124,0,1,16,17,2,0,'']};
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined});
 try{
 for(const app of phone?[false,true]:[false]){
 const page=await browser.newPage({viewport:{width:390,height:844}});
 const errors=[];page.on('pageerror',e=>{console.error(e.message);errors.push(e.message)});
 page.setDefaultTimeout(4000);
 let accept=false;
 page.on('dialog',d=>accept?d.accept():d.dismiss());
 if(app)await page.addInitScript(s=>{
   window.Phone={state:()=>JSON.stringify(s.state),command:x=>window.posts.push(x),rtkState:()=>JSON.stringify(s.rtk),transport:()=>'{}',status:()=>'{"files":[]}',wirelessStatus:()=>'{}',rows:()=>''};
 },{state,rtk});
 await page.route('**/*',route=>{
  const path=new URL(route.request().url()).pathname;
  if(app&&/^\/[a-z]+\.(html|js|css)$/.test(path))return route.fulfill({path:phone+path});
  if(!app&&['/','/rtk'].includes(path)){
   const html=path==='/'?home:read('web/rtk.html');
   return route.fulfill({contentType:'text/html',body:html.replace('/*THEME*/',read('web/style.css')).replace('</head>','<style>'+read('web/layout.css')+'</style></head>').replace('</body>','<script>'+read('web/setup.js')+'\n'+read('web/shell.js')+'</script></body>')});
  }
  if(path==='/state'||path==='/rtk/state')return route.fulfill({json:path==='/state'?state:rtk});
  return route.fulfill({status:404});
 });
 const open=id=>page.evaluate(k=>{if(window.Pages)Pages.go(k);else location.hash=k},id);
 const capture=async name=>{await page.waitForTimeout(270);if(process.env.RANGEPAIR_SHOTS)await page.screenshot({path:process.env.RANGEPAIR_SHOTS+'/'+name+'.png'})};
 await page.goto('https://example.invalid/'+(app?'index.html':''));
 await page.waitForTimeout(280);
 if(app)await capture('phone-live');
 await page.evaluate(()=>{window.posts=[];window.bad=false;request=async(path,opt)=>{
   if(path==='/cmd'){posts.push(opt.body);return 'OK'}
   if(path==='/rtk/state')return '{}';
   if(window.bad)throw Error('unreachable');
   return JSON.stringify(last);
 }});
 await open('setup');
 await page.waitForSelector('.guide');
 const click=s=>page.locator(s).click(), next=()=>click('#nextStep');
 assert(await page.isDisabled('#nextStep'));
 await click('.goals button[value="0"]');
 await capture(app?'phone-wizard':'web-wizard');
 await next();
 await page.evaluate(()=>{last.age=30000});
 await page.waitForFunction(()=>document.querySelector('#nextStep').disabled);
 await page.evaluate(()=>{last.age=50;last.busy=1});
 await page.waitForTimeout(660);assert(await page.isDisabled('#nextStep'));
 await page.evaluate(()=>{last.busy=0});
 await next();
 await page.selectOption('#pickRate',{index:1});
 await page.check('#keepRate');await next();
 assert.deepEqual(await page.evaluate(()=>posts),[]);
 accept=true;await next();
 assert.deepEqual(await page.evaluate(()=>posts),['1 1 1 1000 1']);
 assert(await page.isDisabled('#nextStep'));
 // Same mode on a stale state or before the base has acknowledged is insufficient.
 await page.evaluate(()=>update({...last,mode:1,age:10000}));
 await page.waitForTimeout(620);
 assert(!/confirmed/.test(await page.textContent('#rateNote')));
 await page.evaluate(()=>update({...last,age:100,confirmedSeq:92}));
 await page.waitForTimeout(620);
 assert(await page.isDisabled('#nextStep'));
 await page.evaluate(()=>update({...last,rateRequest:11,rateSaved:1}));
 await page.waitForFunction(()=>document.querySelector('#rateNote').textContent.includes('saved on the base'));
 await page.evaluate(()=>update({...last,mode:4}));
 await page.waitForFunction(()=>document.querySelector('#rateNote').textContent.includes('changed'));
 assert(!/confirmed/.test(await page.textContent('#rateNote')));
 await next();await next();
 await page.waitForSelector(app?'#gps':'#walk');
 for(const width of [320,390,768,1024,1440]){
  await page.setViewportSize({width,height:820});
  for(const key of (app?'menu live setup connect radio channel light security rtk pins wifi tunnel firmware walk speed':'live walk speed setup radio light tunnel hotspot update diagnose').split(' ')){
   await open(key);await page.waitForTimeout(32);
   const over=await page.evaluate(()=>document.documentElement.scrollWidth-innerWidth);
   assert(over<2,[app,width,key,over].join(' '));
   if(key==='menu'&&width===390)await capture('phone-menu');
  }
 }
 await open('speed');
 await page.evaluate(()=>update({...last,correcting:1}));
 assert(await page.isDisabled('#run'));
 assert.match(await page.textContent('#speednote'),/RTCM/);
 await page.evaluate(()=>{update({...last,busy:1,correcting:0});$('run').click()});
 assert.equal(await page.evaluate(()=>posts.at(-1)),'8 0 0 0 0');
 await page.evaluate(()=>{update({...last,busy:0,logging:1});window.bad=true});
 await page.waitForFunction(()=>!online);
 for(const id of ['record','mark','apply','run','blink','saveoff','saveon','off'])assert(await page.isDisabled('#'+id),id);
 await page.evaluate(()=>{window.bad=false;update({...last,logging:0})});
 assert(await page.isEnabled('#record'));
 if(app){
  await open('firmware');
  await page.evaluate(()=>update({...last,rev:609}));
  await page.waitForFunction(()=>document.querySelector('#otaNote').textContent.includes('transition'));
  assert(await page.isDisabled('#otaStart'));
  assert(await page.isEnabled('#updateFile'));
  await page.evaluate(()=>update({...last,rev:612,baseRev:0}));
  await page.waitForFunction(()=>document.querySelector('#otaNote').textContent.includes('unknown'));
  await page.evaluate(()=>update({...last,baseRev:612}));
  await page.waitForFunction(()=>!document.querySelector('#otaStart').disabled);
 }
 if(!app){
  await open('update');
  await page.route('**/update',route=>route.fulfill({body:'ok'}));
  const data=Buffer.alloc(1132);data.writeUInt32LE(612,4);data.writeUInt32LE(1024,8);
  await page.setInputFiles('#file',{name:'mock.rpu',mimeType:'application/octet-stream',buffer:data});
  await click('#install');
  await page.waitForFunction(()=>document.querySelector('#report').textContent.includes('Waiting for the selected'));
  await page.evaluate(()=>{window.bad=true;const now=Date.now();Date.now=()=>now+121000});
  await page.waitForFunction(()=>document.querySelector('#report').textContent.includes('unconfirmed'));
  assert(await page.isDisabled('#file'));
  await page.evaluate(()=>update({...last,bootPending:1}));
  assert(await page.isDisabled('#file'));
  await page.evaluate(()=>update({...last,bootPending:0}));
  assert(await page.isEnabled('#file'));
  await page.goto('https://example.invalid/rtk#wifi');
  await page.waitForSelector('#rWifiBox');
  for(const width of [320,390,768,1024,1440]){
   await page.setViewportSize({width,height:840});
   for(const key of ['wifi','rtk','receiver','pins']){
    await open(key);await page.waitForTimeout(50);
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),width+' '+key);
   }
  }
 }
 if(!app){
  await open('rtk');
  Object.assign(rtk,{baud:115200,logging:1});
  await page.waitForFunction(()=>document.getElementById('rStatus').textContent==='Receiving RTCM');
  assert(await page.isDisabled('#rToggle'));
  assert.match(await page.textContent('#rTunnelNote'),/walk/);
  await page.route('**/rtk/state',()=>{});
  await page.waitForFunction(()=>/stale|timed out/i.test(document.getElementById('rStatus').textContent),null,{timeout:5500});
  assert(await page.isDisabled('#rSave'));
  await page.unroute('**/rtk/state');
  rtk.logging=0;
  await page.waitForFunction(()=>!document.getElementById('rToggle').disabled,null,{timeout:5800});
 }
 assert.deepEqual(errors,[]);
 await page.close();console.log((app?'Android':'Web')+' wizard, link checks, save confirmation and layouts passed');
 }
 // Run the installer state machine with USB and cryptography stubbed.
 const installer=await browser.newPage();
 installer.setDefaultTimeout(3500);
 await installer.route('**/*',route=>route.fulfill({contentType:'text/html',body:read('flash/index.html')}));
 const appCode=read('flash/app.js').replace(/^import .*$/gm,'');
 await installer.route('**/app.js',route=>route.fulfill({contentType:'application/javascript',body:[
   'const createPair=async target=>({target,dashAuth:"Basic ",dashPin:"00"});',
   'window.fetch=async name=>({ok:true,json:async()=>({target:name.split(".")[0],version:612})});',
   appCode,
   'window.identify=()=>{boards=["one","two"];draw()};'
 ].join('\n')}));
 await installer.goto('https://installer.invalid/');
 await installer.waitForFunction(()=>!document.getElementById('advance').disabled);
 await installer.evaluate(()=>{document.getElementById('saved').checked=true});
 await installer.setInputFiles('#restore',{name:'invalid.json',mimeType:'application/json',buffer:Buffer.from('{')});
 await installer.waitForFunction(()=>document.getElementById('status').textContent.includes('Invalid backup'));
 assert(!await installer.isChecked('#saved'));
 await installer.evaluate(()=>{identify();document.getElementById('saved').checked=true;document.getElementById('create').click()});
 await installer.waitForFunction(()=>!document.getElementById('backup').disabled);
 for(const id of ['flash0','flash1'])assert(await installer.isDisabled('#'+id));
 await installer.close();
 console.log('Installer clears backup confirmation after a failed restore and new pair creation');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
