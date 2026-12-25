import * as T from "three";
import {STLLoader} from "three/addons/loaders/STLLoader.js";
import {animate} from "animejs";
import {world} from "./geometry.js";
import {sectionPart} from "./pair-section.js";

// A removable test block. The path uses registered C++ STLs and the
// continuous contact report. The sample stays outside the vehicle export.
export function testBlock(stock,view,save,side){
  const $=id=>document.getElementById(id);
  const panel=$("phoneTest"),slider=$("phoneRange"),note=$("trialNote");
  const reduce=matchMedia("(prefers-reduced-motion: reduce)");
  const bytes=b64=>Uint8Array.from(atob(b64),c=>c.charCodeAt(0));
  const shapes=new Map();
  const mat=new T.MeshStandardMaterial({color:0x426783,metalness:.48,roughness:.32});
  const mesh=new T.Mesh(shape(stock.installed),mat);
  mesh.name="Phone test block";mesh.raycast=()=>{};
  let spec=stock,path,travel,event,limit=100,progress=0,tween=null,goal=100,zoomed=false;
  const split=62;
  function shape(data){
    if(!shapes.has(data)){
      const g=new STLLoader().parse(bytes(data).buffer);
      g.rotateX(-Math.PI/2);g.scale(.001,.001,.001);g.computeVertexNormals();g.computeBoundingBox();
      shapes.set(data,g);
    }
    return shapes.get(data);
  }

  // Frame the endpoints of each straight leg, including the approach
  // beyond the dial. Preserve manual orbit and zoom during the slide.
  const envelope=[stock,stock.large].filter(Boolean).flatMap(s=>{
    const geometry=shape(s.installed),points=s.path_mm.map(world);
    return points.map(p=>({geometry,matrix:new T.Matrix4().makeTranslation(p.clone().sub(points[2]))}));
  });
  const cuts=new Map();
  let visibleCut=null;
  function leaveSection(){
    if(!zoomed)return;
    zoomed=false;
    if(visibleCut){
      for(const part of visibleCut)part.removeFromParent();
      visibleCut=null;
      view.accent([],1);
    }
    $("trialCut").hidden=true;
    $("trialLocate").textContent=event.contact?"Show contact":"Show gap";
    witness(false);
  }
  function section(){
    const cut=event.cut;
    if(!cut)return;
    if(!cuts.has(cut))cuts.set(cut,[
      sectionPart(cut,"block",event.contact?0xce662d:0x406e88),
      sectionPart(cut,"component",0x202d36)
    ]);
    visibleCut=cuts.get(cut);
    for(const part of visibleCut)view.model.add(part);
    const [nx,ny]=cut.normal;
    if(Math.abs(nx)>.00001)view.frame([-nx,0,ny],"ortho",visibleCut,.82);
    view.accent(visibleCut,.095);
    $("trialCut").hidden=false;
    $("cutLabel").textContent=event.hit.component+" · section";
    $("trialLocate").textContent="Back to tray";
  }
  $("cutFile").onclick=()=>{
    const cut=event?.cut;
    if(cut)save(new Blob([bytes(cut.dxf)],{type:"application/dxf"}),"tray-"+(spec===stock?"148":"163")+"-"+cut.file);
  };

  function eventFor(s){
    if(!s.moves?.[0]?.critical_pair)return null;
    const {moves,first_stop:stop}=s;
    const i=stop?.move??(moves[0].critical_pair.minimum_material_gap_mm<=moves[1].critical_pair.minimum_material_gap_mm?0:1);
    const hit=moves[i].critical_pair;
    const position=i?split+(100-split)*hit.fraction:split*hit.fraction;
    return {hit,position,contact:!!stop,at:world(hit.on_component_mm),cut:moves[i].section};
  }
  function choose(s){
    stop();
    if(zoomed)side();
    spec=s;path=spec.path_mm.map(world);travel=path[1].distanceTo(path[2])*1000;
    event=eventFor(spec);goal=limit=event?.contact?event.position:100;
    $("trialPitch").textContent="Trial pitch · "+spec.pitch_down_deg+"° down";
    $("phoneDimensions").textContent=spec.size_mm.join(" × ")+" mm";
    $("phoneSizes").hidden=!stock.large;
    $("phoneSmall").setAttribute("aria-pressed",String(spec===stock));
    $("phoneLarge").setAttribute("aria-pressed",String(spec!==stock));
    $("trialResult").hidden=!event;
    if(event){
      $("trialResult").dataset.hit=String(event.contact);
      $("trialLocate").textContent=event.contact?"Show contact":"Show gap";
      const h=event.hit;
      note.textContent=event.contact?"Stops at "+h.component.toLowerCase()+" · "+h.distance_along_path_mm.toFixed(2)+" mm into slide":
        "Closest model gap · "+h.minimum_material_gap_mm.toFixed(2)+" mm";
    }
    position(0);
  }
  function witness(show,zoom=false){
    $("locator").dataset.phone=String(show);
    view.witness(show?event.at:null,zoom ? (visibleCut ? .019 : .052) : null);
  }
  function position(x){
    progress=Math.min(x,limit);x=progress;
    slider.value=Math.round(x);
    const atStop=!!event?.contact&&x===limit;
    if(x>0){
      if(!mesh.parent)view.model.add(mesh);
      const leg=x<=split?0:1;
      const t=leg===0?x/split:(x-split)/(100-split);
      const start=spec.moves?.[leg]?.start;
      mesh.geometry=shape(start||spec.installed);
      mesh.position.lerpVectors(path[leg],path[leg+1],t).sub(start?path[leg]:path[2]);
      mesh.updateMatrixWorld();
    }else mesh.removeFromParent();
    mat.color.set(atStop?0xab511e:0x426783);
    const measure=x===0?"Removed":atStop?"At contact":x<split?(goal?"Lowering":"Lifting"):
      (travel*(x-split)/(100-split)).toFixed(1)+" mm forward";
    $("phoneTravel").textContent=measure;slider.setAttribute("aria-valuetext",measure);
    $("phoneMove").textContent=tween?"Pause":x>=limit?"Remove block":x>0?"Continue":"Slide block in";
    $("phoneClear").disabled=!x&&!tween;
    witness(!!event&&Math.abs(x-event.position)<1e-8&&!tween);
    view.draw();
  }
  function stop(){if(tween){tween.cancel();tween=null;}}
  function play(){
    if(tween){stop();position(progress);return;}
    if(progress===limit||progress===0)goal=limit-progress;
    if(zoomed)side();
    if(reduce.matches)return position(goal);
    const obj={value:progress};
    tween=animate(obj,{value:goal,duration:Math.max(190,Math.abs(goal-progress)*(goal?20:12)),ease:"inOutSine",
      onUpdate:()=>{view.rapid();position(obj.value);},
      onComplete:()=>{tween=null;position(goal);}});
    position(progress);
  }
  slider.oninput=()=>{stop();if(zoomed)side();goal=+slider.value<progress?0:limit;position(+slider.value);};
  $("phoneMove").onclick=play;
  $("phoneSmall").onclick=()=>choose(stock);
  $("phoneLarge").onclick=()=>choose(stock.large);
  $("phoneClear").onclick=()=>{stop();if(zoomed)side();position(0);};
  $("trialLocate").onclick=()=>{
    if(!event)return;
    if(zoomed){side();return;}
    stop();side();zoomed=true;goal=limit;position(event.position);section();witness(true,true);
  };
  $("phoneDownload").onclick=()=>save(new Blob([bytes(spec.print)],{type:"model/3mf"}),
    spec===stock?"phone-test-block-mm.3mf":"phone-test-block-large-mm.3mf");
  reduce.addEventListener("change",()=>{if(reduce.matches&&tween){stop();position(goal);}});
  window.addEventListener("pagehide",stop);
  function hide(){
    if(!panel.hidden||progress){stop();leaveSection();position(0);panel.hidden=true;}
  }
  return {
    hide,leaveSection,envelope,get sample(){return mesh;},
    show(){hide();panel.hidden=false;choose(stock);},
    stats(){return {shown:!panel.hidden,position:progress,playing:!!tween,goal,limit,
      size:spec.size_mm,cut:!!visibleCut,contact:!!event?.contact&&limit===progress,
      witness:event?.hit.on_component_mm,
      delta:mesh.parent?path[progress<=split?0:1].clone()
        .lerp(path[progress<=split?1:2],progress<=split?progress/split:(progress-split)/(100-split))
        .sub(path[2]).toArray():null};}
  };
}
