// Run against the streamed viewer. Use the actual Parts controls, then verify
// the selected installed surfaces against the project map.
import {chromium} from "playwright";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {fuses,fuseKey,systems,unassigned} from "./fuses.js";

const [url,root,dest="output/playwright/fuses"]=process.argv.slice(2);
assert(url&&root,"Pass the streamed URL and matching model directory");
const {components:parts,reference_sources:sources}=JSON.parse(fs.readFileSync(path.join(root,"reports/parts.json")));
const map=JSON.parse(fs.readFileSync(path.join(root,"project-map.json")));
const mat="centre-console-charging-mat",bar="tail-lamps-liftback-light-bar",usb="centre-console-rear-port-module";
const cases=[
  ["rear lighting",bar],["slot 1",usb],["hood 1","centre-console-rear-usb-upper"],
  ["rear USB","centre-console-rear-usb-lower"],["glove 25","cockpit-centre-display"],
  ["glove 84",mat],["wireless charging pad","centre-console-charging-module-enclosure"],
  ["hood 31","cowl-hardware-wiper-motor-can"],["glove 40","greenhouse-heated-rear-glass"],
  ["glove 5","hatch-linkage-gate-drive-barrel-r"],["glove 6","front-seats-cushion-motor-l"]
];
fs.mkdirSync(dest,{recursive:true});
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({channel:executablePath?undefined:"chrome",executablePath,headless:true,
  args:["--enable-gpu","--disable-background-networking","--num-raster-threads=1"]});
