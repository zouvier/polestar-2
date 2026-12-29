import {Box3,Vector3} from "three";
import {sharedOwner} from "./project-model-owners.mjs";
import {posedMatrix} from "./geometry.js";
import {indexedSTL} from "./part-stl.js";

// The reset pose is shared by the assembled vehicle, surface checks and
// exported parts. Live sliders, explosion and clipping never enter it.
export function parkedSettings(src){
  const settings=Object.fromEntries(Object.keys(src.channels).map(k=>[k,0]));
  for(const k of ["front-seat-l","front-seat-r"])if(src.tracks[k]?.[55])settings[k]=55;
  return settings;
}

export function surfaceOwners(records,represented){
  const owners=new Map();
  for(const [id,r] of records){
    if(represented(r))continue;
    const owner=records.get(sharedOwner(id));
    if(!owner||!represented(owner)||owner.assembly_id!==r.assembly_id||owner.motion_track!==r.motion_track)
      throw Error("Invalid shared surface for "+id);
    owners.set(r,owner);
  }
  return r=>owners.get(r)||r;
}

export function surfaceInfo(meshes,poses){
  const bounds=new Box3();
  let i=0;
  for(const m of meshes){
    const g=m.geometry;
    if(!g.boundingBox)g.computeBoundingBox();
    bounds.union(g.boundingBox.clone().applyMatrix4(posedMatrix(m,m.userData.record,poses)));
    i+=g.index.count;
  }
  if(bounds.isEmpty()||!i)throw Error("Missing installed surface");
  return {min:bounds.min.toArray(),max:bounds.max.toArray(),i};
}

// Include every material group, reverse-facing insert, retained fitting and
// intake screen exactly once. Use the installed matrix, never mesh.matrix.
export function surfaceSTL(meshes,poses){
  if(!meshes.length)throw Error("Missing installed surface");
  const vertices=meshes.reduce((n,m)=>n+m.geometry.attributes.position.count,0);
  const xyz=new Float32Array(3*vertices);
  const indices=new Uint32Array(meshes.reduce((n,m)=>n+m.geometry.index.count,0));
  let first=0,k=0;
  const v=new Vector3();
  for(const m of meshes){
    const matrix=posedMatrix(m,m.userData.record,poses),p=m.geometry.attributes.position;
    for(let i=0;i<p.count;i++){
      v.fromBufferAttribute(p,i).applyMatrix4(matrix);
      const a=(first+i)*3;
      xyz[a]=v.x*1000;xyz[a+1]=-v.z*1000;xyz[a+2]=v.y*1000;
    }
    const order=m.geometry.index.array;
    // BackSide is a rendering flag. Carry it into the face winding here.
    const back=m.userData.finish?.skin==="reverseAtlas";
    for(let j=0;j<order.length;j+=3){
      indices[k++]=first+order[j+(back?2:0)];
      indices[k++]=first+order[j+1];
      indices[k++]=first+order[j+(back?0:2)];
    }
    first+=p.count;
  }
  return indexedSTL(xyz,indices);
}

// Changed solids may have an inward wall or joined seams. Keep those faces
// out of rendering and ray tests, and reconstruct them only on demand.
export function restoreSolid(bytes){
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const n=view.getUint32(0,true),count=view.getUint32(4,true);
  const end=8+12*n+4*count;
  if(n<3||count<3||count%3||end>bytes.length||(bytes.length-end)%8)throw Error("Invalid solid data");
  const xyz=new Float32Array(bytes.buffer,bytes.byteOffset+8,3*n);
  const indices=new Uint32Array(bytes.buffer,bytes.byteOffset+8+12*n,count);
  for(const i of indices)if(i>=n)throw Error("Invalid solid index");
  return indexedSTL(xyz,indices,view,end);
}
