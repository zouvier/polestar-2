// Package only the generated, untransformed P2 triangle layers. No geometry
// resampling. Each blob is independently decompressible and remains inert
// until requested. Fail on schema drift instead of silently losing features.
import {recentChanges} from "./changes.mjs";
import {validSpreadPath} from "./spread-path.js";
import { build } from "esbuild";
import { createHash } from "node:crypto";
import { gzipSync, crc32 } from "node:zlib";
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
const source=name=>fs.readFileSync(path.join(here,name),"utf8");
const sha=b=>createHash("sha256").update(b).digest("hex");
const files={};
function input(name){
  const b=fs.readFileSync(path.join(root,name));
  files[name]=sha(b);
  return b;
}
const report=k=>JSON.parse(input("reports/"+k+".json"));
const wheels=report("wheels"), dimensions=report("dimensions"), selected=dimensions.wheels.id;
const {checks:jointChecks,channels,tracks,notice,exclusive=[],fold_limits,requires_open,visor_limits,seat_stroke_mm,thigh_stroke_mm,armrest_stroke_mm,insert_travel_mm}=report("motion");
const {components:parts,alternate_wheel_step:wheelProducts={},alternate_wheel_stl:wheelFiles,wheel:recorded}=report("parts");
const stockFiles=new Map(parts.map(r=>[r.component_id,r]));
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
const data={appearance:dimensions.appearance,selected,wheels,step:!!step,checks:dimensions.geometry_checks,road:dimensions.road_reference,channels,tracks,notice,exclusive,fold_limits,requires_open,visor_limits,seat_stroke_mm,thigh_stroke_mm,armrest_stroke_mm,insert_travel_mm,files,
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
data.inventory=crc32(Buffer.from(parts.map(p=>p.component_id+"="+p.stl_crc32+"\n").join("")));
const openingsPath="references/openings/";
if(fs.existsSync(path.join(root,openingsPath,"index.json"))){
  const table=JSON.parse(input(openingsPath+"index.json"));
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
    group.dxf=input(openingsPath+group.file).toString("utf8");
    assert(group.samples.every((row,i)=>row[0]===i/10),name+" angle labels");
  }
  data.reach={nominal:table.nominal,openings:table.openings};
}
const cargoPath="references/cargo/";
if(fs.existsSync(path.join(root,cargoPath,"index.json"))){
  const table=JSON.parse(input(cargoPath+"index.json"));
  assert.equal(table.units,"mm");
  assert.equal(table.fit_verified,false);
  assert.deepEqual(Object.keys(table.sections).sort(),["divider","floor","folded","stowed"]);
  for(const [name,r] of Object.entries(table.sections)){
    assert.equal(r.file,name+".dxf");assert(Number.isFinite(r.station_mm));
    assert.equal(r.axis,name==="floor"?"z":"y");
    for(const [k,v] of Object.entries(r.settings))assert.equal(channels[k].max,v);
    r.dxf=input(cargoPath+r.file).toString("utf8");
    assert(r.dxf.includes("P2 component sections in mm")&&r.dxf.includes("cargo-load-floor"));
  }
  data.cargo=table.sections;
}
const gaugePath="references/phone/";
function phoneTrial(folder){
  const spec=JSON.parse(input(folder+"path.json"));
  assert(spec.fit_verified===false&&spec.units==="mm"&&spec.path_mm.length===3);
  if(spec.moves){
    assert.equal(spec.moves.length,2);
    for(const [j,move] of spec.moves.entries()){
      assert.equal(move.stl,j?"landed.stl":"approach.stl");
      assert.equal(move.report,j?"slide.json":"lowering.json");
      const result=JSON.parse(input(folder+move.report));
      assert(result.fit_verified===false&&result.continuous_sweep===true&&result.component_count===parts.length);
      assert.equal(result.candidate.file,move.stl);
      assert.deepEqual(result.critical_pair,move.critical_pair);
      assert.equal(result.encountered_components,move.encountered_components);
      assert(result.travel_mm.every((d,i)=>Math.abs(d-(spec.path_mm[j+1][i]-spec.path_mm[j][i]))<1e-8));
      assert(stockFiles.has(result.critical_pair.component_id));
      if(move.section){
        const cut=move.section;
        assert.equal(cut.file,j?"slide.dxf":"lowering.dxf");
        assert.equal(cut.component_id,move.critical_pair.component_id);
        assert(vector(cut.normal)&&vector(cut.horizontal));
        assert(Math.abs(Math.hypot(...cut.normal)-1)<1e-7);
        assert(Math.abs(Math.hypot(...cut.horizontal)-1)<1e-7);
        for(const point of [move.critical_pair.on_candidate_mm,move.critical_pair.on_component_mm]){
          assert(Math.abs(point.reduce((v,x,i)=>v+x*cut.normal[i],0)-cut.station_mm)<1.e-5);
        }
        for(const region of [cut.component,cut.block])assert(region.length&&region.every(p=>p.length>=3&&p.every(q=>vector(q,2))));
        cut.dxf=input(folder+cut.file).toString("base64");
      }
      move.start=input(folder+move.stl).toString("base64");
    }
    const hit=spec.moves.findIndex(m=>m.encountered_components>0);
    assert.equal(spec.complete_in_model,hit===-1);
    if(hit>=0){
      assert.equal(spec.first_stop.move,hit);
      assert.equal(spec.first_stop.fraction,spec.moves[hit].critical_pair.fraction);
    }
  }
  return {...spec,installed:input(folder+"installed.stl").toString("base64"),
           print:input(folder+"block.3mf").toString("base64")};
}
if(fs.existsSync(path.join(root,gaugePath+"path.json"))){
  data.phone=phoneTrial(gaugePath);
  if(fs.existsSync(path.join(root,gaugePath+"large/path.json"))){
    data.phone.large=phoneTrial(gaugePath+"large/");
    assert(data.phone.complete_in_model&&!data.phone.large.complete_in_model);
  }
}
const figure=input("dimensions.svg").toString();
assert(/^<svg\s/.test(figure)&&!/<(?:script|image|foreignObject|use)\b|\bon\w+\s*=|javascript:/i.test(figure),"Expected generated dimension sheet");
const bundle=await build({entryPoints:[path.join(here,"inspector.js")],bundle:true,platform:"browser",
  format:"iife",target:"es2022",minify:true,write:false,legalComments:"inline"});
