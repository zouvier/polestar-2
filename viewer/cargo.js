// One player, one set of C++ pose indices and one renderer in all views.
const $=id=>document.getElementById(id);
const text=(id,value)=>$(id).textContent=value;
const rear=/^(Rear seats|Rear armrest|Centre restraint|Ski hatch|Backrest L|Backrest R)$/;
const divider=/^cargo-(?:load-floor|divider-|grocery-divider|hatch-|floor-pull|threshold$|sill-catch)/;
export function cargoGroup(r,group){
  if(group==="cargo-detail")return divider.test(r.component_id);
  if(group==="cargo-seats"){
    if(rear.test(r.class))return true;
    if(/^jambs-lower-c-post-trim-/.test(r.component_id))return true;
    return r.class==="Cargo"&&!/cargo-(?:parcel-shelf|shelf-|seatback-top-valance|sill-catch|upper-cargo)/.test(r.component_id);
  }
  return false;
}

export function cargoPanel({s,src,view,meshes,choose,player,follow,adjust,save,part}){
  const enabled=!!src.channels.divider;
  for(const id of ["cabinCargo","motionCargo"])$(id).hidden=!enabled;
  if(!enabled)return null;
  const modes=document.querySelectorAll("button[data-cargo]");
  const control=$("cargoAngle"),drawing=$("cargoDrawing");
  const active=()=>s.tool==="cargo";
  const backs=["backrest-l","backrest-r"];
  let mode="installed";
  function frame(){
    if(!active())return;
    const board=mode==="divider",road=mode==="installed";
    // Fixed references keep the opening and raised board in view even as
    // the seat backs move. Keep the camera independent of playback.
    const targets=meshes().filter(m=>{
      const id=m.userData.record?.component_id||"";
      if(board)return /^(cargo-(load-floor|threshold|hatch-carpet-well))$/.test(id);
      if(road)return /^cargo-(?:side-liner|shelf-support|load-floor|threshold$|side-pocket-shelf)/.test(id);
      return /^(?:cargo-(?:side-liner|load-floor|threshold$)|rear-seats-bench-)/.test(id);
    });
    if(!targets.length)return;
    view.frame(board?[1,.72,.14]:road?[1,.288,.038]:[.89,1.18,1.35],"persp",targets,board?.81:road?.82:.78);
  }
  function read(job){
    if(!active())return;
    const expected=k=>(job?.goals[k]??s.channels[k])>0;
    const here=mode==="installed",focus=mode==="divider";
    for(const el of modes)el.setAttribute("aria-pressed",String(el.dataset.cargo===mode));
    const bound=src.channels.divider.max;
    control.max=bound;control.step=src.playback ? .1 : 1;control.value=s.channels.divider;
    text("cargoValue",control.value+"°");
    $("cargoPause").hidden=!job;
    text("cargoPause",job?.paused?"Resume":"Pause");
    $("cargoLift").hidden=!here;$("cargoFold").hidden=focus;
    $("cargoLift").parentElement.hidden=focus;
    text("cargoLift",expected("liftback")?"Close trunk":"Open trunk");
    text("cargoFold",backs.every(expected)?"Raise seats":"Fold seats");
    text("cargoFlip",expected("divider")?"Lower divider":"Lift divider");
    $("cargoFlip").disabled=here&&!s.channels.liftback;
    const note=here&&!s.channels.liftback?"Open the trunk to see the load floor.":
      focus?"Both straps fold into the shallow recess below the board.":
      mode==="cutaway"?"The parcel shelf and body are hidden. The front seats move clear before the backs fold.":
      "The glass, shelf and lift supports follow the lid. Choose Cutaway for a clear view of the seats.";
    if($("cargoNote").textContent!==note)text("cargoNote",note);
  }
  async function open(next,first=false){
    mode=next;
    const p=player();
    p.stop();
    if(first&&next==="installed"&&!s.channels.liftback)follow("liftback",p.target("liftback"));
    const ok=await choose(next==="installed"?"":next==="divider"?"cargo-detail":"cargo-seats");
    if(!ok||!active())return;
    read(p.active);frame();
  }
  function play(keys){
    if(!active())return;
    const p=player(),working=p.active?.goals||{};
    const extend=!keys.every(k=>(working[k]??s.channels[k])>0);
    if(extend&&keys===backs){
      follow("passage",0);
      for(const {seat,max} of src.fold_limits)if(s.channels[seat]>max)follow(seat,max);
    }
    p.run(p.ends(keys,extend),{source:"cargo",label:src.channels[keys[0]].title,
      duration:keys[0]==="liftback"?2380:keys===backs?1960:1620});
  }
  $("cargoLift").onclick=()=>play(["liftback"]);
  $("cargoFold").onclick=()=>play(backs);
  $("cargoFlip").onclick=()=>play(["divider"]);
  $("cargoPause").onclick=()=>player().pause();
  $("cargoParts").onclick=()=>part("cargo-grocery-divider");
  control.oninput=()=>adjust(+control.value);
  $("cargoFrame").onclick=frame;
  for(const b of modes)b.onclick=()=>open(b.dataset.cargo);
  for(const id of ["cabinCargo","motionCargo"])$(id).onclick=()=>open("installed",true);
  if(src.cargoWarning)text("cargoWarning",src.cargoWarning);
  $("cargoDXF").hidden=!src.cargo;
  if(src.cargo){
    drawing.onchange=()=>{
      const d=src.cargo[drawing.value];
      text("cargoCut",d.axis.toUpperCase()+" = "+d.station_mm+" mm. Exports the named pose regardless of the sliders.");
    };
    drawing.onchange();
    $("cargoSave").onclick=()=>{
      const d=src.cargo[drawing.value];
      save(new Blob([d.dxf],{type:"application/dxf"}),"p2-cargo-"+d.file);
    };
  }
  return {read,open,frame,stats:()=>active()?{mode,drawings:!!src.cargo}:null};
}
