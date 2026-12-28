// Exercise the actual bundled car. Operate controls via pointer, touch,
// range keys and downloads, with one document and no network in each run.
import {chromium} from "playwright";
import {createHash} from "node:crypto";
import assert from "node:assert/strict";
import {pathToFileURL} from "node:url";
import path from "node:path";
import fs from "node:fs";

const root=path.resolve(process.argv[2]||"out/P2-v2");
const directory=path.resolve(process.argv[3]||path.join(root,"previews/controls"));
const url=pathToFileURL(path.join(root,"Open model.html")).href;
const json=file=>JSON.parse(fs.readFileSync(path.join(root,file)));
const {openings}=json("references/openings/index.json");
const {appearance}=json("reports/dimensions.json");
const {components}=json("reports/parts.json");
const finer=fs.existsSync(path.join(root,"reports/playback.json"));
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
  const downloads=[],expectedDownloads=[];
  page.on("download",d=>downloads.push(d.suggestedFilename()));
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
  async function set(id,value){
    await page.locator("#"+id).evaluate((input,v)=>{
      input.value=v;input.dispatchEvent(new Event("input",{bubbles:true}));
    },value);
    await wait();
  }
  async function done(){
    await page.waitForFunction(()=>!p2Inspect().animation&&!p2Inspect().lighting.playing);
    await wait();
  }
  const pick=(name,key)=>click("[data-"+name+"=\""+key+"\"]");
  async function shot(name){
    await frame();
    const file=path.join(directory,label+"-"+name+".png");
    const buffer=await page.screenshot({path:file,scale:"css"});
    images[path.basename(file)]=createHash("sha256").update(buffer).digest("hex");
    assert((await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1)),name);
    assert.equal(await page.locator("canvas").count(),1);
    assert.equal(context.pages().length,1);
  }
  async function download(id,filename){
    const waiting=page.waitForEvent("download");
    await click(id);
    const d=await waiting;
    assert(fs.readFileSync(await d.path()).equals(fs.readFileSync(path.join(root,filename))),filename);
    await d.delete();
  }
  // Count warm indicator pixels on the actual rendered viewport. The same
  // thresholds run over an unlit control so gold calipers alone cannot pass.
  async function amber(){
    const img=await page.locator("#stage").screenshot({scale:"css"});
    return page.evaluate(async bytes=>{
      const bitmap=await createImageBitmap(new Blob([Uint8Array.from(atob(bytes),c=>c.charCodeAt(0))],{type:"image/png"}));
      const {width,height}=bitmap;
      const ctx=new OffscreenCanvas(width,height).getContext("2d");
      ctx.drawImage(bitmap,0,0);
      const p=ctx.getImageData(0,0,width,height).data;
      let total=0;
      for(let i=0;i<p.length;i+=4){
        if(p[i]>196&&p[i+1]>60&&p[i+1]<226&&p[i+2]<118&&p[i]>p[i+1]*1.08)total++;
      }
      return total;
    },img.toString("base64"));
  }
  try{
    await ready(url+"#seats");
    let state=await get();
    assert.equal(state.components,components.length);
    assert.deepEqual(state.appearance,{paint:appearance.paint,seats:appearance.seats});
    await shot("nappa");
    await pick("preview","rear");await shot("bench");
    for(const [key,items] of [["seats",appearance.interior],["paint",appearance.exterior]]){
      if(key==="paint")await pick("preview","body");
      for(const {id} of items){
        await click("#"+key+"Choices [data-finish=\""+id+"\"]");
        assert.equal((await get()).appearance[key],id);
      }
      await set(key+"Picker","#393161");
      assert.equal((await get()).appearance[key],"#393161");
    }
    await click("resetPaint");
    assert.deepEqual((await get()).appearance,state.appearance);
    await ready(url+"#hood");
    assert.equal((await get()).opening.mode,"hinges");
    await pick("opening","hood");
    if(!mobile){
      await page.waitForFunction(()=>p2Inspect().animation?.progress>.08);
      await click("pause");
      state=await get();
      assert(state.animation.paused);
      await pick("opening","hood");
    }
    await done();
    assert.equal((await get()).channels.hood,58);
    await shot("hood-linkage");
    await set("motionFade",0);
    assert.equal((await get()).strength,0);
    await set("motionFade",19);
    for(const key of ["hood","liftback","front-door-l","rear-door-r","front-door-r","rear-door-l"]){
      if(key!=="hood"){
        await pick("opening",key);await done();
        if(key==="liftback"||key==="front-door-l")await shot(key+"-hardware");
      }
      state=await get();
      assert.equal(state.opening.key,key);assert.equal(state.opening.mode,"hinges");
      assert.equal(state.channels[key],openings[key].limit_deg);
      assert(state.accents>=20&&state.accents===state.opening.focus);
      await pick("lens","travel");
      await set("reachRange",30);
      await page.locator("#reachRange").press("ArrowRight");await wait();
      state=await get();
      assert.equal(state.channels[key],finer?30.1:31);
      assert.equal(state.projection,"ortho");
      assert.equal(state.accents,openings[key].components.length);
      assert.equal(state.opening.lines,openings[key].guides.length+1);
      expectedDownloads.push("P2-"+key+"-"+openings[key].plane+"-travel-mm.dxf");
      await download("reachSave","references/openings/"+key+".dxf");
      if(["hood","liftback","front-door-l"].includes(key))await shot(key+"-travel");
      await pick("lens","hinges");
    }
    await click("closeSix");await done();
    state=await get();
    assert.equal(state.accents,0);
    assert.equal(state.opening.lines,0);
    await click("openAll");await done();
    for(const [key,g] of Object.entries(openings))assert.equal((await get()).channels[key],g.limit_deg);
    await shot("all-open");
    await click("closeSix");await done();

    if(json("reports/motion.json").checks.release_followers){
      const detail=async name=>{
        await page.selectOption("#linkageDetail",name);await wait();
        assert.equal((await get()).opening.detail,name);
      };
      await ready(url+"#upper");
      assert.equal((await get()).opening.detail,"upper");
      assert.equal((await get()).accents,14);
      await shot("upper-hinge");await set("motionFade",0);await set("reachRange",67);
      await detail("lower");await shot("lower-hinge");
      await detail("check");await shot("check-strap");
      await detail("latch");await shot("caught");
      assert.equal((await get()).accents,8);
      assert.equal((await get()).channels["front-door-l"],0);
      await set("reachRange",1.27);
      assert.equal((await get()).channels["front-door-l"],1.27);
      if(finer){
        // The slider used for the entire door shares state with the short
        // release study. A fractional setting must never index a missing row.
        await set("front-door-l",14.27);
        assert.equal((await get()).channels["front-door-l"],14.3);
        await detail("latch");
        if(!mobile){
          await click("playLatch");
          await page.waitForFunction(()=>p2Inspect().animation?.progress>.05);
          assert.equal(await page.locator("#playLatch").textContent(),"Pause");
          await click("playLatch");
          const paused=await get();
          assert(paused.animation.paused);
          assert.equal(await page.locator("#playLatch").textContent(),"Resume");
          await frame();
          assert.equal((await get()).channels["front-door-l"],paused.channels["front-door-l"]);
        }
      }
      await click("playLatch");await done();await shot("free");
      assert.equal((await get()).channels["front-door-l"],3.5);
      await click("playLatch");await done();
      assert.equal((await get()).channels["front-door-l"],0);
      await set("reachRange",1.58);
      await pick("lens","travel");assert((await get()).opening.lines>0);
      if(finer){
        await set("reachRange",29.3);
        const v=openings["front-door-l"].samples[293];
        assert.equal((await get()).channels["front-door-l"],v[0]);
        assert.equal(await page.locator("#extentValue").textContent(),Math.round(-v[2]).toLocaleString("en-US")+" mm");
      }
      await pick("lens","hinges");
      await pick("opening","rear-door-r");await done();
      await detail("upper");await detail("latch");await set("reachRange",2.24);
      assert.equal((await get()).channels["rear-door-r"],2.24);
      await pick("opening","rear-door-r");await done();
      assert.equal((await get()).channels["rear-door-r"],0);
      await pick("opening","hood");await done();await detail("links");
      await detail("spring");await shot("hood-spring");
      if(json("reports/motion.json").checks.hood_locks){
        await detail("keepers");
        assert.equal((await get()).accents,26);
        assert.equal((await get()).channels.hood,0);
        await shot("hood-socket");
        await detail("wire");
        assert.equal((await get()).accents,5);
        assert.equal(await page.locator("#playLatch").textContent(),"Lift slowly");
        await set("reachRange",1);
        assert.equal(await page.locator("#reachDegrees").textContent(),"1.00° · Rise 17.4 mm");
        await set("reachRange",.49);
        assert.equal((await get()).channels.hood,.49);
        await shot("hood-wire");
        await click("playLatch");await done();
        assert.equal((await get()).channels.hood,3.5);
        await shot("hood-wire-clear");
        await detail("wireR");
        assert.equal((await get()).accents,5);
        assert.equal((await get()).channels.hood,3.5);
        await click("playLatch");await done();
        assert.equal((await get()).channels.hood,0);
        assert.equal(await page.locator("#reachDegrees").textContent(),"0.00° · Rise 0.0 mm");
        await shot("hood-wire-r");
        await detail("keepersR");
        assert.equal((await get()).accents,26);
        await set("reachRange",1.25);
        assert.equal((await get()).channels.hood,1.25);
        await shot("hood-socket-r");
        await detail("spring");
        assert.equal(await page.locator("#playLatch").isVisible(),false);
      }
      await pick("opening","liftback");await done();await detail("pivot");
      await detail("drive");await shot("drive");
      if(json("reports/motion.json").checks.gate_passage){
        await detail("receiver");
        assert.equal((await get()).accents,29);
        assert.equal((await get()).channels.liftback,0);
        await shot("receiver");
        await detail("catch");
        assert.equal((await get()).accents,5);
        assert.equal(await page.locator("#playLatch").textContent(),"Watch lift");
        await shot("catch-shut");
        await set("reachRange",.39);
        assert.equal((await get()).channels.liftback,.39);
        await shot("catch-pass");
        await click("playLatch");await done();
        assert.equal((await get()).channels.liftback,3.5);
        await shot("catch-clear");
        await click("playLatch");await done();
        assert.equal((await get()).channels.liftback,0);
        await detail("drive");
        assert.equal(await page.locator("#playLatch").isVisible(),false);
      }
      await click("closeSix");await done();assert.equal((await get()).accents,0);
    }
    await ready(url+"#lights");await done();
    assert((await get()).lighting.night);
    await shot("dusk");
    await click("lock");await done();
    await page.waitForFunction(()=>!p2Inspect().remote.on);
    state=await get();
    assert(state.remote.locked&&state.remote.gate);
    assert.equal(state.remote.flashes,1);
    assert.equal(state.channels["mirror-l"],48);
    assert.equal(state.lighting.progress,0);
    await click("tail");assert(!(await get()).remote.gate);
    await click("unlock");await done();
    await page.waitForFunction(()=>!p2Inspect().remote.on);
    state=await get();
    assert(!state.remote.locked);assert.equal(state.channels["mirror-l"],0);
    assert.equal(state.remote.flashes,mobile?2:3);assert.equal(state.lighting.progress,1);
    await click("lightRear");
    counts.unlit=await amber();
    await click("hazard");
    for(let n=0;n<5;n++){
      await page.waitForFunction(()=>p2Inspect().signals.length>0);
      const pixels=await amber();
      if(pixels>counts.unlit+4){counts.lit=pixels;break;}
    }
    console.log(label,"rear amber pixels",counts);
    assert(counts.lit>counts.unlit+4);
    await shot("hazards");
    await click("cabSwitch");
    assert((await get()).remote.hazard);
    await click("trayHazard");
    assert(!(await get()).remote.on);
    await click("returnCar");
    await click("fobTail");await done();assert.equal((await get()).channels.liftback,60);
    await shot("liftback");
    await click("fobTail");await done();assert.equal((await get()).channels.liftback,0);
    await click("vent");await done();
    for(const k of ["front-window-l","front-window-r","rear-window-l","rear-window-r"])
      assert.equal((await get()).channels[k],100);
    await click("seal");await done();
    await click("panic");await click("panic");
    assert((await get()).remote.panic);
    await click("unlock");assert((await get()).remote.panic);
    await click("clearKey");assert(!(await get()).remote.panic);
    {
      await ready(url+'#battery');
      const press=async(c,v)=>click('[data-'+c+'="'+v+'"]');
      const reduced=await page.evaluate(()=>matchMedia("(prefers-reduced-motion: reduce)").matches);
      await shot("packCase");assert.equal((await get()).visible,components.filter(r=>r.class==="Battery"||r.class.startsWith("Battery ")).length);await press("pack","spread");
      if(!reduced){
       await page.waitForFunction(()=>p2Inspect().stack>7);
       await click("packPlay");const ps=await get();assert(!ps.packMotion.playing);console.log('paused',ps.stack);await click("packPlay");
      }
      await page.waitForFunction(()=>!p2Inspect().packMotion.playing);
      const sp=await get();assert.equal(sp.stack,100);await shot("batterySpread");
      await click("packSide");await shot("batteryProfile");await set("packSlide",30);await shot("battery30");assert.equal((await get()).stack,30);
      await set("packSlide",100);await click("packPlay");await page.waitForFunction(()=>p2Inspect().stack===0);
      await press("pack","alone");await press("cut","open");assert.equal((await get()).visible,144);await shot("modules");
      await page.locator("#packBay").selectOption("06");await wait();assert.equal((await get()).accents,4);await shot("six");
      await click("findBay");const q=await get();assert.match(q.selected,/envelope-06/);await shot("detail6");
      await press("mode","battery");await press("cut","lower");assert.equal((await get()).visible,110);await shot("base");
      await press("cut","plates");assert.equal((await get()).visible,21);await shot("plates");
      if(components.some(r=>r.class==="Battery disconnect")){
        await press("cut","control");assert.equal((await get()).visible,41);await shot("disconnect");
        for(const [k,count] of [["charging",6],["main",6],["breaker",3],["control",2],["sensor",2],["filter",2],["guard",2],["carriers",12],["bridge",2]]){
          await page.locator("#packBay").selectOption(k);await wait();assert.equal((await get()).accents,count);
          if(k==="breaker")await shot("breaker");
        }
        await click("findBay");assert.match((await get()).selected,/centre-bridge/);
        await press("mode","battery");await press("cut","control");await press("pack","car");
        assert.equal((await get()).accents,41);await shot("disconnectCar");
        await press("pack","spread");await page.waitForFunction(()=>!p2Inspect().packMotion.playing);
        assert.equal((await get()).stack,100);await shot("disconnectSplit");
        await press("pack","alone");await press("cut","pocket");assert.equal((await get()).visible,7);await shot("pocket");
        await press("pack","spread");await page.waitForFunction(()=>!p2Inspect().packMotion.playing);
        await set("packSlide",35);assert.equal((await get()).stack,35);await shot("pocketSplit");
        await press("pack","alone");
      }
      await press("cut","open");await press("pack","spread");await page.waitForFunction(()=>!p2Inspect().packMotion.playing);assert.equal((await get()).stack,100);await shot("openedPack");
      await press("pack","car");assert.equal((await get()).accents,144);assert.equal((await get()).stack,0);await shot("inCar");
      await press("pack","spread");await press("mode","car");assert.equal((await get()).stack,0);assert.equal((await get()).packMotion.playing,false);

    }
    if("inlet" in await get()){
      await ready(url+"#charge");
      await page.waitForFunction(()=>p2Inspect().inlet?.mode==="panel");
      const hingeGuide=/^The moving arm wraps around the quarter panel\./;
      const openGuide=/^The strip beside the round socket shows the selected state\./;
      const closedGuide=/^On the car, press the rear edge of the left charge door\./;
      async function checkView(mode,guide){
        await pick("inlet",mode);
        assert.equal((await get()).inlet.mode,mode);
        assert.match(await page.locator("#inletGuide").textContent(),guide);
      }
      assert.equal((await get()).channels["charge-flap"],0);
      assert(await page.locator("#capView").isDisabled());
      await checkView("hinge",hingeGuide);
      await checkView("panel",closedGuide);
      await click("inletMove");
      if(!mobile){
        await page.waitForFunction(()=>p2Inspect().animation?.progress>.08);
        await click("inletPause");
        const held=await get();
        assert(held.animation?.paused);
        await checkView("hinge",hingeGuide);
        assert(await page.locator("#inletPause").isVisible());
        assert.equal(await page.locator("#inletPause").innerText(),"Resume");
        assert.deepEqual((await get()).animation,held.animation);
        await checkView("car",openGuide);
        await checkView("panel",openGuide);
        assert.equal((await get()).channels["charge-flap"],held.channels["charge-flap"]);
        await click("inletPause");
      }
      await done();
      const opened=await get();
      assert.equal(opened.channels["charge-flap"],98);
      assert(opened.inlet.cap);
      await click("capView");
      const ports=await get();
      assert(!ports.inlet.cap);assert.equal(ports.inlet.visible,opened.inlet.visible-2);
      for(const [key,bright,animated] of [
        ["welcome",7,false],["wait",3,false],["ongoing",2,true],
        ["done",2,false],["scheduled",6,false],["stopping",3,true],
        ["fault",1,false],["locked",1,true],["off",0,false]
      ]){
        await page.selectOption("#inletState",key);await wait();
        if(animated&&!mobile)await page.waitForFunction(()=>p2Inspect().inlet.level>.78);
        const actual=(await get()).inlet;
        assert.equal(actual.state,key);
        assert.equal(actual.pulsing,animated&&!mobile);
        assert.equal(await page.locator("#inletPulse").isVisible(),key==="ongoing");
        if(key==="ongoing"){
          assert(await page.isChecked("#inletEarly"));
          await click("inletNear");
          assert(await page.isChecked("#inletNear"));
          if(mobile)assert.deepEqual((await get()).inlet,actual);
          else await page.waitForFunction(()=>p2Inspect().inlet.level<.2);
        }
        // Verify the emitter in the scene as well as the text label in the panel.
        if(!actual.pulsing)assert.equal(actual.window.reduce((n,x,i)=>n+((x>.44?1:0)<<i),0),bright,key);
        if(key==="scheduled")await shot("inlet-open");
      }
      await checkView("hinge",hingeGuide);
      await checkView("panel",openGuide);
      await checkView("hinge",hingeGuide);
      assert.equal((await get()).accents,3);
      await set("portFade",23);assert.equal((await get()).strength,.23);
      await set("inletSlider",71);assert.equal((await get()).channels["charge-flap"],71);
      await shot("inlet-hinge");
      await click("inletMove");await done();
      assert((await get()).inlet.cap);
      await checkView("car",closedGuide);await click("portBattery");
      const battery=await get();
      assert.equal(battery.inlet,null);assert.equal(battery.mode,"battery");
      await click("packInlet");assert.equal((await get()).channels["charge-flap"],0);
      await click("portPart");assert.equal((await get()).selected,"panels-charge-flap-l");
      const led="charging-status-window",cap="charging-lower-protective-cap";
      for(const [route,button,id] of [["#port","portCap",cap],["#charge","portIndicator",led]]){
        await ready(url+route);
        await page.waitForFunction(()=>p2Inspect().inlet?.state==="welcome");
        if(id===cap)await click("capView");
        await page.selectOption("#inletState","ongoing");
        assert(await page.isChecked("#inletEarly"));
        await click(button);
        const picked=await get();
        assert.equal(picked.inlet,null);assert.equal(picked.selected,id);
      }
      await click("back");
      for(const [term,id] of [["charge port LED",led],["charging indicator",led],["DC cap",cap]]){
        await page.fill("#search",term);
        assert.deepEqual(await page.locator("#results > *").evaluateAll(rows=>rows.map(r=>r.dataset.id)),[id],term);
      }
    }
    if("divider" in (await get()).channels){
      await ready(url+"#cargo");
      await page.waitForFunction(()=>p2Inspect().cargo?.mode==="installed");
      assert((await get()).cargo.drawings);
      assert.equal((await get()).channels.liftback,60);
      await shot("cargo");
      await click("cargoFlip");await done();assert.equal((await get()).channels.divider,86);
      await pick("cargo","divider");await shot("cargo-divider");
      await set("cargoAngle",42);assert.equal((await get()).channels.divider,42);
      await click("cargoFlip");await done();assert.equal((await get()).channels.divider,0);
      await pick("cargo","cutaway");await click("cargoFold");await done();
      const fold=json("reports/motion.json").tracks["backrest-l/carpet"]?108:102;
      for(const side of ["l","r"])assert.equal((await get()).channels["backrest-"+side],fold);
      await shot("cargo-folded");
      await pick("cargo","installed");
      for(const name of ["floor","folded","divider","stowed"]){
        await page.selectOption("#cargoDrawing",name);
        expectedDownloads.push("p2-cargo-"+name+".dxf");
        await download("cargoSave","references/cargo/"+name+".dxf");
      }
      await click("cargoLift");await done();assert.equal((await get()).channels.liftback,0);
      await click("cargoParts");assert.equal((await get()).selected,"cargo-grocery-divider");
    }
    if(components.some(r=>r.motion_track==="visor-l")){
      await ready(url+"#visor");
      await page.waitForFunction(()=>p2Inspect().roof?.region==="visor");
      assert.equal((await get()).strength,.19);
      await shot("shades");
      await click("vanity");
      if(!mobile){
        await page.waitForFunction(()=>p2Inspect().animation?.progress>.07);
        await click("shadePause");
        const held=await get();
        assert(held.animation?.paused);assert.equal(held.channels["vanity-l"],0);
        await click("shadePause");
      }
      await done();
      const opened=await get();
      assert.equal(opened.channels["visor-l"],50);
      assert.equal(opened.channels["vanity-l"],97);
      assert.deepEqual(opened.roof.lit,["overhead-visor-vanity-lens-l"]);
      await click("skyFrame");await shot("vanity");
      await pick("shade","100");await done();
      const side=await get();
      assert.equal(side.channels["vanity-l"],0);
      assert.equal(side.channels["visor-l"],100);
      assert.deepEqual(side.roof.lit,[]);
      await click("skyFrame");await shot("sideVisor");
      await pick("sidepad","r");await set("shadeTravel",43.2);
      assert.equal((await get()).channels["visor-r"],43.2);
      await click("vanity");await done();
      const passenger=await get();
      assert.equal(passenger.channels["visor-r"],50);
      assert.equal(passenger.channels["visor-l"],100);
      assert.deepEqual(passenger.roof.lit,["overhead-visor-vanity-lens-r"]);
      await pick("shade","0");await done();
      assert.equal((await get()).channels["vanity-r"],0);
      await pick("roof","mirror");await click("stalk");await set("roofFade",0);
      assert.equal((await get()).strength,0);await shot("mirrorMount");
      await pick("roof","lights");await pick("readlamp","l");
      assert.deepEqual((await get()).roof.lit,["overhead-reading-light-l"]);
      await pick("readlamp","r");assert.equal((await get()).roof.lit.length,2);
      await shot("roofReading");await click("positionFlag");
      const rest=await get();
      assert.equal(rest.channels["visor-l"],0);
      assert.deepEqual(rest.roof.lit,[]);
    }
    if(await page.locator("#doorPanel").count()){
      await ready(url+"#trim");
      await page.waitForFunction(()=>p2Inspect().leaf?.part==="card");
      assert.equal((await get()).visible,76);
      await shot("driverTrim");
      const ids=["front-door-l","front-door-r","rear-door-l","rear-door-r"];
      const choose=async k=>{await page.selectOption("#doorSide",k);await wait();};
      for(const [index,door] of ids.entries()){
        if(index)await choose(ids[0]);
        await click("doorRocker");
        const study=await get(),pane=door.replace("-door-","-window-");
        assert.equal(study.leaf.part,"controls");assert.equal(study.leaf.rockers.length,4);
        if(!index)await shot("driverSwitches");
        const key=study.leaf.rockers.find(r=>r.id.includes("window-switch-"+(index+1)+"-"));
        const box=await page.locator("canvas").boundingBox();
        const x=box.x+key.at[0],y=box.y+key.at[1];
        if(mobile)await page.touchscreen.tap(x,y);
        else await page.mouse.click(x,y);
        await page.waitForFunction(k=>p2Inspect().leaf?.key===k&&p2Inspect().leaf?.part==="lift",door);
        if(!index&&!mobile){
          await page.waitForFunction(()=>p2Inspect().animation?.progress>.07);
          await click("glassStop");const v=(await get()).channels[pane];
          assert(v>0&&v<100);assert.equal((await get()).animation,null);
          await click("glassDown");
        }
        await done();
        const lowered=await get();
        assert.equal(lowered.channels[pane],100);
        for(const other of ids)if(other!==door)assert.equal(lowered.channels[other.replace("-door-","-window-")],0);
        assert.equal(lowered.strength,.11);
        assert(lowered.accents>50);
        await click("glassUp");await done();
        assert.equal((await get()).channels[pane],0);
        if(!index)await shot("frontLift");
      }
      await set("glassStroke",47.5);await set("doorAlpha",20);
      const glassId="side-glass-rear-door-glass-r", matrices=()=>page.evaluate(k=>p2Inspect([k]).matrices[k],glassId);
      const closed=await matrices();
      assert.equal((await get()).strength,.20);
      await shot("rearLift");await click("doorFull");await done();
      const open=await get();
      assert.equal(open.channels["rear-window-r"],47.5);
      assert.equal(open.mode,"car");assert(open.channels["rear-door-r"]>40);
      assert.notDeepEqual(await matrices(),closed);
      await shot("glassWithDoor");
      await click('[data-opening="rear-door-r"]');await done();
      assert.deepEqual(await matrices(),closed);
      if(mobile){await pick("tool","views");await click("reset");}
      else await click("home");
      assert.equal((await get()).channels["rear-window-r"],0);
    }
    if(components.some(r=>r.component_id==="cockpit-climate-centre-riser")){
      await ready(url+"#air");
      await page.waitForFunction(()=>p2Inspect().accents===84);
      assert.equal((await get()).visible,84);
      await shot("air");
      await pick("air","glass");assert.equal((await get()).visible,53);
      await click("airBox");assert.equal((await get()).visible,30);
      await pick("airview","feed");await shot("glassFeed");
      await click("airTrim");assert.equal((await get()).visible,35);
      await click("airTrim");await pick("air","face");
      assert.equal((await get()).visible,31);
      await set("airFade",20);await pick("airview","outlets");
      assert.equal((await get()).strength,.2);assert.equal((await get()).accents,31);
      assert((await get()).visible>300);
      await shot("faceDucts");
      await click("cabinParts");
      assert.equal((await page.locator("#listCount").innerText()).split(" ")[0],"31");
      await click('[data-id="cockpit-climate-face-branch-l"]');
      assert.equal((await get()).selected,"cockpit-climate-face-branch-l");
      assert.equal((await get()).accents,1);
      await set("contextLevel",14);assert.equal((await get()).strength,.14);
      await shot("branch");
      await click('[data-mode="cabin"]');await click("cabinAir");
      await set("airFade",0);await pick("air","all");await click("airBox");
      assert.equal((await get()).visible,84);
    }
    if(components.some(r=>r.component==="Steering right voice")){
      await ready(url+"#driver");
      assert.equal((await get()).visible,components.filter(r=>r.component.startsWith("Steering ")).length);
      await shot("steering");
      await pick("driver","pedals");await shot("pedals");
      await pick("driver","mats");assert.equal((await get()).visible,20);await shot("floor-mats");
      await pick("driver","clips");
      for(const side of ["L","R"]){
        await pick("matside",side);
        const names=["Outer mat floor pin","Outer mat socket","Inner mat backing ring","Foot mat binding","Foot mat"];
        const ids=names.map(n=>components.find(r=>r.component===n+" "+side).component_id);
        const rise=async mm=>{
          const state=await page.evaluate(q=>p2Inspect(q),ids);
          assert.equal(state.visible,9);assert.equal(state.projection,"ortho");
          for(const [i,id] of ids.entries())assert(Math.abs(state.matrices[id][13]*1000-(i?mm:0))<1e-6,id);
        };
        await click("matUp");await rise(34);await shot("retainer-"+side);
        await set("matLift",19);await rise(19);
        await click("matDown");await rise(0);
        await pick("pin","Inner");await rise(0);await click("matUp");await pick("pin","Outer");
      }
      await pick("driver","mats");
      const moved=await page.evaluate(()=>p2Inspect(["cabin-trim-foot-mat-l","cabin-trim-foot-mat-r"]).matrices);
      assert.equal(Object.keys(moved).length,2);
      for(const m of Object.values(moved))assert.equal(m[13],0);
    }
    {
      await ready(url+'#phone');
      await page.waitForFunction(()=>p2Inspect().block?.shown);
      if(await page.locator("#trayScreen").count()){
        const screen=page.locator("#trayScreen");
        const shown=async on=>{
          assert(await screen.isVisible());
          assert.equal((await get()).trayGlass,on);
          assert.equal(await screen.getAttribute("aria-pressed"),String(on));
        };
        await shown(true);
        await click("trayScreen");await shown(false);
        await pick("tray","left");await shown(false);
        await set("phoneRange",32);await shot("side-no-screen");
        await click("trayScreen");await shown(true);
        assert.equal((await get()).block.position,32);
        await shot("side-screen");
        await pick("tray","trayTop");
        assert(!(await screen.isVisible()));assert(!(await get()).trayGlass);
        await pick("tray","phone");await shown(true);
        await set("phoneRange",0);
      }
      if((await get()).channels["usb-inner"]!==undefined){
        const checkLids=async(a,b)=>{
          await done();
          const s=await get();
          assert.equal(s.trayCamera,"usb");assert.equal(s.block.shown,false);
          assert.deepEqual([s.channels["usb-inner"],s.channels["usb-outer"]],[a,b]);
          assert.equal(await page.locator("#lidReadout").textContent(),a+"° / "+b+"°");
        };
        await pick("tray","usb");await checkLids(104,104);await shot("usb");
        await click("powerLid");await checkLids(104,0);
        await click("mediaLid");await checkLids(0,0);
        await click("bothLids");await checkLids(104,104);
        await click("bothLids");await checkLids(0,0);
        await pick("tray","charger");
        assert.equal((await get()).accents,16);
        await set("moduleContext",23);assert.equal((await get()).strength,.23);
        await click("isolateModule");
        assert.equal((await get()).accents,9);assert.equal((await get()).strength,0);
        assert(await page.locator("#moduleContext").isDisabled());
        await click("isolateModule");await shot("charger");
        await click("chargerParts");
        assert.equal((await get()).selected,"centre-console-charging-module-backplate");
        await page.goto(url+"#usb");await page.waitForFunction(()=>p2Inspect().trayCamera==="usb");
        await checkLids(104,104);await click("bothLids");await checkLids(0,0);
        await page.goto(url+"#charger");
        await page.waitForFunction(()=>p2Inspect().trayCamera==="charger"&&p2Inspect().accents===16);
        if(components.some(c=>c.component_id==="centre-console-selector-carrier")){
          await pick("tray","selector");
          assert.equal((await get()).trayCamera,"selector");
          assert((await get()).accents>35);
          assert.equal((await get()).block.shown,false);
          await shot("selector");
          await pick("switch","mount");assert.equal((await get()).accents,5);
          await set("switchContext",15);assert.equal((await get()).strength,.15);
          await pick("switch","rings");assert.equal((await get()).accents,4);
          await shot("sleeves");
          const pattern=(await get()).pattern;
          assert(Math.abs(pattern[0]-96.8)<.004&&Math.abs(pattern[1]-56.672)<.004&&Math.abs(pattern[2]-6.336)<.01);
          assert.equal(await page.locator("#switchMarks .caption:visible").count(),2);
          await click("switchDims");assert(await page.locator("#switchMarks").isHidden());
          await click("switchDims");assert(await page.locator("#switchMarks").isVisible());
          expectedDownloads.push("P2-shifter-sleeves-estimate-mm.dxf");
          const pending=page.waitForEvent("download");await click("switchDXF");
          const drawing=await pending;
          assert.equal(drawing.suggestedFilename(),"P2-shifter-sleeves-estimate-mm.dxf");
          const raw=fs.readFileSync(await drawing.path(),"utf8");
          assert(raw.includes("$INSUNITS\n70\n4\n")&&raw.includes("fit unverified"));
          assert.equal(raw.split("\nCIRCLE\n").length,9);
          await drawing.saveAs(path.join(directory,label+"-shifter.dxf"));
          await click("switchSide");assert.equal((await get()).switchSide,true);
          await click("switchPart");
          assert.equal((await get()).selected,"centre-console-selector-sleeve-front-l");
          await page.goto(url+"#selector");
          await page.waitForFunction(()=>p2Inspect().trayCamera==="selector"&&p2Inspect().switchSet==="plate");
          assert.equal((await get()).switchSide,false);
        }
        await pick("tray","phone");assert((await get()).block.shown);
      }
      const stop=async()=>page.waitForFunction(()=>!p2Inspect().block.playing);
      const locate=async(name)=>{
        await click("trialLocate");const m=await get();const bb=await page.locator("#locator").boundingBox();assert(bb);assert.equal(m.block.cut,true);
        const target=await page.locator("#stage").boundingBox();
        assert(Math.abs(bb.x+bb.width/2-(target.x+target.width/2))<1);
        assert(Math.abs(bb.y+bb.height/2-(target.y+target.height/2))<1);
        console.log(m.block.position,m.block.contact,m.block.size,m.view,m.block.witness,m.target);
        assert(m.block.witness.every((v,i)=>Math.abs(v-m.target[i])<.002));
        const pending=page.waitForEvent("download");await click("cutFile");const d=await pending;
        const folder=name==="hit"?"large/":"";
        const spec=json("references/phone/"+folder+"path.json");
        const ranked=spec.moves.map((mv,i)=>({i,hit:mv.critical_pair}))
          .sort((a,b)=>a.hit.minimum_material_gap_mm-b.hit.minimum_material_gap_mm);
        const which=spec.first_stop?.move??ranked[0].i;
        const section=spec.moves[which],h=section.critical_pair;
        const station=which?62+38*h.fraction:62*h.fraction;
        assert.equal(h.component_id,name==="hit"?"centre-console-charging-mat":"centre-console-phone-symbol");
        if(name==="gap")assert(Math.abs(h.minimum_material_gap_mm-.46)<.001);
        assert(Math.abs(station-m.block.position)<.00001);
        assert(m.block.witness.every((v,i)=>Math.abs(v-h.on_component_mm[i])<.0001));
        const rel=folder+(which?"slide.dxf":"lowering.dxf");
        assert.equal(section.section.file,path.basename(rel));
        expectedDownloads.push("tray-"+(name==="hit"?"163":"148")+"-"+section.section.file);
        assert(fs.readFileSync(await d.path()).equals(fs.readFileSync(path.join(root,"references/phone",rel))));
        await shot(name);
      };
      await locate("gap");
      await click("phoneLarge");assert(!(await get()).block.cut);await shot("largeReady");await click("phoneMove");await stop();const q=(await get()).block;
      assert(q.contact&&q.limit>66&&q.limit<67&&q.position===q.limit);await shot("largeBlocked");
      await set("phoneRange",100);assert((await get()).block.contact);
      await locate("hit");
      expectedDownloads.push("phone-test-block-large-mm.3mf");
      const dl=page.waitForEvent("download");await click("phoneDownload");let file=await dl;assert.equal(file.suggestedFilename(),"phone-test-block-large-mm.3mf");
      assert(fs.readFileSync(await file.path()).equals(fs.readFileSync(path.join(root,"references/phone/large/block.3mf"))));
      await click("phoneMove");await stop();assert.equal((await get()).block.position,0);assert(!(await page.locator("#locator").isVisible()));
      await set("phoneRange",64);assert.equal((await get()).block.contact,false);
      await click("phoneSmall");await click("phoneMove");await stop();assert.equal((await get()).block.position,100);await shot("trialDone");
      await click("trialLocate");await click("returnCar");assert(!(await get()).block.shown);assert(!(await page.locator("#locator").isVisible()));
    }

    console.log(label,"component focus");
    await pick("tool","parts");
    const query=page.locator("#search");
    await query.fill("panels-front-door-l");
    await pick("id","panels-front-door-l");
    assert.equal((await get()).selected,"panels-front-door-l");
    assert.equal((await get()).accents,1);
    await set("contextLevel",14);
    assert.equal((await get()).strength,.14);
    const distance=st=>Math.hypot(...st.camera.map((x,i)=>x-st.target[i]));
    const d=distance(await get());
    await click(mobile?"partPlus":"zoomIn");
    assert(distance(await get())<d*.81);
    await click(mobile?"partMinus":"zoomOut");
    assert(Math.abs(distance(await get())-d)<.01);
    await shot("door-context");
    const before=(await get()).camera;
    await click("turnRight");
    assert.notDeepEqual((await get()).camera,before);
    assert.equal((await get()).accents,1);
    await set("contextLevel",0);
    assert.equal((await get()).strength,0);
    await set("contextLevel",100);assert.equal((await get()).accents,0);
    assert.deepEqual(network,[],"Standalone file made a network request");
    assert.deepEqual(errors,[]);
    assert.deepEqual(downloads,expectedDownloads,"Expected one download per tested action in order");
    assert.equal(new Set(downloads).size,downloads.length,"Duplicate download filename");
    trials.push({viewport,reduced_motion:mobile,rendered_amber_pixels:counts,downloads:downloads.length,images});
    console.log(label,"controls and downloads passed");
  }finally{await context.close();}
}
fs.mkdirSync(directory,{recursive:true});
try{
  await check(true);await check(false);
  const digest=createHash("sha256").update(fs.readFileSync(path.join(root,"Open model.html"))).digest("hex");
  fs.writeFileSync(path.join(root,"reports/controls-check.json"),
    JSON.stringify({viewer_sha256:digest,trials},null,2)+"\n");
}finally{await browser.close();}
