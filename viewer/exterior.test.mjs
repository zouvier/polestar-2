import assert from "node:assert/strict";
import test from "node:test";
import {createHash} from "node:crypto";
import {gzipSync} from "node:zlib";
import {BoxGeometry,DoubleSide,Matrix4,Mesh,MeshStandardMaterial,Texture,TextureLoader} from "three";
import {decodeExterior,encodeExterior} from "./exterior-codec.js";
import {loadExterior,retain} from "./exterior.js";
import {position,posedMatrix,verifiedBytes} from "./geometry.js";
import {fitInterior} from "./interior-fit.js";

const hash=b=>createHash("sha256").update(b).digest("hex");
const record=(component_id,group="Panels",layer="exterior")=>({component_id,class:group,layer});
function part(r){
  const m=new Mesh(new BoxGeometry(),new MeshStandardMaterial());
  m.name=r.component_id;m.userData.record=r;
  return m;
}
const triangle=()=>{
  const words=new Uint32Array(27);
  new Float32Array(words.buffer).set([
    0,-0,.342, -1,.1,.895, 2,1.5,.2,
    .2,0,-.98, .2,0,-.98, .2,0,-.98,
    1,0, 0,1, .5,.5
  ]);
  words.set([2,0,1],24);
  return words;
};

test("exterior codec preserves float bits, split normals, UVs and local indices",()=>{
  const a=triangle(),b=triangle();
  b[2]=0x00000001;
  const words=new Uint32Array([...a,...b]);
  const layout=[[3,3,"paint","left"],[3,3,"paint","right"]];
  const payload=encodeExterior(words,layout);
  const [left,right]=decodeExterior(payload,layout);
  assert.deepEqual(new Uint32Array(left.position.buffer),words);
  assert(Object.is(left.position[1],-0));
  assert.deepEqual(right.index,new Uint32Array([2,0,1]));
  assert.equal(right.normal.length,9);
  assert.equal(right.uv.length,6);
  assert.throws(()=>decodeExterior(payload.subarray(4),layout));
  assert.throws(()=>decodeExterior(payload,[[Infinity,3]]));
  assert.throws(()=>decodeExterior(payload,[[3,4]]));
  words[26]=3;
  assert.throws(()=>decodeExterior(encodeExterior(words,layout),layout),/index/);
});

test("bodywork leaves native internals, wheels, trim, sensors and wiring accessible",()=>{
  for(const [id,group] of [
    ["window-lifts-front-door-cable-l","Window lifts"],["bulkhead-fittings-heater-valve","Bulkhead fittings"],
    ["door-hardware-front-door-lock-l","Door hardware"],["end-supports-front-tow-eye-sleeve-r","End supports"],
    ["smartzone-performance-plaque","SmartZone"],["smartzone-sensor-cover","SmartZone"],
    ["front-bumper-front-tow-eye-cap-r","Front bumper"],["front-bumper-parking-loom-crossover","Front bumper"],
    ["rear-bumper-plate-insert","Rear bumper"],["mirrors-mirror-door-loom-l","Mirrors"],
    ["cowl-hardware-wiper-motor-can","Cowl hardware"],["underbody-front-service-shield","Underbody"]
  ])assert(retain(record(id,group)),id);
  assert(retain(record("cockpit","Panels","cabin")));
  assert(retain(record("tyre","Panels","factory20")));
  assert(!retain(record("panels-hood")));
  assert(!retain(record("badges-nose-star-a","Badges")));
  assert(!retain(record("smartzone-smartzone-face","SmartZone")));
});

test("missing and changed blocks are rejected and a new request can recover",async t=>{
  const data=Buffer.from("verified fixture"),id=hash(data);
  let calls=0;
  t.mock.method(globalThis,"fetch",async (url,options)=>{
    assert.equal(url,"blocks/"+id+".bin");
    assert.equal(options.mode,"same-origin");
    ++calls;
    if(calls===1)return new Response(null,{status:404});
    return new Response(calls===2?"changed":data);
  });
  assert.throws(()=>verifiedBytes("invalid"));
  await assert.rejects(verifiedBytes(id),/unavailable/);
  await assert.rejects(verifiedBytes(id),/changed/);
  const [a,b]=await Promise.all([verifiedBytes(id),verifiedBytes(id)]);
  assert.equal(calls,3);
  assert.equal(a,b);
  assert.deepEqual(a,new Uint8Array(data));
});

