// Run with a local stream or standalone viewer. Check the rendered silhouette
// before the WebGL buffer is discarded, including after a phone drawer resize.
import assert from "node:assert/strict";
import {chromium} from "playwright";

const entry=new URL(process.argv[2]),offline=entry.protocol==="file:";
assert(offline||entry.protocol==="http:"&&["127.0.0.1","localhost"].includes(entry.hostname));
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
try{
  const phone={width:390,height:844},small={width:320,height:568};
  const page=await browser.newPage({viewport:phone,isMobile:true,hasTouch:true,offline,serviceWorkers:"block"});
  const el=s=>page.locator(s),errors=[];
  page.on("pageerror",e=>errors.push(e.message));
  const ready=async()=>{
    await el("#stage[data-busy=false]").waitFor({timeout:90000});
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
  };
  entry.hash="diagrams?q=31686169";
  await page.goto(entry.href,{timeout:90000});await ready();
  const capture=await page.evaluateHandle(()=>{
    const stage=document.getElementById("stage"),car=document.getElementById("car");
    let pixels,frame;
    const observer=new MutationObserver(()=>{
      const w=car.clientWidth,h=car.clientHeight;
      const ctx=new OffscreenCanvas(w,h).getContext("2d");
      ctx.drawImage(car,0,0,w,h);
      pixels=ctx.getImageData(0,0,w,h);frame=stage.dataset.frames;
    });
    observer.observe(stage,{attributes:true,attributeFilter:["data-frames"]});
    return ()=>{
      if(!pixels||frame!==stage.dataset.frames)return null;
      const {width:w,height:h,data}=pixels,c=car.getBoundingClientRect();
      let l=w,t=h,r=0,b=0;
      for(let y=0;y<h;y++)for(let x=0;x<w;x++)if(data[4*(y*w+x)+3]){
        l=Math.min(l,x);t=Math.min(t,y);r=Math.max(r,x+1);b=Math.max(b,y+1);
      }
      const blocked=["flags","orbit"].filter(id=>{
        const a=document.getElementById(id).getBoundingClientRect();
        return a.left<c.x+r&&a.right>c.x+l&&a.top<c.y+b&&a.bottom>c.y+t;
      });
      const controls=[...document.querySelectorAll("#orbit button,#visibilityFlag")].map(button=>{
        const a=button.getBoundingClientRect(),x=a.x+a.width/2,y=a.y+a.height/2;
        return {id:button.id,x,y,hit:button.contains(document.elementFromPoint(x,y))};
      });
      const {isolated,visible,selected,camera,target}=p2Inspect();
      return {w,h,l,t,r,b,blocked,controls,isolated,visible,selected,camera,target};
    };
  });
  async function check(n){
    await ready();
    const frame=await capture.evaluate(read=>read());
    assert(frame,"Missing grouped frame");
    const {w,h,l,t,r,b,blocked,controls,isolated,visible,selected}=frame;
    assert(isolated?.field==="unit"&&visible===n&&!selected);
    assert(l>0&&r<w&&t>0&&b<h&&Math.max(r-l,b-t)>70&&!blocked.length,JSON.stringify(frame));
    assert(controls.length===7&&controls.every(e=>e.hit),JSON.stringify(controls));
    return frame;
  }
  for(const [number,count] of [["31686169",7],["31686548",2],["31690370",5],["31690371",5],["31686296",8],["32264188",3]]){
    await el("#assemblyQuery").fill(number);
    await el("#assemblyResults [data-unit-view]").tap();
    await check(count);
    await page.setViewportSize(small);await check(count);
    await el("#car").press("f");await check(count);
    if(number==="31686169"){
      for(const selector of ["#closeTool",'#tools [data-tool="parts"]']){
        await el(selector).tap();
        const before=await check(count),up=before.controls.find(e=>e.id==="tiltUp");
        await page.touchscreen.tap(up.x,up.y);await ready();
        const after=await page.evaluate(()=>p2Inspect());
        assert.equal(after.isolated?.id,before.isolated.id);
        assert(after.camera[2]-after.target[2]>before.camera[2]-before.target[2]);
        await el("#car").press("f");await check(count);
      }
    }
    await page.setViewportSize(phone);await check(count);
    await el("#visibilityFlag").tap();await ready();
  }
  await capture.dispose();assert.deepEqual(errors,[]);
  console.log("Six related models clear phone controls after Fit and resize.");
}finally{await browser.close();}
