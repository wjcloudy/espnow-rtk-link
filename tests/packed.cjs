// Test the gzip bytes compiled into the firmware with no secondary CSS/JS server.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const unpack=require('./pages.cjs');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined});
 try{
  for(const [role,home,rtk] of [['Base',unpack('baseHomePageFull'),unpack('baseRtkPage')],
      ['Rover',unpack('homePage'),unpack('rtkPage')],['Rover',unpack('homePage',1),unpack('homePage',1)]]){
   const p=await browser.newPage(),errors=[];
   p.setDefaultTimeout(4500);
   p.on('pageerror',e=>{errors.push(e.message);console.error(e.message)});
   let hold;
   await p.route('**/*',route=>{
    const path=new URL(route.request().url()).pathname;
    if(path==='/pause.js')return hold(route);
    if(path==='/'||path==='/rtk'){
     let body=path==='/'?home:rtk;
     if(hold){
      const at=body.lastIndexOf('<script>');
      assert(at>body.indexOf('<body>'));
      body=body.slice(0,at)+'<script src="/pause.js"></script>'+body.slice(at);
     }
     return route.fulfill({contentType:'text/html',body});
    }
    // Menus and theme must work without telemetry.
    return route.fulfill({status:503});
   });
   // Stall parsing immediately before the last inline bundle, with the
   // original controls already in the DOM. Neither theme may show them.
   for(const path of ['/','/rtk']){
    const paused=new Promise(resolve=>{hold=resolve});
    const navigation=p.goto('https://test.invalid'+path);
    const script=await Promise.race([paused,navigation.then(()=>assert.fail('Dashboard skipped the parser pause'))]);
    try{
     assert(await p.locator('body button').count()>0);
     assert.equal(await p.locator('body').evaluate(b=>getComputedStyle(b).visibility),'hidden');
     assert.equal(await p.locator('html').evaluate(h=>getComputedStyle(h).backgroundColor),
      path==='/'?'rgb(7, 7, 8)':'rgb(236, 236, 237)');
    }finally{
     hold=null;
     await script.fulfill({contentType:'text/javascript',body:''});
     await navigation;
    }
    assert(await p.isVisible('body.console[data-page]'));
    await p.evaluate(()=>localStorage.setItem('rpTheme','light'));
   }
   await p.goto('https://test.invalid/');
   await p.waitForSelector('aside a[data-key="rtk"]');
   await p.click('aside a[data-key="rtk"]');
   await p.waitForSelector('body.console #rTabs');
   assert(await p.isVisible('#rWiring'));
   for(const width of [1280,390,320]){

    await p.setViewportSize({width,height:800});
    await p.goto('https://test.invalid/rtk');
    await p.waitForSelector('#rTabs');
    assert.equal(await p.title(),role+' · Link & corrections · RangePair');
    assert.equal(await p.locator('aside a[aria-current]').innerText(),'Link & corrections');
    assert(await p.isHidden('#rtkBack'));
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
    assert.equal(await p.getAttribute('#rTabs button:first-child','aria-pressed'),'true');
    assert(await p.isVisible('#rWiring'));
    await p.click('[data-view=settings]');
    await p.waitForSelector('#rSettings');
    await p.click('[data-view=stats]');
    await p.waitForSelector('#rCounters');
    await p.goBack();
    await p.waitForSelector('#rSettings');
    await p.click('#theme');
    assert(await p.evaluate(()=>document.body.classList.contains('console')));
   }
   assert.deepEqual(errors,[]);
   await p.close();
  }
  console.log('Packed base, rover and standard dashboards passed without external styles, scripts or telemetry.');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
