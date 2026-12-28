import assert from "node:assert/strict";
import test from "node:test";
import {BoxGeometry,MeshStandardMaterial,ShaderLib,Vector3} from "three";
import {plate} from "./plate.js";

test("other graphite parts keep the stock material and program",()=>{
  const m=new MeshStandardMaterial(),key=m.customProgramCacheKey();
  for(const component_id of ["rear-bumper-plate-carrier","rear-bumper-plate-upper-screw-l","front-bumper-cover"]){
    plate(m,{component_id});
    assert.equal(m.customProgramCacheKey(),key);
    assert.equal(m.onBeforeRender,MeshStandardMaterial.prototype.onBeforeRender);
  }
});

test("one plate program follows both mesh bounds and releases its own mask",t=>{
  // No browser canvas in Node. Record the path placements and exercise the
  // real Three material, geometry, shader hooks and texture disposal.
  const offsets=[],ctx={fillRect(){},translate(){},scale(){},save(){},restore(){},fill(){}};
  const previous={document:globalThis.document,Path2D:globalThis.Path2D};
  t.after(()=>{
    for(const [key,value] of Object.entries(previous)){
      if(value===undefined)delete globalThis[key];else globalThis[key]=value;
    }
  });
  globalThis.document={createElement:()=>({getContext:()=>ctx})};
  globalThis.Path2D=class {addPath(_,offset){offsets.push(offset.e);}};
  const m=new MeshStandardMaterial(),key=m.customProgramCacheKey();
  plate(m,{component_id:"rear-bumper-plate-insert"});
  assert.notEqual(m.customProgramCacheKey(),key);
  assert.equal(offsets.length,7);
  assert.deepEqual([...offsets].sort((a,b)=>a-b),offsets);
  const shader={...ShaderLib.standard,uniforms:{}};
  m.onBeforeCompile(shader);
  assert.match(shader.vertexShader,/plateCenter/);
  assert.match(shader.fragmentShader,/plateInk/);
  const center=shader.uniforms.plateCenter.value,mask=shader.uniforms.plateInk.value;
  assert.equal(mask.image.width,2*mask.image.height);
  const update=g=>m.onBeforeRender(null,null,null,g);
  for(const origin of [new Vector3(4.5525,.5327,0),new Vector3(4.5455,.5277,0)]){
    const g=new BoxGeometry(.01,.1524,.3048).translate(...origin);
    const before=g.attributes.position.array.slice();
    update(g);
    assert.equal(g.boundingBox,null);
    assert(center.distanceTo(origin)<1e-6);
    g.computeBoundingBox();update(g);
    assert(center.distanceTo(origin)<1e-6);
    assert.deepEqual(g.attributes.position.array,before);
    g.dispose();
  }
  update(null);
  assert.equal(center.length(),0);
  let disposed=0;
  mask.addEventListener("dispose",()=>disposed++);
  m.dispose();
  assert.equal(disposed,1);
});
