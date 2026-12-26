// Run against a streamed page or a local Open model.html. Check the actual
// head-on and rear pixels, then replay from a rotated, zoomed view.
import {chromium} from "playwright";
import {optic} from "./lighting.js";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {pathToFileURL} from "node:url";

for(const [category,part,kind] of [
  ["Headlights","Daytime light guide L","daytime"],["Headlights","Projector eye R","low"],
  ["Rear bumper","Plate light lens","plate"],["Rear bumper","Plate light cassette",""],
  ["Overhead","Reading light L","interior"],["Overhead","Rear ceiling lens R","interior"],
  ["Cockpit","Footwell lamp lens R","interior"],["Cockpit","Footwell lamp frame R",""],
  ["Rear bumper","Rear reflex lens R",""],["Cockpit","Centre display lens",""]
])assert.equal(optic({class:category,component:part}),kind,part);

const [input,dest="output/playwright/lights"]=process.argv.slice(2);
assert(input,"Pass a viewer URL or standalone HTML path");
const url=/^https?:/.test(input)?input:pathToFileURL(path.resolve(input)).href;
fs.mkdirSync(dest,{recursive:true});
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
  for(const phone of [false,true]){
    const label=phone?"phone":"desktop";
    const page=await browser.newPage({viewport:phone?{width:390,height:844}:{width:1440,height:900},
      hasTouch:phone,isMobile:phone,reducedMotion:phone?"reduce":"no-preference"});
    const errors=[],blocks=[];
    page.on("pageerror",e=>errors.push(e.message));
    page.on("console",m=>{if(m.type()==="error")errors.push(m.text().slice(0,300));});
    page.on("request",r=>{if(r.url().includes("/blocks/"))blocks.push(r.url());});
    const state=()=>page.evaluate(()=>p2Inspect());
    const click=async id=>{
      const b=page.locator("#"+id);
      if(phone)await b.tap();else await b.click();
    };
    const quiet=async()=>{
      await page.waitForFunction(()=>window.p2Inspect&&document.querySelector("#stage").dataset.busy==="false"&&
        !p2Inspect().animation&&!p2Inspect().lighting.playing&&!p2Inspect().remote.on,null,{timeout:90000});
      await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
    };
    const camera=async()=>{
      const {camera,target,view,projection}=await state();
      return {camera,target,view,projection};
    };
    const image=async name=>{
      const png=await page.locator("#stage").screenshot({scale:"css"});
      fs.writeFileSync(path.join(dest,label+"-"+name+".png"),png);
      return png.toString("base64");
    };
    const play=async()=>{
      const before=await camera(),requests=blocks.length;
      await click("replayLights");
      assert.deepEqual(await camera(),before);
      if(!phone)await page.waitForFunction(()=>{const l=p2Inspect().lighting;return l.playing&&l.progress>0&&l.progress<1;});
      else assert(!(await state()).lighting.playing);
      await quiet();
      assert.deepEqual(await camera(),before);
      const lights=(await state()).lighting;
      assert(lights.night&&lights.progress===1);
      assert.equal(blocks.length,requests);
    };
    await page.goto(url,{waitUntil:"domcontentloaded"});await quiet();
    // Inspect each presented frame. Comparing only settled screenshots misses
    // a change in the colour pipeline in the middle of a drag or zoom.
    const start=await state();
    await page.evaluate(()=>{
      window.framesDuringOrbit=[];
      window.orbitWatch=new MutationObserver(()=>framesDuringOrbit.push(p2Inspect().ambient));
      orbitWatch.observe(document.querySelector("#stage"),{attributes:true,attributeFilter:["data-frames"]});
    });
    const rect=await page.locator("#car").boundingBox();
    const point=x=>({x:rect.x+rect.width*x,y:rect.y+rect.height*.5});
    if(phone){
      const session=await page.context().newCDPSession(page);
      for(const [type,x] of [["touchStart",.40],["touchMove",.45],["touchMove",.51],["touchEnd",0]]){
        await session.send("Input.dispatchTouchEvent",{type,touchPoints:x?[point(x)]:[]});
      }
      await session.detach();
    }else{
      const {x,y}=point(.40);
      await page.mouse.move(x,y);await page.mouse.down();
      await page.mouse.move(point(.51).x,y,{steps:4});await page.mouse.up();
    }
    await quiet();
    const turned=await state();
    assert.notDeepEqual(turned.camera,start.camera);
    await click(phone?"orbitIn":"zoomIn");await quiet();
    await page.waitForFunction(()=>!p2Inspect().interactive);
    const zoomed=await state();
    assert.notDeepEqual(zoomed.camera,turned.camera);
    const frames=await page.evaluate(()=>{orbitWatch.disconnect();return framesDuringOrbit;});
    assert(frames.length>=2&&frames.every(value=>value===start.ambient),"Shading changed during orbit or zoom");
    console.log(label,"orbit / zoom",frames.length,"frames, ambient",start.ambient);
    await click("keyTool");await click("turnLeft");await quiet();
    await play();await image("oblique");
    await play();
    const before=await camera();
    await page.goto(new URL("#lights",url).href);await quiet();
    assert.deepEqual(await camera(),before);
    for(const side of ["Front","Rear"]){
      await click("light"+side);
      await click("lock");await quiet();
      const closed=await state();
      assert(closed.remote.locked&&closed.lighting.progress===0);
      const off=await image(side+"-off");
      await play();
      const on=await image(side+"-on");
      const after=await state();
      assert(after.remote.locked);
      assert.deepEqual(after.channels,closed.channels);
      // Compare the same camera and folded mirrors in dusk. Require a
      // change on both halves, excluding the edges of the canvas.
      const hits=await page.evaluate(async({off,on,side})=>{
        async function read(str){
          const image=await createImageBitmap(new Blob([Uint8Array.from(atob(str),c=>c.charCodeAt(0))]));
          const {width,height}=image,ctx=new OffscreenCanvas(width,height).getContext("2d");
          ctx.drawImage(image,0,0);image.close();
          return ctx.getImageData(0,0,width,height);
        }
        const a=await read(off),b=await read(on),n=[0,0];
        for(let i=0;i<b.data.length;i+=4){
          const x=(i/4%b.width)/b.width;
          if(x<.04||x>.96)continue;
          const [r,g,blue]=[0,1,2].map(k=>b.data[i+k]-a.data[i+k]);
          if(side==="Front"?Math.min(r,g,blue)>42:r>60&&r>g+30&&r>blue+30)n[+(x>.5)]++;
        }
        return n;
      },{off,on,side});
      console.log(label,side,"changed pixels",hits);
      assert(Math.min(...hits)>6,side+" should light both sides");
      await click("unlock");await quiet();
    }
    assert.deepEqual(errors,[]);
    await page.close();
  }
}finally{await browser.close();}
