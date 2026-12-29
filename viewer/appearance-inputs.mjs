// Run once in a fresh derived project directory before building the viewer:
//   node viewer/appearance-inputs.mjs PROJECT [--references]
// PROJECT contains the matching reports/parts.json and parts/stl/ tree.
// Only pass --references after staging matching regenerated studies. The
// switch requires the installed console trials and their project report.
// A listed study must include the companion files its index refers to.
//   node viewer/build.mjs NATIVE OUTPUT PROJECT
//   node viewer/stream.mjs OUTPUT SITE
// Omit PROJECT from build.mjs for a stand-alone display and surface build.
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import {crc32} from "node:zlib";
import fs from "node:fs";
import {join} from "node:path";
import {sharedOwner} from "./project-model-owners.mjs";
import {exteriorHash} from "./appearance-package.mjs";

const [root,option,...extra]=process.argv.slice(2);
assert(root&&(!option||option==="--references")&&!extra.length,"Expected PROJECT [--references]");
const sha=b=>createHash("sha256").update(b).digest("hex");
const report=fs.readFileSync(join(root,"reports/parts.json"));
const {units,axes,fit_verified,component_count,installed_solid_count,components,wheel}=JSON.parse(report);
assert(units==="mm"&&axes==="+X rearward, +Y vehicle right, +Z up"&&fit_verified===false);
assert.equal(components.length,component_count);
const records=new Map(components.map(r=>[r.component_id,r]));
assert.equal(records.size,components.length);
const files={"reports/parts.json":sha(report)},parts=Object.create(null);
for(const r of components){
  const {component_id:id,assembly_id:assembly,solid_source:source,stl:file}=r;
  assert(/^[a-z0-9_-]+$/.test(id)&&/^[a-z0-9_-]+$/.test(assembly)&&r.fit_verified===false,id);
  if(source==="alias"){
    const owner=records.get(sharedOwner(id));
    assert(owner?.individual_stl&&r.shared_owner===owner.component_id&&assembly===owner.assembly_id&&
      r.motion_track===owner.motion_track&&r.individual_stl===false&&!file&&!r.geometry,id);
    continue;
  }
  assert(["exterior","translated","fitted","unchanged"].includes(source)&&r.individual_stl,id);
  assert.equal(file,"parts/stl/"+assembly+"/"+id+".stl");
  const bytes=fs.readFileSync(join(root,file));
  assert.equal(crc32(bytes),r.stl_crc32,"Changed solid "+id);
  assert.equal(bytes.readUInt32LE(80),r.geometry.triangles,id);
  assert.equal(bytes.length,84+50*r.geometry.triangles,id);
  parts[id]={file,sha256:sha(bytes)};
}
assert.equal(installed_solid_count,Object.keys(parts).length,"Installed solid count");
if(option){
  const summary="reports/project-references.json",bytes=fs.readFileSync(join(root,summary));
  const {sha256,inputs}=JSON.parse(bytes);
  assert.equal(inputs.catalogue_links,component_count);
  assert.equal(inputs.installed_solid_count,installed_solid_count);
  assert.equal(inputs.shared_references,component_count-installed_solid_count);
  files[summary]=sha(bytes);
  for(const folder of ["references/phone/","references/phone/large/"]){
    for(const name of ["path.json","lowering.json","slide.json","approach.stl","landed.stl",
      "lowering.dxf","slide.dxf","installed.stl","block.3mf"]){
      const key=folder+name;
      files[key]=sha(fs.readFileSync(join(root,key)));
      assert.equal(files[key],sha256[key],"Mismatched console study "+key);
    }
  }
  const names=["reports/dimensions.json","dimensions.svg","references/door-sweep/inspection.glb","references/door-sweep/inspection.dxf"];
  const cad="reports/project-step.json";
  if(fs.existsSync(join(root,cad))){
    names.push(cad);
    const {assemblies}=JSON.parse(fs.readFileSync(join(root,cad)));
    for(const {file} of Object.values(assemblies)){
      assert(/^cad\/[a-z0-9_-]+\.step$/.test(file));
      names.push(file);
    }
  }
  for(const key of ["openings","cargo"]){
    const dir="references/"+key+"/",name=dir+"index.json";
    if(!fs.existsSync(join(root,name)))continue;
    names.push(name);
    const data=JSON.parse(fs.readFileSync(join(root,name)));
    for(const {file} of Object.values(data.openings||data.sections)){
      assert(/^[a-z0-9_-]+\.dxf$/.test(file));
      names.push(dir+file);
    }
  }
  for(const key of ["door-right","hood-right"]){
    const gauge="gauges/"+key+"/",sample="coupons/"+key+"/";
    names.push(gauge+"profile.json",gauge+"gauge.stl",sample+"coupon.json");
    for(const side of ["positive","negative"])for(const ext of ["stl","3mf"])names.push(sample+side+"."+ext);
  }
  for(const name of names)if(fs.existsSync(join(root,name)))files[name]=sha(fs.readFileSync(join(root,name)));
}
const manifest={version:1,exterior_sha256:exteriorHash,wheel,files,parts};
fs.writeFileSync(join(root,"viewer-inputs.json"),JSON.stringify(manifest)+"\n",{flag:"wx"});
console.log("Checked",Object.keys(parts).length,"installed solids and",Object.keys(files).length,"reference files including the parts report");
