import {animate} from "animejs";

// Keep these individually addressable. The lower tray stays put when the
// top and the perimeter closeouts are hidden for the sectional study.
const base=new Set([
  "battery-battery-tray",
  "battery-perimeter-seal",
  "battery-forward-side-extrusion-r",
  "battery-forward-side-extrusion-l",
  "battery-forward-outer-lip-r",
  "battery-forward-outer-lip-l",
  "battery-shoulder-extrusion-r",
  "battery-shoulder-extrusion-l",
  "battery-footwell-side-channel-r",
  "battery-footwell-side-channel-l",
  "battery-aft-side-extrusion-r",
  "battery-aft-side-extrusion-l",
  "battery-aft-return",
  "battery-leading-return-r",
  "battery-leading-return-l"
]);
export const isPack=r=>/^Battery($| )/.test(r.class);
export const isModule=r=>r.class==="Battery modules"&&/ (?:envelope|lid|end) \d\d$/.test(r.component);
export const isControl=r=>r.class==="Battery disconnect";
export const equipmentCut=cut=>cut==="control"||cut==="pocket";
export const equipmentView=(cut,mode)=>equipmentCut(cut)&&mode!=="spread"?"switchgear":"battery";
export function cutFor(r){
  if(isControl(r))return r.component.startsWith("Pocket ")?"pocket":"control";
  return r.class==="Battery"?"closed":"open";
}
// Keep this order tied to the MY24 illustration. The labels describe the
// envelopes, not a wiring diagram or access instructions.
export const controlGroups=[
  ["charging","DC charging contactors","Charge contactor "],
  ["main","Main contactors","Main contactor "],
  ["breaker","Fast breaker","Fast breaker "],
  ["control","Central control unit","Control unit "],
  ["sensor","Sensor housing","Sensor block "],
  ["filter","Filter cage","Filter cage "],
  ["guard","Twin guard","Twin guard "],
  ["carriers","Carriers and liners","Cradle "],
  ["bridge","Bridge","Centre bridge "]
];
export function packVisible(r,cut){
  if(!isPack(r))return false;
  if(cut==="closed")return true;
  if(isControl(r))return cut===cutFor(r);
  if(cut==="control")return /^Aft (?:saddle|upper seam) [LR]$/.test(r.component);
  if(cut==="pocket")return /^(?:Footwell cover|Pocket (?:collar|top relief|strip)) R$/.test(r.component);
  if(cut==="plates")return r.class==="Battery thermal"||r.role==="support";
  if(r.class==="Battery")return base.has(r.component_id);
  return cut!=="lower"||!r.component.startsWith("Upper ");
}
export function bay(r){
  if(isControl(r))return controlGroups.find(([, ,prefix])=>r.component.startsWith(prefix))?.[0]||"";
  if(!isModule(r))return "";
  return r.component.slice(-2);
}
export const packNotes={
  control:"The 2024 disconnect unit sits under the rear seat. Choose a group to see its place in the two trays. Housings are estimates. Wiring and terminals are omitted.",
  pocket:"The right rear footwell has a separate disconnect recess. The orange cap is a visual estimate with no mating details.",
  closed:"The raised spine follows the center console. The taller rear section sits under the rear seat. Choose Inside to hide the case covers.",
  open:"Select a position to see one module envelope and its three separate covers in context.",
  lower:"The upper spine and rear tier are hidden. The two rear footwells sit on either side of the spine.",
  plates:"Ten plate envelopes and eleven supports. Cells, cooling circuits and wiring are omitted."
};

// One interpolation drives all pack meshes. The displacements are the same
// signed assembly vectors that the C++ display-path check swept from 0 to 1.
export function packPlayer({s,apply}){
  const $=id=>document.getElementById(id);
  const reduce=matchMedia("(prefers-reduced-motion: reduce)");
  let tween=null,target=100;
  const toggle=$("packPlay"),range=$("packSlide");
  function refresh(){
    const value=Math.round(s.stack);
    range.value=value;
    $("packValue").textContent=value+"%";
    toggle.textContent=tween?"Pause":s.stack===100?"Reassemble":s.stack===0?"Separate":target?"Continue opening":"Continue closing";
  }
  function stop(){
    if(tween)tween.cancel();
    tween=null;refresh();
  }
  function move(n){
    s.stack=n;refresh();apply();
  }
  function play(to){
    stop();target=to;
    if(reduce.matches||target===s.stack){move(target);return;}
    const step={n:s.stack};
    tween=animate(step,{n:target,duration:Math.max(280,Math.abs(target-s.stack)*23),
      ease:"inOutCubic",onUpdate:()=>move(step.n),
      onComplete:()=>{tween=null;move(target);}});
    refresh();
  }
  toggle.onclick=()=>{
    if(tween)return stop();
    play(s.stack===100?0:s.stack===0?100:target);
  };
  range.oninput=()=>{
    const next=Number(range.value);
    stop(); // refresh() puts the current pose back into the slider.
    target=next>=s.stack?100:0;
    move(next);
  };
  reduce.addEventListener("change",()=>{if(tween&&reduce.matches){stop();move(target);}});
  window.addEventListener("pagehide",stop);
  return {stop,refresh,start(){stop();move(0);play(100);},
    state:()=>({playing:!!tween,target})};
}
