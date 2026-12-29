import * as T from "three";
import {poseMatrices,posedMatrix,world} from "./geometry.js";

const $=id=>document.getElementById(id);
const mm=v=>Math.round(v).toLocaleString("en-US")+" mm";
const titles={hood:"Hood",liftback:"Trunk","front-door-l":"Front left","front-door-r":"Front right",
  "rear-door-l":"Rear left","rear-door-r":"Rear right"};
const doors=k=>k.includes("-door-");

const groups={
  door:{all:"Hinges and check strap",upper:"Upper hinge",lower:"Lower hinge",check:"Check strap",
        latch:"Latch and striker · slow motion"},
  hood:{all:"Hinge and gas spring",links:"Four-bar hinge",spring:"Gas spring",
        keepers:"Left hood lock · assembly",wire:"Left hood lock · inside",keepersR:"Right hood lock · assembly",wireR:"Right hood lock · inside"},
  liftback:{all:"Hinge and power drive",pivot:"Upper hinge",drive:"Power drive",receiver:"Lock and cup · slow motion",catch:"Inside the lock · slow motion"}
};
const bonnetStudy=d=>["keepers","keepersR","wire","wireR"].includes(d);
const insideLock=d=>d==="wire"||d==="wireR";
const notes={
  upper:"The door leaf turns above the fixed arm. The screw seats, bushing and pin are separate.",
  lower:"The lower hinge shares the upper pin line. The rear door has a longer lower bracket.",
  check:"The strap pivots at the body and slides through a guide on the door.",
  latch:"Watch the fork clear the striker loop in the first 3.5°. The covers fade with the car. The release lever and pawl are omitted.",
  links:"Two links move the hood up and forward at the hinge. Left side shown.",
  spring:"The cylinder and rod turn at opposite ends. Left side shown.",
  keepers:"The wire loop lifts from the socket. Choose Inside to see it pass the fork. Rise follows the normal to the lock mount.",
  wire:"The loop moves with the hood. The fork and pawl stay in a released position. Rise measures loop travel away from the mount.",
  pivot:"The glass and liftback rotate together about the upper hinge. Left side shown.",
  drive:"Both ends pivot as the drive extends. Left side shown.",
  receiver:"The lock rises out of the recessed cup. The loop stays bolted to the sill. Select Inside the lock for a clear view.",
  catch:"The open fork moves with the hatch. The sill loop stays still. The lock internals are estimates, shown released throughout."
};
function hardware(r,key,detail){
  const n=r.component;
  if(key==="hood"){
    if(bonnetStudy(detail)){
      const side=detail.endsWith("R")?"R":"L";
      if(!n.endsWith(" "+side))return false;
      if(insideLock(detail))return /^(Hood striker|Latch (jaw|pawl|inner spindle|outer spindle)) [LR]$/.test(n);
      return n.startsWith("Hood striker")||r.assembly_id==="hood-lock-"+side.toLowerCase();
    }
    if(r.class!=="Bonnet hardware"||!n.endsWith(" L"))return false;
    const spring=/strut|upper eye pin|rail /.test(n);
    return detail==="all"||(detail==="spring"?spring:!spring);
  }
  if(key==="liftback"){
    if(detail==="catch")return n==="Sill catch"||/^Liftback lock (fork|pawl|spindle [LR])$/.test(n);
    if(detail==="receiver")return n.startsWith("Sill catch")||(n.startsWith("Liftback lock ")&&n!=="Liftback lock switch");
    return r.class==="Hatch linkage"&&n.endsWith(" L")&&
     (detail==="all"||n.startsWith(detail==="pivot"?"Gate hinge ":"Gate drive "));
  }
  if((r.class!=="Door hardware"&&r.class!=="Pillar hardware")||
     !n.startsWith(key.startsWith("front")?"Front ":"Rear ")||
     !n.endsWith(key.endsWith("-l")?" L":" R"))return false;
  if(detail==="latch")return / (striker (plate|loop|top head|bottom head)|latch (fork|pivot|buffer|buffer stud)) [LR]$/.test(n);
  if(detail==="check")return n.includes(" check ");
  if(detail==="all")return / (hinge|check) /.test(n);
  return n.includes(" "+detail+" hinge ");
}

