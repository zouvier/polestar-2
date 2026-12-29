// Usage: node viewer/build.mjs NATIVE [OUTPUT] [PROJECT]
// Always read the canonical, unposed technical layers. Composed GLBs are
// parallel deliverables and must never be fitted a second time.
import {exteriorPackage,exteriorHash,projectInputs,encodeSolid} from "./appearance-package.mjs";
import {installedMesh,projectSurfaces,retain} from "./exterior.js";
import {parkedSettings,surfaceInfo} from "./appearance-parts.js";
import {poseMatrices,posedMatrix,decodeGeometry} from "./geometry.js";
import {Mesh,Matrix4} from "three";
import {inspection} from "./inspection.js";
import {buildPreview} from "./preview.mjs";
import {recentChanges} from "./changes.mjs";
import {validSpreadPath} from "./spread-path.js";
import { build } from "esbuild";
import { createHash } from "node:crypto";
import { gzipSync, gunzipSync, crc32 } from "node:zlib";
import { encodeSTL } from "./pack-stl.mjs";
import drawings from "../config/wiring.json" with {type:"json"};
import {validateAssemblies} from "./assembly-index.js";
import {unitViews} from "./unit-views.js";
import { validateReferences } from "./part-numbers.js";
import { validateFuses } from "./fuses.js";
import { fileURLToPath } from "node:url";
import fs from "node:fs";
import path from "node:path";
import assert from "node:assert/strict";
import { endianness } from "node:os";

const here=path.dirname(fileURLToPath(import.meta.url));
const root=path.resolve(process.argv[2] || path.join(here,"../out/P2-v2"));
const destination=path.resolve(process.argv[3]||root);
const inputs=projectInputs(process.argv[4]);
const pack=exteriorPackage(path.join(here,"project-exterior"));
const source=name=>fs.readFileSync(path.join(here,name),"utf8");
const sha=b=>createHash("sha256").update(b).digest("hex");
const files={},projectFiles={};
function input(name){
  const b=fs.readFileSync(path.join(root,name));
  files[name]=sha(b);
  return b;
}
function derived(name){
  const b=inputs.read(name);
  projectFiles[name]=sha(b);
  return b;
}
const report=k=>JSON.parse(input("reports/"+k+".json"));
const wheels=report("wheels"), dimensions=report("dimensions"), selected=dimensions.wheels.id;
const {checks:jointChecks,channels,tracks,notice,exclusive=[],fold_limits,requires_open,visor_limits,seat_stroke_mm,thigh_stroke_mm,armrest_stroke_mm,insert_travel_mm}=report("motion");
const {components:parts,alternate_wheel_step:wheelProducts={},alternate_wheel_stl:wheelFiles,wheel:recorded}=report("parts");
const stockFiles=new Map(parts.map(r=>[r.component_id,r]));
const derivedReport=inputs.files["reports/parts.json"]?JSON.parse(derived("reports/parts.json")):null;
const projectParts=new Map(derivedReport?.components.map(r=>[r.component_id,r]));
if(derivedReport){
  assert(derivedReport.wheel===selected&&derivedReport.fit_verified===false&&derivedReport.units==="mm");
  assert.equal(projectParts.size,parts.length);
  for(const p of parts){
    const r=projectParts.get(p.component_id);
    assert(r&&r.assembly_id===p.assembly_id&&r.motion_track===p.motion_track,p.component_id);
  }
}
assert(!recorded||selected===recorded);
const step=dimensions.exported_step?new Map(report("step").map(p=>["cad/"+p.file,new Set(p.products)])):null;
function link(r,p){
  if(!p)return;
  assert(step?.get(p.file)?.has(p.product)&&p.scope,"Missing native STEP product for "+r.component_id);
  r.native_step=p;
}
const stepList="parts/step-index.json";
const singles=fs.existsSync(path.join(root,stepList))?JSON.parse(input(stepList)):null;
if(singles){
  assert(step&&singles.wheel===selected&&singles.units==="mm"&&singles.fit_verified===false);
  for(const [file,checksum] of Object.entries(singles.inputs_sha256)){
    assert(/^(reports|parts|cad)\/[\w./-]+$/.test(file)&&!file.includes(".."));
    assert.equal(files[file]??sha(input(file)),checksum,"Changed STEP input "+file);
  }
}
const checked=new Map();
function single(layer,r){
  if(!singles)return;
  const k=r.component_id, item=singles.layers[layer][k];
  assert(item&&["native","faceted"].includes(item.representation),"Missing single STEP for "+layer+"/"+k);
  const {file,sha256,product,representation}=item;
  assert(/^cad\/(products|faceted)\/([a-z0-9_-]+\/)?[a-z0-9_-]+\.step$/.test(file)&&file.endsWith("/"+k+".step"));
  assert.equal(product,representation==="faceted"?k:r.native_step?.product,"Changed STEP label for "+k);
  if(!checked.has(file))checked.set(file,sha(fs.readFileSync(path.join(root,file))));
  assert.equal(checked.get(file),sha256,"Changed single-part STEP "+file);
  r.individual_step={file,representation,sha256};
}
const assemblyIndex="cad/assemblies/index.json";
const kits=fs.existsSync(path.join(root,assemblyIndex))?JSON.parse(input(assemblyIndex)):null;
const checkedSets=new Set();
if(kits){
  assert(singles&&kits.units==="mm"&&kits.wheel===selected&&kits.fit_verified===false);
  assert.deepEqual(Object.keys(kits.layers).sort(),Object.keys(singles.layers).sort());
  for(const [file,checksum] of Object.entries(kits.inputs_sha256)){
    assert(/^(reports|parts|layers)\/[\w./-]+$/.test(file)&&!file.includes(".."));
    assert.equal(files[file]??sha(input(file)),checksum,"Changed assembly input "+file);
  }
  for(const file of ["readback.json","index.csv"]){
    assert.equal(sha(input("cad/assemblies/"+file)),kits.results_sha256[file],"Changed assembly check "+file);
  }
}
function assemblies(layer,records){
  if(!kits)return;
  const groups=new Map();
  for(const r of records){
    assert(/^[a-z0-9_-]+$/.test(r.assembly_id));
    if(!groups.has(r.assembly_id))groups.set(r.assembly_id,[]);
    groups.get(r.assembly_id).push(r);
  }
  const sets=kits.layers[layer];
  assert.deepEqual([...groups.keys()].sort(),Object.keys(sets).sort(),"Assembly list in "+layer);
  for(const [id,members] of groups){
    const row=sets[id],{file,bytes,sha256,solids,native,faceted,reused_from}=row;
    assert.deepEqual(row.members,members.map(r=>r.component_id).sort(),"Assembly members changed in "+id);
    assert(solids===members.length&&solids===native+faceted&&native===members.filter(r=>r.individual_step.representation==="native").length);
    if(reused_from){
      assert(reused_from===selected&&layer!==selected);
      assert.deepEqual(row,{...kits.layers[selected][id],reused_from});
      assert(members.every(r=>singles.layers[layer][r.component_id].reused_from===selected));
    }
    assert.equal(file,"cad/assemblies/"+(reused_from||layer)+"/"+id+".step");
    if(!checkedSets.has(file)){
      const b=fs.readFileSync(path.join(root,file));
      assert.equal(b.length,bytes);assert.equal(sha(b),sha256,"Assembly file mismatch "+file);
      checkedSets.add(file);
    }
    const value={file,bytes,sha256,solids,native,faceted};
    for(const r of members)r.assembly_step=value;
  }
}

