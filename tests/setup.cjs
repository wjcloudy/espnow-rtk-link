// Run with Playwright from the repository root. All radio requests are intercepted.
const fs=require('node:fs'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const read=f=>fs.readFileSync(f,'utf8');
const unpack=require('./pages.cjs');
const phone=process.env.RANGEPAIR_TEST_ASSETS;
const state={fw:6,rev:638,boot:111,baseBoot:222,baseRev:638,rateRequest:10,confirmedSeq:91,ota:0,enc:1,interval:1000,power:1,cap:44,mode:4,lamp:5,ch:6,age:200,up:-61,down:-62,seq:91,history:Array.from({length:45},(_,i)=>[-64+Math.round(Math.sin(i/4)*6),-68+Math.round(Math.cos(i/5)*4),5000,0]),us:5000,ok:90,miss:1,clients:1,ms:68000,heap:176000,count:0,note:'Radio link confirmed'};
const rtk={logging:0,uartFrames:10,sync:1,age:80,tunnel:0,paired:1,enc:1,mode:'lr250',ch:6,baseRSSI:-65,roverRSSI:-62,baud:0,roverBaud:115200,io:1,wan:1,wRows:[],gps0:[123,0,1,16,17,2,0,''],gps1:[124,0,1,16,17,2,0,'']};
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined});
 try{
 for(const app of phone?[false,true]:[false]){
 Object.assign(state,{tunnel:0,correcting:0});
 Object.assign(rtk,{tunnel:0,logging:0,baud:0,baseIP:0,roverIP:0,limit:0,inBps:0,wState:0});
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
   return route.fulfill({contentType:'text/html',body:unpack('homePage',1)});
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
 await page.evaluate(()=>{
  const testWifi={failed:1,overflow:0,auth:0,stale:0,invalid:0,errors:0,peak:7};
  update({...last,test:71,elapsed:4000000,bytes:230,testmode:5,sent:2000,rx:1998,testWifi});
 });
 assert.match(await page.locator('#wifiDiag').textContent(),/at least 0.1%.*Failed sends 1.*Missing after queue 1.*7\/256/);
 await page.evaluate(()=>update({...last,test:72,rx:1999}));
 assert.match(await page.locator('#wifiDiag').textContent(),/Under 0.1%/);
 await page.evaluate(()=>update({...last,mode:1,age:10000}));
 await page.waitForTimeout(621);
 assert(!/confirmed/.test(await page.textContent('#rateNote')));
 await page.evaluate(()=>update({...last,age:100,confirmedSeq:92}));
 await page.waitForTimeout(621);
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
  for(const key of (app?'menu live setup connect radio channel indicators security rtk diagram stats receiver pins wifi tunnel firmware walk speed':'live walk speed setup radio tunnel hotspot update diagnose').split(' ')){
   await open(key);await page.waitForTimeout(32);
   const over=await page.evaluate(()=>document.documentElement.scrollWidth-innerWidth);
   assert(over<2,[app,width,key,over].join(' '));
   if(key==='menu'&&width===390)await capture('phone-menu');
  }
 }
 if(app){
  let views=0,images=0;
  await page.route('**/gm/**',route=>{
   const u=new URL(route.request().url());
   assert.equal(u.host,'example.invalid');assert(!u.search.includes('key'));
   if(u.pathname.startsWith('/gm/view/')){
    views++;return route.fulfill({json:{copyright:'Test imagery',maxZoomRects:[{maxZoom:22,north:90,south:-90,east:180,west:-180}]}});
   }
   images++;return route.fulfill({contentType:'image/svg+xml',body:'<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256"><rect width="256" height="256" fill="teal"/></svg>'});
  });
  await open('layers');
  assert(await page.isVisible('#addPhoto'));
  await page.selectOption('#source','google');
  assert.match(await page.textContent('#satNote'),/Add a Google key/);
  await page.evaluate(()=>{Phone.photoSelect=()=>{};Phone.satelliteReady=()=>true;GoogleLayer.reset();center=merc(1,2);});
  await page.waitForTimeout(400);
  assert.equal(views,0);
  await open('gps');
  await page.waitForSelector('#satCredit');
  assert.equal(await page.textContent('#satAttribution'),'Test imagery');
  assert(images>0);
  await open('layers');await page.selectOption('#source','overview');await open('gps');
  await page.waitForSelector('#satCredit',{state:'hidden'});
  assert.equal(views,1);
 }
 assert.equal(await page.locator('#linkHealth a').count(),6);
 if(!app)assert.match(await page.textContent('#crumb'),/Rover dashboard/);
 if(app&&await page.evaluate(()=>!!window.canPauseTask)){
  await open('walk');
  await page.evaluate(()=>update({...last,rev:638,baseRev:638,tunnel:1,routeFlags:29,enc:1,age:40,logging:0,busy:0}));
  assert(await page.isEnabled('#record'));
  assert.match(await page.textContent('#walkWhy'),/resumes when you finish/);
  assert(await page.isHidden('.lockHint'));
 }
 await page.evaluate(()=>update({...last,rev:638,baseRev:638,tunnel:1}));
 assert(await page.isEnabled('#apply'));
 assert(await page.isDisabled('#move'));
 await page.evaluate(()=>update({...last,tunnel:0}));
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
  await open('connect');
  await page.evaluate(()=>{
    window.usbClicks=0;
    Phone.serialConnect=()=>++window.usbClicks;
    Phone.transport=()=>JSON.stringify({usb:false,port:'USB / UART'});
  });
  await page.waitForFunction(()=>document.querySelector('#wireType').textContent.includes('Detected'));
  assert(await page.isVisible('#connectUSB'));
  assert(await page.isVisible('#ports'));
  await page.click('#connectUSB');
  assert.equal(await page.evaluate(()=>usbClicks),1);
  await page.evaluate(()=>{Phone.transport=()=>JSON.stringify({usb:true,port:'USB / OTG',base:true,network:'USB Ethernet'})});
  await page.waitForFunction(()=>document.querySelector('#transport').textContent.includes('Base'));
  assert.equal(await page.textContent('#connectUSB'),'Disconnect serial');
  await page.waitForFunction(()=>document.querySelector('.item[data-go="walk"] span').textContent==='Base walk');
  await page.evaluate(()=>{Phone.transport=()=>'{}'});
  await open('firmware');
  await page.evaluate(()=>update({...last,rev:609}));
  await page.waitForFunction(()=>document.querySelector('#otaNote').textContent.includes('transition'));
  assert(await page.isDisabled('#otaStart'));
  assert(await page.isEnabled('#updateFile'));
  await page.evaluate(()=>update({...last,rev:638,baseRev:0}));
  await page.waitForFunction(()=>document.querySelector('#otaNote').textContent.includes('unknown'));
  await page.evaluate(()=>update({...last,baseRev:638}));
  await page.waitForFunction(()=>!document.querySelector('#otaStart').disabled);
 }
 if(!app){
  await open('update');
  await page.route('**/update',route=>route.fulfill({body:'ok'}));
  const data=Buffer.alloc(1132);data.writeUInt32LE(638,4);data.writeUInt32LE(1024,8);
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
   for(const key of ['wifi','rtk','stats','diagram','receiver','pins']){
    await open(key);await page.waitForTimeout(50);
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),width+' '+key);
   }
  }
 }
 if(!app){
  await open('rtk');
  await page.waitForSelector('#rWiring');
  await click('#rTabs [data-view=settings]');
  Object.assign(rtk,{baud:115200,logging:1});
  await page.waitForFunction(()=>document.getElementById('rStatus').textContent==='Receiving RTCM');
  assert(await page.isDisabled('#rToggle'));
  assert.match(await page.textContent('#rTunnelNote'),/walk/);
  await page.route('**/rtk/state',()=>{});
  // A correction frame can age out while the dashboard is still connected.
  // Only loss of telemetry should disable the settings controls.
  await page.waitForFunction(()=>/^(Telemetry stale|Rover timed out)/.test(document.getElementById('rStatus').textContent),null,{timeout:5500});
  assert(await page.isDisabled('#rSave'));
  await page.unroute('**/rtk/state');
  rtk.logging=0;
  await page.waitForFunction(()=>!document.getElementById('rToggle').disabled,null,{timeout:5800});
 }
 // Set up RTK while leaving an existing tunnel running. Navigation must
 // never issue a stop, radio change, or implicit serial reconfiguration.
 if(!app){
  Object.assign(state,{tunnel:1,correcting:1});
  Object.assign(rtk,{logging:0,tunnel:1,baseIP:1,roverIP:1});
  await page.goto('https://example.invalid/#setup');
 }else{
  await page.evaluate(s=>{
   update({...last,tunnel:1,correcting:1});
   Phone.rtkState=()=>JSON.stringify({...s,tunnel:1,baseIP:1,roverIP:1});
  },rtk);
  await open('setup');
 }
 await page.setViewportSize({width:390,height:844});
 await page.waitForSelector('.goals');
 await page.evaluate(()=>window.posts=[]);
 await click('.goals button[value="4"]');
 await next();await next();
 assert(await page.isDisabled('#pickRate'));
 await next();
 assert.equal(await page.textContent('#nextStep'),'Set up both');
 await next();
 await page.waitForSelector('#rSettings');
 await page.waitForFunction(()=>document.querySelector('#rNetwork').textContent==='Active');
 for(const id of ['rBaud','rRb','rSave'])assert(await page.isVisible('#'+id),id);
 if(app&&await page.evaluate(()=>!!(last.routeFlags&16))){
  assert(await page.isHidden('#rToggle'));
  assert(await page.isVisible('#rChecks'));
  assert.equal(await page.textContent('#rChecks'),'IP routing settings');
 }else{
  assert(await page.isVisible('#rToggle'));
  assert.equal(await page.textContent('#rToggle'),'Stop IP tunnel');
 }
 assert(await page.isEnabled('#rSave'));
 assert(!await page.isVisible('#rDiagram'));
 // Each card must submit the other card's applied value, never a draft.
 await page.evaluate(()=>{
  window.settingsPosts=[];
  window.snapshot={paired:1,enc:1,sync:1,tunnel:1,baseIP:1,roverIP:1,mode:'1m',ch:6,
   baud:115200,roverBaud:9600,io:1,limit:10,age:100,uartFrames:2,wan:1,wState:0,wRows:[]};
  const save=body=>{
   if(body.startsWith('wifi forward ')){
    window.portCommand=body;
    const [slot,...rule]=body.split(' ').slice(2).map(Number);
    snapshot.pf[slot-1]=rule;
    return true;
   }
   settingsPosts.push(body);
   if(body.startsWith('gp ')){
    const [,i,token,level,op,pwm,rgb,pin]=body.split(' ').map(Number);
    const g=snapshot['gps'+i],l=snapshot['light'+i];
    if(g[0]!==token)return false;
    g[0]++;g[1]=token;g[6]=op===65532?9:(op===65534||op===65531)?7:8;
    if(op===65532){g.splice(3,3,pwm,rgb,pin);l.splice(0,5,1,level,level?2:0,l[3],0)}
    if(op===65531){l.splice(0,5,pwm,pin,rgb%16,level&1023,rgb>>4);l.splice(11,2,level>>20,(level>>10)&1023)}
    if(op===65534)l.splice(0,5,pwm,pin,rgb%16,level,rgb>>4);
    return true;
   }
   [snapshot.baud,snapshot.limit,snapshot.roverBaud]=body.split(' ').map(Number);
   return true;
  };
  if(window.Phone){
   Phone.rtkState=()=>JSON.stringify(snapshot);Phone.rtkSet=save;
  }else{
   const original=window.fetch;
   window.fetch=(path,init)=>path==='/rtk/state'?Promise.resolve(Response.json(snapshot)):
    path==='/rtk'?Promise.resolve(new Response(String(save(init.body)))):original(path,init);
  }
 });
 await page.waitForFunction(()=>document.querySelector('#rLimit').value==='10');
 await click('#rSettings details:has(#rLimit) summary');
 await page.fill('#rLimit','60');
 await page.selectOption('#rBaud','230400');
 await click('#rSave');
 await page.waitForFunction(()=>document.querySelector('#rSaved').textContent.includes('Confirmed'));
 assert.equal(await page.inputValue('#rLimit'),'60');
 await page.selectOption('#rBaud','460800');
 await click('#rSaveLimit');
 await page.waitForFunction(()=>document.querySelector('#rLimitNote').textContent.includes('Confirmed'));
 assert.equal(await page.inputValue('#rBaud'),'460800');
 assert.deepEqual(await page.evaluate(()=>settingsPosts),['230400 10 9600','230400 60 9600']);
 await click('#rTabs [data-view="diagram"]');
 await page.waitForSelector('#rDiagram');
 await page.evaluate(()=>Object.assign(snapshot,{baseUsb:2,baseNative:1,roverNative:1,baseHost:1,baseUart:1,roverHost:0,roverUart:0,roverUsb:0,factoryAccess:1}));
 await page.waitForFunction(()=>document.getElementById('rBaseHost').textContent==='USB active');
 assert.match(await page.textContent('#rBaseMode'),/Ethernet/);
 assert.match(await page.textContent('#rRoverHost'),/Idle/);
 assert.match(await page.textContent('#rBaseActivity'),/10 s/);
 if(!app)assert(await page.isHidden('#publicAccess'));
 await click('#rRoverPorts summary');
 await click('#rRoverUsbSettings');
 await page.waitForSelector('#rChangeUsb');
 assert.equal(await page.inputValue('#rSide'),'1');
 await open('diagram');
 await page.evaluate(()=>Object.assign(snapshot,{baseUsb:0,baseHost:0,baseUart:0,factoryAccess:0}));
 assert(!await page.isVisible('#rSave'));
 await click('#rTabs [data-view="stats"]');
 await page.waitForSelector('#rStats');
 await click('#rTabs [data-view="settings"]');
 await click('#rManage');
 await page.waitForSelector('#rWifiBox');
 await page.evaluate(()=>Object.assign(snapshot,{wState:3,wShare:1,wIP:'192.168.10.20',wSaved:1,pfActive:1,pf:[[6,8080,20,80],[0,0,0,0],[0,0,0,0],[0,0,0,0]]}));
 await click('#rPorts summary');
 await page.waitForFunction(()=>document.querySelector('#rMappings').textContent.includes('Active · TCP 192.168.10.20:8080'));
 assert(await page.isDisabled('#rForward'));
 await page.evaluate(()=>Object.assign(snapshot,{tunnel:0,wShare:0,pfActive:0}));
 await page.waitForFunction(()=>!document.querySelector('#rForward').disabled);
 await page.selectOption('#rSlot','2');
 await page.fill('#rHost','192.168.4.20');await page.fill('#rInside','80');await page.fill('#rOutside','8080');
 await click('#rForward');assert.match(await page.textContent('#rPortNote'),/already/);
 await page.selectOption('#rProtocol','17');
 accept=false;await click('#rForward');assert.equal(await page.evaluate(()=>window.portCommand),undefined);
 accept=true;await click('#rForward');
 await page.waitForFunction(()=>document.querySelector('#rPortNote').textContent.includes('Rule saved'));
 assert.equal(await page.evaluate(()=>window.portCommand),'wifi forward 2 17 8080 20 80');
 await page.waitForFunction(()=>!document.querySelector('#rRemoveRule').disabled);
 await click('#rRemoveRule');
 await page.waitForFunction(()=>document.querySelector('#rPortNote').textContent.includes('Rule removed'));
 assert.equal(await page.evaluate(()=>window.portCommand),'wifi forward 2 0 0 0 0');
 await page.evaluate(()=>Object.assign(snapshot,{tunnel:1}));
 await click('#rPorts summary');
 assert(!await page.isVisible('#rSettings'));
 if(app){
  assert.equal(await page.textContent('.pageTitle h1'),'Base Wi-Fi');
  await click('#pageBack');
  await page.waitForSelector('#rSettings');
  assert.deepEqual(await page.evaluate(()=>posts),[]);
 }
 await open('indicators');
 await page.selectOption('#rSide','0');
 await page.waitForSelector('#rLights');
 assert(await page.isHidden('#rLightFields'));
 await page.evaluate(()=>Object.assign(snapshot,{
  gps0:[120,0,2,16,17,2,0,''],gps1:[220,0,1,16,17,2,0,''],
  light0:[1,48,2,50,0,4,18,8,-67,3,0,1,50],light1:[1,0,0,50,0,-1,-1,-1,-83,3,20]
 }));
 await page.waitForSelector('#rLightFields');
 assert.equal(await page.inputValue('#rRgbPin'),'48');
 assert.equal(await page.inputValue('#rRgbMode'),'2');
 await page.selectOption('#rRgbMode','10');
 await page.selectOption('#rOverlay','6');
 assert.match(await page.textContent('#rRgbHelp'),/five satellites/);
 assert.match(await page.textContent('#rAccentHelp'),/Blue sending/);
 assert(await page.isVisible('#rFixKey'));
 await page.selectOption('#rRgbMode','2');
 await page.selectOption('#rOverlay','1');
 assert.equal(await page.locator('#rRgbPin option:is([value="2"],[value="16"],[value="17"])').count(),0);
 assert.match(await page.textContent('#rLightLive'),/RTK fixed.*18 used.*8 in MSM/);
 for(const width of [320,390,768,1024,1440]){
  await page.setViewportSize({width,height:900});
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'LED width '+width);
 }
 await page.setViewportSize({width:app?390:1200,height:960});
 await capture(app?'led-phone':'led-web');
 await page.selectOption('#rRgbPin','38');
 await page.selectOption('#rRgbMode','5');
 await page.selectOption('#rPwmMode','4');
 await page.selectOption('#rOrder','5');
 await page.selectOption('#rOverlay','2');
 await page.fill('#rFlashLevel','101');
 assert(await page.isDisabled('#rLightSave'));
 await page.fill('#rFlashLevel','3.5');
 await page.fill('#rLevel','1.5');
 assert(await page.isDisabled('#rLightTest'));
 await click('#rLightSave');
 await page.waitForFunction(()=>document.querySelector('#rResult').textContent.includes('LED settings saved'));
 await click('#rLightTest');
 await page.waitForFunction(()=>document.querySelector('#rResult').textContent.includes('Testing saved'));
 await page.selectOption('#rSide','1');
 assert.equal(await page.inputValue('#rRgbPin'),'0');
 assert(await page.isDisabled('#rLevel'));
 await page.selectOption('#rPwmMode','6');
 await click('#rLightSave');
 await page.waitForFunction(()=>document.querySelector('#rResult').textContent.includes('LED settings saved'));
 assert.deepEqual(await page.evaluate(()=>settingsPosts.slice(-3)),['gp 0 120 2133007 65531 4 85 38','gp 0 121 0 65533 0 0 0','gp 1 220 50 65534 6 0 0']);
 await open('pins');
 await page.waitForSelector('#rPins');
 assert(await page.isDisabled('#rPreset'));
 await page.evaluate(()=>snapshot.presets=3);
 await page.waitForFunction(()=>!document.querySelector('#rPreset').disabled);
 assert.equal(await page.locator('#rPreset option').count(),2);
 await page.selectOption('#rPreset','0');
 assert(await page.isDisabled('#rSavePins'));
 await page.evaluate(()=>{snapshot.baud=snapshot.roverBaud=0});
 await page.waitForFunction(()=>!document.querySelector('#rSavePins').disabled);
 await page.selectOption('#rSide','0');
 assert.equal(await page.inputValue('#rPreset'),'');
 await page.selectOption('#rPreset','48');
 assert(await page.isDisabled('#rPinLed'));
 assert.equal(await page.inputValue('#rPinRx'),'16');
 assert.equal(await page.inputValue('#rPinTx'),'17');
 assert.equal(await page.inputValue('#rPinLed'),'2');
 await capture(app?'preset-android':'preset-web');
 accept=false;await click('#rSavePins');
 assert.equal(await page.evaluate(()=>settingsPosts.length),5);
 accept=true;await click('#rSavePins');
 await page.waitForFunction(()=>document.querySelector('#rResult').textContent.includes('Board preset saved'));
 assert.equal(await page.evaluate(()=>settingsPosts.at(-1)),'gp 0 122 48 65532 16 17 2');
 await page.evaluate(()=>snapshot.gps1=[223,0,1,13,14,2,0,'']);
 await page.selectOption('#rSide','1');
 await page.waitForFunction(()=>document.querySelector('#rPreset').textContent.includes('WROOM-32U'));
 await page.selectOption('#rPreset','0');
 assert.equal(await page.inputValue('#rPinRx'),'16');
 assert.equal(await page.inputValue('#rPinTx'),'17');
 if(app){
  await page.setViewportSize({width:1024,height:800});
  await page.click('.rail [data-go="live"]');
  await page.click('.themeToggle');
  assert(await page.evaluate(()=>document.documentElement.classList.contains('light')));
  await capture('tablet');
  await page.setViewportSize({width:390,height:845});
  await capture('phone-day');
  await page.click('.themeToggle');
  await page.click('nav [data-go="menu"]');
  await page.click('.screen[data-page="menu"] [data-go="pins"]');
  await page.waitForSelector('#rPins');
  await page.click('#pageBack');
  assert.equal(await page.textContent('.pageTitle h1'),'Menu');
  await open('setup');
  await page.getByText('Dashboard & Wi-Fi passwords',{exact:true}).click();
  await page.waitForSelector('details[open] input[type=password]');
  assert.equal(await page.locator('details[open] input[type=password]').count(),4);
 }
 assert.deepEqual(errors,[]);
 await page.close();console.log((app?'Android':'Web')+' wizard, link checks, save confirmation and layouts passed');
 }
 const login=await browser.newPage({viewport:{width:360,height:780}});
 login.setDefaultTimeout(4000);
 const saves=[];
 await login.route('**/*',route=>{
  const req=route.request();
  if(new URL(req.url()).pathname==='/state')return route.fulfill({json:{factoryAccess:1,tunnel:1}});
  if(new URL(req.url()).pathname==='/layout.css')return route.fulfill({contentType:'text/css',body:read('web/layout.css')});
  assert.equal(new URL(req.url()).pathname,'/access');
  if(req.method()==='GET')return route.fulfill({contentType:'text/html',body:read('web/access.html')});
  assert.equal(req.headers()['x-rangepair'],'1');
  saves.push(req.postData());return route.fulfill({body:'Saved'});
 });
 await login.goto('https://example.invalid/access');
 assert(await login.evaluate(()=>document.body.scrollWidth<=innerWidth));
 await login.fill('#web','demo browser');await login.fill('#web2','demo hotspot');
 await login.click('button');
 assert.match(await login.textContent('output'),/match/);
 await login.fill('#web2','demo browser');
 await login.fill('#wifi','demo browser');await login.fill('#wifi2','demo browser');
 await login.click('button');
 assert.match(await login.textContent('output'),/different/);
 await login.fill('#wifi','demo hotspot');await login.fill('#wifi2','demo hotspot');
 login.once('dialog',d=>d.dismiss());
 await login.click('button');assert.deepEqual(saves,[]);
 login.once('dialog',d=>d.accept());
 await login.click('button');await login.waitForSelector('form',{state:'hidden'});
 assert.deepEqual(saves,['demo browser\ndemo hotspot']);
 assert.equal(await login.inputValue('#web'),'');
 assert.equal(await login.inputValue('#wifi'),'');
 await login.close();
 // Run the installer state machine with USB and cryptography stubbed.
 const installer=await browser.newPage();
 installer.setDefaultTimeout(3500);
 await installer.route('**/*',route=>route.fulfill({contentType:'text/html',body:read('flash/index.html')}));
 const appCode=read('flash/app.js').replace(/^import .*$/gm,'');
 await installer.route('**/app.js',route=>route.fulfill({contentType:'application/javascript',body:[
   'const createPair=async target=>({target,dashAuth:"Basic ",dashPin:"00"});',
   'window.fetch=async name=>({ok:true,json:async()=>({target:name.split(".")[0],version:638})});',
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
