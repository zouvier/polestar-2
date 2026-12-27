// Use the matching stream or standalone document. No traffic to the catalogue or PDF host.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {fileURLToPath} from "node:url";
import {chromium} from "playwright";
import tables from "../config/assemblies.json" with {type:"json"};
import {sourceLink} from "./assembly-index.js";
import {pdfPage} from "./wiring.js";

const [url,root,dest="output/playwright/diagrams"]=process.argv.slice(2);
assert(url&&root,"Pass the viewer URL and matching model directory");
const entry=new URL(url),offline=entry.protocol==="file:";
assert(offline||["localhost","127.0.0.1"].includes(entry.hostname)||entry.href==="https://zouvier.github.io/polestar-2/");
const stock=JSON.parse(fs.readFileSync(path.join(root,"reports/parts.json"))).components;
const ids=new Set(stock.map(r=>r.component_id));
for(const t of tables)for(const id of t.near)assert(ids.has(id),id);
fs.mkdirSync(dest,{recursive:true});
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
try{
  for(const [label,width,height] of [["desktop",1440,900],["phone",390,844]]){
    const touch=label==="phone",errors=[],blocks=[];
    const context=await browser.newContext({viewport:{width,height},isMobile:touch,hasTouch:touch,offline,serviceWorkers:"block"});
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
    const pick=async s=>{if(touch)await el(s).tap();else await el(s).click();await wait();};
    const seek=q=>el("#assemblyQuery").fill(q);
    const scroll=()=>el("#scroll").evaluate(e=>e.scrollTop);
    const rows=el("#assemblyResults details");
    const shot=async name=>{
      assert(await el("#scroll").evaluate(e=>e.scrollWidth<=e.clientWidth+1&&document.body.scrollWidth<=innerWidth),name);
      await page.screenshot({path:path.join(dest,label+"-"+name+".png"),animations:"disabled"});
    };
    try{
      await page.goto(url+"#parts",{timeout:90000});await wait();
      await el("#assemblyShortcut").waitFor();
      const start=blocks.length;
      await shot("home");await pick("#assemblyShortcut");
      assert.equal(await rows.count(),tables.length);
      assert.match(await el("#assemblyCount").innerText(),/4,139/);
      assert.deepEqual(await rows.evaluateAll(a=>a.map(r=>r.dataset.sheet)),tables.map(t=>t.sheet));
      await rows.last().locator("summary").scrollIntoViewIfNeeded();assert(await scroll()>2000);
      await seek("front bumper wiring");assert.equal(await rows.count(),1);
      assert.equal(await scroll(),0);
      await seek("32 301 649");await shot("number");
      const front=tables.find(t=>t.name==="Front bumper harness");
      const found=el(".callouts .found");
      assert.equal(await found.innerText(),"32301649");
      // Exercise both clipboard paths without changing the desktop clipboard.
      await page.evaluate(deny=>{
        Object.defineProperty(navigator,"clipboard",{value:{writeText:async text=>{
          if(deny)throw new DOMException("Denied","NotAllowedError");
          window.copiedNumber=text;
        }}});
      },touch);
      await pick(".callouts .found");
      assert.equal(await page.evaluate(denied=>denied?getSelection().toString():window.copiedNumber,touch),"32301649");
      assert.equal(await found.evaluate(b=>b.closest("[data-position]").dataset.position),"1");
      assert.equal(await el(".drawingBody>a").getAttribute("href"),sourceLink(front.sheet));
      assert.deepEqual(await el(".drawingLinks a").evaluateAll(a=>a.map(e=>e.href)),front.wiring.map(pdfPage));
      await pick(".callouts button.link");
      assert.deepEqual(await el(".callouts div button").allTextContents(),front.positions["1"]);
      await seek("31395156");assert.equal(await el("[data-near]").count(),0);
      assert.equal(await found.innerText(),"31395156");
      await seek("32294429");assert.match(await el(".drawingBody").innerText(),/Different configuration/);
      await seek("32310773");assert.equal(await found.innerText(),"VOLVO-32310773");
      await seek("30622715");assert.equal(await rows.count(),6);
      await el("#assemblySystem").selectOption({label:"Transmission"});
      assert.equal(await rows.count(),0);
      await pick("#assemblyClear");assert.equal(await rows.count(),tables.length);
      assert.equal(blocks.length,start,"Opening drawings must not load additional geometry");
      // A recorded match is selectable from its own position. Return to
      // the same expanded row with the uncertainty and selection intact.
      const seal="door-seals-front-door-glass-run-l";
      await seek("30622612");
      const shared=rows.filter({hasText:"Exterior mouldings"});
      await shared.locator("summary").click();
      const pos=shared.locator('[data-position="5"] .drawingRefs');
      await pos.locator("button.link").click();
      assert.equal(await pos.locator("[data-near]").count(),44);
      assert.match(await pos.innerText(),/several positions/);
      assert.equal(await shared.locator('[data-position="7"] [data-near]').count(),0);
      await seek("31108768");
      const direct='.drawingRefs [data-near="'+seal+'"]';
      assert.match(await el(direct).innerText(),/31108768 · Possible match/);
      await shot("reference");await pick(direct);
      assert.equal(await el("#partId").textContent(),seal);
      await pick("#partAssemblies");
      assert(await el(direct).evaluate(b=>document.activeElement===b));
      assert.equal(await el("#assemblyQuery").inputValue(),"31108768");
      await pick("#assemblyBack");await el("#search").fill(seal);
      await pick('#results [data-id="'+seal+'"]');
      await pick("#partAssemblies");
      assert.equal(await el(".callouts .found").textContent(),"31108768");
      await pick("#assemblyBack");await el("#search").fill("");await pick("#assemblyShortcut");
      await pick("#assemblyBack");assert(await el("#assemblyShortcut").isVisible());
      // A catalogue-only number must work in both searches without inheriting an ID.
      for(const tab of ["all","numbered"]){
        await pick('[data-browse="'+tab+'"]');
        await el("#search").fill("31688286");
        assert.equal(await el("#results [data-id]").count(),0);
        assert.doesNotMatch(await el("#results").innerText(),/No matches/);
        await pick("#assemblyHint");
        assert.equal(await el("#assemblyQuery").inputValue(),"31688286");
        await pick("#assemblyBack");assert.equal(await el("#search").inputValue(),"31688286");
        await el("#search").fill("");
      }
      await page.evaluate(()=>{location.hash="diagrams?q=front%20bumper%20loom";});
      await el("#assemblyQuery").waitFor();await wait();
      assert.equal(await el("#assemblyQuery").inputValue(),"front bumper loom");
      const target=front.near[0],anchor='[data-near="'+target+'"]';
      await el(anchor).scrollIntoViewIfNeeded();
      await shot("location");await pick(anchor);
      assert.equal(await el("#partId").textContent(),target);
      await pick("#isolate");assert.equal(await page.evaluate(()=>p2Inspect().visible),1);
      await pick("#inContext");await pick("#partAssemblies");
      assert.equal(await el("#assemblyQuery").inputValue(),"front bumper loom");
      assert(await el(anchor).evaluate(b=>document.activeElement===b&&b.closest("details").open));
      const now=blocks.length;await pick(anchor);await pick("#back");
      assert.equal(blocks.length,now,"Reopening a location must use the cached selection");
      await page.keyboard.press("Escape");assert.equal(await el("#assemblyQuery").inputValue(),"");
      await page.keyboard.press("Escape");assert(await el("#search").isVisible());
      await el("#search").fill(target);await pick('#results [data-id="'+target+'"]');
      await pick("#partAssemblies");assert(await el("#assemblyContext").isVisible());
      assert.equal(await rows.count(),tables.filter(t=>t.near.includes(target)).length);
      await pick("#assemblyBack");assert.equal(await el("#search").inputValue(),target);
      assert.deepEqual(errors,[]);
      console.log(label,tables.length,"diagrams, exact numbers, options, wiring links, stock selection and return passed");
    }catch(e){
      await page.screenshot({path:path.join(dest,label+"-failed.png")});
      console.error(errors);throw e;
    }finally{await context.close();}
  }
}finally{await browser.close();}
