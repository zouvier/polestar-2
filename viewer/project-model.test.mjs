// Pack tests run with node --test. To check an actual frozen model too:
// node viewer/project-model.test.mjs <native-model-dir> <project-model-dir>
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import {join} from "node:path";
import {createHash} from "node:crypto";
import {projectExterior} from "./project-model.mjs";
import {sharedOwner} from "./project-model-owners.mjs";
import {exteriorHash,exteriorPackage} from "./appearance-package.mjs";
import {fileURLToPath} from "node:url";

const pack=fileURLToPath(new URL("./project-exterior/",import.meta.url));
const digest=data=>createHash("sha256").update(data).digest("hex");
const read=file=>JSON.parse(fs.readFileSync(file));

test("same exterior groups, splits, optical insert and screens as the viewer",()=>{
  const {decoded}=exteriorPackage(pack);
  const ids=new Set(decoded.map(g=>g.id));
  for(const prefix of ["door-frames-front-door-upper-moulding","door-frames-rear-door-sash-outer-pressing",
    "door-frames-rear-door-upper-moulding","cladding-front-wheel-flare","mirrors-lower-shroud"])
    for(const side of ["l","r"])ids.add(prefix+"-"+side);
  const {byId,descriptor}=projectExterior(ids);
  const entries=[...byId.values()].flat(),groups=entries.filter(s=>s.source==="project");
  assert.equal(descriptor,exteriorHash);
  assert.equal(decoded.length,354);
  assert.equal(byId.size,231);
  assert.equal(groups.length,364);
  assert.equal(entries.length-groups.length,4);
  const counts=new Array(decoded.length).fill(0);
  for(const {group,geo} of groups)counts[group]+=geo.index.count;
  assert.deepEqual(counts,decoded.map(g=>g.index.length));
  assert.equal(counts.reduce((a,n)=>a+n/3,0),530350);
  const reverse=groups.filter(s=>s.skin==="reverseAtlas");
  assert.equal(reverse.length,1);
  const [{id,geo,group}]=reverse;
  assert.equal(id,"headlights-guide-backing-l");
  const ref=decoded[group];
  assert.deepEqual(geo.attributes.position.array,ref.position);
  assert.deepEqual(geo.attributes.uv.array,ref.uv);
  assert.deepEqual(geo.attributes.normal.array,ref.normal.map(x=>-x));
  assert.deepEqual(geo.index.array,ref.index.map((_,i)=>ref.index[i+2-2*(i%3)]));
  ids.delete("panels-hood");
  assert.throws(()=>projectExterior(ids),/Unknown exterior component/);
});

test("shared links preserve the side and reject an unassigned ID",()=>{
  for(const side of ["l","r"]){
    assert.equal(sharedOwner("tail-lamps-brake-cell-5-"+side),"tail-lamps-brake-prism-5-"+side);
    assert.equal(sharedOwner("cowl-hardware-wiper-blade-rubber-"+side),"cowl-hardware-wiper-blade-rail-"+side);
  }
  assert.throws(()=>sharedOwner("panels-hood"),/No project surface/);
});

// Independent readback. Compare the binary attribute views, not just the
// bounding boxes or an inventory count. Retain no car-sized binary copies.
function open(file){
  const fd=fs.openSync(file,"r");
  function at(offset,size){
    const b=Buffer.allocUnsafe(size);
    assert.equal(fs.readSync(fd,b,0,size,offset),size);
    return b;
  }
  const header=at(0,20),length=header.readUInt32LE(12),g=JSON.parse(at(20,length));
  assert.equal(header.readUInt32LE(8),fs.fstatSync(fd).size);
  assert.equal(g.extras.fit_verified,false);
  assert(g.extras.model_use&&g.buffers.length===1&&!g.buffers[0].uri);
  function view(key){
    const v=g.bufferViews[key];
    return at(28+length+(v.byteOffset||0),v.byteLength);
  }
  const images=(g.images||[]).map(img=>{
    assert.equal(img.mimeType,"image/png");
    assert(!img.uri);
    return digest(view(img.bufferView));
  });
  function finish(primitive){
    const mat=structuredClone(g.materials[primitive.material]);
    for(const texture of [mat.pbrMetallicRoughness.baseColorTexture,mat.emissiveTexture]){
      if(texture)texture.index=images[g.textures[texture.index].source];
    }
    return mat;
  }
  return {g,finish,bytes:k=>view(g.accessors[k].bufferView),close:()=>fs.closeSync(fd)};
}