const ids=new Set(wheels.map(w=>w.id));
assert(ids.has(selected)&&ids.size===wheels.length);
assert(endianness()==="LE");
for(const [key,c] of Object.entries(channels)){
  assert(tracks[key] && (!c.parent || channels[c.parent]?.parent===""),key);
}
const vector=(v,n=3)=>Array.isArray(v)&&v.length===n&&v.every(Number.isFinite);
for(const [key,rows] of Object.entries(tracks)){
  const channel=channels[key.split("/")[0]];
  assert.equal(rows.length,channel.max+1,key);
  assert(rows.every(r=>vector(r.mm)&&vector(r.q,4)&&Math.abs(Math.hypot(...r.q)-1)<1e-6),key);
}
const data={exterior:exteriorHash,appearance:dimensions.appearance,selected,wheels,step:!!step,
  checks:dimensions.geometry_checks.map(({dimension,basis,target_mm})=>({dimension,basis,target_mm})),projectFiles,channels,tracks,notice,exclusive,fold_limits,requires_open,visor_limits,seat_stroke_mm,thigh_stroke_mm,armrest_stroke_mm,insert_travel_mm,files,
  layers:{},materials:[],gauges:[]};
if(fs.existsSync(path.join(root,"reports/playback.json"))){
  const set=report("playback"),rate=set.steps_per_unit;
  assert.equal(set.fit_verified,false);
  assert.equal(rate,10);
  assert.deepEqual(Object.keys(set.tracks).sort(),Object.keys(tracks).sort());
  for(const [k,rows] of Object.entries(set.tracks)){
    const base=tracks[k];
    assert.equal(rows.length,(base.length-1)*rate+1,k);
    for(let i=0;i<rows.length;i++){
      const p=rows[i];
      assert(vector(p,7)&&Math.abs(Math.hypot(...p.slice(0,4))-1)<1e-7,k+" invalid pose");
      if(i%rate===0){
        const t=base[i/rate];
        assert(p.every((a,j)=>Math.abs(a-(j<4?t.q[j]:t.mm[j-4]))<1.e-9),k+" whole pose mismatch");
      }
    }
  }
  data.playback=set.tracks;
}
const trimFiles=new Map();
if(fs.existsSync(path.join(root,"layers/trim"))){
  data.appearance.trim={};
  const special=fs.existsSync(path.join(root,"layers/trim/headrest.png"));
  const sizes={perforated:[512,512],cushion:[512,512]};
  if(special)Object.assign(sizes,{headrest:[1024,1024],yoke:[2048,1024]});
  for(const [slot,[width,height]] of Object.entries(sizes)){
    const b=input("layers/trim/"+slot+".png");
    assert(b.readUInt32BE(0)===0x89504e47&&b.readUInt32BE(16)===width&&b.readUInt32BE(20)===height);
    trimFiles.set(slot,b);
    data.appearance.trim[slot]=b.toString("base64");
  }
}
if(jointChecks?.release_followers){
  const tables={...jointChecks.release,...jointChecks.release_followers};
  assert.equal(Object.keys(tables).length,16);
  for(const door of ["front-door-l","front-door-r","rear-door-l","rear-door-r"]){
    for(const key of [door,door+"/fork",door+"/strap",door+"/guide"]){
      const rows=tables[key];
      assert.equal(rows.length,351,key);
      assert(rows.every(r=>vector(r.mm)&&vector(r.q,4)&&Math.abs(Math.hypot(...r.q)-1)<1e-6),key);
      for(let at=0;at<=3;at++)assert.deepEqual(rows[100*at],tracks[key][at]);
    }
  }
  for(const [base,passage] of [["liftback",jointChecks.gate_passage],["hood",jointChecks.hood_passage]]){
    if(!passage)continue;
    const expected=Object.keys(tracks).filter(key=>key.split("/")[0]===base).sort();
    assert.deepEqual(Object.keys(passage).sort(),expected);
    for(const key of expected){
      const rows=passage[key];
      assert.equal(rows.length,351,key);
      assert(rows.every(r=>vector(r.mm)&&vector(r.q,4)&&Math.abs(Math.hypot(...r.q)-1)<1e-6),key);
      for(let k=0;k<=3;k++)assert.deepEqual(rows[100*k],tracks[key][k]);
    }
    Object.assign(tables,passage);
  }
  if(jointChecks.hood_locks){
    const h=jointChecks.hood_locks;
    assert(tables.hood&&h.released&&vector(h.left_mm)&&vector(h.right_mm)&&vector(h.normal));
    assert(Math.abs(Math.hypot(...h.normal)-1)<1e-9&&h.left_mm[1]<0&&h.right_mm[1]>0);
    for(const side of ["L","R"]){
      const moving=parts.filter(r=>r.component.startsWith("Hood striker")&&r.component.endsWith(" "+side));
      const fixed=parts.filter(r=>r.assembly_id==="hood-lock-"+side.toLowerCase());
      assert(moving.length===11&&moving.every(r=>r.motion_track==="hood"));
      assert(fixed.length===15&&fixed.every(r=>!r.motion_track));
    }
    data.hoodLocks=h;
  }
  data.release=tables;
}
const parked=poseMatrices(data,parkedSettings(data));
const openingsPath="references/openings/";
if(inputs.files[openingsPath+"index.json"]){
  const table=JSON.parse(derived(openingsPath+"index.json"));
  assert.equal(table.units,"mm");
  assert.equal(table.fit_verified,false);
  assert.equal(table.sample_interval_deg,.1);
  assert.equal(Object.keys(table.openings).length,6);
  for(const [name,group] of Object.entries(table.openings)){
    assert.equal(group.file,name+".dxf");
    assert.equal(group.samples.length,1+10*channels[name].max);
    assert.equal(group.limit_deg,channels[name].max);
    assert.deepEqual([...group.components].sort(),parts.filter(r=>{
      let id=r.motion_track?.split("/")[0];
      while(id&&channels[id].parent)id=channels[id].parent;
      return name===id;
    }).map(p=>p.component_id).sort());
    group.dxf=derived(openingsPath+group.file).toString("utf8");
    assert(group.samples.every((row,i)=>row[0]===i/10),name+" angle labels");
  }
  data.reach={nominal:table.nominal,openings:table.openings,bounds:table.model_bounds_mm};
}else{
  // Motion and hardware remain usable without a new travel study.
  const openings={};
  for(const key of ["hood","liftback","front-door-l","front-door-r","rear-door-l","rear-door-r"]){
    openings[key]={limit_deg:channels[key].max,components:parts.filter(r=>{
      let id=r.motion_track?.split("/")[0];
      while(id&&channels[id].parent)id=channels[id].parent;
      return id===key;
    }).map(p=>p.component_id)};
  }
  data.reach={openings};
}
const cargoPath="references/cargo/";
if(inputs.files[cargoPath+"index.json"]){
  const table=JSON.parse(derived(cargoPath+"index.json"));
  assert.equal(table.units,"mm");
  assert.equal(table.fit_verified,false);
  assert.deepEqual(Object.keys(table.sections).sort(),["divider","floor","folded","stowed"]);
  for(const [name,r] of Object.entries(table.sections)){
    assert.equal(r.file,name+".dxf");assert(Number.isFinite(r.station_mm));
    assert.equal(r.axis,name==="floor"?"z":"y");
    for(const [k,v] of Object.entries(r.settings))assert.equal(channels[k].max,v);
    r.dxf=derived(cargoPath+r.file).toString("utf8");
    assert(r.dxf.includes("P2 component sections in mm")&&r.dxf.includes("cargo-load-floor"));
  }
  data.cargo=table.sections;
  assert(typeof table.gauge_warning==="string"&&table.gauge_warning.trim(),"Missing project cargo warning");
  data.cargoWarning=table.gauge_warning;
}
// The installed study checks one solid per owner. A shared catalogue link
// adds neither a collision candidate nor an independent witness.
function phoneTrial(folder,study){
  const {catalogue_links,installed_solid_count,shared_references,catalogue_crc32}=study.inputs;
  function checked(file){
    const key=folder+file;
    assert.equal(inputs.files[key],study.sha256[key],"Mismatched console study "+key);
    return derived(key);
  }
  const spec=JSON.parse(checked("path.json"));
  assert(spec.fit_verified===false&&spec.units==="mm"&&spec.path_mm.length===3);
  const reset=Object.fromEntries(Object.keys(channels).map(k=>[k,0]));
  assert.equal(spec.catalogue_links,catalogue_links);
  assert.equal(spec.installed_solid_count,installed_solid_count);
  assert.equal(spec.shared_references,shared_references);
  assert.equal(spec.moves.length,2);
  for(const [j,move] of spec.moves.entries()){
    assert.equal(move.stl,j?"landed.stl":"approach.stl");
    assert.equal(move.report,j?"slide.json":"lowering.json");
    const result=JSON.parse(checked(move.report));
    assert(result.fit_verified===false&&result.continuous_sweep===true&&result.units==="mm"&&result.wheel===selected);
    assert.equal(result.component_count,catalogue_links);
    assert.equal(result.axes,derivedReport.axes);
    assert.equal(result.shared_references,shared_references);
    assert.equal(result.installed_solid_count,installed_solid_count);
    assert.equal(result.broad_phase_pairs,installed_solid_count);
    assert.equal(move.checked_components,installed_solid_count);
    assert.equal(result.catalogue_crc32,catalogue_crc32);
    assert.deepEqual({...reset,...result.settings},study.parked);
    assert.equal(result.candidate.file,move.stl);
    assert.deepEqual(result.critical_pair,move.critical_pair);
    assert.equal(result.encountered_components,move.encountered_components);
    assert(vector(result.travel_mm)&&result.travel_mm.every((d,i)=>Math.abs(d-(spec.path_mm[j+1][i]-spec.path_mm[j][i]))<1e-8));
    const witness=projectParts.get(result.critical_pair.component_id);
    assert(witness?.individual_stl&&witness.assembly_id===result.critical_pair.assembly_id&&
      witness.motion_track===result.critical_pair.motion_track,"Invalid console witness");
    const cut=move.section;
    assert(cut,"Missing console section");
    assert.equal(cut.file,j?"slide.dxf":"lowering.dxf");
    assert.equal(cut.component_id,move.critical_pair.component_id);
    assert(vector(cut.normal)&&vector(cut.horizontal));
    assert(Math.abs(Math.hypot(...cut.normal)-1)<1e-7);
    assert(Math.abs(Math.hypot(...cut.horizontal)-1)<1e-7);
    for(const point of [move.critical_pair.on_candidate_mm,move.critical_pair.on_component_mm]){
      assert(Math.abs(point.reduce((v,x,i)=>v+x*cut.normal[i],0)-cut.station_mm)<1.e-5);
    }
    for(const region of [cut.component,cut.block])assert(region.length&&region.every(p=>p.length>=3&&p.every(q=>vector(q,2))));
    cut.dxf=checked(cut.file).toString("base64");
    move.start=checked(move.stl).toString("base64");
  }
  const hit=spec.moves.findIndex(m=>m.encountered_components>0);
  assert.equal(spec.complete_in_model,hit===-1);
  if(hit>=0){
    assert.equal(spec.first_stop.move,hit);
    assert.equal(spec.first_stop.fraction,spec.moves[hit].critical_pair.fraction);
  }
  return {...spec,installed:checked("installed.stl").toString("base64"),
           print:checked("block.3mf").toString("base64")};
}
const withStudies=Object.keys(inputs.files).some(name=>name!=="reports/parts.json");
const study=withStudies?JSON.parse(derived("reports/project-references.json")):null;
if(withStudies){
  assert(study?.fit_verified===false&&study.wheel===selected&&derivedReport);
  const meta=study.inputs;
  assert.deepEqual(study.parked,parkedSettings(data));
  assert.equal(meta.vehicle_sha256,derivedReport.vehicle_sha256);
  assert.equal(meta.project_map_sha256,derivedReport.project_map_sha256);
  assert.equal(meta.motion_sha256,files["reports/motion.json"]);
  assert.equal(meta.playback_sha256,files["reports/playback.json"]);
  assert.equal(meta.catalogue_links,projectParts.size);
  assert.equal(meta.installed_solid_count,Object.keys(inputs.parts).length);
  assert.equal(meta.installed_solid_count,derivedReport.installed_solid_count);
  assert.equal(meta.shared_references,projectParts.size-meta.installed_solid_count);
  data.phone=phoneTrial("references/phone/",study);
  data.phone.large=phoneTrial("references/phone/large/",study);
  assert(data.phone.complete_in_model&&!data.phone.large.complete_in_model);
}
const figure=inputs.files["dimensions.svg"]?derived("dimensions.svg").toString():"";
assert(!figure||/^<svg\s/.test(figure)&&!/<(?:script|image|foreignObject|use)\b|\bon\w+\s*=|javascript:/i.test(figure),"Expected generated dimension sheet");
const bundle=await build({entryPoints:[path.join(here,"inspector.js")],bundle:true,platform:"browser",
  format:"iife",target:"es2022",minify:true,write:false,legalComments:"inline"});
