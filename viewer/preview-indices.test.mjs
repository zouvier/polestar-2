import test from "node:test";
import assert from "node:assert/strict";
import {packIndices,unpackIndices} from "./preview-indices.js";
import {previewGeometry} from "./geometry.js";

test("preview indices preserve repeated corners, reversed edges and 16-bit jumps",()=>{
  for(const sequence of [[],[0,2,1,2,3,1],[0,65535,32767,32768,0,1,65534,1,65535],
    Uint16Array.from({length:65536},(_,i)=>i*32769)]){
    const original=Uint16Array.from(sequence);
    const bytes=packIndices(original),saved=bytes.slice();
    assert.deepEqual(unpackIndices(bytes),original);
    assert.deepEqual(bytes,saved);
    assert.deepEqual(original,Uint16Array.from(sequence));
  }
  assert.throws(()=>unpackIndices(new Uint8Array(3)),/Incomplete/);
});

test("the same preview geometry is read with either index layout",()=>{
  const r={min:[0,0,0],max:[1,1,1],uv:true,color:true};
  const header=4,indices=Uint16Array.of(0,1,2,2,1,3);
  const a=new Uint8Array(header+4*(8+6+3+4)+indices.byteLength);
  const offset=header+4*(8+6);
  new Uint16Array(a.buffer,offset,indices.length).set(indices);
  a.fill(96,offset+indices.byteLength);
  const b=a.slice();
  b.set(packIndices(indices),offset);
  const range=[header,4,indices.length];
  const old=previewGeometry(r,a,range),current=previewGeometry(r,b,range,"delta16");
  assert.deepEqual(current.index.array,indices);
  for(const attribute of ["uv","position","normal","color"])
    assert.deepEqual(current.attributes[attribute].array,old.attributes[attribute].array);
  assert.throws(()=>previewGeometry(r,b,range,"unsupported"),/index encoding/);
});
