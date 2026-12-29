import { stepFiles } from "./step-files.js";
import {loadExterior} from "./exterior.js";
import {cabinSurround} from "./interior-fit.js";
import {parkedSettings,surfaceSTL,restoreSolid} from "./appearance-parts.js";
import {plate} from "./plate.js";
import {meshCache} from "./mesh-cache.js";
import {partBrowser} from "./catalogue.js";
import {availableUnit,inIsolation} from "./unit-views.js";
import {displayName} from "./categories.js";
import {indexPart} from "./part-numbers.js";
import * as T from "three";
import {inspectionParts} from "./pair-section.js";
import {openingInspector} from "./openings.js";
import {lights,optic} from "./lighting.js";
import {airCircuit,airColors,airAngles} from "./vents.js";
import {roofStudy} from "./overhead.js";
import {doorStudy} from "./door.js";
import {selectorNotes} from "./selector.js";
import {testBlock} from "./phone.js";
import {surveyTool} from "./survey.js";
import {isPack,isModule,isControl,cutFor,controlGroups,equipmentCut,equipmentView,packPlayer,packVisible,packNotes,bay} from "./battery.js";
import {underfloorMotion,previewOriginals} from "./underfloor.js";
import { icons } from "./icons.js";
import { player,closures } from "./actuation.js";
import { inletPanel,inletLED } from "./inlet.js";
import { cargoGroup,cargoPanel } from "./cargo.js";
import { remote,signalSurface,litFinish } from "./remote.js";
import { configuration } from "./appearance.js";
import { viewport } from "./stage.js";
import { overlays } from "./overlay.js";
import {unpack,geometry,position,poseMatrices,posedMatrix,mm,finish,binarySTL,checkedSTL,previewIndex,previewOrder,loadPreview,previewGeometry} from "./geometry.js";

const $=id=>document.getElementById(id),all=q=>document.querySelectorAll(q);
const show=(id,on)=>$(id).hidden=!on;
const text=(id,s)=>$(id).textContent=s;
const click=(id,fn)=>$(id).onclick=fn;
const fmt=n=>String(Math.abs(n)<.05?0:+n.toFixed(1));
const signed=n=>(n>.049?"+":"")+fmt(n);
function press(group,value){
  for(const el of all("[data-"+group+"]"))if(el.tagName==="BUTTON")el.setAttribute("aria-pressed",String(el.dataset[group]===value));
}
function node(tag,label,className){
  const el=document.createElement(tag);
  if(label!==undefined)el.textContent=label;
  if(className)el.className=className;
  return el;
}
function table(id,rows,header=true){
  $(id).replaceChildren(...rows.map((cells,i)=>{
    const tr=node("tr");
    tr.append(...cells.map(s=>node(header&&!i?"th":"td",s)));return tr;
  }));
}
let timer,copyRequest;
function message(s="",request){
  if(copyRequest!==request)copyRequest?.abort();
  copyRequest=request;
  clearTimeout(timer);text("toast",s);show("toast",!!s);
  if(s)timer=setTimeout(()=>message(),3400);
}
function fatal(e,retry=false){
  console.error(e);
  $("stage").dataset.busy="error";
  $("loading").querySelector("span").hidden=true;
  if(retry)$("progress").replaceChildren(node("strong",e.message+".")," Try the action again.");
  else text("progress","Model unavailable. "+e.message+" Use a current WebGL 2 browser with gzip support.");
  show("loading",true);
}
function save(blob,name){
  const a=node("a");a.href=URL.createObjectURL(blob);a.download=name;
  document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(a.href),60000);
}
const frames={angle:"Front ¾",back:"Rear ¾",left:"Left",right:"Right",front:"Front",rear:"Rear",top:"Top",below:"Underbody"};
const orthogonal=new Set(["left","right","front","rear","top","below"]);
const headings={inlet:"Charge port",cargo:"Cargo area",survey:"Surface check",phone:"Charging tray",key:"Key & lights",paint:"Colors & trim",views:"View",parts:"Parts",motion:"Motion",explode:"Exploded view",measure:"Measure",
  section:"Section",wheel:"Wheels",cabin:"Cabin",battery:"Traction battery",compare:"Compare geometry"};
// Concealed components alone are deferred for the intact exterior. They are
// addressable from the full catalogue before the first geometry request.
import {hiddenStructure} from "./layers.js";
const trackOrder=["front-door-l","front-door-r","front-window-l","front-window-r","mirror-l","mirror-r",
  "rear-door-l","rear-door-r","rear-window-l","rear-window-r","hood","liftback","charge-flap","front-seat-l","front-seat-r","thigh-l","thigh-r","backrest-l","backrest-r","passage","armrest","armrest-slide","cup-insert"];

