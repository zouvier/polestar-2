// Build-time only. Derive an orbitable view from the existing immutable triangle
// streams. Never use this representation for export, sectioning or measurement.
import {MeshoptSimplifier as simplify} from "three/addons/libs/meshopt_simplifier.module.js";
import {createHash} from "node:crypto";
import {gzipSync,gunzipSync} from "node:zlib";
import assert from "node:assert/strict";
import {packIndices,unpackIndices} from "./preview-indices.js";
import {decodeGeometry} from "./geometry.js";
import {exposedCowl} from "./layers.js";

const exterior=new Set(["Panels","Front bumper","Rear bumper","Markings","Door frames",
  "Side glass","Door trim","Closure trim","Roof hardware","Cladding","Greenhouse",
  "Glazing seals","Cowl hardware","Tail lamps","Body","Mirrors","Handles","Badges",
  "Headlights","SmartZone"]);
const roofSeal="glazing-seals-plus-panoramic-glass-seal",leftPost="glazing-seals-a-pillar-applique-l";
const pocket=/^jambs-lamp-pocket-trim-[lr]$/,pressing="closure-structure-liftback-inner-pressing";
function include(layer,r){
  const span=Math.max(...r.max.map((x,i)=>x-r.min[i]));
  if(layer==="cabin")return r.max[1]>.79&&span>.085;
  if(layer==="exterior"){
    if(exposedCowl(r.component_id)||pocket.test(r.component_id)||r.component_id===pressing)return true;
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
function deviationArea(indices,p,n,marked,minCos=0){
  // When collecting vertices for a retry, include severe slopes too.
  // The dot uses three summed normals, so .9 is a mean cosine of .3.
  let area=0;
  for(let j=0;j<indices.length;j+=3){
    const a=3*indices[j],b=3*indices[j+1],c=3*indices[j+2];
    const ux=p[b]-p[a],uy=p[b+1]-p[a+1],uz=p[b+2]-p[a+2];
    const vx=p[c]-p[a],vy=p[c+1]-p[a+1],vz=p[c+2]-p[a+2];
    const x=uy*vz-uz*vy,y=uz*vx-ux*vz,z=ux*vy-uy*vx;
    const dot=x*(n[a]+n[b]+n[c])+y*(n[a+1]+n[b+1]+n[c+1])+z*(n[a+2]+n[b+2]+n[c+2]);
    if(minCos&&dot<=3*minCos*Math.hypot(x,y,z))return Infinity;
    if(dot<0||(marked&&dot<.9*Math.hypot(x,y,z))){
      area+=Math.hypot(x,y,z)*5e5;
      if(marked)marked[a/3]=marked[b/3]=marked[c/3]=1;
    }
  }
  return area;
}

// A very thin face can reverse on the display grid even before simplification.
// Swap the shared diagonal only if both new faces agree with the normals.
// Using exact indices leaves the hem, split normals and all attributes intact.
function fixSlivers(indices,p,n,minCos=0){
  for(let i=0;i<indices.length;i+=3){
    const face=indices.subarray(i,i+3);
    if(!deviationArea(face,p,n,null,minCos))continue;
    for(let k=0;k<indices.length;k++){
      const a=indices[k],m=face.indexOf(a),j=k-k%3;
      if(m<0||indices[j+(k+1)%3]!==face[(m+2)%3])continue;
      const b=face[(m+1)%3],c=face[(m+2)%3],d=indices[j+(k+2)%3];
      if(deviationArea([a,b,d,b,c,d],p,n,null,.3))continue;
      // Avoid duplicating an existing edge on a folded return.
      if(indices.some((v,t)=>v===b&&(indices[t-t%3+(t+1)%3]===d||indices[t-t%3+(t+2)%3]===d)))continue;
      face.set([a,b,d]);indices.set([b,c,d],j);
      break;
    }
  }
}

function simplifyPart(r,geo){
  const {position,normal}=geo.attributes,id=r.component_id;
  // These tiny letters are modelled in relief. Collapsing their faces
  // mixes the ink and substrate, which makes the door label unreadable.
  if(r.class==="Markings"&&r.role==="decal")return geo.index.array.slice();
  const seal=id==="glazing-seals-windscreen-seal",header=id==="panels-roof-leading-panel";
  const wheel=r.role==="tyre"||r.role==="rim";
  const bright=["Headlights","Tail lamps","Front bumper","SmartZone"].includes(r.class)
    || /^rear-bumper-apron-corner-carrier-[lr]$/.test(id);
  const panel=r.class==="Panels"||exposedCowl(id)||id==="cladding-lower-rear-valance",blade=/^cladding-(front|rear)-door-cladding-[lr]$/.test(id);
  const trim=blade||id==="cladding-lower-front-lip";
  const rearCut=/^panels-(rear-door|rear-quarter-and-roof-rail)-[lr]$/.test(id);
  // Keep the small star on each centre cap and the returns on the door blades.
  const ratio=id===pressing ? .005 : pocket.test(id) ? .004 :
    /-centre-cap-[lr]$/.test(id) ? 1 : wheel ? .17 : trim ? .35 :
    id==="panels-front-bumper-cover" ? .15 : bright ? .12 : rearCut ? .078 :
    panel||r.class==="Greenhouse" ? .085 : .04;
  const target=Math.min(r.i,Math.max(120,3*Math.floor(r.i*ratio/3)));
  const grid=position.array.map((x,i)=>{
    const k=i%3;
    return r.min[k]+packed(r,k,x)/65535*(r.max[k]-r.min[k]);
  });
  const simplifyTo=(p,w,flags,locks=null,budget=target)=>simplify.simplifyWithAttributes(geo.index.array,p,3,
    normal.array,3,Array.isArray(w)?w:[w,w,w],locks,budget,wheel||bright||seal ? .0012 : .004,[...flags,"ErrorAbsolute"])[0];
  // Preserve split normals, especially where a shallow lip rolls away.
  if(panel||trim||seal){
    // The windscreen bead needs long, narrow triangles along the lip.
    // Keep its section with a tighter error bound and split normals.
    const flags=blade||seal?[]:["Regularize"],weight=seal ? 2 : 3;
    const marked=new Uint8Array(position.count),locks=marked.slice(),source=geo.index.array;
    // Long triangles can bow out without reversing. Keep the outboard
    // skin beside both turns of the C cut, clear of its rolled hem (metres).
    if(rearCut)for(let a=0;a<grid.length;a+=3){
      const z=grid[a+1],upper=z>1.02&&z<1.10;
      // Keep the rear door's leading bow from flattening at the B pillar.
      if(z>.48&&z<.62&&grid[a]<2.39+.1*z&&grid[a+2]*normal.array[a+2]>.5)locks[a/3]=1;
      if(!upper&&!(z>.77&&z<.88))continue;
      const cut=upper ? 3.47-.5*(z-1.054) : 3.448+.23*(z-.82);
      const dx=Math.abs(grid[a]-cut);
      if(dx>(upper ? .003 : .006)&&dx<.022&&grid[a+2]*normal.array[a+2]>.5)locks[a/3]=1;
    }
    let best=simplifyTo(grid,weight,flags,rearCut?locks:null);
    // Preserve the original neighbors of each offending face on retry.
    const normals=normal.array.map(v=>Math.round(127*v)/127);
    // A thin roof fold can already turn over on the display grid.
    // Leave those vertices free to collapse during a retry.
    const unstable=header?new Uint8Array(position.count):null;
    if(unstable)deviationArea(source,grid,normals,unstable);
    let error=deviationArea(best,grid,normals,marked);
    for(let pass=0;error>0&&pass<3;pass++){
      for(let i=0;i<source.length;i+=3){
        const a=source[i],b=source[i+1],c=source[i+2];
        if(marked[a]||marked[b]||marked[c])locks[a]=locks[b]=locks[c]=1;
      }
      if(unstable)for(let i=0;i<locks.length;i++)if(unstable[i])locks[i]=0;
      marked.fill(0);
      const retry=simplifyTo(grid,weight,flags,locks);
      const revised=deviationArea(retry,grid,normals,marked);
      if(revised<error){best=retry;error=revised;}
    }
    if(header||rearCut||/^panels-front-fender-[lr]$/.test(id))fixSlivers(best,grid,normals);
    return best;
  }
  // Only the upper outboard flanges are visible through the closed joints.
  // Retain actual outward-facing pressing triangles with consistent normals.
  if(id===pressing){
    const shell=simplifyTo(position.array,.02,["Permissive"]),strip=[];
    for(let j=0;j<shell.length;j+=3){
      const face=shell.subarray(j,j+3);
      if(face.some(i=>grid[3*i+1]>1&&Math.abs(grid[3*i+2])>.35)&&
         face.some(i=>normal.array[3*i+1]>0)&&!deviationArea(face,grid,normal.array,null,.3))strip.push(...face);
    }
    return Uint32Array.from(strip);
  }
  const fast=simplifyTo(position.array,.002,["Permissive"]);
  if(id===roofSeal){
    // The bead folds back under the glass at both front turns. Keep
    // the first pass foot there and weight the vertical normals more
    // heavily to keep the crown and underside apart. Positions in m.
    const locks=new Uint8Array(position.count);
    const corner=i=>grid[3*i]<2.14&&Math.abs(grid[3*i+2])>.53;
    for(const i of fast)if(corner(i)&&grid[3*i+1]<1.397)locks[i]=1;
    const normals=normal.array.map(v=>Math.round(127*v)/127);
    const budget=Math.min(target,Math.max(120,3*Math.floor(r.i*.037/3)));
    let bead=simplifyTo(position.array,[.012,.02,.012],[],locks,budget);
    fixSlivers(bead,grid,normals,.3);
    // A deeper return can still fold. Anchor the upper lip too and
    // retry on the displayed grid, with the same triangle budget.
    if(deviationArea(bead,grid,normals,null,.01)){
      for(const i of fast)if(corner(i)&&grid[3*i+1]>1.41)locks[i]=1;
      bead=simplifyTo(grid,.015,[],locks,budget);
      fixSlivers(bead,grid,normals,.3);
      assert(!deviationArea(bead,grid,normals,null,.01),"Invalid panoramic seal face");
    }
    return bead;
  }
  // A long triangle across a turn can mask the seal. Keep the first
  // pass vertices, lower pane corners and both ends of the left
  // applique where its glass edge rolls over the cowl and under the roof.
  const pane=id==="greenhouse-windscreen";
  if(pane||id===leftPost){
    const locks=new Uint8Array(position.count);
    for(const i of fast)locks[i]=1;
    for(let i=0;i<grid.length;i+=3){
      const x=grid[i],y=Math.abs(grid[i+2]);
      if(pane ? x<1.38&&y>.675 : (x>1.94&&y<.615)||(x<1.42&&y<.679))locks[i/3]=1;
    }
    const retry=simplifyTo(position.array,.002,["Permissive"],locks);
    fixSlivers(retry,grid,normal.array.map(v=>Math.round(127*v)/127));
    return retry;
  }
  // Thin pocket returns can fold below the area threshold. Pin the first
  // pass vertices to keep the silhouette and allow 90 more faces per side.
  if(pocket.test(id)){
    const normals=normal.array.map(v=>Math.round(127*v)/127);
    if(!deviationArea(fast,grid,normals))return fast;
    const locks=new Uint8Array(position.count),budget=Math.min(r.i,target+3*90);
    for(const i of fast)locks[i]=1;
    const retry=simplifyTo(grid,.002,["Permissive"],locks,budget);
    if(retry.length<=budget&&!deviationArea(retry,grid,normals))return retry;
  }
  const error=deviationArea(fast,grid,normal.array);
  if(error<500)return fast;
  // Try preserving seams on thin parts. Bound the per-part increase to
  // keep large perforated pieces from dominating the initial download.
  const alt=simplifyTo(grid,.01,["Regularize"]);
  return alt.length<=fast.length+3*5500&&deviationArea(alt,grid,normal.array)<error ? alt : fast;
}

// Long strips jump between their two edges. Start each compact triangle
// at the corner nearest the preceding index to shorten the packed deltas.
// Cyclic rotations leave the face order, winding and vertex data intact.
function shortenDeltas(indices){
  for(let i=0;i<indices.length;i+=3){
    const p=i?indices[i-1]:0,a=indices[i],b=indices[i+1],c=indices[i+2];
    const da=Math.abs(a-p),db=Math.abs(b-p),dc=Math.abs(c-p);
    if(db<da&&db<=dc)indices.set([b,c,a],i);
    else if(dc<da&&dc<db)indices.set([c,a,b],i);
  }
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
    if(r.component_id===roofSeal||r.component_id===leftPost)shortenDeltas(indices);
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
