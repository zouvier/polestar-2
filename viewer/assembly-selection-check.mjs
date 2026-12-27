// Run against the matching local stream URL or the standalone file URL.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {fileURLToPath} from "node:url";
import {chromium} from "playwright";
import {drawingReferences,findAssemblies} from "./assembly-index.js";
import {references,statusName} from "./part-numbers.js";

const [url,dest="output/playwright/assembly-selection"]=process.argv.slice(2);
const entry=new URL(url),offline=entry.protocol==="file:";
assert(offline||["localhost","127.0.0.1"].includes(entry.hostname));
fs.mkdirSync(dest,{recursive:true});

// Check every direct button, including shared codes, against its own group.
const stock=references("factory20"),links=drawingReferences(stock.byId);
let buttons=0;
for(const {table} of findAssemblies()){
  for(const [pos,values] of Object.entries(table.positions))for(const value of values){
    for(const [id,status] of links.links(table,value,pos)||[]){
      const ref=stock.search(value).matchingReference(stock.byId.get(id));
      assert.equal(ref.number,value,id);assert.equal(ref.status,status,id+" "+value);
      buttons++;
    }
  }
}
console.log(buttons,"number and confidence pairs checked");
const screw="cargo-sill-catch-screw-l",bolt="window-lifts-rear-door-lift-plate-bolt-12-r";
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
try{
  for(const [width,height] of [[1440,900],[390,844],[320,568]]){
    const touch=width<1000,errors=[],blocks=[];
    const context=await browser.newContext({viewport:{width,height},isMobile:touch,hasTouch:touch,offline,serviceWorkers:"block"});
    await context.route("**/*",route=>{
      const u=new URL(route.request().url());
      if(["data:","blob:"].includes(u.protocol)||(offline?u.protocol==="file:"&&fileURLToPath(u)===fileURLToPath(entry):u.origin===entry.origin))
        return route.continue();
      errors.push("Unexpected request "+u.href);return route.abort();
    });
    const page=await context.newPage(),el=s=>page.locator(s);
    const ready=()=>el("#stage[data-busy=false]").waitFor({timeout:90000});
    const pick=async b=>{if(touch)await b.tap();else await b.click();await ready();};
    const scroll=()=>el("#scroll").evaluate(e=>e.scrollTop);
    const shot=name=>page.screenshot({path:path.join(dest,width+"-"+name+".png"),animations:"disabled"});
    const query=el("#assemblyQuery");
    let blocking=false;
    page.on("request",r=>{if(r.url().includes("/blocks/"))blocks.push(r.url());});
    page.on("pageerror",e=>errors.push(e.message));
    page.on("console",m=>{
      if(m.type()==="error"&&!(blocking&&/status of 503|^Error: Geometry group unavailable/.test(m.text())))errors.push(m.text());
    });
    const checkBadge=async(id,code,status)=>{
      assert.equal(await el("#partId").textContent(),id);
      const badge=el("#partReferences .numberLine");
      assert.equal(await badge.innerText(),code+"\nOE · "+(status==="candidate"?"Candidate":statusName[status]));
      assert.equal(await badge.locator("button").getAttribute("aria-label"),"Copy OE reference "+code);
    };
    async function checkPosition(id,pos,code,status,fail=false){
      const button=el('[data-position="'+pos+'"] .drawingRefs [data-near="'+id+'"]').filter({hasText:code});
      assert.equal(await button.locator("small").textContent(),code+" · "+statusName[status]);
      await button.evaluate(b=>b.scrollIntoView({block:"center",behavior:"instant"}));
      const before=await scroll(),term=await query.inputValue();
      async function returned(){
        assert(await button.evaluate(b=>{
          const r=b.getBoundingClientRect();
          return document.activeElement===b&&b.closest("details").open&&
            b.contains(document.elementFromPoint(r.left+r.width/2,r.top+r.height/2));
        }),"Return focus to the visible button for "+id+" "+code);
        assert(Math.abs(await scroll()-before)<=1,"Keep drawing scroll for "+id);
        assert.equal(await query.inputValue(),term);
      }
      if(fail){
        assert(before>1000);
        const start=blocks.length;
        blocking=true;
        await page.route("**/blocks/*.bin",route=>route.fulfill({status:503}),{times:1});
        if(touch)await button.tap();else await button.press("Enter");
        await el("#stage[data-busy=error]").waitFor();
        // No centering or locator action before testing the failed selection.
        await returned();
        assert.match(await el("#progress").innerText(),/Geometry group unavailable.*Try the action again/);
        assert(!await page.evaluate(()=>p2Inspect().selected));
        await shot("blocked");blocking=false;
        await page.keyboard.press("Enter");await ready();
        assert.equal(blocks.length,start+2);assert.equal(blocks.at(-1),blocks.at(-2));
      }else{
        if(touch)await button.tap();else await button.press("Enter");
        await ready();
      }
      assert(await el("#back").evaluate(b=>document.activeElement===b));
      await checkBadge(id,code,status);
      if(id===screw){
        assert.deepEqual(await el("#partReferences .reference").evaluateAll(rows=>rows.map(r=>
          [r.querySelector("code").textContent,r.querySelector("small").textContent])),[
          ["30622925","OE reference · Possible match"],["31308581","OE reference · Candidate / variant"]]);
        for(const action of ["#isolate","#inContext"]){
          await pick(el(action));await checkBadge(id,code,status);
        }
        if(code==="30622925")await shot("possible");
      }
      if(!touch){await page.keyboard.press("Escape");await ready();}
      else await pick(el("#partAssemblies"));
      await returned();
      console.log(width,id,code,status,before,"px",fail?"after retry":"");
    }
    try{
      await page.goto(new URL("#diagrams?q=30622925",entry).href,{timeout:90000});await ready();
      await checkPosition(screw,5,"30622925","possible");
      await pick(el("#assemblyBack"));await el("#search").fill("30622925");await pick(el("#assemblyHint"));
      // The hidden Parts query still names the old number. Reuse the same ID.
      await pick(el(".callouts > button.link"));await pick(el('[data-position="5"] .drawingRefs button.link'));
      await checkPosition(screw,5,"31308581","candidate");
      await checkPosition(screw,5,"30622925","possible");
      await pick(el("#assemblyBack"));assert.equal(await el("#search").inputValue(),"30622925");
      await el("#search").fill(screw);await pick(el('#results [data-id="'+screw+'"]'));
      await checkBadge(screw,"31308581","candidate");
      await page.reload({timeout:90000});await ready();
      assert.equal(await query.inputValue(),"30622925");
      const carrier=stock.byId.has(bolt);
      const [name,code,pos,id]=carrier?["Window regulators","30622725",13,bolt]:
        ["Exterior mouldings","30622612",7,"cladding-rear-door-blade-clip-9-l"];
      await query.fill(code);
      const sheet=el("#assemblyResults details").filter({hasText:name});
      await pick(sheet.locator("summary"));
      for(const p of [5,pos])await pick(sheet.locator('[data-position="'+p+'"] .drawingRefs button.link'));
      await checkPosition(id,pos,code,"possible",!offline);
      if(offline)assert.equal(blocks.length,0);
      assert.deepEqual(errors,[]);
    }finally{await context.close();}
  }
}finally{await browser.close();}
