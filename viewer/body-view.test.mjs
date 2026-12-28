import assert from "node:assert/strict";
import test from "node:test";
import {BufferAttribute,BufferGeometry,Vector3} from "three";
import {bodyView} from "./body-view.js";
import {guardShape} from "./shape-guard.js";
import {shapeFascia} from "./shape-fascia.js";
import {shapeBonnet} from "./shape-bonnet.js";
import {shapeQuarter} from "./shape-quarter.js";

function mesh(record,geometry){
  return {userData:{record},geometry};
}
function triangle(preview){
  const g=new BufferGeometry();
  g.setIndex([0,1,2]);
  g.setAttribute("position",new BufferAttribute(Float32Array.of(2,.6,.9,2.1,.6,.9,2,.7,.9),3));
  const normals=preview?Int8Array.of(0,0,127,0,0,127,0,0,127):Float32Array.of(0,0,1,0,0,1,0,0,1);
  g.setAttribute("normal",new BufferAttribute(normals,3,preview));
  g.setAttribute("color",new BufferAttribute(new Uint8Array(12).fill(255),4,true));
  g.setAttribute("uv",new BufferAttribute(new Float32Array(6),2));
  return g;
}

test("preview and full-detail views are independent and retain the original part",()=>{
  const show=bodyView(mesh);
  const r={component_id:"panels-front-door-l",layer:"exterior",max:[2.1,.7,.9]};
  const views=[];
  for(const preview of [true,false]){
    const g=triangle(preview),source=mesh(r,g),original=g.clone();
    const view=show(source),copy=view.geometry;
    assert.equal(show(source),view);
    assert.equal(view.userData.record,r);
    assert.notEqual(view,source);
    assert.equal(source.geometry,g);
    assert.deepEqual(g.attributes.position.array,original.attributes.position.array);
    assert.deepEqual(g.attributes.normal.array,original.attributes.normal.array);
    assert.notDeepEqual(copy.attributes.position.array,g.attributes.position.array);
    assert.notEqual(copy.attributes.normal.array,g.attributes.normal.array);
    assert.equal(copy.index,g.index);
    for(const name of ["color","uv"])assert.equal(copy.attributes[name],g.attributes[name]);
    for(let i=0;i<3;i++){
      const p=new Vector3().fromBufferAttribute(copy.attributes.position,i);
      assert(copy.boundingBox.containsPoint(p)&&copy.boundingSphere.containsPoint(p));
      assert(Math.abs(new Vector3().fromBufferAttribute(copy.attributes.normal,i).length()-1)<1e-5);
    }
    let disposed=0;
    copy.addEventListener("dispose",()=>disposed++);
    views.push(copy);
    g.dispose();
    assert.equal(disposed,1);
  }
  assert.notEqual(views[0],views[1]);
  assert.deepEqual(views[0].attributes.position.array,views[1].attributes.position.array);
});

test("unaffected components and wheel layers reuse their mesh",()=>{
  const show=bodyView(mesh);
  for(const layer of ["factory20","exterior","cabin"]){
    const m=mesh({component_id:"unrelated",layer,max:[2.1,.7,.9]},triangle(false));
    assert.equal(show(m),m);
  }
});

// Small mirrored patches in the assembled car's coordinate system.
for(const [shape,id,x,y,z] of [
  [shapeFascia,"panels-front-bumper-cover",.03,.48,.32],
  [shapeBonnet,"panels-hood",.67,.96,.35],
  [shapeBonnet,"wheel-wells-front-liner-edge-10-keeper-",1.09,.67,.87],
  [shapeQuarter,"panels-rear-quarter-and-roof-rail-",3.475,1.10,.78]
]){
  test(shape.name+" on "+id.replace(/-$/,"")+" is symmetric and preserves the technical mesh",()=>{
    const show=bodyView(mesh);
    const [left,right]=[1,-1].map(sign=>{
      const component_id=id.endsWith("-")?id+(sign>0?"l":"r"):id;
      const near=sign*z,far=sign*(z-.004);
      const r={component_id,layer:"exterior",min:[x,y,Math.min(near,far)],max:[x+.004,y+.004,Math.max(near,far)]};
      const g=triangle(false);
      g.attributes.position.array.set([x,y,near,x+.004,y,near,x,y+.004,far]);
      if(sign<0)g.setIndex([0,2,1]);
      g.computeVertexNormals();
      const source=mesh(r,g),original=g.clone(),patch=g.clone();
      assert.equal(shape({...r,component_id:"panels-front-door-l"},patch),false);
      assert.deepEqual(patch.attributes.position.array,g.attributes.position.array);
      assert.deepEqual(patch.attributes.normal.array,g.attributes.normal.array);
      assert.equal(shape(r,patch),true);
      const once=patch.clone();
      assert.equal(shape(r,patch),false);
      assert.deepEqual(patch.attributes.position.array,once.attributes.position.array);
      assert.deepEqual(patch.attributes.normal.array,once.attributes.normal.array);
      assert.notDeepEqual(patch.attributes.position.array,g.attributes.position.array);
      const display=show(source);
      assert.notEqual(display,source);
      assert.equal(display,show(source));
      assert.notDeepEqual(display.geometry.attributes.position.array,g.attributes.position.array);
      for(const name of ["position","normal"]){
        assert.deepEqual(g.attributes[name].array,original.attributes[name].array);
        assert.notEqual(g.attributes[name].array,display.geometry.attributes[name].array);
      }
      return [patch,display.geometry];
    });
    for(const [j,g] of left.entries())for(const name of ["position","normal"]){
      for(let i=0;i<3;i++){
        const a=new Vector3().fromBufferAttribute(g.attributes[name],i);
        const b=new Vector3().fromBufferAttribute(right[j].attributes[name],i);
        b.z=-b.z;
        assert(a.distanceTo(b)<1e-6);
        if(name==="normal")assert(Math.abs(a.length()-1)<1e-5);
      }
    }
  });
}

test("the guard corrects a folded face without editing the original or its indices",()=>{
  const source=triangle(false),g=source.clone();
  g.attributes.position.setY(2,.59);
  guardShape(source,g);
  const [a,b,c]=[0,1,2].map(i=>new Vector3().fromBufferAttribute(g.attributes.position,i));
  assert(b.sub(a).cross(c.sub(a)).z>0);
  assert.deepEqual(g.index.array,source.index.array);
  assert.deepEqual(source.attributes.position.array,triangle(false).attributes.position.array);
});
