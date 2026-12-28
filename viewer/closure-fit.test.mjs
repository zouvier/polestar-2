import test from "node:test";
import assert from "node:assert/strict";
import {BoxGeometry, Matrix4, Mesh, Vector3} from "three";
import {fitClosure} from "./closure-fit.js";

const point = (x,y,z) => new Vector3(x,y,z).multiplyScalar(.001);
const sample = (x,y,z) => new BoxGeometry(.0002,.0002,.0002).translate(...point(x,y,z).toArray());
const center = mesh => mesh.geometry.boundingBox.getCenter(new Vector3()).applyMatrix4(mesh.matrix);
const near = (a,b) => assert(a.distanceTo(b)<.00001, a.toArray()+" vs "+b.toArray());

function fitted(id, position, offset) {
  const source=sample(...position),mesh=new Mesh(source);
  source.computeBoundingBox();
  source.computeBoundingSphere();
  const original=source.clone(), record=Object.freeze({component_id:id});
  mesh.matrix.makeTranslation(...point(...offset).toArray());
  mesh.userData.record=record;
  assert.equal(fitClosure(record,mesh),true);
  assert.equal(mesh.userData.record,record);
  for(const key of ["position","normal","uv"])
    assert.deepEqual(source.attributes[key].array,original.attributes[key].array);
  assert.deepEqual(source.boundingBox,original.boundingBox);
  assert.deepEqual(source.boundingSphere,original.boundingSphere);
  assert.deepEqual(mesh.geometry.index.array,original.index.array);
  assert.deepEqual(mesh.geometry.attributes.uv.array,original.attributes.uv.array);
  if(id.endsWith("bottom-return"))assert.equal(mesh.geometry,source);
  else{
    assert.notEqual(mesh.geometry,source);
    assert(mesh.matrix.equals(new Matrix4()));
  }
  const g=mesh.geometry;
  for(let i=0;i<g.attributes.position.count;i++){
    const v=new Vector3().fromBufferAttribute(g.attributes.position,i);
    assert(g.boundingBox.containsPoint(v));
    assert(g.boundingSphere.distanceToPoint(v)<1e-7);
    assert(Math.abs(new Vector3().fromBufferAttribute(g.attributes.normal,i).length()-1)<.0001);
  }
  return mesh;
}

test("glazing, exterior, linkage, hardware and unrelated IDs retain their seats",()=>{
  const mesh=new Mesh(sample(3800,1210,586)),source=mesh.geometry;
  const seat=mesh.matrix.makeTranslation(-.056,-.046,-.030).clone();
  for(const id of ["greenhouse-heated-rear-glass","side-glass-front-door-glass-r",
    "panels-liftback","closure-trim-liftback-lock-carrier","hatch-linkage-gate-drive-upper-clevis-l",
    "hatch-linkage-gate-hinge-pivot-r","closure-structure-hood-inner-pressing",
    "door-seals-front-door-glass-run-l-clip","jambs-front-aperture-seal-r",""]){
    assert.equal(fitClosure({component_id:id},mesh),false);
    assert.equal(mesh.geometry,source);
    assert(mesh.matrix.equals(seat));
  }
});

for(const [side,s] of [["l",1],["r",-1]]){
  test("door seal layers follow the sloped sash and the rear quarter on "+side,()=>{
    for(const [door,x,y,z,lo,hi] of [
      ["front",1650,1124,686,672,682],["front",2250,1358,624,572,583],
      ["rear",3010,1364,622,558,570],["rear",3370,1320,640,576,590]]){
      const at=part=>center(fitted(`door-seals-${door}-door-${part}-${side}`,
        [x,y,s*z],[0,-55,-s*63]));
      const strip=at("weatherstrip");
      near(strip,at("weatherstrip-tape"));
      assert(strip.z*s*1000>lo&&strip.z*s*1000<hi);
      assert(strip.y*1000>y-46&&strip.y*1000<y-16);
    }
    for(const [door,x,y,z] of [["front",2250,1334,655],["rear",3100,1334,655]]){
      const at=part=>center(fitted(`door-seals-${door}-door-glass-${part}-${side}`,
        [x,y,s*z],[0,-55,-s*63]));
      const run=at("run");
      near(run,at("wiper"));
      assert(run.y>1.32&&run.y<1.34);
      assert(run.z*s>.565&&run.z*s<.598);
    }
  });

  test("hatch outer edge meets its lining and the fixed channel on "+side,()=>{
    const rim=center(fitted("closure-structure-liftback-inner-pressing",
      [3800,1244,s*607],[-80,-62,0]));
    const lining=center(fitted("closure-trim-liftback-side-window-trim-"+side,
      [3800,1236,s*528],[0,-26,0]));
    const channel=center(fitted("aperture-supports-tailgate-channel-"+side,
      [3847,1190,s*650],[-47,-42,-s*42]));
    assert(rim.y>1.21&&rim.y<1.222);
    assert(rim.z*s>.55&&rim.z*s<.568);
    assert(rim.distanceTo(lining)<.03);
    assert(channel.distanceTo(rim)<.027);
    assert(channel.y<rim.y);
  });
}

test("the bottom return uses one rigid placement, without doubling the prior seat",()=>{
  const m=fitted("closure-structure-liftback-bottom-return",[4510,731,380],[-80,-58,0]);
  near(center(m),point(4430,703,380));
});
