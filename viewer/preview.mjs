// Build-time only. Derive an orbitable view from the existing immutable triangle
// streams. Never use this representation for export, sectioning or measurement.
import {MeshoptSimplifier as simplify} from "three/addons/libs/meshopt_simplifier.module.js";
import {createHash} from "node:crypto";
import {gzipSync,gunzipSync} from "node:zlib";
import assert from "node:assert/strict";
import {packIndices,unpackIndices} from "./preview-indices.js";
import {decodeGeometry} from "./geometry.js";

const exterior=new Set(["Panels","Front bumper","Rear bumper","Markings","Door frames",
  "Side glass","Door trim","Closure trim","Roof hardware","Cladding","Greenhouse",
  "Glazing seals","Cowl hardware","Tail lamps","Body","Mirrors","Handles","Badges",
  "Headlights","SmartZone"]);
function include(layer,r){
  const span=Math.max(...r.max.map((x,i)=>x-r.min[i]));
  if(layer==="cabin")return r.max[1]>.79&&span>.085;
  if(layer==="exterior"){
    // These back the grille openings and the silhouette below the sills.
    if(["end-supports-front-lower-crossmember","battery-battery-tray"].includes(r.component_id))return true;
    if(r.class==="Cooling")return ["cooling-front-heat-exchanger-core","cooling-radiator-inlet-chute",
      "cooling-front-heat-exchanger-frame"].includes(r.component_id);
    if(r.class==="Underbody")return r.role==="undertray";
    if(r.class==="Wheel wells")return span>.25;
    // The lower hinge posts are visible through the fender-to-door gaps.
    if(r.class==="Aperture supports")return /^hinge post [lr]$/i.test(r.component)
      || (/pillar|arch|sill|jamb/i.test(r.component)&&span>.35);
    return exterior.has(r.class);
  }
  return span>.055;
}

function packed(r,k,x){
  const t=(x-r.min[k])/(r.max[k]-r.min[k]||1);
  return Math.round(Math.min(1,Math.max(0,t))*65535);
}

// An edge collapse can leave a face pointing through the panel. Measure
// these faces against the authored normals on the grid actually displayed.
// Positions are metres. The accumulated area is in square millimetres.
function deviationArea(indices,p,n,marked){
  // When collecting vertices for a retry, include severe slopes too.
  // The dot uses three summed normals, so .9 is a mean cosine of .3.
  let area=0;
  for(let j=0;j<indices.length;j+=3){
    const a=3*indices[j],b=3*indices[j+1],c=3*indices[j+2];
    const ux=p[b]-p[a],uy=p[b+1]-p[a+1],uz=p[b+2]-p[a+2];
    const vx=p[c]-p[a],vy=p[c+1]-p[a+1],vz=p[c+2]-p[a+2];
    const x=uy*vz-uz*vy,y=uz*vx-ux*vz,z=ux*vy-uy*vx;
    const dot=x*(n[a]+n[b]+n[c])+y*(n[a+1]+n[b+1]+n[c+1])+z*(n[a+2]+n[b+2]+n[c+2]);
    if(dot<0||(marked&&dot<.9*Math.hypot(x,y,z))){
      area+=Math.hypot(x,y,z)*5e5;
      if(marked)marked[a/3]=marked[b/3]=marked[c/3]=1;
    }
  }
  return area;
}

