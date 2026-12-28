// Exercise a missing geometry group on the local streamed viewer only.
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import {chromium} from "playwright";

const [url,dest="output/playwright/parts-selection"]=process.argv.slice(2),entry=new URL(url);
assert(entry.protocol==="http:"&&["localhost","127.0.0.1"].includes(entry.hostname));
fs.mkdirSync(dest,{recursive:true});
const bolt="window-lifts-rear-door-lift-plate-bolt-12-r",loom="centre-console-loom-rear-switch-tail";
const socket="cargo-rear-floor-loom-socket";
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
try{
  // Start without a preview. The pick and Escape both need the same
  // Vehicle request, even though Escape has already dismissed the detail.
  for(const [mode,field,query,row,id=socket] of [
    ["battery","wiringQuery","95",'[data-page="95"] [data-device="94/541"] [data-model="'+socket+'"]'],
    ["wheel","search","cargo-rear-floor-loom",'#results [data-id="'+socket+'"]'],
    ["cabin","assemblyQuery","Floor and right ABS wiring",'#assemblyResults [data-near="'+socket+'"]'],
    ["battery","search","hood fuse 1",'#fuseMatches [data-origin="hood:1"][data-example="centre-console-rear-port-module"]',"centre-console-rear-port-module"],
    ["car","wiringQuery","95",'[data-page="95"] [data-device="94/541"] [data-model="'+socket+'"]']
  ])await cancelled(mode,field,query,row,id);
  for(const [width,height,query,id,input,change,mode] of [
    [320,568,"30622725",bolt,"touch"],[390,844,"lift plate bolt",bolt,"touch"],
    [1440,900,"30622725",bolt,"keyboard"],[1440,900,"lift plate bolt",bolt,"mouse"],
    [320,568,"centre-console-loom",loom,"touch"],
    [320,568,"30622725",bolt,"touch","scroll"],[390,844,"30622725",bolt,"touch","replace"],
    [1440,900,"95",socket,"keyboard"],[320,568,"95",socket,"touch"],
    [568,320,"94/541",socket,"touch"],[390,844,"95",socket,"touch","scroll"],
    [390,844,"95",socket,"touch","replace"],
    [1440,900,"95",socket,"keyboard",null,"battery"],[320,568,"95",socket,"touch",null,"battery"],
    [568,320,"95",socket,"touch",null,"wheel"],[390,844,"95",socket,"touch",null,"cabin"],
    [1440,900,"30622725",bolt,"keyboard",null,"battery"],[320,568,"lift plate bolt",bolt,"touch",null,"wheel"]
  ]){
    const touch=input==="touch",errors=[],blocks=[];
    const page=await browser.newPage({viewport:{width,height},isMobile:touch,hasTouch:touch,serviceWorkers:"block"});
    page.setDefaultTimeout(30000);
    const el=s=>page.locator(s),wiring=id===socket;
    const button=el(wiring?'#wiringResults [data-page="95"] [data-device="94/541"] [data-model="'+id+'"]':
      '#results [data-id="'+id+'"]');
    const ready=()=>el("#stage[data-busy=false]").waitFor({timeout:90000});
    const hash=mode?"":(wiring?"#wiring":"#parts")+"?q="+encodeURIComponent(query);
    const scene=()=>page.evaluate(id=>{
      const s=p2Inspect([id]),stage=document.getElementById("stage").dataset;
      const values=q=>[...document.querySelectorAll(q)].map(b=>b.dataset.mode||b.dataset.view);
      return {mode:s.mode,ready:stage.ready,revision:stage.revision,pressed:values("#modes [aria-pressed=true]"),
        views:values("#views [data-view]"),selected:s.selected,mesh:!!s.matrices[id],loaded:s.loaded,visible:s.visible,
        wheel:s.wheel,preview:s.preview,isolated:s.isolated,hidden:s.hidden,camera:s.camera,target:s.target};
    },id);
    const sample=()=>button.evaluate(b=>{
      const r=b.getBoundingClientRect(),x=r.x+r.width/2,y=r.y+r.height/2;
      const field=id=>document.getElementById(id);
      return {x,y,top:field("scroll").scrollTop,focus:document.activeElement===b,
        hit:b.contains(document.elementFromPoint(x,y)),query:field(b.closest("#wiringPanel")?"wiringQuery":"search").value,
        open:[...field("wiringResults").querySelectorAll("details[open]")].map(d=>d.dataset.page),
        hash:location.hash,history:history.length,selected:p2Inspect().selected,status:b.dataset.status};
    });
    const pick=({x,y})=>touch?page.touchscreen.tap(x,y):
      input==="keyboard"?page.keyboard.press("Enter"):page.mouse.click(x,y);
    let injecting=false;
    page.on("pageerror",e=>errors.push(e.message));
    page.on("console",m=>{
      if(m.type()==="error"&&!(injecting&&/status of 503|^Error: Geometry group unavailable/.test(m.text())))errors.push(m.text());
    });
    page.on("response",r=>{if(r.url().includes("/blocks/"))blocks.push([new URL(r.url()).pathname,r.status()]);});
    await page.route("**/*",route=>{
      const u=new URL(route.request().url());
      if(u.origin===entry.origin||["blob:","data:"].includes(u.protocol))return route.continue();
      errors.push(u.href);return route.abort();
    });
    try{
      await page.goto(new URL(hash,entry).href);await ready();
      if(mode){
        // Load the preview first so only the selected part needs a new group.
        const activate=s=>touch?el(s).tap():el(s).click();
        await activate('#modes [data-mode="'+mode+'"]');await ready();
        await activate('[data-tool="parts"]');
        if(wiring)await activate("#wiringShortcut");
        await el(wiring?"#wiringQuery":"#search").fill(query);
      }
      const prior=await scene();
      assert.deepEqual(prior.pressed,[mode||"car"]);
      assert.equal(prior.mode,mode||"car");assert.equal(prior.ready,prior.mode+"-factory20");
      if(mode)assert(!prior.preview&&prior.loaded>0&&!prior.mesh);
      await button.evaluate((b,keyboard)=>{
        b.scrollIntoView({block:"center",behavior:"instant"});
        if(keyboard)b.focus({preventScroll:true});
      },input==="keyboard");
      const before=await sample(),start=blocks.length;
      assert(before.hit&&before.top>0);
      assert.equal(before.query,query);assert.equal(before.hash,hash);
      if(wiring)assert.deepEqual(before.open,["95"]);
      if(id===bolt)assert.equal(before.status,"possible");
      const returned=async()=>{
        // No locator click, focus or scroll before measuring the return.
        const row=await sample();
        assert(row.focus&&row.hit&&Math.abs(row.top-before.top)<=1,JSON.stringify({before,row}));
        assert(Math.abs(row.y-before.y)<=1);
        assert.deepEqual(row.open,before.open);
        for(const k of ["hash","query","history","status","selected"])assert.equal(row[k],before[k],k);
        return row;
      };
      injecting=true;
      const gate=Promise.withResolvers();
      await page.route("**/blocks/*.bin",async route=>{
        if(change)await gate.promise;
        if(input==="keyboard")await el("#loading").waitFor();
        await route.fulfill({status:503});
      },{times:1});
      await pick(before);
      if(change){
        // Keep the request pending while the user scrolls the detail or
        // backs out, changes the query and successfully selects another ID.
        await el("#loading").waitFor();
        if(change==="scroll"){
          const top=await el("#scroll").evaluate(p=>{p.scrollTop=100;return p.scrollTop;});
          assert(top>0);
          gate.resolve();
          await el("#stage[data-busy=error]").waitFor();
          const row=await sample();
          assert.equal(row.top,top);assert(!row.focus&&!row.selected);
        }else{
          await el("#back").tap();await ready();
          const search=el(wiring?"#wiringQuery":"#search"),next=wiring?"7/56":"3168 8222";
          const other=wiring?"suspension-rear-wheel-speed-sensor-l":"greenhouse-windscreen";
          await search.fill(next);
          await el(wiring?'[data-device="7/56"] [data-model="'+other+'"]':'#results [data-id="'+other+'"]').tap();await ready();
          const loaded=await page.evaluate(()=>p2Inspect().loaded);
          gate.resolve();
          await page.waitForFunction(n=>p2Inspect().loaded<n,loaded);
          assert.equal(await page.evaluate(()=>p2Inspect().selected),other);
          assert.equal(await el("#stage").getAttribute("data-busy"),"false");
          assert.equal(await search.inputValue(),next);
          assert(await el("#back").evaluate(b=>document.activeElement===b));
        }
        assert.equal(blocks.filter(([,status])=>status===503).length,1);
        assert.deepEqual(errors,[]);
        const moved=await page.evaluate(wiring=>({
          selected:p2Inspect().selected,top:document.getElementById("scroll").scrollTop,
          focus:document.activeElement.id||document.activeElement.tagName,query:document.getElementById(wiring?"wiringQuery":"search").value
        }),wiring);
        console.log(JSON.stringify({width,height,input,id,change,before,moved,blocks,errors}));
        continue;
      }
      await el("#stage[data-busy=error]").waitFor();
      const failed=await returned();
      assert(await el('#loading[role="status"]').isVisible());
      assert.match(await el("#progress").innerText(),/Geometry group unavailable.*Try the action again/);
      assert.equal(blocks.length,start+1);
      assert.equal(blocks.at(-1)[1],503);
      assert.deepEqual(await scene(),prior);
      assert(await el("#detail").isHidden()&&await el("#back").isHidden());
      if(!mode)assert(await page.evaluate(()=>p2Inspect().preview&&!p2Inspect().selected&&!p2Inspect().loaded));
      if(width===320)await page.screenshot({path:path.join(dest,(mode?mode+"-":"")+id+".png")});
      injecting=false;
      await pick(before);await ready();
      assert.equal(await el("#partId").textContent(),id);
      const selected=await page.evaluate(()=>p2Inspect().selected);
      assert.equal(selected,id);
      const done=await scene();
      assert(done.mesh&&done.mode==="car"&&done.ready==="car-factory20"&&done.revision!==prior.revision);
      assert.deepEqual(done.pressed,["car"]);
      assert(await el("#loading").isHidden());
      assert(await el("#back").evaluate(b=>document.activeElement===b));
      assert.deepEqual(blocks.slice(start+1),[[blocks[start][0],200]]);
      if(id===bolt)assert.equal(await el("#partReferences .numberLine").innerText(),"30622725\nOE · Possible match");
      const download=page.waitForEvent("download");
      if(touch)await el("#export").tap();else await el("#export").click();
      const file=await download,bytes=fs.readFileSync(await file.path());
      assert.equal(file.suggestedFilename(),id+".stl");
      assert(bytes.length>84&&bytes.length===84+50*bytes.readUInt32LE(80));
      if(touch)await el("#back").tap();else await page.keyboard.press("Escape");
      await ready();
      const back=await returned();
      assert.deepEqual(errors,[]);
      console.log(JSON.stringify({width,height,input,id,mode,before,failed,selected,back,blocks,errors,
        stl:file.suggestedFilename(),bytes:bytes.length,sha256:createHash("sha256").update(bytes).digest("hex")}));
    }finally{await page.close();}
  }
}finally{await browser.close();}

