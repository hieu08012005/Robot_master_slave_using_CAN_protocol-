/* Run with: node firmware/tests/web_smoke.cjs
 * Uses installed Chrome and Playwright in .build/webtest. No hardware access. */
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..');
const {chromium}=require(path.join(root,'.build/webtest/node_modules/playwright'));
const header=fs.readFileSync(path.join(root,'legacy/code_master_101/web_page.h'),'utf8');
const html=header.split('R"WEB(')[1].split(')WEB"')[0];
(async()=>{
 const browser=await chromium.launch({executablePath:'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true});
 const page=await browser.newPage({viewport:{width:1200,height:950}});
 const errors=[];page.on('pageerror',e=>errors.push(e.message));
 await page.addInitScript(()=>{
   window.sent=[];
   window.WebSocket=class {constructor(){this.readyState=1;window.fakeSocket=this;}
    send(text){window.sent.push(text);}close(){this.readyState=3;if(this.onclose)this.onclose();}};
 });
 await page.route('http://robot.test/',route=>route.fulfill({contentType:'text/html',body:html}));
 await page.goto('http://robot.test/');
 const data={type:'state',mode:'RUN',sensorState:1,masterStop:true,slaveFresh:true,anglesFresh:true,sensorFresh:true,
   armed:false,slaveReady:true,calibrated:true,reason:1,zeroCount:50,canError:0,raw:[0,100,200,300,400,500,600],valid:[0,0,0,0,0,0,0],
   target:[0,10,10,20,30,40,50,60],slave:[0,5,5,10,15,20,25,30],command:'MOVE 0 10 10 20 30 40 50 60 10'};
 const inject=async d=>page.evaluate(x=>window.fakeSocket.onmessage({data:JSON.stringify(x)}),d);
 await inject(data);
 assert(await page.locator('#ready').isEnabled());
 await inject({...data,autoPending:true});assert((await page.locator('#state').textContent()).includes('CHỜ TỰ KHỞI ĐỘNG'));
 await inject({...data,masterStop:false,armed:true,homeHold:true});
 assert((await page.locator('#state').textContent()).includes('GIỮ HOME 3 GIÂY'));
 assert(await page.locator('#ready').isDisabled());
 await inject(data);
 assert.equal(await page.locator('#goal1').textContent(),'10°');
 assert.equal(await page.locator('#slave1').textContent(),'5°');
 await page.locator('#ready').click();assert.deepEqual(await page.evaluate(()=>window.sent),['PREPARE']);
 await page.locator('#stop').click();assert.deepEqual(await page.evaluate(()=>window.sent),['PREPARE','STOP']);
 await inject({...data,masterStop:true,armed:true});assert((await page.locator('#action').textContent()).includes('chờ'));
 assert(await page.locator('#ready').isDisabled());
 await inject({...data,masterStop:true,armed:false});assert((await page.locator('#action').textContent()).includes('đã báo KHÓA'));
 await inject({...data,slaveFresh:false,anglesFresh:false});assert.equal(await page.locator('#slave0').textContent(),'—');
 assert(await page.locator('#ready').isDisabled());
 await inject({...data,slaveReady:false});assert(await page.locator('#ready').isDisabled());
 await inject({...data,valid:[0,0,0,0,0,0,3]});assert(await page.locator('#ready').isDisabled());
 assert.equal(await page.locator('#mag6').textContent(),'MAG_WEAK');
 assert.equal(await page.locator('#goal0').textContent(),'—');
 await inject(data);
 const out=path.join(root,'.build/webtest');
 await page.screenshot({path:path.join(out,'desktop.png'),fullPage:true});
 await page.setViewportSize({width:390,height:844});await inject(data);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth));
 await page.screenshot({path:path.join(out,'mobile.png'),fullPage:true});
 await page.waitForTimeout(1800);assert.equal(await page.locator('#goal0').textContent(),'—');
 assert((await page.locator('#link').textContent()).includes('DỮ LIỆU CŨ'));
 assert.deepEqual(errors,[]);
 await browser.close();console.log('PASS: desktop/mobile, joint mapping, STOP request versus acknowledgment, PREPARE gating, sensor/CAN faults, stale data, no JS errors');
})().catch(e=>{console.error(e);process.exit(1)});
