// Check repeated state changes and short viewports on the standalone file.
import { chromium } from "playwright";
import assert from "node:assert/strict";
import { readFileSync,writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
import { createHash } from "node:crypto";
import path from 'node:path';
const root=process.argv[2]||'out/P2-v2';
const html=path.join(root,'Open model.html');
const data={sha256:createHash("sha256").update(readFileSync(html)).digest("hex"),sizes:[],errors:[]};
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
 const p=await browser.newPage({viewport:{width:1280,height:800}});
 await p.context().setOffline(true);
 p.on("pageerror",e=>data.errors.push(e.message.slice(0,230)));
 p.on("console",m=>{if(m.type()==="error")data.errors.push(m.text().slice(0,200));});
 p.on("request",r=>{if(/^https?:/.test(r.url()))data.errors.push(r.url().slice(0,200))});
 await p.goto(pathToFileURL(html).href);
 const wait=async()=>{await p.waitForFunction(()=>document.getElementById("stage").dataset.busy==="false");await p.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r))));};
 await wait();
 await p.click("[data-tool=views]");await p.click("#chooseWheels");
 await p.evaluate(()=>{
   const wheel=document.getElementById("wheel");
   for(let n=0;n<5;n++)for(const opt of wheel.options){wheel.value=opt.value;wheel.dispatchEvent(new Event("change"));}
 });
 await wait();
 data.rapid_selection=await p.evaluate(()=>[window.p2Inspect().wheel,document.querySelector("#wheel").value,window.p2Inspect().visible]);
 assert.equal(data.rapid_selection[0],data.rapid_selection[1]);
 await p.click('[data-mode=car]');await p.click("[data-tool=parts]");await wait();
 const sizes=[[320,568],[360,640],[375,667],[390,844],[430,932],[568,320],[667,375],[740,360],[768,1024],[1024,768],[1150,720],[1280,720],[1366,768],[1920,1080]];
 for(const [width,height] of sizes){
   await p.setViewportSize({width,height});await wait();
   const s=await p.evaluate(()=>{
     const over=[];
     for(const n of document.querySelectorAll("button,input,select")){
       const r=n.getBoundingClientRect();
       if(r.width&&(r.left<-.5||r.right>innerWidth+.5||(!n.closest("aside")&&(r.top<-.5||r.bottom>innerHeight+.5))))over.push(n.id||n.textContent);
     }
     const scroll=document.querySelector("#scroll"),stage=document.getElementById("stage");
     if(scroll.scrollWidth>scroll.clientWidth+1)over.push("drawer");
     return {over,width:innerWidth,height:innerHeight,canvas:[stage.clientWidth,stage.clientHeight]};
   });
   console.log(JSON.stringify(s));data.sizes.push(s);
 }
 await p.click("#closeTool");await p.setViewportSize({width:1280,height:800});await wait();
 for(let i=0;i<3;i++){
   await p.click("#collapse");await wait();await p.click("#reveal");await wait();
   await p.click('[data-tool=motion]');await p.locator("#front-door-l").fill("60");await p.locator("#front-window-l").fill("100");await wait();
   await p.click('[data-tool=explode]');await p.locator("#stack").fill("100");await wait();
   await p.click("#home");await wait();
   const v=await p.evaluate(()=>window.p2Inspect());
   assert.equal(v.stack,0);assert.equal(v.channels["front-window-l"],0);assert.equal(v.channels["front-door-l"],0);
 }
 data.repetitions=3;
 assert.equal(p.context().pages().length,1);assert.equal(await p.locator("canvas").count(),1);
 assert.deepEqual(data.errors,[]);
 writeFileSync(path.join(root,'reports/viewer-stress.json'),JSON.stringify(data,null,2)+"\n");
 assert(data.sizes.every(r=>!r.over.length));
}finally{await browser.close()}
