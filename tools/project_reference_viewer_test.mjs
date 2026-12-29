// Exercise the actual offline parser and geometry modules, without a browser,
// network requests or downloads. Arguments are viewer, output, shape, solids, motion.
import assert from "node:assert/strict";
import fs from "node:fs";
import {createRequire} from "node:module";
import path from "node:path";
import {pathToFileURL} from "node:url";
import {crc32} from "node:zlib";

const [viewer,out,shape,solids,native]=process.argv.slice(2);
const api=name=>import(pathToFileURL(path.resolve(viewer,name)));
const {inspection}=await api("inspection.js");
const {inspectionParts}=await api("pair-section.js");
const {poseMatrices}=await api("geometry.js");
const {parkedSettings}=await api("appearance-parts.js");
const require=createRequire(path.resolve(viewer,"package.json"));
const {validateBytes}=require("gltf-validator");
const read=(...names)=>fs.readFileSync(path.join(...names));
const json=(...names)=>JSON.parse(read(...names));
const map=json(shape,"project-map.json");
const rows=json(solids,"reports/parts.json").components;
const owners=rows.filter(p=>p.individual_stl);
const inventory=crc32(Buffer.from(owners.map(r=>r.component_id+"="+r.stl_crc32+"\n").join("")));
const layers=Object.groupBy(rows,r=>map.parts[r.component_id].layer);
const {tracks,channels,checks}=json(native,"reports/motion.json");
const src={selected:map.wheel,inventory,layers,tracks,channels,
  release:{...checks.release,...checks.release_followers},
  playback:json(native,"reports/playback.json").tracks};
const parked=parkedSettings(src);
assert.deepEqual(parked,map.parked);
assert.equal(owners.length,5396);
assert.equal(rows.length,5634);

let validated=0;
async function validate(file){
  const bytes=read(file);
  const report=await validateBytes(new Uint8Array(bytes),{maxIssues:10});
  assert.equal(report.issues.numErrors,0,JSON.stringify(report.issues));
  assert.equal(report.issues.numWarnings,0,JSON.stringify(report.issues));
  validated++;
  return bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.length);
}

for(const clear of [false,true]){
  const dir=path.join(out,"references",clear?"door-clear":"door-sweep");
  const bytes=await validate(path.join(dir,"inspection.glb"));
  await validate(path.join(dir,"review.glb"));
  if(!clear)await validate(path.join(dir,"guard","review.glb"));
  const study=inspection(bytes,src);
  const {info,frames}=study;
  assert.equal(study.between,!clear);
  assert.equal(study.id,"panels-front-door-l");
  assert.equal(info.critical.state,clear?"separate":"overlap");
  assert.equal(info.guard.status,clear?"above_margin":"within_margin");
  assert.deepEqual(info.section,json(dir,"clearance.json").inspection_section);
  const cut=inspectionParts(info.section);
  assert.equal(cut.length,clear?2:3);
  const dxf=read(dir,info.section.file).toString();
  for(const name of ["test-block",study.id])assert(dxf.includes("\n"+name+"\n"));
  for(const part of cut){
    assert(part.geometry.index.count>0&&part.geometry.attributes.position.array.every(Number.isFinite));
    part.geometry.dispose();
    part.material.dispose();
  }
  // A saved between-tick guard frame has higher precision than the slider.
  // Compare all tracks against the closest tenth and require exact endpoints.
  for(const key of ["start","review","end"]){
    const {poses,value}=frames[key];
    const tick=Math.round(value*10)/10;
    const expected=poseMatrices(src,{...parked,"front-door-l":tick});
    for(const [id,matrix] of Object.entries(expected)){
      const epsilon=tick===value||id.includes("seat-")||id.startsWith("thigh-")?1e-9:.001;
      assert(matrix.elements.every((v,i)=>Math.abs(v-poses[id].elements[i])<epsilon),
             "Different viewer pose for "+key+" "+id);
    }
  }
  // A changed inventory or a shared owner cannot masquerade as this part.
  assert.throws(()=>inspection(bytes,{...src,inventory:inventory+1}),/another vehicle export/);
  const wrong=Object.fromEntries(Object.entries(layers).map(([name,records])=>[name,
    records.map(r=>r.component_id===study.id?{...r,shared_owner:"other"}:r)]));
  assert.throws(()=>inspection(bytes,{...src,layers:wrong}),/critical component/);
  study.geo.dispose();
}
console.log("Viewer accepted both inspections and sections, rejected stale owners and validated",validated,"GLBs");
