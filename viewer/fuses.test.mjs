import {test} from "node:test";
import assert from "node:assert/strict";
import {fuseKey,fuses,searchFuses,validateFuses} from "./fuses.js";
import {references,status} from "./part-numbers.js";

test("US 2024 positions keep separate identities, ratings and equipment limits",()=>{
  assert.deepEqual(searchFuses("12 V fuses").map(r=>[fuseKey(r),r.function,r.amps,r.type]),[
    ["hood:1","Rear tunnel console USB",7.5,"Micro"],
    ["hood:4","Cargo 12 V outlet",15,"Micro"],
    ["hood:19","Rear lighting",10,"Micro"],
    ["glove:12","Rear lighting",15,"Micro"],
    ["glove:25","Center display",5,"Micro"],
    ["glove:84","Wireless charging pad",5,"Micro"]
  ]);
  const keys=q=>searchFuses(q).map(fuseKey);
  assert.deepEqual(keys("rear lighting"),["hood:19","glove:12"]);
  assert.deepEqual(keys("rear lights under the hood"),["hood:19"]);
  assert.deepEqual(keys("fuse 1"),["hood:1"]);
  assert.deepEqual(keys("rear USB-C"),["hood:1"]);
  assert.deepEqual(keys("7.5A"),["hood:1"]);
  assert.deepEqual(keys("HOOD #19"),["hood:19"]);
  assert.deepEqual(keys("under glove compartment slot 12"),["glove:12"]);
  assert.deepEqual(keys("centre display"),["glove:25"]);
  assert.deepEqual(keys("glovebox 84"),["glove:84"]);
  assert.deepEqual(keys("trunk 12V socket"),["hood:4"]);
  const [cargo]=searchFuses("optional fuse");
  assert.equal(fuseKey(cargo),"hood:4");
  assert.equal(cargo.optional,true);
  assert.deepEqual(cargo.examples,[]);
  for(const q of ["","19","12","hood 12","glove 19","fuse 999","31689535","rear","hood"])assert.deepEqual(keys(q),[]);
});

test("only the enclosure and slot pair must be unique",()=>{
  const layers={cabin:[],exterior:[]};
  const slot={...fuses[0],examples:[]};
  validateFuses(layers,[slot,{...slot,box:"glove"}]);
  for(const edit of [{function:"Other"},{box:"wrong"},{slot:0},{amps:0},{slot:2,examples:["missing"]}]){
    assert.throws(()=>validateFuses(layers,[slot,{...slot,...edit}]),/Invalid fuse/);
  }
});

test("examples preserve original part IDs and OE coverage",()=>{
  const index=references("factory20");
  const ids=q=>[...index.byId.keys()].filter(component_id=>index.search(q).accepts({component_id,index:""})).sort();
  const mat="centre-console-charging-mat",usb="centre-console-rear-port-module";
  assert.deepEqual(ids("3168 9535"),[mat]);
  assert.equal(status(index.byId.get(mat)),"candidate");
  for(const q of ["32371568","3237 1568","3237-1568"])assert.deepEqual(ids(q),[usb]);
  for(const r of fuses)for(const id of r.examples)
    assert.equal(status(index.byId.get(id)),[mat,usb].includes(id)?"candidate":"unknown");
  assert.deepEqual(ids("09-d841-33"),["brakes-front-replacement-disc-l"]);
  assert.deepEqual(ids("09.D841.43"),["brakes-front-replacement-disc-r"]);
  assert.deepEqual(ids("9.D841.43"),[]);
  assert.deepEqual(ids("09 C939 11"),["brakes-rear-replacement-disc-l","brakes-rear-replacement-disc-r"]);
  assert.deepEqual(ids("hood:19"),[]);
});
