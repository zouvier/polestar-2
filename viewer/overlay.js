import * as T from "three";
import { unpack } from "./geometry.js";
import { inspection } from "./inspection.js";

// Read only binary triangle positions. No server, embedded scripts, external
// references, network parsing, automatic scaling or automatic registration.
function stlGeometry(buffer,frame){
  const stream=new DataView(buffer);
  if(buffer.byteLength<84) throw new Error("This file is too short for a binary STL.");
  const faces=stream.getUint32(80,true);
  if(!faces||84+faces*50!==buffer.byteLength)throw new Error("Choose a binary STL in millimeters. ASCII STL is unsupported.");
  const positions=new Float32Array(faces*9);
  let k=0;
  const v=new T.Vector3();
  const axes=frame?new T.Matrix4().makeBasis(...["x","y","z"].map(axis=>new T.Vector3(...frame[axis])))
        .setPosition(...frame.origin_mm):null;
  for(let i=0;i<faces;i++)for(let j=0;j<3;j++){
    const pos=84+50*i+12+12*j;
    v.set(stream.getFloat32(pos,true),stream.getFloat32(pos+4,true),stream.getFloat32(pos+8,true));
    if(axes)v.applyMatrix4(axes);
    if(!(Math.hypot(v.x-2303,v.y,v.z-735)<5000))throw new Error("STL position outside the car area. Check units and registration.");
    positions[k++]=v.x*.001;positions[k++]=v.z*.001;positions[k++]=-v.y*.001;
  }
  const geometry=new T.BufferGeometry();
  geometry.setAttribute("position",new T.BufferAttribute(positions,3));
  geometry.computeBoundingBox();geometry.computeVertexNormals();
  const size=geometry.boundingBox.getSize(new T.Vector3());
  if(size.length()<.0001)throw new Error("Check the units of this STL. Geometry is too small.");
  return geometry;
}


