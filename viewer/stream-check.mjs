// Exercise a streamed factory20 build against its original exported parts.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {gunzipSync} from "node:zlib";
import {DoubleSide,Mesh,MeshBasicMaterial,Raycaster,Vector3} from "three";
import {previewGeometry,world} from "./geometry.js";
import {checkRearSeams} from "./rear-seam-check.mjs";
import {chromium} from "playwright";
import {recentChanges} from "./changes.mjs";
import {references,status,referenceCSV,normalize} from "./part-numbers.js";

// The side view looks through the narrow flare-to-door joint at the
// hinge post. Test the actual reduced meshes, not the full-detail source.
function checkPreviewSeams(html,block){
  const manifest=html.match(/<template id="b\d+"><!--(.*?)-->/)[1];
  const {layers}=JSON.parse(gunzipSync(Buffer.from(manifest,"base64")));
  const {preview}=JSON.parse(html.match(/id="groups">(.*?)<\/script>/)[1]);
  const bytes=gunzipSync(block);
  for(const side of ["l","r"]){
    const label=layers.exterior.find(r=>r.component_id==="markings-front-door-power-decal-"+side);
    assert(label&&preview.ranges[label.blob],"Missing door decal on "+side);
    assert.equal(preview.ranges[label.blob][2],label.i,"Keep the raised letters on the door");
    const id="aperture-supports-hinge-post-"+side;
    const post=layers.exterior.find(row=>row.component_id===id);
    assert(post&&preview.ranges[post.blob],"Missing preview backing at "+id);
    const geo=previewGeometry(post,bytes,preview.ranges[post.blob],preview.indexEncoding);
    const mesh=new Mesh(geo,new MeshBasicMaterial({side:DoubleSide}));
    const sign=side==="l"?-1:1;
    for(const x of [1354,1355,1356,1357,1358])for(const z of [330,340,350]){
      const ray=new Raycaster(world([x,sign*1000,z]),new Vector3(0,0,sign),0,1);
      assert(ray.intersectObject(mesh).length,`Unbacked ${side} joint at ${x}, ${z} mm`);
    }
    geo.dispose();
    mesh.material.dispose();

    // Check the packed pocket faces against their displayed vertex normals.
    const trim=layers.exterior.find(row=>row.component_id==="jambs-lamp-pocket-trim-"+side);
    assert(trim&&preview.ranges[trim.blob],"Missing lamp pocket on "+side);
    const pocket=previewGeometry(trim,bytes,preview.ranges[trim.blob],preview.indexEncoding);
    const {position,normal}=pocket.attributes,indices=pocket.index.array;
    assert(indices.length>0&&indices.length%3===0&&indices.length<trim.i,"Expected reduced lamp pocket on "+side);
    for(let i=0;i<indices.length;i+=3){
      const [a,b,c]=Array.from(indices.subarray(i,i+3),j=>new Vector3().fromBufferAttribute(position,j));
      const sum=new Vector3();
      for(let j=i;j<i+3;j++)sum.add(new Vector3().fromBufferAttribute(normal,indices[j]));
      assert(b.sub(a).cross(c.sub(a)).dot(sum)>0,`Invalid lamp pocket face ${i/3} on ${side}`);
    }
    pocket.dispose();
  }

  // Check both sides on the decoded display grid. The post sections
  // sample the 2.4 mm toe and the roof stations follow screen_return.
  for(const id of ["glazing-seals-windscreen-seal","panels-roof-leading-panel"]){
    const row=layers.exterior.find(r=>r.component_id===id);
    assert(row&&preview.ranges[row.blob],"Missing preview "+id);
    const geo=previewGeometry(row,bytes,preview.ranges[row.blob],preview.indexEncoding);
    const {position,normal}=geo.attributes,ix=geo.index.array;
    assert(ix.length>0&&ix.length%3===0&&ix.length<row.i/2,"Expected compact "+id);
    const mesh=new Mesh(geo,new MeshBasicMaterial({side:DoubleSide}));
    const rubber=row.role==="seal";
    const cuts=rubber?[[1350.0625,682.8125],[1400.0625,676.875],[1450.0625,671.0625],
      [1500.0625,665.25],[1550.0625,659.4375],[1600.0625,653.25],[1700.0625,639.5625],[1800.0625,623.4375]]
      :[[1931.4375,518.9375],[1937.1875,527.8125],[1921.5625,474.1875]];
    for(const sign of [-1,1])for(const [x,y] of cuts){
      const ray=new Raycaster(world([x,sign*y,1430]),new Vector3(0,-1,0),0,rubber ? .48 : .09);
      const hits=ray.intersectObject(mesh);
      assert(hits.length===2&&hits[1].distance-hits[0].distance>(rubber ? .002 : .0009),
        `Thin or missing ${id} at ${x}, ${sign*y} mm`);
    }
    for(let i=0;i<ix.length;i+=3){
      const [a,b,c]=Array.from(ix.subarray(i,i+3),j=>new Vector3().fromBufferAttribute(position,j));
      const sum=new Vector3();
      for(let j=i;j<i+3;j++)sum.add(new Vector3().fromBufferAttribute(normal,ix[j]));
      assert(b.sub(a).cross(c.sub(a)).dot(sum)>0,`Invalid ${id} face ${i/3}`);
    }
    geo.dispose();
    mesh.material.dispose();
  }

  checkRearSeams(parts,layers.exterior,preview,bytes);

  // Neither full-detail edge crosses these screen_post lines of sight.
  // A long chord at the corner can hit the glass or trim before the bead.
  for(const [id,hand,x,y,u,v,inside] of [
    ["greenhouse-windscreen",1,1020.529,687.190,.8,0,-1],
    ["greenhouse-windscreen",-1,1020.529,687.190,.8,0,-1],
    ["glazing-seals-a-pillar-applique-l",-1,1957.7834992,608.3098399,-.8,.25,1]
  ]){
    const row=layers.exterior.find(r=>r.component_id===id);
    assert(row&&preview.ranges[row.blob],"Missing preview "+id);
    const geo=previewGeometry(row,bytes,preview.ranges[row.blob],preview.indexEncoding);
    const mesh=new Mesh(geo,new MeshBasicMaterial({side:DoubleSide}));
    // A parallel ray 1/16 mm inside the same edge must still hit both faces.
    for(const offset of [0,inside/16]){
      const at=z=>world([x-u*(z-1378),hand*(y+offset-v*(z-1378)),z]);
      const start=at(1450),dir=at(950).sub(start),far=dir.length();
      const ray=new Raycaster(start,dir.normalize(),0,far);
      assert.equal(ray.intersectObject(mesh).length,offset ? 2 : 0,
        (offset ? "Missing screen edge at " : "False screen mask at ")+id);
    }
    geo.dispose();
    mesh.material.dispose();
  }
}

