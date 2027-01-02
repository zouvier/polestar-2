// Run with the Pages URL, a local stream or the file URL of the standalone viewer.
// This test checks PDF destinations but never follows them.
import assert from "node:assert/strict";
import {chromium} from "playwright";
import fs from "node:fs";
import path from "node:path";
import {fileURLToPath} from "node:url";
import drawings from "../config/wiring.json" with {type:"json"};
import links from "../config/fuse-links.json" with {type:"json"};
import {displayName} from "./categories.js";
import {sources} from "./part-numbers.js";
import {pdfPage,wiringIndex} from "./wiring.js";

const [url,root,dest="output/playwright/wiring"]=process.argv.slice(2);
assert(url&&root,"Pass the viewer URL and matching model directory");
const entry=new URL(url),offline=entry.protocol==="file:";
assert(offline||["localhost","127.0.0.1"].includes(entry.hostname)||entry.href==="https://zouvier.github.io/polestar-2/");
const records=JSON.parse(fs.readFileSync(path.join(root,"reports/parts.json"))).components;
const ids=new Map(records.map(r=>[r.component_id,r])),find=wiringIndex(ids);
for(const sheet of drawings)for(const id of sheet.parts){
  assert(ids.has(id),id);
  const name=displayName(ids.get(id).component);
  assert(find(name).some(s=>s.page===sheet.page&&s.devices.some(d=>d.parts?.includes(id))),name);
}
fs.mkdirSync(dest,{recursive:true});
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({channel:executablePath?undefined:"chrome",executablePath,headless:true,
  args:["--enable-gpu","--disable-background-networking","--num-raster-threads=1"]});
