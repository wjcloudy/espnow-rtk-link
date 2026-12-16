const fs=require('fs'),{chromium}=require('playwright'), assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME_PATH});
 try{
 const page=await b.newPage({viewport:{width:1120,height:820}});
 const state={rev:624,link:1,ch:6,m:0,p:2,ms:1000,on:1,init:1,port:8443,enc:1,pct:0,ota:0,waiting:0};
 let cmd='',dest='';
 page.on('pageerror',e=>{throw e});page.on('dialog',d=>d.accept());
 await page.route('**/*',route=>{
  const path=new URL(route.request().url()).pathname;
  if(path==='/')return route.fulfill({contentType:'text/html',body:fs.readFileSync('web/base.html','utf8')});
  if(path==='/base'){
   if(route.request().method()==='POST'){cmd=route.request().postData();if(cmd.startsWith('2'))state.on=0;return route.fulfill({body:'Queued'})}
   return route.fulfill({json:state})
  }
  if(path==='/update'){dest=route.request().headers()['x-target'];return route.fulfill({body:'Verified'})}
  return route.fulfill({status:404});
 });
 await page.goto('https://example.invalid/');await page.waitForSelector('#rover');page.setDefaultTimeout(5000);
 for(const width of [320,390,768,1120]){
  await page.setViewportSize({width,height:820});assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));

 }
 await page.selectOption('#mode',{index:4});await page.click('#apply');await page.waitForTimeout(210);assert.equal(cmd,'1 4 2 1000 0');
 assert(await page.isDisabled('#install'));await page.click('#toggle');await page.waitForFunction(()=>document.querySelector('#toggle').textContent==='Start tunnel');
 const buffer=Buffer.alloc(1132);buffer.writeUInt32LE(624,4);buffer.writeUInt32LE(1024,8);
 await page.setInputFiles('#file',{name:'test.rpu',mimeType:'application/octet-stream',buffer});
 for(const d of ['1','2','3']){
  await page.selectOption('#target',d);await page.click('#install');await page.waitForTimeout(200);assert.equal(dest,d)
 }
 console.log('Base responsive layouts, tunnel, radio and 3 upload targets passed')
 } finally{await b.close()}
})()