try{
  for(const [label,width,height] of [["desktop",1440,900],["phone",390,844]]){
    const touch=label==="phone",errors=[],blocks=[];
    const page=await browser.newPage({acceptDownloads:false,viewport:{width,height},isMobile:touch,hasTouch:touch});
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
      const initial=await state(),requests=blocks.length;
      assert(initial.preview&&initial.loaded>0&&initial.exterior.groups===364&&requests>1);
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
        assert.match(await item.locator(":scope > a").getAttribute("href"),/^https:\/\/www.polestar.com\/us\/manual\/polestar-2\/2024\/article\//);
      }
      assert.equal(await el("#fuseMatches .emptySlots a").count(),unassigned.length);
      assert.equal(await el("#fuseMatches [data-fuse] small").filter({hasText:"Workshop replacement only"}).count(),fuses.filter(r=>r.type.startsWith("MCase")).length);
      for(const box of ["hood","glove",""]){
        await el("#fuseBox").selectOption(box);
        for(const system of [...Object.keys(systems),""]){
          await el("#fuseSystem").selectOption(system);
          const subset=fuses.filter(r=>(!box||r.box===box)&&(!system||r.system===system));
          assert.deepEqual(await positions("#fuseMatches"),subset.map(fuseKey));
          if(!subset.length)assert.match(await el("#fuseMatches").innerText(),/No entries/);
        }
      }
      await shot("guide");
      await pick("#auxBattery");
      for(const q of ["H6 AGM","12-volt battery","12V battery","12 V battery"]){
        await search(q);
        assert(await el("#auxReference").isVisible());
        assert.equal(await el("#results button").count(),0);
        assert.deepEqual(await positions("#fuseMatches"),[]);
        const content=await el("#auxReference").innerText();
        for(const phrase of ["H6 AGM","70 Ah","760 A CCA (EN)","277.70 × 174.40 × 188.50 mm","unverified"])assert(content.includes(phrase));
        assert.equal(await el("#auxReference a").count(),2);
      }
      await shot("aux");
      await pick("#allFuses");
      await search("hood 2");assert.match(await el("#fuseMatches").innerText(),/No function or rating/);
      await search("hood 37");assert.match(await el("#results").innerText(),/No matches/);
      await search("fuse 1");assert.deepEqual(await positions("#fuseMatches"),["hood:1","glove:1"]);
      await search("cargo 12V outlet");
      assert.deepEqual(await positions("#fuseMatches"),["hood:4"]);
      assert.match(await el("#fuseMatches").innerText(),/Optional · Installation unconfirmed/);
      assert.equal(await el("#fuseMatches button").count(),0);
      await shot("optional");
      await search("fuse 999");assert.match(await el("#results").innerText(),/No matches/);
      assert.equal((await state()).loaded,initial.loaded);assert.equal(blocks.length,requests);
      for(const [q,id] of cases){
        await search(q);
        const example='[data-example="'+id+'"]';
        if(!touch&&id===bar){
          await el("#search").press("Enter");
          assert(await el(example).evaluate(b=>b===document.activeElement));
          await page.keyboard.press("Enter");await wait();
        }else await pick(example);
        const chosen=await state(),part=map.parts[id];
        const outer=part.surfaces.some(i=>map.surfaces[i].source==="project");
        assert.equal(chosen.selected,id);assert.equal(chosen.surfaceOwner,part.owners[0]);
        assert.equal(chosen.accents,outer?0:part.surfaces.length);
        assert.equal(chosen.strength,outer?1:.28);
        assert.equal(await el("#partId").innerText(),id);
        const known=new Map([[mat,"31689535"],[usb,"32371568"],["greenhouse-heated-rear-glass","31688224"]]);
        if(known.has(id))assert((await el("#partReferences").innerText()).includes(known.get(id)));
        assert.deepEqual(await positions("#partFuses"),fuses.filter(r=>r.examples.includes(id)).map(fuseKey));
        await shot(id+"-context");
        await pick("#partFuses summary");assert(await el("#partFuses .fuseRows").isVisible());
        await pick("#isolate");
        const isolated=await page.evaluate(ids=>p2Inspect(ids),part.owners);
        assert.equal(isolated.surfaceOwner,part.owners[0]);
        assert.equal(isolated.rendered,part.surfaces.length);
        assert.deepEqual(isolated.surfaces.map(m=>m.triangles),part.surfaces.map(i=>map.surfaces[i].triangles));
        assert.equal(isolated.visible,1);assert.equal(isolated.isolated.id,id);
        await pick("#turnRight");assert.notDeepEqual((await state()).camera,isolated.camera);
        await pick("#focusPart");
        await shot(id+"-only");
        await pick("#inContext");await pick("#back");
        assert.equal(await el("#search").inputValue(),q);
        if(!touch)assert(await el(example).evaluate(b=>b===document.activeElement));
      }
      // A repeated example must return to its actual slot, even when the
      // same cover is also linked to a different headlight fuse.
      await search("fuses");await el("#fuseBox").selectOption("hood");
      await el("#fuseSystem").selectOption("lighting");
      const origin='[data-fuse="hood:55"]', example=origin+' [data-example="headlights-headlamp-cover-l"]';
      await pick(origin+" summary");await pick(example);
      assert.equal((await state()).selected,"headlights-headlamp-cover-l");await pick("#back");
      assert.equal(await el("#fuseBox").inputValue(),"hood");
      assert.equal(await el("#fuseSystem").inputValue(),"lighting");
      assert(await el(example).isVisible());
      assert(await el(example).evaluate(b=>b===document.activeElement));
      await shot("back");
      for(const [id,code,brand] of [[mat,"31689535","Polestar Performance AB"],[usb,"32371568","Volvo Car Corporation"]]){
        for(const q of [id,code,code.slice(0,4)+"-"+code.slice(4)]){
          await search(q);
          assert.deepEqual(await positions("#fuseMatches"),[]);
          assert.deepEqual(await el("#results [data-id]").evaluateAll(a=>a.map(b=>b.dataset.id)),[id]);
        }
        await pick('#results [data-id="'+id+'"]');await pick("#partReferences summary");
        const info=await el("#partReferences").innerText();
        assert(info.includes(brand)&&info.includes(code)&&info.includes("Candidate"));
        const refs=parts.find(r=>r.component_id===id).references;
        const links=refs.flatMap(r=>r.sources.map(key=>sources[key][1]));
        assert(links.length>=2&&links.some(url=>url.startsWith("https://sweden-parts.pl/")));
        assert.deepEqual(await el("#partReferences a").evaluateAll(a=>a.map(link=>link.getAttribute("href"))),links);
        await pick("#isolate");assert.equal((await state()).isolated.id,id);
        await pick("#inContext");await pick("#back");
      }
      await search("rear USB");await pick("#filtersButton");
      await el("#category").selectOption("Centre console");await pick("[data-coverage=unknown]");await pick("#applyParts");
      assert.deepEqual(await positions("#fuseMatches"),[]);
      assert.equal(await el('#results [data-id^="centre-console-rear-usb-"]').count(),2);
      await page.goto(new URL("#parts?q=12V%20battery",url).href);await wait();
      assert(await el("#auxReference").isVisible());assert.equal((await state()).mode,"car");
      await pick("#viewTraction");assert.equal((await state()).mode,"battery");
      await pick("#packAux");assert(await el("#auxReference").isVisible());
      await page.goto(new URL("#battery",url).href);await wait();assert.equal((await state()).mode,"battery");
      await shot("pack");
      assert.deepEqual(errors,[]);
      console.log(label,fuses.length,"positions,",cases.length,"isolated examples and matching surfaces,",blocks.length,"block requests");
    }catch(e){
      console.error(label,errors);await shot("failed");throw e;
    }finally{await page.close();}
  }
}finally{await browser.close();}
