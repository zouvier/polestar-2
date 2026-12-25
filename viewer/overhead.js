import {poseMatrices} from "./geometry.js";
const $=id=>document.getElementById(id);
const buttons=tag=>Array.from(document.querySelectorAll("[data-"+tag+"]"));
const press=(b,on)=>b.setAttribute("aria-pressed",String(on));

// Keep the two sides independent. Stowing from the vanity view drives the
// lid before the shade. Interrupting a job discards its remaining steps.
export function roofStudy({s,src,view,shown,open,player,update}){
  const stops=src.visor_limits||[];
  const available=stops.length===2;
  const active=()=>available&&!s.compare&&s.mode==="cabin"&&$("cabinGroup").value==="roof-detail";
  const lights={l:false,r:false};
  let hand="l",region="visor",profile=false;
  const keys=()=>stops.find(o=>o.visor==="visor-"+hand);
  const level=key=>s.channels[key];
  const bright=r=>{
    if(!available||r.class!=="Overhead")return false;
    const key=r.component_id,side=key.slice(-1);
    if(key.startsWith("overhead-visor-vanity-lens-"))return level("vanity-"+side)>0;
    return key.startsWith("overhead-reading-light-")&&lights[side];
  };
  function primary(r){
    if(r.class!=="Overhead")return false;
    const id=r.component_id;
    if(region==="visor")return id.startsWith("overhead-visor-")&&id.endsWith("-"+hand);
    if(region==="mirror")return id.startsWith("overhead-rearview-")||id.endsWith("-windscreen-sensor-shroud");
    return /^overhead-(console-|reading-|call-|master-)/.test(id);
  }
  function inView(r){
    return r.class==="Overhead"||/^(greenhouse-(windscreen|upper-sensor-cluster)|aperture-supports-windscreen-header)/.test(r.component_id);
  }
  const items=()=>shown().filter(m=>m.userData?.record&&primary(m.userData.record));
  function accent(){
    if(!active()||s.isolated)return false;
    view.accent(items(),+$("roofFade").value/100);return true;
  }
  function frame(full=false){
    const focus=items();if(!focus.length)return;
    if(region==="visor"){
      const {visor,lid,front}=keys(),a=level(visor),sign=hand==="l"?1:-1;
      if(full){
        const ghosts=[];
        // Size for the whole operation before starting, never reset
        // the user's zoom on an animation tick.
        for(const [v,l] of [[0,0],[25,0],[front,src.channels[lid].max],[75,0],[100,0]]){
          const poses=poseMatrices(src,{...s.channels,[visor]:v,[lid]:l});
          for(const m of focus){
            const matrix=poses[m.userData.record.motion_track];
            if(matrix)ghosts.push({matrix,geometry:m.geometry});
          }
        }
        return view.frame([1,-.43,-.74*sign],"ortho",focus.concat(ghosts),.92);
      }
      const dir=a>front?[.49,-.14,-sign]:a>25?[1,-.16,-.08*sign]:[.46,-1,-.12*sign];
      return view.frame(dir,"ortho",focus,.84);
    }
    const dir=region==="lights"?[.34,-1,.13]:profile?[.09,.03,1]:[1,-.31,.35];
    view.frame(dir,"ortho",focus,.85);
  }
  function read(job){
    $("overheadPanel").hidden=!active();
    if(!active())return;
    const {visor,lid,front}=keys(),v=level(visor),angle=level(lid);
    $("shadeMoves").hidden=region!=="visor";
    $("readingLamps").hidden=region!=="lights";
    $("mirrorDetail").hidden=region!=="mirror";
    for(const b of buttons("roof"))press(b,b.dataset.roof===region);
    for(const b of buttons("sidepad"))press(b,b.dataset.sidepad===hand);
    for(const b of buttons("shade"))press(b,+b.dataset.shade===v);
    for(const b of buttons("readlamp"))press(b,lights[b.dataset.readlamp]);
    $("vanity").textContent=angle?"Close mirror":"Open mirror";
    press($("vanity"),angle>0);
    $("shadeTravel").value=v;
    $("shadeState").textContent=(v===front?"Front":v===0?"Stowed":v===100?"Side":v+"%")+(angle?" · "+angle+"°":"");
    $("shadePause").hidden=job?.source!=="shade";
    $("shadePause").textContent=job?.paused?"Resume":"Pause";
    $("shadeNote").textContent=angle?"Vanity light on. Moving the visor closes the cover first.":"Lower to the windshield at 50%. Continue to swing the visor to the side window.";
    $("roofOpacity").textContent=$("roofFade").value+"%";
  }
  function travel(v,l=0){
    player().stop();
    const {visor,lid,front}=keys();
    if(l&&v!==front)throw Error("Vanity position");
    const queue=[];
    if(level(lid)&&v!==front)queue.push([lid,0,"Closing mirror"]);
    if(level(visor)!==v)queue.push([visor,v,v===0?"Stowing visor":v===100?"Swinging visor":"Lowering visor"]);
    if(v===front&&level(lid)!==l)queue.push([lid,l,l?"Opening mirror":"Closing mirror"]);
    if(!queue.length)return;
    if(level(visor)!==v)frame(true);
    const next=()=>{
      if(!active()||!queue.length)return;
      const [key,n,label]=queue.shift();
      player().run({[key]:n},{label,source:"shade",duration:key===visor?2340:868,complete:next});
    };
    next();
  }
  function cover(){
    const {lid,front}=keys();
    travel(front,level(lid)?0:src.channels[lid].max);
  }
  function light(side){lights[side]=!lights[side];update();}
  function pick(r){
    if(!active()||s.tool!=="cabin"||!primary(r))return false;
    const id=r.component_id;
    if(region==="lights"&&/^overhead-reading-(light|switch)-/.test(id)){
      light(id.slice(-1));return true;
    }
    if(region==="visor"){
      if(id.includes("-vanity-")){cover();return true;}
      if(id.includes("-padded-leaf-")){
        const {visor,front}=keys();
        travel(level(visor)?0:front);return true;
      }
    }
    return false;
  }
  function section(k,side=hand){
    player().stop();hand=side;region=k;profile=false;
    read();update();frame();
  }
  async function show(k="visor"){
    if(!available)return;
    region=k==="vanity"?"visor":k;profile=false;
    await open();
    if(!active())return;
    read();frame();
    if(k==="vanity"){
      const {front,lid}=keys();travel(front,src.channels[lid].max);
    }
  }
  $("cabinVisor").hidden=!available;
  $("cabinVisor").onclick=()=>show();
  buttons("roof").forEach(b=>b.onclick=()=>section(b.dataset.roof));
  buttons("sidepad").forEach(b=>b.onclick=()=>section("visor",b.dataset.sidepad));
  buttons("shade").forEach(b=>b.onclick=()=>travel(+b.dataset.shade));
  buttons("readlamp").forEach(b=>b.onclick=()=>light(b.dataset.readlamp));
  $("shadePause").onclick=()=>player().pause();
  $("skyFrame").onclick=()=>frame();
  $("stalk").onclick=()=>{profile=true;frame();};
  $("reflector").onclick=()=>{profile=false;frame();};
  $("vanity").onclick=cover;
  $("roofFade").oninput=()=>{accent();read(player().active);};
  $("shadeTravel").oninput=()=>{
    const n=+$("shadeTravel").value;
    player().stop();
    const {visor,lid}=keys();
    update({[lid]:0,[visor]:n});
  };
  return {available,active,read,frame,accent,inView,show,bright,pick,
    reset(){lights.l=lights.r=false;},
    stats:()=>({region,hand,lights:{...lights},lit:shown().filter(m=>m.userData?.record&&bright(m.userData.record)).map(m=>m.name)})};
}
