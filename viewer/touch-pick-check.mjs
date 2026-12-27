// A canvas pick must not also activate a newly opened detail control.
import assert from "node:assert/strict";
import {chromium} from "playwright";

const url=new URL(process.argv[2]),offline=url.protocol==="file:";
assert(offline||url.protocol==="http:"&&["127.0.0.1","localhost"].includes(url.hostname));
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
  const page=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,
    offline,serviceWorkers:"block"});
  const errors=[];
  page.on("pageerror",e=>errors.push(e.message));
  const idle=async()=>{
    await page.locator("#stage[data-busy=false]").waitFor({timeout:90000});
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
  };
  const tap=async s=>{await page.locator(s).tap();await idle();};
  const strip="front-wheels-front-acoustic-strip-l";
  await page.goto(url.href,{timeout:90000});await idle();
  await tap('[data-tool="explode"]');
  for(const id of ["explode","stack"]){await page.locator("#"+id).press("End");await idle();}
  await tap('[data-tool="views"]');await tap('[data-view="angle"]');await tap("#closeTool");
  // Keep the tall viewport's viewing angle when the parts list opens.
  for(const key of ["ArrowRight","ArrowLeft"]){await page.locator("#car").press(key);await idle();}
  await tap('[data-tool="parts"]');await page.locator("#search").fill(strip);
  await tap('#results [data-id="'+strip+'"]');await tap("#isolate");await tap("#back");await tap("#closeTool");
  assert(await page.evaluate(()=>p2Inspect().visible===1&&!p2Inspect().selected));
  for(const [x,y] of [[100,310],[81,481]]){
    await page.touchscreen.tap(x,y);await idle();
    assert.equal(await page.evaluate(()=>p2Inspect().selected),strip);
    assert.equal(await page.locator("#detail:visible #partId").textContent(),strip);
    if(y===310){await tap("#back");await tap("#closeTool");}
  }
  // A second, intentional tap at the same position should browse the assembly.
  assert(await page.evaluate(()=>document.querySelector("#partAssembly").contains(document.elementFromPoint(81,481))));
  await page.touchscreen.tap(81,481);await idle();
  assert.equal(await page.evaluate(()=>p2Inspect().selected),"");
  assert.equal(await page.locator("#assembly").inputValue(),"front-wheel-l");
  assert.deepEqual(errors,[]);
}finally{await browser.close();}
