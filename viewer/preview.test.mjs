import test from "node:test";
import assert from "node:assert/strict";
import {gzipSync,gunzipSync} from "node:zlib";
import {BoxGeometry,ExtrudeGeometry,LatheGeometry,Mesh,MeshBasicMaterial,Path,Raycaster,
  Shape,TorusGeometry,Vector2,Vector3} from "three";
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

async function reduce(component_id,mesh,category="Glazing seals"){
  mesh.computeBoundingBox();
  const {min,max}=mesh.boundingBox;
  const row={class:category,component_id,blob:"b1",min:min.toArray(),max:max.toArray(),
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

test("sparse preview positions preserve old ranges, indices and split normals",()=>{
  const r={min:[0,0,0],max:[1,1,1]};
  // Three vertices and two corrections. Nine normal bytes require padding.
  const bytes=new Uint8Array(64);
  new Uint16Array(bytes.buffer,0,9).set([0,0,0,65535,0,0,0,65535,0]);
  new Uint16Array(bytes.buffer,18,3).set([0,1,2]);
  new Int8Array(bytes.buffer,24,9).set([0,0,127,0,0,127,0,0,127]);
  const values=new Float32Array(bytes.buffer,36,6),ids=new Uint16Array(bytes.buffer,60,2);
  values.set([0,0,.000001,0,1,.000002]);
  ids.set([0,2]);
  const unpack=()=>previewGeometry(r,bytes,[0,3,3,2]);
  const old=previewGeometry(r,bytes,[0,3,3]),geo=unpack();
  assert.deepEqual(old.index.array,geo.index.array);
  assert.deepEqual(old.attributes.normal.array,geo.attributes.normal.array);
  assert.deepEqual(Array.from(geo.attributes.position.array),[0,0,values[2],1,0,0,0,1,values[5]]);
  assert.equal(old.attributes.position.getZ(0),0);
  assert.throws(()=>previewGeometry(r,bytes,[0,3,3,4]),/position count/);
  for(const i of [0,3]){
    ids[1]=i;
    assert.throws(unpack,/preview vertex/);
  }
  ids[1]=2;values[0]=NaN;
  assert.throws(unpack,/preview coordinate/);
});

// Test the decoded shell, including seams where one point has several normals.
function checkShell(geo,source,euler){
  const {position,normal}=geo.attributes,ix=geo.index.array;
  assert(ix.length>0&&ix.length<=source.index.count/5);
  const points=new Set(),edges=new Map();
  for(let i=0;i<ix.length;i+=3){
    const face=ix.subarray(i,i+3),sum=new Vector3();
    const p=Array.from(face,v=>new Vector3().fromBufferAttribute(position,v));
    for(const v of face)sum.add(new Vector3().fromBufferAttribute(normal,v));
    const names=p.map(v=>v.toArray().join());
    for(let k=0;k<3;k++){
      const a=names[k],b=names[(k+1)%3];
      points.add(a);
      assert(!edges.has(a+"/"+b),"Repeated directed edge");
      edges.set(a+"/"+b,b+"/"+a);
    }
    assert(p[1].sub(p[0]).cross(p[2].sub(p[0])).dot(sum)>0,"Invalid face");
  }
  for(const opposite of edges.values())assert(edges.has(opposite),"Missing reverse edge");
  assert.equal(points.size-edges.size/2+ix.length/3,euler);
}

test("post cover keeps its three slots and thin return",async()=>{
  const shape=new Shape();
  shape.moveTo(-25,-150);shape.lineTo(-25,150);
  shape.lineTo(25,150);shape.lineTo(25,-150);shape.closePath();
  for(const y of [-120,0,120]){
    const slot=new Path();
    slot.absarc(0,y,4,0,2*Math.PI);
    shape.holes.push(slot);
  }
  const plate=new ExtrudeGeometry(shape,{depth:1.45,curveSegments:32,bevelEnabled:false});
  const {position,normal}=plate.attributes;
  for(let i=0;i<position.count;i++){
    const x=position.getX(i),y=position.getY(i);
    if(Math.abs(normal.getZ(i))>.5||Math.abs(x)>=25||Math.abs(y)>=150)continue;
    normal.setXYZ(i,-x/4,(120*Math.round(y/120)-y)/4,0);
  }
  plate.scale(.001,.001,.001).translate(2.4,1.2,.7);
  const source=mergeVertices(plate.deleteAttribute("uv"),1e-7);
  const geo=await reduce("sample-door-b-post-applique-r",source);
  checkShell(geo,source,-4);
  const mesh=new Mesh(geo,new MeshBasicMaterial());
  for(const y of [1.08,1.2,1.32])for(const x of [.002,.006]){
    const ray=new Raycaster(new Vector3(2.4+x,y+.0002,.71),new Vector3(0,0,-1));
    assert.equal(ray.intersectObject(mesh).length,x<.004?0:1);
  }
});

test("folded webbing retains both broad faces",async()=>{
  const belt=new BoxGeometry(.042,.55,.0025,1,220,1);
  const {position}=belt.attributes;
  for(let i=0;i<position.count;i++)
    position.setZ(i,position.getZ(i)+.036*Math.sin(position.getY(i)*12));
  belt.computeVertexNormals();
  belt.translate(2.9,.85,.55);
  const geo=await reduce("sample-gold-webbing-l",belt);
  checkShell(geo,belt,2);
  const mesh=new Mesh(geo,new MeshBasicMaterial());
  for(const y of [-.23,-.1,.05,.17,.24])for(const side of [-1,1]){
    const z=.55+.036*Math.sin(y*12);
    const ray=new Raycaster(new Vector3(2.903,.85+y,z+.02*side),new Vector3(0,0,-side));
    const hits=ray.intersectObject(mesh);
    assert.equal(hits.length,1);
    assert((hits[0].point.z-z)*side>0);
  }
});

test("door inlay keeps the rib walls and through openings",async()=>{
  const shape=new Shape();
  shape.moveTo(-240,-120);shape.lineTo(-240,120);
  shape.lineTo(240,120);shape.lineTo(240,-120);shape.closePath();
  for(let x=-200;x<=200;x+=80)for(const y of [-80,0,80]){
    const hole=new Path();
    hole.absarc(x+36,y+36,2.5,0,Math.PI/2);
    hole.absarc(x-36,y+36,2.5,Math.PI/2,Math.PI);
    hole.absarc(x-36,y-36,2.5,Math.PI,1.5*Math.PI);
    hole.absarc(x+36,y-36,2.5,1.5*Math.PI,2*Math.PI);
    shape.holes.push(hole);
  }
  const sheet=new ExtrudeGeometry(shape,{depth:4,curveSegments:8,bevelEnabled:false});
  sheet.scale(.001,.001,.001).translate(2.4,1.2,.7);
  const source=mergeVertices(sheet.deleteAttribute("uv"),1e-7);
  const geo=await reduce("sample-door-inlay-web-l",source);
  assert(geo.index.count<=source.index.count/3);
  assert(geo.attributes.position.count<source.attributes.position.count);
  const mesh=new Mesh(geo,new MeshBasicMaterial());
  for(let x=-200;x<=200;x+=80)for(const y of [-80,0,80])for(const offset of [0,40]){
    const ray=new Raycaster(new Vector3(2.4+(x+offset-.25)*.001,1.2+y*.001+.0003,.71),new Vector3(0,0,-1));
    assert.equal(ray.intersectObject(mesh).length,offset?1:0);
  }
});

for(const [id,steps] of [["sample-plate-side-screw-a",64],["sample-heel-clip-b",80]]){
  test(id+" preserves a narrow shoulder and central bore",async()=>{
    const section=[[2,-3],[6,-3],[6,-2],[3,-2],[3,1],[6,1],[6,2],[2,2],[2,-3]];
    const ring=new LatheGeometry(section.map(([x,y])=>new Vector2(x/1000,y/1000)),steps);
    const source=mergeVertices(ring.translate(.1,.5,.7).deleteAttribute("uv"),1e-7);
    const geo=await reduce(id,source);
    checkShell(geo,source,0);
    const mesh=new Mesh(geo,new MeshBasicMaterial());
    for(const y of [-.0025,0,.0015]){
      const ray=new Raycaster(new Vector3(.11,.5+y,.7001),new Vector3(-1,0,0));
      const [hit]=ray.intersectObject(mesh);
      assert(hit&&Math.abs(hit.point.x-(y ? .106 : .103))<.001);
    }
  });
}

function piercedSheet(){
  const shape=new Shape();
  shape.moveTo(-42,-16);shape.lineTo(-42,16);
  shape.lineTo(42,16);shape.lineTo(42,-16);shape.closePath();
  for(const x of [-34,34]){
    const hole=new Path();
    hole.absarc(x,0,2.8,0,2*Math.PI);
    shape.holes.push(hole);
  }
  return shape;
}

for(const [id,depth] of [["sample-plate-carrier",1.5],["sample-receiver-tray",2.5]]){
  test(id+" keeps two open holes and a closed rim",async()=>{
    // Two through-holes in a thin sheet. Smooth the bores and split the rim.
    const sheet=new ExtrudeGeometry(piercedSheet(),{depth,curveSegments:48,bevelEnabled:false});
    const {position,normal}=sheet.attributes;
    for(let i=0;i<position.count;i++){
      const x=position.getX(i),y=position.getY(i);
      if(Math.abs(normal.getZ(i))>.5||Math.abs(x)>=42||Math.abs(y)>=16)continue;
      normal.setXYZ(i,(Math.sign(x)*34-x)/2.8,-y/2.8,0);
    }
    sheet.scale(.001,.001,.001).translate(1,.9,.1);
    const source=mergeVertices(sheet.deleteAttribute("uv"),1e-7),geo=await reduce(id,source);
    checkShell(geo,source,-2);
    const mesh=new Mesh(geo,new MeshBasicMaterial());
    for(const x of [.966,1.034])for(const offset of [.001,.0035]){
      const ray=new Raycaster(new Vector3(x,.9+offset,.11),new Vector3(0,0,-1));
      assert.equal(ray.intersectObject(mesh).length,offset<.0028?0:1);
    }
  });
}

for(const [id,category] of [
  ["rear-bumper-plate-carrier","Rear bumper"],
  ["rear-bumper-plate-insert","Rear bumper"],
  ["front-bumper-parking-transfer-shell","Front bumper"]
]){
  test(id+" keeps the rim and both passages on the display grid",async()=>{
    // A bevel just outside the thin web gives the reducer two nearby
    // outlines. Preserve the outer one, including under the front budget.
    const sheet=new ExtrudeGeometry(piercedSheet(),{depth:1.3,curveSegments:16,
      bevelEnabled:true,bevelSize:.35,bevelThickness:.3,bevelSegments:2});
    sheet.scale(.001,.001,.001).rotateY(Math.PI/2).translate(1,.9,.1);
    const source=mergeVertices(sheet.deleteAttribute("uv"),1e-7);
    const geo=await reduce(id,source,category);
    checkShell(geo,source,-2);
    // The decoder initializes the box from metadata. Check actual vertices.
    geo.computeBoundingBox();
    for(const side of ["min","max"])for(const axis of ["y","z"])
      assert.equal(geo.boundingBox[side][axis],source.boundingBox[side][axis]);
    const mesh=new Mesh(geo,new MeshBasicMaterial());
    for(const z of [.066,.134])for(const offset of [.001,.004]){
      const ray=new Raycaster(new Vector3(1.01,.9+offset,z),new Vector3(-1,0,0));
      assert.equal(ray.intersectObject(mesh).length,offset<.0028?0:1);
    }
  });
}
