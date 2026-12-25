// Exercise a streamed factory20 build against its original exported parts.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {chromium} from "playwright";
import {recentChanges} from "./changes.mjs";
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
    await click("#changes summary");
    const latest=await el("#changes p").evaluateAll(a=>a.slice(0,-1).map(p=>p.outerHTML).join("\n"));
    assert.equal(latest,recentChanges());
    assert.equal(await el("#changes a").last().getAttribute("href"),"https://github.com/zouvier/polestar-2/blob/main/CHANGELOG.md");
    await shot("changes");await click("#changes summary");
    await click("#roadmap summary");
    for(const term of ["12 V","fuses","sensors","high-voltage","part numbers","diagrams"])assert((await el("#roadmap").innerText()).includes(term));
    await shot("plan");await click("#roadmap summary");
    await click("#notes");assert.match(await el("#about").innerText(),/high-voltage work/);await click("#close");
    await click("[data-tool=drawing]");assert(await el("#sheet svg").isVisible());await click("#closePaper");
    await click("[data-tool=parts]");
    const ids=()=>el("#results [data-id]").evaluateAll(a=>a.map(b=>b.dataset.id).sort());
    const counts=()=>el("[data-coverage]").evaluateAll(a=>Object.fromEntries(a.map(b=>
      [b.dataset.coverage,Number(b.querySelector("b").textContent.replaceAll(",",""))])));
    const expected=stock.partition(parts);
    assert.equal(new Set([...expected.known,...expected.candidate,...expected.unknown].map(r=>r.component_id)).size,parts.length);
    const totals=Object.fromEntries(Object.entries(expected).map(([k,rows])=>[k,rows.length]));
    assert.deepEqual(await counts(),totals);
    assert.equal((await ids()).length,35);
    await click("[data-coverage=unknown]");
    const firstPage=await ids();
    await click("#nextPage");
    assert((await ids()).every(id=>!stock.byId.has(id)&&!firstPage.includes(id)));
    await click("#previousPage");assert.deepEqual(await ids(),firstPage);
    await el("#pageRange").selectOption({index:Math.ceil(totals.unknown/35)-1});
    assert.equal((await ids()).length,(totals.unknown-1)%35+1);
    await find(seal,[seal]);assert.match(await el("#results").innerText(),/Not identified/);
    await click("#resetFilters");
    await click("#browseCategories");
    const guide=await el("#guideRows button").evaluateAll(rows=>rows.map(b=>
      [b.dataset.category,Number(b.querySelector("b").textContent.replaceAll(",","")),b.querySelector("small").textContent]));
    assert.equal(guide.length,new Set(parts.map(r=>r.class)).size);
    assert.equal(guide.reduce((sum,[,n])=>sum+n,0),parts.length);
    for(const [key,n,example] of guide){
      const items=parts.filter(r=>r.class===key);
      assert.equal(n,items.length);
      assert(items.some(r=>example.startsWith(r.component)));
    }
    await shot("guide");
    await el("#guideQuery").fill("windshield");
    const glass='[data-category="Greenhouse"]';
    assert.match(await el(glass).innerText(),/Windscreen/);
    if(label==="phone")await el(glass).tap();
    else{await el(glass).press("Enter");assert(await el("#category").evaluate(e=>document.activeElement===e));}
    assert.deepEqual(await ids(),parts.filter(r=>r.class==="Greenhouse").map(r=>r.component_id).sort());
    await find("windscreen",parts.filter(r=>r.class==="Greenhouse"&&r.assembly==="Windscreen").map(r=>r.component_id).sort());
    await click("[data-coverage=known]");
    assert.deepEqual(await ids(),[pane]);
    await find("3168 8222",[pane]);
    for(const term of ["Corroborated","OE reference","Eurocode","Glavista","Pacific Motors","Exact fit unverified"])
      assert((await el("#results").innerText()).includes(term));
    await shot("known");
    await click("#resetFilters");
    await click("[data-coverage=candidate]");
    assert.deepEqual(await ids(),expected.candidate.map(r=>r.component_id).sort());
    assert.match(await el("#results").innerText(),/MANN-FILTER/);
    await el("#category").selectOption("Front wheels");
    await find("3213 4984",caps.filter(id=>id.startsWith("front-")));
    assert.equal((await counts()).candidate,2);
    await shot("front-candidates");
    await find("31688222",[]);
    await click("#results .wide");
    assert.deepEqual(await ids(),[pane]);assert.deepEqual(await counts(),totals);
    await click("#resetFilters");
    await click("[data-coverage=kits]");
    assert.equal(await el("#results summary").count(),totals.kits);
    assert.deepEqual(await ids(),[]);
    await el("#results summary").first().click();
    assert.match(await el("#results").innerText(),/Polestar · US MY24/);
    await click("#resetFilters");
    assert.equal(await el("#search").inputValue(),"");
    assert.equal(await el("#category").inputValue(),"");
    assert.equal(await el("#assembly").inputValue(),"");
    assert.equal(await el("[data-coverage=all]").getAttribute("aria-pressed"),"true");
    assert.equal((await state()).loaded,0);
    assert.equal(blocks.length,1);
    const csv=await download("#refCSV");
    fs.writeFileSync(path.join(dest,label+".csv"),csv);
    for(const q of ["31688222","3168 8222","3168-8222","8849agacmvz","102705",pane])await find(q,[pane]);
    await find("32134984",caps);await shot("shared");
    await find("31689535",["centre-console-charging-mat"]);
    for(const [n,end] of [["32341467","Front"],["32341471","Rear"]]){
      await find(n,[]);assert.match(await el("#results").innerText(),new RegExp(end+" mudflap kit"));
    }
    await find("31688223",[]);assert.match(await el("#results").innerText(),/No matches/);
    await el("#category").selectOption("Bulkhead fittings");
    await click("[data-coverage=candidate]");
    await find("CUK29010",[filter]);await find("fp 29 010",[filter]);
    assert.equal(blocks.length,1);
    await click('[data-id="'+filter+'"]');
    assert.equal((await state()).selected,filter);assert.equal((await state()).accents,1);
    assert.match(await el("#partReferences").innerText(),/Candidate/);
    assert.equal(blocks.length,2);assert.equal((await state()).loaded,1);await shot("filter");
    await click("#isolate");assert.equal((await state()).visible,1);await click("#back");
    await click("#resetFilters");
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