async function cancelled(mode,field,query,row,id){
  const page=await browser.newPage({viewport:{width:1440,height:900},serviceWorkers:"block"});
  const el=s=>page.locator(s),ready=()=>el("#stage[data-busy=false]").waitFor();
  const gate=Promise.withResolvers(),errors=[],statuses=[];
  page.on("pageerror",e=>errors.push(e.message));
  await page.route("**/*",route=>{
    const u=new URL(route.request().url());
    if(u.origin===entry.origin||["blob:","data:"].includes(u.protocol))return route.continue();
    errors.push(u.href);return route.abort();
  });
  try{
    await page.goto(new URL("#battery",entry).href);await ready();
    if(mode!=="battery"&&mode!=="car"){
      await el('#modes [data-mode="'+mode+'"]').click();await ready();
    }
    await el('[data-tool="parts"]').click();
    if(mode==="car"){
      await el("#assemblyShortcut").click();await el("#assemblyQuery").fill("32266081");
      await el('#assemblyResults [data-position="1"] [data-unit-view]').click();await ready();
      await el("#assemblyBack").click();
    }
    if(field!=="search")await el("#"+field.replace("Query","Shortcut")).click();
    await el("#"+field).fill(query);
    const button=el(row),scene=()=>page.evaluate(id=>{
      const s=p2Inspect([id]),stage=document.getElementById("stage").dataset;
      return {mode:s.mode,ready:stage.ready,revision:stage.revision,selected:s.selected,mesh:!!s.matrices[id],
        pressed:[...document.querySelectorAll("#modes [aria-pressed=true]")].map(b=>b.dataset.mode),
        views:[...document.querySelectorAll("#views [data-view]")].map(b=>b.dataset.view),
        visible:s.visible,isolated:s.isolated,wheel:s.wheel,camera:s.camera,target:s.target,hash:location.hash};
    },id);
    await button.evaluate(b=>{b.scrollIntoView({block:"center"});b.focus({preventScroll:true});});
    const before=await scene(),top=await el("#scroll").evaluate(e=>e.scrollTop);
    assert.equal(before.mode,mode);assert.deepEqual(before.pressed,[mode]);
    assert.equal(before.ready,mode+"-factory20");assert(!before.mesh&&!before.selected);
    if(mode==="car")assert.equal(before.isolated?.field,"unit");
    const hash=await el("#groups").evaluate(e=>JSON.parse(e.textContent).preview.hash);
    const preview=new URL("blocks/"+hash+".bin",entry).href;
    page.on("response",r=>{if(r.url()===preview)statuses.push(r.status());});
    await page.route(preview,async route=>{
      await gate.promise;await route.fulfill({status:503});
    },{times:1});
    await Promise.all([page.waitForRequest(preview),page.keyboard.press("Enter")]);
    assert.equal((await scene()).selected,id);
    await page.keyboard.press("Escape");
    assert(await el("#stage[data-busy=true]").isVisible());
    assert(await button.evaluate(b=>document.activeElement===b));
    gate.resolve();
    await el("#stage[data-busy=error]").waitFor();
    assert.match(await el("#progress").innerText(),/Geometry group unavailable.*Try the action again/);
    assert.deepEqual(await scene(),before);
    assert(await button.evaluate(b=>document.activeElement===b));
    assert.equal(await el("#scroll").evaluate(e=>e.scrollTop),top);
    assert.equal(await el("#"+field).inputValue(),query);
    await page.keyboard.press("Enter");await ready();
    const retry=await scene();
    assert(retry.mesh&&retry.selected===id&&retry.mode==="car"&&!retry.isolated);
    assert.deepEqual(statuses,[503,200]);
    await page.keyboard.press("Escape");await ready();
    assert(await button.evaluate(b=>document.activeElement===b));
    assert.deepEqual(errors,[]);
    console.log(JSON.stringify({mode,field,query,id,cancelled:true,statuses}));
  }finally{gate.resolve();await page.close();}
}
