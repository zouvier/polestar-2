import {animate} from "animejs";
import {Color} from "three";

const $=id=>document.getElementById(id);
const text=(id,value)=>$(id).textContent=value;
const paint="panels-charge-flap-l",door="charge-flap";
export const inletLED="charging-status-window";
const dcCap="charging-lower-protective-cap";
const isCap=k=>k===dcCap||k==="charging-cap-tether";
// US MY24 manual article 48b981e858c58771c0a801517251d3af.
// Durations and brightness are illustrative. There is no live data.
const details={
  welcome:["White · Welcome","#ffffff","Welcome light."],
  wait:["Yellow · Waiting","#ffce22","Waiting for charging to start."],
  ongoing:["Pulsing green · Charging","#28df75","Charging. The green pulses slow as the battery fills.",1450],
  done:["Green · Complete","#28df75","Charging complete. The light then goes out."],
  scheduled:["Blue · Scheduled","#3885ff","A charging schedule is active."],
  stopping:["Flashing yellow · Stopping","#ffce22","Charging is stopping.",980],
  fault:["Red · Fault","#ff303b","A charging fault has been reported."],
  locked:["Flashing red · No key","#ff303b","The release was pressed while the car was locked and no key was detected.",980],
  off:["Light off","#42535a","Indicator off."]
};
const low=new Color(.025,.037,.046);
export function inletPanel({s,src,view,choose,player,adjust,context,mesh,part,battery}){
  const enabled=!!src.channels[door]&&!!src.layers.exterior.find(r=>r.component_id===inletLED);
  for(const key of ["motionInlet","packInlet","keyInlet"])$(key).hidden=!enabled;
  if(!enabled)return null;
  const reduce=matchMedia("(prefers-reduced-motion: reduce)");
  const slider=$("inletSlider"),choice=$("inletState"),dot=$("portDot");
  const active=()=>s.tool==="inlet";
  let mode="panel",cap=true,pulse=null,level=1,tick=0;
  const focusIds=src.layers.exterior.filter(r=>r.class==="Charging"||r.motion_track===door)
      .map(r=>r.component_id);
  const hingeIds=["charging-flap-hinge-bracket","charging-flap-hinge-shaft","flap-carrier-inlet-swing-arm"];
  const targets=()=>(mode==="hinge"?hingeIds:focusIds).map(mesh).filter(m=>m?.visible);
  const conceal=on=>{
    cap=!on;
    for(const key of focusIds.filter(isCap)){const m=mesh(key);if(m)m.visible=cap;}
    $("capView").setAttribute("aria-pressed",String(!cap));text("capView",cap?"Hide DC cap":"Show DC cap");
  };
  function frame(){
    if(!active())return;
    if(mode==="car"){view.frame("back","persp");return;}
    const focus=mode==="panel"?[mesh("charging-inlet-bucket")]:
        hingeIds.map(mesh);
    if(focus.some(m=>!m))return;
    if(mode==="panel")view.frame([.13,.418,1],"persp",focus,.72);
    else view.frame([-.89,.84,-.55],"persp",focus,.61);
  }
  function setView(next){
    mode=next;
    updateGuide();
    for(const b of document.querySelectorAll("[data-inlet]"))
      b.setAttribute("aria-pressed",String(b.dataset.inlet===mode));
    $("portFade").value=mode==="hinge"?13:100;
    opacity();frame();
  }
  function opacity(){
    text("portReading",$("portFade").value+"%");
    context();
  }
  const colors=Object.fromEntries(Object.entries(details).map(([k,[,c]])=>[k,new Color(c)]));
  function colorize(){
    const m=mesh(inletLED);
    if(!active()||!m?.material)return;
    // The window has a distinct material. Other white lamps and trim
    // retain their own finish while this single emitter changes state.
    const c=colors[choice.value];
    m.material.color.copy(low).lerp(c,level);
    m.material.emissive.copy(c).multiplyScalar(level*2.3);
    m.material.metalness=.03;
    dot.style.opacity=String(.25+.75*level);
    view.draw();
  }
  const cancel=()=>{pulse?.cancel();pulse=null;};
  function state(){
    cancel();
    if(!active())return;
    const key=choice.value;
    const [,color,label,period]=details[key];
    const charging=key==="ongoing";
    $("inletPulse").hidden=!charging;
    const duration=charging&&$("inletNear").checked?period*2:period;
    dot.style.background=color;level=key==="off"?0:1;
    const meaning=label+(duration&&reduce.matches?" Reduced motion keeps the preview steady.":"");
    if($("inletMeaning").textContent!==meaning)text("inletMeaning",meaning);
    colorize();
    if(!duration||reduce.matches||document.hidden)return;
    const driver={phase:0};
    pulse=animate(driver,{phase:1,duration,ease:"linear",loop:true,onUpdate(){
      if(!active())return;
      const v=(1+Math.cos(driver.phase*2*Math.PI))*.5;
      const n=charging ? .07+.93*v : v>.37 ? 1 : .015;
      if(Math.abs(level-n)<.045)return;
      level=n;++tick;colorize();
    }});
  }
  function read(job){
    if(!active())return;
    const a=s.channels[door];
    slider.value=a;text("inletValue",a+"°");
    const moving=job?.source==="inlet";
    text("inletMove",(job?.goals[door]??a)>0?"Close door":"Open door");
    $("inletPause").hidden=!moving;text("inletPause",job?.paused?"Resume":"Pause");
    $("capView").disabled=!a;
    if(!a&&!cap)conceal(false);
    updateGuide();
  }
  function updateGuide(){
    const note=mode==="hinge"?"The moving arm wraps around the quarter panel. The pin, bracket and arm are estimates.":
      s.channels[door]?"The strip beside the round socket shows the selected state. The button sits above the catch.":
      "On the car, press the rear edge of the left charge door. Here, tap the flap or select Open door.";
    if($("inletGuide").textContent!==note)text("inletGuide",note);
  }
  async function open(raised=false){
    const controller=player();
    controller.stop();
    const ok=await choose(raised?src.channels[door].max:0);
    if(!ok||!active())return;
    choice.value="welcome";$("inletEarly").checked=true;
    conceal(false);setView("panel");
    read(controller.active);state();
  }
  function move(){
    const p=player(),a=p.active?.goals[door]??s.channels[door];
    if(a)conceal(false);
    p.run(p.ends([door],!a),{source:"inlet",duration:1480,label:"Charge door"});
  }
  function reveal(){
    if(!s.channels[door])return;
    conceal(cap);context();view.draw();
  }
  for(const [key,[caption]] of Object.entries(details))choice.add(new Option(caption,key));
  for(const b of document.querySelectorAll("[data-inlet]"))b.onclick=()=>setView(b.dataset.inlet);
  slider.max=src.channels[door].max;
  slider.step=src.playback ? .1 : 1;
  slider.oninput=()=>adjust(+slider.value);
  choice.onchange=state;
  $("inletPulse").onchange=state;
  $("inletMove").onclick=move;
  $("capView").onclick=reveal;
  $("inletPause").onclick=()=>player().pause();
  $("portPart").onclick=()=>part(paint);
  $("portIndicator").onclick=()=>part(inletLED);
  $("portCap").onclick=()=>part(dcCap);
  $("portBattery").onclick=battery;
  $("portFade").oninput=opacity;
  for(const key of ["motionInlet","packInlet","keyInlet"])$(key).onclick=()=>open(false);
  document.addEventListener("visibilitychange",state);
  reduce.addEventListener("change",state);
  return {open,read,frame,
    context(){
      if(!active())return false;
      colorize();view.accent(targets(),+$("portFade").value/100);return true;
    },
    leave(){
      cancel();conceal(false);
    },
    pick(id){
      if(!active())return false;
      if(id===paint||id==="flap-carrier-inlet-lid-backing"){move();return true;}
      if(isCap(id)){reveal();return true;}
      return false;
    },
    stats:()=>active()?{mode,cap,state:choice.value,pulsing:!!pulse,level,tick,
                        window:mesh(inletLED)?.material?.emissive.toArray(),
                        visible:targets().length}:null
  };
}