function simplifyPart(r,geo){
  const {position,normal}=geo.attributes,id=r.component_id;
  // These tiny letters are modelled in relief. Collapsing their faces
  // mixes the ink and substrate, which makes the door label unreadable.
  if(r.class==="Markings"&&r.role==="decal")return geo.index.array.slice();
  const wheel=r.role==="tyre"||r.role==="rim";
  const bright=["Headlights","Tail lamps","Front bumper","SmartZone"].includes(r.class)
    || /^rear-bumper-apron-corner-carrier-[lr]$/.test(id);
  const panel=r.class==="Panels"||id==="cladding-lower-rear-valance",blade=/^cladding-(front|rear)-door-cladding-[lr]$/.test(id);
  const trim=blade||id==="cladding-lower-front-lip";
  // Keep the small star on each centre cap and the returns on the door blades.
  const ratio=/-centre-cap-[lr]$/.test(id) ? 1 : wheel ? .17 : trim ? .35 :
    id==="panels-front-bumper-cover" ? .15 : bright ? .12 : panel||r.class==="Greenhouse" ? .085 : .04;
  const target=Math.min(r.i,Math.max(120,3*Math.floor(r.i*ratio/3)));
  const grid=position.array.map((x,i)=>{
    const k=i%3;
    return r.min[k]+packed(r,k,x)/65535*(r.max[k]-r.min[k]);
  });
  const simplifyTo=(p,w,flags,locks=null)=>simplify.simplifyWithAttributes(geo.index.array,p,3,
    normal.array,3,[w,w,w],locks,target,wheel||bright ? .0012 : .004,[...flags,"ErrorAbsolute"])[0];
  // Preserve split normals, especially where a shallow lip rolls away.
  if(panel||trim){
    const flags=blade?[]:["Regularize"];
    let best=simplifyTo(grid,3,flags);
    // Preserve the original neighbors of each offending face on retry.
    const marked=new Uint8Array(position.count),locks=marked.slice(),source=geo.index.array;
    const normals=normal.array.map(v=>Math.round(127*v)/127);
    let error=deviationArea(best,grid,normals,marked);
    for(let pass=0;error>0&&pass<3;pass++){
      for(let i=0;i<source.length;i+=3){
        const a=source[i],b=source[i+1],c=source[i+2];
        if(marked[a]||marked[b]||marked[c])locks[a]=locks[b]=locks[c]=1;
      }
      marked.fill(0);
      const retry=simplifyTo(grid,3,flags,locks);
      const revised=deviationArea(retry,grid,normals,marked);
      if(revised<error){best=retry;error=revised;}
    }
    return best;
  }
  const fast=simplifyTo(position.array,.002,["Permissive"]);
  const error=deviationArea(fast,grid,normal.array);
  if(error<500)return fast;
  // Try preserving seams on thin parts. Bound the per-part increase to
  // keep large perforated pieces from dominating the initial download.
  const alt=simplifyTo(grid,.01,["Regularize"]);
  return alt.length<=fast.length+3*5500&&deviationArea(alt,grid,normal.array)<error ? alt : fast;
}

export async function buildPreview(src,read){
  await simplify.ready;
  const ranges={},chunks=[];
  let offset=0,triangles=0;
  for(const layer of ["exterior","cabin",src.selected])for(const r of src.layers[layer]){
    if(!include(layer,r)||ranges[r.blob])continue;
    const geo=decodeGeometry(r,gunzipSync(read(r.blob)));
    const {position,normal,color,uv}=geo.attributes;
    const indices=simplifyPart(r,geo);
    // Local vertex remap keeps original split normals, UVs and baked shading.
    const [remap,count]=simplify.compactMesh(indices);
    assert(count>0&&count<=65535&&indices.length%3===0,r.component_id);
    const pos=new Uint16Array(count*3),norm=new Int8Array(count*3);
    const colors=new Uint8Array(color?count*4:0),tex=new Float32Array(uv?count*2:0);
    for(let a=0;a<remap.length;a++){
      const b=remap[a];if(b===0xffffffff)continue;
      assert(b<count);
      for(let k=0;k<3;k++){
        pos[3*b+k]=packed(r,k,position.array[3*a+k]);
        norm[3*b+k]=Math.round(normal.array[3*a+k]*127);
      }
      if(color)colors.set(color.array.subarray(4*a,4*a+4),4*b);
      if(uv)tex.set(uv.array.subarray(2*a,2*a+2),2*b);
    }
    ranges[r.blob]=[offset,count,indices.length];
    triangles+=indices.length/3;
    const packedIndex=packIndices(indices),restored=unpackIndices(packedIndex);
    assert(indices.every((v,i)=>v<count&&v===restored[i]),r.component_id);
    for(const field of [tex,pos,packedIndex,norm,colors]){
      chunks.push(Buffer.from(field.buffer));offset+=field.byteLength;
    }
    const pad=(4-offset%4)%4;
    chunks.push(Buffer.alloc(pad));offset+=pad;
  }
  const bytes=gzipSync(Buffer.concat(chunks),{level:9});
  const hash=createHash("sha256").update(bytes).digest("hex");
  console.log("Preview",Object.keys(ranges).length,"meshes",triangles,"triangles",bytes.length,"bytes");
  return {bytes,index:{hash,ranges,indexEncoding:"delta16"}};
}
