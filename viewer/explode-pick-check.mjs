// Run against the standalone file URL or a loopback stream.
import assert from "node:assert/strict";
import {chromium} from "playwright";

const url=new URL(process.argv[2]),offline=url.protocol==="file:";
assert(offline||url.protocol==="http:"&&["127.0.0.1","localhost"].includes(url.hostname));
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
  const page=await browser.newPage({viewport:{width:320,height:568},isMobile:true,hasTouch:true,
    offline,serviceWorkers:"block"});
  const errors=[];
  page.on("pageerror",e=>errors.push(e.message));
  const idle=async()=>{
    await page.locator("#stage[data-busy=false]").waitFor({timeout:90000});
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
  };
  const tap=async s=>{await page.locator(s).tap();await idle();};
  const cap="front-wheels-front-centre-cap-l";
  await page.goto(url.href,{timeout:90000});await idle();
  await tap('[data-tool="explode"]');
  for(const id of ["explode","stack"]){await page.locator("#"+id).press("End");await idle();}
  // Projected centres on the stock wheel with both sliders at 100%.
  // Use raw taps so automatic scrolling or a covered canvas fails the check.
  for(const [width,height,x,y] of [[320,568,187,211],[390,844,245,323],[320,568,187,211]]){
    await page.setViewportSize({width,height});await idle();
    assert(await page.evaluate(()=>{
      const d=p2Inspect();
      return d.wheel==="factory20"&&d.explode===100&&d.stack===100&&!d.selected;
    }));
    await page.touchscreen.tap(x,y);await idle();
    assert.equal(await page.evaluate(()=>p2Inspect().selected),cap);
    assert.equal(await page.locator("#detail:visible #partId").textContent(),cap);
    await tap("#back");await tap('[data-tool="views"]');await tap('[data-view="angle"]');
    await tap('[data-tool="explode"]');
    for(const next of ["#closeTool",'[data-tool="explode"]']){
      assert(await page.evaluate(()=>{
        const pad=document.querySelector("#orbit").getBoundingClientRect();
        const flag=document.querySelector("#positionFlag").getBoundingClientRect();
        const buttons=document.querySelectorAll("#orbit button,#positionFlag");
        const overlap=flag.left<pad.right&&pad.left<flag.right&&flag.top<pad.bottom&&pad.top<flag.bottom;
        return buttons.length===7&&!overlap&&Array.from(buttons).every(b=>{
          const r=b.getBoundingClientRect();
          return b.contains(document.elementFromPoint(r.x+r.width/2,r.y+r.height/2));
        });
      }));
      await tap(next);
    }
  }
  await checkSpreadSwipe(page,idle);
  assert.deepEqual(errors,[]);
}finally{await browser.close();}

// Finish at 320 × 568 after the resize round trip, with both spreads at 100.
async function checkSpreadSwipe(page,idle){
  const cdp=await page.context().newCDPSession(page);
  const finger=(type,x,y)=>cdp.send("Input.dispatchTouchEvent",{type,touchPoints:x==null?[]:[{x,y,id:3}]});
  const scroll=page.locator("#scroll"),box=await scroll.boundingBox(),r=await page.locator("#stack").boundingBox();
  const y=Math.round(r.y+r.height/2),middle=Math.round(r.x+r.width/2);
  // Cover the original gutter, the current near miss and the track itself.
  for(const [x,top] of [[Math.round(box.x+10),Math.round(box.y+box.height-22)],[r.x-6,y],[middle,y]]){
    await scroll.evaluate(e=>e.scrollTop=0);await idle();
    await finger("touchStart",x,top);
    for(let i=1;i<=9;i++){
      await finger("touchMove",x,top-i*10);
      await page.waitForTimeout(22);
    }
    await finger("touchEnd");await page.waitForTimeout(350);await idle();
    assert(await scroll.evaluate(e=>e.scrollTop>0));
    assert(await page.evaluate(()=>{
      const s=p2Inspect();
      return !s.selected&&document.getElementById("stage").dataset.tool==="explode"&&s.explode===100&&s.stack===100;
    }));
  }
  await scroll.evaluate(e=>e.scrollTop=0);await idle();
  await page.touchscreen.tap(middle,y);await idle();
  assert(await page.evaluate(()=>Math.abs(p2Inspect().stack-50)<=1));
}
