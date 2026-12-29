// Exercise the actual standalone file in a fresh offline browser context.
// Use the installed project directory and keep all evidence outside the checked set.
import { chromium } from "playwright";
import { createHash } from "node:crypto";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const dir=path.dirname(fileURLToPath(import.meta.url));
const root=path.resolve(process.argv[2]||path.join(dir,"../out/P2-v2"));
const output=path.resolve(process.argv[3]||path.join(dir,"../output/v2/playwright"));
fs.mkdirSync(output,{recursive:true});
const read=f=>fs.readFileSync(path.join(root,f));
const sha=b=>createHash("sha256").update(b).digest("hex");
const report=k=>JSON.parse(read("reports/"+k+".json"));
// The browser print dialog exports the single visible sheet. Protect
// the full engineering drawing set from accidental replacement by a test.
const book=path.join(root,"dimensions.pdf");
const bookDigest=fs.existsSync(book)?sha(fs.readFileSync(book)):null;
const {channels,tracks,fold_limits,requires_open,visor_limits=[]}=report("motion");
const {components:parts,installed_solid_count,project_map_sha256}=report("parts");
const inputs=JSON.parse(read("viewer-inputs.json"));
const scene=read("project-map.json");
assert.equal(sha(scene),project_map_sha256);
const map=JSON.parse(scene);
const owners=parts.filter(p=>p.individual_stl);
assert.equal(owners.length,installed_solid_count);
assert.equal(Object.keys(inputs.parts).length,owners.length);
for(const p of parts){
  const id=p.component_id;
  assert.deepEqual(map.parts[id].owners,[p.shared_owner||id]);
  assert.equal(!!inputs.parts[id],p.individual_stl,id);
  if(p.individual_stl)assert.equal(inputs.parts[id].file,p.stl,id);
}
const wheels=report("wheels"),stock=report("dimensions").wheels.id;
const gauges=["door-right","hood-right"].filter(k=>fs.existsSync(path.join(root,"gauges",k,"profile.json")));
const door=parts.find(r=>r.motion_track==="front-door-l"&&r.role==="skin");
const withThigh=parts.some(p=>p.component_id.startsWith("front-seats-thigh-"));
const hasFold=parts.some(p=>p.component_id.startsWith("mirrors-mirror-rotor-sleeve-"));
assert(door&&Object.keys(channels).length===(withThigh?21:19)+(hasFold?2:0)+(channels['usb-inner']?2:0)+(channels.divider?1:0)+2*visor_limits.length);
if(hasFold)for(const side of ["l","r"]){
  const id="mirror-"+side;
  assert.equal(channels[id].parent,"front-door-"+side);
  for(const k of ["housing","reflector","indicator","lower-shroud","mirror-rotor-sleeve"])
    assert.equal(parts.find(p=>p.component_id==="mirrors-"+k+"-"+side)?.motion_track,id);
  for(const k of ["underside-optic","pedestal","mirror-swivel","mirror-journal"])
    assert.equal(parts.find(p=>p.component_id==="mirrors-"+k+"-"+side)?.motion_track,"front-door-"+side);
}
if(withThigh)for(const side of ["l","r"]){
  const id="thigh-"+side;
  assert.equal(channels[id].parent,"front-seat-"+side);
  const names=["cushion","cushion-core","pull","catch","carrier","inner-blade","outer-blade"];
  if(parts.some(p=>p.component_id.startsWith("front-seats-thigh-cushion-apron-")))names.push("cushion-apron");
  assert.deepEqual(parts.filter(p=>p.motion_track===id).map(p=>p.component_id).sort(),
    names.map(n=>"front-seats-thigh-"+n+"-"+side).sort());
  assert.deepEqual(tracks[id][100].mm,[-48,0,0]);
}
const samples=Object.keys(tracks).map(key=>{
  const r=owners.find(p=>p.motion_track===key);
  assert(r,"No component assigned to "+key);return r;
});
const ids=samples.map(r=>r.component_id);
const html=pathToFileURL(path.join(root,"Open model.html")).href;
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({channel:executablePath?undefined:"chrome",executablePath,headless:true,
  args:["--enable-gpu","--disable-background-networking","--num-raster-threads=1"]});
