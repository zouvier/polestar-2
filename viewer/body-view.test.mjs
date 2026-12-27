import assert from "node:assert/strict";
import test from "node:test";
import {BufferAttribute,BufferGeometry,Vector3} from "three";
import {bodyView} from "./body-view.js";
import {guardShape} from "./shape-guard.js";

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

test("the guard corrects a folded face without editing the original or its indices",()=>{
  const source=triangle(false),g=source.clone();
  g.attributes.position.setY(2,.59);
  guardShape(source,g);
  const [a,b,c]=[0,1,2].map(i=>new Vector3().fromBufferAttribute(g.attributes.position,i));
  assert(b.sub(a).cross(c.sub(a)).z>0);
  assert.deepEqual(g.index.array,source.index.array);
  assert.deepEqual(source.attributes.position.array,triangle(false).attributes.position.array);
});
