import test from "node:test";
import assert from "node:assert/strict";
import {previewGeometry} from "./geometry.js";
import {packIndices} from "./preview-indices.js";

// One triangle inside a larger allocation, after a four-byte prefix.
// Two sparse positions follow the padded normals (and optional colours).
function triangle({encoding="raw",uv=false,color=false}={}){
  const row={v:3,i:3,uv,color,min:[-.1,0,.5],max:[.1,1,.5]};
  const start=4,grid=start+(uv?24:0),index=grid+18,tail=index+6+9+(color?12:0);
  const points=4*Math.ceil(tail/4),end=points+28;
  const bytes=new Uint8Array(end+24).subarray(8,8+end);
  const field=(Type,p,n)=>new Type(bytes.buffer,bytes.byteOffset+p,n);
  field(Uint16Array,grid,9).set([0,0,0,65535,0,0,0,65535,0]);
  const setIndices=a=>bytes.set(encoding==="delta16"?packIndices(a):new Uint8Array(a.buffer),index);
  setIndices(Uint16Array.of(0,1,2));
  field(Int8Array,index+6,9).set([0,0,127,0,0,127,0,0,127]);
  const xyz=field(Float32Array,points,6);
  xyz.set([-.1,0,.5,.1,1,.5]);
  field(Uint16Array,points+24,2).set([0,2]);
  const read=(b=bytes,range=[start,3,3,2])=>previewGeometry(row,b,range,encoding);
  return {row,bytes,xyz,read,setIndices,tail};
}

for(const encoding of ["raw","delta16"]){
  test(encoding+" preview uses the supplied byte view through the last sparse ID",()=>{
    for(const uv of [false,true])for(const color of [false,true]){
      const {bytes,read,tail}=triangle({encoding,uv,color});
      const original=bytes.slice(),geo=read();
      assert.deepEqual(geo.index.array,Uint16Array.of(0,1,2));
      assert.equal(!!geo.attributes.uv,uv);
      assert.equal(!!geo.attributes.color,color);
      assert.equal(geo.attributes.position.getX(2),Math.fround(.1));
      for(const fields of [[4,3,3],[4,3,3,0]]){
        assert.equal(read(bytes.subarray(0,tail),fields).attributes.position.getX(2),Math.fround(-.1));
        assert.throws(()=>read(bytes.subarray(0,tail-1),fields),/preview size/);
      }
      for(let end=0;end<bytes.length;end++)
        assert.throws(()=>read(bytes.subarray(0,end)),/preview size/);
      assert.deepEqual(bytes,original);
    }
  });
  test(encoding+" preview rejects indices outside its own vertices",()=>{
    const {read,setIndices}=triangle({encoding});
    for(const k of [3,65535]){
      setIndices(Uint16Array.of(0,k,1));
      assert.throws(()=>read(),/preview index/);
    }
  });
}

test("preview range fields are aligned, bounded triangle and vertex counts",()=>{
  const {read,row}=triangle();
  for(const range of [[4,3],[4,3,3,2,0],[4,3,3,undefined],[-4,3,3],[2,3,3],[4,0,3],
    [4,3,0],[4,3,4],[4,3,3,4],[4,3,3,-1],[4,4,3],[4,3,6]]){
    assert.throws(()=>read(undefined,range),/preview (range|position count)/);
  }
  for(const bad of [NaN,Infinity,3.5,"3",null,Number.MAX_SAFE_INTEGER+1]){
    for(let i=0;i<4;i++){
      const range=[4,3,3,2];
      range[i]=bad;
      assert.throws(()=>read(undefined,range),/preview (range|position count)/);
    }
  }
  delete row.v;delete row.i;
  assert.equal(read().index.count,3);
  assert.throws(()=>read(undefined,[4,65536,3]),/preview range/);
  assert.throws(()=>read(undefined,[4,3,3*2**22]),/preview range/);
});

test("sparse coordinates may round to a float32 endpoint but not one step farther",()=>{
  const {read,row,xyz}=triangle();
  const geo=read(),bits=new Uint32Array(xyz.buffer,xyz.byteOffset,xyz.length);
  assert(geo.boundingBox.min.x<=xyz[0]&&geo.boundingBox.max.x>=xyz[3]);
  for(const j of [0,3,4,5]){
    bits[j]++;
    assert.throws(()=>read(),/preview coordinate/);
    bits[j]--;
  }
  for(const x of [-1,7,Infinity,NaN]){
    xyz[2]=x;
    assert.throws(()=>read(),/preview coordinate/);
  }
  xyz[2]=.5;
  for(const max of [[.1,1],[.1,,.5],[.1,-1,.5],[.1,NaN,.5],[.1,1e40,.5],[.1,"1",.5]]){
    row.max=max;
    assert.throws(()=>read(),/preview bounds/);
  }
});
