import assert from "node:assert/strict";
import test from "node:test";
import {createHash} from "node:crypto";
import {crc32} from "node:zlib";
import {BufferAttribute,BufferGeometry,Matrix4,Mesh} from "three";
import {parkedSettings,surfaceOwners,surfaceInfo,surfaceSTL,restoreSolid} from "./appearance-parts.js";
import {encodeSolid,exteriorHash,exteriorPackage} from "./appearance-package.mjs";
import {checkedSTL,verifiedBytes} from "./geometry.js";
import {parsePoints} from "./probes.js";
import {fileURLToPath} from "node:url";

const mesh=(record,x,skin)=>{
  const g=new BufferGeometry();
  g.setAttribute("position",new BufferAttribute(Float32Array.of(x,2,-1,x+1,2,-1,x,3,-1),3));
  g.setIndex([0,1,2]);
  const m=new Mesh(g,null);
  m.userData.record=record;
  if(skin)m.userData.finish={skin};
  m.matrix.makeTranslation(8,12,9);
  return m;
};
test("installed surfaces include each group and retained fitting in vehicle mm at reset",()=>{
  const src={channels:{hood:{}, "front-seat-l":{},"front-seat-r":{}},
    tracks:{"front-seat-l":{55:{}}, "front-seat-r":{55:{}}}};
  assert.deepEqual(parkedSettings(src),{hood:0,"front-seat-l":55,"front-seat-r":55});
  const record={motion_track:"seat"},poses={seat:new Matrix4().makeTranslation(.1188,0,0)};
  const group=mesh(record,0,"paint"),insert=mesh(record,4,"reverseAtlas"),fit=mesh(record,6);
  fit.userData.seat=new Matrix4().makeTranslation(0,.25,.5);
  const all=[group,insert,fit];
  assert.deepEqual(surfaceInfo(all,poses),{min:[.1188,2,-1],max:[7.1188,3.25,-.5],i:9});
  const data=Buffer.from(surfaceSTL(all,poses));
  assert.equal(data.readUInt32LE(80),3);
  const corner=(t,i)=>[0,1,2].map(k=>data.readFloatLE(96+50*t+12*i+4*k));
  assert.deepEqual(corner(0,0),[Math.fround(118.8),1000,2000]);
  assert.deepEqual(corner(1,0),[Math.fround(4118.8),1000,3000]);
  assert.deepEqual(corner(1,2),[Math.fround(4118.8),1000,2000]);
  assert.deepEqual(corner(2,0),[Math.fround(6118.8),500,2250]);
  assert.equal(fit.matrix.elements[12],8);
  assert.throws(()=>surfaceSTL([],poses),/Missing/);
});

test("shared records bind only to an installed parent with matching assembly and motion",()=>{
  const id="door-frames-front-door-sash-closing-plate-r",key="door-frames-front-door-sash-outer-pressing-r";
  const detail={component_id:id,assembly_id:"front-door-r",motion_track:"front-door-r"};
  const parent={...detail,component_id:key};
  const rows=new Map([[id,detail],[key,parent]]);
  const resolve=()=>surfaceOwners(rows,r=>r===parent);
  assert.equal(resolve()(detail),parent);
  assert.equal(resolve()(parent),parent);
  parent.motion_track="front-door-l";
  assert.throws(resolve,/Invalid shared/);
  parent.motion_track=detail.motion_track;
  parent.assembly_id="other";
  assert.throws(resolve,/Invalid shared/);
  rows.delete(key);
  assert.throws(resolve,/Invalid shared/);
});

test("separate solid stream preserves every triangle and normal correction and verifies the installed checksum",()=>{
  const files=[mesh({},0),mesh({},1,"reverseAtlas")];
  const original=Buffer.from(surfaceSTL(files,{}));
  original.writeFloatLE(-0,84);
  original.writeFloatLE(.00001,88);
  const encoded=encodeSolid(original),stl=restoreSolid(encoded);
  assert(original.equals(stl));
  assert.equal(checkedSTL(stl,{stl_crc32:crc32(original)}).size,original.length);
  assert.throws(()=>checkedSTL(stl,{stl_crc32:crc32(original)^1}),/did not match/);
  assert.throws(()=>restoreSolid(encoded.subarray(0,-1)),/Invalid solid/);
  encoded.writeUInt32LE(0xffffffff,8+12*encoded.readUInt32LE(0));
  assert.throws(()=>restoreSolid(encoded),/Invalid solid index/);
});

test("CSV checks target installed surfaces and reject unrepresented detail and mismatched solid reports",()=>{
  const lookup=id=>id==="shared"?{shared_owner:"parent"}:{display:{},stl_crc32:5};
  const csv="id,view,x_mm,y_mm,z_mm,component_id\np,right,1260,753,942,";
  assert.throws(()=>parsePoints(csv+"shared","",lookup),/parent surface parent/);
  const {rows}=parsePoints(csv+"parent","",lookup);
  assert.equal(rows[0].component_id,"parent");
  const json=JSON.stringify({units:"mm",fit_verified:false,samples:rows,components:{parent:{component_id:"parent",stl_crc32:5}}});
  assert.throws(()=>parsePoints(json,"",lookup),/registered CSV/);
});

test("offline assets verify before use and never fall back to a network fetch",async t=>{
  const saved=globalThis.document;
  t.after(()=>{if(saved===undefined)delete globalThis.document;else globalThis.document=saved;});
  const bytes=Buffer.from("embedded test"),key=createHash("sha256").update(bytes).digest("hex");
  let data=null;
  globalThis.document={getElementById:id=>id==="asset-"+key&&data?{content:{firstChild:{data}}}:null};
  t.mock.method(globalThis,"fetch",()=>assert.fail("unexpected fetch"));
  await assert.rejects(verifiedBytes(key),/unavailable/);
  data=Buffer.from("incorrect").toString("base64");
  await assert.rejects(verifiedBytes(key),/changed/);
  data=bytes.toString("base64");
  assert.deepEqual(await verifiedBytes(key),new Uint8Array(bytes));
});

test("the pinned project pack decodes with its complete surface inventory",()=>{
  const {decoded}=exteriorPackage(fileURLToPath(new URL("./project-exterior/",import.meta.url)));
  assert.equal(exteriorHash,"ed0dcc19a1f744ca861e2bdba9dde4b3ca105d9c9a34c7603241ba87d582042b");
  assert.equal(decoded.reduce((n,m)=>n+m.index.length/3,0),530350);
});