async function main(){
  let actuator,keySim,opening,cargo,inlet,leaf,roof,trayCamera="phone";
  const src=JSON.parse(new TextDecoder().decode(await unpack($("program").dataset.source)));
  const {wheels,layers,channels}=src;
  for(const [layer,records] of Object.entries(layers)){
    for(const r of records){
      r.layer=layer;r.signal=signalSurface(r);r.optic=optic(r);
      r.hiddenStructure=hiddenStructure(layer,r);
      indexPart(r,src.materials[r.mat].name);
    }
  }
  const keys=Object.keys(channels);
  const parked=parkedSettings(src),rest=poseMatrices(src,parked);
  const s={mode:"car",pack:"alone",cut:"closed",bay:"",wheel:src.selected,axle:"front",tool:"",selected:"",isolated:null,
    hidden:new Set(),explode:0,stack:0,deep:false,compare:false,section:false,
    axis:"x",at:2303,flip:false,channels:{...parked},
    points:[],collapsed:false};
  const stage=$("stage"),wheel=()=>wheels.find(r=>r.id===s.wheel);
  const expanded=()=>!!(s.explode||s.stack),posed=()=>keys.some(k=>s.channels[k]!==parked[k]);
  const settings=()=>s.tool==="survey"?parked:s.channels;
  const view=viewport(picked,displayViews,fatal);
  const lamps=lights(view);
  const trial=src.phone?testBlock(src.phone,view,save,()=>trayView("left")):null;
  const overlay=overlays(src,reframe=>{
    if(s.compare){clearPoints();return sync(typeof reframe==="string"?reframe:reframe?"overlay":null);}
  },()=>{if(s.compare){clearPoints();showContext();view.draw();}},save);
  const materials=new Map();
  const compact=matchMedia("(pointer: coarse)").matches||navigator.deviceMemory<=4;
  const cached=meshCache(async r=>meshFor(r,await geometry(r)),{
    budget:(compact?64:192)*1024*1024,grace:compact?60000:120000
  });
  cached.background(document.hidden);
  document.addEventListener("visibilitychange",()=>cached.background(document.hidden));
  // Never mount a substitute body while the project pack is loading or
  // after an integrity failure. The Vehicle action retries a cold start.
  let exterior;
  try{exterior=await loadExterior(src,material);}
  catch(error){
    fatal(error);
    stage.dataset.exteriorError="true";
    text("progress","Project exterior unavailable. Choose Vehicle to reload.");
    document.querySelector('[data-mode="car"]').onclick=()=>location.reload();
    return;
  }
  const {owner}=exterior;
  let visibleCount=0;
  const preview=previewIndex(),proxies=new Map();
  // Keep the complete cabin, including trim catalogued with the exterior.
  const cabin=new Set(previewOrder([...layers.cabin,...layers.exterior.filter(cabinSurround)]));
  let previewData,showingPreview=false,displayed;
  let lookup=new Map(),records=[],epoch=0,shown=[],scrollList=0;
  const current=()=>lookup.get(s.selected),selectedPart=()=>owner(current());
  const hidden=r=>s.hidden.has(owner(r).component_id);
  const ready=r=>!!r&&!!(r.display||r.mm)&&(!r.blob||!!cached.get(r));
  async function surfaceFile(r){
    const cachedMesh=cached.get(r);
    const mesh=cachedMesh||(r.blob?meshFor(r,await geometry(r)):null);
    try{
      if(!r.display)return await binarySTL(mesh.geometry,r);
      const bytes=surfaceSTL(exterior.part(r,mesh),rest);
      return new Blob([bytes],{type:"model/stl"});
    }finally{if(!cachedMesh)mesh?.geometry.dispose();}
  }
  let cutaway=false,surveyOrigin;
  const survey=surveyTool({view,save,contrast:on=>{cutaway=on;showContext();},active:()=>s.tool==="survey",lookup:id=>lookup.get(id),
    getMeshes:r=>shown.filter(m=>m.userData.record===r),surfaceFile,toParts:r=>select(selectedPart()===r?current():r),onPins:f=>view.pins(f),
    async showPart(r){
      if(s.tool!=="survey")return;
      browser.drawings.clearSelection();
      s.selected=surveyOrigin&&owner(surveyOrigin)===r?surveyOrigin.component_id:r.component_id;
      await sync();
    }
  });
  function openSurvey(demo=false){
    surveyOrigin=demo?null:current();
    const r=(!demo&&selectedPart())||lookup.get("panels-front-door-r");
    if(!r?.mm&&!r?.display){message("Choose a part with an installed surface.");return;}
    if(s.collapsed)collapse(false);
    actuator.reset();keySim.reset();returnToVehicle();resetPoses();drawer("survey");
    return survey.open(r,demo);
  }
  click("checkPart",()=>openSurvey());click("startSurvey",()=>openSurvey());
  const styling=src.appearance?await configuration(src.appearance,()=>{
    // One palette is live at a time, including custom picker drags.
    for(const m of materials.values())m.dispose();
    materials.clear();retint();
    if(s.tool==="parts")catalogue();
  }):null;
  if(!styling){show("paintTool",false);show("cabinPaint",false);}
  const hasBays=layers.exterior.some(isModule);
  const hasControl=layers.exterior.some(isControl);
  const packAngle=()=>equipmentView(s.cut,s.pack);
  const installed=()=>s.mode==="car"&&!s.compare&&!s.isolated;
  const full=()=>opening?.active()||s.deep||s.moving||!!s.hidden.size||expanded()||posed()||s.section||s.compare;
  const hasAir=layers.cabin.some(r=>r.component==="Climate centre riser");
  const ducts=()=>hasAir&&s.mode==="cabin"&&!s.compare&&$("cabinGroup").value==="air-routes";
  const hasDriver=layers.cabin.some(r=>r.component==="Steering right voice");
  const driverActive=()=>hasDriver&&s.mode==="cabin"&&!s.compare&&$("cabinGroup").value==="driver-detail";
  const driverText={
    driver:"Seven keys per side. Select a key or its symbol to inspect it.",
    pedals:"The footwell liner, underside panel and lamp are separate. Pedals are shown at rest.",
    mats:"Four bound mats. Choose Clips to see the two retainers on either front mat.",
    clips:"The socket and ring lift with the mat. The pin stays in the carpet. Illustrative travel only. Pin locations and fit are estimates."
  };
  let driverLens="driver",matSide="L",matPin="Outer";
  const matMoves=n=>/^(Foot mat|(?:Inner|Outer) mat (?:backing ring|socket)) /.test(n)&&n.endsWith(" "+matSide);
  const matDetail=()=>driverActive()&&driverLens==="clips";
  function driverPart(n){
    if(driverLens==="driver")return n.startsWith("Steering ");
    if(driverLens==="pedals")return !n.endsWith(" R")&&/^(Footwell |Brake|Accelerator|Footrest|Left lower dash|Upper footwell|Carpet|Foot mat |Inner mat |Outer mat )/.test(n);
    if(driverLens==="mats")return /^(Foot mat |Rear mat |Inner mat |Outer mat )/.test(n);
    return n==="Carpet"||matMoves(n)||n.endsWith(" mat floor pin "+matSide);
  }
  function driverUI(){
    show("driverPanel",driverActive());show("pinPanel",matDetail());
    press("driver",driverActive()?driverLens:"");press("matside",matSide);press("pin",matPin);
    text("matRise",$("matLift").value+" mm");text("driverHint",driverText[driverLens]);
  }
  function driverFrame(){
    if(driverLens==="mats")return view.frame([.28,1,0],"ortho",shown,.92);
    const focus=shown.filter(m=>{
      const n=m.userData.record?.component||"";
      if(driverLens==="driver")return n==="Steering rim";
      if(driverLens==="pedals")return /^(Footrest|Brake|Accelerator|Footwell undertray L)$/.test(n);
      return n===matPin+" mat socket "+matSide||n===matPin+" mat floor pin "+matSide;
    });
    if(!focus.length)return view.frame("keep","ortho");
    if(driverLens==="driver")return view.frame([1,Math.tan(19*Math.PI/180),0],"ortho",focus,.98);
    if(driverLens==="pedals")return view.frame([1,.14,.027],"ortho",focus,.9);
    const sign=(matSide==="L"?1:-1)*(matPin==="Outer"?1:-1);
    const direction=matPin==="Outer"?[.59,.47,sign]:[1,.48,-sign*.29];
    return view.frame(direction,"ortho",focus,.65);
  }
  const air={path:"all",case:true,trim:false};
  function airPart(r){
    const k=airCircuit(r);
    if(k==="case"||k==="trim")return air[k];
    return !!k&&(air.path==="all"||air.path===k);
  }
  const airMeshes=()=>shown.filter(m=>m.userData.record&&airPart(m.userData.record));
  function airUI(){
    driverUI();show("airPanel",ducts());show("cabinHint",!driverActive()&&!ducts()&&!leaf?.active()&&!roof?.active());
    press("air",air.path);
    $("airBox").setAttribute("aria-pressed",String(air.case));
    $("airTrim").setAttribute("aria-pressed",String(air.trim));
    text("airOpacity",$("airFade").value+"%");
  }
  const defaultView=()=>driverActive()?"driver":roof?.active()?"roof":leaf?.active()?"leaf":ducts()?"ducts":s.compare?"overlay":s.mode==="wheel"?"detail":s.mode==="cabin"?"seat":s.mode==="battery"?"battery":"angle";

  const screenPart=id=>/^cockpit-(centre-display(?:-|$)|display-console-shroud$|display-cradle$|lower-stack-skirt$)/.test(id);
  let screenInstalled=true;
  function baseScope(r){
    if(s.compare){
      if(overlay.context==="none")return false;
      if(overlay.context==="contact")return r.component_id===overlay.selected?.id;
      return overlay.context==="car"||r.layer==="cabin";
    }
    if(s.mode==="battery")return isPack(r)?packVisible(r,s.cut):s.pack==="car";
    if(s.mode==="cabin"){
      const group=$("cabinGroup").value;
      if(driverActive())return r.layer==="cabin"&&driverPart(r.component);
      if(roof?.active())return roof.inView(r);
      if(leaf?.active())return leaf.inView(r);
      if(ducts())return airCircuit(r)?airPart(r):
        +$("airFade").value>0&&(["Centre console","Cockpit"].includes(r.class)||
          /^(greenhouse-windscreen|glazing-seals-windscreen-|aperture-supports-front-dash-crossmember)/.test(r.component_id));
      if(group.startsWith("cargo-"))return cargoGroup(r,group);
      if(r.layer!=="cabin")return false;
      if(s.tool==="phone"&&group==="Centre console"&&screenPart(r.component_id))return true;
      if(group==="rear-seats")return /^(Rear seats|Rear armrest|Centre restraint|Ski hatch|Backrest L|Backrest R)$/.test(r.class);
      return !group||r.class===group;
    }
    if(s.mode==="wheel")return r.layer===s.wheel&&(r.assembly_id===s.axle+"-brake-l"||
      (!$("brakes").checked&&r.assembly_id===s.axle+"-wheel-l"));
    return true;
  }
  function visible(r){
    if(hidden(r))return false;
    if(s.isolated)return inIsolation(s.isolated,r);
    if(installed()&&cabin.has(r))return true;
    return baseScope(r)&&(!r.hiddenStructure||roof?.active()||ducts()||leaf?.active()||full()||r.component_id===s.selected||s.mode==="battery"&&isPack(r));
  }
  function material(r){
    const highlight=s.tool==="parts"&&r.component_id===selectedPart()?.component_id&&s.isolated?.field!=="component_id";
    const lit=keySim?.isLit(r.signal)||false;
    const lamp=highlight||lit?"":r.optic;
    const circuit=ducts()&&!highlight?airCircuit(r):"";
    const lift=highlight?"":leaf?.partColor(r);
    const reading=!highlight&&roof?.bright(r);
    const latch=highlight?"":opening?.partTint(r);
    const lettered=r.component_id==="rear-bumper-plate-insert";
    // Moving sheets and glass are visible from the inside even at rest.
    // Keep their sidedness independent of the other controls.
    const exposed=!!r.skin&&(!!r.motion_track||r.skin==="glass"||r.skin==="roof"||
      !installed()||expanded()||s.section||!!s.hidden.size);
    const key=[r.skin,exposed,reading,lift,latch,circuit,r.mat,r.finish_role,r.color,highlight,lit?r.signal:"",lamp,
      r.component_id===inletLED&&s.tool==="inlet"?"inlet":"",lettered?"plate":""].join("-");
    if(!materials.has(key)){
      const m=finish(src.materials[r.mat],r.color,highlight,r,styling);
      if(lift){
        const tone={pane:0x4486aa,carrier:0xf88127,drive:0xd3a04e,guide:0x45535e,fastener:0xa0a7ac};
        m.color.setHex(tone[lift]);m.metalness=.23;m.roughness=.44;
        m.name+=" · "+lift+" view";
        if(lift==="pane"){
          m.transparent=true;m.opacity=.43;m.depthWrite=false;m.metalness=.02;
          m.side=T.FrontSide;
        }
      }
      if(latch){
        const tones={loop:0xffb23b,fork:0x287cad,pawl:0xbd5835,moving:0x90a5ad,fixed:0x445561};
        m.color.setHex(tones[latch]);m.metalness=.27;m.roughness=.42;
        m.name+=" · "+latch+" study";
      }
      if(circuit){
        m.color.setHex(airColors[circuit]);m.metalness=.16;m.roughness=.52;
        m.name+=" · "+circuit+" view";
      }
      if(!highlight)litFinish(m,r.signal,lit);
      if(lamp)lamps.decorate(m,lamp);
      if(reading){m.emissive.setHex(0xffdda3);m.emissiveIntensity=1.85;m.color.setHex(0xfff4da);}
      if(lettered)plate(m,r);
      if(r.skin)exterior.apply(m,r.skin,exposed);
      materials.set(key,m);
    }
    return materials.get(key);
  }
  let inspectionLayers=null;
  function clearInspection(){
    if(!inspectionLayers)return;
    for(const m of inspectionLayers){
      m.removeFromParent();
      m.geometry.dispose();m.material.dispose();
    }
    inspectionLayers=null;
    show("pairCut",false);
    view.accent([],1);
  }
  function showContext(){
    if(inspectionLayers){
      view.accent(inspectionLayers,Math.min(.3,overlay.strength*.21));
      return;
    }
    if(s.compare&&overlay.selected){view.accent(overlay.meshes,overlay.strength);return;}
    if(inlet?.context()||opening?.context(shown))return;
    if(s.tool==="phone"&&trayCamera==="loom"&&s.mode==="cabin"){
      view.accent(loomMeshes(),$("loomOnly").checked?0:.18);return;
    }
    if(s.tool==="phone"&&trayCamera==="selector"&&s.mode==="cabin"){
      view.accent(selectorMeshes(),+$("switchContext").value/100);return;
    }
    if(s.tool==="phone"&&trayCamera==="charger"&&s.mode==="cabin"){
      const parts=shown.filter(m=>m.name.startsWith("centre-console-charging-module-")||
        (!isolatedCharger&&m.name.startsWith("centre-console-front-socket-")));
      view.accent(parts,isolatedCharger?0:+$("moduleContext").value/100);return;
    }
    if(s.tool==="phone"&&trayCamera==="left"&&s.mode==="cabin"){
      const parts=shown.filter(m=>/^centre-console-(charging-|phone-|front-socket-)/.test(m.name));
      parts.push(...shown.filter(m=>m.visible&&
        (/^cockpit-(centre-display-(case|lens|surround|backing)$|display-console-shroud$)/.test(m.name)||
         /^centre-console-(knob|knob-skirt|audio-switch-rim)$/.test(m.name))));
      if(trial)parts.push(trial.sample);
      view.accent(parts,.13);return;
    }
    const r=selectedPart();
    if(r&&(s.tool==="parts"||s.tool==="survey")&&!s.compare&&!s.hidden.has(r.component_id)&&s.isolated?.field!=="component_id"){
      const targets=shown.filter(m=>m.userData.record===r);
      if(targets.length&&shown.length>targets.length){
        view.accent(targets,s.tool==="survey"?(cutaway?0:.12):+$("contextLevel").value/100,s.tool==="parts");
        return;
      }
    }
    if(roof?.accent()||leaf?.accent())return;
    if(ducts()&&!s.isolated){
      view.accent(airMeshes(),+$("airFade").value/100);return;
    }
    if(s.mode==="battery"&&s.bay&&s.tool==="battery"&&!s.isolated&&!s.compare){
      const focus=shown.filter(m=>bay(m.userData.record)===s.bay);
      if(focus.length){view.accent(focus,+$("contextLevel").value/100);return;}
    }
    if(s.mode==="battery"&&s.pack==="car"&&!s.isolated&&!s.compare){
      view.accent(shown.filter(m=>isPack(m.userData.record)),+$("packAlpha").value/100);
      return;
    }
    view.accent([],1);
  }
  function present(meshes,scope,quick){
    shown=exterior.compose(meshes,scope);
    visibleCount=scope.length;
    for(const m of shown)if(screenPart(m.name))m.visible=true;
    retint();pose();
    const tiresPresent=layers[s.wheel].every(r=>r.role!=="tyre"||!hidden(r));
    view.set(shown,wheel(),installed()&&!expanded()&&tiresPresent,true,quick);
  }
  function retint(){
    exterior.tint();
    showContext();
  }
  function meshFor(r,geo){
    const mesh=new T.Mesh(geo,material(r));
    mesh.matrixAutoUpdate=false;mesh.name=r.component_id;mesh.userData.record=r;
    return mesh;
  }
  function pose(movingOnly=false){
    const moveUnderfloor=underfloorMotion(s);
    const poses=(s.compare&&overlay.poses)||poseMatrices(src,settings());
    for(const mesh of shown){
      const r=mesh.userData.record;
      if(!r||(movingOnly&&!r.motion_track))continue;
      if(r.component_id.startsWith("overhead-visor-vanity-lens-"))mesh.material=material(r);
      position(mesh,r,poses,s.explode,s.stack);
      moveUnderfloor?.(mesh,r);
      if(matDetail()&&matMoves(r.component))mesh.matrix.elements[13]+=+$("matLift").value/1000;
      // Keep the supporting layer still in each cropped equipment view.
      // All displayed solids get the same offset. Pairwise travel stays intact.
      if(s.mode==="battery"&&s.pack==="spread"&&equipmentCut(s.cut))
        mesh.matrix.elements[13]-=(s.cut==="pocket"?.342:.416)*s.stack/100;
    }
    view.draw();
  }
  function displayViews(){
    press("camera",view.projection);press("view",view.view);
    if(view.underneath&&installed()&&!full()){
      $("full").checked=s.deep=true;
      // A pick that also changes mode starts its own load in this turn.
      const request=epoch;
      queueMicrotask(()=>{if(epoch===request)sync();});
    }
  }
  function frame(kind){
    if(!shown.length)return;
    if(inspectionLayers){clearInspection();showContext();}
    view.marker(null);
    if(kind==="driver"&&driverActive())return driverFrame();
    if(kind==="roof"&&roof?.active())return roof.frame();
    if(kind==="leaf"&&leaf?.active())return leaf.frame();
    if(ducts()&&!s.isolated&&!["keep","selected"].includes(kind)){
      const focus=airMeshes();
      return view.frame(airAngles[kind]||kind,"ortho",focus.length?focus:null,.86);
    }
    if(kind==="locate"&&s.compare&&overlay.selected){
      view.frame(overlay.direction(true),"persp");
      if(overlay.point)view.witness(overlay.point);else view.marker(overlay.selected.mesh);
    }else if((kind==="pair"||kind==="point")&&s.compare&&overlay.selected?.study){
      const g=overlay.selected;
      const meshes=[g.mesh,...shown.filter(m=>m.userData.record?.component_id===g.id)];
      const cut=kind==="point"&&g.study.info.section;
      if(cut){
        inspectionLayers=inspectionParts(cut);
        for(const m of inspectionLayers)view.model.add(m);
        showContext();
        const [nx,ny]=cut.normal;
        view.frame([-nx,0,ny],"ortho",inspectionLayers,.86);
        show("pairCut",true);show("pairDXF",!!g.dxf);
        const label=cut.axes==="XZ"?"Y = "+(+cut.station_mm.toFixed(4))+" mm":"Vertical section";
        text("pairPlane",label);
        $("pairCut").querySelector("span:last-child").hidden=!cut.shared?.length;
      }else view.frame(overlay.direction(),"ortho",meshes,.91);
      if(kind==="point"){
        const gap=g.study.site.distanceTo(g.study.reference);
        const mid=g.study.site.clone().lerp(g.study.reference,.5);
        view.witness(overlay.point,Math.max(.006,Math.min(16,gap*2.6)),mid);
      }else view.witness(overlay.point);
    }else if(kind==="overlay"&&s.compare&&overlay.selected){
      view.frame(overlay.direction(),"persp",overlay.meshes,overlay.selected.positive?.98:1);
    }else if(kind==="switchgear"&&s.mode==="battery"&&s.pack==="car"){
      view.frame(kind,"persp",shown.filter(m=>isPack(m.userData.record)),.71);
    }else if(kind==="bay"&&s.bay){
      view.frame("keep",view.projection,shown.filter(m=>bay(m.userData.record)===s.bay),.68);
    }else if(["selected","outside","example"].includes(kind)&&s.selected){
      const targets=shown.filter(m=>m.userData.record===selectedPart());
      let angle=kind==="outside"?[-6.35,2.4,selectedPart().component_id.endsWith("-l")?7.7:-7.7]:"keep";
      // Look at the rear-facing ports, screen and light bar from behind.
      // The phone tray is easiest to read from above.
      if(kind==="example")angle=s.selected.startsWith("centre-console-charging-")?"phone":[1,.23,.34];
      if(targets.length)view.frame(angle,view.projection,targets,s.isolated?.field==="component_id"?1:.72);
    }else if(kind==="keep")view.frame("keep");
    else view.frame(kind==="overlay"?"angle":kind,orthogonal.has(kind)?"ortho":"persp");
  }
  function restoreDetailControls({row,back}){
    if(!displayed)return;
    const {deep,mode,compare,cut,wheel,isolated,hidden}=displayed;
    const selected=back?"":displayed.selected;
    $("full").checked=s.deep=deep;
    show("quickView",showingPreview);
    show("resolution",showingPreview&&!!selected);
    // Back clears the pick but its replacement scene may still need the
    // same request. Restore the committed scope without reopening detail.
    const changed=mode!==s.mode;
    if(s.selected||back){
      s.mode=mode;s.compare=compare;
      if(s.cut!==cut){s.cut=cut;packUI();}
    }else if(changed)return;
    s.selected=selected;s.isolated=isolated;s.hidden=new Set(hidden);
    const sameWheel=wheel===s.wheel;
    if(!sameWheel){s.wheel=wheel;setupCatalogue();wheelInfo();}
    if(changed){
      const active=document.activeElement?.dataset.view;
      views();
      if(active)($("views").querySelector('[data-view="'+active+'"]')||$("views").firstChild).focus({preventScroll:true});
    }
    if(!current())browser.drawings.clearSelection();
    // Back already restored the list. Rebuilding it would drop row focus.
    if(s.tool==="parts"&&(!back||!sameWheel))catalogue(sameWheel?row:null);
    flags();retint();
  }
  async function sync(focus=null,request={}){
    const {unit}=request;
    clearInspection();trial?.hide();
    // A saved study always belongs to the bundle's as-generated wheel layer.
    if(s.compare&&overlay.selected?.study&&s.wheel!==src.selected){
      s.wheel=src.selected;setupCatalogue();wheelInfo();catalogue();
    }
    const id=++epoch;
    cached.begin();
    // A catalogue detail may share another record's surfaces. Keep its
    // identity for navigation, but load and render each owner only once.
    const quick=!unit&&!!preview&&installed()&&s.wheel===src.selected&&!full()&&
      !["measure","survey","inlet","cargo"].includes(s.tool);
    const chosen=unit?null:selectedPart();
    const needed=unit?records.filter(r=>inIsolation(unit.scope,r)):
      records.filter(r=>quick?!r.blob||r===chosen||cabin.has(r)||!!preview.ranges[r.blob]:visible(r));
    const nativeRows=[...new Set(needed.map(owner))].filter(r=>r.blob);
    const detailed=quick?new Set([...cabin,...previewOriginals(chosen,nativeRows)]):null;
    const exact=detailed?[...detailed].filter(r=>r.blob):nativeRows;
    const todo=exact.filter(r=>!cached.get(r));
    stage.dataset.busy="true";
    show("resolution",false);
    show("quickView",false);
    // Keep progress for a cold load, without flashing it over short local work.
    const first=quick&&!proxies.size;
    const loadingCabin=first&&cabin.size>0;
    let progressTimer;
    if(first||todo.length){
      $("loading").querySelector("span").hidden=false;
      text("progress",loadingCabin?"Loading vehicle and cabin…":first?"Loading exterior preview…":"Loading full detail…");
      if(first||!shown.length)show("loading",true);
      else progressTimer=setTimeout(()=>{if(id===epoch)show("loading",true);},150);
    }
    try{
      let next=0,completed=0;
      async function loader(){
        while(next<todo.length&&id===epoch){
          const r=todo[next++];await cached.request(r);
          ++completed;
          if(id===epoch&&completed%36===0)text("progress",(loadingCabin?"Vehicle and cabin":"Full detail")+" · "+Math.round(100*completed/todo.length)+"%");
        }
      }
      const jobs=Array.from({length:Math.min(6,todo.length)},loader);
      if(quick&&!proxies.size)jobs.push(previewData??=loadPreview(preview));
      await Promise.all(jobs);
      if(id!==epoch)return;
      if(quick&&!proxies.size){
        const bytes=await previewData;
        if(id!==epoch)return;
        for(const r of records)if(!cabin.has(r)&&preview.ranges[r.blob])
          proxies.set(r,meshFor(r,previewGeometry(r,bytes,preview.ranges[r.blob],preview.indexEncoding)));
      }
      if(unit){
        const hadHidden=s.hidden.size>0;
        returnToVehicle();
        s.isolated=unit.scope;
        if(hadHidden&&s.tool==="parts")browser.clearHiddenLabels();
      }
      const meshes=nativeRows.map(r=>detailed&&!detailed.has(r)?proxies.get(r):cached.get(r));
      if(s.compare&&overlay.selected)meshes.push(...overlay.meshes);
      present(meshes,needed,quick);
      showingPreview=quick;
      // Keep the controls tied to the last scene that actually made it to
      // the screen, even if several newer requests supersede one another.
      displayed={deep:s.deep,mode:s.mode,compare:s.compare,cut:s.cut,wheel:s.wheel,selected:s.selected,
        isolated:s.isolated,hidden:new Set(s.hidden)};
      opening?.attach();
      if(!s.compare)view.marker(null);
      cached.commit(exact,chosen,s.wheel);
      browser.drawings.commit();
      if(s.section)clip(false);
      stage.toggleAttribute("data-part-only",s.isolated?.field==="component_id");
      stage.toggleAttribute("data-unit-only",s.isolated?.field==="unit");
      flags();
      if(focus)frame(focus);
      stage.dataset.shown=String(visibleCount);
      stage.dataset.ready=(s.compare?"compare":s.mode)+"-"+s.wheel;
      stage.dataset.busy="false";
      stage.dataset.revision=String(id);
      show("quickView",quick);
      show("resolution",quick&&!!chosen);
      const count=needed.length.toLocaleString("en-US")+" of "+records.length.toLocaleString("en-US");
      text("density",count+" catalogue records in view. Some details share a surface with their parent part.");
      show("loading",false);
      if(!shown.length)message("No components visible. Use Restore all.");
      $("export").disabled=!ready(selectedPart());
    }catch(e){
      if(id!==epoch)return;
      ++epoch; // Stop the other loaders before they request another group.
      cached.abort();
      if(first)previewData=undefined;
      if(unit)show("quickView",showingPreview);
      else restoreDetailControls(request);
      fatal(e,shown.length>0||s.tool==="phone");
      if(loadingCabin&&!shown.length)text("progress","Vehicle data unavailable. Choose Vehicle to retry.");
      return false;
    }
    finally{clearTimeout(progressTimer);}
  }

  function flags(){
    airUI();leaf?.read(actuator?.active);roof?.read(actuator?.active);
    cargo?.read(actuator?.active);inlet?.read(actuator?.active);
    const mixed=!!s.isolated||!!s.hidden.size;
    stage.toggleAttribute("data-altered",mixed||posed()||expanded()||s.section||s.compare);
    show("visibilityFlag",mixed);
    text("visibilityFlag",s.isolated?.field==="unit"?"Related model ×":
      s.isolated?(s.isolated.field==="component_id"?"Part only ×":"Assembly only ×"):s.hidden.size+" hidden ×");
    show("positionFlag",posed()||expanded());text("positionFlag",expanded()?"Spread ×":"Posed ×");
    show("sectionFlag",s.section);
    text("sectionFlag",s.axis.toUpperCase()+" "+s.at+" ×");
    show("compareFlag",s.compare);
    for(const b of all("#tools [data-tool]")){
      b.disabled=expanded()&&["measure","compare","section"].includes(b.dataset.tool);
      if(b.disabled)b.title="Reassemble first";else b.removeAttribute("title");
    }
    for(const k of ["restore","restoreDetail"])$(k).disabled=!mixed;
    const parts=s.tool==="parts",selected=parts&&!!current();
    show("heading",!selected);show("back",selected);show("refCSV",parts&&!selected);
    show("restore",parts&&!selected&&mixed);show("restoreDetail",selected&&mixed);
    press("mode",s.compare?"":s.mode);press("tool",s.tool);press("axle",s.axle);
    show("axleBtns",s.mode==="wheel");
    $("brakes").closest("label").hidden=s.mode!=="wheel";
    $("wheelMode").hidden=s.mode==="wheel";
    $("wheelCar").hidden=s.mode!=="wheel";
  }
  function drawer(tool){
    if(tool!==s.tool){trial?.hide();packMotion.stop();}
    if(s.tool==="inlet"&&tool!=="inlet")inlet?.leave();
    if(s.tool==="survey"&&tool!=="survey")survey.leave();
    if(s.tool==="motion"&&tool!=="motion")opening?.select("all",opening.key);
    if(s.tool==="key"&&tool!=="key")lamps.leave();
    if(s.tool!==tool&&!["motion","key"].includes(tool))actuator?.stop();
    if(s.tool==="measure"&&tool!=="measure")clearPoints();
    const previous=s.tool;
    const loomMotion=previous==="phone"&&trayCamera==="loom"&&s.mode==="cabin"&&tool==="motion";
    stage.classList.toggle("loomView",loomMotion);
    s.tool=tool;
    if(tool!=="phone")show("trayScreen",false);
    stage.dataset.tool=tool;
    $("studio").classList.toggle("open",!!tool);
    show("drawer",!!tool);
    for(const k of Object.keys(headings))show(k+"Panel",k===tool);
    text("heading",headings[tool]||"");
    $("scroll").scrollTop=0;
    flags();
    retint();
    if(loomMotion&&!view.manual)frameConsoleMotion();
    if(tool&&document.activeElement?.matches(":focus-visible"))$("closeTool").focus({preventScroll:true});
    if(!tool&&previous)document.querySelector('[data-tool="'+previous+'"]')?.focus({preventScroll:true});
  }
  function toggle(tool){
    if(s.collapsed)collapse(false);
    if(tool==="drawing"){paper(true);return;}
    if(tool===s.tool){drawer("");return;}
    if(expanded()&&["measure","section","compare"].includes(tool))return;
    if(tool==="key"){
      if(s.mode!=="car"||expanded()||s.isolated||s.hidden.size||s.section||s.compare)seeCar();
      else drawer("key");
      return;
    }
    if(tool==="paint"){
      if(s.mode==="wheel"||s.compare||s.mode==="battery")return paintView("body");
      if(s.mode==="cabin")return paintView($("cabinGroup").value==="rear-seats"?"rear":"front");
      press("preview","body");
    }
    if(tool==="compare"&&!s.compare){
      resetVisibility();resetPoses();clearPoints();clearClip();
      s.mode="car";s.compare=true;views();drawer(tool);
      if(preview&&!overlay.selected)overlay.init();
      else sync(overlay.selected?.study?"pair":"overlay");
      return;
    }
    if(["motion","explode"].includes(tool)&&s.compare){
      s.compare=false;resetVisibility();sync("angle");
    }
    if(tool==="motion"&&["wheel","battery"].includes(s.mode)){
      s.mode="car";resetVisibility();views();sync("angle");
    }
    drawer(tool);
    if(tool==="parts")catalogue();
    if(tool==="measure"){
      clearPoints();
      if(preview&&installed()&&!full()){
        $("full").checked=s.deep=true;
        sync();
      }
    }
    if(tool==="section"&&!s.section){
      clearPoints();s.section=true;clip(true);sync();
    }
  }
  function collapse(on){
    s.collapsed=on;$("studio").classList.toggle("collapsed",on);show("reveal",on);
    $(on?"reveal":"collapse").focus({preventScroll:true});
  }
  function mode(id){
    actuator?.reset();keySim?.reset();
    s.pack="alone";s.cut="closed";s.bay="";packUI();

    s.mode=id;s.compare=false;clearPoints();clearClip();resetVisibility();resetPoses();
    drawer(id==="car"?"":id);views();sync(defaultView());
  }
  function views(){
    const choices=s.mode==="battery"?{battery:"Pack ¾",under:"Underside",...frames}:s.mode==="wheel"?{detail:"Angle",left:"Face",right:"Inside",top:"Top",front:"Front",rear:"Rear"}:
      s.mode==="cabin"?{seat:"Cabin ¾",...frames}:frames;
    $("views").replaceChildren();
    for(const [key,label] of Object.entries(choices)){
      const b=node("button",label);b.dataset.view=key;
      b.onclick=()=>{if(key==="below"&&!full()){
        $("full").checked=s.deep=true;sync(key);
      }else frame(key);};
      $("views").append(b);
    }
    displayViews();
  }
  function home(){
    s.deep=$("full").checked=false;s.axle="front";$("brakes").checked=false;
    $("cabinGroup").value="";resetList();
    s.flip=false;s.axis="x";mode("car");
  }
  function resetVisibility(){
    s.selected="";s.isolated=null;s.hidden.clear();
  }
  function restore(){
    const keepList=s.isolated?.field==="unit"&&!current()&&!s.hidden.size;
    s.isolated=null;s.hidden.clear();clearPoints();flags();
    if(s.tool==="parts"&&!keepList)catalogue();sync(defaultView());
  }
  let fromExample=false;
  const browser=partBrowser({$,show,text,node,click,press,save,copyText,
    inView:r=>(!roof?.active()||roof.inView(r))&&(!leaf?.active()||leaf.inView(r))&&(!ducts()||airPart(r)),
    hidden,
    showUnit:unit=>{
      if(!current()&&s.tool==="parts"&&browser.unitScope(unit.scope.id)===unit.scope&&availableUnit(unit.scope,lookup))
        sync(unit.camera,{unit});
    },
    select:(r,example=false,row)=>{scrollList=$("scroll").scrollTop;fromExample=example;select(r,true,row);}
  });
  const resetList=browser.reset;
  click("roadmapWiring",()=>{
    $("roadmap").open=false;
    drawer("parts");
    if(current())$("back").click();else catalogue();
    browser.wiring.open();
  });
  function setupCatalogue(){
    records=[...layers.exterior,...layers.cabin,...layers[s.wheel]];
    lookup=new Map(records.map(r=>[r.component_id,r]));
    browser.setup(records,s.wheel);
  }
  function catalogue(retryRow){
    // The original results are still mounted behind the detail. Only the
    // failed pick may resume them, and only if the reader hasn't moved on.
    const retry=retryRow?.isConnected&&
      (browser.wiring.active()?browser.wiring.failedPick(retryRow):browser.drawings.active()||!$("partList").hidden)&&
      document.activeElement===$("back")&&!$("scroll").scrollTop;
    show("listBox",!current());show("detail",!!current());
    if(current())detail(current());
    else if(retry){
      $("scroll").scrollTop=scrollList;
      retryRow.focus({preventScroll:true});
    }else browser.render();
  }
  let contextEdited=false;
  function select(r,fromList=false,row,surface=false){
    if(!r)return;
    if(s.collapsed)collapse(false);
    if(s.mode==="battery"&&isPack(r)&&!packVisible(r,s.cut)){s.cut=cutFor(r);packUI();}
    if(!fromList){scrollList=0;fromExample=false;browser.drawings.clearSelection();}
    const sameScope=baseScope(r);
    if(!sameScope){s.mode="car";s.compare=false;views();}
    if(s.isolated&&!inIsolation(s.isolated,r))s.isolated=null;
    s.hidden.delete(owner(r).component_id);s.selected=r.component_id;
    if(!contextEdited){
      // Direct picks are already visible. Keep the full finish around them.
      // Internal parts reached via search can be behind an opaque panel.
      const level=surface||exterior.has(r)?100:28;
      $("contextLevel").value=level;text("contextRead",level+"%");
    }
    if(surface)view.hold();
    drawer("parts");catalogue();clearPoints();
    $("partData").open=false;
    if(fromList)$("back").focus({preventScroll:true});
    // Approach the thin trim from outside on a list pick. Keep the user's
    // orbit on scene picks, refocus and return from isolation.
    const outside=fromList&&!fromExample&&s.mode==="car"&&exterior.has(r)&&/-[lr]$/.test(owner(r).component_id);
    sync(surface?null:outside?"outside":fromList&&fromExample?"example":"selected",{row});
  }
  const stepButtons=stepFiles({$,current:selectedPart,save,message});
  function detail(r){
    const part=owner(r),shared=part!==r;
    text("partName",displayName(r.component));text("partId",r.component_id);
    show("sharedSurface",shared);
    text("sharedSurface",shared?"Shown with "+displayName(part.component)+" ("+part.component_id+"). This detail has no separate mesh. Isolation, dimensions, checks and STL use the parent surface.":"");
    text("isolate",shared?"Parent only":"Part only");
    text("checkPart",shared?"Check parent surface":"Check surface");
    browser.showReferences(r.component_id);
    text("partAssembly",displayName(r.assembly)+" · Browse assembly");
    const mode=s.isolated?.field;
    for(const [id,active] of [["inContext",!mode],["isolate",mode==="component_id"],["isolateAssembly",mode==="assembly_id"]])
      $(id).setAttribute("aria-pressed",String(active));
    const assembly=records.filter(a=>a.assembly_id===r.assembly_id).length;
    text("isolateAssembly","Assembly ("+assembly+")");
    $("isolateAssembly").setAttribute("aria-label","Isolate assembly");
    text("hidePart",(hidden(r)?"Show ":"Hide ")+(shared?"parent":"part"));
    text("hideAssembly",records.every(a=>a.assembly_id!==r.assembly_id||hidden(a))?"Show assembly":"Hide assembly");
    $("focusPart").disabled=hidden(r);
    $("focusControls").hidden=hidden(r);
    $("contextLevel").closest("label").hidden=s.compare||s.isolated?.field==="component_id";
    $("export").disabled=!ready(part);
    const open=part.display&&!part.solid;
    text("export",(shared?"Parent ":open?"":"Part ")+(open?"Surface STL":"STL"));
    text("exportNote",open?"Installed surface in vehicle mm. May include open sheets. No wall thickness or printability is implied.":
      part.solid?"Installed solid in vehicle mm. Added walls or closed edges may differ from the visible surface.":
      "Installed position in vehicle mm. Poses and cuts are omitted. Verify fit and printability.");
    const {min,max,i}=part.display||part;
    const finishes=part.display&&ready(part)?
      [...new Set(exterior.part(part,cached.get(part)).map(m=>material(m.userData.finish||part).name))].join(", "):
      part.display?.materials.map(k=>src.materials[k].name).join(", ")||material(part).name;
    const rows=[["Assembly",r.assembly],["ID",r.assembly_id],["Type",r.class+" · "+r.role]];
    if(shared)rows.push(["Surface owner",part.component_id]);
    rows.push(["Finish",finishes],["Triangles",(i/3).toLocaleString("en-US")]);
    if(part.solid_triangles)rows.push(["Solid triangles",part.solid_triangles.toLocaleString("en-US")]);
    if(part.motion_track)rows.push(["Track",part.motion_track]);
    if(part.step_sets)rows.push(["Installed STEP set",part.step_sets.join(", ")]);
    else if(part.native_step){
      const {file,product,scope}=part.native_step;
      rows.push(["STEP set",file],["Product",product],["Scope",scope]);
    }else if(!part.individual_step)rows.push(["STEP",src.step?"Mesh only":"CAD set omitted"]);
    const step=part.individual_step;
    stepButtons(part);
    if(step)rows.push(["Part STEP",step.file],["Geometry",step.representation==="native"?"Native B-rep":"Faceted solid"]);
    if(part.assembly_step)rows.push(["Assembly STEP",part.assembly_step.file]);
    $("facts").replaceChildren(...rows.map(([k,v])=>{const d=node("div");d.append(node("dt",k),node("dd",v));return d;}));
    const lo=[min[0],-max[2],min[1]],hi=[max[0],-min[2],max[1]];
    table("bounds",[["Axis","Min","Max","Span"],...lo.map((v,i)=>["XYZ"[i],fmt(v*1000),fmt(hi[i]*1000),fmt((hi[i]-v)*1000)])]);
    text("evidence",(part.display?"Installed project surfaces are estimates. ":"")+(r.evidence||"Illustrative reconstruction. No independent verification."));
  }
  function isolate(field){
    const r=current();if(!r)return;
    s.hidden.clear();s.compare=false;clearPoints();clearClip();
    s.isolated={field,id:r[field]};
    detail(r);sync("keep");
  }
  click("inContext",()=>{
    s.hidden.clear();s.isolated=null;clearPoints();detail(current());sync("selected");
  });
  click("partAssembly",()=>{
    const group=current().assembly_id;
    s.selected="";browser.choose(group,true);catalogue();flags();retint();sync();
    browser.focusSearch();
  });
  click("isolate",()=>isolate("component_id"));click("isolateAssembly",()=>isolate("assembly_id"));
  click("hidePart",()=>{
    const r=current();if(!r)return;
    const leaving=!!s.isolated&&s.isolated.field==="component_id";
    if(leaving)s.isolated=null;
    const id=owner(r).component_id;
    if(s.hidden.has(id))s.hidden.delete(id);else s.hidden.add(id);
    detail(r);clearPoints();sync(leaving?defaultView():null);
  });
  click("hideAssembly",()=>{
    const r=current();if(!r)return;
    const family=records.filter(a=>a.assembly_id===r.assembly_id&&!a.shared_owner);
    const restore=family.every(a=>s.hidden.has(a.component_id));
    for(const a of family){
      if(restore)s.hidden.delete(a.component_id);
      else s.hidden.add(a.component_id);
    }
    const leave=!!s.isolated||s.compare;
    if(leave){s.isolated=null;s.compare=false;s.mode="car";views();}
    detail(r);clearPoints();sync(leave?defaultView():null);
  });
  click("back",()=>{
    const id=s.selected;
    // Check the Wiring close-up before the preview can replace its mesh.
    // Fit the next vehicle scene without changing direction or projection.
    const refit=installed()&&displayed?.selected===id&&browser.wiring.isOrigin(id)&&
      view.framedOn(shown.find(m=>m.userData.record===selectedPart()));
    s.selected="";catalogue();flags();retint();sync(refit?"keep":null,{back:true});
    if(!browser.drawings.active())$("scroll").scrollTop=scrollList;
    if(browser.wiring.resume()||browser.drawings.resume()){fromExample=false;return;}
    const origin=typeof fromExample==="string"?fromExample:"";
    const row=fromExample?$("fuseMatches").querySelector('[data-example="'+id+'"][data-origin="'+origin+'"]'):
      [...all("#results [data-id]")].find(b=>b.dataset.id===id);
    const fold=row?.closest("details");
    if(fold){fold.open=true;$("scroll").scrollTop=scrollList;}
    fromExample=false;
    if(row)row.focus({preventScroll:true});else browser.focusSearch();
  });
  // A manual range can survive the notice and even a drawer close.
  // Selecting the same text again gives ownership to the user.
  let fallbackSelection;
  function ownedRange(){
    if(!fallbackSelection)return;
    const {range,el,source,value}=fallbackSelection,selection=getSelection();
    if(selection?.rangeCount===1&&selection.getRangeAt(0)===range&&
      el.isConnected&&el.firstChild===source&&el.textContent===value&&
      selection.anchorNode===el&&selection.anchorOffset===0&&
      selection.focusNode===el&&selection.focusOffset===1)return range;
    fallbackSelection=undefined;
  }
  document.addEventListener("selectionchange",ownedRange);
  document.addEventListener("selectstart",event=>{
    if(fallbackSelection?.el.contains(event.target))fallbackSelection=undefined;
  });
  async function copyText(el,confirmation){
    // A late clipboard result must not replace a newer notice or selection.
    const request=new AbortController(),{signal}=request;
    const value=el.textContent,source=el.firstChild,focus=document.activeElement;
    const selection=getSelection(),range=()=>selection?.rangeCount?selection.getRangeAt(0):null;
    const before=range(),owned=ownedRange();
    let manual=false;
    message("",request);
    function current(){
      if(signal.aborted)return false;
      if(!document.hidden&&document.activeElement===focus&&el.firstChild===source&&
        el.textContent===value&&el.getClientRects().length&&
        (manual?el.contains(selection.anchorNode)&&el.contains(selection.focusNode)&&selection.toString()===value:
          range()===before&&(!owned||ownedRange()===owned)))return true;
      message();return false;
    }
    // Hiding a drawer can leave the browser's selection intact.
    const observer=new MutationObserver(current);
    if(source)observer.observe(source,{characterData:true});
    for(let p=el;p;p=p.parentElement)
      observer.observe(p,{childList:true,attributeFilter:["hidden","open","class","style"]});
    signal.addEventListener("abort",()=>observer.disconnect());
    for(const event of ["selectionchange","focusin","focusout","visibilitychange"])
      document.addEventListener(event,current,{signal});
    document.addEventListener("copy",()=>message(),{signal});
    window.addEventListener("pagehide",()=>message(),{signal});
    try{await navigator.clipboard.writeText(value);}
    catch{
      if(!current())return;
      if(!selection)return message();
      const contents=document.createRange();
      contents.selectNodeContents(el);selection.removeAllRanges();selection.addRange(contents);
      manual=true;
      if(current()){
        fallbackSelection={range:contents,el,source,value};
        message("Text selected. Use Copy.",request);
      }
      return;
    }
    if(!current())return;
    message(confirmation);
    if(owned){
      fallbackSelection=undefined;
      selection.removeRange(owned);
    }
  }
  click("copyId",()=>copyText($("partId"),"Component ID copied"));
  click("export",async()=>{
    const r=selectedPart();
    if(!ready(r))return;
    try{
      const file=r.solid?checkedSTL(restoreSolid(await unpack(r.solid)),r):await surfaceFile(r);
      save(file,r.component_id+(r.display&&!r.solid?"-surface":"")+".stl");
    }
    catch(e){message(e.message);}
  });
  for(const k of ["restore","restoreDetail","visibilityFlag"])click(k,restore);
  click("focusPart",()=>frame("selected"));
  click("contextFit",()=>frame("keep"));
  click("partPlus",()=>view.zoom(.72));click("partMinus",()=>view.zoom(1/.72));
  for(const [id,read] of [["contextLevel","contextRead"],["packAlpha","packReading"]]){
    $(id).oninput=()=>{if(id==="contextLevel")contextEdited=true;text(read,$(id).value+"%");showContext();};
  }
  for(const [id,yaw,pitch] of [["turnLeft",-1,0],["turnRight",1,0],["tiltUp",0,-1],["tiltDown",0,1]]){
    click(id,()=>view.orbit(yaw*Math.PI/8,pitch*Math.PI/12));
  }


  // A touch just outside a range can be redirected to it and change its
  // value before a vertical pan cancels the pointer. Keep scrolling native.
  function spreadPointer(label,input){
    label.htmlFor=input.id;
    let start;
    label.onpointerdown=e=>{
      if(e.target===input||!e.isPrimary||e.button!==0||input.disabled)return;
      const box=input.getBoundingClientRect(),{clientX:x,clientY:y,pointerId:id}=e;
      if(x<box.left||x>=box.right||y<box.top||y>=box.bottom)return;
      e.preventDefault();
      label.setPointerCapture(id);
      start={id,x,y,box,value:input.value};
    };
    label.onpointermove=label.onpointerup=e=>{
      if(start?.id!==e.pointerId)return;
      const {x,y,box,value}=start,end=e.type==="pointerup";
      // The thumb centre travels between the two inset ends of the track.
      const radius=8,dx=Math.abs(e.clientX-x),dy=Math.abs(e.clientY-y);
      if(!start.dragging){
        if(dy>radius&&dy>=dx){start=null;return;}
        if(!end&&dx<=radius)return;
        input.focus({preventScroll:true});
        start.dragging=true;
      }
      const previous=input.value;
      input.value=input.max*(e.clientX-box.left-radius)/(box.width-2*radius);
      if(input.value!==previous)input.dispatchEvent(new Event("input",{bubbles:true}));
      if(end&&input.value!==value)input.dispatchEvent(new Event("change",{bubbles:true}));
    };
    label.onlostpointercapture=label.onpointercancel=e=>{
      if(start?.id===e.pointerId)start=null;
    };
  }

  function addSlider(host,key,title,max,unit,fn){
    const label=node("label",undefined,"slider"),row=node("span",title),out=node("output","0"+unit);
    const input=node("input");input.type="range";input.id=key;input.min=0;input.max=max;input.step=1;input.value=0;
    input.setAttribute("aria-label",title);
    out.htmlFor.add(key);
    function update(){out.textContent=input.value+unit;input.setAttribute("aria-valuetext",out.textContent);}
    const playbackStep=host==="tracks"&&src.playback?.[key] ? .1 : 1;
    input.step=playbackStep;
    input.oninput=()=>{
      // A paused latch may be at a hundredth-degree position. Outside
      // that short range return to the full-travel table immediately.
      input.step=src.release?.[key]&&+input.value<=3.5 ? .01 : playbackStep;
      update();fn(+input.value);
    };
    row.append(out);label.append(row,input);$(host).append(label);
    if(host==="spreads")spreadPointer(label,input);
    return v=>{input.step=src.release?.[key]&&v>0&&v<=3.5 ? .01 : playbackStep;input.value=v;update();};
  }
  const sliders={};
  function resetSpreads(){
    packMotion.stop();
    s.explode=s.stack=0;sliders.explode(0);sliders.stack(0);
  }
  function follow(key,value){
    if(s.channels[key]===value)return;
    s.channels[key]=value;
    sliders[key](value);
  }
  function closeAll(){
    actuator?.stop();
    for(const k of keys){s.channels[k]=parked[k];sliders[k](parked[k]);}
    actuator?.display();
  }
  function resetPoses(){roof?.reset();resetSpreads();closeAll();}
  function poseChanged(refit=false){
    clearPoints();flags();actuator?.display();keySim?.pose();opening?.read();sync(refit&&!opening?.active()?"keep":null);
  }
  for(const key of new Set([...trackOrder,...Object.keys(channels)])){
    const c=channels[key];if(!c)continue;
    sliders[key]=addSlider("tracks",key,c.title,c.max,c.unit==="deg"?"°":c.unit,value=>{
      actuator?.stop();
      if(opening?.active()){
        if(opening.release()&&closures.includes(key))opening.detail("all",false);
        if(closures.includes(key)&&opening.key!==key)opening.select(opening.mode,key);
        else if(opening.projection()&&(key.includes("window")||key.startsWith("mirror-")))opening.select("all",opening.key);
      }
      if(value)for(const pair of src.exclusive){
        if(!pair.includes(key))continue;
        for(const other of pair)if(other!==key&&s.channels[other]){
          s.channels[other]=0;sliders[other](0);
        }
      }
      for(const {seat,fold,max} of src.fold_limits){
        if(key===seat&&value>max)follow(fold,0);
        if(key===fold&&value&&s.channels[seat]>max)follow(seat,max);
      }
      for(const {first,move} of src.requires_open){
        if(key===move&&value)follow(first,channels[first].max);
        if(key===first&&value<channels[first].max)follow(move,0);
      }
      for(const {visor,lid,front} of src.visor_limits||[]){
        if(key===lid&&value)follow(visor,front);
        if(key===visor&&value!==front)follow(lid,0);
      }
      s.channels[key]=value;poseChanged();
    });
    sliders[key](parked[key]);
    $("basisMotion").append(node("dt",c.title),node("dd",c.basis));
  }
  text("motionNote",src.notice+" Windows follow their doors. Folding a backrest clears the front seat and stows the ski passage if needed. The lid opens before the holder lifts. Trial travel is "+src.seat_stroke_mm+" mm for each seat, "+(src.thigh_stroke_mm?src.thigh_stroke_mm+" mm for the thigh support, ":"")+src.armrest_stroke_mm+" mm for the arm pad and "+src.insert_travel_mm+" mm for the holder.");
  if(parked["front-seat-l"])$("motionNote").append(" Reset parks both front seats at 55% of their travel. The sliders run from fully forward (0%) to fully back (100%).");
  for(const [key,label] of [["explode","Assembly spacing"],["stack","Within assemblies"]]){
    sliders[key]=addSlider("spreads",key,label,100,"%",value=>{
      actuator?.stop();s[key]=value;
      if(expanded()){clearClip();s.compare=false;}
      poseChanged(true);
    });
  }
  click("positionFlag",()=>{keySim.reset();resetPoses();poseChanged(true);});
  click("closed",()=>{keySim.reset();closeAll();poseChanged(true);});
  click("assemble",()=>{resetSpreads();poseChanged(true);});
  click("spreadFit",()=>frame("keep"));click("motionFit",()=>frame("keep"));

  let approximate=false;
  function clearPoints(){
    approximate=false;s.points=[];view.mark([]);text("result","Choose the first point.");$("points").replaceChildren();
  }
  function picked(hit){
    if(s.tool==="survey"){survey.pick(hit);return;}
    if(!hit){if(s.tool==="measure")message("Pick a visible surface.");return;}
    if(s.tool!=="measure"){
      const id=hit.object.name;
      if(inlet?.pick(id))return;
      if(s.tool==="cargo"&&(id==="cargo-grocery-divider"||id==="cargo-divider-inset")){
        if(!$("cargoFlip").disabled)$("cargoFlip").click();return;
      }
      if((s.tool==="motion"||s.tool==="key")&&inlet&&id==="panels-charge-flap-l"){
        inlet.open(true);return;
      }
      if((s.tool==="key"||s.tool==="phone")&&/^centre-console-hazard-(key|triangle)$/.test(id)){keySim.hazards();return;}
      if(s.tool==="phone"&&trayCamera==="usb"&&usbKeys.includes(hit.object.userData.record?.motion_track)){
        setLids([hit.object.userData.record.motion_track]);return;
      }
      if(roof?.pick(hit.object.userData.record)||leaf?.pick(hit.object.userData.record))return;
      if(hit.object.userData.record)select(hit.object.userData.record,false,null,true);
      else if(s.compare&&s.tool!=="compare")toggle("compare");
      return;
    }
    if(expanded())return;
    if(s.points.length===2)clearPoints();
    s.points.push(hit.point.clone());
    const {record,seat,finish}=hit.object.userData;
    const display=!!(seat||finish?.skin);
    approximate||=display;
    const li=node("div",(s.points.length===1?"A · ":"B · ")+(record?.component||hit.object.name)+
      (display?" · Display surface":""));
    li.append(node("code",mm(hit.point).map(display?Math.round:fmt).join(" / ")+" mm"));
    $("points").append(li);view.mark(s.points,approximate);
    text("result",s.points.length<2?"Choose the second point.":(approximate?"Display estimate ≈ ":"")+
      (s.points[0].distanceTo(s.points[1])*1000).toFixed(approximate?0:1)+" mm");
  }
  click("clear",clearPoints);click("endMeasure",()=>drawer(""));
  function clearClip(){s.section=false;view.setCut(null);flags();}
  function clip(reset){
    const index={x:0,y:2,z:1}[s.axis],sign=index===2?-1:1;
    const box=new T.Box3();
    for(const mesh of shown)box.union(mesh.geometry.boundingBox.clone().applyMatrix4(mesh.matrix));
    if(box.isEmpty())return;
    const a=box.min.getComponent(index)*sign*1000,b=box.max.getComponent(index)*sign*1000;
    const low=Math.floor(Math.min(a,b)),high=Math.ceil(Math.max(a,b));
    if(reset)s.at=Math.round((low+high)/2);
    s.at=T.MathUtils.clamp(s.at,low,high);
    for(const id of ["slider","at"]){
      const el=$(id);el.min=low;el.max=high;el.step=1;el.value=s.at;
    }
    press("axis",s.axis);
    const axis=s.axis.toUpperCase();
    text("planeTitle",axis+" position · mm");
    text("clipDescription","Showing "+axis+(s.flip?" ≤ ":" ≥ ")+s.at+" mm. Positive "+
      ({x:"X points rearward.",y:"Y points to vehicle right.",z:"Z points up."})[s.axis]);
    view.setCut(s.axis,s.at,s.flip);flags();
  }
  for(const b of all("[data-axis]"))b.onclick=()=>{s.axis=b.dataset.axis;clearPoints();clip(true);};
  click("flip",()=>{s.flip=!s.flip;clearPoints();clip(false);});
  $("slider").oninput=() => {s.at=+$("slider").value;clip(false);};
  $("at").onchange=()=>{
    if(Number.isFinite($("at").valueAsNumber))s.at=Math.round($("at").valueAsNumber);
    clip(false);
  };
  $("at").onkeydown=e=>{if(e.key==="Enter")$("at").blur();};
  for(const id of ["sectionFlag","endSection"])click(id,()=>{
    clearPoints();clearClip();if(s.tool==="section")drawer("");sync();
  });
  for(const id of ["endCompare","compareFlag"])click(id,()=>mode("car"));
  click("framePart",()=>frame("overlay"));
  click("frameContext",()=>frame(overlay.selected?"locate":"angle"));
  click("locate",()=>{
    if(!overlay.selected)return;
    if(overlay.selected.positive)$("sampleFade").value=78;
    if(overlay.selected.study)$("checkFade").value=75;
    $("contextLayer").value="car";clearClip();clearPoints();sync("locate");
  });
  function wheelInfo(){
    const w=wheel();
    $("wheel").value=s.wheel;
    const [name,desc]=w.label.split(" · ");
    text("mobileLabel",w.label+"  ›");text("wheelLabel",name);text("wheelHint",desc?desc[0].toUpperCase()+desc.slice(1):"Wheel setup");
    const values=(title,fn)=>[title,fn(w.front),fn(w.rear)];
    table("specs",[["Specification","Front","Rear"],
      values("Rim · in",a=>a.rim_diameter_in+" × "+a.bead_width_in),
      values("Offset",a=>"ET"+a.offset_mm),
      values("Tire",a=>a.section_mm+"/"+a.aspect_pct+" R"+a.rim_diameter_in),
      ...(Number.isFinite(w.front.casing_width_estimate_mm)&&Number.isFinite(w.rear.casing_width_estimate_mm)
        ?[values("Est. width · mm",a=>a.casing_width_estimate_mm.toFixed(1))]:[]),
      values("Track · mm",a=>a.track_mm.toLocaleString("en-US")),
      values("Disc · mm",a=>a.disc_od_mm+" × "+a.disc_thickness_mm)]);
    table("deltaTable",[["Direction","Front","Rear"],
      values("Outer bead out",a=>signed(a.outer_bead_out_delta_mm)),
      values("Inner bead in",a=>signed(a.inner_bead_in_delta_mm)),
      values("Center out",a=>signed(a.wheel_center_out_delta_mm)),
      values("Free radius",a=>signed(a.nominal_radius_delta_mm))]);
    text("basis",w.basis);
    const check=w.model_check?.limits&&w.model_check?.scope?w.model_check:null;
    show("proxy",!!check);
    if(check){
      text("proxyScope",[check.scope,check.posture].filter(Boolean).join(" "));
      text("proxyLimit",check.limits);
      const turn=check.motion_deg+"°",axles=[check.front,check.rear];
      const valid=a=>a?.state==="separated_in_model"&&a.rotating_surface_gap_bounds_mm?.length===2&&
        a.rotating_surface_gap_bounds_mm.every(Number.isFinite)&&a.rotating_surface_gap_bounds_mm[0]>0&&
        a.rotating_surface_gap_bounds_mm[0]<=a.rotating_surface_gap_bounds_mm[1];
      // Enclose the minimum over both sides. The lower and upper endpoints
      // can be determined by different wheels, so minimize each independently.
      function bounds(...checks){
        if(!checks.every(valid))return checks.some(a=>a?.state==="intersects_at_rest")?"Overlap":"Unresolved";
        const [lo,hi]=[0,1].map(i=>Math.min(...checks.map(a=>a.rotating_surface_gap_bounds_mm[i])));
        return (Math.floor(lo*10)/10).toFixed(1)+"–"+(Math.ceil(hi*10)/10).toFixed(1);
      }
      const rows=[["Model gap · mm","Front","Rear"],
        ["Rim at rest",...axles.map(a=>a?.state==="intersects_at_rest"?"Overlap":
          Number.isFinite(a?.static_surface_gap_mm)?fmt(a.static_surface_gap_mm):"Unresolved")],
        ["Rim "+turn,...axles.map(a=>bounds(a))]];
      if(axles.some(a=>a?.valve))rows.push(["Valve "+turn,...axles.map(a=>bounds(a?.valve))]);
      if(axles.some(a=>a?.wheelhouse)){
        const pair=(a,k)=>["left","right"].map(side=>a?.wheelhouse?.[side]?.[k]);
        for(const [key,label] of [["liner_assembly","Liner"],["arch_trim","Flare"]]){
          rows.push([label+" "+turn,...axles.map(a=>bounds(...pair(a,key)))]);
        }
        if(axles.some(a=>a?.maximum_case)){
          const limits=axles.map(a=>a?.maximum_case);
          rows.push(["Max W × Ø",...limits.map(c=>c?c.width_mm+" × "+c.diameter_mm:"—")]);
          rows.push(["Past body",...limits.map(c=>c?(c.inboard_of_body_extreme_mm<0?
              "+"+(-c.inboard_of_body_extreme_mm).toFixed(1):(-c.inboard_of_body_extreme_mm).toFixed(1)):"—")]);
          for(const [key,label] of [["liner_assembly","Liner"],["arch_trim","Flare"]]){
            rows.push([label+" at max",...axles.map(a=>a?.maximum_case?
              bounds(...pair(a,"maximum_case").map(q=>q?.[key])):"—")]);
          }
          text("proxyLimit","Max uses Continental’s standard in-service width and diameter on a scaled casing. "
            +"The two max gaps use the same 360° sweep. Positive numbers in Past body extend beyond half the published body width. "
            +"Local fender coverage and dynamic clearance are unknown. "+check.limits);
        }
        rows.push(["Closest in arch",...axles.map(a=>{
          const all=[...pair(a,"liner_assembly"),...pair(a,"arch_trim")];
          if(!all.every(valid))return "Unresolved";
          const hi=Math.min(...all.map(t=>t.rotating_surface_gap_bounds_mm[1]));
          return [...new Set(all.filter(t=>t.rotating_surface_gap_bounds_mm[0]<=hi)
            .map(t=>t.upper_witness?.stationary_part?.replace(/^(Front|Rear) /,"").replace(/ [LR]$/,"")||"Unknown"))].join(" / ");
        })]);
      }
      table("proxyResults",rows);
    }
  }
  function changeWheels(){
    const leavingStudy=s.compare&&!!overlay.selected?.study;
    if(leavingStudy)returnToVehicle();
    const prior=lookup;
    s.wheel=$("wheel").value;
    setupCatalogue();
    // Variant rims can have different legitimate IDs. Resolve a counterpart
    // only when the assembly and role identify exactly one equivalent part.
    function remap(id){
      if(!id||lookup.has(id))return id;
      const r=prior.get(id);
      const same=layers[s.wheel].filter(t=>t.assembly_id===r?.assembly_id&&t.role===r?.role);
      return same.length===1?same[0].component_id:"";
    }
    s.selected=remap(s.selected);
    s.hidden=new Set([...s.hidden].map(remap).filter(Boolean));
    let focus=leavingStudy?"angle":null;
    if(s.isolated?.field==="component_id"){
      const id=remap(s.isolated.id),next=lookup.get(id);
      // Part only can keep its ID while the new mesh moves out of frame.
      // Compare with the displayed mesh in case a previous swap is still loading.
      if(next?.layer===s.wheel&&next.blob!==shown[0]?.userData.record?.blob)focus="keep";
      s.isolated=id?{field:"component_id",id}:null;
    }else if(s.isolated?.field==="unit"){
      s.isolated=browser.unitScope(s.isolated.id)||null;
    }else if(s.isolated&&!records.some(r=>r.assembly_id===s.isolated.id))s.isolated=null;
    clearPoints();wheelInfo();catalogue();sync(focus);
  }
  for(const w of wheels)$("wheel").add(new Option(w.label,w.id));
  $("wheel").onchange=changeWheels;
  for(const b of all("[data-axle]"))b.onclick=()=>{
    s.axle=b.dataset.axle;resetVisibility();clearPoints();sync("keep");
  };
  $("brakes").onchange=()=>{resetVisibility();clearPoints();sync("keep");};
  click("wheelMode",()=>mode("wheel"));click("wheelCar",()=>mode("car"));
  $("cabinGroup").add(new Option("Entire cabin",""));
  $("cabinGroup").add(new Option("Rear seats and backrests","rear-seats"));
  if(channels.divider){
    $("cabinGroup").add(new Option("Cargo and rear seats","cargo-seats"));
    $("cabinGroup").add(new Option("Grocery divider","cargo-detail"));
  }
  roof=roofStudy({s,src,view,shown:()=>shown,player:()=>actuator,
    async open(){
      if(s.collapsed)collapse(false);
      actuator.stop();resetVisibility();clearPoints();clearClip();resetSpreads();
      s.compare=false;s.mode="cabin";$("cabinGroup").value="roof-detail";
      resetList();
      views();drawer("cabin");await sync();
    },
    update(settings={}){
      for(const [k,v] of Object.entries(settings))follow(k,v);
      clearPoints();retint();pose();flags();
    }
  });
  if(roof.available)$("cabinGroup").add(new Option("Visors, mirror and lamps","roof-detail"));
  leaf=doorStudy({s,channels,view,player:()=>actuator,shown:()=>shown,
    async choose(){
      if(s.collapsed)collapse(false);
      returnToVehicle();s.mode="cabin";$("cabinGroup").value="door-inside";
      resetList();
      for(const k of closures)follow(k,0);
      views();drawer("cabin");await sync();
    },
    adjust(key,n){clearPoints();follow(key,n);pose();flags();},
    open(key){returnToVehicle();drawer("motion");lens("all",key);actuator.move(key);}
  });
  if(leaf.available)$("cabinGroup").add(new Option("Doors and windows","door-inside"));
  show("cabinAir",hasAir);
  if(hasAir)$("cabinGroup").add(new Option("Air ducts and outlets","air-routes"));
  function showAir(){
    $("cabinGroup").value="air-routes";
    resetList();
    mode("cabin");
  }
  click("cabinAir",showAir);
  show("driverViews",hasDriver);
  if(hasDriver)$("cabinGroup").add(new Option("Steering and footwells","driver-detail"));
  function showDriver(lens){
    driverLens=lens;
    $("cabinGroup").value="driver-detail";resetList();
    mode("cabin");
  }
  for(const b of all("[data-driver]"))b.onclick=()=>showDriver(b.dataset.driver);
  for(const b of all("[data-matside]"))b.onclick=()=>{matSide=b.dataset.matside;showDriver("clips");};
  for(const b of all("[data-pin]"))b.onclick=()=>{matPin=b.dataset.pin;showDriver("clips");};
  function liftMat(mm){
    if(!matDetail())return;
    $("matLift").value=mm;clearPoints();driverUI();pose();
  }
  $("matLift").oninput=()=>liftMat($("matLift").value);
  click("matDown",()=>liftMat(0));click("matUp",()=>liftMat(34));
  click("cabinIndex",()=>{
    actuator.stop();$("cabinGroup").value="";resetVisibility();clearPoints();
    $("scroll").scrollTop=0;sync("seat");
  });
  function updateAir(){
    resetVisibility();clearPoints();airUI();sync();
  }
  for(const b of all("[data-air]"))b.onclick=()=>{air.path=b.dataset.air;updateAir();};
  for(const b of all("[data-airview]"))b.onclick=()=>frame(b.dataset.airview);
  click("airBox",()=>{air.case=!air.case;updateAir();});
  click("airTrim",()=>{air.trim=!air.trim;updateAir();});
  $("airFade").oninput=()=>{
    const changed=(+$("airFade").value>0)!==($("airOpacity").value!=="0%");
    airUI();
    if(changed)sync();else showContext();
  };
  for(const k of new Set(layers.cabin.map(r=>r.class)))$("cabinGroup").add(new Option(k,k));
  $("cabinGroup").onchange=()=>{
    resetVisibility();clearPoints();airUI();
    actuator.stop();
    if(driverActive())return showDriver(driverLens);
    if(roof.active())return roof.show();
    if(leaf.active())return leaf.show("whole");
    if(ducts()){resetList();$("scroll").scrollTop=0;}
    sync(ducts()?"ducts":"keep");
  };
  click("cabinParts",()=>{resetList(driverActive()||ducts()||roof?.active()||leaf?.active()?"":$("cabinGroup").value,"all","",true);toggle("parts");});
  click("cabinTop",()=>frame("top"));
  click("cabinPhone",()=>phone());
  function paintView(which){
    clearPoints();clearClip();resetVisibility();resetSpreads();
    s.mode=which==="body"?"car":"cabin";s.compare=false;
    $("cabinGroup").value=which==="body"?"":which==="front"?"Front seats":"rear-seats";
    if(which==="rear")for(const id of ["passage","backrest-l","backrest-r"])follow(id,0);
    drawer("paint");press("preview",which);views();sync(which==="body"?"angle":"seats");
  }
  click("paintTool",()=>toggle("paint"));click("cabinPaint",()=>paintView("front"));
  for(const b of all("[data-preview]"))b.onclick=()=>paintView(b.dataset.preview);
  $("full").onchange=()=>{s.deep=$("full").checked;sync();};
  click("quickView",()=>{$("full").checked=s.deep=true;sync();});
  const packMotion=packPlayer({s,apply(){
    sliders.stack(s.stack);flags();view.rapid();pose();
  }});
  let packRequest=0;
  function packUI(){
    press("pack",s.pack);press("cut",s.cut);
    show("packTravel",s.pack==="spread");packMotion.refresh();
    show("packTone",s.pack==="car");show("packCuts",hasBays);
    const visible=records.filter(r=>packVisible(r,s.cut));
    text("batteryCount",visible.length+" parts");
    text("packNote",s.pack==="spread"?
      "The spacing shows how these layers fit together. The motion is for viewing only. It does not describe a service procedure.":packNotes[s.cut]);
    const control=s.cut==="control";
    show("packEquipment",hasControl);
    show("bayChooser",control||s.cut==="open"||s.cut==="lower");
    show("bayWarning",!control);
    text("bayLabel",control?"Disconnect group":"Module position");
    const select=$("packBay");
    const slots=visible.filter(r=>isModule(r)&&r.role==="module")
                       .sort((a,b)=>bay(a).localeCompare(bay(b)));
    if(control){
      select.replaceChildren(new Option("All equipment",""));
      for(const [key,label] of controlGroups)select.add(new Option(label,key));
    }else{
      select.replaceChildren(new Option("All "+slots.length+" positions",""));
      for(const r of slots)select.add(new Option(bay(r)+" · "+r.component.split(" envelope")[0],bay(r)));
    }
    select.value=s.bay;
    $("findBay").disabled=!s.bay;
  }
  async function updatePack(mode,cut){
    const token=++packRequest;
    s.pack=mode;s.cut=cut;s.bay="";
    resetVisibility();clearClip();clearPoints();resetSpreads();
    if(mode==="spread")s.stack=100;
    sliders.stack(s.stack);packUI();await sync(packAngle());
    if(token===packRequest&&mode==="spread"&&s.mode==="battery"&&s.pack===mode&&s.tool==="battery")
      packMotion.start();
  }
  for(const b of all("[data-pack]"))b.onclick=()=>updatePack(b.dataset.pack,s.cut);
  for(const b of all("[data-cut]"))b.onclick=()=>updatePack(s.pack,b.dataset.cut);
  $("packBay").onchange=e=>{
    s.bay=e.target.value;$("findBay").disabled=!s.bay;
    showContext();frame(s.bay?"bay":packAngle());
  };
  click("findBay",()=>{
    if(!s.bay)return;
    const matches=records.filter(r=>bay(r)===s.bay);
    const part=matches.find(r=>["module","equipment"].includes(r.role))||matches[0];
    if(part)select(part);
  });
  click("packTop",()=>frame("top"));click("packBottom",()=>frame("below"));
  click("packAngled",()=>frame(packAngle()));click("packSide",()=>frame("left"));
  click("viewTraction",()=>mode("battery"));
  click("packAux",()=>{mode("car");resetList("12 V battery");toggle("parts");});
  click("packParts",()=>{
    resetList("battery");toggle("parts");
  });
  for(const b of all("[data-mode]"))b.onclick=()=>mode(b.dataset.mode);
  for(const b of all("#tools [data-tool]"))b.onclick=()=>toggle(b.dataset.tool);
  for(const b of all("[data-camera]"))b.onclick=()=>view.frame("keep",b.dataset.camera);
  for(const id of ["setup","mobileWheels","chooseWheels"])click(id,()=>toggle("wheel"));
  click("zoomIn",()=>view.zoom(.8));click("zoomOut",()=>view.zoom(1.25));
  click("orbitIn",()=>view.zoom(.75));click("orbitOut",()=>view.zoom(1/.75));
  click("fit",()=>frame("keep"));click("frameAll",()=>frame("keep"));
  click("home",home);click("reset",home);
  click("closeTool",()=>drawer(""));click("collapse",()=>collapse(true));click("reveal",()=>collapse(false));
  const about=$("about");
  click("notes",()=>about.showModal());click("disclaimer",()=>about.showModal());click("close",()=>about.close());
  if(src.road){
    const r=src.road,lowest=r.nonwheel_minima[0],ends=[r.front,r.rear];
    show("groundNotes",true);
    text("groundBasis","Generated setup "+r.setup+" only. "+r.assumptions);
    table("groundReport",[["Model","Front","Rear"],
      ["Hub height",...ends.map(()=>fmt(r.hub_z_mm_assumed)+" mm")],
      ["Shield",...["front","rear"].map(k=>fmt(r.shield_samples_mm[k])+" mm")],
      ["EU drawing",...ends.map(a=>fmt(a.drawing_deg)+"°")],
      ["Rigid contact",...ends.map(a=>a.tangent_contact_deg==null?"Unknown":a.tangent_contact_deg.toFixed(2)+"°")],
      ["First part",...ends.map(a=>a.contact?.part||"Unknown")]]);
    text("groundLimit","Lowest part outside the wheel assemblies is "+lowest.lowest_part+
      " at "+fmt(lowest.z_mm)+" mm. "+r.basis);
  }
  table("dimensions",src.checks.filter(r=>/manual|drawing/i.test(r.basis)).map(r=>[r.dimension,fmt(r.target_mm)]),false);
  text("sourceNote","The project exterior and fitted parts are estimates. Measure and Section follow the current pose. Dimensions, surface checks and part STLs use the installed reset pose. Some details share a parent surface. Surface files can be open. Solid files can add walls. Check fit and printability independently. Local previews stay on this device.");
  // A display-only build can still show measured reset extents. Never
  // include a sheet traced from the superseded technical shell.
  if(!$("sheet").querySelector("svg")){
    const ns="http://www.w3.org/2000/svg",svg=document.createElementNS(ns,"svg");
    svg.setAttribute("viewBox","0 0 920 500");
    svg.setAttribute("fill","#20252b");
    const {bounds,body}=src.reach;
    const label=(x,y,size,value)=>{
      const el=document.createElementNS(ns,"text");
      el.setAttribute("x",x);el.setAttribute("y",y);el.setAttribute("font-size",size);
      el.textContent=value;svg.append(el);
    };
    label(50,68,32,"Installed model bounds · mm");
    label(50,106,18,"Reset pose with "+src.selected+" wheels. All dimensions are estimates.");
    const rows=[["Axis","Minimum","Maximum","Span"]];
    for(const [axis,i,a] of [["X · rearward",0,bounds],["Y · with mirrors",1,bounds],["Y · body only",1,body],["Z · up",2,bounds]])
      rows.push([axis,...[a.min_mm[i],a.max_mm[i],a.spans_mm[i]].map(fmt)]);
    rows.forEach((row,j)=>row.forEach((t,i)=>label([50,375,570,750][i],174+46*j,22,t)));
    label(50,418,18,"Body width excludes wheels and mirrors. X = 0 is the nominal front datum.");
    label(50,449,18,"Reconstructed geometry. Verify all dimensions and clearances on the vehicle.");
    $("sheet").append(svg);
  }
  let sheetZoom=1;
  function sheet(delta){
    sheetZoom=T.MathUtils.clamp(sheetZoom+delta,1,8);
    const page=$("paperScroll"),box=$("sheet").querySelector("svg").viewBox.baseVal;
    const style=getComputedStyle(page);
    const width=page.clientWidth-2*parseFloat(style.paddingLeft);
    const height=page.clientHeight-2*parseFloat(style.paddingTop);
    const fit=Math.min(width,height*box.width/box.height);
    if(fit>0){
      $("sheet").style.width=fit*sheetZoom+"px";
      $("sheet").style.marginTop=Math.max(0,(height-fit*sheetZoom*box.height/box.width)/2)+"px";
    }
    $("larger").disabled=sheetZoom>=8;$("smaller").disabled=sheetZoom<=1;
  }
  function paper(open){
    show("drawing",open);$("studio").inert=open;
    if(open){sheet(0);$("closePaper").focus();}
    else document.querySelector('[data-tool="drawing"]').focus();
  }
  window.addEventListener("resize",()=>{if(!$("drawing").hidden)sheet(0);});
  click("paper",()=>window.print());click("closePaper",()=>paper(false));
  click("smaller",()=>sheet(-.5));click("larger",()=>sheet(.5));
  window.addEventListener("keydown",e=>{
    if(e.metaKey||e.altKey||e.ctrlKey||about.open)return;
    if(!$("drawing").hidden){if(e.key==="Escape")paper(false);return;}
    if(e.key==="Escape"&&s.tool==="parts"){
      if(current()){$("back").click();e.preventDefault();return;}
      if(browser.escape()){e.preventDefault();return;}
    }
    if(e.target.matches("input,select,textarea")&&e.key!=="Escape")return;
    switch(e.key.toLowerCase()){
      case "escape":if(s.collapsed)collapse(false);else if(s.tool)drawer("");break;
      case "f":frame("keep");break;
      case "h":collapse(!s.collapsed);break;
      case "r":if(s.collapsed)collapse(false);home();break;
      case "+":case "=":view.zoom(.8);break;
      case "-":view.zoom(1.25);break;
    }
  });

  function returnToVehicle(){
    resetVisibility();clearPoints();clearClip();resetSpreads();s.mode="car";s.compare=false;
    views();
  }
  function seeCar(){
    returnToVehicle();drawer("key");sync("angle");
  }
  const usbKeys=["usb-inner","usb-outer"];
  const hasCharger=usbKeys.every(k=>channels[k]);
  show("trayHardware",hasCharger);
  let isolatedCharger=false,switchSet="plate",switchSide=false;
  const switchNotes=selectorNotes(view,save,()=>s.mode==="cabin"&&s.tool==="phone"&&trayCamera==="selector"&&switchSet!=="plate");
  const sleeveId="centre-console-selector-sleeve-front-l";
  const hasSelector=layers.cabin.some(r=>r.component_id===sleeveId);
  show("showSelector",hasSelector);
  const loomPart=id=>id.startsWith("centre-console-loom-");
  const hasLoom=hasCharger&&layers.cabin.filter(r=>loomPart(r.component_id)).length===12;
  show("showLoom",hasLoom);
  const loomMeshes=()=>shown.filter(m=>loomPart(m.name));
  function frameConsoleMotion(){
    // Include the raised lid and holder when leaving the cutaway. Sample
    // their travel for the camera without moving any of the displayed parts.
    const raised=poseMatrices(src,{...s.channels,armrest:channels.armrest.max,
      "armrest-slide":0,"cup-insert":channels["cup-insert"].max});
    const travel=shown.filter(m=>m.userData.record?.motion_track)
      .map(m=>({geometry:m.geometry,matrix:raised[m.userData.record.motion_track]}));
    view.frame("keep","ortho",shown.concat(travel));
  }
  function frameLoom(which){
    // Only crop the camera. All branches stay in their installed positions.
    const parts=loomMeshes();
    const front=which==="front",rear=which==="rear";
    const focus=front?parts.filter(m=>m.name.endsWith("-plug")):rear?parts.filter(m=>m.name.endsWith("-tail")):parts;
    const angle=front?[.24,.34,1]:rear?[.16,.74,1]:[-.08,.42,1];
    press("loom",which);
    view.frame(angle,"ortho",focus,which==="all"?.9:.8);
  }
  function revealLoom(){
    if(!stage.classList.contains("loomView")||s.collapsed)return;
    const scroll=$("scroll"),hardware=$("trayHardware"),active=document.activeElement;
    if(scroll.contains(active)&&!hardware.contains(active)){
      (active.closest(".slider")||active).scrollIntoView({block:"nearest"});return;
    }
    if(s.tool!=="phone")return;
    const box=scroll.getBoundingClientRect();
    if($("loomControls").getBoundingClientRect().bottom>box.bottom||hardware.getBoundingClientRect().top<box.top-1)
      hardware.scrollIntoView({block:"start"});
    if(hardware.contains(active))active.scrollIntoView({block:"nearest"});
  }
  new ResizeObserver(revealLoom).observe($("scroll"));
  for(const b of all("[data-loom]"))b.onclick=()=>frameLoom(b.dataset.loom);
  $("loomOnly").onchange=showContext;
  function selectorMeshes(){
    return shown.filter(m=>{
      const id=m.name;
      if(switchSet==="rings")return id.startsWith("centre-console-selector-sleeve-");
      if(switchSet==="mount")return /^centre-console-selector-(carrier|sleeve-)/.test(id);
      return /^centre-console-(selector-|shift-|gear-mark-|park-|hollow-gear-|audio-|knob|hazard-|windscreen-demister|rear-demister)/.test(id)&&id!=="centre-console-selector-surround";
    });
  }
  function updateSwitch(reframe){
    press("switch",switchSet);
    const meshes=selectorMeshes();
    show("switchDims",switchSet!=="plate");
    if(reframe)switchNotes.measure(meshes);
    text("selectorCount",meshes.length+" parts");
    text("switchLevel",$("switchContext").value+"%");
    $("switchSide").setAttribute("aria-pressed",String(switchSide));
    text("switchSide",switchSide?"Underside":"Side view");
    showContext();
    const underside=switchSet==="plate"?[-.19,-1,.37]:[-Math.sin(8*Math.PI/180),-Math.cos(8*Math.PI/180),.0001];
    if(reframe)view.frame(switchSide?[.26,-.26,1]:underside,"ortho",meshes,switchSet==="plate"?.91:.83);
  }
  $("switchContext").oninput=()=>updateSwitch(false);
  for(const button of all("[data-switch]"))button.onclick=()=>{
    switchSet=button.dataset.switch;
    updateSwitch(true);
  };
  click("switchSide",()=>{switchSide=!switchSide;updateSwitch(true);});
  click("switchPart",()=>select(records.find(r=>r.component_id===sleeveId)));
  function updateLids(job){
    if(!hasCharger)return;
    const opening=k=>(job?.goals[k]??s.channels[k])>0;
    for(const [index,id,name] of [[0,"mediaLid","media"],[1,"powerLid","power"]]){
      const open=opening(usbKeys[index]);
      $(id).setAttribute("aria-pressed",String(open));
      text(id,(open?"Close ":"Open ")+name);
    }
    text("bothLids",usbKeys.every(opening)?"Close both":"Open both");
    text("lidReadout",usbKeys.map(k=>s.channels[k]+"°").join(" / "));
  }
  function setLids(keys){
    if(!hasCharger||s.tool!=="phone"||trayCamera!=="usb")return;
    const goals={...actuator.state()?.goals};
    const open=!keys.every(k=>(goals[k]??s.channels[k])>0);
    Object.assign(goals,actuator.ends(keys,open));
    actuator.run(goals,{duration:940,source:"usb",label:"USB-C"});
  }
  click("bothLids",()=>setLids(usbKeys));
  click("mediaLid",()=>setLids([usbKeys[0]]));
  click("powerLid",()=>setLids([usbKeys[1]]));
  click("chargerParts",()=>select(records.find(r=>r.component_id==="centre-console-charging-module-backplate")));
  function updateModule(){
    $("isolateModule").setAttribute("aria-pressed",String(isolatedCharger));
    $("moduleContext").disabled=isolatedCharger;
    text("moduleLevel",(isolatedCharger?0:$("moduleContext").value)+"%");
    showContext();
  }
  $("moduleContext").oninput=updateModule;
  click("isolateModule",()=>{isolatedCharger=!isolatedCharger;updateModule();});
  function trayView(which,play=false){
    if(!hasCharger&&["usb","charger","selector"].includes(which)||
       which==="selector"&&!hasSelector||which==="loom"&&!hasLoom)which="phone";
    if(trayCamera==="usb"&&which!=="usb")actuator.stop(true);
    const hardware=["usb","charger","selector","loom"].includes(which);
    if(hardware)trial?.hide();
    else if(trial&&!trial.stats().shown)trial.show();
    else trial?.leaveSection();
    trayCamera=which;
    stage.classList.toggle("loomView",which==="loom");
    const hasScreen=shown.some(m=>screenPart(m.name));
    show("trayScreen",hasScreen&&!hardware&&which!=="trayTop");
    $("trayScreen").setAttribute("aria-pressed",String(screenInstalled));
    for(const m of shown)if(screenPart(m.name))m.visible=!hardware&&which!=="trayTop"&&screenInstalled;
    press("tray",which);
    text("heading",which==="loom"?"Console loom":headings.phone);
    show("lidControls",which==="usb");show("moduleControls",which==="charger");
    show("trayTip",!hardware);show("trayDisclaimer",!hardware);
    show("selectorControls",which==="selector");
    show("loomControls",which==="loom");
    if(which==="loom"){
      showContext();frameLoom("all");
      revealLoom();
      return;
    }
    if(which==="selector"){
      switchSide=false;switchSet="plate";updateSwitch(true);return;
    }
    if(which==="charger"){
      updateModule();
      const module=shown.filter(m=>/^centre-console-(charging-module-|front-socket-)/.test(m.name));
      view.frame([.51,-1,-.22],"ortho",module,.8);
      return;
    }
    showContext();
    if(which==="usb"){
      updateLids(actuator.state());
      const caps=shown.filter(m=>/^centre-console-charging-(cover|hinge|socket-trim)-/.test(m.name));
      // Keep both folded and flat silhouettes in frame through reversals.
      const limits=usbKeys.map(k=>poseMatrices(src,{...s.channels,[k]:channels[k].max})[k]);
      for(const m of [...caps]){
        const i=usbKeys.indexOf(m.userData.record.motion_track);
        if(i>=0)for(const matrix of [new T.Matrix4(),limits[i]])caps.push({geometry:m.geometry,matrix});
      }
      view.frame([.32,1,.095],"ortho",caps,.72);
      if(play&&usbKeys.every(k=>!s.channels[k]))setLids(usbKeys);
      return;
    }
    const subset=shown.filter(m=>/^centre-console-(charging-mat|phone-ledge|hazard-key|knob|audio-switch-rim)$/.test(m.name));
    if(trial)subset.push(...trial.envelope);
    view.frame(which,which==="phone"?"persp":"ortho",subset,which==="left"?.81:.84);
  }
  for(const button of all("[data-tray]"))button.onclick=()=>{
    if(stage.dataset.busy!=="false")return phone(button.dataset.tray);
    trayView(button.dataset.tray,true);
  };
  click("trayScreen",()=>{
    screenInstalled=!screenInstalled;
    for(const m of shown)if(screenPart(m.name))m.visible=screenInstalled;
    $("trayScreen").setAttribute("aria-pressed",String(screenInstalled));
    if(!trial?.stats().cut)showContext();
    view.draw();
  });
  click("trayHazard",()=>keySim.hazards());
  async function phone(which="phone"){
    // Going via Vehicle from an underside view would queue a second load.
    actuator.stop();resetVisibility();clearPoints();clearClip();resetSpreads();
    s.mode="cabin";s.compare=false;$("cabinGroup").value="Centre console";
    trayCamera="phone";views();drawer("phone");
    press("tray","");
    const load=sync(),request=epoch;
    if(await load===false||request!==epoch)return;
    if(s.mode!=="cabin"||s.tool!=="phone"||$("cabinGroup").value!=="Centre console")return;
    trayView(which,true);
  }
  function exercise(key,opening){
    if(!opening)return "The panel returns along the same mechanism. Confirm real latches on the vehicle.";
    if(key==="hood")return "Release at the pedals, then raise the catch under the front edge. Two links guide each side. Model pivots are estimates.";
    if(key==="liftback")return "The rear glass rises with the hatch. Two drives extend as it swings up and back. Set a lower stop for a low ceiling.";
    if(key.startsWith("front"))return "The whole frame turns on the front hinges. The check strap limits travel. Earlier cars measured 67°.";
    return "Each rear door turns at the center pillar. The window frame and moving latch follow it. The stop angle is estimated.";
  }
  function lens(mode,id){
    opening.select(mode,id);
    if(mode==="travel")for(const k of Object.keys(s.channels)){
      if(k.includes("window")||k.startsWith("mirror-"))follow(k,0);
    }
  }
  if(src.reach)opening=openingInspector({src,s,view,save,
    settle(){actuator.stop();},
    refresh(){retint();},
    playback(){return actuator?.active;},
    playRelease(k){
      if(actuator.active?.source==="release"&&Object.hasOwn(actuator.active.goals,k))return actuator.pause();
      const next=s.channels[k]>=3.5?0:3.5;
      if(keySim.stats().locked&&next)keySim.release();
      actuator.run({[k]:next},{view:k,source:"release",duration:2400,
        label:k==="hood"?(next?"Lifting both loops":"Returning both loops"):k==="liftback"?(next?"Lifting off the loop":"Lowering onto the loop"):(next?"Releasing latch":"Closing latch")});
    },
    async switchLens(mode,id){
      returnToVehicle();
      lens(mode,id);
      const serial=epoch+1;
      await sync(mode==="all"?"angle":null);
      if(epoch===serial&&opening.active())opening.frame();
    },
    adjust(k,value){
      actuator.stop();
      if(keySim.stats().locked&&value>0)keySim.release();
      follow(k,value);poseChanged();
    }
  });
  inlet=inletPanel({s,src,view,player:()=>actuator,context:showContext,
    mesh:id=>shown.find(m=>m.name===id),
    async choose(value){
      if(s.collapsed)collapse(false);
      keySim.reset();returnToVehicle();resetPoses();
      follow("charge-flap",value);drawer("inlet");
      const id=epoch+1;
      await sync();return id===epoch;
    },
    adjust(value){actuator.stop();follow("charge-flap",value);poseChanged();},
    part(id){select(lookup.get(id));},battery:()=>mode("battery")
  });
  cargo=cargoPanel({s,src,view,save,player:()=>actuator,meshes:()=>shown,follow,
    async choose(group){
      if(s.collapsed)collapse(false);
      returnToVehicle();
      if(group){s.mode="cabin";$("cabinGroup").value=group;views();}
      if(keySim?.stats().locked)keySim.release();
      drawer("cargo");
      const id=epoch+1;
      await sync();
      return id===epoch;
    },
    adjust(value){actuator.stop();follow("divider",value);poseChanged();},
    part(id){select(lookup.get(id));}
  });
  actuator=player({s,channels,follow,rate:src.playback?10:1,explain:exercise,onDisplay(job){updateLids(job);roof?.read(job);leaf?.read(job);cargo?.read(job);inlet?.read(job);opening?.read();},
    async prepare(goals,viewKey,source){
      if(source==="shade"||source==="usb"||source==="cargo"||source==="inlet"||source==="door-glass")return;
      clearPoints();
      if((source==="key"&&s.mode!=="car")||(viewKey&&(!installed()||s.hidden.size||s.section||expanded())))returnToVehicle();
      if(source==="manual"&&Object.entries(goals).some(([k,n])=>closures.includes(k)&&n>0)&&keySim.stats().locked)
        keySim.release();
      if(opening&&viewKey&&s.tool==="motion"){
        if(source!=="release"&&opening.release())opening.detail("all",false);
        if(closures.includes(viewKey))lens(opening.mode,viewKey);
        else if(viewKey==="all")opening.select("all",opening.key);
      }
      const id=epoch+1;
      if(await sync()===false)return false;
      if(id!==epoch||!s.moving)return;
      if(opening?.active())opening.frame();
      else if(viewKey){
        // Fit the union of the start, middle and end poses. Keep the
        // camera fixed throughout playback, including a manual orbit.
        const extra=[];
        for(const fraction of [.5,1]){
          const channel={...s.channels};
          for(const [k,to] of Object.entries(goals))channel[k]=Math.round(channel[k]+fraction*(to-channel[k]));
          const matrices=poseMatrices(src,channel);
          for(const m of shown){
            const r=m.userData.record;if(!r?.motion_track)continue;
            const next=posedMatrix(m,r,matrices);
            if(!next.equals(m.matrix))extra.push({matrix:next,geometry:m.geometry});
          }
        }
        const frameKey=({liftback:"back",hood:"angle","front-door-l":"angle","front-door-r":"angleR",
          "rear-door-l":"back","rear-door-r":"rearR",all:"high"})[viewKey]||"keep";
        view.frame(frameKey,"persp",null,.94,extra);
      }
      keySim.refresh();
    },
    update(){
      pose(true);opening?.read();view.rapid();
      show("positionFlag",posed()||expanded());
    },
    end(source){
      flags();if(source==="usb")return;
      keySim?.pose();sync();
    }
  });
  function lampDemo(){
    lamps.eveningMode(true);
    lamps.sweep(true);
    text("response","Welcome lights · White headlights and a red rear sweep. Orbit to look around, or choose Front or Rear.");
  }
  click("lightFront",()=>frame("front"));
  click("lightRear",()=>frame("rear"));
  click("replayLights",lampDemo);
  keySim=remote({s,player:actuator,seeCar,lamps,home:()=>{
    resetPoses();seeCar();
  },change(){
    exterior.signals();
    for(const m of shown){
      const r=m.userData.finish||m.userData.record;
      if(r?.signal&&!r.skin)m.material=material(r);
    }
    view.draw();
  }});
  click("keyTool",()=>toggle("key"));click("cabSwitch",()=>phone());
  click("gotoKey",()=>toggle("key"));
  click("gotoMotion",()=>{if(s.mode!=="car")seeCar();toggle("motion");});
  icons();

  // Read-only diagnostics for offline acceptance. Expose matrices, counts
  // and small values only, never private STL buffers or embedded geometry.
  Object.defineProperty(window,"p2Inspect",{value:(ids=[])=>({
    roof:roof.active()?roof.stats():null,
    leaf:leaf.active()?{
      part:leaf.detail(),key:leaf.side(),
      rockers:shown.filter(m=>/window-switch-\d-[lr]$/.test(m.name)).map(m=>{
        const c=m.geometry.boundingBox.getCenter(new T.Vector3()).applyMatrix4(m.matrix);
        return {id:m.name,at:view.project(c)};
      })
    }:null,opening:opening?.stats(),remote:keySim.stats(),lighting:lamps.stats(),packMotion:packMotion.state(),animation:actuator.state(),block:trial?.stats(),
    signals:shown.filter(m=>m.userData.record?.signal&&keySim.isLit(m.userData.record.signal)).map(m=>m.name),
    ...view.stats(),exterior:exterior.stats(),surfaceOwner:selectedPart()?.component_id||"",preview:showingPreview,previewMeshes:proxies.size,appearance:{...styling?.state},wheel:s.wheel,mode:s.mode,pack:s.pack,cut:s.cut,bay:s.bay,selected:s.selected,components:records.length,
    trayGlass:shown.some(m=>m.visible&&screenPart(m.name)),inlet:inlet?.stats(),cargo:cargo?.stats(),survey:survey.read(),trayCamera,isolatedCharger,switchSet,switchSide,pattern:switchNotes.stats(),visible:visibleCount,rendered:shown.length,loaded:cached.size,
    channels:s.compare&&overlay.poses?{...parked,...overlay.selected.study.info[overlay.state].settings}:{...settings()},
    explode:s.explode,stack:s.stack,
    measurements:s.points.map(mm),isolated:s.isolated&&{...s.isolated},hidden:s.hidden.size,
    overlay:s.compare?overlay.selected?.name||null:null,check:s.compare?overlay.state:null,source:{...src.files,...src.projectFiles},
    matrices:Object.fromEntries(shown.filter(m=>ids.includes(m.name)).map(m=>[m.name,m.matrix.toArray()])),
    surfaces:shown.filter(m=>ids.includes(m.name)).map(m=>({id:m.name,kind:m.userData.finish?.skin||"",
      finish:m.material.name,triangles:m.geometry.index.count/3,visible:m.visible,accent:m.layers.isEnabled(1),matrix:m.matrix.toArray(),
      at:view.project(m.geometry.boundingBox.getCenter(new T.Vector3()).applyMatrix4(m.matrix))}))
  })});
  setupCatalogue();wheelInfo();views();flags();clearPoints();
  if(!preview)await overlay.init();
  function route(){
    if(location.hash==="#diagrams"||location.hash.startsWith("#diagrams?")){
      mode("car");resetList();drawer("parts");catalogue();
      browser.drawings.open(null,new URLSearchParams(location.hash.split("?")[1]).get("q")||"");return;
    }
    if(location.hash==="#wiring"||location.hash.startsWith("#wiring?")){
      mode("car");resetList();drawer("parts");catalogue();
      browser.wiring.open(null,new URLSearchParams(location.hash.split("?")[1]).get("q")||"");return;
    }
    if(location.hash==="#parts"||location.hash.startsWith("#parts?")){
      const params=new URLSearchParams(location.hash.split("?")[1]);
      mode("car");resetList(params.get("q")||"",params.get("status"),params.get("category")||"");
      drawer("parts");catalogue();return;
    }
    const samples={"#sweep":"sweep","#samples":"samples-door-right","#hood-samples":"samples-hood-right"}[location.hash];
    if(samples&&overlay.has(samples)){
      returnToVehicle();resetPoses();s.compare=true;views();drawer("compare");
      return overlay.show(samples);
    }
    if(inlet&&["#port","#charge"].includes(location.hash))return inlet.open(location.hash==="#port");
    if(cargo&&["#cargo","#divider","#load"].includes(location.hash)){
      actuator.reset();keySim.reset();returnToVehicle();resetPoses();
      return cargo.open(location.hash==="#divider"?"divider":location.hash==="#load"?"cutaway":"installed",true);
    }
    if(location.hash==="#survey")return openSurvey(true);
    if(location.hash==="#key")return seeCar();
    if(location.hash==="#lights"){
      // A fresh link needs an initial view. An in-car replay keeps the camera.
      const keep=displayed?.mode==="car"&&!s.compare&&!s.isolated&&!expanded();
      returnToVehicle();drawer("key");
      return sync(keep?null:"angle").then(()=>{if(s.tool==="key"&&s.mode==="car")lampDemo();});
    }
    const mechanism={"#upper":"upper","#lower":"lower","#latch":"latch","#stay":"check","#hinge":"upper","#strut":"spring","#hood-lock":"wire","#hood-lock-r":"wireR","#hood-socket":"keepers","#hood-socket-r":"keepersR","#drive":"drive","#catch":"catch","#receiver":"receiver"}[location.hash];
    const inspection=mechanism?(["spring","wire","wireR","keepers","keepersR"].includes(mechanism)?"hood":["drive","catch","receiver"].includes(mechanism)?"liftback":"front-door-l"):{"#hood":"hood","#trunk":"liftback","#door":"front-door-l","#travel":"liftback"}[location.hash];
    if(inspection&&opening){
      actuator.reset();keySim.reset();returnToVehicle();resetPoses();drawer("motion");
      lens(location.hash==="#travel"?"travel":"hinges",inspection);
      if(mechanism)opening.detail(mechanism,false);
      return sync().then(()=>{if(opening.active())opening.frame();});
    }
    if(location.hash==="#motion"){mode("car");return drawer("motion");}
    if(["#phone","#charger","#usb","#selector","#loom"].includes(location.hash))return phone(location.hash.slice(1));
    if(leaf.available&&["#trim","#window","#switches"].includes(location.hash)){
      return leaf.show(location.hash==="#trim"?"card":location.hash==="#switches"?"controls":"lift","front-door-l");
    }
    if(roof.available&&["#visor","#vanity","#mirror","#reading"].includes(location.hash))
      return roof.show(location.hash==="#reading"?"lights":location.hash.slice(1));
    if(hasDriver&&Object.hasOwn(driverText,location.hash.slice(1)))return showDriver(location.hash.slice(1));
    if(hasAir&&location.hash==="#air")return showAir();
    if(location.hash==="#battery")return mode("battery");
    if(location.hash==="#disconnect"||location.hash==="#pocket"){
      mode("battery");if(hasControl)updatePack("alone",location.hash==="#pocket"?"pocket":"control");return;
    }
    if(location.hash==="#modules"||location.hash==="#plates"){
      mode("battery");if(hasBays)updatePack("alone",location.hash==="#modules"?"open":"plates");return;
    }
    if(styling&&location.hash==="#seats")return paintView("front");
    if(styling&&location.hash==="#colors")return paintView("body");
    return mode("car");
  }
  window.addEventListener("hashchange",route);
  route();
}
main().catch(fatal);