test("required exterior keeps all owner surfaces and follows hazard pulses",async t=>{
  const guide={...record("guide","Headlights"),signal:"front"},star=record("star","Badges");
  const layout=[[3,3,"drl",guide.component_id],[3,3,"badge",star.component_id],[3,3,"paint",star.component_id]];
  const blocks=new Map();
  const save=b=>{const id=hash(b);blocks.set("blocks/"+id+".bin",b);return id;};
  const data=encodeExterior(new Uint32Array(layout.flatMap(()=>[...triangle()])),layout);
  const manifest={version:1,layout,geometry:[save(gzipSync(data))],base:save("color"),mask:save("mask")};
  let block=null;
  const saved=globalThis.document;
  globalThis.document={getElementById:id=>id==="exterior"?block:id==="groups"?{}:null};
  t.after(()=>{if(saved===undefined)delete globalThis.document;else globalThis.document=saved;});
  t.mock.method(globalThis,"fetch",async url=>new Response(blocks.get(url)));
  t.mock.method(TextureLoader.prototype,"loadAsync",async()=>new Texture());
  await assert.rejects(loadExterior(),/Missing project exterior/);
  block={textContent:JSON.stringify(manifest)};
  const detail=record("smartzone-shield-cassette","SmartZone");
  const src={exterior:hash(block.textContent),layers:{exterior:[guide,star,record("smartzone-vent-vanes"),record("front-bumper-lower-grille-duct"),record("front-bumper-chin-inset"),detail,record("smartzone-lower-shield-surround","SmartZone")]},
    materials:["Daytime LED","Magnesium","Wheel liner"].map(name=>({name}))};
  layout.push([3,3,"paint","smartzone-lower-shield-surround"]);
  manifest.geometry=[save(gzipSync(encodeExterior(new Uint32Array(layout.flatMap(()=>[...triangle()])),layout)))];
  block.textContent=JSON.stringify(manifest);
  await assert.rejects(loadExterior(src),/changed/);
  src.exterior=hash(block.textContent);
  let pulse=false;
  const skin=await loadExterior(src,r=>{
    const mat=new MeshStandardMaterial();
    if(r.signal&&pulse)mat.emissive.setRGB(6,1,0);
    return mat;
  });
  const native=part(record("window-lifts-front-door-cable-l","Window lifts"));
  const lamp=part(guide),badge=part(star);
  const scene=skin.compose([lamp,badge,native]);
  skin.tint();
  assert.equal(scene[0].userData.record,guide);
  assert.equal(scene[1].userData.finish.finish_role,"paint");
  assert.equal(scene.at(-1),native);
  const paint=scene[1].material;
  for(pulse of [true,false,true,false]){
    skin.signals();
    assert.deepEqual(skin.stats().lit,pulse?["guide"]:[]);
    assert.equal(scene[1].material,paint);
  }
  assert.deepEqual(skin.compose([badge]),scene.slice(1,3));
  assert.deepEqual(skin.compose([lamp,native]),[scene[0],native]);
  assert.deepEqual(skin.part(star,badge),scene.slice(1,3));
  assert.deepEqual(skin.compose([], [guide,star]),scene.slice(0,3));
  const alias=part(detail),owner=skin.owner(detail);
  assert.equal(owner.component_id,"smartzone-lower-shield-surround");
  const [parent]=skin.compose([alias]);
  assert.notEqual(parent,alias);assert.equal(parent.userData.record,owner);
  assert.deepEqual(skin.compose([], [detail,owner]),[parent]);
  const screen=part(src.layers.exterior[2]);
  const screens=skin.compose([screen]);
  assert.equal(screens.length,2);
  assert(screens.every(m=>m.geometry.boundingBox&&m.geometry.boundingSphere));
  const coat=new MeshStandardMaterial();
  skin.apply(coat,"paint",true);
  assert.equal(coat.side,DoubleSide);
  // Loaded, isolated and cabin views all use the same copy. Repeated
  // poses may never compound the fit or touch native inspection buffers.
  const trim=part({...record("door-trim-front-door-waist-return-l","Door trim","cabin"),
    motion_track:"door",explode_mm:[50,0,0],stack_mm:[0,0,100]});
  const [display]=skin.compose([trim]);
  assert.notEqual(display,trim);
  assert.equal(display.geometry,trim.geometry);
  const poses={door:new Matrix4().makeRotationY(Math.PI/2)};
  const expected=poses.door.clone().multiply(new Matrix4().makeTranslation(0,-.028,-.03));
  for(let i=0;i<3;i++){
    assert.equal(skin.compose([lamp,trim]).at(-1),display);
    position(display,trim.userData.record,poses,0,0);
    assert.deepEqual(display.matrix,expected);
    position(display,trim.userData.record,poses,100,100);
    assert.deepEqual(display.matrix,new Matrix4().makeTranslation(.05,.1,0).multiply(expected));
    assert(trim.matrix.equals(new Matrix4()));
  }
  skin.release();
  assert.equal(skin.stats().retained,0);
});

