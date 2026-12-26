import {test} from "node:test";
import assert from "node:assert/strict";
import {auxiliaryMatch,fuseKey,fuses,searchFuses,unassigned,unassignedMatches,validateFuses} from "./fuses.js";
import {references,status} from "./part-numbers.js";

test("US 2024 positions keep separate identities, ratings and equipment limits",()=>{
  assert.equal(fuses.length,80);
  assert.deepEqual(searchFuses("12 V fuses"),fuses);
  const original=["hood:1","hood:4","hood:19","glove:12","glove:25","glove:84"];
  assert.deepEqual(fuses.filter(r=>original.includes(fuseKey(r))).map(r=>[fuseKey(r),r.function,r.amps,r.type]),[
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
  assert.deepEqual(keys("fuse 1"),["hood:1","glove:1"]);
  assert.deepEqual(keys("rear USB-C"),["hood:1"]);
  assert.deepEqual(keys("7.5A"),["hood:1","glove:19","glove:52","glove:83"]);
  assert.deepEqual(keys("hood 12"),["hood:12"]);
  assert.deepEqual(keys("glove 19"),["glove:19"]);
  assert.deepEqual(keys("fuse #12"),["hood:12","glove:12"]);
  assert.deepEqual(keys("OBD2"),["glove:31"]);
  assert.deepEqual(keys("TCAM"),["glove:27"]);
  assert.deepEqual(keys("left headlamp"),["hood:13","hood:55"]);
  assert.deepEqual(keys("right headlight fuse"),["hood:12","hood:56"]);
  assert.deepEqual(keys("slotted MCase"),["glove:1","glove:2","glove:3","glove:4"]);
  assert.deepEqual(keys("optional fuse"),["hood:4","hood:30","hood:41","hood:42","glove:14","glove:20","glove:29","glove:53"]);
  assert.deepEqual(fuses.filter(r=>r.variant).map(fuseKey),["glove:1","glove:70"]);
  assert.deepEqual(keys("HOOD #19"),["hood:19"]);
  assert.deepEqual(keys("under glove compartment slot 12"),["glove:12"]);
  assert.deepEqual(keys("centre display"),["glove:25"]);
  assert.deepEqual(keys("glovebox 84"),["glove:84"]);
  assert.deepEqual(keys("trunk 12V socket"),["hood:4"]);
  const [cargo]=searchFuses("optional fuse");
  assert.equal(fuseKey(cargo),"hood:4");
  assert.equal(cargo.optional,true);
  assert.deepEqual(cargo.examples,[]);
  for(const q of ["","19","12","hood 37","glove 35","glove box","front door","left front","low","fuse 999","31689535","rear","hood"])assert.deepEqual(keys(q),[]);
});

test("manual tables retain all ratings and gaps by box and type",()=>{
  // Review by rating independently of the catalogue's per-slot order.
  const expected={
    hood:{
      Micro:{5:[7,14,15,16,17,20,22,23,24,26,27,28,30,46,47],7.5:[1],10:[5,8,19],15:[4,6,48],20:[12,13,29,49,50,55,56]},
      MCase:{25:[41],30:[31,35,38],40:[42]}
    },
    glove:{
      Micro:{5:[15,16,17,20,21,22,23,24,25,26,27,28,29,54,64,67,70,71,81,84,85,87],7.5:[19,52,83],10:[31],15:[12,14,30,53],20:[9,10,11,13]},
      MCase:{20:[6,7],25:[5,55,56],30:[40],40:[41,42]},
      "MCase (slotted)":{30:[2,3],40:[1,4]}
    }
  };
  const actual={};
  for(const r of fuses){
    const group=((actual[r.box]??={})[r.type]??={});
    (group[r.amps]??=[]).push(r.slot);
    assert.deepEqual(searchFuses(r.box+" F"+String(r.slot).padStart(2,"0")),[r]);
    assert(searchFuses("fuse "+r.function).includes(r));
  }
  assert.deepEqual(actual,expected);
  assert.equal(unassigned.length,43);
  assert.equal(new Set([...fuses,...unassigned].map(fuseKey)).size,123);
  for(const r of unassigned){
    const q=r.box+" "+r.slot;
    assert.deepEqual(searchFuses(q),[]);
    assert.deepEqual(unassignedMatches(q),[r]);
    assert.equal(r.amps,undefined);
  }
  for(const q of ["37","hood 37","glove 35","glove 59","fuse 100"])assert.deepEqual(unassignedMatches(q),[]);
});

test("auxiliary supply stays separate from the traction pack and fuses",()=>{
  for(const q of ["12 V battery","12V battery","12-volt battery","H6 AGM","AGM H6","auxiliary battery","low voltage battery"]){
    assert(auxiliaryMatch(q),q);assert.deepEqual(searchFuses(q),[]);
  }
  for(const q of ["","12","12v","low","battery","battery tray","HV battery","traction battery","31688224","fuses"])assert(!auxiliaryMatch(q),q);
  const index=references("factory20");
  assert(!index.search("12 V battery").accepts({index:"battery tray cover 12"}));
  assert.deepEqual(searchFuses("hood 24").map(fuseKey),["hood:24"]);
});

test("only the enclosure and slot pair must be unique",()=>{
  const layers={cabin:[],exterior:[]};
  const slot={...fuses[0],examples:[]};
  validateFuses(layers,[slot,{...slot,box:"glove"}]);
  for(const edit of [{function:"Other"},{box:"wrong"},{slot:0},{slot:2},{slot:5,amps:0},{slot:5,type:"mystery"},{slot:5,system:""},{slot:5,examples:["missing"]}]){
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
  for(const id of [usb,"greenhouse-heated-rear-glass"])assert.equal(status(index.byId.get(id)),"candidate");
  for(const id of ["centre-console-rear-usb-upper","centre-console-rear-usb-lower"])assert.equal(status(index.byId.get(id)),"unknown");
  for(const r of fuses)assert.deepEqual(ids(fuseKey(r)),[]);
  assert.deepEqual(ids("09-d841-33"),["brakes-front-replacement-disc-l"]);
  assert.deepEqual(ids("09.D841.43"),["brakes-front-replacement-disc-r"]);
  assert.deepEqual(ids("9.D841.43"),[]);
  assert.deepEqual(ids("09 C939 11"),["brakes-rear-replacement-disc-l","brakes-rear-replacement-disc-r"]);
  assert.deepEqual(ids("hood:19"),[]);
});
