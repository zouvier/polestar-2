// Run against the streamed viewer. Use the actual Parts controls, then verify
// the selected mesh and its installed STL against the matching stock export.
import {chromium} from "playwright";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {fuses,fuseKey} from "./fuses.js";

const [url,root,dest="output/playwright/fuses"]=process.argv.slice(2);
assert(url&&root,"Pass the streamed URL and matching model directory");
const parts=JSON.parse(fs.readFileSync(path.join(root,"reports/parts.json"))).components;
const mat="centre-console-charging-mat",bar="tail-lamps-liftback-light-bar",usb="centre-console-rear-port-module";
const cases=[
  ["rear lighting",bar],["slot 1",usb],["hood 1","centre-console-rear-usb-upper"],
  ["rear USB","centre-console-rear-usb-lower"],["glove 25","cockpit-centre-display"],
  ["glove 84",mat],["wireless charging pad","centre-console-charging-module-enclosure"]
];
fs.mkdirSync(dest,{recursive:true});
const browser=await chromium.launch({channel:"chrome"});
try{
  for(const [label,width,height] of [["desktop",1440,900],["phone",390,844]]){
    const touch=label==="phone",errors=[],blocks=[];
    const page=await browser.newPage({viewport:{width,height},isMobile:touch,hasTouch:touch});
    page.on("pageerror",e=>errors.push(e.message));
    page.on("console",e=>{if(e.type()==="error")errors.push(e.text());});
    page.on("request",r=>{if(r.url().includes("/blocks/"))blocks.push(r.url());});
    const el=s=>page.locator(s);
    const wait=()=>page.waitForSelector("#stage[data-busy=false]");
    const state=()=>page.evaluate(()=>p2Inspect());
    const pick=async s=>{if(touch)await el(s).tap();else await el(s).click();await wait();};
    const shot=async name=>{
      assert(await el("#scroll").evaluate(e=>e.scrollWidth<=e.clientWidth+1&&document.body.scrollWidth<=innerWidth));
      await page.screenshot({path:path.join(dest,label+"-"+name+".png"),animations:"disabled"});
    };
    const search=q=>el("#search").fill(q);
    const positions=scope=>el(scope+" [data-fuse]").evaluateAll(a=>a.map(b=>b.dataset.fuse));
    try{
      await page.goto(new URL("#parts?q=rear%20lighting",url).href);
      await wait();
      assert.deepEqual(await positions("#fuseMatches"),["hood:19","glove:12"]);
      await shot("rear");
      await search("");
      assert(await el("#findFuses").evaluate(b=>{
        const viewport=document.getElementById("scroll").getBoundingClientRect(),bounds=b.getBoundingClientRect();
        return bounds.top>=viewport.top&&bounds.bottom<=viewport.bottom+1;
      }),"Fuse shortcut outside the initial Parts viewport");
      await pick("#findFuses");
      assert.deepEqual(await positions("#fuseMatches"),fuses.map(fuseKey));
      for(const r of fuses){
        const item=el('#fuseMatches [data-fuse="'+fuseKey(r)+'"]');
        assert.equal(await item.locator("span").innerText(),r.amps+" A · "+r.type);
        assert.equal(await item.locator("strong").innerText(),r.function);
        assert.match(await item.locator("a").getAttribute("href"),/^https:\/\/www.polestar.com\/us\/manual\/polestar-2\/2024\/article\//);
      }
      await search("cargo 12V outlet");
      assert.deepEqual(await positions("#fuseMatches"),["hood:4"]);
      assert.match(await el("#fuseMatches").innerText(),/Optional · Installation unconfirmed/);
      assert.equal(await el("#fuseMatches button").count(),0);
      await shot("optional");
      await search("fuse 999");assert.match(await el("#results").innerText(),/No matches/);
      assert.equal((await state()).loaded,0);assert.equal(blocks.length,1);
      for(const [q,id] of cases){
        await search(q);
        const example='[data-example="'+id+'"]';
        if(!touch&&id===bar){
          await el("#search").press("Enter");
          assert(await el(example).evaluate(b=>b===document.activeElement));
          await page.keyboard.press("Enter");await wait();
        }else await pick(example);
        const chosen=await state();
        assert.equal(chosen.selected,id);assert.equal(chosen.accents,1);
        assert.equal(await el("#partId").innerText(),id);
        assert.match(await el("#partReferences").innerText(),id===mat?/31689535/:id===usb?/32371568/:/Not identified/);
        assert.deepEqual(await positions("#partFuses"),fuses.filter(r=>r.examples.includes(id)).map(fuseKey));
        await shot(id+"-context");
        await pick("#partFuses summary");assert(await el("#partFuses .fuseRows").isVisible());
        await pick("#isolate");
        const isolated=await state();
        assert.equal(isolated.visible,1);assert.equal(isolated.isolated.id,id);
        await pick("#turnRight");assert.notDeepEqual((await state()).camera,isolated.camera);
        await pick("#focusPart");
        await shot(id+"-only");
        const [file]=await Promise.all([page.waitForEvent("download"),pick("#export")]);
        assert(fs.readFileSync(await file.path()).equals(fs.readFileSync(path.join(root,parts.find(r=>r.component_id===id).stl))),id);
        await pick("#inContext");await pick("#back");
        assert.equal(await el("#search").inputValue(),q);
        if(!touch)assert(await el(example).evaluate(b=>b===document.activeElement));
      }
      for(const [id,code,brand] of [[mat,"31689535","Polestar Performance AB"],[usb,"32371568","Volvo Car Corporation"]]){
        for(const q of [id,code,code.slice(0,4)+"-"+code.slice(4)]){
          await search(q);
          assert.deepEqual(await positions("#fuseMatches"),[]);
          assert.deepEqual(await el("#results [data-id]").evaluateAll(a=>a.map(b=>b.dataset.id)),[id]);
        }
        await pick('#results [data-id="'+id+'"]');await pick("#partReferences summary");
        const info=await el("#partReferences").innerText();
        assert(info.includes(brand)&&info.includes(code)&&info.includes("Candidate"));
        assert.equal(await el("#partReferences a").count(),2);
        await pick("#isolate");assert.equal((await state()).isolated.id,id);
        await pick("#inContext");await pick("#back");
      }
      await search("rear USB");await pick("#filtersButton");
      await el("#category").selectOption("Centre console");await pick("[data-coverage=unknown]");await pick("#applyParts");
      assert.deepEqual(await positions("#fuseMatches"),[]);
      assert.equal(await el('#results [data-id^="centre-console-rear-usb-"]').count(),2);
      assert.deepEqual(errors,[]);
      console.log(label,fuses.length,"positions,",cases.length,"isolated examples and matching STLs,",blocks.length,"block requests");
    }catch(e){
      console.error(label,errors);await shot("failed");throw e;
    }finally{await page.close();}
  }
}finally{await browser.close();}
