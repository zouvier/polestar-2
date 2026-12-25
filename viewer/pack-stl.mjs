import assert from "node:assert/strict";
import {predictedMM,restoreSTL} from "./part-stl.js";

export function encodeSTL(pos,idx,stl,id,includeNormals=true){
  const n=pos.length/3;
  assert(stl.length===84+50*idx.length/3 && stl.readUInt32LE(80)===idx.length/3,id+" triangle count");
  const prediction=predictedMM(pos),bits=new Uint32Array(prediction.buffer);
  const code=Buffer.alloc(n,255),extra=new Map();
  for(let i=0;i<idx.length;i++){
    const v=idx[i],offset=96+50*Math.floor(i/3)+12*(i%3);
    let value=0;
    for(let k=0,stride=1;k<3;k++,stride*=3){
      const d=(stl.readUInt32LE(offset+4*k)-bits[3*v+k])|0;
      if(d< -1 || d>1){
        const slot=3*v+k,literal=stl.readUInt32LE(offset+4*k);
        assert(Math.abs(prediction[slot]-stl.readFloatLE(offset+4*k))<=.00055,id+" changed coordinates");
        if(extra.has(slot))assert.equal(extra.get(slot),literal,id+" shared position");
        extra.set(slot,literal);value+=stride;
      }else value+=stride*(1+d);
    }
    if(code[v]!==255&&code[v]!==value)throw Error(id+" maps one GLB vertex to multiple STL positions");
    code[v]=value;
  }
  assert(code.indexOf(255)===-1,id+" unused vertex");
  const values=[];
  for(const [slot,literal] of extra)values.push(slot+0x80000000,literal);
  const coordinates=values.length?Buffer.concat([code,Buffer.from(new Uint32Array(values).buffer)]):code;
  if(!includeNormals)return coordinates;
  const restored=Buffer.from(restoreSTL(pos,idx,coordinates).buffer);
  const patch=[];
  if(!restored.equals(stl)){
    for(let i=0;i<idx.length;i++){
      const offset=84+50*Math.floor(i/3)+4*(i%3);
      if(restored.readUInt32LE(offset)!==stl.readUInt32LE(offset)){
        const value=stl.readUInt32LE(offset);
        patch.push(i,value);
        restored.writeUInt32LE(value,offset);
      }
    }
    assert(restored.equals(stl),id+" output differs from installed STL");
  }
  return patch.length?Buffer.concat([coordinates,Buffer.from(new Uint32Array(patch).buffer)]):coordinates;
}