const [head,tail]=source("template.html")
  .replace("connect-src 'none'",singles?"connect-src 'self'":"connect-src 'none'")
  .replace("<!--CHANGES-->",()=>recentChanges())
  .replace("/*CSS*/",()=>source("style.css")).replace("<!--FIGURE-->",()=>figure)
  .replace("/*PROGRAM*/",()=>"/*! "+source("node_modules/three/LICENSE")+"\n"+source("node_modules/animejs/LICENSE.md")+" */\n"+
    bundle.outputFiles[0].text.replace(/<\/script/gi,"<\\/script")).split("<!--BLOBS-->");
assert(tail&&head);
const output=path.join(root,"Open model.html");
const staging=output+"."+process.pid+".tmp";
const blobs=new Map(), materials=new Map();
function blob(fd,bytes){
  const key=sha(bytes);
  if(!blobs.has(key)){
    // Comments inside inert templates keep binary strings out of body text,
    // the accessibility tree and executable JavaScript.
    const name="b"+blobs.size;
    blobs.set(key,name);
    fs.writeFileSync(fd,'<template id="'+name+'"><!--'+gzipSync(bytes,{level:5}).toString("base64")+'--></template>\n');
  }
  return blobs.get(key);
}
function gauges(fd){
  for(const name of ["door-right","hood-right"]){
    const folder="gauges/"+name+"/";
    if(!fs.existsSync(path.join(root,folder+"profile.json")))continue;
    const g=JSON.parse(input(folder+"profile.json"));
    const id=g.contact_surface?.component_id, frame=g.local_to_vehicle;
    assert(g.source.startsWith("Reconstructed")&&parts.some(p=>p.component_id===id)&&
      ["x","y","z","origin_mm"].every(k=>vector(frame[k])), "Expected a selected reconstructed component gauge");
    data.gauges.push({name,frame,id,view:g.view,x:g.station_mm,start:g.start_mm,end:g.end_mm,
      blob:blob(fd,input(folder+"gauge.stl"))});
  }
  for(const name of ["door-right","hood-right"]){
    const folder="coupons/"+name+"/";
    if(!fs.existsSync(path.join(root,folder+"coupon.json")))continue;
    const report=JSON.parse(input(folder+"coupon.json"));
    const sheet=report.source?.sheet, id=sheet?.component_id;
    assert(report.fit_verified===false&&report.units==="mm"&&report.source.kind==="part"&&
      stockFiles.has(id)&&stockFiles.get(id).stl_crc32===sheet.stl_crc32,
      "Sample must match this vehicle and drawing");
    const sample=(side)=>{
      const frame=report[side].bed_to_vehicle;
      assert(["x","y","z","origin_mm"].every(k=>vector(frame[k])));
      return {frame,blob:blob(fd,input(folder+side+".stl")),
        print:blob(fd,input(folder+side+".3mf"))};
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
    const blocks=[predict(attribute(N,"VEC3",5126,12,v)),predict(attribute(A,"VEC3",5126,12,v))];
    if(C!==undefined)blocks.push(attribute(C,"VEC4",5121,4,v));
    if(U!==undefined)blocks.push(attribute(U,"VEC2",5126,8,v));
    blocks.push(indices(attribute(p.indices,"SCALAR",5125,4,i),v));
    const binary=Buffer.concat(blocks);
    const rec={...e,mat:materials.get(str),v,i,min,max,color:C!==undefined,uv:U!==undefined,blob:blob(fd,binary)};
    const print=ids.has(id)&&id!==selected?wheelFiles?.[id]?.[e.component_id]:stockFiles.get(e.component_id);
    if(print?.stl){
      const stl=fs.readFileSync(path.join(root,print.stl));
      assert(crc32(stl)===print.stl_crc32,"Changed STL "+print.stl);
      const pos=attribute(N,"VEC3",5126,12,v),idx=attribute(p.indices,"SCALAR",5125,4,i);
      const correction=encodeSTL(new Float32Array(pos.buffer,pos.byteOffset,3*v),
        new Uint32Array(idx.buffer,idx.byteOffset,i),stl,e.component_id,!!wheelFiles);
      rec.mm=blob(fd,correction);
      rec.stl=print.stl;
      if(wheelFiles)rec.stl_crc32=print.stl_crc32;
    }else if(wheelFiles&&parts[0].individual_stl)throw Error("Missing component file "+id+" / "+e.component_id);
    records.push(rec);
  }
  for(const key of g.scenes[0].nodes)visit(key);
  assert(visited.size===g.nodes.length&&records.length===g.meshes.length);
  console.log(id,records.length,"components,",records.reduce((n,r)=>n+r.i/3,0),"triangles");
}
const fd=fs.openSync(staging,"wx");
try{
  try{
    fs.writeFileSync(fd,head);
    for(const id of ["exterior","cabin",...ids])layer(fd,id);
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
        if(p.evidence)r.evidence=p.evidence;
        link(r,p.native_step);
        single(id,r);
      }
      assemblies(id,all);
    }
    if(kits)assert.equal(checkedSets.size,kits.unique_files);
    if(singles)assert.equal(checked.size,singles.unique_files);
    gauges(fd);
    const proof="references/door-sweep/inspection.glb";
    if(fs.existsSync(path.join(root,proof))){
      const bytes=input(proof);
      const info=JSON.parse(bytes.toString("utf8",20,20+bytes.readUInt32LE(12))).extras.p2_inspection;
      assert(info.catalogue_crc32===data.inventory&&info.wheel===selected&&info.fit_verified===false&&
        info.guard?.witness?.origin==="between samples"&&info.critical?.state==="overlap","Stale door sweep example");
      const dxf=info.section?input("references/door-sweep/inspection.dxf").toString("base64"):null;
      data.gauges.push({name:"sweep",check:true,dxf,blob:blob(fd,bytes)});
    }
    validateReferences(data.layers);
    validateAssemblies(data.layers,drawings);
    validateFuses(data.layers);
    const manifest=blob(fd,Buffer.from(JSON.stringify(data)));
    fs.writeFileSync(fd,tail.replace("MANIFEST_ID",manifest));
  }finally{fs.closeSync(fd);}
  fs.renameSync(staging,output);
}catch(error){
  fs.rmSync(staging,{force:true});
  throw error;
}
console.log("Standalone model,",blobs.size,"unique blocks,",(fs.statSync(output).size/1048576).toFixed(1),"MiB");