const checks={browser:browser.version(),network:"offline",html_sha256:sha(read("Open model.html")),pages:[]};
const xyz=(a,b)=>Math.hypot(...a.map((v,i)=>v-b[i]));
function assertPose(state,records=samples){
  // Independent source-axis point rotation. Check each basis vector and
  // translation, including parent-child composition and both spread terms.
  function transform(key,p,values=state.channels){
    if(!key)return p;
    const control=key.split("/")[0];
    const {q,mm}=tracks[key][values[control]];
    const cross=(u,v)=>[0,1,2].map(i=>u[(i+1)%3]*v[(i+2)%3]-u[(i+2)%3]*v[(i+1)%3]);
    const a=cross(q,p),b=cross(q,a);
    return transform(channels[control].parent,p.map((v,i)=>v+2*(q[3]*a[i]+b[i])+mm[i]),values);
  }
  let worst=0;
  for(const r of records){
    const m=state.matrices[r.component_id];assert(m,r.component_id);
    // Remove the parked track displacement from the installed translation.
    // Linkages move as a set in vehicle axes. Mirror fittings rotate with the door.
    const [tx,tz,ny]=map.parts[r.component_id].translation;
    const rest=transform(r.motion_track,[0,0,0],map.parked);
    const offset=[tx,-ny,tz].map((v,i)=>1000*v-rest[i]);
    const local=r.class==="Mirrors";
    for(const p of [[0,0,0],[1000,0,0],[0,1000,0],[0,0,1000]]){
      const point=local?p.map((v,i)=>v+offset[i]):p;
      const goal=transform(r.motion_track,point).map((v,i)=>v+(local?0:offset[i])+
        (state.explode*r.explode_mm[i]+state.stack*r.stack_mm[i])/100);
      const [x,y,z]=p;
      const result=[0,1,2].map(i=>m[i]*x+m[i+4]*z-m[i+8]*y+m[i+12]*1000);
      const err=xyz([result[0],-result[2],result[1]],goal);
      assert(err<1e-7,r.motion_track+" matrix mismatch "+err);worst=Math.max(worst,err);
    }
  }
  return worst;
}
async function run(viewport,mobile=false){
  const label=mobile?"phone":"desktop";
  const page=await browser.newPage({viewport,isMobile:mobile,hasTouch:mobile,deviceScaleFactor:mobile?2:1,acceptDownloads:false});
  page.setDefaultTimeout(30000);
  const context=page.context(),errors=[],network=[],screenshots=[];
  const started=Date.now();
  const info={label,viewport};
  page.on("pageerror",e=>errors.push(e.message.slice(0,400)));
  page.on("console",m=>{if(m.type()==="error")errors.push(m.text().slice(0,400));});
  page.on("request",r=>{if(!r.url().startsWith("file:")&&!r.url().startsWith("blob:")&&!r.url().startsWith("data:"))network.push(r.url().slice(0,100));});
  await context.setOffline(true);
  await page.addInitScript(()=>{
    const contexts=new Set();
    const f=HTMLCanvasElement.prototype.getContext;
    HTMLCanvasElement.prototype.getContext=function(name,...args){
      const result=f.call(this,name,...args);
      if(result&&name.includes("webgl"))contexts.add(result);
      return result;
    };
    window.contextCount=()=>contexts.size;
  });
  const el=k=>page.locator("#"+k);
  const state=(keys=[])=>page.evaluate(keys=>window.p2Inspect(keys),keys);
  const snap=async name=>{
    await page.evaluate(()=>Promise.all(document.getAnimations().filter(a=>a.playState==="running"&&a.effect.getTiming().iterations!==Infinity).map(a=>a.finished.catch(()=>{}))));
    const file=label+"-"+name+".png";
    const data=await page.screenshot({path:path.join(output,file),scale:"css"});
    screenshots.push({file,sha256:sha(data)});
  };
  const wait=async()=>{
    await page.waitForFunction(()=>document.querySelector("#stage").dataset.busy!=="true");
    assert.deepEqual(errors,[]);
    assert.equal(await el("stage").getAttribute("data-busy"),"false");
    await page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(()=>r()))));
  };
  const press=async selector=>{
    const item=page.locator(selector);
    if(mobile)await item.tap();else await item.click();
    await wait();
  };
  const click=id=>press("#"+id);
  const tool=k=>press('[data-tool="'+k+'"]');
  const mode=k=>press('[data-mode="'+k+'"]');
  const view=k=>press('[data-view="'+k+'"]');
  const axis=k=>press('[data-axis="'+k+'"]');
  const set=async(k,v)=>{await el(k).fill(String(v));await wait();};
  const choose=async(k,v)=>{await el(k).selectOption(v);await wait();};
  const tap=async(x,y)=>{
    const r=await el("car").boundingBox();
    const p=[r.x+x*r.width,r.y+y*r.height];
    if(mobile)await page.touchscreen.tap(...p);else await page.mouse.click(...p);
    await wait();
  };
  const width=async()=>{
    const bad=await page.evaluate(()=>{
      const issues=[];
      if(document.documentElement.scrollWidth>window.innerWidth+1)issues.push("page overflow");
      const scroll=document.querySelector("#scroll");
      if(scroll.scrollWidth>scroll.clientWidth+2)issues.push("panel overflow");
      for(const elem of document.querySelectorAll("#bar,footer,aside,#flags,#reveal,#rail,#tools button,#bar button,#drawer button,#drawer input,#drawer select,.paperbar button")){
        const r=elem.getBoundingClientRect();
        if(r.width&&(r.left<-.5||r.right>innerWidth+.5||(!elem.closest("aside")&&(r.top<-.5||r.bottom>innerHeight+.5))))issues.push(elem.id||elem.dataset.tool);
      }
      return issues;
    });
    assert.deepEqual(bad,[],label+" clipped controls "+bad);
  };
  try{
    await page.goto(html,{waitUntil:"load",timeout:90000});await wait();
    info.ready_ms=Date.now()-started;
    const initial=await state();
    assert.equal(initial.components,parts.length);
    assert.equal(initial.wheel,stock);assert(initial.visible>0&&initial.visible<=parts.length);
    assert(initial.camera[0]<0&&initial.camera[1]<0&&initial.camera[2]>0);
    assert.equal(await page.locator("canvas").count(),1);
    assert.equal(await page.evaluate(()=>document.body.innerText.length<10000),true);
    assert.deepEqual(initial.channels,map.parked);
    assert.equal(initial.exterior.groups,364);
    assert.equal(initial.exterior.screens,4);
    assert.equal(initial.exterior.triangles,530350);
    // Raw technical layer GLBs are intentionally absent from the project.
    // Validate each embedded project dependency and retained motion/trim file.
    for(const [f,digest] of Object.entries(inputs.files))assert.equal(initial.source[f],digest,f);
    for(const [f,digest] of Object.entries(initial.source)){
      if(/^layers\/[a-z0-9_-]+\.glb$/.test(f))continue;
      if(f.startsWith("references/"))assert.equal(inputs.files[f],digest,f);
      assert.equal(sha(read(f)),digest,"Stale embedded source "+f);
    }
    info.exteriorCount=initial.visible;info.components=initial.components;
    await width();await snap("model");console.log(label,"ready",info.ready_ms,"ms",initial.visible,"meshes");
    await click("collapse");assert(await el("modes").isHidden()&&await el("tools").isHidden()&&await el("reveal").isVisible());await snap("studio");await click("reveal");
    await tool("views");await view("left");assert.equal((await state()).projection,"ortho");
    await click("closeTool");await tap(.405,.525);
    const ray=await state();assert(ray.selected,"No ray selection");
    assert.equal(await el("partId").innerText(),ray.selected);info.ray=ray.selected;
    await click("back");
    await el("search").fill(door.component_id);await press('[data-id="'+door.component_id+'"]');
    assert.equal(await el("partId").innerText(),door.component_id);
    await press("#partData summary");
    assert((await el("facts").innerText()).includes(door.geometry.triangles.toLocaleString("en-US")));
    assert.match(await el("bounds").innerText(),/Span/);
    await width();await snap("part");
    await click("isolate");assert.equal((await state()).visible,1);
    await click("isolateAssembly");
    assert.equal((await state()).visible,parts.filter(p=>p.assembly_id===door.assembly_id).length);
    await click("hidePart");assert.equal((await state()).hidden,1);
    await snap("removed");await click("restoreDetail");assert.equal((await state()).hidden,0);
    await click("hideAssembly");
    assert.equal((await state()).hidden,owners.filter(p=>p.assembly_id===door.assembly_id).length);
    await snap("door-out");await click("hideAssembly");assert.equal((await state()).hidden,0);
    if(hasFold){
      await click("back");await el("search").fill("mirrors-housing-l");
      await press('[data-id="mirrors-housing-l"]');await click("isolateAssembly");
      const items=parts.filter(p=>p.assembly_id==="front-door-mirror-l");
      assert(items.length>=20&&items.every(p=>p.component_id.startsWith("mirrors-")));
      assert.equal((await state()).visible,items.length);
      await width();await snap("mirror-assembly");
      await tool("motion");await set("mirror-l",channels["mirror-l"].max);
      // The diagnostics return only the visible meshes. In isolation
      // check every attached and rotating mirror piece. The restored car
      // below exercises all the tracks together.
      await set("front-door-l",32);
      const folded=await state(items.map(r=>r.component_id));
      assertPose(folded,items.filter(p=>p.individual_stl));
      for(const r of items.filter(p=>p.shared_owner)){
        assert(!folded.matrices[r.component_id]&&folded.matrices[r.shared_owner],r.component_id);
      }
      assert.equal(folded.channels["mirror-l"],channels["mirror-l"].max);
      assert.equal(folded.channels["front-door-l"],32);
      await click("motionFit");await snap("mirror-fold");
      info.mirror={parts:items.length,fold:folded.channels["mirror-l"]};
      await click("closed");await tool("parts");await click("restoreDetail");
    }
    await click("back");await el("search").fill(door.component);
    await click("filtersButton");await choose("assembly",door.assembly_id);await click("applyParts");await press('[data-id="'+door.component_id+'"]');
    await tool("motion");
    const steps={};
    for(const [k,c] of Object.entries(channels)){
      assert.equal(+await el(k).getAttribute("max"),c.max);
      const value=Math.max(1,Math.round(c.max*(k.endsWith("-r")?.45:.76)));
      steps[k]=value;await set(k,value);
      assert.equal(await el(k).getAttribute("aria-valuetext"),value+(c.unit==="deg"?"°":c.unit));
    }
    for(const {visor,lid,front} of visor_limits){
      await set(lid,channels[lid].max);
      const light=await state(ids);assertPose(light);
      assert.equal(light.channels[visor],front);
      await set(visor,100);
      const side=await state(ids);assertPose(side);
      assert.equal(side.channels[lid],0);assert.equal(side.channels[visor],100);
      await set(lid,steps[lid]);steps[visor]=front;
    }
    for(const {first,move} of requires_open){
      steps[first]=channels[first].max;
      assert.equal((await state()).channels[first],steps[first]);
      await set(first,0);
      assert.equal((await state()).channels[move],0);
      await set(move,steps[move]);
      const lifted=await state(ids);
      assert.equal(lifted.channels[first],steps[first]);assertPose(lifted);
    }
    for(const {seat,fold,max} of fold_limits){
      const side=seat.endsWith("l")?"r":"l";
      const opposite="front-seat-"+side;
      const other=(await state()).channels[opposite];
      await set(seat,100);await set(fold,channels[fold].max);
      const folded=await state(ids);assertPose(folded);
      assert.equal(folded.channels[seat],max);assert.equal(folded.channels[opposite],other);
      assert.equal(folded.channels[fold],channels[fold].max);
      await set(seat,max+1);
      assert.equal((await state()).channels[fold],0);
      await set(seat,steps[seat]);steps[fold]=0;
    }
    if(channels.passage){
      await set("passage",steps.passage);
      steps["backrest-r"]=0;
      assert.equal((await state()).channels["backrest-r"],0);
      await set("backrest-r",channels["backrest-r"].max);
      const seatPose=await state(ids);
      assert.equal(seatPose.channels.passage,0);
      assertPose(seatPose);
      await set("passage",steps.passage);
      const returned=await state(ids);
      assert.equal(returned.channels["backrest-r"],0);
      // Lifting the backrest leaves the passenger seat where the
      // clearance rule put it. Only the seat slider moves it back.
      for(const {seat,max,fold} of fold_limits)if(fold==="backrest-r"){
        assert.equal(returned.channels[seat],Math.min(max,steps[seat]));
        assert.equal(+await el(seat).inputValue(),returned.channels[seat]);
        await set(seat,steps[seat]);
      }
      assertPose(returned);
    }
    await click("motionFit");await width();await snap("motion");
    const posed=await state(ids);
    assert.deepEqual(posed.channels,steps);assert.equal(posed.visible,parts.length);
    info.max_pose_error_mm=assertPose(posed);
    info.channels=Object.keys(channels).length;info.tracks=samples.length;
    await tool("parts");await click("isolateAssembly");await snap("assembly");
    const stl=read(door.stl);
    assert.equal(sha(stl),inputs.parts[door.component_id].sha256);
    assert.equal(stl.readUInt32LE(80),door.geometry.triangles);
    assert.equal((await state()).surfaceOwner,door.component_id);
    const surfaces=(await state([door.component_id])).surfaces;
    assert.equal(surfaces.length,map.parts[door.component_id].surfaces.length);
    assert(surfaces.every(m=>m.kind==="paint"&&m.visible));
    await click("restoreDetail");
    await tool("views");await click("chooseWheels");
    for(const w of wheels){
      await choose("wheel",w.id);const now=await state(ids);
      assert.equal(now.wheel,w.id);assert.equal(now.selected,door.component_id);
      assert.deepEqual(now.channels,steps);assert.deepEqual(now.matrices,posed.matrices);
      assert((await el("specs").innerText()).includes("ET"+w.front.offset_mm));
    }
    await choose("wheel",stock);await tool("section");
    await set("at",860);await el("at").press("Enter");await wait();
    assert.equal(await el("slider").inputValue(),"860");
    assert.deepEqual((await state()).plane,[1,0,0,-.86]);
    await axis("y");await click("flip");const flipped=await state();
    assert.equal(flipped.plane[2],1);await axis("z");await set("slider",520);await snap("section");
    await tool("explode");await set("explode",62);await set("stack",48);await width();
    const spread=await state(ids);assert(!spread.clip&&spread.explode===62&&spread.stack===48);
    for(const key of ["section","measure","compare"])assert(await page.locator('[data-tool="'+key+'"]').isDisabled());
    info.max_spread_error_mm=assertPose(spread);await snap("explode");
    await set("explode",0);assert(await page.locator('[data-tool="measure"]').isDisabled());
    await click("assemble");await click("positionFlag");await tool("views");await click("reset");
    assert.equal((await state()).visible,initial.visible);
    await tool("views");await view("left");await tool("measure");await tap(.40,.56);
    assert.match(await el("result").innerText(),/second/);await tap(.62,.56);
    const measured=await state(),distance=await el("result").innerText();
    assert.equal(measured.measurements.length,2);
    const sample=xyz(...measured.measurements);
    assert.equal(distance,"Display estimate ≈ "+sample.toFixed(0)+" mm");assert(sample>250&&sample<3500);
    const line=page.locator("#markers line"),x1=await line.getAttribute("x1");
    const rect=await el("car").boundingBox();
    await page.mouse.move(rect.x+rect.width*.42,rect.y+rect.height*.5);
    await page.mouse.down();await page.mouse.move(rect.x+rect.width*.57,rect.y+rect.height*.39,{steps:5});await page.mouse.up();await wait();
    assert.equal(await el("result").innerText(),distance);assert.notEqual(await line.getAttribute("x1"),x1);
    await snap("distance");await click("clear");assert.match(await el("result").innerText(),/first/);
    info.sample_distance_mm=sample;info.orbit_kept_measurement=true;
    await tool("section");await axis("y");await set("slider",0);await tool("measure");await tap(.46,.54);
    const sampleCut=await state();assert(sampleCut.clip&&sampleCut.measurements[0]?.[1]>=-1e-4);
    info.clipping=true;await click("sectionFlag");
    console.log(label,"pose, installed surfaces, wheel swaps, measurement and section passed");
    await mode("wheel");await width();await snap("wheel");
    if(await el("proxy").isVisible()){
      await press("#proxy summary");await width();
      assert((await el("proxyLimit").innerText()).length>10);
      for(const w of wheels){
        await choose("wheel",w.id);
        const details=await el("proxyResults").innerText();
        if(w.model_check?.front.wheelhouse){
          assert.match(details,/Valve 360°/);assert.match(details,/Liner 360°/);assert.match(details,/Flare 360°/);
          assert.match(await el("proxyScope").innerText(),/zero steering/);
          if(w.id===stock)assert.match(details,/liner access flap/);
          const rear=w.model_check.rear.wheelhouse;
          if(w.model_check.rear.maximum_case){
            assert.match(details,/Liner at max/);
            assert.match(details,/Flare at max/);
            const c=w.model_check.rear.maximum_case;
            assert(details.includes(c.width_mm+" × "+c.diameter_mm));
            assert.match(await el("proxyLimit").innerText(),/in-service/);
            if(w.id===stock)assert.match(details,/\+2\.5/);
            const intervals=[rear.left,rear.right].map(s=>s.maximum_case.liner_assembly.rotating_surface_gap_bounds_mm);
            assert(details.includes((Math.floor(10*Math.min(...intervals.map(s=>s[0])))/10).toFixed(1)+"–"));
          }
          const low=Math.min(...[rear.left,rear.right].map(s=>s.liner_assembly.rotating_surface_gap_bounds_mm[0]));
          if(low>0)assert(details.includes((Math.floor(low*10)/10).toFixed(1)+"–"));
        }
      }
      await choose("wheel",stock);await el("proxyResults").scrollIntoViewIfNeeded();await snap("rim-study");await press("#proxy summary");
    }
    for(const w of wheels){await choose("wheel",w.id);assert.equal((await state()).wheel,w.id);}
    await choose("wheel",stock);info.wheel_setups=wheels.length;
    await press('[data-axle="rear"]');await click("brakes");
    info.rearBrakes=(await state()).visible;
    assert.equal(info.rearBrakes,parts.filter(r=>r.assembly_id==="rear-brake-l").length);
    await press('[data-axle="front"]');info.frontBrakes=(await state()).visible;
    assert.equal(info.frontBrakes,parts.filter(r=>r.assembly_id==="front-brake-l").length);
    await snap("brakes");await click("brakes");await tool("views");await view("left");
    await mode("cabin");await width();info.cabinCount=(await state()).visible;
    const groups=await page.locator("#cabinGroup option").evaluateAll(ops=>ops.map(o=>o.value).filter(Boolean));
    for(const k of groups){
      await choose("cabinGroup",k);
      const size=(await state()).visible;assert(size>0&&size<info.cabinCount,k);
    }
    await choose("cabinGroup","");await snap("cabin");
    await click("cabinPhone");
    for(const size of ["small","large"]){
      const folder="references/phone/"+(size==="large"?"large/":"");
      const trial=JSON.parse(read(folder+"path.json"));
      assert.equal(trial.catalogue_links,parts.length);
      assert.equal(trial.installed_solid_count,owners.length);
      assert.equal(trial.shared_references,parts.length-owners.length);
      for(const move of trial.moves)assert.equal(move.checked_components,owners.length);
      await click(size==="large"?"phoneLarge":"phoneSmall");
      await set("phoneRange",100);
      const block=(await state()).block;
      assert.deepEqual(block.size,trial.size_mm);
      assert.equal(block.contact,!trial.complete_in_model);
      assert.equal(block.position,block.limit);
      assert.equal(block.position===100,size==="small");
      await click("trialLocate");
      const detail=(await state()).block;
      assert(detail.cut&&detail.shown);
      const pair=trial.moves[trial.first_stop?.move??1].critical_pair;
      assert.deepEqual(detail.witness,pair.on_component_mm);
      assert((await el("cutLabel").innerText()).includes(pair.component));
      await snap("console-"+size);
      await click("trialLocate");await click("phoneClear");
    }
    await tool("compare");await width();
    const overlays=[];
    async function wholeOverlay(count){
      const scene=await state();
      assert.equal(scene.visible,parts.length);
      assert.equal(scene.rendered,map.surfaces.length+count);
    }
    for(const name of gauges){
      await choose("overlaySelect",name);
      await page.waitForFunction(n=>window.p2Inspect().overlay===n,name);await wait();
      const g=JSON.parse(read("gauges/"+name+"/profile.json"));
      const now=await state([g.contact_surface.component_id]);
      assert(now.matrices[g.contact_surface.component_id]);assert.equal(now.visible,1);
      assert.equal(now.rendered,map.parts[g.contact_surface.component_id].surfaces.length+1);
      assert((await el("overlayDescription").innerText()).includes(String(g.station_mm)));
      await snap(name);overlays.push(name);
      await click("locate");await wholeOverlay(1);
      assert(await el("locator").isVisible());await snap(name+"-location");
      await choose("contextLayer","contact");assert(!(await el("locator").isVisible()));
    }
    for(const source of gauges.filter(k=>fs.existsSync(path.join(root,"coupons",k,"coupon.json")))){
      const name="samples-"+source;
      await choose("overlaySelect",name);
      await page.waitForFunction(n=>window.p2Inspect().overlay===n,name);await wait();
      const info=await state();
      assert.equal(info.visible,1);assert.equal(info.accents,2);
      assert.equal(info.rendered,info.exterior.groups+2);
      await width();await snap(name);overlays.push(name);
      await click("mate");assert.equal(await el("gapValue").innerText(),"0 mm");
      await set("separation",132);assert.equal(await el("gapValue").innerText(),"132 mm");
      await set("sampleFade",10);assert.equal((await state()).strength,.10);
      await click("apart");assert.equal(await el("gapValue").innerText(),"96 mm");

      await click("locate");await wholeOverlay(2);
      assert(await el("locator").isVisible());
      await choose("contextLayer","contact");
    }
    const proof="references/door-sweep/inspection.glb";
    if(fs.existsSync(path.join(root,proof))){
      const file=read(proof);
      const {extras}=JSON.parse(file.toString("utf8",20,20+file.readUInt32LE(12)));
      const frames=extras.p2_inspection;
      await choose("overlaySelect","sweep");
      await page.waitForFunction(()=>window.p2Inspect().overlay==="sweep");await wait();
      const id=frames.critical.component_id;
      const verified=async phase=>{
        const current=await state([id]);
        assert.equal(current.check,phase);assert.equal(current.visible,1);
        assert.equal(current.rendered,map.parts[id].surfaces.length+1);
        const t=frames[phase].transforms[frames.critical.motion_track];
        const [x,y,z]=t.mm,mat=current.matrices[id];
        assert(xyz(mat.slice(12,15),[x/1000,z/1000,-y/1000])<1.e-9);
        assert(await el("locator").isVisible());
      };
      await verified("review");assert.equal(frames.review.settings["front-door-l"],29.3125);
      assert.match(await el("pairAt").innerText(),/29\.3125°/);assert.match(await el("pairValue").innerText(),/mm³ overlap/);
      await width();await snap("sweep");overlays.push("sweep");
      for(const phase of ["start","end"]){
        await press('[data-snapshot="'+phase+'"]');await verified(phase);
        assert(!/overlap/.test(await el("pairValue").innerText()));
      }
      await click("inspectPoint");await verified("review");
      if(frames.section){
        assert(await el("pairCut").isVisible());assert.equal((await state()).accents,3);
        await width();await snap("sweep-section");
      }
      await click("inspectPair");assert(!(await el("pairCut").isVisible()));
      await set("checkFade",27);assert.equal((await state()).strength,.27);
      await click("inspectPair");await verified("review");
      await click("locate");await wholeOverlay(1);
      await snap("sweep-location");await choose("contextLayer","contact");
      const input=el("checkInput");
      const broken=Buffer.from(file),mark=Buffer.from('"catalogue_crc32":');
      const i=broken.indexOf(mark)+mark.length;
      assert(i>=mark.length);broken[i]=broken[i]===57?49:57;
      await input.setInputFiles({name:"other.glb",mimeType:"model/gltf-binary",buffer:broken});
      await el("overlayError").waitFor();assert.match(await el("overlayError").innerText(),/another vehicle export/);
      assert.equal((await state()).overlay,"sweep");
      const alternate="references/door-clear/inspection.glb";
      const clear=fs.existsSync(path.join(root,alternate));
      await input.setInputFiles({name:"inspection.glb",mimeType:"model/gltf-binary",buffer:clear?read(alternate):file});
      await page.waitForFunction(()=>window.p2Inspect().overlay==="local-check");await wait();
      assert.equal((await state()).visible,1);assert(!await el("overlayError").isVisible());
      if(clear)assert.match(await el("pairNote").innerText(),/throughout/);
      overlays.push("mismatched check rejected","local check");
      await choose("contextLayer","car");
    }
    const before=await el("overlaySelect").inputValue();
    await el("stlInput").setInputFiles({name:"bad.stl",mimeType:"model/stl",buffer:Buffer.from("bad")});
    await el("overlayError").waitFor();assert.match(await el("overlayError").innerText(),/too short/);
    assert.equal(await el("overlaySelect").inputValue(),before);
    const pick=page.waitForEvent("filechooser");await click("importStl");
    await (await pick).setFiles({name:"registered-door.stl",mimeType:"model/stl",buffer:stl});
    await page.waitForFunction(()=>window.p2Inspect().overlay==="local");await wait();
    assert(!await el("overlayError").isVisible());await wholeOverlay(1);
    await click("showThrough");await set("opacity",60);await click("frameContext");await snap("local");
    await choose("contextLayer","cabin");assert.equal((await state()).rendered,info.cabinCount+1);
    await choose("contextLayer","none");await click("framePart");assert.equal((await state()).rendered,1);
    await click("endCompare");info.overlay=[...overlays,"invalid file","registered binary STL"];
    await tool("drawing");assert(await el("drawing").isVisible());await width();
    await click("larger");await click("smaller");
    assert(await page.evaluate(()=>{
      const e=document.getElementById("paperScroll");
      return e.scrollWidth<=e.clientWidth+1&&e.scrollHeight<=e.clientHeight+1;
    }),"Initial drawing fits viewport");
    await snap("drawing");
    if(!mobile){
      await page.emulateMedia({media:"print"});
      assert(!(await el("studio").isVisible()));
      assert.equal(await page.locator("#sheet svg").count(),1);
      const rect=await el("sheet").boundingBox();
      assert(Math.abs(rect.width*25.4/96-410)<.1,"A3 landscape print area");
      await page.emulateMedia({media:"screen"});
      assert.equal(bookDigest,fs.existsSync(book)?sha(fs.readFileSync(book)):null,"The drawing book changed");
      info.book_sha256=bookDigest;
    }
    await click("closePaper");await click("notes");assert(await el("about").isVisible());await click("close");
    await mode("car");await tool("views");await view("below");assert.equal((await state()).visible,parts.length);await snap("underbody");await view("rear");await snap("rear");
    await click("reset");
    await page.keyboard.press("h");await wait();assert(await el("reveal").isVisible());
    await page.keyboard.press("h");await wait();await el("car").focus();
    await page.keyboard.press("ArrowRight");await page.keyboard.press("+");await page.keyboard.press("f");await wait();
    assert.equal((await state()).view,"");await page.keyboard.press("r");await wait();
    assert.equal((await state()).view,"angle");
    if(mobile){
      for(const [widthPx,height] of [[320,568],[844,390]]){
        await page.setViewportSize({width:widthPx,height});await wait();await width();
        await tool("motion");await width();await snap("motion-"+widthPx);
        await tool("parts");await width();await click("closeTool");
      }
    }
    info.webgl_contexts=await page.evaluate(()=>window.contextCount());
    assert.equal(info.webgl_contexts,1);
    assert.equal(context.pages().length,1);assert.equal(await page.locator("canvas").count(),1);
    assert.deepEqual(errors,[]);assert.deepEqual(network,[]);
    checks.pages.push({...info,screenshots,external_requests:network,errors});
    console.log(label,"all interactions passed");
  }catch(e){
    await snap("failure").catch(()=>{});
    console.error(label,errors,network);throw e;
  }finally{await context.close();}
}
try{
  await run({width:1440,height:900});
  await run({width:390,height:844},true);
  fs.writeFileSync(path.join(output,"viewer-check.json"),JSON.stringify(checks,null,2)+"\n");
}finally{await browser.close();}