export function openingInspector({src,s,view,save,switchLens,adjust,settle,refresh,playRelease,playback}){
  const {openings,nominal,bounds,body}=src.reach;
  if(!nominal)document.querySelector('[data-lens="travel"]').hidden=true;
  let mode="all",key="hood",focus=[],extra=[],drawing=[],moving=new Set();
  let detail="all";
  const options=$("linkageDetail"),play=$("playLatch");
  const choices=()=>groups[doors(key)?"door":key];
  const gateStudy=d=>d==="receiver"||d==="catch";
  const available=d=>bonnetStudy(d)?!!src.hoodLocks:gateStudy(d)?!!src.release?.liftback:d!=="latch"||!!src.release;
  const release=()=>mode==="hinges"&&(detail==="latch"||gateStudy(detail)||bonnetStudy(detail));
  const lensButtons=document.querySelectorAll("[data-lens]");
  const active=()=>mode!=="all"&&s.tool==="motion";
  const projection=()=>mode==="travel";
  const alpha=()=>+$("motionFade").value/100;
  const clean=()=>{
    for(const mesh of drawing){
      mesh.removeFromParent();mesh.geometry.dispose();mesh.material.dispose();
    }
    drawing=[];extra=[];focus=[];
  };
  function outline(points,color,opacity,order){
    const plan=doors(key);
    const coords=points.map(([x,h])=>world(plan?[x,h,840]:[x,-770,h]));
    const geometry=new T.BufferGeometry().setFromPoints(coords);
    const line=new T.LineLoop(geometry,new T.LineBasicMaterial({
      color,opacity,transparent:true,depthTest:false,depthWrite:false,toneMapped:false
    }));
    line.renderOrder=order;line.layers.set(1);line.raycast=()=>{};
    drawing.push(line);
    return line;
  }
  function guides(){
    const group=openings[key];
    for(const entry of group.guides){
      const end=entry.layer==="CLOSED"||entry.layer==="OPEN";
      outline(entry.outline,end?0x0e5572:0x357c95,end?.92:.47,100);
    }
    extra=[outline(group.envelope,0xc17812,.95,101)];
  }
  function number(label,name,value){
    $(label+"Name").textContent=name;
    $(label+"Value").textContent=value;
  }
  function read(){
    if(!active())return;
    const group=openings[key],angle=s.channels[key];
    $("reachRange").value=angle;
    $("reachDegrees").textContent=release()?angle.toFixed(2)+"° / 3.50°":angle+"° / "+group.limit_deg+"°";
    if(release()){
      if(bonnetStudy(detail)){
        const h=src.hoodLocks;
        const origin=world(detail.endsWith("R")?h.right_mm:h.left_mm);
        const pose=poseMatrices(src,s.channels).hood;
        const delta=origin.clone().applyMatrix4(pose).sub(origin);
        const rise=Math.max(0,delta.dot(world(h.normal).normalize())*1000);
        $("reachDegrees").textContent=angle.toFixed(2)+"° · Rise "+rise.toFixed(1)+" mm";
      }
      const job=playback();
      play.textContent=job?.source==="release"&&Object.hasOwn(job.goals,key)?
        (job.paused?"Resume":"Pause"):(angle>=3.5?"Close slowly":bonnetStudy(detail)?"Lift slowly":gateStudy(detail)?"Watch lift":"Watch release");
    }
    if(!projection())return;
    const [sample,minX,minY,,maxX,maxY,maxZ]=group.samples[Math.round(angle*10)];
    if(angle!==sample)$("reachDegrees").textContent=angle.toFixed(2)+"° · "+sample.toFixed(1)+"° sample";
    if(doors(key)){
      const side=key.endsWith("-l")?-minY:maxY;
      number("extent","From centerline",mm(side));
      const edge=key.endsWith("-l")?-body.min_mm[1]:body.max_mm[1];
      number("other","Beyond body",mm(Math.max(0,side-edge)));
      number("peak","Max beyond body",mm(Math.max(0,group.outboard.mm-edge))+" at "+group.outboard.degrees+"°");
    }else{
      const trunk=key==="liftback";
      number("extent","Height now",mm(maxZ));
      if(trunk){
        number("other","Behind bumper",mm(Math.max(0,maxX-bounds.max_mm[0])));
        number("peak","Max behind bumper",mm(Math.max(0,group.rearward.mm-bounds.max_mm[0]))+" at "+group.rearward.degrees+"°");
      }else{
        number("other","From X = 0",mm(minX));
        number("peak","Peak height",mm(group.highest.mm)+" at "+group.highest.degrees+"°");
      }
    }
  }
  function select(next,id){
    if(!nominal&&next==="travel")next="hinges";
    if(next!==mode||key!==id){
      clean();
      if(next!==mode||!doors(key)||!doors(id)||detail==="latch")detail="all";
    }
    mode=next;key=id;
    if(mode!=="hinges")$("motionPanel").classList.remove("detailFirst");
    moving=new Set(openings[key].components);
    for(const button of lensButtons)button.setAttribute("aria-pressed",String(button.dataset.lens===mode));
    for(const el of document.querySelectorAll("[data-opening]"))
      el.classList.toggle("current",active()&&el.dataset.opening===key);
    $("reachPanel").hidden=!active();
    $("actionInfo").hidden=active();
    if(!active())return;
    const group=openings[key];
    $("reachData").hidden=!projection();
    $("reachTitle").textContent=titles[key];
    $("linkageOptions").hidden=projection();
    const pick=choices();
    options.replaceChildren(...Object.entries(pick).filter(([k])=>available(k)).map(([k,title])=>new Option(title,k)));
    options.value=detail;
    play.hidden=!release();
    $("motionPanel").classList.toggle("detailFirst",mode==="hinges"&&detail!=="all");
    $("lockLegend").hidden=!release();
    $("lockPawl").hidden=detail==="latch";
    $("reachRange").max=release()?3.5:group.limit_deg;
    $("reachRange").step=release() ? .01 : src.playback ? .1 : 1;
    $("reachSave").hidden=!projection();
    $("reframeMotion").textContent=projection()?"Recenter":"Frame hardware";
    const basis=projection()&&key==="liftback"?"Peak height "+mm(group.highest.mm)+" at "+group.highest.degrees+"°. From the model’s rear edge. ":
      doors(key)?"Body width excludes mirrors and wheels. Windows up, mirrors extended. ":"Heights use nominal ground. ";
    $("reachNote").textContent=projection()?basis+
      "Blue outlines show positions. Gold encloses 0.1° samples. Convex projections fill gaps. Estimated travel only. Verify clearance on the vehicle.":
      (notes[bonnetStudy(detail)?detail.replace(/R$/,""):detail]||(key==="hood"?"Two links guide the hood while the spring extends. Left side shown.":
       key==="liftback"?"The upper hinge turns as the powered support extends. Left side shown.":
       "Two hinges carry the door. Watch the strap slide through the check mechanism."))+
       " Estimated hardware. Drag to rotate.";
    if(projection()&&!drawing.length)guides();
    read();
  }
  function showDetail(value,now=true){
    if(!active()||projection()||!Object.hasOwn(choices(),value)||!available(value))return;
    if(now)settle();
    detail=value;
    if(release()&&s.channels[key]>3.5)adjust(key,0);
    select(mode,key);
    if(now){refresh();frame();if(release())$("scroll").scrollTop=0;}
  }
  options.onchange=()=>showDetail(options.value);
  play.onclick=()=>{if(release())playRelease(key);};
  // Apply section colours only while inspecting the released mechanism.
  // The geometry, catalogue finishes and source exports are unchanged.
  function partTint(r){
    if(!active()||!release()||!hardware(r,key,detail))return "";
    if(/^(Hood striker [LR]|Sill catch)$/.test(r.component)||r.component.includes(" striker loop "))return "loop";
    if(/Latch jaw [LR]$|Liftback lock fork$| latch fork [LR]$/.test(r.component))return "fork";
    if(/Latch pawl [LR]$|Liftback lock pawl$/.test(r.component))return "pawl";
    if(bonnetStudy(detail)||gateStudy(detail))return r.motion_track?"moving":"fixed";
    return "";
  }
  function context(shown){
    if(!active())return false;
    focus=shown.filter(m=>projection()?moving.has(m.name):hardware(m.userData.record,key,detail));
    $("linkageCount").textContent=focus.length+" parts";
    if(!focus.length)return false;
    view.accent(focus,alpha());
    return true;
  }
  function attach(){
    if(!active())return;
    for(const line of drawing)view.model.add(line);
    read();
  }
  function frame(){
    if(!active()||!focus.length)return;
    const plan=doors(key);
    if(projection()){
      view.frame(plan?"top":"left","ortho",extra,.82);
    }else{
      // Frame the fixed and moving meshes together, including the extreme
      // and middle poses. A user orbit remains untouched during animation.
      const poses=[];
      for(const value of release()?[0,1.5,3.5]:[0,Math.round(openings[key].limit_deg/2),openings[key].limit_deg]){
        const matrices=poseMatrices(src,{...s.channels,[key]:value});
        for(const m of focus){
          const r=m.userData.record;
          if(r.motion_track)poses.push({geometry:m.geometry,matrix:posedMatrix(m,r,matrices)});
        }
      }
      const side=key.endsWith("-l")?1:-1;
      const direction=bonnetStudy(detail)?
        (insideLock(detail)?[-1,.26,detail.endsWith("R")?-.99:.99]:[-.56,.39,detail.endsWith("R")?-1:1]):
        detail==="catch"?[-1,.14,.29]:detail==="receiver"?[-.41,.6,1]:release()?(key.startsWith("front")?[-1,.25,side*.38]:[-.78,.9,side*.38]):plan?[-.68,.27,side]:key==="hood"?[-.21,.33,1]:[.3,.3,1];
      // The previous door position can be on screen for one draw while
      // a newly selected release study closes it. Frame the actual range.
      const stationary=focus.filter(m=>!m.userData.record.motion_track);
      view.frame(direction,"ortho",[...stationary,...poses],release()?.96:.8);
    }
  }
  for(const button of lensButtons)button.onclick=()=>switchLens(button.dataset.lens,key);
  $("reframeMotion").onclick=frame;
  $("reachRange").oninput=e=>adjust(key,+e.currentTarget.value);
  $("motionFade").oninput=()=>{
    $("motionLevel").textContent=$("motionFade").value+"%";view.accent(focus,alpha());
  };
  $("reachSave").onclick=()=>{
    const g=openings[key];
    save(new Blob([g.dxf],{type:"application/dxf"}),"P2-"+key+"-"+g.plane+"-travel-mm.dxf");
  };
  $("motionLens").hidden=false;
  return {select,frame,context,partTint,attach,read,active,projection,detail:showDetail,release,
    get mode(){return mode;},get key(){return key;},
    stats:()=>({mode,key,detail,lines:drawing.length,focus:focus.length,opacity:alpha()})};
}
