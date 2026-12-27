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
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
try{
  for(const [width,height,query,id,input,change] of [
    [320,568,"30622725",bolt,"touch"],[390,844,"lift plate bolt",bolt,"touch"],
    [1440,900,"30622725",bolt,"keyboard"],[1440,900,"lift plate bolt",bolt,"mouse"],
    [320,568,"centre-console-loom",loom,"touch"],
    [320,568,"30622725",bolt,"touch","scroll"],[390,844,"30622725",bolt,"touch","replace"]
  ]){
    const touch=input==="touch",errors=[],blocks=[];
    const page=await browser.newPage({viewport:{width,height},isMobile:touch,hasTouch:touch,serviceWorkers:"block"});
    page.setDefaultTimeout(30000);
    const el=s=>page.locator(s),button=el('#results [data-id="'+id+'"]');
    const ready=()=>el("#stage[data-busy=false]").waitFor({timeout:90000});
    const hash="#parts?q="+encodeURIComponent(query);
    const sample=()=>button.evaluate(b=>{
      const r=b.getBoundingClientRect(),x=r.x+r.width/2,y=r.y+r.height/2;
      const field=id=>document.getElementById(id);
      return {x,y,top:field("scroll").scrollTop,focus:document.activeElement===b,
        hit:b.contains(document.elementFromPoint(x,y)),query:field("search").value,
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
      await button.evaluate((b,keyboard)=>{
        b.scrollIntoView({block:"center",behavior:"instant"});
        if(keyboard)b.focus({preventScroll:true});
      },input==="keyboard");
      const before=await sample(),start=blocks.length;
      assert(before.hit&&before.top>0);
      assert.equal(before.query,query);assert.equal(before.hash,hash);
      if(id===bolt)assert.equal(before.status,"possible");
      const returned=async()=>{
        // No locator click, focus or scroll before measuring the return.
        const row=await sample();
        assert(row.focus&&row.hit&&Math.abs(row.top-before.top)<=1,JSON.stringify({before,row}));
        assert(Math.abs(row.y-before.y)<=1);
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
          await el("#search").fill("3168 8222");
          await el('#results [data-id="greenhouse-windscreen"]').tap();await ready();
          const loaded=await page.evaluate(()=>p2Inspect().loaded);
          gate.resolve();
          await page.waitForFunction(n=>p2Inspect().loaded<n,loaded);
          assert.equal(await page.evaluate(()=>p2Inspect().selected),"greenhouse-windscreen");
          assert.equal(await el("#stage").getAttribute("data-busy"),"false");
          assert.equal(await el("#search").inputValue(),"3168 8222");
          assert(await el("#back").evaluate(b=>document.activeElement===b));
        }
        assert.equal(blocks.filter(([,status])=>status===503).length,1);
        assert.deepEqual(errors,[]);
        const moved=await page.evaluate(()=>({
          selected:p2Inspect().selected,top:document.getElementById("scroll").scrollTop,
          focus:document.activeElement.id||document.activeElement.tagName,query:document.getElementById("search").value
        }));
        console.log(JSON.stringify({width,height,input,id,change,before,moved,blocks,errors}));
        continue;
      }
      await el("#stage[data-busy=error]").waitFor();
      const failed=await returned();
      assert.match(await el("#progress").innerText(),/Geometry group unavailable.*Try the action again/);
      assert.equal(blocks.length,start+1);
      assert.equal(blocks.at(-1)[1],503);
      assert(await page.evaluate(()=>p2Inspect().preview&&!p2Inspect().selected&&!p2Inspect().loaded));
      if(width===320)await page.screenshot({path:path.join(dest,id+".png")});
      injecting=false;
      await pick(before);await ready();
      assert.equal(await el("#partId").textContent(),id);
      const selected=await page.evaluate(()=>p2Inspect().selected);
      assert.equal(selected,id);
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
      console.log(JSON.stringify({width,height,input,id,before,failed,selected,back,blocks,errors,
        stl:file.suggestedFilename(),bytes:bytes.length,sha256:createHash("sha256").update(bytes).digest("hex")}));
    }finally{await page.close();}
  }
}finally{await browser.close();}
