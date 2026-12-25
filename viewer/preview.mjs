// Build-time only. Derive an orbitable view from the existing immutable triangle
// streams. Never use this representation for export, sectioning or measurement.
import {MeshoptSimplifier as simplify} from "three/addons/libs/meshopt_simplifier.module.js";
import {createHash} from "node:crypto";
import {gzipSync,gunzipSync} from "node:zlib";
import assert from "node:assert/strict";
import {decodeGeometry} from "./geometry.js";

const exterior=new Set(["Panels","Front bumper","Rear bumper","Markings","Door frames",
  "Side glass","Door trim","Closure trim","Roof hardware","Cladding","Greenhouse",
  "Glazing seals","Cowl hardware","Tail lamps","Body","Mirrors","Handles","Badges",
  "Headlights","SmartZone"]);
function include(layer,r){
  const span=Math.max(...r.max.map((x,i)=>x-r.min[i]));
  if(layer==="cabin")return r.max[1]>.79&&span>.085;
  if(layer==="exterior"){
    if(r.class==="Wheel wells")return span>.25;
    if(r.class==="Aperture supports")return /pillar|arch|sill|jamb/i.test(r.component)&&span>.35;
    return exterior.has(r.class);
  }
  return span>.055;
}

export async function buildPreview(src,read){
  await simplify.ready;
  const ranges={},chunks=[];
  let offset=0,triangles=0;
  for(const layer of ["exterior","cabin",src.selected])for(const r of src.layers[layer]){
    if(!include(layer,r)||ranges[r.blob])continue;
    const geo=decodeGeometry(r,gunzipSync(read(r.blob)));
    const {position,normal,color,uv}=geo.attributes;
    const wheel=r.role==="tyre"||r.role==="rim";
    const bright=["Headlights","Tail lamps","Front bumper","Markings","SmartZone"].includes(r.class);
    const ratio=wheel ? .17 : bright ? .12 : ["Panels","Greenhouse"].includes(r.class) ? .085 : .04;
    const target=Math.min(r.i,Math.max(120,3*Math.floor(r.i*ratio/3)));
    const [indices]=simplify.simplifyWithAttributes(geo.index.array,position.array,3,
      normal.array,3,[.002,.002,.002],null,target,wheel||bright ? .0012 : .004,["Permissive","ErrorAbsolute"]);
    // Local vertex remap keeps original split normals, UVs and baked shading.
    const [remap,count]=simplify.compactMesh(indices);
    assert(count>0&&count<=65535&&indices.length%3===0,r.component_id);
    const pos=new Uint16Array(count*3),norm=new Int8Array(count*3);
    const colors=new Uint8Array(color?count*4:0),tex=new Float32Array(uv?count*2:0);
    for(let a=0;a<remap.length;a++){
      const b=remap[a];if(b===0xffffffff)continue;
      assert(b<count);
      for(let k=0;k<3;k++){
        const t=(position.array[3*a+k]-r.min[k])/(r.max[k]-r.min[k]||1);
        pos[3*b+k]=Math.round(Math.min(1,Math.max(0,t))*65535);
        norm[3*b+k]=Math.round(normal.array[3*a+k]*127);
      }
      if(color)colors.set(color.array.subarray(4*a,4*a+4),4*b);
      if(uv)tex.set(uv.array.subarray(2*a,2*a+2),2*b);
    }
    ranges[r.blob]=[offset,count,indices.length];
    triangles+=indices.length/3;
    for(const field of [tex,pos,new Uint16Array(indices),norm,colors]){
      chunks.push(Buffer.from(field.buffer));offset+=field.byteLength;
    }
    const pad=(4-offset%4)%4;
    chunks.push(Buffer.alloc(pad));offset+=pad;
  }
  const bytes=gzipSync(Buffer.concat(chunks),{level:6});
  const hash=createHash("sha256").update(bytes).digest("hex");
  console.log("Preview",Object.keys(ranges).length,"meshes",triangles,"triangles",bytes.length,"bytes");
  return {bytes,index:{hash,ranges}};
}
