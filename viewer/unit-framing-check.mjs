// Run with a local stream or standalone viewer. Check the rendered silhouette
// before the WebGL buffer is discarded, including after a phone drawer resize.
import assert from "node:assert/strict";
import {chromium} from "playwright";

// Independent expectations for the new sites. Equal counts alone cannot
// distinguish left from right, or a passenger rocker from the driver bank.
const outlet=hand=>["air-outlet","outlet-vanes","vent-blade-1","vent-blade-2","vent-blade-3","vent-slider","vent-dial"]
  .map(piece=>"cockpit-"+hand+"-"+piece);
const stays=["l","r"].flatMap(hand=>["case","guide","upper-eye","rod","lower-eye"]
  .map(piece=>"bonnet-hardware-hood-strut-"+piece+"-"+hand));
const rocker=(axle,hand)=>["","-foot","-inlay"].map(s=>"door-trim-"+axle+"-door-window-switch-1"+s+"-"+hand);
const passenger=rocker("front","r"),rear=[...rocker("rear","l"),...rocker("rear","r")];
const audio=["switch-base","switch-bed","voice","voice-legend","display-mode","display-mode-legend",
  "next","next-legend","previous","previous-legend","volume-up","volume-up-legend","volume-down","volume-down-legend",
  "confirm","confirm-legend"].map(piece=>"cockpit-steering-right-"+piece);
const shaft=(axle,hand)=>["halfshaft","joint-shank","inboard-boot","outboard-boot"]
  .map(piece=>"drivetrain-"+axle+"-"+piece+"-"+hand);
const suspension=(axle,parts,hands=["l","r"])=>hands.flatMap(hand=>parts.map(piece=>"suspension-"+axle+"-"+piece+"-"+hand));
const arm=hand=>suspension("front",["wishbone-arm","ball-joint-carrier","ball-joint-stem","ball-joint-gaiter"],[hand]);
const hubs=axle=>suspension(axle,["wheel-hub-proxy","bearing-envelope"]);
const revisions=["32451846","32370046"];
// Expected service boundaries are independent of the production sites.
const onConsole=ids=>ids.map(k=>"centre-console-"+k);
const hands=["l","r"];
const tunnelOutlet=onConsole(["outlet-piping","rear-vents",...hands.flatMap(h=>[
  "outlet-slide","outlet-thumbwheel","outlet-well","outlet-bright-lip","outlet-dial-edge",
  ...Array.from({length:7},(_,i)=>"rear-vent-vane-"+(i+1))].map(k=>k+"-"+h))]);
const heatPanel=onConsole(["seat-heater-surround",...hands.flatMap(h=>["heater-lens-1","heater-lens-2",
  "heater-lens-3","seat-heater-relief","seat-heater-key"].map(k=>k+"-"+h))]);
const selection=onConsole(["selector-cap","selector-throat","selector-light","shift-boot","hollow-gear-selector",
  "selector-rail-l","selector-rail-r","selector-tail-seat","selector-pivot-boot","selector-pivot-cover",
  "selector-socket","selector-socket-insert","selector-housing"]);
const screen=["","-lens","-case","-surround","-lower-mark","-backing","-radio-casting","-receiver-tray","-control-shield",
  "-lower-locator","-upper-locator","-signal-socket","-socket-key","-coax-insert","-coax-shield","-rectangular-receptacle"]
  .map(k=>"cockpit-centre-display"+k);
const cruise=["switch-bed","switch-base","cruise","cruise-legend","pilot-assist","pilot-assist-legend","left-arrow",
  "left-arrow-legend","reduce-speed","reduce-speed-legend","resume-and-increase","resume-and-increase-legend",
  "decrease-distance","decrease-distance-legend","increase-distance","increase-distance-legend"].map(k=>"cockpit-steering-left-"+k);
const shaftRoles={
  column:["intermediate-shaft","rack-coupling","wheel-shaft","guide-tube","sliding-sleeve","guide-stop","reach-tube",
    "rear-dust-ring","guide-end-ring","slotted-jacket","sleeve-band","lever-arm","lever-support","adjuster-grip"],
  bearing:["front-bearing","rear-bearing","front-bearing-shield",...["input","output"].flatMap(k=>
    ["a","b"].flatMap(h=>["upper-"+k+"-cup-"+h,"lower-"+k+"-cup-"+h]))],
  hardware:["left-front-pivot","left-rear-pivot","right-front-pivot","right-rear-pivot","lever-pivot"],
  joint:["upper-cross","upper-input-fork","upper-output-fork","lower-cross","lower-input-fork","lower-output-fork"],
  seal:["sleeve-wiper"],bracket:["left-hanger","right-hanger","hanger-spring"]
};
const shaftIds=names=>names.map(k=>"cockpit-column-"+k);
const caps=keys=>keys.flatMap(k=>[k,k+"-foot",k+"-inlay"]);
const master=[...caps(["mirror-right-key","mirror-left-key","window-switch-1","window-switch-2","window-switch-3",
  "window-switch-4","window-inhibit"]),"mirror-switch-collar","mirror-joystick"].map(k=>"door-trim-front-door-"+k+"-l");