try{
  for(const [label,width,height] of [["desktop",1440,900],["phone",390,844]]){
    const touch=label==="phone",errors=[],blocks=[];
    const context=await browser.newContext({acceptDownloads:false,viewport:{width,height},isMobile:touch,hasTouch:touch,offline,serviceWorkers:"block"});
    await context.route("**/*",route=>{
      const u=new URL(route.request().url());
      if(["data:","blob:"].includes(u.protocol)||(offline?u.protocol==="file:"&&fileURLToPath(u)===fileURLToPath(entry):u.origin===entry.origin))
        return route.continue();
      errors.push("Unexpected request "+u.href);return route.abort();
    });
    const page=await context.newPage(),el=s=>page.locator(s);
    page.on("pageerror",e=>errors.push(e.message));
    page.on("console",e=>{if(e.type()==="error")errors.push(e.text());});
    page.on("request",r=>{if(r.url().includes("/blocks/"))blocks.push(r.url());});
    const wait=()=>el("#stage[data-busy=false]").waitFor({timeout:90000});
    const state=()=>page.evaluate(()=>p2Inspect());
    const pick=async s=>{if(touch)await el(s).tap();else await el(s).click();await wait();};
    const seek=q=>el("#wiringQuery").fill(q);
    const pages=()=>el("#wiringResults details").evaluateAll(rows=>rows.map(row=>Number(row.dataset.page)));
    const scroll=()=>el("#scroll").evaluate(e=>e.scrollTop);
    const focus=s=>el(s).evaluate(e=>document.activeElement===e);
    const shot=async name=>{
      assert(await el("#scroll").evaluate(e=>e.scrollWidth<=e.clientWidth+1&&document.body.scrollWidth<=innerWidth),name);
      await page.screenshot({path:path.join(dest,label+"-"+name+".png"),animations:"disabled"});
    };
    try{
      await page.goto(url,{timeout:90000});await wait();
      const initial=await state(),requests=blocks.length;
      assert(initial.preview&&initial.loaded>0&&initial.exterior.groups===364);
      assert(offline?requests===0:requests>1);
      await pick("#roadmap summary");await pick("#roadmapWiring");
      assert(await el("#wiringPanel").isVisible());
      assert.equal(await el("#wiringScope a").getAttribute("href"),pdfPage(1));
      assert.equal(await el("#wiringResults .wireBody").count(),0);
      assert.deepEqual(await pages(),[5,7,...drawings.map(s=>s.page)]);
      await shot("index");
      // Expand the whole index once to check every rendered device and model label.
      await el("#wiringResults details").evaluateAll(rows=>rows.forEach(row=>row.open=true));
      await page.waitForFunction(()=>!document.querySelector("#wiringResults details:not(:has(.wireBody))"));
      const rows=await el("#wiringResults .wireDevice").evaluateAll(items=>items.map(row=>[
        +row.closest("details").dataset.page,row.dataset.device,row.dataset.relationship,
        [...row.querySelectorAll("button")].map(b=>[b.dataset.model,b.textContent])]));
      assert.deepEqual(rows,drawings.flatMap(s=>s.devices.map(d=>[
        s.page,d.id,d.relationship,d.parts.map(id=>[id,displayName(ids.get(id).component)])])));
      assert.deepEqual(await el("#wiringResults .wireBody>.split a").evaluateAll(a=>a.map(b=>b.href)),(await pages()).map(pdfPage));
      const chargers=el('#wiringResults [data-device="4/238"]');
      assert.deepEqual(await chargers.evaluateAll(rows=>rows.map(r=>+r.closest("details").dataset.page)),[30,48,54]);
      for(const row of await chargers.all()){
        const text=await row.innerText(),source=row.locator("a");
        assert.match(text,/Drawing only · no 3D link/);
        assert.match(text,/32324575\s+Polestar OE module · Documented/);
        assert.match(text,/32324662\s+Board hardware ID · Documented/);
        assert.match(text,/US and Canada MY24 type 534, structure weeks 202317–202417/);
        assert.match(text,/Installed revision, fit and separate board availability unverified/);
        assert.equal(await source.getAttribute("href"),sources.obc24[1]);
        assert.equal(await source.getAttribute("rel"),"noopener noreferrer");
        assert.equal(await row.locator("button,[data-model]").count(),0);
      }
      for(const q of ["32324575","3232-4662","3\u20112324575","3232.4662","3232\u00a04575"]){
        await seek(q);assert.deepEqual(await pages(),[30,48,54]);
      }
      await el("#wiringSystem").selectOption("Networks");assert.deepEqual(await pages(),[30]);
      assert.equal(await el("#wiringResults [data-model]").count(),0);
      await el("#wiringSystem").selectOption("12 V fuses");assert.deepEqual(await pages(),[]);
      await seek("on-board charger");assert.deepEqual(await pages(),[7]);
      assert(await el('#wiringResults [data-fuse="hood:27"]').isVisible());
      assert.doesNotMatch(await el("#wiringResults").innerText(),/32324575|32324662/);
      await pick("#wiringClear");
      await seek("sheet 63");assert.deepEqual(await pages(),[67]);
      await seek("4/56");assert.deepEqual(await pages(),[15,18,19,34,38,127]);
      await seek("page 117");assert.deepEqual(await pages(),[117]);
      assert.match(await el("#wiringResults").innerText(),/116\/146/);
      await seek("EF19_2");assert.deepEqual(await pages(),[7]);
      assert(await el('#wiringResults [data-fuse="hood:19"]').isVisible());
      await seek("TCAM");assert.deepEqual(await pages(),[5,121]);
      await seek("Headlamp cover · Left");assert.deepEqual(await pages(),[18,127]);
      await seek("4/378");await el("#wiringSystem").selectOption("Lighting");
      assert.deepEqual(await pages(),[]);await shot("empty");
      await pick("#wiringResults button");assert.deepEqual(await pages(),[15,17,24,48,51]);
      if(!touch){
        await el("#wiringQuery").press("Enter");assert(await focus('[data-page="15"] summary'));
        await page.keyboard.press("Enter");
        await el('[data-page="15"] .wireBody').waitFor();
      }
      await pick("#wiringBack");
      assert(await el("#findFuses").isVisible());await shot("parts");
      // Exercise both devices in one session. They share a drawing, but
      // their references and return points must stay independent.
      for(const [query,id,codes,expected] of [
        ["12 V BMS","4/221",["31652054","32301076","32412660"],[15,38]],
        ["BFB","15/42",["32359043"],[15,67,68]]
      ]){
        await el("#search").fill(query);
        assert.deepEqual((await el("#results summary code").allTextContents()).sort(),codes);
        assert.equal(await el("#results [data-id]").count(),0);
        for(const code of [...codes,null]){
          if(code)await pick('#results summary:has(code:text-is("'+code+'"))');
          else await el("#search").fill("12 V battery");
          const parent=code?'#results details:has(summary code:text-is("'+code+'"))':"#auxReference";
          const link=parent+' button:has-text("Wiring '+id+'")';
          await el(link).scrollIntoViewIfNeeded();
          const top=await scroll();
          await pick(link);
          assert.equal(await el("#wiringQuery").inputValue(),id);
          assert.deepEqual(await pages(),expected);
          assert.equal(await el("#wiringResults [data-model]").count(),0);
          await pick("#wiringBack");
          assert(await focus(link));assert.equal(await scroll(),top);
          assert.equal(await el("#search").inputValue(),code?query:"12 V battery");
        }
      }
      // The negative lead has a catalogue position, with no Wiring device or model ID.
      for(const query of ["negative battery cable","12 V battery"]){
        await el("#search").fill(query);
        const guide=query==="12 V battery";
        if(!guide){
          assert.deepEqual(await el("#results summary code").allTextContents(),["32359834"]);
          assert.equal(await el("#results [data-id]").count(),0);
          await pick("#results summary");
        }
        const link=(guide?"#auxReference":"#results details[open]")+' button:has-text("Ground cable")';
        await el(link).scrollIntoViewIfNeeded();
        const top=await scroll();
        await pick(link);
        assert.equal(await el("#assemblyQuery").inputValue(),"32359834");
        const position=el('#assemblyResults [data-position="1"]');
        assert.equal(await position.locator(".found").textContent(),"32359834");
        assert.match(await position.innerText(),/ground cable · Candidate only/);
        assert.equal(await position.locator("[data-near],[data-unit-view]").count(),0);
        await pick("#assemblyBack");
        assert(await focus(link));assert.equal(await scroll(),top);
        assert.equal(await el("#search").inputValue(),query);
      }
      await el("#search").fill("");
      await pick("#findFuses");
      const fuseRows=await el("#fuseMatches [data-fuse]").evaluateAll(rows=>rows.map(r=>[
        r.dataset.fuse,r.querySelector(":scope > a").href,r.querySelector(".wiringPDF").href,
        r.querySelector(".wiringPDF").textContent,r.querySelector(".fuseDrawing div").textContent]));
      assert.equal(fuseRows.length,links.length);
      for(const [key,manual,href,text,note] of fuseRows){
        const data=links.find(r=>r.part===key);
        assert.match(manual,/^https:\/\/www\.polestar\.com\/us\/manual\/polestar-2\/2024\//);
        assert.equal(href,pdfPage(data.page));assert(text.includes(data.id));assert.equal(note,data.note);
      }
      assert.equal(await el("#fuseMatches .emptySlots .wiringPDF").count(),0);
      await el("#fuseBox").selectOption("hood");await el("#fuseSystem").selectOption("lighting");
      await pick("#powerWiring");await pick("#wiringBack");
      assert.equal(await el("#fuseSystem").inputValue(),"lighting");
      assert.equal(await el("#fuseBox").inputValue(),"hood");assert(await focus("#powerWiring"));
      await el("#search").fill("rear lighting");await shot("fuses");
      assert.equal(await el('#fuseMatches [data-fuse="hood:19"] button').count(),0);
      assert.equal(await el('#fuseMatches [data-fuse="glove:12"] button').getAttribute("data-example"),"tail-lamps-liftback-light-bar");
      await el("#search").fill("");await pick("#wiringShortcut");
      // Browsing drawings alone must not load additional model geometry.
      assert.equal(blocks.length,requests);assert.equal((await state()).loaded,initial.loaded);
      await el("#wiringSystem").selectOption("Lighting");
      await seek("lamp");
      const bar="tail-lamps-liftback-light-bar",sheet='[data-page="129"]';
      await pick('[data-page="38"] summary');
      await pick(sheet+" summary");
      const button=sheet+' [data-device="10/416"] [data-model="'+bar+'"]';
      await el(button).evaluate(b=>b.scrollIntoView({block:"center"}));
      await shot("group");
      const before=await scroll();assert(before>0);
      await pick(button);
      const selected=await state();
      assert.equal(selected.selected,bar);assert.equal(selected.surfaceOwner,bar);
      // The light bar is on the exterior and keeps its surroundings opaque.
      assert.equal(selected.accents,0);assert.equal(selected.strength,1);
      await pick("#partWiring summary");
      assert.deepEqual(await el("#partWiring a").evaluateAll(a=>a.map(b=>b.href)),[pdfPage(38),pdfPage(129)]);
      assert.match(await el("#partWiring").innerText(),/10\/416.*group only/);
      assert.deepEqual(await el("#partFuses [data-fuse]").evaluateAll(a=>a.map(r=>r.dataset.fuse)),["glove:12"]);
      await el("#partWiring a").last().scrollIntoViewIfNeeded();
      await shot("inspector");
      await pick("#isolate");assert.equal((await state()).visible,1);
      await pick("#inContext");await pick("#back");
      assert.equal(await el("#wiringQuery").inputValue(),"lamp");
      assert.equal(await el("#wiringSystem").inputValue(),"Lighting");
      assert(await focus(button));assert.equal(await scroll(),before);
      await shot("back");
      await pick("#wiringClear");await seek("95");
      const device='[data-device="7/349"]';
      assert.equal(await el(device).getAttribute("data-relationship"),"component");
      await pick(device+" button");assert.equal((await state()).selected,await el(device+" button").getAttribute("data-model"));
      await page.keyboard.press("Escape");await wait();assert.equal(await el("#wiringQuery").inputValue(),"95");
      await page.keyboard.press("Escape");assert.equal(await el("#wiringQuery").inputValue(),"");
      await page.keyboard.press("Escape");assert(await el("#wiringShortcut").isVisible());
      // Going through the inspector replaces the finder. Back must return to
      // the original Parts shortcut, even when the other panel is earlier in the DOM.
      const crossover="front-bumper-parking-loom-crossover";
      for(const [from,to] of [["wiring","assembly"],["assembly","wiring"]]){
        const shortcut="#"+from+"Shortcut";
        await el(shortcut).scrollIntoViewIfNeeded();
        const prior=await scroll();
        await pick(shortcut);
        if(from==="wiring"){
          await seek("Front_Bumper");await pick('[data-model="'+crossover+'"]');
          await pick("#partAssemblies");
        }else{
          await el("#assemblyQuery").fill("front bumper harness");
          await pick('[data-near="'+crossover+'"]');
          if(!await el("#partWiring details[open]").count())await pick("#partWiring summary");
          await pick("#partWiring button");
        }
        assert(await el("#"+to+"Panel").isVisible(),from+" should open "+to);
        assert(await el("#"+from+"Panel").evaluate(panel=>panel.hidden),from+" remained active");
        if(to==="assembly")assert.equal(await el("#assemblyResults summary strong").innerText(),"Front bumper harness");
        else assert.deepEqual(await pages(),[95]);
        assert(await focus("#"+to+(touch?"Back":"Query")));assert.equal(await scroll(),0);
        await pick("#"+to+"Back");
        assert(await el("#search").isVisible());assert(await focus(shortcut));assert.equal(await scroll(),prior);
      }
      await page.goto(new URL("#wiring?q=4%2F56",entry).href);await wait();
      assert.equal(await el("#wiringQuery").inputValue(),"4/56");
      await pick('[data-page="18"] summary');await el(".wireDevice").waitFor();
      assert.match(await el(".wireDevice").innerText(),/no 3D link/);
      assert.equal(await el(".wireDevice button").count(),0);await shot("context");
      // A deep link has no Parts shortcut. Keep phone focus off the text input.
      await seek("Front_Bumper");await pick('[data-model="'+crossover+'"]');
      await pick("#partAssemblies");await pick("#assemblyBack");
      assert(await focus(touch?"#filtersButton":"#search"));
      await page.goto(new URL("#parts?q=panels-front-door-r",entry).href);await wait();
      await pick('#results [data-id="panels-front-door-r"]');
      assert.match(await el("#partWiring").innerText(),/No wiring drawing linked/);
      await pick("#partWiring button");await pick("#wiringBack");
      assert.equal(await el("#search").inputValue(),"panels-front-door-r");
      await el("#search").fill(bar);await pick('#results [data-id="'+bar+'"]');
      if(!await el("#partWiring details[open]").count())await pick("#partWiring summary");
      await pick("#partWiring button");assert.deepEqual(await pages(),[38,129]);
      await pick("#wiringBack");assert.equal(await el("#search").inputValue(),bar);
      if(touch){
        await socketReturn(page,pick,wait);
        await wheelReturn(page,entry,pick,wait);
      }
      assert.deepEqual(errors,[]);
      console.log(label,offline?"offline":"streamed",rows.length,"device rows,",fuseRows.length,"fuse references, restored scroll",before,"px,",blocks.length,"blocks, no errors");
    }catch(e){
      console.error(label,errors);
      await page.screenshot({path:path.join(dest,label+"-failed.png")});throw e;
    }finally{await context.close();}
  }
}finally{await browser.close();}

// A drawer resize can recenter the preview with the part's padding. Check
// the rendered footprint on Back before comparing it with Frame visible.
async function socketReturn(page,pick,wait){
  const id="cargo-rear-floor-loom-socket",row='[data-page="95"] [data-device="94/541"] [data-model="'+id+'"]';
  const el=s=>page.locator(s),state=()=>page.evaluate(()=>p2Inspect());
  await el("#search").fill("");
  for(const size of [{width:320,height:568},page.viewportSize()]){
    await page.setViewportSize(size);
    await pick("#assemblyShortcut");await el("#assemblyQuery").fill("32266081");
    await pick('#assemblyResults [data-position="1"] [data-unit-view]');
    assert.equal((await state()).isolated?.field,"unit");
    await pick("#assemblyBack");await pick("#wiringShortcut");await el("#wiringQuery").fill("95");
    await el(row).evaluate(b=>b.scrollIntoView({block:"center"}));
    const top=await el("#scroll").evaluate(e=>e.scrollTop);
    await pick(row);
    const part=await state();
    assert(part.selected===id&&part.accents===1&&!part.isolated&&part.projection==="ortho");
    const capture=await page.evaluateHandle(()=>{
      const stage=document.getElementById("stage"),car=document.getElementById("car");
      let frame;
      // Read the canvas before WebGL discards its drawing buffer.
      const observer=new MutationObserver(()=>{
        const w=car.clientWidth,h=car.clientHeight,ctx=new OffscreenCanvas(w,h).getContext("2d");
        ctx.drawImage(car,0,0,w,h);
        const pixels=ctx.getImageData(0,0,w,h).data;
        let count=0;
        for(let i=3;i<pixels.length;i+=4)if(pixels[i]>=128)count++;
        frame={number:stage.dataset.frames,count,area:w*h};
      });
      observer.observe(stage,{attributes:true,attributeFilter:["data-frames"]});
      return async stop=>{
        await new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done())));
        if(stop)observer.disconnect();
        return frame?.number===stage.dataset.frames?frame:null;
      };
    });
    await pick("#back");
    const back=await capture.evaluate(read=>read(false)),car=await state();
    assert(back&&back.count>1000&&back.count<back.area*.9,JSON.stringify(back));
    assert(car.mode==="car"&&!car.selected&&!car.isolated&&!car.accents&&car.projection===part.projection);
    assert(Math.hypot(...car.target.map((v,i)=>v-part.target[i]))>100);
    assert(await el(row).evaluate(b=>document.activeElement===b));
    assert.equal(await el("#scroll").evaluate(e=>e.scrollTop),top);
    await page.keyboard.press("f");await wait();
    const fit=await capture.evaluate(read=>read(true));
    await capture.dispose();
    const fitted=await state();
    assert(Math.hypot(...car.target.map((v,i)=>v-fitted.target[i]))<.01);
    assert(fit&&fit.number!==back.number&&Math.abs(fit.count-back.count)<fit.count*.01,JSON.stringify({back,fit}));
    await pick(row);await pick("#turnRight");
    const manual=await state();
    await pick("#back");
    const kept=await state();
    assert.deepEqual(kept.camera,manual.camera);assert.deepEqual(kept.target,manual.target);
    await pick("#wiringBack");
  }
}

