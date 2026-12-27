// Run with a generated standalone file URL or its loopback stream.
import assert from "node:assert/strict";
import {chromium} from "playwright";

const url=new URL(process.argv[2]);
const offline=url.protocol==="file:";
assert(offline||url.protocol==="http:"&&["127.0.0.1","localhost"].includes(url.hostname));
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
  const page=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,
    offline,serviceWorkers:"block"});
  const errors=[];
  page.on("pageerror",e=>errors.push(e.message));
  const idle=()=>page.locator("#stage[data-busy=false]").waitFor({timeout:90000});
  const tap=async selector=>{await page.locator(selector).tap();await idle();};
  const sleeve="centre-console-loom-sleeve",lid="centre-console-charging-cover-inner",arm="centre-console-armrest-lid-tongue";
  const state=()=>page.evaluate(ids=>p2Inspect(ids),[sleeve,lid,arm]);
  const tray=name=>tap('[data-tray="'+name+'"]');
  const resize=async(width,height)=>{
    await page.setViewportSize({width,height});
    await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))));
  };
  await page.goto(url.href+"#loom",{timeout:90000});await idle();
  await page.waitForFunction(()=>p2Inspect().trayCamera==="loom");
  await resize(320,568);
  // The centre of the side clip on the stock model. Touch the browser surface
  // directly so a covering button or Playwright auto-scroll cannot mask a miss.
  await page.touchscreen.tap(156.5,207);await idle();
  assert.equal((await state()).selected,"centre-console-loom-side-clip");
  await resize(390,844);await resize(320,568);
  assert.equal((await state()).selected,"centre-console-loom-side-clip");
  assert.equal(new URL(page.url()).hash,"#loom");
  await page.goto(url.href+"#phone",{timeout:90000});await idle();
  await page.waitForFunction(()=>p2Inspect().trayCamera==="phone");
  assert((await state()).block.shown);
  await tray("loom");
  const all=await state();
  assert.equal(all.trayCamera,"loom");
  assert.equal(all.accents,12);
  assert(all.strength>0&&all.strength<.3&&!all.block.shown&&!all.trayGlass);
  await tap("#loomOnly");assert.equal((await state()).strength,0);
  await tap("#loomOnly");assert.equal((await state()).strength,all.strength);
  await tap('[data-loom="front"]');assert((await state()).target[0]<all.target[0]);
  await resize(390,844);await resize(320,568);
  assert(await page.locator("#loomControls button").evaluateAll(buttons=>
    buttons.length===3&&buttons.every(b=>{
      const r=b.getBoundingClientRect();
      return b.contains(document.elementFromPoint(r.left+r.width/2,r.top+r.height/2));
    })));
  await tap('[data-loom="rear"]');assert((await state()).target[0]>all.target[0]);
  await tap("#turnLeft");await tap("#orbitIn");
  const manual=await state();
  await resize(568,320);await resize(320,568);
  assert.deepEqual((await state()).camera,manual.camera);
  assert.deepEqual((await state()).target,manual.target);
  await tap('[data-loom="all"]');assert.deepEqual((await state()).camera,all.camera);
  await tray("usb");await page.waitForFunction(()=>!p2Inspect().animation);
  const open=await state();
  assert.equal(open.channels["usb-inner"],104);
  assert.notDeepEqual(open.matrices[lid],all.matrices[lid]);
  assert.deepEqual(open.matrices[sleeve],all.matrices[sleeve]);
  await tap("#bothLids");await page.waitForFunction(()=>!p2Inspect().animation);
  assert.deepEqual((await state()).matrices,all.matrices);
  await page.goto(url.href+"#charger");
  await page.waitForFunction(()=>p2Inspect().trayCamera==="charger");
  assert.equal((await state()).accents,16);
  await tap("#isolateModule");assert.equal((await state()).accents,9);
  await tray("selector");await tap('[data-switch="rings"]');assert.equal((await state()).accents,4);
  await page.goto(url.href+"#loom");
  await page.waitForFunction(()=>p2Inspect().trayCamera==="loom");
  assert(!(await page.locator("#full").isChecked()));
  assert.equal((await state()).accents,12);
  await tray("phone");assert((await state()).block.shown);
  await tap('#tools [data-tool="motion"]');
  await page.locator("#armrest").press("End");await idle();
  const lifted=await state();
  assert.equal(lifted.channels.armrest,99);
  assert.notDeepEqual(lifted.matrices[arm],all.matrices[arm]);
  assert.deepEqual(lifted.matrices[sleeve],all.matrices[sleeve]);
  await page.locator("#armrest").press("Home");await idle();
  assert.deepEqual((await state()).matrices,all.matrices);
  assert.deepEqual(errors,[]);
}finally{await browser.close();}
