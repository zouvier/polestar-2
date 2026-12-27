// Compare the decoded geometry from the actual standalone inspector
// against all GLB accessors, without trusting packed metadata counts or bounds.
import fs from "node:fs";
import path from "node:path";
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import {geometry,unpack,binarySTL} from "./geometry.js";
const root=process.argv[2]||"out/P2-v2";
const sha=buf=>createHash("sha256").update(buf).digest("hex");
const html=fs.readFileSync(path.join(root,"Open model.html"));
const input={code:sha(html),layers:{}};
const ids=new Map();
let cursor=0;
while((cursor=html.indexOf('<template id="',cursor))>=0){
 const a=cursor+14,b=html.indexOf('"',a);ids.set(html.toString("ascii",a,b),cursor);cursor=b;
}
globalThis.document={getElementById(id){
  const token='<template id="'+id+'"><!--';
  const start=ids.get(id);assert(start>=0);
  const end=html.indexOf('--></template>',start);assert(end>start);
  return {content:{firstChild:{data:html.toString('ascii',start+token.length,end)}}};
}};
const offset=html.lastIndexOf('data-source="');
const key=html.toString("ascii",offset+13,html.indexOf('"',offset+13));
const data=JSON.parse(new TextDecoder().decode(await unpack(key)));
for(const [id,rows] of Object.entries(data.layers)){
  const file=fs.readFileSync(path.join(root,"layers/"+id+".glb"));
  const glb=JSON.parse(file.toString("utf8",20,20+file.readUInt32LE(12)));
  const start=28+file.readUInt32LE(12);
  const index=new Map(rows.map(r=>[r.component_id,r]));
  let vertices=0,triangles=0,parts=0,downloads=0,identical=0;
  const bytes=i=>{
    const a=glb.accessors[i],v=glb.bufferViews[a.bufferView],off=start+(v.byteOffset||0)+(a.byteOffset||0);
    return file.subarray(off,off+v.byteLength);
  };
  for(const obj of glb.nodes){
    if(obj.mesh===undefined)continue;
    const source=glb.meshes[obj.mesh].primitives[0];
    const row=index.get(obj.extras.component_id),mesh=await geometry(row);
    for(const [k,attr] of Object.entries(source.attributes)){
      const target=mesh.getAttribute(({POSITION:"position",NORMAL:"normal",COLOR_0:"color",TEXCOORD_0:"uv"})[k]);
      const a=target.array;
      assert(Buffer.from(a.buffer,a.byteOffset,a.byteLength).equals(bytes(attr)),obj.name+" "+k);
    }
    assert(Buffer.from(Uint32Array.from(mesh.index.array).buffer).equals(bytes(source.indices)),obj.name+" index");
    assert.deepEqual(data.materials[row.mat],glb.materials[source.material]);
    mesh.computeBoundingBox();
    assert.equal(JSON.stringify(mesh.boundingBox.min.toArray()),JSON.stringify(row.min));
    assert.equal(JSON.stringify(mesh.boundingBox.max.toArray()),JSON.stringify(row.max));
    for(const k of ["component_id","component","motion_track","explode_mm","stack_mm","spread_path_mm","assembly_id"])assert.equal(JSON.stringify(row[k]),JSON.stringify(obj.extras[k]));
    vertices+=mesh.getAttribute("position").count;triangles+=mesh.index.count/3;parts++;
    if(row.mm){
      const expected=fs.readFileSync(path.join(root,row.stl));
      const actual=Buffer.from(await (await binarySTL(mesh,row)).arrayBuffer());
      assert.equal(expected.length,actual.length,obj.name);
      if(row.stl_crc32!==undefined){
        assert(expected.equals(actual),obj.name+" browser STL differed from C++ output");
        identical++;
      }else{
        for(let i=96;i<actual.length;i+=50)
          assert(actual.subarray(i,i+36).equals(expected.subarray(i,i+36)),obj.name+" millimetre coordinates");
      }
      downloads++;
    }
    mesh.dispose();
  }
  assert.equal(parts,rows.length);
  input.layers[id]={sha:sha(file),vertices,triangles,parts,downloads,identical};
  console.log(id,vertices,triangles,parts,downloads,"STLs",identical,"byte-identical");
}
fs.writeFileSync(path.join(root,"reports/viewer-roundtrip.json"),JSON.stringify(input,null,2)+"\n");
