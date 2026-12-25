// Exercise the actual bundled car. Operate controls via pointer, touch,
// range keys and downloads, with one document and no network in each run.
import {chromium} from "playwright";
import {createHash} from "node:crypto";
import assert from "node:assert/strict";
import {pathToFileURL} from "node:url";
import path from "node:path";
import fs from "node:fs";

const root=path.resolve(process.argv[2]||"out/P2-v2");
const directory=path.resolve(process.argv[3]||path.join(root,"previews/survey"));
const url=pathToFileURL(path.join(root,"Open model.html")).href;
const json=file=>JSON.parse(fs.readFileSync(path.join(root,file)));
const fixtures=path.join(root,"reports/tests/synthetic-probes");
const output=path.join(root,"reports/tests/surface");
const app=path.resolve(process.argv[4]||"build/p2");
import {execFileSync} from "node:child_process";
import {parsePoints,probeSTL,summary,pointCSV,profileDXF,profilePaths,pointSection} from "./probes.js";
const catalog=new Map(json("reports/parts.json").components.map(r=>[r.component_id,{...r,mm:true}]));
const digest=b=>createHash("sha256").update(b).digest("hex");
fs.mkdirSync(directory,{recursive:true});
fs.mkdirSync(output,{recursive:true});
function probeControls(){
  const doc=json("reports/tests/synthetic-probes/comparison.json");
  const lookup=id=>catalog.get(id);
  const table=parsePoints(JSON.stringify(doc),null,lookup);
  const raw=parsePoints(fs.readFileSync(path.join(fixtures,"synthetic.csv"),"utf8"),null,lookup);
  let nodes=0;
  for(const r of table.rows){
    const bytes=fs.readFileSync(path.join(root,catalog.get(r.component_id).stl));
    const data=bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength);
    const input=raw.rows.find(row=>r.id===row.id);
    probeSTL(data,[r,input]);assert.equal(input.delta_mm,r.delta_mm);
    assert(Math.abs(r.delta_mm-r.reported.delta_mm)<1e-6);
    const sec=pointSection(data,r),pathData=profilePaths(sec.lines,sec.pos);
    assert(sec.lines.length>10&&pathData.loops.length>0);
    fs.writeFileSync(path.join(output,r.id+".dxf"),profileDXF(data,r,"Synthetic test"));
    nodes+=sec.lines.length;
  }
  const stats=summary(table.rows);
  assert.equal(stats.hits,9);assert.equal(stats.misses,0);
  assert(Math.abs(stats.rms-doc.statistics_mm.rms)<1.e-8);
  const row=raw.rows[0],csv=pointCSV([row]);
  assert.equal(parsePoints(csv,null,lookup).rows[0].id,row.id);
  const bad=structuredClone(doc);bad.components[row.component_id].stl_crc32^=1;
  assert.throws(()=>parsePoints(JSON.stringify(bad),null,lookup),/differs/);
  for(const test of [csv+csv.split("\r\n")[1],csv.replace("left","leftward"),
                   csv.replace(row.id,"=1"),csv.replace(row.id,"#bad"),csv.replace("1810","5e999"),
                   csv.replace("1810",""),csv.replace(row.component_id,"unavailable")])
    assert.throws(()=>parsePoints(test,null,lookup));
  return {views:new Set(raw.rows.map(r=>r.view)).size,sections:raw.rows.length,segments:nodes,
          rejected_files:8,points:stats};
}
const controls=probeControls();
const browser=await chromium.launch({channel:"chrome",headless:true,
  args:["--disable-background-timer-throttling","--disable-renderer-backgrounding"]});
