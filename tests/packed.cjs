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
   await p.route('**/*',route=>{
    const path=new URL(route.request().url()).pathname;
    if(path==='/'||path==='/rtk')return route.fulfill({contentType:'text/html',body:path==='/'?home:rtk});
    // Menus and theme must work without telemetry.
    return route.fulfill({status:503});
   });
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
