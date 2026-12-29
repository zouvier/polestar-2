// Both transports derive from the same offline document. The descriptor is
// pinned independently of the block names it supplies.
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import fs from "node:fs";
import {join} from "node:path";
import {gunzipSync} from "node:zlib";
import {decodeExterior} from "./exterior-codec.js";
import {header,indexedSTL} from "./part-stl.js";
import {restoreSolid} from "./appearance-parts.js";

export const exteriorHash="ed0dcc19a1f744ca861e2bdba9dde4b3ca105d9c9a34c7603241ba87d582042b";
const sha=b=>createHash("sha256").update(b).digest("hex");
export const marker='<script type="application/json" id="exterior">';
function manifest(json){
  assert.equal(sha(json),exteriorHash,"Unexpected project exterior");
  const {geometry,base,mask,layout}=JSON.parse(json);
  return {geometry,layout,hashes:[...geometry,base,mask]};
}

export function exteriorPackage(dir){
  const json=fs.readFileSync(join(dir,"exterior.json"),"utf8");
  const {geometry,layout,hashes}=manifest(json);
  const blocks=hashes.map(hash=>{
    const bytes=fs.readFileSync(join(dir,"blocks",hash+".bin"));
    assert.equal(sha(bytes),hash,"Changed exterior block");
    return bytes;
  });
  const geometryBytes=gunzipSync(Buffer.concat(blocks.slice(0,geometry.length)));
  return {
    decoded:decodeExterior(geometryBytes,layout),
    embed(fd,{index,bytes}){
      fs.writeFileSync(fd,marker+json+'</script>\n<script type="application/json" id="preview">'+JSON.stringify(index)+'</script>\n');
      [...blocks,bytes].forEach((b,i)=>{
        const hash=hashes[i]||index.hash;
        fs.writeFileSync(fd,'<template id="asset-'+hash+'"><!--'+b.toString("base64")+'--></template>\n');
      });
    }
  };
}

export function streamAssets(text,dir){
  const entry=text.match(/^<script type="application\/json" id="exterior">([^<]+)<\/script>\n<script type="application\/json" id="preview">([^<]+)<\/script>\n/);
  assert(entry,"Rebuild the standalone viewer with the project exterior");
  const {hashes}=manifest(entry[1]),preview=JSON.parse(entry[2]);
  let offset=entry[0].length;
  for(const hash of [...hashes,preview.hash]){
    assert(/^[a-f0-9]{64}$/.test(hash));
    const prefix='<template id="asset-'+hash+'"><!--',suffix='--></template>';
    assert(text.startsWith(prefix,offset),"Unexpected embedded block");
    const start=offset+prefix.length,end=text.indexOf(suffix,start);
    assert(end>start);
    const b=Buffer.from(text.slice(start,end),"base64");
    assert.equal(sha(b),hash,"Bad embedded block");
    const target=join(dir,hash+".bin");
    if(!fs.existsSync(target))fs.writeFileSync(target,b,{flag:"wx"});
    assert(b.equals(fs.readFileSync(target)));
    offset=end+suffix.length+1;
  }
  assert(!text.slice(offset).trim());
  return {descriptor:marker+entry[1]+'</script>\n',preview};
}

// A separate optional stage supplies checked derived files. Never silently
// substitute legacy comparison data for a missing project study.
export function projectInputs(dir){
  const data=dir?JSON.parse(fs.readFileSync(join(dir,"viewer-inputs.json"))):
    {version:1,exterior_sha256:exteriorHash};
  assert.equal(data.version,1);
  assert.equal(data.exterior_sha256,exteriorHash);
  const {files={},parts={}}=data;
  function read(name,hash=files[name]){
    assert(/^[\w./-]+$/.test(name)&&!name.startsWith("/")&&!name.includes("..")&&/^[0-9a-f]{64}$/.test(hash));
    const b=fs.readFileSync(join(dir,name));
    assert.equal(sha(b),hash,"Changed project input "+name);
    return b;
  }
  return {files,parts,read};
}

// Pack indexed millimetre vertices. Preserve exact binary32 values, split
// seams, winding, face order and any normal-rounding differences in the STL.
export function encodeSolid(stl){
  const faces=stl.readUInt32LE(80);
  assert(faces&&stl.length===84+50*faces&&stl.subarray(0,header.length).equals(Buffer.from(header)));
  const map=new Map(),words=[],indices=new Uint32Array(3*faces);
  for(let k=0;k<indices.length;k++){
    const p=96+50*Math.floor(k/3)+12*(k%3);
    const key=stl.toString("latin1",p,p+12);
    if(!map.has(key)){
      map.set(key,map.size);
      for(let i=p;i<p+12;i+=4){
        assert(Number.isFinite(stl.readFloatLE(i)));
        words.push(stl.readUInt32LE(i));
      }
    }
    indices[k]=map.get(key);
  }
  const xyz=new Uint32Array(words),patch=[];
  const predicted=Buffer.from(indexedSTL(new Float32Array(xyz.buffer),indices).buffer);
  for(let i=0;i<indices.length;i++){
    const at=84+50*Math.floor(i/3)+4*(i%3);
    if(predicted.readUInt32LE(at)!==stl.readUInt32LE(at))patch.push(i,stl.readUInt32LE(at));
  }
  const bytes=Buffer.concat([Uint32Array.of(map.size,indices.length),xyz,indices,new Uint32Array(patch)]
    .map(a=>Buffer.from(a.buffer)));
  assert(stl.equals(restoreSolid(bytes)),"Solid reconstruction failed");
  return bytes;
}