const [url,root="out/P2-v2",dest="output/playwright/stream"]=process.argv.slice(2);
assert(url,"Pass the streamed site URL");
fs.mkdirSync(dest,{recursive:true});
const parts=JSON.parse(fs.readFileSync(path.join(root,"reports/parts.json"))).components;
const stock=references("factory20"),pane="greenhouse-windscreen",filter="bulkhead-fittings-climate-air-filter";
const seal="glazing-seals-plus-panoramic-glass-seal";
assert(!stock.byId.has(seal),"Choose an unnumbered seal for the unknown filter");
const caps=parts.filter(r=>r.component_id.includes("-centre-cap-")).map(r=>r.component_id).sort();
assert.equal(caps.length,4);
assert(caps.every(id=>!references("square20").byId.has(id)));
for(const r of parts){
  const group=stock.byId.get(r.component_id);
  // A component can have several references with different confidence levels.
  // Check the built catalogue against every row exported by the native model.
  assert.deepEqual(r.references,group?.references??[],r.component_id);
  assert.equal(r.oe_manufacturer_status,status(group),r.component_id);
  assert.equal(r.fit_verified,false,r.component_id);
}
// Replay every published number and alias on every wheel setup, including
// codes shared across positions. A set must never identify its child meshes.
for(const wheel of JSON.parse(fs.readFileSync(path.join(root,"reports/wheels.json")))){
  const refs=references(wheel.id),byNumber=new Map();
  for(const [id,group] of stock.byId){
    if(group.wheel&&group.wheel!==wheel.id){assert(!refs.byId.has(id));continue;}
    for(const ref of group.references)for(const code of [ref.number,...ref.aliases||[]]){
      const key=normalize(code);
      if(!byNumber.has(key))byNumber.set(key,new Set());
      byNumber.get(key).add(id);
    }
  }
  for(const [key,matches] of byNumber){
    const query=refs.search(key.toLowerCase());
    assert.deepEqual(new Set(parts.filter(query.accepts).map(r=>r.component_id)),matches,wheel.id+" "+key);
    assert.equal(query.kits.length+query.standalone.length,0);
  }
  const separate=refs.partition([]);
  for(const key of ["kits","standalone"])for(const item of separate[key]){
    for(const ref of item.references)for(const code of [ref.number,...ref.aliases||[]]){
      const query=refs.search(code);
      assert(query[key].includes(item),code);
      assert.equal(query.kits.length+query.standalone.length,1,code);
      assert(!parts.some(query.accepts),code);
    }
  }
}
const browser=await chromium.launch({channel:"chrome",headless:true});
try{
 for(const [label,width,height] of [["desktop",1440,900],["phone",390,844]]){
  const page=await browser.newPage({viewport:{width,height},isMobile:label==="phone",hasTouch:label==="phone"});
  const errors=[],blocks=[];
  page.on("pageerror",e=>errors.push(e.message));
  page.on("console",e=>{if(e.type()==="error")errors.push(e.text());});
  page.on("request",r=>{if(r.url().includes("/blocks/"))blocks.push(r.url());});
  // A cached download can still hide thousands of repeated decompressions.
  await page.addInitScript(()=>{
    window.work={inflates:0,overlays:0};
    window.DecompressionStream=new Proxy(DecompressionStream,{construct(target,args){
      ++work.inflates;return Reflect.construct(target,args);
    }});
    new MutationObserver(changes=>{
      for(const {target} of changes)if(target.id==="loading"&&!target.hidden)++work.overlays;
    }).observe(document,{subtree:true,attributes:true,attributeFilter:["hidden"]});
  });
  const work=async()=>({blocks:blocks.length,...await page.evaluate(()=>window.work)});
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
    const [block,entry]=await Promise.all([
      page.waitForResponse(r=>r.url().includes("/blocks/")),
      page.goto(url,{waitUntil:"domcontentloaded"})
    ]);
    await wait();
    const first=await state();
    assert(first.preview&&first.loaded===0&&first.visible<first.components&&first.components===parts.length);
    assert.equal(blocks.length,1);
    checkPreviewSeams(await entry.text(),await block.body());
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
    assert.equal(new Set([...expected.known,...expected.candidate,...expected.possible,...expected.unknown].map(r=>r.component_id)).size,parts.length);
    const totals=Object.fromEntries(Object.entries(expected).map(([k,rows])=>[k,rows.length]));
    totals.separate=totals.kits+totals.standalone;
    totals.numbered=totals.known+totals.candidate+totals.possible+totals.separate;
    delete totals.kits;delete totals.standalone;
    const filters=async (key,category)=>{
      await click("#filtersButton");
      if(category!==undefined)await el("#category").selectOption(category);
      if(key)await click("[data-coverage="+key+"]");
      await click("#applyParts");
    };
    const reset=async()=>{
      await el("#search").fill("");await click("#filtersButton");await click("#resetFilters");
    };
    assert.deepEqual(await counts(),totals);
    assert.equal((await ids()).length,0);
    const areas=await el("#areaTiles button").evaluateAll(rows=>rows.map(b=>b.dataset.area));
    assert(areas.includes("glass"));await shot("areas");
    const guide=[];
    for(const area of areas){
      await click('[data-area="'+area+'"]');
      guide.push(...await el("#guideRows button").evaluateAll(rows=>rows.map(b=>
        [b.dataset.category,Number(b.querySelector("b").textContent.replaceAll(",","")),b.querySelector("small").textContent])));
      await click("#browseBack");
    }
    assert.equal(guide.length,new Set(parts.map(r=>r.class)).size);
    assert.equal(new Set(guide.map(r=>r[0])).size,guide.length);
    assert.equal(guide.reduce((sum,[,n])=>sum+n,0),parts.length);
    for(const [key,n,example] of guide){
      const items=parts.filter(r=>r.class===key);
      assert.equal(n,items.length);assert(items.some(r=>example.startsWith(r.component)));
    }
    for(const from of ["areas","assemblies"]){
      await click("[data-browse="+from+"]");await click("[data-browse=all]");
      assert.deepEqual(await ids(),parts.map(r=>r.component_id).sort());
      assert(!await el("#categoryGuide").isVisible()&&!await el("#areaHome").isVisible());
      assert(await el("#results button").first().evaluate(b=>{
        const panel=document.getElementById("scroll").getBoundingClientRect(),row=b.getBoundingClientRect();
        return row.top>=panel.top&&row.bottom<=panel.bottom;
      }));
    }
    for(const [query,target] of [
      ["front right door","panels-front-door-r"],["Front door · Left","panels-front-door-l"],["windshield",pane],
      ["A-pillar appliqué right","glazing-seals-a-pillar-applique-r"],["windshield trim left","glazing-seals-a-pillar-applique-l"],
      ["right mirror","mirrors-reflector-r"],["front right wheel","front-wheels-front-performance-rim-r"],
      ["steering wheel","cockpit-steering-rim"],["phone charging pad","centre-console-charging-mat"]
    ]){
      await el("#search").fill(query);
      assert.equal(await el("#results [data-id]").first().getAttribute("data-id"),target,query);
    }
    await el("#search").fill("");
    await click("[data-browse=assemblies]");await el("#search").fill("front right door");
    assert.equal(await el("#guideRows button").first().getAttribute("data-assembly"),"front-door-r");
    await el("#search").fill("");await click("[data-browse=all]");
    await filters("unknown");
    assert.deepEqual(await ids(),expected.unknown.map(r=>r.component_id).sort());
    assert.equal(await el("#partPages").count(),0);
    const last=el("#results [data-id]").last();
    await last.evaluate(b=>b.scrollIntoView({block:"end"}));
    await el("#partsTop").waitFor();
    assert(await last.evaluate(b=>b.getBoundingClientRect().top>=document.getElementById("findParts").getBoundingClientRect().bottom));
    await shot("scroll-end");
    if(label==="phone")await el("#partsTop").tap();else await el("#partsTop").press("Enter");
    assert.equal(await el("#scroll").evaluate(p=>p.scrollTop),0);
    await find(seal,[seal]);await reset();
    await click("[data-area=glass]");await shot("guide");
    const glass='[data-category="Greenhouse"]';
    assert.match(await el(glass).innerText(),/Windscreen/);
    if(label==="phone")await el(glass).tap();
    else{await el(glass).press("Enter");assert(await el("#search").evaluate(e=>document.activeElement===e));}
    assert.deepEqual(await ids(),parts.filter(r=>r.class==="Greenhouse").map(r=>r.component_id).sort());
    await find("windscreen",parts.filter(r=>r.class==="Greenhouse"&&r.assembly==="Windscreen").map(r=>r.component_id).sort());
    await filters("known");assert.deepEqual(await ids(),[pane]);
    await find("3168 8222",[pane]);assert.match(await el("#results").innerText(),/Documented/);
    await shot("known");await reset();
    await click("[data-browse=assemblies]");
    assert.equal(await el("[data-assembly]").count(),new Set(parts.map(r=>r.assembly_id)).size);
    await click('[data-assembly="front-door-r"]');
    assert.deepEqual(await ids(),parts.filter(p=>p.assembly_id==="front-door-r").map(p=>p.component_id).sort());
    await reset();await filters("candidate");
    assert.deepEqual(await ids(),expected.candidate.map(r=>r.component_id).sort());
    await filters("candidate","Front wheels");
    await find("3213 4984",caps.filter(id=>id.startsWith("front-")));
    assert.equal((await counts()).candidate,2);
    await shot("front-candidates");
    await find("31688222",[]);await click("#results .wide");
    assert.deepEqual(await ids(),[pane]);assert.equal((await counts()).all,1);
    await reset();
    const numbers=el("[data-browse=numbered]");
    assert.equal(await numbers.innerText(),"Part numbers");
    if(label==="phone")await numbers.tap();else await numbers.press("Enter");
    assert.equal(await numbers.getAttribute("aria-pressed"),"true");
    const referenced=[...expected.known,...expected.candidate,...expected.possible].map(r=>r.component_id).sort();
    assert.deepEqual(await ids(),referenced);
    assert.equal(await el("#results summary").count(),totals.separate);
    assert.equal(await el("#results button.result[data-status=possible]").count(),totals.possible);
    assert(await el("#possibleNote").isVisible());
    await shot("numbers");
    await click("#jumpRefs");
    assert(await el("#results summary").first().evaluate(e=>{
      const r=e.getBoundingClientRect(),p=document.getElementById("scroll").getBoundingClientRect();
      return r.top>=p.top&&r.bottom<=p.bottom;
    }));
    await click("#partsTop");
    await find("3601 1990",[]);
    assert.equal(await el("#results summary code").innerText(),"36011990");
    await click("#results summary");
    await el("#results details[open] a").first().waitFor();
    assert.match(await el("#results").innerText(),/318855.*419918/);
    await find("32336798",[]);
    assert.match(await el("#results summary").innerText(),/Possible match/);
    assert(await el("#possibleNote").isVisible());
    assert.equal(await el("#results a").count(),0);
    await click("#results summary");
    await el("#results details[open] a").first().waitFor();
    assert.match(await el("#results").innerText(),/exchange listing.*Exact fit unverified/);
    await shot("exchange");
    await find("32324575",[]);
    assert.equal(await el("#results summary code").innerText(),"32324575");
    await find("TCAM 32364072",[]);
    assert.equal(await el("#results summary code").innerText(),"32364072");
    for(const [q,code] of [["board for 3238 6674","32386672"],["32386674","32386674"]]){
      await find(q,[]);
      assert.equal(await el("#results summary code").innerText(),code);
    }
    await find("windshield 3168 8222",[pane]);
    await find("3213 4984 left",caps.filter(id=>id.endsWith("-l")));
    await find("9C93921",[]);
    await find("31681837 right",[]);
    await find("front knuckle right",["suspension-front-upright-r"]);
    assert.equal(await numbers.getAttribute("aria-pressed"),"true");
    await el("#search").fill("");await filters("possible");
    assert.deepEqual(await ids(),expected.possible.map(r=>r.component_id).sort());
    assert.match(await el("#results").innerText(),/Possible match/);
    await page.goto(new URL("#parts?status=numbered",url).href);
    await el('[data-browse="numbered"][aria-pressed=true]').waitFor();
    assert.deepEqual(await ids(),referenced);
    await reset();await click("#findKits");
    assert.equal(await el("#results summary").count(),totals.separate);
    await click("[data-scope=kits]");
    assert.equal(await el("#results summary").count(),expected.kits.length);
    assert.deepEqual(await ids(),[]);
    await el("#results summary").first().click();
    await el("#results details[open] a").first().waitFor();
    assert.match(await el("#results").innerText(),/Polestar · US MY24/);
    await click("[data-scope=standalone]");
    assert.deepEqual(await ids(),[]);
    const rowsSeen=await el('#results [data-kind=unit] summary code').allTextContents();
    assert.deepEqual(rowsSeen,expected.standalone.map(g=>g.references[0].number));
    await find("3236-1036",[]);
    await click("#results summary");
    await el("#results details[open] a").first().waitFor();
    assert.match(await el("#results").innerText(),/Hardware ID/);
    assert.match(await el("#results").innerText(),/32361035/);
    await shot("unit");
    await click("[data-scope=kits]");
    assert.match(await el("#results").innerText(),/No matches/);
    await click("[data-scope=both]");
    assert.equal(await el("#results summary").count(),1);
    await el("#search").fill("");
    await shot("units");
    // Old kit links and filtered unit links must keep the expected scope on hash changes.
    for(const [filter,kind] of [["kits","kit"],["standalone","unit"],["separate",""]]){
      await page.goto(new URL("#parts?status="+filter,url).href);
      const scope=kind?filter:"both";
      await el('[data-scope="'+scope+'"][aria-pressed=true]').waitFor();
      const result=await el("#results details").evaluateAll(a=>a.map(d=>d.dataset.kind));
      assert.equal(result.length,kind?expected[filter].length:totals.separate);
      if(kind)assert(result.every(v=>v===kind));
      assert.equal(await el("#category").isDisabled(),true);
      assert.deepEqual(await ids(),[]);
    }
    await page.goto(new URL("#parts?q=3232%204575",url).href);
    await el('#results details[data-kind="unit"] summary').waitFor();
    assert.deepEqual(await ids(),[]);
    assert.equal(await el("#results summary code").innerText(),"32324575");
    assert.match(await el("#results").innerText(),/Onboard charger/);
    await reset();assert.deepEqual(await counts(),totals);
    for(const id of ["search","category","assembly"])assert.equal(await el("#"+id).inputValue(),"");
    assert.equal(await el("[data-coverage=all]").getAttribute("aria-pressed"),"true");
    assert.equal((await state()).loaded,0);assert.equal(blocks.length,1);
    const csv=await download("#refCSV");
    fs.writeFileSync(path.join(dest,label+".csv"),csv);
    // The viewer groups the catalogue by geometry layer, the assembly report by build order.
    const rows=value=>value.toString().trimEnd().split("\r\n").sort();
    assert.deepEqual(rows(csv),rows(referenceCSV(parts,stock,"factory20")));
    for(const q of ["31688222","3168 8222","3168-8222","8849agacmvz","102705",pane])await find(q,[pane]);
    await find("32134984",caps);await shot("shared");
    assert(await el("#results button").last().evaluate(e=>e.getBoundingClientRect().bottom<=document.getElementById("scroll").getBoundingClientRect().bottom));
    await find("31689535",["centre-console-charging-mat"]);
    for(const [n,end] of [["32341467","Front"],["32341471","Rear"]]){
      await find(n,[]);assert.match(await el("#results").innerText(),new RegExp(end+" mudflap kit"));
    }
    for(const code of ["32334072","32364072","323 610 35","32395039","36013415"]){
      await find(code,[]);
      assert.equal(await el("#results summary").count(),1);
      assert.equal(await el("#results summary code").innerText(),normalize(code));
    }
    await find("32398278",[]);assert.match(await el("#results").innerText(),/No matches/);
    await find("31688223",[]);assert.match(await el("#results").innerText(),/No matches/);
    await filters("candidate","Bulkhead fittings");
    await find("CUK29010",[filter]);await find("fp 29 010",[filter]);
    assert.equal(blocks.length,1);
    await click('[data-id="'+filter+'"]');
    assert.equal((await state()).selected,filter);assert.equal((await state()).accents,1);
    assert.match(await el("#partReferences").innerText(),/Candidate/);
    assert.equal(blocks.length,2);assert.equal((await state()).loaded,1);await shot("filter");
    await click("#isolate");assert.equal((await state()).visible,1);await click("#back");
    await reset();
    await find(seal,[seal]);await click('[data-id="'+seal+'"]');
    assert.match(await el("#partReferences").innerText(),/Not identified/);await click("#back");
    await find("windscreen frit",["glazing-seals-windscreen-frit"]);
    await find("3168 8222",[pane]);await click('[data-id="'+pane+'"]');
    assert.equal((await state()).selected,pane);
    await click("#partReferences summary");
    const detail=await el("#partReferences").innerText();
    for(const term of ["OE reference","3168 8222","Eurocode","8849AGACMVZ","Exact fit unverified","Pacific Motors"])assert(detail.includes(term));
    await click("#partReferences summary");await shot("pane");
    await click("#isolateAssembly");assert.equal((await state()).visible,parts.filter(p=>p.assembly==="Windscreen").length);
    assert.equal(await el("#isolateAssembly").getAttribute("aria-pressed"),"true");
    await click("#inContext");assert.equal((await state()).isolated,null);
    assert.equal(await el("#inContext").getAttribute("aria-pressed"),"true");
    await click("#isolate");assert.equal(await el("#isolate").getAttribute("aria-pressed"),"true");
    assert.equal((await state()).visible,1);assert(!(await state()).preview);
    assert.match(await el(".downloads .warning").innerText(),/No commercial use/);
    const bytes=await download("#export");
    assert(bytes.equals(fs.readFileSync(path.join(root,parts.find(r=>r.component_id===pane).stl))));
    await click("#back");
    const covers=["l","r"].map(side=>"glazing-seals-a-pillar-applique-"+side);
    await find("windshield trim",covers);
    for(const id of covers){
      const cover=parts.find(r=>r.component_id===id);
      assert(!cover.motion_track);
      await click('[data-id="'+id+'"]');
      const picked=await state();
      const lateral=picked.camera[1]-picked.target[1];
      assert(id.endsWith("-l")?lateral<0:lateral>0,"Wrong viewing side for "+id);
      assert.match(await el("#partAssembly").innerText(),/roof rail/i);
      await click("#isolate");
      assert.equal((await state()).visible,1);
      assert.equal((await state()).selected,id);
      assert((await download("#export")).equals(fs.readFileSync(path.join(root,cover.stl))),id);
      await click("#inContext");await click("#back");
    }
    const screws=parts.filter(p=>p.component_id.includes("upright-register-")).map(p=>p.component_id).sort();
    assert.equal(screws.length,16);
    await find("30746608 right",screws.filter(id=>id.endsWith("-r")));
    await find("3074 6608",screws);
    const screw=screws.at(-1);
    await click('[data-id="'+screw+'"]');
    assert.equal((await state()).selected,screw);assert.equal((await state()).accents,1);
    assert.match(await el("#partReferences").innerText(),/30746608/);
    await click("#isolate");assert.equal((await state()).visible,1);
    assert((await download("#export")).equals(fs.readFileSync(path.join(root,parts.find(p=>p.component_id===screw).stl))));
    await shot("bearing");await click("#inContext");await click("#back");
    await reset();await click("[data-browse=numbered]");
    await find("32246372 left",["suspension-rear-lower-spring-arm-l"]);
    assert.match(await el("#results .refLabel").innerText(),/32246372/);
    await click("#results [data-id]");
    assert.equal(await el("#partReferences .numberLine code").innerText(),"32246372");
    assert.match(await el("#partReferences .numberLine button").getAttribute("aria-label"),/32246372/);
    await click("#back");
    await find("3074 6608",screws);
    await click('#results [data-id="'+screws[0]+'"]');
    assert.match(await el("#partReferences .numberLine").innerText(),/Possible match/);
    assert.match(await el("#partReferences .matchNote").innerText(),/16 positions.*Exact fit unverified/);
    assert(!await el("#partReferences details").evaluate(e=>e.open));
    assert(await el("#partReferences .matchNote").evaluate(n=>
      n.getBoundingClientRect().top<document.querySelector("#scroll").getBoundingClientRect().bottom));
    await shot("possible");await click("#back");
    assert.equal(await numbers.getAttribute("aria-pressed"),"true");
    // Jump well past the old cutoff, open a row, then return to its exact place.
    await reset();await click("[data-browse=all]");
    const middle=el("#results [data-id]").nth(Math.floor(parts.length/2));
    const before=await middle.evaluate(b=>{
      b.scrollIntoView({block:"center"});
      return {id:b.dataset.id,top:b.getBoundingClientRect().top};
    });
    if(label==="phone")await middle.tap();else await middle.press("Enter");
    await wait();assert.equal((await state()).selected,before.id);
    if(label==="phone")await el("#back").tap();else await el("#back").press("Enter");
    await wait();
    assert.equal(await middle.evaluate(b=>b===document.activeElement),true);
    assert(Math.abs(await middle.evaluate(b=>b.getBoundingClientRect().top)-before.top)<1.1);
    await shot("scroll-return");
    const door="panels-front-door-l";
    await find(door,[door]);await click('[data-id="'+door+'"]');
    await click("#isolateAssembly");
    const count=(await state()).visible;
    assert(count>64);
    const assembly=await work();
    await click("#inContext");await click("#isolateAssembly");
    assert.equal((await state()).visible,count);
    assert.deepEqual(await work(),assembly,"Rebuilt the same door assembly");
    await click("#inContext");await click("#back");
    await find("32134984",caps);await click('[data-id="'+caps[1]+'"]');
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
    if(process.argv.includes("--motion")){
      await click("[data-tool=motion]");
      const move=async open=>{
        await click('[data-opening="front-door-l"]');
        await page.waitForFunction(()=>!p2Inspect().animation);
        await wait();
        const end=await page.evaluate(ids=>p2Inspect(ids),[door,...covers]);
        assert.equal(end.channels["front-door-l"],open?67:0);
        assert.equal(end.preview,!open);
        assert.equal(end.matrices[door].length,16);
        return [end.camera,end.target,end.matrices[door],...covers.map(id=>end.matrices[id])];
      };
      const open=await move(true),warm=await work(),shut=await move(false);
      assert.notDeepEqual(open[2],shut[2]);
      for(const matrix of open.slice(3))assert.equal(matrix.length,16);
      assert.deepEqual(open.slice(3),shut.slice(3),"The fixed pillars moved with the door");
      assert.deepEqual(await move(true),open);
      assert.deepEqual(await move(false),shut);
      assert.deepEqual(await work(),warm,"Repeated motion reloaded geometry or displayed progress");
    }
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
 if(process.argv.includes("--motion")&&["localhost","127.0.0.1"].includes(new URL(url).hostname)){
   // Only inject a failure on loopback. A missing block must stop the other
   // workers and must never send the preview through an exact motion.
   const page=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true});
   const errors=[];
   page.on("pageerror",e=>errors.push(e.message));
   try{
     await page.goto(url,{waitUntil:"domcontentloaded"});
     await page.waitForSelector("#stage[data-busy=false]");
     await page.locator("[data-tool=motion]").tap();
     const fail=async selector=>{
       await page.route("**/blocks/*.bin",route=>route.fulfill({status:503}),{times:1});
       await page.locator(selector).tap();
       await page.waitForSelector("#stage[data-busy=error]");
       assert.match(await page.locator("#progress").textContent(),/Geometry group unavailable/);
     };
     await fail('[data-opening="front-door-l"]');
     await page.waitForFunction(()=>!p2Inspect().animation&&p2Inspect().loaded===0);
     const result=await page.evaluate(()=>p2Inspect());
     assert(result.preview);
     assert.equal(result.channels["front-door-l"],0);
     await page.locator("#closeTool").tap();
     await fail("#quickView");
     assert(await page.locator("#quickView").isVisible());
     assert(!await page.locator("#full").isChecked());
     await page.locator("[data-tool=parts]").tap();
     await page.locator("#search").fill("panels-front-door-l");
     await page.locator('[data-id="panels-front-door-l"]').tap();
     await page.waitForSelector("#stage[data-busy=false]");
     await page.locator("#isolate").tap();
     await page.waitForFunction(()=>p2Inspect().visible===1);
     await fail("#isolateAssembly");
     assert.equal(await page.locator("#isolate").getAttribute("aria-pressed"),"true");
     assert.equal(await page.locator("#isolateAssembly").getAttribute("aria-pressed"),"false");
     assert.equal(await page.evaluate(()=>p2Inspect().isolated.field),"component_id");
     await page.locator("#isolateAssembly").tap();
     await page.waitForFunction(()=>p2Inspect().visible>64);
     assert.equal(await page.locator("#isolateAssembly").getAttribute("aria-pressed"),"true");
     assert.deepEqual(errors,[]);
     console.log("Failed loads leave motion stopped and controls ready to retry");
   }finally{await page.close();}
 }
}finally{await browser.close();}
