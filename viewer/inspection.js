// Parse only the single installed candidate written by p2 clearance.
// The browser never loads URLs, material graphs, embedded resources,
// animations or other scene nodes from a user-supplied report.
import * as T from "three";
import {world} from "./geometry.js";

const require=(ok,text="Expected a P2 inspection.glb with a single candidate.")=>{
  if(!ok)throw Error(text);
};
const bounded=(value,max)=>Number.isFinite(value)&&Math.abs(value)<max;
const vector=(a,n=3,max=30000)=>Array.isArray(a)&&a.length===n&&a.every(v=>bounded(v,max));

function matrix(t){
  require(vector(t?.mm)&&vector(t?.q,4,1.01)&&Math.abs(Math.hypot(...t.q)-1)<1e-6,"Invalid rigid transform.");
  const [x,y,z,w]=t.q;
  return new T.Matrix4().makeRotationFromQuaternion(new T.Quaternion(x,z,-y,w)).setPosition(world(t.mm));
}

export function inspection(buffer,src){
  const data=new DataView(buffer);
  const u=i=>data.getUint32(i,true);
  require(buffer.byteLength>=40&&u(0)===0x46546c67&&u(4)===2&&u(8)===buffer.byteLength&&u(16)===0x4e4f534a);
  const head=u(12)+20,base=head+8;
  require(head%4===0&&base<=buffer.byteLength&&head<2048*1024&&u(head+4)===0x004e4942&&base+u(head)===buffer.byteLength);
  const glb=JSON.parse(new TextDecoder("utf-8",{fatal:true}).decode(new Uint8Array(buffer,20,head-20)));
  const info=glb.extras?.p2_inspection;
  require(info?.version===1&&info.fit_verified===false&&info.units==="mm"&&info.axes==="+X rearward, +Y vehicle right, +Z up"&&glb.extras.units==="metre");
  require(Number.isInteger(src.inventory)&&info.catalogue_crc32===src.inventory&&info.wheel===src.selected,
          "This check uses another vehicle export. Use the inspector from its original bundle.");
  const records=[...src.layers.exterior,...src.layers.cabin,...src.layers[src.selected]];
  const pair=info.critical;
  const part=records.find(r=>r.component_id===pair?.component_id);
  require(info.component_count===records.filter(r=>!r.shared_owner).length&&part&&!part.shared_owner&&part.motion_track===pair.motion_track,
          "The critical component does not match the vehicle.");
  require(["overlap","contact","separate"].includes(pair.state)&&vector(pair.on_candidate_mm)&&vector(pair.on_component_mm));
  require(bounded(pair.material_gap_mm,30000)&&pair.material_gap_mm>=0&&bounded(pair.common_volume_mm3,1e13)&&pair.common_volume_mm3>=0);
  require(typeof info.file==="string"&&info.file.length<=512&&Number.isSafeInteger(info.samples)&&info.samples>0);
  require(info.sweep===""||Object.hasOwn(src.channels,info.sweep));
  if(info.guard){
    require(["above_margin","within_margin","unresolved"].includes(info.guard.status)&&info.guard.fit_verified===false&&
            bounded(info.guard.requested_gap_mm,10001)&&info.guard.requested_gap_mm>=0);
  }
  if(info.guard?.status==="above_margin"){
    const bound=info.guard.minimum_gap_lower_bound_mm;
    require(bounded(bound,30000)&&bound>info.guard.requested_gap_mm&&bound<=pair.material_gap_mm);
  }
  if(info.section){
    const cut=info.section;
    require(cut.component_id===pair.component_id&&vector(cut.normal)&&vector(cut.horizontal)&&bounded(cut.station_mm,30000));
    const u=new T.Vector3(...cut.horizontal),n=new T.Vector3(...cut.normal);
    require(Math.abs(u.length()-1)<1e-8&&Math.abs(n.length()-1)<1e-8&&Math.abs(u.z)+Math.abs(n.z)<1e-8&&
        Math.abs(u.x*n.y-u.y*n.x-1)<1e-8,"Invalid section frame.");
    let remaining=9000;
    for(const [key,site] of [["block",pair.on_candidate_mm],["component",pair.on_component_mm],["shared",null]]){
      const contours=cut[key];
      require(Array.isArray(contours)&&contours.length<=3000&&(!site||contours.length));
      for(const loop of contours){
        require(Array.isArray(loop)&&loop.length>=3&&loop.length<=remaining&&loop.every(p=>vector(p,2,50000)));
        remaining-=loop.length;
      }
      if(!site)continue;
      const v=new T.Vector3(...site);
      require(Math.abs(n.dot(v)-cut.station_mm)<1.e-5);
      const a=u.dot(v),b=v.z;
      let d=Infinity;
      for(const loop of contours){
        let [x,y]=loop.at(-1);
        for(const [p,q] of loop){
          const dx=p-x,dy=q-y;
          const t=T.MathUtils.clamp(((a-x)*dx+(b-y)*dy)/(dx*dx+dy*dy||1),0,1);
          d=Math.min(d,Math.hypot(a-x-dx*t,b-y-dy*t));
          x=p;y=q;
        }
      }
      require(d<1.e-5,"Section misses a reported point.");
    }
  }
  const frame=key=>{
    const f=info[key];
    require(f?.settings&&f.transforms);
    const poses=Object.create(null);
    for(const track of Object.keys(src.tracks))poses[track]=matrix(f.transforms[track]);
    for(const [name,val] of Object.entries(f.settings)){
      require(Object.hasOwn(src.channels,name)&&Number.isFinite(val)&&val>=0&&val<=src.channels[name].max);
    }
    if(info.sweep)require(Object.hasOwn(f.settings,info.sweep));
    return {poses,matrix:matrix(f.candidate),value:f.settings[info.sweep]};
  };
  const frames={review:frame("review")};
  if(info.sweep){frames.start=frame("start");frames.end=frame("end");}
  require(glb.buffers?.length===1&&!glb.buffers[0].uri&&glb.buffers[0].byteLength===u(head)&&glb.meshes?.length===1);
  const list=glb.meshes[0].primitives;
  require(list?.length===1&&(list[0].mode??4)===4);
  const p=list[0],seen=[];
  function array(i,type,size){
    require(Number.isSafeInteger(i));
    const a=glb.accessors[i];
    require(Number.isSafeInteger(a?.bufferView)&&a.count>0&&Number.isSafeInteger(a.count)&&
            a.componentType===(size===1?5125:5126)&&a.type===(size===1?"SCALAR":"VEC3")&&!a.sparse&&!a.byteOffset);
    const b=glb.bufferViews[a.bufferView];
    require(b?.buffer===0&&!b.byteStride&&Number.isSafeInteger(b.byteOffset)&&b.byteOffset>=0&&b.byteOffset%4===0&&
            b.byteLength===a.count*size*4&&b.byteOffset+b.byteLength<=u(head));
    const start=base+b.byteOffset,end=start+b.byteLength;
    require(seen.every(([a,b])=>start>=b||end<=a));
    seen.push([start,end]);
    const values=new type(buffer,start,a.count*size);
    return new T.BufferAttribute(values,size);
  }
  const pos=array(p.attributes.POSITION,Float32Array,3);
  const normals=array(p.attributes.NORMAL,Float32Array,3);
  const idx=array(p.indices,Uint32Array,1);
  require(pos.count===normals.count&&idx.count%3===0);
  for(const k of idx.array)require(k<pos.count);
  for(const n of pos.array)require(bounded(n,12));
  for(const n of normals.array)require(bounded(n,1.1));
  const geo=new T.BufferGeometry();
  geo.setAttribute("position",pos);geo.setAttribute("normal",normals);geo.setIndex(idx);
  geo.computeBoundingBox();geo.computeBoundingSphere();
  const between=info.guard?.witness?.origin==="between samples";
  const label=info.sweep?src.channels[info.sweep].title:"Installed check";
  const unit=src.channels[info.sweep]?.unit==="deg"?"°":"%";
  let outcome;
  if(info.guard?.status==="unresolved")outcome="Some intervals are unresolved.";
  else if(info.guard?.status==="above_margin"){
    const floor=Math.floor(info.guard.minimum_gap_lower_bound_mm*10000)/10000;
    outcome=(floor?"At least "+floor:"More than 0")+" mm throughout the model motion.";
  }
  else if(between)outcome="Between the "+info.samples+" sampled poses.";
  else if(info.guard)outcome="At or within the requested margin.";
  else outcome=info.sweep?"Sampled poses only.":"One model pose.";
  const value=pair.state==="overlap"?pair.common_volume_mm3.toLocaleString("en-US",{maximumFractionDigits:4})+" mm³ overlap":
                  pair.state==="contact"?"Contact":+pair.material_gap_mm.toFixed(4)+" mm gap";
  const position=info.sweep?(+frames.review.value.toFixed(6))+unit:"";
  const summary=[label,position,label===part.component?"":part.component].filter(Boolean).join(" · ");
  const pointValue=info.sweep&&pair.state==="separate"?value+" at this pose":value;
  return {geo,id:part.component_id,frames,info,summary,value:pointValue,outcome,between,unit,
    site:world(pair.on_candidate_mm),reference:world(pair.on_component_mm)};
}
