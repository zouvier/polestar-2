// Exercise a streamed factory20 build against its original exported parts.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {chromium} from "playwright";
import {references,status} from "./part-numbers.js";

const [url,root="out/P2-v2",dest="output/playwright/stream"]=process.argv.slice(2);
assert(url,"Pass the streamed site URL");
fs.mkdirSync(dest,{recursive:true});
const parts=JSON.parse(fs.readFileSync(path.join(root,"reports/parts.json"))).components;
const stock=references("factory20"),pane="greenhouse-windscreen",filter="bulkhead-fittings-climate-air-filter";
const seal="glazing-seals-windscreen-seal";
const caps=parts.filter(r=>r.component_id.includes("-centre-cap-")).map(r=>r.component_id).sort();
assert.equal(caps.length,4);
assert(caps.every(id=>!references("square20").byId.has(id)));
for(const r of parts)assert(["unknown","known","candidate"].includes(status(stock.byId.get(r.component_id))));
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
 for(const [label,width,height] of [["desktop",1440,900],["phone",390,844]]){
  const page=await browser.newPage({viewport:{width,height},isMobile:label==="phone",hasTouch:label==="phone"});
  const errors=[],blocks=[];
  page.on("pageerror",e=>errors.push(e.message));
  page.on("console",e=>{if(e.type()==="error")errors.push(e.text());});
  page.on("request",r=>{if(r.url().includes("/blocks/"))blocks.push(r.url());});
  const el=s=>page.locator(s);
  const wait=async()=>{
    await page.waitForFunction(()=>["false","error"].includes(document.querySelector("#stage")?.dataset.busy),null,{timeout:120000});
    assert.equal(await el("#stage").getAttribute("data-busy"),"false",errors.join("\n"));
  };
  const state=()=>page.evaluate(()=>p2Inspect());
  const click=async s=>{await el(s).click({timeout:15000});await wait();};
  const shot=async name=>{
    await page.waitForTimeout(200);
    assert(await page.evaluate(()=>document.body.scrollWidth<=innerWidth&&document.querySelector("#scroll").scrollWidth<=document.querySelector("#scroll").clientWidth+2));
    await page.screenshot({path:path.join(dest,label+"-"+name+".png")});
  };
  const find=async(q,ids)=>{
    await el("#search").fill(q);
    assert.deepEqual(await el("#results [data-id]").evaluateAll(a=>a.map(b=>b.dataset.id).sort()),ids,q);
  };
  const download=async selector=>{
    const [d]=await Promise.all([page.waitForEvent("download"),click(selector)]);
    return fs.readFileSync(await d.path());
  };
  try{
    await page.goto(url,{waitUntil:"domcontentloaded"});await wait();
    const first=await state();
    assert(first.preview&&first.loaded===0&&first.visible<first.components&&first.components===parts.length);
    assert.equal(blocks.length,1);
    await click("#roadmap summary");
    for(const term of ["12 V","fuses","sensors","high-voltage","part numbers","diagrams"])assert((await el("#roadmap").innerText()).includes(term));
    await shot("plan");await click("#roadmap summary");
    await click("#notes");assert.match(await el("#about").innerText(),/high-voltage work/);await click("#close");
    await click("[data-tool=drawing]");assert(await el("#sheet svg").isVisible());await click("#closePaper");
    await click("[data-tool=parts]");
    const csv=await download("#refCSV");
    fs.writeFileSync(path.join(dest,label+".csv"),csv);
    for(const q of ["31688222","3168 8222","3168-8222","8849agacmvz","102705",pane])await find(q,[pane]);
    await find("32134984",caps);await shot("shared");
    await find("31689535",["centre-console-charging-mat"]);
    for(const [n,end] of [["32341467","Front"],["32341471","Rear"]]){
      await find(n,[]);assert.match(await el("#results").innerText(),new RegExp(end+" mudflap kit"));
    }
    await find("31688223",[]);assert.match(await el("#results").innerText(),/No matches/);
    await find("CUK29010",[filter]);await find("fp 29 010",[filter]);
    assert.equal(blocks.length,1);
    await click('[data-id="'+filter+'"]');
    assert.equal((await state()).selected,filter);assert.equal((await state()).accents,1);
    assert.match(await el("#partReferences").innerText(),/Candidate/);
    assert(blocks.length>1);await shot("filter");
    await click("#isolate");assert.equal((await state()).visible,1);await click("#back");
    await find(seal,[seal]);await click('[data-id="'+seal+'"]');
    assert.match(await el("#partReferences").innerText(),/Not identified/);await click("#back");
    await find("windscreen frit",["glazing-seals-windscreen-frit"]);
    await find("3168 8222",[pane]);await click('[data-id="'+pane+'"]');
    assert.equal((await state()).selected,pane);
    const detail=await el("#partReferences").innerText();
    for(const term of ["OE reference","3168 8222","Eurocode","8849AGACMVZ","Exact fit unverified","Pacific Motors"])assert(detail.includes(term));
    await shot("pane");await click("#isolate");
    assert.equal((await state()).visible,1);assert(!(await state()).preview);
    assert.match(await el(".downloads .warning").innerText(),/No commercial use/);
    const bytes=await download("#export");
    assert(bytes.equals(fs.readFileSync(path.join(root,parts.find(r=>r.component_id===pane).stl))));
    await click("#back");await find("32134984",caps);await click('[data-id="'+caps[1]+'"]');
    assert.equal((await state()).selected,caps[1]);
    await click("[data-mode=car]");
    await click("#paintTool");await click("#paintChoices button[aria-pressed=false] >> nth=0");
    assert.notEqual((await state()).appearance.paint,first.appearance.paint);
    await click("#resetPaint");await click("#closeTool");
    await page.evaluate(()=>{for(const mode of ["cabin","battery","car"])document.querySelector('[data-mode="'+mode+'"]').click();});
    await wait();await page.waitForTimeout(700);
    assert.equal((await state()).mode,"car");assert.equal((await state()).visible,first.visible);
    await click("[data-mode=cabin]");assert(!(await state()).preview);await click("[data-mode=car]");
    const once=blocks.length;
    await click("[data-mode=cabin]");await click("[data-mode=car]");assert.equal(blocks.length,once);
    await click("[data-mode=battery]");assert.equal((await state()).mode,"battery");
    await click("[data-mode=wheel]");assert.equal((await state()).mode,"wheel");
    await click("[data-mode=car]");
    await page.goto(new URL("#parts?q=31688222",url).href);
    await el('#results [data-id="'+pane+'"]').waitFor();
    assert.equal(await el("#search").inputValue(),"31688222");
    assert.deepEqual(errors,[]);
    console.log(label,"verified",parts.length,"IDs,",stock.byId.size,"mapped, selection, kit exclusion, variants, preview, caching, modes, exact STL",bytes.length,"bytes");
  }catch(e){
    console.error(label,errors,await el("#progress").textContent());
    await page.screenshot({path:path.join(dest,"failed.png")});throw e;
  }finally{await page.close();}
 }
}finally{await browser.close();}
