// The glass is a child of its hinge. Inspect either end of the car in
// that local frame, using the same sampled motion as the vehicle view.
import {glass} from "./actuation.js";
const $=id=>document.getElementById(id);
const bankPattern=/(?:window-switch-\d|switch-surround|lock-key|unlock-key|mirror-(?:joystick|switch-collar|left-key|right-key)|window-inhibit)/;
const rocker=/window-switch-(\d)(?:-|$)/;
export function doorStudy({s,channels,player,shown,view,choose,adjust,open}){
  let detail="whole",token=0;
  const door=()=>$("doorSide").value;
  const windowKey=()=>door().replace("-door-","-window-");
  const available=glass.every(k=>channels[k]?.max===100);
  const active=()=>available&&!s.compare&&s.mode==="cabin"&&$("cabinGroup").value==="door-inside";
  function owns(r){
    let k=r?.motion_track?.split("/")[0];
    while(k&&k!==door())k=channels[k]?.parent;
    return k===door();
  }
  function inView(r){
    if(!owns(r))return false;
    if(detail==="card"||detail==="controls")return r.class==="Door trim";
    return true;
  }
  function partColor(r){
    if(!active()||detail!=="lift"||!owns(r))return "";
    if(r.class==="Side glass")return "pane";
    if(r.class!=="Window lifts")return "";
    if(r.motion_track===windowKey())return "carrier";
    if(/cable|guide channel/.test(r.component))return "guide";
    if(/motor|reduction case|pulley [LR]$|take-up drum|drive spindle/.test(r.component))return "drive";
    return "fastener";
  }
  function spotlight(r){
    return detail==="lift"?r.class==="Side glass"||r.class==="Window lifts":
      detail==="controls"?bankPattern.test(r.component_id):true;
  }
  const meshes=()=>shown().filter(m=>inView(m.userData.record)&&spotlight(m.userData.record));
  function accent(){
    if(!active()||s.isolated||(detail!=="lift"&&detail!=="controls"))return false;
    view.accent(meshes(),detail==="controls"?.47:+$("doorAlpha").value/100);
    return true;
  }
  function frame(){
    const flip=door().endsWith("-l")?-1:1;
    const focus=meshes();
    if(!focus.length)return view.frame("keep");
    if(detail==="controls")view.frame([-.21,1,flip*.75],"ortho",focus,.64);
    else if(detail==="card")view.frame([-.11,.25,flip],"ortho",focus,.91);
    else view.frame([-.07,.085,flip],"ortho",detail==="lift"?shown():focus,.93);
  }
  function read(job){
    $("doorPanel").hidden=!active();
    if(!active())return;
    const k=windowKey(),value=s.channels[k],busy=job?.source==="door-glass";
    $("glassStroke").value=value;$("glassHeight").value=value+"%";
    $("glassDown").disabled=value===100&&!busy;
    $("glassUp").disabled=!value&&!busy;
    $("glassStop").disabled=!busy;
    $("panelTone").hidden=detail!=="lift";
    $("doorAlphaRead").value=$("doorAlpha").value+"%";
    $("doorFull").textContent=s.channels[door()]?"Close on car":"Open on car";
    for(const b of document.querySelectorAll("[data-leaf]"))
      b.setAttribute("aria-pressed",String(b.dataset.leaf===detail));
    $("doorRocker").setAttribute("aria-pressed",String(detail==="controls"));
    const note=detail==="controls"?(k===glass[0]?
      "Tap a window rocker to follow its glass. The front row operates the front windows.":
      "Tap the window rocker to follow this pane."):
      detail==="card"?"Choose a component for a closer look. Lower or raise the window to reveal its mechanism.":
      detail==="lift"?"The blue pane moves with the orange carriers. The gold motor housing stays fixed. Travel is estimated.":
      "Select a part to inspect it, or tap Switches to operate a window.";
    if($("doorNote").textContent!==note)$("doorNote").textContent=note;
  }
  async function show(kind,key=door()){
    player().stop();detail=kind;$("doorSide").value=key;
    const mine=++token;
    await choose();
    if(!active()||mine!==token||s.tool!=="cabin")return false;
    frame();return true;
  }
  async function go(value,key=windowKey()){
    const next=key.replace("-window-","-door-");
    if((next!==door()||detail==="controls"||detail==="card")&&!(await show("lift",next)))return;
    if(!active()||key!==windowKey())return;
    player().run({[key]:value},{source:"door-glass",label:value?"Lowering window":"Raising window",duration:2150});
  }
  function pick(r){
    if(!active()||s.tool!=="cabin"||detail!=="controls"||!r)return false;
    const index=r.component_id.match(rocker)?.[1];
    if(!index)return false;
    const key=windowKey()===glass[0]?glass[+index-1]:windowKey();
    if(!key)return false;
    go(s.channels[key]===100?0:100,key);return true;
  }
  $("cabinDoor").hidden=!available;
  $("cabinDoor").onclick=()=>show("whole");
  $("doorSide").onchange=()=>show(detail);
  for(const b of document.querySelectorAll("[data-leaf]"))b.onclick=()=>show(b.dataset.leaf);
  $("doorAlpha").oninput=()=>{read(player().active);accent();};
  $("doorRocker").onclick=()=>show("controls");
  $("doorFull").onclick=()=>{player().stop();open(door());};
  $("glassStop").onclick=()=>player().stop();
  $("glassDown").onclick=()=>go(100);
  $("glassUp").onclick=()=>go(0);
  $("glassStroke").oninput=()=>{
    const n=+$("glassStroke").value;player().stop();adjust(windowKey(),n);
    if(detail==="controls"||detail==="card")show("lift");
  };
  return {active,available,partColor,inView,read,show,accent,frame,pick,detail:()=>detail,side:door};
}