const [native,project]=process.argv.slice(2);
if(native&&project)test("assembled model, owner map, layers and parked pose agree",()=>{
  const map=read(join(project,"project-map.json")),car=open(join(project,"vehicle.glb"));
  const {components}=read(join(native,"reports/parts.json"));
  const {g}=car;
  assert.equal(g.extras.project_exterior_sha256,exteriorHash);
  assert.equal(map.descriptor_sha256,exteriorHash);
  assert.equal(map.units,"m");
  assert.equal(map.axes,"glTF");
  assert.equal(components.length,5634);
  assert.equal(Object.keys(map.parts).length,components.length);
  assert.equal(new Set(components.map(p=>p.assembly_id)).size,129);
  assert.equal(map.surfaces.length,5534);
  assert.equal(map.surfaces.reduce((n,s)=>n+s.triangles,0),18656144);
  const seen=new Set();
  for(const r of components){
    const id=r.component_id,p=map.parts[id],n=g.nodes[p.node];
    assert.equal(n.extras.component_id,id);
    // The native JSON writer can spell a zero offset as -0.
    for(const field of ["assembly_id","motion_track","explode_mm","stack_mm","fit_verified"])
      assert.equal(JSON.stringify(n.extras[field]),JSON.stringify(r[field]),id+" "+field);
    assert.deepEqual(n.translation||[0,0,0],p.translation);
    if(p.geometry==="shared"){
      const owner=sharedOwner(id);
      assert.equal(n.mesh,undefined);
      assert.equal(n.extras.individual_stl,false);
      assert.equal(n.extras.shared_owner,owner);
      assert.equal(map.parts[owner].assembly_id,p.assembly_id);
      assert.deepEqual(p.surfaces,map.parts[owner].surfaces);
      continue;
    }
    assert.deepEqual(p.owners,[id]);
    assert.equal(g.meshes[n.mesh].primitives.length,p.surfaces.length);
    for(const [i,k] of p.surfaces.entries()){
      assert(!seen.has(k));seen.add(k);
      const s=map.surfaces[k],q=g.meshes[n.mesh].primitives[i];
      assert.deepEqual([s.id,s.mesh,s.primitive,s.node],[id,n.mesh,i,p.node]);
      assert.deepEqual(s.translation,p.translation);
      assert.equal(s.materialIndex,q.material);
      assert.equal(s.material,g.materials[q.material].name);
      assert.equal(s.triangles,g.accessors[q.indices].count/3);
    }
  }
  assert.equal(seen.size,map.surfaces.length);
  assert.equal(g.meshes.length,5396);
  for(const side of ["l","r"]){
    assert.equal(map.parked["front-seat-"+side],55);
    assert(Math.abs(map.parts["front-seats-seatback-shell-"+side].translation[0]-.1188)<1e-9);
    assert.equal(map.parts["front-seats-gold-webbing-"+side].translation[0],0);
  }
  assert(g.images.some(img=>img.name==="ZOUVIER"));
  for(const s of map.surfaces.filter(s=>s.skin==="glass"||s.skin==="roof")){
    const m=g.materials[s.materialIndex];
    assert(m.doubleSided&&m.extensions.KHR_materials_transmission.transmissionFactor===1);
  }
  const covered=new Set();
  for(const layer of ["exterior","cabin",map.wheel]){
    const file=open(join(project,"layers",layer+".glb"));
    try{
      for(const n of file.g.nodes){
        const id=n.extras?.component_id;
        if(!id)continue;
        const p=map.parts[id],stock=g.nodes[p.node];
        assert(!covered.has(id));covered.add(id);
        assert.equal(p.layer,layer);
        // Wheel layers are copied byte for byte. A self-owner is implicit.
        const metadata=layer===map.wheel?{...n.extras,project_owner:id}:n.extras;
        assert.deepEqual(JSON.parse(JSON.stringify(metadata)),stock.extras);
        assert.deepEqual(n.translation,stock.translation);
        if(n.mesh===undefined){assert.equal(stock.mesh,undefined);continue;}
        const primitives=file.g.meshes[n.mesh].primitives;
        assert.equal(primitives.length,p.surfaces.length);
        for(const [i,q] of primitives.entries()){
          const original=g.meshes[stock.mesh].primitives[i];
          assert.deepEqual(file.finish(q),car.finish(original));
          assert.deepEqual(Object.keys(q.attributes).sort(),Object.keys(original.attributes).sort());
          for(const [key,k] of Object.entries({...q.attributes,indices:q.indices})){
            const source=key==="indices"?original.indices:original.attributes[key];
            assert(file.bytes(k).equals(car.bytes(source)),id+" "+key);
          }
        }
      }
    }finally{file.close();}
  }
  car.close();
  assert.equal(covered.size,components.length);
});