test("mounted pivots and moving links keep one frame through travel and framing",()=>{
  for(const [fixed,moving] of [
    [record("pillar-hardware-front-upper-hinge-spindle-l","Pillar hardware"),record("door-hardware-front-door-upper-hinge-leaf-l","Door hardware")],
    [record("charging-flap-hinge-shaft","Charging"),record("flap-carrier-inlet-swing-arm","Flap carrier")],
    [record("hatch-linkage-gate-drive-lower-pin-r","Hatch linkage"),record("hatch-linkage-gate-drive-barrel-r","Hatch linkage")],
    [record("bonnet-hardware-hood-forward-spindle-l","Bonnet hardware"),record("bonnet-hardware-hood-hinge-forward-link-l","Bonnet hardware")]
  ]){
    moving.motion_track="joint";
    const a=part(fixed),b=part(moving);
    for(const m of [a,b]){
      fitInterior(m.userData.record,m);
      m.userData.seat=m.matrix.clone();
    }
    assert(!a.matrix.equals(new Matrix4()));
    for(const angle of [0,.32,1.1,0]){
      const poses={joint:new Matrix4().makeRotationX(angle)};
      const frame=posedMatrix(b,moving,poses);
      position(b,moving,poses,0,0);
      assert.deepEqual(b.matrix,frame);
      assert.deepEqual(frame,a.matrix.clone().multiply(poses.joint));
    }
  }
});

test("post clearance fits only display pressings and preserves seat belt mounts",()=>{
  for(const [side,sign] of [["l",1],["r",-1]]){
    for(const [name,coarse] of [["b-pillar",false],["b-pillar-inner",false],["b-pillar-inner",true]]){
      const r=record("aperture-supports-"+name+"-"+side,"Aperture supports");
      const mesh=part(r),source=mesh.geometry;
      source.scale(.01,.02,.01).translate(2.5,.4,sign*.775);
      const before=source.attributes.position.array.slice();
      r.v=source.attributes.position.count+(coarse?10:0);
      fitInterior(r,mesh);
      assert.notEqual(mesh.geometry,source);
      assert.deepEqual(source.attributes.position.array,before);
      assert.deepEqual(mesh.geometry.index.array,source.index.array);
      assert(mesh.matrix.equals(new Matrix4()));
      const {position,normal}=mesh.geometry.attributes;
      for(let i=0;i<position.count;i++){
        assert.equal(position.getX(i),before[3*i]);
        assert.equal(position.getY(i),before[3*i+1]);
        const expected=.760+.2*(sign*before[3*i+2]-.760)-(coarse?.015:0);
        assert(Math.abs(sign*position.getZ(i)-expected)<1e-6);
        assert(Number.isFinite(normal.getZ(i)));
      }
      assert(mesh.geometry.boundingBox&&mesh.geometry.boundingSphere);
    }
    for(const name of ["post-belt-guide-roller","post-belt-upper-runner","gold-webbing"]){
      const r=record("front-seats-"+name+"-"+side,"Front seats","cabin");
      const m=part(r),source=m.geometry;
      fitInterior(r,m);
      assert.equal(m.geometry,source);
      assert(m.matrix.equals(new Matrix4()));
    }
  }
});