const locks=caps(["lock-key","unlock-key"]).map(k=>"door-trim-front-door-"+k+"-r");
const gold=h=>["post-belt-reel-carrier","post-belt-reel-cap","post-belt-reel-shield","post-belt-reel-flank",
  "post-belt-spindle","post-belt-winding","post-belt-exit-spindle","latch-sleeve","latch-plate","gold-webbing"]
  .map(k=>"front-seats-"+k+"-"+h);
const brakePedal=["cockpit-brake","cockpit-brake-arm"];
const selectors=["32335832","32324874"];
const cabinCases=[
  ["31469033","22",26,tunnelOutlet,"rear"],["31456674","1",11,heatPanel,"rear"],
  ...selectors.map(n=>[n,"1",13,selection,"seat"]),
  ["36012873","1",16,screen,"rear"],["32266082","2",16,cruise,"rear"],
  ["32325176","1",40,shaftIds(Object.values(shaftRoles).flat()),"back"],["32264200","1",2,brakePedal,"back"],
  ["32319766","1",23,master,"switchgear"],["32256749","3",6,locks,"switchgear"],
  ["32131225","1",10,gold("l"),"rearR"],["32131226","1",10,gold("r"),"back"]
];
const cases=[
  ...cabinCases.map(([code,pos,n,ids])=>[code,pos,n,ids]),
  ["31686169","1",7],["31686548","1",2],["31690370","1",5],["31690371","1",5],["31686296","9",8],["32264188","1",3],
  ["31688645","16",7,outlet("left")],["31688646","17",7,outlet("right")],
  ["32451697","11",3,["switch-bezel","close-switch","lock-switch"].map(p=>"closure-trim-liftback-"+p)],
  ["31688415","5",10,stays,2],
  ["32350222","1",14,["audio-switch-housing","audio-switch-rim","audio-switch-socket","hazard-key","hazard-triangle",
    "rear-demister-key","rear-demister-legend","windscreen-demister-key","windscreen-demister-legend",
    "knob","knob-skirt","knob-mark","knob-pause-inner","knob-pause-outer"].map(p=>"centre-console-"+p)],
  ["32334084","2",3,passenger],["32334084","4",6,rear,2],
  ["32266081","1",16,audio],
  ["36003706","10",4,shaft("front","l")],["36003707","7",4,shaft("front","r")],
  ["36003828","4",4,shaft("rear","l")],["36003829","1",4,shaft("rear","r")],
  ["32333546","1",4,arm("l")],["32333547","1",4,arm("r")],
  ["32283990","2",6,suspension("front",["wishbone-leading-liner","wishbone-leading-bush","wishbone-leading-sleeve"]),2],
  ["32268170","8",4,suspension("rear",["lower-pivot-bush","lower-pivot-sleeve"]),2,"AWD rear suspension"],
  ...revisions.flatMap(n=>[[n,"5",4,hubs("front"),2,"Front wheel suspension"],[n,"3",4,hubs("rear"),2,"AWD rear suspension"]]),
  // Parts combines both drawing positions. Each bearing revision must be searchable on its own.
  ["32334084","2+4",9,[...passenger,...rear],3],
  ...revisions.map(n=>[n,"5+3",8,[...hubs("front"),...hubs("rear")],2])
];

