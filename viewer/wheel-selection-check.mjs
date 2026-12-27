// Check the committed scene before changing drawers. A resize can hide a stale target.
import assert from "node:assert/strict";
import {chromium} from "playwright";

const entry=new URL(process.argv[2]),offline=entry.protocol==="file:";
assert(offline||entry.protocol==="http:"&&["127.0.0.1","localhost"].includes(entry.hostname));
const browser=await chromium.launch({channel:"chrome",headless:true});
const core="front-wheels-front-valve-core-l";
const direction=({target,camera})=>{
  const d=camera.map((x,i)=>x-target[i]);
  return d.map(x=>x/Math.hypot(...d));
};
const close=(a,b)=>Math.hypot(...a.map((x,i)=>x-b[i]))<1e-5;
try{
  for(const [width,height] of [[390,844],[320,568],[1440,900]]){
    const touch=width<700,errors=[];
    const context=await browser.newContext({viewport:{width,height},hasTouch:touch,isMobile:touch,
      offline,serviceWorkers:"block"});
    const page=await context.newPage(),el=s=>page.locator(s);
    page.on("pageerror",e=>errors.push(e.message));
    const ready=()=>el("#stage[data-busy=false]").waitFor({timeout:90000});
    const click=async s=>{if(touch)await el(s).tap();else await el(s).click();await ready();};
    const state=()=>page.evaluate(()=>p2Inspect());
    await page.goto(entry.href,{timeout:90000});await ready();
    await click('[data-mode="wheel"]');
    await click('[data-tool="explode"]');
    for(const slider of ["#explode","#stack"]){await el(slider).press("End");await ready();}
    await click('[data-tool="parts"]');await el("#search").fill(core);
    await click('#results [data-id="'+core+'"]');await click("#isolate");
    await click('[data-tool="views"]');await click("#chooseWheels");
    await el("#car").press("ArrowLeft");
    const start=await state();
    assert.equal(start.wheel,"factory20");
    for(const wheel of ["square20","study19","study21","factory20"]){
      await el("#wheel").selectOption(wheel);await ready();
      const actual=await state(),label=width+" "+wheel;
      assert.equal(actual.wheel,wheel);assert.equal(actual.selected,core);
      assert.deepEqual(actual.isolated,{field:"component_id",id:core});
      assert.equal(actual.visible,1);assert.equal(actual.explode,100);assert.equal(actual.stack,100);
      assert.equal(actual.projection,start.projection);
      assert(close(direction(actual),direction(start)),label+" changed orbit");
      // F fits the one displayed mesh at the same angle and canvas size.
      await el("#car").press("f");
      const fit=await state();
      assert(close(actual.target,fit.target)&&close(actual.camera,fit.camera),label+" needs manual fit");
    }
    await click('[data-tool="parts"]');assert.equal(await el("#partId").innerText(),core);
    assert.deepEqual(errors,[]);await context.close();
    console.log(width,"isolated valve stayed framed on four wheel changes");
  }
}finally{await browser.close();}