const [head,tail]=source("template.html")
  .replace("<!--CHANGES-->",()=>recentChanges())
  .replace("/*CSS*/",()=>source("style.css")).replace("<!--FIGURE-->",()=>figure)
  .replace("/*PROGRAM*/",()=>"/*! "+source("node_modules/three/LICENSE")+"\n"+source("node_modules/animejs/LICENSE.md")+" */\n"+
    bundle.outputFiles[0].text.replace(/<\/script/gi,"<\\/script")).split("<!--BLOBS-->");
assert(tail&&head);
fs.mkdirSync(destination,{recursive:true});
const output=path.join(destination,"Open model.html");
const staging=output+"."+process.pid+".tmp";
const blobs=new Map(),materials=new Map(),nativeBlocks=new Map();
function blob(fd,bytes,native=false){
  const key=sha(bytes);
  if(!blobs.has(key)){
    // Comments inside inert templates keep binary strings out of body text,
    // the accessibility tree and executable JavaScript.
    const name="b"+blobs.size;
    blobs.set(key,name);
    const packed=gzipSync(bytes,{level:5});
    if(native)nativeBlocks.set(name,packed);
    fs.writeFileSync(fd,'<template id="'+name+'"><!--'+packed.toString("base64")+'--></template>\n');
  }
  return blobs.get(key);
}
function gauges(fd,map){
  for(const name of ["door-right","hood-right"]){
    const folder="gauges/"+name+"/";
    if(!inputs.files[folder+"profile.json"])continue;
    const g=JSON.parse(derived(folder+"profile.json"));
    const id=g.contact_surface?.component_id, frame=g.local_to_vehicle;
    assert(g.source.startsWith("Reconstructed")&&g.fit_verified===false&&
      Number.isInteger(map.get(id)?.stl_crc32)&&map.get(id).stl_crc32===g.contact_surface.stl_crc32&&
      ["x","y","z","origin_mm"].every(k=>vector(frame[k])), "Expected a selected reconstructed component gauge");
    data.gauges.push({name,frame,id,view:g.view,x:g.station_mm,start:g.start_mm,end:g.end_mm,
      blob:blob(fd,derived(folder+"gauge.stl"))});
  }
  for(const name of ["door-right","hood-right"]){
    const folder="coupons/"+name+"/";
    if(!inputs.files[folder+"coupon.json"])continue;
    const report=JSON.parse(derived(folder+"coupon.json"));
    const sheet=report.source?.sheet, id=sheet?.component_id;
    assert(report.fit_verified===false&&report.units==="mm"&&report.source.kind==="part"&&
      map.get(id)?.stl_crc32!==undefined&&map.get(id).stl_crc32===sheet.stl_crc32,
      "Sample must match this vehicle and drawing");
    const sample=(side)=>{
      const frame=report[side].bed_to_vehicle;
      assert(["x","y","z","origin_mm"].every(k=>vector(frame[k])));
      return {frame,blob:blob(fd,derived(folder+side+".stl")),
        print:blob(fd,derived(folder+side+".3mf"))};
    };
    data.gauges.push({name:"samples-"+name,source:name,id,view:report.view,
      spans:report.positive.spans_mm.slice(0,2),height:report.mated_height_mm,
      positive:sample("positive"),negative:sample("negative")});
  }
}