export function overlays(src,change,paint,save){
  const gauges=src.gauges;
  const $=id=>document.getElementById(id);
  const picker=$("stlInput"),options=$("overlaySelect"),error=$("overlayError");
  const material=new T.MeshStandardMaterial({color:0xffa319,emissive:0x5e2700,
    roughness:.37,metalness:.12,side:T.DoubleSide});
  const mateMaterial=material.clone();
  mateMaterial.color.set(0x498fa6);mateMaterial.emissive.set(0x071c21);
  const choices=new Map();
  function spacing(){
    if(!selected?.positive)return;
    const mm=+$("separation").value;
    const [x,y,z]=selected.positive.frame.z;
    selected.mate.position.set(x,z,-y).multiplyScalar(mm/1000);
    selected.mate.updateMatrix();
    $("gapValue").value=mm+" mm";
    $("mate").disabled=mm===0;
    $("apart").disabled=mm===96;
  }
  $("separation").oninput=()=>{spacing();paint();};
  $("sampleFade").oninput=()=>paint();
  for(const [id,value] of [["mate",0],["apart",96]]){
    $(id).onclick=()=>{$("separation").value=value;spacing();change(true);};
  }
  for(const side of ["positive","negative"]){
    $(side).onclick=async()=>{
      const g=selected;
      if(!g?.positive)return;
      try{
        const bytes=await unpack(g[side].print);
        save(new Blob([bytes],{type:"model/3mf"}),g.source+"-"+side+".3mf");
      }catch(e){error.textContent=e.message;error.hidden=false;}
    };
  }
  let selected=null,job=0,phase="review";
  function showSnapshot(key){
    const study=selected.study;
    phase=key;
    const pose=study.frames[key];
    selected.mesh.matrixAutoUpdate=false;
    selected.mesh.matrix.copy(pose.matrix);
    selected.mesh.matrixWorldNeedsUpdate=true;
    const atReview=key==="review";
    $("pairValue").textContent=atReview?study.value:(key==="start"?"Start":"End")+" · "+pose.value+study.unit;
    $("pairAt").textContent=atReview?study.summary:src.channels[study.info.sweep].title;
    $("pairNote").textContent=atReview?study.outcome:"Tap Review to see the critical pair.";
    $("pairFrames").hidden=!study.info.sweep;
    $("inspectPoint").textContent=study.info.section?"See section":"Inspect point";
    $("inspectPoint").setAttribute("aria-label",$("inspectPoint").textContent);
    for(const b of $("pairFrames").children)b.setAttribute("aria-pressed",String(b.dataset.snapshot===key));
  }
  $("pairDXF").onclick=()=>{
    if(!selected?.dxf||$("pairCut").hidden)return;
    const bytes=Uint8Array.from(atob(selected.dxf),c=>c.charCodeAt(0));
    save(new Blob([bytes],{type:"application/dxf"}),"door-intersection.dxf");
  };
  $("checkFade").oninput=()=>paint();
  for(const b of $("pairFrames").children)b.onclick=()=>{
    if(!selected?.study)return;
    showSnapshot(b.dataset.snapshot);change("pair");
  };
  $("inspectPoint").onclick=()=>{
    $("contextLayer").value="contact";
    showSnapshot("review");change("point");
  };
  $("inspectPair").onclick=()=>{$("contextLayer").value="contact";change("pair");};
  function addStudy(item,buffer){
    const study=inspection(buffer,src);
    item.id=study.id;item.study=study;
    item.description=(item.name==="sweep"?"1 mm test block in the door path. Both endpoints miss it.":study.info.file+" · "+study.info.wheel)+
      " Model check only. Physical fit is unverified.";
    return add(item,study.geo);
  }
  function select(item){
    selected=item;
    $("samples").hidden=!item?.positive;
    $("inspection").hidden=!item?.study;
    if(item?.study){
      $("contextLayer").value="contact";$("checkFade").value=48;
      showSnapshot("review");
    }
    spacing();
    options.value=item?.name||"";
    error.hidden=true;
    $("comparePanel").dataset.overlay=options.value;
    $("overlayDescription").textContent=item?.description||"Open a registered binary STL to compare it with this model.";
    for(const id of ["framePart","locate","showThrough","opacity"])$(id).disabled=!item;
    const context=$("contextLayer");
    context.querySelector('[value="contact"]').disabled=!item?.id;
    context.querySelector('[value="none"]').disabled=!item;
    if(!item?.id&&context.value==="contact"||!item&&context.value==="none")context.value="car";
    return change(item?.study?"pair":true);
  }
  function appearance(){
    for(const m of [material,mateMaterial]){
      m.depthTest=!$("showThrough").checked;
      m.opacity=Number($("opacity").value)/100;
      m.depthWrite=m.depthTest&&m.opacity===1;
      m.transparent=!m.depthWrite;
      m.needsUpdate=true;
    }
    change(false);
  }
  function add(item,geo){
    const mesh=new T.Mesh(geo,material);
    mesh.renderOrder=50;
    mesh.name=item.label;
    choices.get(item.name)?.mesh?.geometry.dispose();
    item.mesh=mesh;
    choices.set(item.name,item);
    return item;
  }
  async function choose(){
    const key=options.value, token=++job;
    const g=choices.get(key);
    if(g&&!g.mesh){
      try{
        const [main,mate]=await Promise.all(g.positive?[unpack(g.positive.blob),unpack(g.negative.blob)]:[unpack(g.blob)]);
        if(token!==job)return;
        if(g.check){addStudy(g,main.buffer);return select(g);}
        const geometry=stlGeometry(main.buffer,g.positive?.frame||g.frame);
        if(mate){
          g.mate=new T.Mesh(stlGeometry(mate.buffer,g.negative.frame),mateMaterial);
          g.mate.name=g.name+"-negative";g.mate.renderOrder=51;
          const [x,y,z]=g.positive.frame.z;
          g.mate.userData.frameLimits=[0,+$("separation").max].map(mm=>({
            geometry:g.mate.geometry,matrix:new T.Matrix4().makeTranslation(x*mm*.001,z*mm*.001,-y*mm*.001)
          }));
        }
        add(g,geometry);
      }catch(e){
        options.value=selected?.name||"";error.textContent="Overlay unavailable. "+e.message;error.hidden=false;
        return;
      }
    }
    if(job===token)return select(g);
  }
  for(const g of gauges){
    g.label=g.view==="top"?"Hood contour gauge":"Right door contour gauge";
    g.description="Reconstructed "+g.id+" · X "+g.x+" mm · "+(g.view==="top"?"Y":"Z")+" "+g.start+" to "+g.end+" mm";
    if(g.positive){
      g.label=(g.view==="top"?"Hood":"Right door")+" · 1:1 sample pair";
      g.description=g.spans.join(" × ")+" mm · "+g.height.toFixed(2)+" mm thick together. The amber positive repeats the modeled skin. The blue negative fits over it with no allowance. Print separately at 100%, curved faces up. One dot marks the positive, two the negative. For bench use only.";
    }
    if(g.check)g.label="Door sweep · 1 mm obstacle";
    options.add(new Option(g.label,g.name));
    choices.set(g.name,g);
  }
  if(!gauges.length)options.add(new Option("No gauge bundled",""));
  options.onchange=choose;
  $("showThrough").onchange=appearance;
  $("opacity").oninput=appearance;
  $("contextLayer").onchange=()=>change(selected?.study?"pair":true);
  $("importCheck").onclick=()=>$("checkInput").click();
  $("checkInput").onchange=async()=>{
    const field=$("checkInput"),file=field.files[0];
    if(!file)return;
    field.value="";
    const token=++job;
    try{
      if(file.size>128*1024*1024)throw Error("Preview up to 128 MiB per check.");
      const buffer=await file.arrayBuffer();
      if(token!==job)return;
      const item=addStudy({name:"local-check",label:file.name},buffer);
      const opt=options.querySelector('[value="local-check"]');
      if(opt)opt.textContent=file.name;else options.add(new Option(file.name,"local-check"));
      select(item);
    }catch(e){
      if(token!==job)return;
      options.value=selected?.name||"";
      error.textContent=e.message;error.hidden=false;
    }
  };
  $("importStl").onclick=()=>picker.click();
  picker.onchange=async()=>{
    const file=picker.files[0];
    if(!file)return;
    const token=++job;
    picker.value="";
    try{
      if(file.size>128*1024*1024)throw Error("Preview up to 128 MiB per binary STL.");
      const buffer=await file.arrayBuffer();
      if(token!==job)return;
      const geo=stlGeometry(buffer);
      const s=geo.boundingBox.getSize(new T.Vector3());
      const spans=[s.x,s.z,s.y].map(n=>Number((1000*n).toFixed(2))).join(" × ");
      const opt=options.querySelector('[value="local"]');
      if(opt)opt.textContent=file.name;else options.add(new Option(file.name,"local"));
      const item=add({name:"local",label:file.name,description:"Local STL · X × Y × Z · "+spans+" mm"},geo);
      select(item);
    }catch(e){
      if(token!==job)return;
      options.value=selected?.name||"";
      error.textContent=e.message;error.hidden=false;
    }
  };
  return {
    get selected(){return selected;},
    get meshes(){return !selected?[]:selected.mate?[selected.mesh,selected.mate]:[selected.mesh];},
    get strength(){return selected?.study?+$("checkFade").value/100:selected?.positive?+$("sampleFade").value/100:1;},
    get state(){return selected?.study?phase:null;},
    get poses(){return selected?.study?.frames[phase].poses;},
    get point(){
      const g=selected;
      if(!g?.study)return null;
      return phase==="review"?g.study.site:g.mesh.geometry.boundingBox.getCenter(new T.Vector3()).applyMatrix4(g.mesh.matrix);
    },
    has(name){return choices.has(name);},
    async show(name){
      options.value=name;$("contextLayer").value="contact";
      $("separation").value=96;$("sampleFade").value=22;
      await choose();
    },
    get context(){return $("contextLayer").value;},
    init:choose,
    direction(whole=false){
      if(selected?.study){
        const {x,y,z}=this.point;
        const radius=Math.hypot(x-2.303,z);
        if(selected.study.info.sweep==="front-door-l")return whole?[-.8,.52,1.6]:[.64,.38,1.1];
        return [x-2.303+.2,(y-.5)*1.6+.13,Math.abs(z)<.18?.42:z*(radius>1.1?1.1:2.2)];
      }
      if(!whole&&selected?.positive)return selected.view==="top"?[1.08,.57,.39]:[1,.34,-.54];
      const source=selected?.source||selected?.name;
      if(whole&&source==="hood-right")return [-.86,1.5,-.55];
      if(whole&&source==="door-right")return [-.52,.3,-1.6];
      if(selected?.name==="hood-right")return [1,.68,-.51];
      if(selected?.name==="door-right")return [1,.21,-.76];
      if(!selected)return [-6,2.55,7.42];
      const c=selected.mesh.geometry.boundingBox.getCenter(new T.Vector3());
      return [(c.x-2.303)*.9+.3,c.y-.35,Math.abs(c.z)<.15?.56:c.z*1.6];
    }
  };
}
