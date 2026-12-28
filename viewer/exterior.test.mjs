import assert from "node:assert/strict";
import test from "node:test";
import {createHash} from "node:crypto";
import {gzipSync} from "node:zlib";
import {BoxGeometry,Mesh,MeshStandardMaterial,Texture,TextureLoader} from "three";
import {decodeExterior,encodeExterior} from "./exterior-codec.js";
import {loadExterior,retain} from "./exterior.js";
import {verifiedBytes} from "./geometry.js";

const hash=b=>createHash("sha256").update(b).digest("hex");
const record=(component_id,group="Panels",layer="exterior")=>({component_id,class:group,layer});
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

test("optional exterior routes clicks to native records and follows hazard pulses",async t=>{
  const guide={...record("guide","Headlights"),signal:"front"},star=record("star","Badges");
  const layout=[[3,3,"drl",guide.component_id],[3,3,"badge",star.component_id]];
  const blocks=new Map();
  const save=b=>{const id=hash(b);blocks.set("blocks/"+id+".bin",b);return id;};
  const data=encodeExterior(new Uint32Array([...triangle(),...triangle()]),layout);
  const manifest={version:1,layout,geometry:[save(gzipSync(data))],base:save("color"),mask:save("mask")};
  let block=null;
  const saved=globalThis.document;
  globalThis.document={getElementById:id=>id==="exterior"?block:null};
  t.after(()=>{if(saved===undefined)delete globalThis.document;else globalThis.document=saved;});
  t.mock.method(globalThis,"fetch",async url=>new Response(blocks.get(url)));
  t.mock.method(TextureLoader.prototype,"loadAsync",async()=>new Texture());
  assert.equal(await loadExterior(),null);
  block={textContent:JSON.stringify(manifest)};
  const src={layers:{exterior:[guide,star,record("smartzone-vent-vanes"),record("front-bumper-lower-grille-duct"),record("front-bumper-chin-inset")]},
    materials:["Daytime LED","Magnesium","Wheel liner"].map(name=>({name}))};
  let pulse=false;
  const skin=await loadExterior(src,r=>{
    const mat=new MeshStandardMaterial();
    if(r.signal&&pulse)mat.emissive.setRGB(6,1,0);
    return mat;
  });
  const native=new Mesh(new BoxGeometry(),new MeshStandardMaterial());
  native.userData.record=record("window-lifts-front-door-cable-l","Window lifts");
  const scene=skin.compose([native]);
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
  skin.release();
  assert.equal(skin.stats().retained,0);
});