// Reversible predictors on raw IEEE-754 bits. Group each byte plane by axis
// so gzip can share exponents. Delta-code triangle indices with signed varints.
function predict(b){
  const u=new Uint32Array(b.buffer,b.byteOffset,b.length/4);
  const out=Buffer.allocUnsafe(b.length);
  for(let k=0;k<3;k++){
    let last=0,p=k*(u.length/3);
    for(let i=k;i<u.length;i+=3,p++){
      const v=u[i]^last; last=u[i];
      out[p]=v;out[p+u.length]=v>>>8;out[p+2*u.length]=v>>>16;out[p+3*u.length]=v>>>24;
    }
  }
  return out;
}
function indices(b,vertexCount){
  const src=new Uint32Array(b.buffer,b.byteOffset,b.length/4);
  let last=0,k=0;
  const out=Buffer.allocUnsafe(src.length*5);
  for(let j=0;j<src.length;j++){
    const i=src[j];if(i>=vertexCount)throw Error("Invalid vertex index");
    const d=i-last;last=i;
    let n=((d<<1)^(d>>31))>>>0;
    while(n>=128){out[k++]=(n&127)|128;n>>>=7;}
    out[k++]=n;
  }
  return out.subarray(0,k);
}

function layer(fd,id){
  assert(/^[a-z0-9_-]+$/.test(id)&&!Object.hasOwn(data.layers,id),id);
  const b=input("layers/"+id+".glb");
  assert(b.toString("ascii",0,4)==="glTF"&&b.readUInt32LE(4)===2&&b.readUInt32LE(8)===b.length);
  const h=20+b.readUInt32LE(12),g=JSON.parse(b.toString("utf8",20,h));
  assert(!g.extras?.project_exterior_sha256,"Use native input layers, not composed project GLBs");
  assert(g.scenes.length===1&&b.toString("ascii",h+4,h+7)==="BIN"&&h+8+b.readUInt32LE(h)===b.length);
  assert(g.buffers.length===1&&!g.buffers[0].uri&&!g.animations&&!g.skins&&!g.extensionsRequired);
  if(g.textures){
    assert(id==="cabin"&&g.images.length===trimFiles.size&&g.textures.length===trimFiles.size&&trimFiles.size>=2);
    assert.deepEqual(g.samplers,[{magFilter:9729,minFilter:9987,wrapS:10497,wrapT:10497}]);
    for(const t of g.textures){
      const img=g.images[t.source],v=g.bufferViews[img.bufferView],a=h+8+v.byteOffset;
      assert(t.sampler===0&&img.mimeType==="image/png"&&!img.uri&&v.buffer===0);
      assert(b.subarray(a,a+v.byteLength).equals(trimFiles.get(img.name)),img.name+" texture mismatch");
    }
  }
  function attribute(key,type,componentType,stride,count){
    const a=g.accessors[key],v=g.bufferViews[a.bufferView];
    const start=h+8+(v.byteOffset||0)+(a.byteOffset||0),end=start+count*stride;
    assert(a.type===type&&a.componentType===componentType&&a.count===count&&!a.sparse&&
      !v.buffer&&(!v.byteStride||v.byteStride===stride)&&end<=b.length&&
      (a.byteOffset||0)+count*stride<=v.byteLength&&(componentType===5121)===!!a.normalized);
    return b.subarray(start,end);
  }
  const records=data.layers[id]=[];
  const visited=new Set();
  function visit(key){
    const n=g.nodes[key];
    assert(!visited.has(key)&&!n.matrix&&!n.translation&&!n.rotation&&!n.scale&&!n.extensions,key+" has unsupported transforms");
    visited.add(key);
    for(const child of n.children||[])visit(child);
    if(n.mesh===undefined)return;
    const m=g.meshes[n.mesh],p=m.primitives[0],e=n.extras;
    assert(m.primitives.length===1&&(p.mode===undefined||p.mode===4)&&!p.targets&&!p.extensions);
    assert(Object.keys(p.attributes).every(k=>["POSITION","NORMAL","COLOR_0","TEXCOORD_0"].includes(k)));
    assert(e?.component&&/^[a-z0-9_-]+$/.test(e.component_id)&&e.assembly_id&&
      vector(e.explode_mm)&&vector(e.stack_mm)&&(!e.motion_track||tracks[e.motion_track]),n.name);
    if(e.spread_path_mm!==undefined)assert(validSpreadPath(e.spread_path_mm),"Invalid spread path "+e.component_id);
    const {POSITION:N,NORMAL:A,COLOR_0:C,TEXCOORD_0:U}=p.attributes;
    const {count:v,min,max}=g.accessors[N],i=g.accessors[p.indices].count;
    assert(i>0&&!(i%3)&&v>0&&vector(min)&&vector(max));
    const material=g.materials[p.material],str=JSON.stringify(material);
    const tex=material.pbrMetallicRoughness.baseColorTexture;
    const tile=e.trim_tile||e.finish_role;
    assert((U!==undefined)===trimFiles.has(tile),n.name+" UV mismatch");
    if(tex)assert(g.images[g.textures[tex.index].source].name===tile&&U!==undefined);
    if(!materials.has(str))materials.set(str,data.materials.push(material)-1);
    const rec={...e,layer:id,mat:materials.get(str)};
    if(retain(rec)){
      const blocks=[predict(attribute(N,"VEC3",5126,12,v)),predict(attribute(A,"VEC3",5126,12,v))];
      if(C!==undefined)blocks.push(attribute(C,"VEC4",5121,4,v));
      if(U!==undefined)blocks.push(attribute(U,"VEC2",5126,8,v));
      blocks.push(indices(attribute(p.indices,"SCALAR",5125,4,i),v));
      Object.assign(rec,{v,i,min,max,color:C!==undefined,uv:U!==undefined,blob:blob(fd,Buffer.concat(blocks),true)});
    }
    records.push(rec);
  }
  for(const key of g.scenes[0].nodes)visit(key);
  assert(visited.size===g.nodes.length&&records.length===g.meshes.length);
  console.log(id,records.length,"components,",records.filter(r=>r.blob).length,"retained component meshes");
}
// Compute bounds and output eligibility from the same installed meshes as
// the browser. Suppressed shells have no geometry or correction blocks.
function catalogue(fd){
  const {fixed,owner}=projectSurfaces(data,pack.decoded);
  const byRecord=Map.groupBy(fixed,m=>m.userData.record);
  const identity=new Matrix4(),used=new Set();
  for(const rows of Object.values(data.layers))for(const r of rows){
    const id=r.component_id;
    if(owner(r)!==r){
      r.shared_owner=owner(r).component_id;
      r.individual_stl=false;
      continue;
    }
    const groups=byRecord.get(r)||[];
    let native,fit;
    if(r.blob){
      native=new Mesh(decodeGeometry(r,gunzipSync(nativeBlocks.get(r.blob))),null);
      native.name=id;native.userData.record=r;
      fit=installedMesh(native);
    }
    const changed=groups.length||fit!==native||!posedMatrix(fit,r,parked).equals(identity);
    const print=ids.has(r.layer)&&r.layer!==selected?wheelFiles?.[r.layer]?.[id]:stockFiles.get(id);
    const entry=inputs.parts[id];
    if(changed){
      const meshes=fit?[...groups,fit]:groups;
      r.display={...surfaceInfo(meshes,parked),materials:[...new Set(meshes.map(m=>m.userData.finish?.mat??r.mat))]};
      r.individual_stl=!!entry;
      if(entry){
        const {file,sha256}=entry;
        assert(/^parts\/stl\/[a-z0-9_-]+\/[a-z0-9_-]+\.stl$/.test(file)&&file.endsWith("/"+id+".stl"));
        const stl=inputs.read(file,sha256);
        r.solid=blob(fd,encodeSolid(stl));r.stl=file;r.stl_crc32=crc32(stl);
        r.solid_triangles=stl.readUInt32LE(80);
        used.add(id);
      }
    }else if(print?.stl){
      const stl=fs.readFileSync(path.join(root,print.stl));
      assert(crc32(stl)===print.stl_crc32,"Changed STL "+print.stl);
      if(entry&&(!ids.has(r.layer)||r.layer===selected)){
        assert.equal(sha(stl),entry.sha256,"Unchanged component differs "+id);
        used.add(id);
      }
      const g=native.geometry;
      r.mm=blob(fd,encodeSTL(g.attributes.position.array,g.index.array,stl,id,!!wheelFiles));
      r.stl=print.stl;
      if(wheelFiles)r.stl_crc32=print.stl_crc32;
    }else if(wheelFiles&&parts[0].individual_stl)throw Error("Missing component file "+r.layer+" / "+id);
    native?.geometry.dispose();
  }
  assert.equal(used.size,Object.keys(inputs.parts).length,"Unexpected or shared project part");
  const map=new Map([...data.layers.exterior,...data.layers.cabin,...data.layers[selected]].map(r=>[r.component_id,r]));
  for(const [id,p] of projectParts){
    const r=map.get(id);
    assert.equal(p.shared_owner,r.shared_owner,"Wrong surface owner "+id);
    assert.equal(p.stl,r.stl,"Wrong solid file "+id);
    assert.equal(p.stl_crc32,r.stl_crc32,"Wrong solid checksum "+id);
    if(!r.shared_owner)assert.equal(p.solid_source==="unchanged",!r.display,"Wrong fitted status "+id);
  }
  const represented=(derivedReport?.components||parts).map(p=>map.get(p.component_id)).filter(r=>!r.shared_owner);
  if(represented.every(r=>r.stl_crc32!==undefined))
    data.inventory=crc32(Buffer.from(represented.map(r=>r.component_id+"="+r.stl_crc32+"\n").join("")));
  return map;
}

