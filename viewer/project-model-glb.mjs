// The native writer emits flat, tightly packed indexed triangle primitives.
// Read one component at a time. Keep the binary chunk on disk until the final
// accessor offsets, bounds and material table are known.
import assert from "node:assert/strict";
import fs from "node:fs";
import {BufferAttribute,BufferGeometry} from "three";

function bytes(fd,offset,length){
  const b=Buffer.allocUnsafe(length);
  assert.equal(fs.readSync(fd,b,0,length,offset),length,"Truncated GLB");
  return b;
}

const attributes={POSITION:["position",3],NORMAL:["normal",3],TEXCOORD_0:["uv",2],COLOR_0:["color",4]};
const arrays=new Map([[5126,Float32Array],[5125,Uint32Array],[5123,Uint16Array],[5121,Uint8Array]]);
const types=["","SCALAR","VEC2","VEC3","VEC4"];
export function nativeGlb(fd){
  const head=bytes(fd,0,20),end=20+head.readUInt32LE(12);
  assert.equal(head.toString("ascii",0,4),"glTF");
  assert.equal(head.readUInt32LE(4),2);
  assert.equal(head.readUInt32LE(8),fs.fstatSync(fd).size);
  assert.equal(head.toString("ascii",16,20),"JSON");
  const g=JSON.parse(bytes(fd,20,end-20));
  const bin=bytes(fd,end,8);
  assert.equal(bin.toString("ascii",4,8),"BIN\0");
  assert.equal(end+8+bin.readUInt32LE(),head.readUInt32LE(8));
  assert(g.buffers.length===1&&!g.buffers[0].uri&&!g.animations&&!g.skins&&!g.extensionsRequired);
  assert.equal(g.extras.fit_verified,false);
  assert(g.nodes.every(n=>!n.translation&&!n.rotation&&!n.scale&&!n.matrix&&!n.extensions));
  function view(key){
    const v=g.bufferViews[key],start=v.byteOffset||0;
    assert(v.buffer===0&&!v.byteStride&&start>=0&&start+v.byteLength<=g.buffers[0].byteLength);
    return bytes(fd,end+8+start,v.byteLength);
  }
  function attribute(key,width,type){
    const a=g.accessors[key],b=view(a.bufferView),T=arrays.get(type);
    assert(!a.byteOffset&&!a.sparse&&a.componentType===type&&a.type===types[width]&&
      (type===5121)===!!a.normalized&&b.length===a.count*width*T.BYTES_PER_ELEMENT);
    return new BufferAttribute(new T(b.buffer,b.byteOffset,a.count*width),width,!!a.normalized);
  }
  function geometry(p){
    const geo=new BufferGeometry();
    assert((p.mode??4)===4&&!p.extensions&&!p.targets);
    for(const [name,index] of Object.entries(p.attributes)){
      const [key,width]=attributes[name];
      geo.setAttribute(key,attribute(index,width,key==="color"?5121:5126));
    }
    geo.setIndex(attribute(p.indices,1,5125));
    assert(geo.attributes.position.count===geo.attributes.normal.count&&geo.index.count%3===0);
    return geo;
  }
  return {g,view,geometry};
}

const pad=n=>(4-n%4)%4;
const zeros=Buffer.alloc(4);
export function glbWriter(native,file,build){
  const {g}=native;
  const out={...g,asset:{...g.asset,generator:"P2 project model"},nodes:structuredClone(g.nodes),
    meshes:[],materials:[],bufferViews:[],accessors:[],buffers:[{byteLength:0}],
    images:[],textures:[],samplers:[...(g.samplers||[])]};
  const temp=file+".bin",fd=fs.openSync(temp,"wx+");
  let size=0;
  function view(array,target){
    const data=Buffer.from(array.buffer,array.byteOffset,array.byteLength);
    const key=out.bufferViews.push({buffer:0,byteOffset:size,byteLength:data.length,target})-1;
    fs.writeFileSync(fd,data);
    const padding=pad(data.length);
    if(padding)fs.writeFileSync(fd,zeros.subarray(0,padding));
    size+=data.length+padding;
    return key;
  }
  function texture(name,bytes,sampler){
    const source=out.images.push({name,mimeType:"image/png",bufferView:view(bytes)})-1;
    return out.textures.push({source,sampler})-1;
  }
  function attribute(a,index=false){
    const {array,itemSize,count,normalized}=a;
    const componentType=[...arrays].find(([,T])=>array instanceof T)?.[0];
    assert(componentType&&count>0);
    const acc={bufferView:view(array,index?34963:34962),componentType,count,type:types[itemSize]};
    if(normalized)acc.normalized=true;
    return out.accessors.push(acc)-1;
  }
  function primitive(geo,material,extras){
    const attrs={};
    for(const [name,[key]] of Object.entries(attributes)){
      const a=geo.attributes[key];
      if(!a)continue;
      assert.equal(a.count,geo.attributes.position.count);
      // The installed tow-eye cap has RGB colours. Use RGBA so each vertex
      // starts on a 4-byte boundary, just like the native colour buffers.
      if(key==="color"&&a.itemSize===3&&a.array instanceof Uint8Array){
        const rgba=new Uint8Array(a.count*4).fill(255);
        for(let i=0;i<a.count;i++)rgba.set(a.array.subarray(i*3,i*3+3),i*4);
        attrs[name]=attribute(new BufferAttribute(rgba,4,true));
      }else attrs[name]=attribute(a);
    }
    geo.computeBoundingBox();
    const {min,max}=geo.boundingBox;
    Object.assign(out.accessors[attrs.POSITION],{min:min.toArray(),max:max.toArray()});
    return {attributes:attrs,indices:attribute(geo.index,true),material,extras};
  }
  const materials=new Map();
  function material(value){
    const k=JSON.stringify(value);
    if(!materials.has(k))materials.set(k,out.materials.push(value)-1);
    return materials.get(k);
  }
  try{
    for(const {source,sampler} of g.textures||[]){
      const img=g.images[source];
      assert(img.mimeType==="image/png"&&!img.uri);
      texture(img.name,native.view(img.bufferView),sampler);
    }
    const result=build({out,primitive,material,texture});
    if(!out.images.length){delete out.images;delete out.textures;delete out.samplers;}
    out.buffers[0].byteLength=size;
    const json=Buffer.from(JSON.stringify(out)),jsonSize=json.length+pad(json.length);
    const header=Buffer.alloc(20,32),chunk=Buffer.alloc(8);
    header.write("glTF");header.writeUInt32LE(2,4);header.writeUInt32LE(28+jsonSize+size,8);
    header.writeUInt32LE(jsonSize,12);header.write("JSON",16);
    chunk.writeUInt32LE(size);chunk.write("BIN",4);
    const dest=fs.openSync(file,"wx");
    try{
      for(const b of [header,json,Buffer.alloc(pad(json.length),32),chunk])fs.writeFileSync(dest,b);
      const buf=Buffer.allocUnsafe(4*1024*1024);
      for(let p=0;p<size;p+=buf.length){
        const length=Math.min(buf.length,size-p);
        assert.equal(fs.readSync(fd,buf,0,length,p),length);
        fs.writeFileSync(dest,buf.subarray(0,length));
      }
    }finally{fs.closeSync(dest);}
    return result;
  }finally{fs.closeSync(fd);fs.unlinkSync(temp);}
}
