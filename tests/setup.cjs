// Run with Playwright from the repository root. All radio requests are intercepted.
const fs=require('node:fs'),assert=require('node:assert/strict'),{chromium}=require('playwright');
const read=f=>fs.readFileSync(f,'utf8');
const home=read('src/dashboard.h').split('R"RP(')[1].split(')RP";')[0];
const phone=process.env.RANGEPAIR_TEST_ASSETS;
const state={fw:6,rev:611,ota:0,enc:1,interval:1000,power:1,cap:44,mode:4,lamp:5,ch:6,age:200,up:-61,down:-62,seq:91,history:Array.from({length:45},(_,i)=>[-64+Math.round(Math.sin(i/4)*6),-68+Math.round(Math.cos(i/5)*4),5000,0]),us:5000,ok:90,miss:1,clients:1,ms:68000,heap:176000,count:0,note:'Radio link confirmed'};
const rtk={paired:1,enc:1,mode:'lr250',ch:6,baseRSSI:-65,roverRSSI:-62,baud:0,roverBaud:115200,io:1,wan:1,wRows:[],gps0:[123,0,1,16,17,2,0,''],gps1:[124,0,1,16,17,2,0,'']};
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
 await page.evaluate(()=>update({...last,mode:1}));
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
 if(!app){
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
 assert.deepEqual(errors,[]);
 await page.close();console.log((app?'Android':'Web')+' wizard, link checks, save confirmation and layouts passed');
 }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