const trials=[];
async function check(mobile){
  const viewport=mobile?{width:390,height:844}:{width:1480,height:864};
  const context=await browser.newContext({viewport,hasTouch:mobile,isMobile:mobile,acceptDownloads:true,
    reducedMotion:mobile?"reduce":"no-preference"});
  await context.setOffline(true);
  const page=await context.newPage();
  page.setDefaultTimeout(35000);
  const errors=[],network=[],images={},counts={};
  const label=mobile?"phone":"desktop";
  page.on("pageerror",e=>errors.push(e.message));
  page.on("console",m=>{if(m.type()==="error")errors.push(m.text().slice(0,300));});
  page.on("request",r=>{if(/^https?:/i.test(r.url()))network.push(r.url());});
  const frame=()=>page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))));
  const get=()=>page.evaluate(()=>window.p2Inspect());
  const wait=async()=>{
    await page.waitForFunction(()=>window.p2Inspect&&document.getElementById("stage").dataset.busy==="false"&&p2Inspect().visible);
    await frame();
  };
  async function ready(location){
    await page.goto(location,{waitUntil:"domcontentloaded"});
    await wait();
    console.log(label,new URL(location).hash);
  }
  async function click(id){
    const target=page.locator(/^[.#\[]/.test(id)?id:"#"+id);
    if(mobile)await target.tap();else await target.click();
    await wait();
  }
  async function shot(name){
    await frame();
    const file=path.join(directory,label+"-"+name+".png");
    images[path.basename(file)]=digest(await page.screenshot({path:file,scale:"css"}));
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1&&
      document.querySelector("#scroll").scrollWidth<=document.querySelector("#scroll").clientWidth+1));
  }
  try{
    await ready(url+'#survey');
    const idle=async()=>{await page.waitForFunction(()=>p2Inspect().survey&&!p2Inspect().survey.working);await wait()};
    await idle();assert.equal((await get()).survey.stats.hits,15);
    await shot('overview');await click("framePoint");
    await page.waitForFunction(()=>document.querySelector("#surveyPins .cutMesh path"));await frame();
    assert((await get()).clip&& (await get()).survey.detail);await shot("slice");
    await click("prevPoint");assert((await get()).survey.detail);
    await page.waitForFunction(()=>document.querySelector("#surveyPins .cutMesh path"));await shot("neighbor");
    const dx=page.waitForEvent("download");await click("spotDXF");const df=await dx;
    await df.saveAs(path.join(output,label+'-sample.dxf'));assert(df.suggestedFilename().endsWith('-YZ-mm.dxf'));
    await click("frameSurvey");assert(!(await get()).clip);
    const feeder=async(name,data)=>{await page.locator("#pointsInput").setInputFiles({name,mimeType:name.endsWith('.json')?'application/json':'text/csv',buffer:Buffer.from(data)});};

    const report=JSON.parse(fs.readFileSync(path.join(fixtures,"comparison.json")));
    await feeder('p2-comparison.json',JSON.stringify(report));
    await page.waitForFunction(()=>p2Inspect().survey?.kind==="json");await idle();assert.equal((await get()).survey.stats.hits,9);
    for(const k of [1,2,3,4,5,6,7,8,0]){
      await page.selectOption('#pointSelect',String(k));await idle();
      let r=(await get()).survey.point;assert.equal(r.id,report.samples[k].id);
      assert(Math.abs(r.delta-report.samples[k].delta_mm)<1e-6);
    }
    await shot("comparison");
    const captured=report.samples[0];captured.model_mm[1]+=1;
    await feeder("bad.json",JSON.stringify(report));
    await page.waitForFunction(()=>document.querySelector("#surveyNotice").textContent.includes("disagrees"));await idle();
    assert.equal((await get()).survey.point.id,report.samples[0].id);
    await feeder("miss.csv","id,view,x_mm,y_mm,z_mm,component_id\ntest-miss,right,2303,20,1470,panels-front-door-r\n");
    await page.waitForFunction(()=>p2Inspect().survey?.kind==="csv");await idle();
    assert.equal((await get()).survey.stats.misses,1);assert(await page.isDisabled("#spotDXF"));await shot("miss");
    await click("forgetSpots");await click("pickSpot");
    const rect=await page.locator("#car").boundingBox();if(mobile)await page.touchscreen.tap(rect.x+rect.width*.53,rect.y+rect.height*.55);
      else await page.mouse.click(rect.x+rect.width*.53,rect.y+rect.height*.55);
    await page.waitForFunction(()=>!!p2Inspect().survey?.draft);await shot("pick");
    const draft=(await get()).survey.draft;await page.fill("#spotValue",String(draft[1]+.528));
    await click("spotEntry button");assert(Math.abs((await get()).survey.point.delta-.528)<1e-6);await shot("own");
    const dl=page.waitForEvent("download");await click("saveSpots");const csv=await dl;
    const file=path.join(output,label+"-synthetic.csv");
      await csv.saveAs(file);
      const reportName=path.join(output,label+"-compare.json");
      execFileSync(app,["compare","--bundle",root,"--part","panels-front-door-r","--points",file,"--out",reportName]);
      const sample=JSON.parse(fs.readFileSync(reportName)).samples[0];
      assert(Math.abs(sample.delta_mm-.528)<1.e-7);
    await click("backPart");assert(!(await get()).survey&&!((await get()).clip));await click("checkPart");await idle();await shot("empty");
    await feeder("own.csv",fs.readFileSync(file));await page.waitForFunction(()=>p2Inspect().survey?.kind==="csv");await idle();
    assert(Math.abs((await get()).survey.point.delta-.528)<1e-6);
    await click("framePoint");await click("backPart");assert(!(await get()).survey&&!((await get()).clip));
    assert.deepEqual(errors,[]);assert.deepEqual(network,[]);
    trials.push({viewport,images,model_offset_mm:sample.delta_mm,downloads:2});
    console.log(label,"surface check passed");
  }finally{await context.close();}
}
try{
  await check(true);await check(false);
  const report={fit_verified:false,source:"Synthetic comparisons only",controls,trials,
    viewer_sha256:digest(fs.readFileSync(path.join(root,"Open model.html")))};
  fs.writeFileSync(path.join(root,"reports/surface-check.json"),JSON.stringify(report,null,2)+"\n");
}finally{await browser.close();}
