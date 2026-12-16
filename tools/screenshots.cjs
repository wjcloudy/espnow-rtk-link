// Run with Playwright and Chromium. All responses are synthetic.
const fs=require('node:fs');
const {chromium}=require('playwright');
const read=name=>fs.readFileSync(name,'utf8');
const state={fw:6,ota:0,tunnel:0,enc:1,lamp:2,ch:6,boot:12,seq:860,ms:70100,age:322,ok:858,miss:2,down:-72,up:-76,us:9988,interval:1000,mode:4,power:3,cap:72,clients:1,saved:1,busy:0,pending:0,heap:176036,testmode:4,test:100,bytes:230,sent:148,rx:147,elapsed:2004000,logging:0,count:12,mark:1,note:"Radio link confirmed",history:[]};
const rtk={air:[1,1000,0,0,791,800,5800],wan:1,wState:3,wName:Buffer.from('Demo LAN').toString('hex'),wAuto:1,wSaved:1,wIP:'192.0.2.15',wResult:0,wShare:1,wRSSI:-52,wRows:[],wTotal:0,wScan:17,wPending:0,baud:1000000,roverBaud:115200,baseRSSI:-81,roverRSSI:-83,baseAP:1,baseUsb:0,roverAP:1,baseClients:1,roverClients:2,baseIP:1,roverIP:1,sim:0,limit:0,io:1,input:33,output:33,inBps:1300,outBps:1300,age:234,uartFrames:33,tcp:1,netFrames:21,netDrop:0,paired:1,sync:1,pending:0,expired:0,enc:1,tunnel:1,mode:"6m",ch:6,type:1077,sats:11,hostBytes:0,gpsBytes:0,queue:2,radioSlots:24,bad:0,drop:0,retries:0,acks:33,rtt:12,testIn:0,testOut:0,errors:0,ipTx:223,ipRx:219,ipDrop:0};
const level=[-55,-56,-56,-55,-59,-60,-59,-62,-65,-67,-66,-70,-68,-73,-71,-72,-75,-79,-77,-82,-85,-84,-86,-90,-88,-92,-94,-93,-90,-85,-87,-82,-79,-78,-77,-80,-75,-77,-73,-72,-70,-71,-74,-70,-72];
state.history=level.map((v,i)=>[v,v-4+Math.round(2*Math.sin(i*4)),i===26?0:9988,0]);
const pages={'/':read('src/dashboard.h').split('R"RP(')[1].split(')RP";')[0],'/rtk':read('web/rtk.html').replace('/*THEME*/',read('web/style.css'))};
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined});
 try{
  const page=await browser.newPage({viewport:{width:980,height:695},deviceScaleFactor:1,colorScheme:'dark'});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.route('**/*',route=>{
   const path=new URL(route.request().url()).pathname;
   if(pages[path])return route.fulfill({contentType:'text/html',body:pages[path].replace('</head>','<style>'+read('web/layout.css')+read('web/controls.css')+'</style></head>').replace('</body>','<script>'+read('web/setup.js')+'\n'+read('web/status.js')+'\n'+read('web/shell.js')+'</script></body>')});
   if(path==='/rtk/state'){
    rtk.air[1]+=1000;rtk.air[2]+=6400;rtk.air[3]+=2100;
   }
   if(path==='/state'||path==='/rtk/state')return route.fulfill({json:path==='/state'?state:rtk});
   return route.fulfill({status:404});
  });
  fs.mkdirSync('docs/screens',{recursive:true});
  for(const [url,file,width,height,ready] of [['/','signal',1320,790,'#down'],['/rtk','link',1320,814,'#rDiagram'],['/rtk','link-mobile',390,844,'#rDiagram']]){
   await page.setViewportSize({width,height});
   await page.goto('https://example.invalid'+url);
   await page.locator(ready).waitFor({state:'visible',timeout:5000});
   await page.waitForTimeout(1040);
   if(errors.length)throw Error(errors.join(', '));
   await page.screenshot({path:'docs/screens/'+file+'.png',animations:'disabled'});
  }
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
