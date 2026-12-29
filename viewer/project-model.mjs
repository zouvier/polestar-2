// Build the parked, fully detailed car from the same component records,
// exterior surfaces and installed fits as the interactive viewer.
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import fs from "node:fs";
import {join,resolve} from "node:path";
import {fileURLToPath} from "node:url";
import {gunzipSync} from "node:zlib";
import {BufferAttribute,BufferGeometry,Matrix4,Mesh} from "three";
import {decodeExterior} from "./exterior-codec.js";
import {bindExterior} from "./exterior-bindings.js";
import {finishes,installedMesh,retain} from "./exterior.js";
import {screens} from "./intake.js";
import {poseMatrices,posedMatrix} from "./geometry.js";
import {parkedSettings} from "./appearance-parts.js";
import {exteriorHash} from "./appearance-package.mjs";
import {sharedOwner} from "./project-model-owners.mjs";
import {nativeGlb,glbWriter} from "./project-model-glb.mjs";
import {bakeTextures,projectMaterials} from "./project-model-materials.mjs";

const here=fileURLToPath(new URL(".",import.meta.url));
const sha=b=>createHash("sha256").update(b).digest("hex");
const json=path=>JSON.parse(fs.readFileSync(path));

export function projectExterior(records,dir=join(here,"project-exterior")){
  const buffer=fs.readFileSync(join(dir,"exterior.json"));
  assert.equal(sha(buffer),exteriorHash,"Unexpected project exterior");
  const {version,layout,geometry,base,mask}=JSON.parse(buffer);
  assert(version===1&&layout.length>0&&layout.length<=4096&&geometry.length>0&&geometry.length<=32);
  function block(hash){
    assert(/^[a-f0-9]{64}$/.test(hash));
    const b=fs.readFileSync(join(dir,"blocks",hash+".bin"));
    assert.equal(sha(b),hash,"Project exterior block mismatch");
    return b;
  }
  const bytes=gunzipSync(Buffer.concat(geometry.map(block)),{maxOutputLength:128*1024*1024});
  const groups=decodeExterior(bytes,layout);
  const surfaces=[];
  // Remember the source group even when a trim strip is split between owners.
  for(const [group,data] of groups.entries()){
    for(const {position,normal,uv,index,material:skin,id} of bindExterior([data],records)){
      assert(Object.hasOwn(finishes,skin));
      const geo=new BufferGeometry();
      for(const [key,a,size] of [["position",position,3],["normal",normal,3],["uv",uv,2]])
        geo.setAttribute(key,new BufferAttribute(a,size));
      geo.setIndex(new BufferAttribute(index,1));
      // glTF has no BackSide material. Reverse both winding and shading
      // normals for the one insert Three renders from its reverse side.
      if(skin==="reverseAtlas"){
        for(let k=0;k<index.length;k+=3){
          const a=index[k];index[k]=index[k+2];index[k+2]=a;
        }
        for(let k=0;k<normal.length;k++)normal[k]=-normal[k];
      }
      surfaces.push({id,geo,skin,source:"project",group});
    }
  }
  for(const [screen,{id,geometry:geo}] of screens().entries()){
    assert(records.has(id));
    surfaces.push({id,geo,skin:"baffle",source:"screen",screen});
  }
  return {byId:Map.groupBy(surfaces,s=>s.id),descriptor:exteriorHash,base:block(base),mask:block(mask)};
}

const zero=[0,0,0];
function translation(mesh,r,poses){
  const m=posedMatrix(mesh,r,poses),[x,y,z]=m.elements.slice(12,15);
  assert(m.equals(new Matrix4().makeTranslation(x,y,z)),"Unsupported parked rotation for "+r.component_id);
  return [x,y,z];
}

