import test from "node:test";
import assert from "node:assert/strict";
import * as T from "three";
import {position} from "./geometry.js";
import {validSpreadPath,spreadOffset} from "./spread-path.js";

const path={rate:[2,4],knots:[[0,0,0,0],[2,20,0,-10],[6,20,30,0]]};
const row={motion_track:"fixture",explode_mm:[100,0,0],stack_mm:[0,50,0],spread_path_mm:path};
const poses={fixture:new T.Matrix4().makeRotationX(.3).setPosition(1,2,3)};

test("spread is a reversible world translation after a rigid pose",()=>{
  const mesh=new T.Object3D();
  mesh.matrixAutoUpdate=false;
  function at(u,v,r=row){
    position(mesh,r,poses,u,v);
    mesh.updateMatrixWorld();
    return mesh.matrixWorld.elements.slice();
  }
  assert(validSpreadPath(path));
  assert.deepEqual(at(0,0),poses.fixture.elements);
  assert.deepEqual(at(50,25).slice(12),[1.07,1.99,2.9875,1]);
  assert.deepEqual(at(100,100).slice(12),[1.12,2,2.92,1]);
  const goal=at(70,30);
  at(0,0);at(0,30);assert.deepEqual(at(70,30),goal);
  at(100,100);at(70,0);assert.deepEqual(at(70,30),goal);
  assert.deepEqual(goal.slice(0,12),poses.fixture.elements.slice(0,12));
  assert.deepEqual(at(0,0),poses.fixture.elements);
  assert.deepEqual(at(100,100,{...row,spread_path_mm:undefined}).slice(12),[1.1,2,2.95,1]);
});

test("both sides of the join and endpoints share the same displacement",()=>{
  assert.deepEqual(spreadOffset(path,0,0),[0,0,0]);
  assert.deepEqual(spreadOffset(path,1,0),spreadOffset(path,0,.5));
  for(const d of [-1e-10,0,1e-10]){
    const [x,y,z]=spreadOffset(path,.5,.25+d);
    assert(Math.hypot(x-20,y,z+10)<1e-8);
  }
  assert.deepEqual(spreadOffset(path,1,1),[20,30,0]);
  assert.throws(()=>spreadOffset(path,-.001,1),RangeError);
});

test("reject missing endpoints, invalid rates and collapsed intervals",()=>{
  for(const p of [null,{},{...path,rate:[-1,7]},{...path,rate:[2,3]},
    {...path,knots:path.knots.slice(1)},{...path,knots:[path.knots[0],path.knots[0],path.knots[2]]},
    {...path,knots:[[0,0,0,0],[6,1,NaN,1]]}])assert(!validSpreadPath(p));
});

test("front trailing bushes clear the plug on the open door without moving the lock group",()=>{
  const rad=Math.PI/180;
  const mesh=new T.Object3D();
  mesh.matrixAutoUpdate=false;
  for(const hand of ["l","r"]){
    const s=hand==="l"?-1:1;
    const door="front-door-"+hand,window="front-window-"+hand;
    const id="window-lifts-front-door-trailing-lift-carriage-glass-bush-"+hand;
    const record={component_id:id,assembly_id:door,motion_track:window,
      explode_mm:[-103,s*890,25],stack_mm:[0,s*100,58]};
    function at(angle,tilt,spacing,within,component_id=id){
      const parent=new T.Matrix4().makeRotationAxis(new T.Vector3(.062,1,-s*.014).normalize(),s*angle*rad)
        .setPosition(.125,-.5,.75);
      const pane=new T.Matrix4().makeRotationAxis(new T.Vector3(1,0,-s*.051).normalize(),-s*tilt*rad)
        .setPosition(.05,-.14,.1).premultiply(parent);
      const original=pane.elements.slice();
      position(mesh,{...record,component_id},{[door]:parent,[window]:pane},spacing,within);
      mesh.updateMatrixWorld();
      const out=mesh.matrixWorld.elements;
      assert.deepEqual(pane.elements,original);
      assert.deepEqual(out.slice(0,12),original.slice(0,12));
      assert(Math.abs(out[13]-original[13]-.025*spacing/100-.058*within/100)<1e-12);
      assert(Math.abs(out[14]-original[14]+s*(.89*spacing/100+.1*within/100))<1e-12);
      return 1000*(out[12]-original[12])+103*spacing/100;
    }
    for(const spacing of [0,43.25,100]){
      const witness=380*.28/1720/rad;
      assert(Math.abs(at(67,witness,spacing,100)+12)<1e-10);
      assert(Math.abs(at(67,witness,spacing,90)+6)<1e-10);
      for(const w of [0,40,80])assert(Math.abs(at(67,witness,spacing,w))<1e-10);
      for(const [d,t] of [[0,witness],[60,witness],[67,7],[67,12.5],[33.5,11]])
        assert(Math.abs(at(d,t,spacing,100))<1e-10);
      const x=at(62,6,spacing,90);
      assert(x<0&&x>-6);
      for(const other of [id.replace("trailing","leading"),id+"-extra",
        "window-lifts-rear-door-single-lift-carriage-glass-bush-"+hand,
        "door-hardware-front-door-lock-loom-plug-"+hand,
        "door-hardware-front-door-lock-loom-lead-"+hand,"glazing-seals-a-pillar-applique-"+hand])
        assert(Math.abs(at(67,witness,spacing,100,other))<1e-10);
      assert.equal(at(62,6,spacing,90),x);
      assert(Math.abs(at(67,witness,spacing,100)+12)<1e-10);
    }
  }
});
