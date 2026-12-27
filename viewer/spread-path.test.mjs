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