const fd=fs.openSync(staging,"wx");
try{
  try{
    fs.writeFileSync(fd,head);
    for(const id of ["exterior","cabin",...ids])layer(fd,id);
    const installed=catalogue(fd);
    if(study)assert.equal(study.inputs.catalogue_crc32,data.inventory,"Stale installed console study");
    for(const id of ids){
      const all=[...data.layers.exterior,...data.layers.cabin,...data.layers[id]];
      const map=new Map(all.map(r=>[r.component_id,r]));
      assert.equal(map.size,all.length,"Duplicate component ID in "+id);
      unitViews(map,true);
      if(id!==selected){
        const other=wheelProducts[id]||{};
        const byId=new Map(data.layers[id].map(r=>[r.component_id,r]));
        for(const [key,p] of Object.entries(other))link(byId.get(key),p);
        // Brakes are shared by all wheel choices, including the disc datums.
        for(const p of parts)if(p.class==="Brakes"&&p.native_step)link(byId.get(p.component_id),p.native_step);
        for(const r of byId.values())single(id,r);
        assemblies(id,byId.values());
        if(singles)assert.equal(byId.size,Object.keys(singles.layers[id]).length);
        continue;
      }
      assert.equal(parts.length,map.size);
      if(singles)assert.equal(map.size,Object.keys(singles.layers[id]).length);
      for(const p of parts){
        const r=map.get(p.component_id);
        assert(r&&r.component===p.component&&r.assembly_id===p.assembly_id&&r.motion_track===p.motion_track,p.component_id);
        assert.deepEqual(r.spread_path_mm,p.spread_path_mm,"Mismatched spread path "+p.component_id);
        const evidence=projectParts.get(p.component_id)?.evidence||(!r.display&&!r.shared_owner?p.evidence:null);
        if(evidence)r.evidence=evidence;
        else delete r.evidence;
        link(r,p.native_step);
        single(id,r);
      }
      assemblies(id,all);
    }
    if(kits)assert.equal(checkedSets.size,kits.unique_files);
    if(singles)assert.equal(checked.size,singles.unique_files);
    // A project directory may contain just a few installed STEP subsets.
    // List their verified membership without offering an unrelated private
    // technical file or promising individual STEP files that do not exist.
    if(inputs.files["reports/project-step.json"]){
      const stepReport=JSON.parse(derived("reports/project-step.json"));
      assert(stepReport.units==="mm"&&stepReport.wheel===selected&&stepReport.fit_verified===false);
      assert.equal(stepReport.inputs_sha256["project/reports/parts.json"],projectFiles["reports/parts.json"]);
      for(const {file,component_ids,bytes,sha256,products} of Object.values(stepReport.assemblies)){
        assert(/^cad\/[a-z0-9_-]+\.step$/.test(file));
        assert.equal(derived(file).length,bytes);
        assert.equal(projectFiles[file],sha256);
        for(const id of component_ids){
          const r=installed.get(id);
          assert(r&&!r.shared_owner&&products[id]?.product,id);
          (r.step_sets??=[]).push(file);
        }
      }
    }
    // Original CAD sets cannot describe an adjusted assembly.
    const changed=new Set([...installed.values()].filter(r=>r.display||r.shared_owner).map(r=>r.assembly_id));
    for(const r of Object.values(data.layers).flat()){
      if(derivedReport||r.display||r.shared_owner){delete r.native_step;delete r.individual_step;}
      if(derivedReport||changed.has(r.assembly_id))delete r.assembly_step;
    }
    if(derivedReport)data.step=!!inputs.files["reports/project-step.json"];
    const extent=rows=>{
      const lo=[Infinity,Infinity,Infinity],hi=[-Infinity,-Infinity,-Infinity];
      for(const r of rows){
        const {min,max}=r.display||r;
        [min[0],-max[2],min[1]].forEach((x,i)=>lo[i]=Math.min(lo[i],x*1000));
        [max[0],-min[2],max[1]].forEach((x,i)=>hi[i]=Math.max(hi[i],x*1000));
      }
      return {min_mm:lo,max_mm:hi,spans_mm:hi.map((x,i)=>x-lo[i])};
    };
    const shell=[...installed.values()].filter(r=>r.layer!=="cabin"&&!r.shared_owner);
    const body=extent(shell.filter(r=>r.layer==="exterior"&&r.class!=="Mirrors"));
    const all=extent(shell);
    function matchBounds(a,b){
      for(const k of ["min_mm","max_mm"])assert(vector(a[k])&&a[k].every((x,i)=>Math.abs(x-b[k][i])<.001),"Mismatched project extents");
    }
    if(data.reach.bounds)matchBounds(data.reach.bounds,all);
    if(inputs.files["reports/dimensions.json"]){
      const d=JSON.parse(derived("reports/dimensions.json"));
      assert(d.fit_verified===false&&d.descriptor_sha256===exteriorHash&&d.units==="mm","Wrong dimensions report");
      matchBounds(d.exterior_including_wheels,all);
      matchBounds(d.without_mirrors_or_wheels,body);
      assert(d.road_reference.setup===selected&&d.road_reference.fit_verified===false);
      data.checks=d.geometry_checks;
      data.road=d.road_reference;
    }
    data.reach.bounds=all;
    data.reach.body=body;
    gauges(fd,installed);
    const proof="references/door-sweep/inspection.glb";
    if(inputs.files[proof]){
      const bytes=derived(proof);
      const {info,frames,geo}=inspection(bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.length),data);
      geo.dispose();
      assert(info.sweep==="front-door-l"&&info.guard?.witness?.origin==="between samples"&&
        info.critical?.state==="overlap","Unexpected door sweep example");
      // Inspection files carry absolute native transforms. A zero-seat
      // interim report would shift the installed cabin backwards on entry.
      for(const {poses} of Object.values(frames))for(const id of ["front-seat-l","front-seat-r"])
        assert(poses[id].elements.every((x,i)=>Math.abs(x-parked[id].elements[i])<1e-8),"Stale sweep seat position");
      const dxf=info.section&&inputs.files["references/door-sweep/inspection.dxf"]?derived("references/door-sweep/inspection.dxf").toString("base64"):null;
      data.gauges.push({name:"sweep",check:true,dxf,blob:blob(fd,bytes)});
    }
    validateReferences(data.layers);
    validateAssemblies(data.layers,drawings);
    validateFuses(data.layers);
    const manifest=blob(fd,Buffer.from(JSON.stringify(data)));
    const layers={...data.layers,exterior:data.layers.exterior.filter(r=>r.blob)};
    pack.embed(fd,await buildPreview({...data,layers},id=>nativeBlocks.get(id)));
    fs.writeFileSync(fd,tail.replace("MANIFEST_ID",manifest));
  }finally{fs.closeSync(fd);}
  fs.renameSync(staging,output);
}catch(error){
  fs.rmSync(staging,{force:true});
  throw error;
}
console.log("Standalone model,",blobs.size,"unique blocks,",(fs.statSync(output).size/1048576).toFixed(1),"MiB");
