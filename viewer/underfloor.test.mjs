import test from "node:test";
import assert from "node:assert/strict";
import {Object3D} from "three";
import {position} from "./geometry.js";
import {previewOriginals,underfloorMotion} from "./underfloor.js";

const tray={class:"Battery",component_id:"battery-battery-tray",explode_mm:[0,0,-252],stack_mm:[0,0,-117]};
const ridge={...tray,component_id:"battery-spine-ridge",stack_mm:[0,0,416]};
const floor={class:"Underbody",component_id:"underbody-centre-underfloor",explode_mm:[0,0,-342],stack_mm:[0,0,0]};
const screw={...floor,component_id:"underbody-service-flap-screw-l",stack_mm:[0,-134,-262]};
const mesh=new Object3D();
mesh.matrixAutoUpdate=false;
function at(row,explode,stack,state={}){
  position(mesh,row,{},explode,stack);
  const move=underfloorMotion({mode:"car",explode,stack,...state});
  move?.(mesh,row);
  mesh.updateMatrixWorld();
  const m=mesh.matrixWorld.elements;
  return [1000*m[12],-1000*m[14],1000*m[13]];
}
function close(actual,expected,eps=1e-8){
  assert(Math.hypot(...actual.map((v,i)=>v-expected[i]))<eps,actual+" vs "+expected);
}

test("installed, assembly spacing alone and isolated inspections keep their offsets",()=>{
  for(const r of [ridge,tray,floor,screw]){
    close(at(r,0,0),[0,0,0]);
    close(at(r,100,0),r.explode_mm);
    for(const flags of [{mode:"battery",pack:"alone"},{mode:"battery",pack:"spread"},
      {mode:"wheel"},{mode:"cabin"},{compare:true},{isolated:{field:"assembly_id"}}])
      close(at(r,0,100,flags),r.stack_mm);
  }
  close(at(ridge,0,100,{mode:"battery",pack:"car"}),[0,0,-244]);
  close(at({...floor,component_id:"underbody-rear-wheelhouse-deflector-r"},0,100),[0,0,0]);
});

test("the pack clears the rear edge before recentering and the returns lead the tray",()=>{
  close(at(tray,0,1),[-6,0,-7.77]);
  close(at(floor,0,1),[0,0,-18.77]);
  close(at(floor,0,5),[0,0,-93.85]);
  close(at(tray,0,75),[-3,0,-582.75]);
  close(at(ridge,0,100),[0,0,-244]);
  close(at(tray,100,100),[0,0,-699]);
  close(at(floor,100,100),[0,0,-754]);
  close(at(screw,100,100),[0,-134,-1016]);
});

test("both layers preserve vertical travel and have continuous, reversible joins",()=>{
  for(const [s,w] of [[0,0],[100,0],[0,1],[20,5],[8,8],[50,16],[0,50],[34,34],[80,75],[100,100]]){
    const a=at(tray,s,w),b=at(floor,s,w);
    const delta=(p,q)=>p.map((v,i)=>v-q[i]);
    close(delta(at(ridge,s,w),a),[0,0,533*w/100]);
    const lateral=w<=8?0:w<16?2*(w-8):w;
    close(delta(at(screw,s,w),b),[0,-134*lateral/100,-262*w/100]);
    for(const [u,v] of [[s,w-1e-8],[s,w+1e-8],[s-1e-8,w],[s+1e-8,w]]){
      if(Math.min(u,v)<0||Math.max(u,v)>100)continue;
      close(at(tray,u,v),a,1e-6);
      close(at(floor,u,v),b,1e-6);
      close(at(screw,u,v),at(screw,s,w),1e-6);
    }
    at(tray,100,100);at(floor,0,0);
    assert.deepEqual(at(tray,s,w),a);
    assert.deepEqual(at(floor,s,w),b);
  }
});

const shield={...floor,component_id:"underbody-rear-axle-shield"};
function service(side){
  const y=side==="l"?-134:134;
  const part=(name,z)=>({...floor,component_id:"underbody-"+name+"-"+side,stack_mm:[0,y,z]});
  return [part("service-flap-screw",-262),part("rear-service-panel",-176),part("service-flap-keeper",0)];
}

test("both service sets stay aligned until the screw tips clear the axle shield",()=>{
  const assembly={isolated:{field:"assembly_id",id:"underbody"}};
  for(const side of ["l","r"]){
    const [bolt,panel,keeper]=service(side);
    for(const state of [{},{mode:"battery",pack:"car"},assembly]){
      for(const s of [0,3,8,60,100])for(const w of [0,1,1.53,3,5.59,6,8,9,12,16,70,100]){
        const base=at(shield,s,w,state);
        if(state===assembly)close(base,[0,0,-342*s/100]);
        const [x,y,z]=at(bolt,s,w,state).map((v,i)=>v-base[i]);
        // In the full model the tip starts at Z 191.2. The lowest shield
        // vertex in the swept strip is above 171.6 mm, relative to this frame.
        if(191.21+z>=171.6)assert(Math.abs(y)<1e-8,"screw left the bore early");
        const spread=w<=8?0:w<16?2*(w-8):w;
        close([x,y,z],[0,bolt.stack_mm[1]*spread/100,-262*w/100]);
        for(const r of [panel,keeper])
          close(at(r,s,w,state).map((v,i)=>v-base[i]),[0,y,r.stack_mm[2]*w/100]);
        const single={isolated:{field:"component_id",id:bolt.component_id}};
        close(at(bolt,s,w,single),[0,bolt.stack_mm[1]*w/100,-342*s/100-262*w/100]);
      }
    }
  }
});

test("preview screw selection uses its two original seats and leaves other picks alone",()=>{
  const [l,left,keeper]=service("l"),[r,right]=service("r");
  const needed=[shield,floor,right,left];
  assert.deepEqual(previewOriginals(null,needed),[]);
  for(const chosen of [shield,floor,keeper,left,right])
    assert.deepEqual(previewOriginals(chosen,needed),[chosen]);
  for(const [bolt,panel] of [[l,left],[r,right],[l,left]]){
    const visible=[...needed,bolt];
    assert.deepEqual(previewOriginals(bolt,visible),[bolt,shield,panel]);
    assert.deepEqual(visible,[...needed,bolt]);
  }
});