const entry=new URL(process.argv[2]),offline=entry.protocol==="file:";
assert(offline||entry.protocol==="http:"&&["127.0.0.1","localhost"].includes(entry.hostname));
const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
try{
  const phone={width:390,height:844},small={width:320,height:568};
  const page=await browser.newPage({viewport:phone,isMobile:true,hasTouch:true,offline,serviceWorkers:"block"});
  const el=s=>page.locator(s),errors=[];
  page.on("pageerror",e=>errors.push(e.message));
  const ready=async()=>{
    await el("#stage[data-busy=false]").waitFor({timeout:90000});
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
  };
  entry.hash="diagrams?q=31686169";
  await page.goto(entry.href,{timeout:90000});await ready();
  const capture=await page.evaluateHandle(()=>{
    const stage=document.getElementById("stage"),car=document.getElementById("car");
    let pixels,frame;
    const observer=new MutationObserver(()=>{
      const w=car.clientWidth,h=car.clientHeight;
      const ctx=new OffscreenCanvas(w,h).getContext("2d");
      ctx.drawImage(car,0,0,w,h);
      pixels=ctx.getImageData(0,0,w,h);frame=stage.dataset.frames;
    });
    observer.observe(stage,{attributes:true,attributeFilter:["data-frames"]});
    return ()=>{
      if(!pixels||frame!==stage.dataset.frames)return null;
      const {width:w,height:h,data}=pixels,c=car.getBoundingClientRect();
      const quadrants=new Set();
      let l=w,t=h,r=0,b=0;
      for(let y=0;y<h;y++)for(let x=0;x<w;x++)if(data[4*(y*w+x)+3]){
        l=Math.min(l,x);t=Math.min(t,y);r=Math.max(r,x+1);b=Math.max(b,y+1);
        quadrants.add((x<w/2?"left":"right")+(y<h/2?"Top":"Bottom"));
      }
      const blocked=["flags","orbit"].filter(id=>{
        const a=document.getElementById(id).getBoundingClientRect();
        return a.left<c.x+r&&a.right>c.x+l&&a.top<c.y+b&&a.bottom>c.y+t;
      });
      const controls=[...document.querySelectorAll("#orbit button,#visibilityFlag")].map(button=>{
        const a=button.getBoundingClientRect(),x=a.x+a.width/2,y=a.y+a.height/2;
        return {id:button.id,x,y,hit:button.contains(document.elementFromPoint(x,y))};
      });
      const {isolated,visible,selected,camera,target,preview}=p2Inspect();
      const drawn=Object.keys(p2Inspect(isolated?.members||[]).matrices);
      return {w,h,l,t,r,b,blocked,controls,isolated,visible,selected,camera,target,preview,drawn,quadrants:[...quadrants]};
    };
  });
  async function check(id,n,members,minQuadrants){
    await ready();
    const frame=await capture.evaluate(read=>read());
    assert(frame,"Missing grouped frame");
    const {w,h,l,t,r,b,blocked,controls,isolated,visible,selected}=frame;
    assert(isolated?.field==="unit"&&isolated.id===id&&visible===n&&!selected&&!frame.preview,id);
    assert.equal(frame.drawn.length,n,id);
    if(members)assert.deepEqual(frame.drawn.sort(),[...members].sort(),id);
    // Opposite hands should span the frame. The two axles can project
    // into the same quadrants, so require all eight mesh IDs above.
    if(minQuadrants>1)assert(l<w/2&&r>w/2&&frame.quadrants.length>=minQuadrants,JSON.stringify(frame));
    assert(l>0&&r<w&&t>0&&b<h&&Math.max(r-l,b-t)>70&&!blocked.length,JSON.stringify(frame));
    assert(controls.length===7&&controls.every(e=>e.hit),JSON.stringify(controls));
    return frame;
  }
  for(const [number,pos,count,members,minQuadrants=1,sheet] of cases){
    let button;
    if(pos.includes("+")){
      if(await el("#assemblyPanel").isVisible())await el("#assemblyBack").tap();
      await el("#search").fill(number);
      const row=el('#results details[data-kind="unit"][data-status="candidate"]');
      await row.locator("summary").tap();
      button=row.locator("[data-unit-view]");
    }else{
      await el("#assemblyQuery").fill(number);
      let list=el("#assemblyResults");
      if(sheet){
        // Multi-sheet results start collapsed. The RWD comparison also
        // prints the code but must never expose an assembly button.
        const row=name=>list.locator("details").filter({has:page.getByText(name,{exact:true})});
        const variant=row("RWD rear suspension"),target=row(sheet);
        if(!await variant.evaluate(el=>el.open))await variant.locator("summary").tap();
        await variant.locator(".drawingBody").waitFor();
        assert.equal(await variant.locator("[data-unit-view]").count(),0);
        if(!await target.evaluate(el=>el.open))await target.locator("summary").tap();
        list=target;
      }
      button=list.locator('[data-position="'+pos+'"] [data-unit-view]');
    }
    const id=await button.getAttribute("data-unit-view");
    const label=await button.getAttribute("aria-label");
    const choices=[revisions,selectors].find(ns=>ns.includes(number));
    assert(label.includes(number),label);
    if(choices)assert(!label.includes(choices.find(n=>n!==number)),label);
    if(members)assert(id.endsWith("/"+pos+"/"+(choices?choices.join("+"):number)),id);
    const verify=()=>check(id,count,members,minQuadrants);
    await button.tap();
    await verify();
    await page.setViewportSize(small);await verify();
    await el("#car").press("f");await verify();
    if(number==="31686169"){
      for(const selector of ["#closeTool",'#tools [data-tool="parts"]']){
        await el(selector).tap();
        const before=await verify(),up=before.controls.find(e=>e.id==="tiltUp");
        await page.touchscreen.tap(up.x,up.y);await ready();
        const after=await page.evaluate(()=>p2Inspect());
        assert.equal(after.isolated?.id,before.isolated.id);
        assert(after.camera[2]-after.target[2]>before.camera[2]-before.target[2]);
        await el("#car").press("f");await verify();
      }
    }
    await page.setViewportSize(phone);await verify();
    await el("#visibilityFlag").tap();await ready();
    assert.equal(await page.evaluate(()=>p2Inspect().isolated),null,id);
  }
  await capture.dispose();assert.deepEqual(errors,[]);
  console.log("Related models clear phone controls after Fit and resize, including the cabin, both selector ranges and each axle.");
}finally{await browser.close();}
