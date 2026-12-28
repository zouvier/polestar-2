// Run against a locally assembled site with index.html and blocks/.
// node viewer/exterior-motion-check.mjs <site-directory>
import assert from "node:assert/strict";
import {join} from "node:path";
import {chromium} from "playwright";

const site=process.argv[2],root="http://127.0.0.1/";
assert(site,"Supply a local site directory");
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const args=["--disable-background-networking","--enable-gpu","--num-raster-threads=1"];
if(process.platform==="darwin")args.push("--use-gl=angle","--use-angle=metal");
const browser=await chromium.launch({headless:true,executablePath,args});
try{
  const page=await browser.newPage({viewport:{width:1440,height:900},offline:true,serviceWorkers:"block"});
  const errors=[];
  page.on("pageerror",e=>errors.push(e.message));
  await page.route("**/*",route=>{
    const path=route.request().url().slice(root.length);
    if(!route.request().url().startsWith(root)||path&&!/^blocks\/[a-f0-9]{64}\.bin$/.test(path)){
      errors.push("Unexpected request");return route.abort();
    }
    return route.fulfill({path:join(site,path||"index.html")});
  });
  const door="panels-front-door-l",glass="side-glass-front-door-glass-l";
  const seats=["l","r"].map(c=>"front-seats-seatback-shell-"+c);
  const belts=["l","r"].map(c=>"front-seats-gold-webbing-"+c);
  async function read(){
    await page.locator("#stage[data-busy=false]").waitFor({timeout:90000});
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
    const s=await page.evaluate(ids=>p2Inspect(ids),[door,glass,...seats,...belts]);
    assert.equal(s.exterior?.triangles,530350);
    assert(s.surfaces.some(m=>m.id===door&&m.kind==="paint"&&m.visible));
    assert(s.surfaces.some(m=>m.id===glass&&m.kind==="glass"&&m.visible));
    return s;
  }
  const click=async selector=>{await page.locator(selector).click();return read();};
  const tool=t=>click('[data-tool="'+t+'"]');
  const range=async(id,key)=>{await page.locator("#"+id).press(key);return read();};
  async function parked(s){
    assert(s.preview);
    assert(await page.locator("#positionFlag").isHidden());
    for(const side of ["l","r"]){
      assert.equal(s.channels["front-seat-"+side],55);
      assert.equal(await page.locator("#front-seat-"+side).inputValue(),"55");
    }
    for(const k of seats)assert(Math.abs(s.matrices[k][12]-.1188)<1e-7);
    for(const k of belts)assert.equal(s.matrices[k][12],0);
  }
  await page.goto(root,{timeout:90000});
  const start=await read();
  await parked(start);
  await page.mouse.click(850,465);
  const pick=await read();
  assert.equal(pick.selected,door);
  assert.equal(pick.strength,1);
  assert.deepEqual(pick.camera,start.camera);
  assert.deepEqual(pick.target,start.target);
  await tool("views");await tool("motion");
  const open=await range("front-door-l","End");
  assert(!open.preview);
  assert.notDeepEqual(open.matrices[door],start.matrices[door]);
  const down=await range("front-window-l","End");
  assert.notDeepEqual(down.matrices[glass],open.matrices[glass]);
  assert.deepEqual(down.matrices[door],open.matrices[door]);
  assert.equal((await tool("parts")).selected,door);
  await tool("explode");
  assert.notDeepEqual((await range("explode","End")).matrices[door],open.matrices[door]);
  await click("#assemble");
  const cut=await tool("section");
  assert(cut.clip);
  assert.deepEqual(cut.matrices[door],open.matrices[door]);
  assert.deepEqual(cut.matrices[glass],down.matrices[glass]);
  await click("#endSection");await tool("motion");
  assert.equal((await range("front-seat-l","Home")).channels["front-seat-l"],0);
  assert.equal((await range("front-seat-l","End")).channels["front-seat-l"],100);
  assert.equal((await range("backrest-l","End")).channels["front-seat-l"],40);
  await parked(await click("#closed"));
  assert.deepEqual(errors,[]);
}finally{await browser.close();}