// A wheel change rebuilds Wiring while its results are behind the detail.
async function wheelReturn(page,entry,pick,wait){
  const hash="#wiring?q=centre-console-loom",id="centre-console-loom-rear-switch-tail";
  const el=s=>page.locator(s),sheet=n=>'#wiringResults [data-page="'+n+'"]';
  const target=sheet(105)+' [data-device="4/170"] [data-model="'+id+'"]';
  await page.goto(new URL(hash,entry).href);await wait();
  await page.setViewportSize({width:320,height:568});
  // Both pages list the same part and device. Keep both expanded.
  for(const n of [38,105])await pick(sheet(n)+" summary");
  await el(target).evaluate(b=>b.scrollIntoView({block:"center"}));
  const top=await el("#scroll").evaluate(e=>e.scrollTop);
  await pick(target);await pick('[data-tool="views"]');await pick("#chooseWheels");
  await el("#wheel").selectOption("square20");await wait();
  await pick('[data-tool="parts"]');
  assert.deepEqual(await page.evaluate(()=>[p2Inspect().wheel,p2Inspect().selected]),["square20",id]);
  await pick("#back");
  assert.equal(new URL(page.url()).hash,hash);
  assert.equal(await el("#wiringQuery").inputValue(),"centre-console-loom");
  for(const n of [38,105])assert(await el(sheet(n)).evaluate(d=>d.open));
  assert(await el(target).evaluate(b=>{
    const r=b.getBoundingClientRect();
    return document.activeElement===b&&b.contains(document.elementFromPoint(r.left+r.width/2,r.top+r.height/2));
  }));
  assert(Math.abs(await el("#scroll").evaluate(e=>e.scrollTop)-top)<=1);
}
