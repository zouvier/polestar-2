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
  const page=await browser.newPage({viewport:{width:1440,height:900},acceptDownloads:false,offline:true,serviceWorkers:"block"});
  const errors=[],blocks=[];
  // Observe the meshes Three actually renders, including the first populated
  // frame. A matching catalogue or matrix alone cannot distinguish a proxy.
  await page.addInitScript(()=>{
    const hook=window.__THREE_DEVTOOLS__=new EventTarget();
    const meshes=new Map(),panes=new Map();
    const edges=["l","r"].flatMap(side=>["jambs-upper-b-post-trim-","aperture-supports-roof-rail-facing-",
      "door-seals-front-door-glass-run-","door-seals-rear-door-glass-run-"].map(prefix=>prefix+side));
    const check=window.cabinCheck={frames:0,problem:""};
    hook.addEventListener("observe",({detail:scene})=>{
      if(!scene.isScene)return;
      scene.onAfterRender=()=>{
        const model=scene.children.find(g=>g.isGroup&&g.children.some(m=>m.userData.record));
        if(!model||check.problem)return;
        let count=0;
        for(const mesh of model.children){
          const r=mesh.userData.record,skin=mesh.userData.finish?.skin;
          if(r?.shared_owner||r?.layer==="exterior"&&!r.blob&&!skin)
            check.problem="Unexpected substitute surface "+mesh.name;
          if(r?.layer==="cabin"){
            ++count;
            const g=mesh.geometry;
            if(!mesh.visible||g.index.count!==r.i||g.attributes.position.count!==r.v||
               g.attributes.normal.normalized||!!g.attributes.uv!==r.uv)
              check.problem="Simplified or missing interior "+mesh.name;
            const first=meshes.get(mesh.name);
            if(first&&(first.geometry!==g||first.material!==mesh.material))
              check.problem="Cabin mesh or finish changed "+mesh.name;
            if(!first)meshes.set(mesh.name,{geometry:g,material:mesh.material});
          }
          if(skin==="glass"||skin==="roof"){
            const pane=panes.get(mesh.name);
            if(pane&&pane!==mesh.material)check.problem="Glazing changed "+mesh.name;
            panes.set(mesh.name,mesh.material);
          }
        }
        if(count!==1577||meshes.size!==1577)check.problem="Incomplete cabin with "+count+" meshes";
        if(model.children.some(m=>m.userData.finish?.skin)){
          for(const id of edges)if(!model.children.some(m=>m.name===id&&m.visible))
            check.problem="Missing window surround "+id;
        }
        ++check.frames;
      };
    });
  });
  page.on("pageerror",e=>errors.push(e.message));
  await page.route("**/*",route=>{
    const path=route.request().url().slice(root.length);
    if(!route.request().url().startsWith(root)||path&&!/^blocks\/[a-f0-9]{64}\.bin$/.test(path)){
      errors.push("Unexpected request");return route.abort();
    }
    if(path)blocks.push(path);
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
  const initial=await page.evaluate(()=>window.cabinCheck);
  assert(initial.frames>0);
  assert.equal(initial.problem,"");
  // 1,577 interior meshes plus 335 body pieces around the cabin.
  assert.equal(start.loaded,1912);
  assert.equal(start.previewMeshes,733);
  // The other 468 catalogue rows reference project surfaces or parents.
  assert.equal(start.visible,start.previewMeshes+start.loaded+468);
  assert.equal(start.exterior.groups,364);
  assert.equal(start.exterior.screens,4);
  assert.equal(blocks.length,38);
  await page.mouse.click(850,465);
  const pick=await read();
  assert.equal(pick.selected,door);
  assert.equal(pick.strength,1);
  assert.deepEqual(pick.camera,start.camera);
  assert.deepEqual(pick.target,start.target);
  await tool("views");await tool("motion");
  // The first tenth of a degree used to replace seats and retint every
  // window. Check both transitions while the door is still closed.
  const moving=await range("hood","ArrowRight");
  assert.equal(moving.channels.hood,.1);
  assert(!moving.preview);
  for(const k of [glass,...seats,...belts])assert.deepEqual(moving.matrices[k],start.matrices[k]);
  const warm=blocks.length;
  await parked(await range("hood","Home"));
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
  await page.locator('[data-mode="cabin"]').click();
  await page.locator('#stage[data-ready^="cabin-"][data-busy=false]').waitFor();
  assert.equal(await page.evaluate(()=>p2Inspect().visible),1577);
  await parked(await click('[data-mode="car"]'));
  await tool("parts");
  const alias="door-frames-front-door-sash-closing-plate-r";
  const parent="door-frames-front-door-sash-outer-pressing-r";
  const mixed="front-compartment-lower-windscreen-cowl";
  for(const [id,owner,count] of [[alias,parent,1],[mixed,mixed,2],["smartzone-vent-vanes","smartzone-vent-vanes",24]]){
    await page.locator("#search").fill(id);
    const row='#results [data-id="'+id+'"]';
    const pick=await click(row);
    assert.equal(pick.selected,id);
    assert.equal(pick.surfaceOwner,owner);
    assert.equal(await page.locator("#sharedSurface").isVisible(),id!==owner);
    const active=await page.evaluate(id=>p2Inspect([id]).surfaces,owner);
    assert.equal(active.length,count);
    const total=active.reduce((n,m)=>n+m.triangles,0);
    assert((await page.locator("#facts").textContent()).includes(total.toLocaleString("en-US")));
    await click("#back");
  }
  const final=await page.evaluate(()=>window.cabinCheck);
  assert(final.frames>initial.frames);
  assert.equal(final.problem,"");
  assert.equal(blocks.length,warm,"A return or move requested more blocks");
  assert.equal(new Set(blocks).size,warm,"Repeated geometry request");
  assert.deepEqual(errors,[]);
}finally{await browser.close();}
