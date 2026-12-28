// Produce a small HTTP entry point alongside a local, content-addressed
// cache. The standalone document remains the offline reference. No server
// or external access is needed to run the builder.
import {createHash} from "node:crypto";
import {gunzipSync} from "node:zlib";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import {hiddenStructure} from "./layers.js";
import {installExterior} from "./exterior-package.mjs";
import {buildPreview} from "./preview.mjs";

const root=path.resolve(process.argv[2]||"out/P2-v2");
assert(process.argv[3],"Pass the preview destination directory as the second argument");
const out=path.resolve(process.argv[3]),dir=path.join(out,"blocks");
fs.mkdirSync(dir,{recursive:true});
const page=fs.readFileSync(path.join(root,"Open model.html"));
const start=page.indexOf('<template id="b0">'),end=page.lastIndexOf('<script id="program"');
assert(start>0&&start<end);
const tail=page.toString("utf8",end);
assert(tail.includes("Unknown geometry group"),"Rebuild the standalone viewer with stream support");
const manifest=tail.match(/data-source="(b\d+)"/)[1];
const blocks=new Map();
let p=start;
while(p<end){
  const name="b"+blocks.size;
  const prefix='<template id="'+name+'"><!--';
  const suffix='--></template>';
  assert.equal(page.toString("ascii",p,p+prefix.length),prefix);
  const a=p+prefix.length,b=page.indexOf(suffix,a);
  assert(b>a&&b<end);
  blocks.set(name,Buffer.from(page.toString("ascii",a,b),"base64"));
  p=b+suffix.length;
  while(p<end&&page[p]<=32)++p;
}
const src=JSON.parse(gunzipSync(blocks.get(manifest)));
const batches=new Map(),assigned=new Set();
function group(id,bucket){
  if(!id||assigned.has(id)||id===manifest)return;
  assert(blocks.has(id),id);
  if(!batches.has(bucket))batches.set(bucket,[]);
  batches.get(bucket).push(id);assigned.add(id);
}
for(const [layer,rows] of Object.entries(src.layers)){
  for(const r of rows){
    let name=layer;
    if(layer==="cabin"){
      if(r.component.startsWith("Steering "))name="wheel-controls";
      else if(/^(?:Carpet$|Footwell |Brake|Accelerator|Footrest|Left lower dash|Upper footwell|Foot mat |Rear mat |Inner mat |Outer mat )/.test(r.component))name="footwell";
      else name+="/"+r.class;
    }else if(layer==="exterior"&&hiddenStructure(layer,r))name+="/"+r.class;
    group(r.blob,name);
    group(r.mm,"millimetres/"+layer);
  }
}
for(const id of blocks.keys())group(id,"other");
const files=[],entries=[];
const hash=b=>createHash("sha256").update(b).digest("hex");
for(const ids of batches.values()){
  let chunk=[],size=0;
  function flush(){
    if(!size)return;
    const buf=Buffer.concat(chunk),key=hash(buf),file=path.join(dir,key+".bin");
    if(!fs.existsSync(file))fs.writeFileSync(file,buf,{flag:"wx"});
    assert(fs.readFileSync(file).equals(buf),key);
    files.push(key);chunk=[];size=0;
  }
  for(const id of ids){
    const raw=blocks.get(id);
    if(size+raw.length>5*1024*1024)flush();
    entries[Number(id.slice(1))]=[files.length,size,size+raw.length];
    chunk.push(raw);size+=raw.length;
  }
  flush();
}
assert.equal(entries.filter(Boolean).length,blocks.size-1);
const head=page.toString("utf8",0,start).replace("connect-src 'none'","connect-src 'self'");
const inline='<template id="'+manifest+'"><!--'+blocks.get(manifest).toString("base64")+'--></template>\n';
const {index:preview,bytes}=await buildPreview(src,id=>blocks.get(id));
const previewFile=path.join(dir,preview.hash+".bin");
if(!fs.existsSync(previewFile))fs.writeFileSync(previewFile,bytes,{flag:"wx"});
assert(fs.readFileSync(previewFile).equals(bytes));
let contents=head+inline+'<script type="application/json" id="groups">'+JSON.stringify({files,entries,preview})+'</script>\n'+tail;
// A separate, prepacked display skin may accompany the component viewer.
if(process.argv[4]){
  const skin=path.resolve(process.argv[4]);
  const descriptor=JSON.parse(fs.readFileSync(path.join(skin,"exterior.json"),"utf8"));
  contents=installExterior(contents,descriptor,path.join(skin,"blocks"),dir);
}
const file=path.join(out,"fast.html"),temp=file+"."+process.pid+".tmp";
fs.writeFileSync(temp,contents,{flag:"wx"});fs.renameSync(temp,file);
console.log("Entry bytes",Buffer.byteLength(contents),"offline bytes",page.length,"groups",files.length,"blocks",assigned.size);