function assemble(native,writer,layer,context){
  const {g}=native,{out,primitive,material}=writer;
  const {layers,poses,parked,pack,textures,appearance,wheel}=context;
  const palette=projectMaterials(writer,g.materials,textures);
  const parts={},surfaces=[];
  out.extras={...g.extras,project_exterior_sha256:pack.descriptor,parked,
    appearance:{paint:appearance.paint,seats:appearance.seats},wheel};
  for(const [node,n] of out.nodes.entries()){
    if(n.mesh===undefined)continue;
    const original=g.meshes[n.mesh],p=original.primitives[0];
    const id=n.extras.component_id,v=g.accessors[p.attributes.POSITION].count;
    const r={...n.extras,layer:layers.get(id),v,uv:p.attributes.TEXCOORD_0!==undefined};
    assert(r.layer&&(!layer||r.layer===layer)&&!Object.hasOwn(parts,id)&&original.primitives.length===1,id);
    const retained=retain(r),bound=pack.byId.get(id)||[];
    const shared=!retained&&!bound.length,owner=shared?sharedOwner(id):id;
    const part=parts[id]={layer:r.layer,assembly_id:r.assembly_id,retained,owners:[owner],
      surfaces:[],node,translation:zero,geometry:shared?"shared":"project"};
    n.extras.project_owner=owner;
    delete n.mesh;
    if(shared){
      n.extras.individual_stl=false;
      n.extras.shared_owner=owner;
      continue;
    }
    const primitives=[];
    const mesh=out.meshes.push({...original,primitives})-1;
    n.mesh=mesh;
    function add(geo,finish,source,detail={}){
      const value=material(finish),entry={id,source,...detail,material:finish.name,materialIndex:value,
        triangles:geo.index.count/3,mesh,primitive:primitives.length,node,translation:part.translation};
      part.surfaces.push(surfaces.push(entry)-1);
      primitives.push(primitive(geo,value,{source,...detail}));
    }
    if(retained){
      const source=new Mesh(native.geometry(p),null);
      source.name=id;source.userData.record=r;
      const installed=installedMesh(source);
      part.geometry=installed.geometry===source.geometry?"native":"fitted";
      part.translation=translation(installed,r,poses);
      if(part.translation.some(Boolean))n.translation=part.translation;
      const mat=palette.retained(r,g.materials[p.material],installed.geometry);
      add(installed.geometry,mat,part.geometry);
    }
    if(bound.length){
      const offset=translation({},r,poses);
      // A cowl lining and its exterior skin share one part and one frame.
      if(retained)assert.deepEqual(offset,part.translation,id);
      else if(offset.some(Boolean))n.translation=part.translation=offset;
      for(const {geo,skin,source,group,screen} of bound){
        const finish=palette.exterior(r,skin,geo);
        add(geo,finish,source,{skin,group,screen});
      }
    }
  }
  for(const [id,part] of Object.entries(parts)){
    if(part.geometry!=="shared")continue;
    const owner=parts[part.owners[0]];
    assert(owner?.surfaces.length&&owner.geometry!=="shared"&&owner.assembly_id===part.assembly_id,id);
    assert.equal(out.nodes[owner.node].extras.motion_track,out.nodes[part.node].extras.motion_track,id);
    part.surfaces=owner.surfaces;
  }
  return {version:1,units:"m",axes:"glTF",file:"vehicle.glb",parked,wheel,
    descriptor_sha256:pack.descriptor,parts,surfaces};
}

function readNative(path,fn){
  const fd=fs.openSync(path,"r");
  try{return fn(nativeGlb(fd));}finally{fs.closeSync(fd);}
}
export async function buildProjectModel(root,dest){
  const report=name=>json(join(root,"reports",name+".json"));
  const {wheels:{id:wheel},appearance}=report("dimensions");
  const wheels=report("wheels").map(w=>w.id);
  assert(wheels.includes(wheel)&&wheels.every(k=>/^[a-z0-9_-]+$/.test(k)));
  const files=["vehicle.glb","project-map.json",...["exterior","cabin",...wheels].map(k=>"layers/"+k+".glb")];
  for(const file of files)assert(!fs.existsSync(join(dest,file)),"Output already exists: "+file);
  const motion=report("motion"),parked=parkedSettings(motion);
  assert(parked["front-seat-l"]===55&&parked["front-seat-r"]===55);
  const poses=poseMatrices(motion,parked);
  const layers=new Map(),records=new Map();
  let materials;
  for(const layer of ["exterior","cabin",wheel]){
    readNative(join(root,"layers",layer+".glb"),({g})=>{
      if(layer==="exterior")materials=g.materials;
      for(const n of g.nodes)if(n.mesh!==undefined){
        const id=n.extras.component_id;
        assert(/^[a-z0-9_-]+$/.test(id)&&!layers.has(id),id);
        layers.set(id,layer);
        if(layer==="exterior")records.set(id,n.extras);
      }
    });
  }
  const pack=projectExterior(records);
  const textures=await bakeTextures(pack,appearance,materials);
  const context={poses,parked,pack,textures,layers,appearance,wheel};
  fs.mkdirSync(join(dest,"layers"),{recursive:true});
  function model(file,layer){
    return readNative(join(root,file),native=>glbWriter(native,join(dest,file),
      writer=>assemble(native,writer,layer,context)));
  }
  const map=model("vehicle.glb");
  assert.equal(Object.keys(map.parts).length,layers.size);
  fs.writeFileSync(join(dest,"project-map.json"),JSON.stringify(map)+"\n",{flag:"wx"});
  for(const layer of ["exterior","cabin"])model("layers/"+layer+".glb",layer);
  for(const id of wheels){
    const file=join("layers",id+".glb");
    fs.copyFileSync(join(root,file),join(dest,file),fs.constants.COPYFILE_EXCL);
  }
  console.log(Object.keys(map.parts).length,"catalogue entries,",map.surfaces.length,
    "surfaces,",map.surfaces.reduce((s,a)=>s+a.triangles,0),"triangles");
}

if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)){
  assert(process.argv.length===4,"Usage: node viewer/project-model.mjs <native-model-dir> <output-dir>");
  await buildProjectModel(resolve(process.argv[2]),resolve(process.argv[3]));
}
