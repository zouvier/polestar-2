import test from "node:test";
import assert from "node:assert/strict";
import {gzipSync,gunzipSync} from "node:zlib";
import {BoxGeometry,Mesh,MeshBasicMaterial,Raycaster,TorusGeometry,Vector3} from "three";
import {mergeVertices} from "three/addons/utils/BufferGeometryUtils.js";
import {buildPreview} from "./preview.mjs";
import {previewGeometry} from "./geometry.js";

// Small synthetic closed beads, using the same attribute and triangle
// coding as the immutable input. Exercise the complete display round trip.
function pack(geo){
  const blocks=[];
  for(const field of ["position","normal"]){
    const a=geo.attributes[field].array,words=new Uint32Array(a.buffer),bytes=Buffer.alloc(a.byteLength);
    for(let k=0;k<3;k++){
      let prev=0,p=k*a.length/3;
      for(let j=k;j<a.length;j+=3,p++){
        const d=words[j]^prev;
        for(let b=0;b<4;b++)bytes[b*a.length+p]=d>>>(8*b);
        prev=words[j];
      }
    }
    blocks.push(bytes);
  }
  const delta=[];
  let prev=0;
  for(const v of geo.index.array){
    const d=v-prev;
    prev=v;
    let code=(d<<1)^(d>>31);
    while(code>127){delta.push((code&127)|128);code>>>=7;}
    delta.push(code);
  }
  return gzipSync(Buffer.concat([...blocks,Buffer.from(delta)]));
}

async function reduce(component_id,mesh){
  mesh.computeBoundingBox();
  const {min,max}=mesh.boundingBox;
  const row={class:"Glazing seals",component_id,blob:"b1",min:min.toArray(),max:max.toArray(),
    v:mesh.attributes.position.count,i:mesh.index.count};
  const layers={exterior:[row],cabin:[],stock:[]};
  const {index,bytes}=await buildPreview({selected:"stock",layers},()=>pack(mesh));
  return previewGeometry(row,gunzipSync(bytes),index.ranges.b1,index.indexEncoding);
}

for(const [steps,height] of [[192,.4],[256,.75]]){
  test("panoramic seal retains both faces of a closed bead at "+steps+" stations",async()=>{
    const tube=new TorusGeometry(.5,.007,24,steps).scale(1,1,height).rotateX(-Math.PI/2);
    const bead=mergeVertices(tube.deleteAttribute("uv"),1e-6);
    const geo=await reduce("glazing-seals-plus-panoramic-glass-seal",bead);
    const {position,normal}=geo.attributes,ix=geo.index.array;
    const edges=new Map();
    for(let i=0;i<ix.length;i+=3){
      const face=ix.subarray(i,i+3),sum=new Vector3();
      const [a,b,c]=Array.from(face,v=>new Vector3().fromBufferAttribute(position,v));
      for(const v of face)sum.add(new Vector3().fromBufferAttribute(normal,v));
      assert(b.sub(a).cross(c.sub(a)).dot(sum)>0,"Invalid seal triangle "+i/3);
      for(let j=0;j<3;j++){
        const u=face[j],v=face[(j+1)%3],k=u*position.count+v;
        assert(!edges.has(k),"Repeated directed edge");
        edges.set(k,v*position.count+u);
      }
    }
    for(const opposite of edges.values())assert(edges.has(opposite),"Open seal edge");
    assert.equal(position.count-edges.size/2+ix.length/3,0);
    // Each ray must meet the near side with back-face culling enabled.
    const mesh=new Mesh(geo,new MeshBasicMaterial()),ray=new Raycaster();
    for(let j=0;j<64;j++)for(const side of [-1,1]){
      const a=(j+.34)*2*Math.PI/64;
      ray.set(new Vector3(.5*Math.cos(a),.03*side,.5*Math.sin(a)),new Vector3(0,-side,0));
      const hits=ray.intersectObject(mesh);
      assert.equal(hits.length,1);
      assert(hits[0].point.y*side>0,"Missing near face");
    }
    assert(ix.length>0&&ix.length<=bead.index.count*.04);
  });
}

test("a short glass-side return at the left post keeps its clear edge",async()=>{
  // Model a shallow recess in a 1 mm lip. A chord across the recess
  // intercepts a sightline that should pass on to the screen bead.
  const lip=new BoxGeometry(.08,.001,.016,80,1,1).translate(1.4,1.045,.686);
  const {position}=lip.attributes;
  for(let i=0;i<position.count;i++){
    const dx=(position.getX(i)-1.4)/.012;
    if(position.getZ(i)<.679&&Math.abs(dx)<1)
      position.setZ(i,position.getZ(i)+.00016*(1-dx*dx));
  }
  lip.computeVertexNormals();
  const geo=await reduce("glazing-seals-a-pillar-applique-l",lip);
  const mesh=new Mesh(geo,new MeshBasicMaterial());
  for(const offset of [-1,1]){
    const ray=new Raycaster(new Vector3(1.40025,1.05,.67816+offset*.00001),new Vector3(0,-1,0));
    assert.equal(ray.intersectObject(mesh).length,offset<0?0:1);
  }
  assert(geo.index.count<lip.index.count);
});
