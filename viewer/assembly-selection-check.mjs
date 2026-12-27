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
    await page.addInitScript(()=>{
      window.copies=[];
      Object.defineProperty(navigator,"clipboard",{value:{writeText:async text=>window.copies.push(text)}});
    });
    const ready=()=>el("#stage[data-busy=false]").waitFor({timeout:90000});
    const pick=async b=>{if(touch)await b.tap();else await b.click();await ready();};
    const scroll=()=>el("#scroll").evaluate(e=>e.scrollTop);
    const shot=name=>page.screenshot({path:path.join(dest,width+"-"+name+".png"),animations:"disabled"});
    // Hit testing alone misses the pointer-transparent status surface.
    // Keep it outside the whole canvas, including on a retained, zoomed part.
    const checkFeedback=async()=>{
      assert(await el("#feedback").evaluate(box=>{
        const r=box.getBoundingClientRect();
        const clear=b=>!b.width||!b.height||b.right<=r.left||b.left>=r.right||b.bottom<=r.top||b.top>=r.bottom;
        const rows=[...box.querySelectorAll('[role="status"]:not([hidden])')].map(e=>e.getBoundingClientRect());
        return r.width>0&&r.height>0&&r.left>=0&&r.top>=0&&r.right<=innerWidth&&r.bottom<=innerHeight&&
          rows.length&&rows.every(b=>b.height>0&&b.top>=r.top&&b.bottom<=r.bottom&&b.left>=r.left&&b.right<=r.right)&&
          (rows.length===1||rows[0].top>=rows[1].bottom||rows[1].top>=rows[0].bottom)&&
          [...document.querySelectorAll("#car,#bar button,#orbit button,#rail button,#flags button")].every(e=>clear(e.getBoundingClientRect()));
      }),"Keep feedback readable and clear of the scene and controls");
    };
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
    async function wheels(next){
      await pick(el('[data-tool="views"]'));await pick(el("#chooseWheels"));
      if(next){await el("#wheel").selectOption(next);await ready();}
      await pick(el('[data-tool="parts"]'));
    }
    async function checkPosition(id,pos,code,status,{fail=false,swap=false}={}){
      const button=el('[data-position="'+pos+'"] .drawingRefs [data-near="'+id+'"]').filter({hasText:code});
      assert.equal(await button.locator("small").textContent(),code+" · "+statusName[status]);
      await button.evaluate(b=>b.scrollIntoView({block:"center",behavior:"instant"}));
      const before=await scroll(),term=await query.inputValue(),system=await el("#assemblySystem").inputValue();
      const parts=await el("#search").inputValue(),hash=new URL(page.url()).hash;
      async function returned(){
        assert(await button.evaluate(b=>{
          const r=b.getBoundingClientRect();
          return document.activeElement===b&&b.closest("details").open&&
            b.contains(document.elementFromPoint(r.left+r.width/2,r.top+r.height/2));
        }),"Return focus to the visible button for "+id+" "+code);
        assert(Math.abs(await scroll()-before)<=1,"Keep drawing scroll for "+id);
        assert.equal(await query.inputValue(),term);
        assert.equal(await el("#assemblySystem").inputValue(),system);
        assert.equal(await el("#search").inputValue(),parts);
        assert.equal(new URL(page.url()).hash,hash);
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
      if(swap&&width!==320){
        // The second pick came from Show all, against a different Parts query.
        for(const next of ["","square20","study19","study21","factory20"]){
          await wheels(next);
          assert.deepEqual(await page.evaluate(()=>[p2Inspect().wheel,p2Inspect().selected]),[next||"factory20",id]);
          await checkBadge(id,code,status);
          await pick(el("#partReferences .numberLine button"));
          assert.deepEqual(await page.evaluate(()=>window.copies.splice(0)),[code]);
          if(next==="square20"){await pick(el("#back"));await returned();await pick(button);}
        }
      }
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
      await checkPosition(screw,5,"30622925","possible",{swap:true});
      await pick(el("#assemblyBack"));await el("#search").fill("30622925");await pick(el("#assemblyHint"));
      // The hidden Parts query still names the old number. Reuse the same ID.
      await el("#assemblySystem").selectOption("Body & interior");
      await pick(el(".callouts > button.link"));await pick(el('[data-position="5"] .drawingRefs button.link'));
      await checkPosition(screw,5,"31308581","candidate",{swap:true});
      await checkPosition(screw,5,"30622925","possible");
      if(width!==320){
        // A study rim has a different ID. Going back to stock must not revive
        // the old drawing selection or give Copy a replacement number.
        await el("#assemblySystem").selectOption("");await query.fill("32294897");
        await pick(el("#assemblyResults details").filter({hasText:"20-inch alloy rims"}).locator("summary"));
        const rim="front-wheels-front-performance-rim-l";
        const target=el('.drawingRefs [data-near="'+rim+'"]');
        await pick(target);await checkBadge(rim,"32294897","candidate");
        for(const next of ["square20","factory20"]){
          await wheels(next);
          assert.equal(await el("#partId").innerText(),next==="factory20"?rim:"front-wheels-front-study-rim-l");
          assert.match(await el("#partReferences").innerText(),/Choose a reference/);
          assert.equal(await el("#partReferences button, #partReferences code").count(),0);
        }
        await pick(el("#back"));assert(!await target.evaluate(b=>document.activeElement===b));
        await pick(target);await checkBadge(rim,"32294897","candidate");await pick(el("#back"));
      }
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
      await checkPosition(id,pos,code,"possible",{fail:!offline});
      if(!offline){
        // A failed wheel load must restore even a nested reference list that
        // disappeared entirely while the study wheels were being requested.
        const cap="front-wheels-front-centre-cap-l";
        await query.fill("32294899");
        await pick(el('[data-position="1"] .drawingRefs button.link'));
        const choice=el('.drawingRefs [data-near="'+cap+'"]');
        await choice.evaluate(b=>b.scrollIntoView({block:"center",behavior:"instant"}));
        const top=await scroll();
        await pick(choice);await checkBadge(cap,"32294899","candidate");
        await pick(el('[data-tool="views"]'));await pick(el("#chooseWheels"));
        blocking=true;
        await page.route("**/blocks/*.bin",route=>route.fulfill({status:503}),{times:1});
        await el("#wheel").selectOption("square20");
        await el("#stage[data-busy=error]").waitFor();
        assert.equal(await el("#wheel").inputValue(),"factory20");
        const parts=el('[data-tool="parts"]');
        if(touch)await parts.tap();else await parts.press("Enter");
        await checkBadge(cap,"32294899","candidate");
        // Copy must leave the failed load readable and the camera controls clear.
        const copy=el("#partReferences .numberLine button");
        if(touch)await copy.tap();else await copy.press("Enter");
        await el('#toast[role="status"]').waitFor();
        assert.deepEqual(await page.evaluate(()=>window.copies.splice(0)),["32294899"]);
        assert.equal(await el("#toast").innerText(),"Reference copied");
        assert.match(await el("#progress").innerText(),/Geometry group unavailable.*Try the action again/);
        await checkFeedback();
        if(width===320){
          await shot("copy-retry");
          await el("#toast").waitFor({state:"hidden"});
          assert(await el("#stage[data-busy=error]").isVisible());
          assert(await el('#loading[role="status"]').isVisible());
          await checkFeedback();
        }
        await pick(el("#back"));blocking=false;
        assert(await choice.evaluate(b=>document.activeElement===b));
        assert(Math.abs(await scroll()-top)<=1);
      }
      if(width===320){
        const rim="front-wheels-front-performance-rim-l";
        await query.fill("32294897");
        const sheet=el("#assemblyResults details").filter({hasText:"20-inch alloy rims"});
        if(!await sheet.evaluate(e=>e.open))await pick(sheet.locator("summary"));
        await pick(sheet.locator('.drawingRefs [data-near="'+rim+'"]'));await pick(el("#isolate"));
        await pick(el("#partReferences .numberLine button"));
        assert.deepEqual(await page.evaluate(()=>window.copies.splice(0)),["32294897"]);
        await checkFeedback();
        const copy=el("#partReferences .numberLine button"),toast=el("#toast");
        const chosen=()=>page.evaluate(()=>getSelection().toString());
        const deny=async()=>{
          await page.evaluate(()=>{navigator.clipboard.writeText=async()=>{throw Error("Clipboard denied");};});
          await copy.tap();
          assert.equal(await chosen(),"32294897");
          assert.equal(await toast.innerText(),"Text selected. Use Copy.");
          await checkFeedback();
        };
        // Repeated taps can settle in either order. A stale denial must
        // neither steal the selection nor replace a newer confirmation.
        await page.evaluate(()=>{
          window.pending=[];
          navigator.clipboard.writeText=()=>new Promise((resolve,reject)=>pending.push({resolve,reject}));
        });
        await copy.tap();await copy.tap();
        await page.evaluate(()=>pending[1].resolve());
        await page.evaluate(()=>pending[0].reject());
        assert.equal(await toast.innerText(),"Reference copied");
        assert.equal(await chosen(),"");
        await copy.tap();
        await pick(el('[data-tool="views"]'));
        await page.evaluate(()=>pending[2].reject());
        assert(await toast.isHidden());
        assert.equal(await chosen(),"");
        await pick(el('[data-tool="parts"]'));
        await deny();
        await page.evaluate(()=>new Promise(resolve=>{
          document.addEventListener("selectionchange",()=>resolve(),{once:true});
          getSelection().removeAllRanges();
        }));
        assert(await toast.isHidden(),"Losing the selection cancels the manual Copy instruction");
        await page.setViewportSize({width:568,height:320});
        await copy.evaluate(b=>b.scrollIntoView({block:"center",behavior:"instant"}));
        assert(await copy.evaluate(b=>{
          const row=b.parentElement,label=row.querySelector("small").firstChild;
          const word=document.createRange(),r=b.getBoundingClientRect();
          word.setStart(label,label.data.indexOf("Candidate"));word.setEnd(label,label.length);
          return word.getClientRects().length===1&&row.scrollWidth<=row.clientWidth&&
            r.width>=36&&r.height>=40&&b.contains(document.elementFromPoint(r.x+r.width/2,r.y+r.height/2));
        }),"Keep Candidate together and Copy reachable in the narrow drawer");
        // Chromium retains the fallback across a collapse. A replacement
        // range with identical boundaries must survive a successful ID copy.
        for(const reselect of [false,true]){
          await deny();await pick(el("#collapse"));await pick(el("#reveal"));
          assert.equal(await chosen(),"32294897");
          await page.evaluate(reselect=>{
            const s=getSelection();
            if(reselect){
              window.userRange=s.getRangeAt(0).cloneRange();
              s.removeAllRanges();s.addRange(userRange);
            }
            window.pending=[];
            navigator.clipboard.writeText=text=>new Promise((resolve,reject)=>pending.push({text,resolve,reject}));
          },reselect);
          await copy.tap();await el("#copyId").tap();
          assert.equal(await chosen(),"32294897");
          assert.deepEqual(await page.evaluate(()=>pending.map(p=>p.text)),["32294897",rim]);
          await page.evaluate(()=>pending[1].resolve());
          await page.evaluate(()=>pending[0].reject());
          assert.equal(await toast.innerText(),"Component ID copied");
          assert.equal(await chosen(),reselect?"32294897":"");
          if(reselect)assert(await page.evaluate(()=>getSelection().getRangeAt(0)===userRange));
        }
        await page.evaluate(()=>getSelection().removeAllRanges());
        await page.setViewportSize({width,height});
        await page.evaluate(()=>{navigator.clipboard.writeText=async text=>window.copies.push(text);});
        await pick(copy);
        if(!offline){
          await pick(el('[data-tool="views"]'));await pick(el("#chooseWheels"));
          blocking=true;
          const gate=Promise.withResolvers();
          await page.route("**/blocks/*.bin",async route=>{await gate.promise;await route.fulfill({status:503});},{times:1});
          await el("#wheel").selectOption("study19");
          try{await el("#loading").waitFor();await checkFeedback();}finally{gate.resolve();}
          await el("#stage[data-busy=error]").waitFor();await checkFeedback();
          await el('[data-tool="parts"]').tap();await el("#partReferences .numberLine button").tap();
          await el("#toast").waitFor();await checkFeedback();
          await el("#toast").waitFor({state:"hidden"});await checkFeedback();
          await el("#car").press("f");await checkFeedback();
          assert.match(await el("#progress").innerText(),/Try the action again/);
          assert.equal(await page.evaluate(()=>p2Inspect().isolated.id),rim);
          await deny();
          await el("#collapse").tap();
          assert(await toast.isHidden());
          await el("#reveal").tap();await checkFeedback();
          await page.evaluate(()=>{navigator.clipboard.writeText=async text=>window.copies.push(text);});
          await copy.tap();
          assert.equal(await toast.innerText(),"Reference copied");
          await el("#collapse").tap();
          for(const viewport of [{width:568,height:320},{width,height}]){
            await page.setViewportSize(viewport);
            assert(await toast.isVisible()&&await el("#loading").isVisible());
            assert(await el("#feedback").evaluate(e=>{
              const r=e.getBoundingClientRect(),show=document.getElementById("reveal").getBoundingClientRect();
              return r.height>0&&r.top>=0&&r.bottom<=35&&r.right<=show.left;
            }),"Fit both messages in the upper margin when the controls are hidden");
          }
          await el("#reveal").tap();await checkFeedback();
          await deny();
          await el('[data-tool="views"]').tap();await el("#chooseWheels").tap();
          assert(await toast.isHidden());
          assert.match(await el("#progress").innerText(),/Try the action again/);
          await el("#wheel").selectOption("study19");await ready();
          assert.equal(await page.evaluate(()=>p2Inspect().isolated.id),"front-wheels-front-study-rim-l");
          assert(await el("#loading").isHidden());
          await pick(el('[data-tool="parts"]'));
          assert.match(await el("#partReferences").innerText(),/Choose a reference/);
          assert.equal(await copy.count(),0);
          assert.equal(await chosen(),"");
          assert(await toast.isHidden());
        }
      }
      if(offline)assert.equal(blocks.length,0);
      assert.deepEqual(errors,[]);
    }finally{await context.close();}
  }
}finally{await browser.close();}
