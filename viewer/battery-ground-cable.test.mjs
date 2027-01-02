import test from "node:test";
import assert from "node:assert/strict";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import tables from "../config/assemblies.json" with {type:"json"};
import {drawingReferences,findAssemblies,sourceLink} from "./assembly-index.js";
import {references,referenceCSV,sources} from "./part-numbers.js";
import {searchFuses} from "./fuses.js";
import {wiringIndex} from "./wiring.js";

const code="32359834";
const drawing=tables.find(t=>sourceLink(t.sheet)===sources.wiring13_e35[1]);
const cable=catalogue.standalone.find(g=>g.name==="12 V battery ground cable");
const wheels=["factory20","square20","study19","study21"];

test("negative lead names and number forms find one reference without absorbing the terminal or box",()=>{
  assert.deepEqual(cable.references,[{type:"oe",number:code,status:"candidate",
    sources:["wiring13_e35","groundCableVolvo","groundCableDonor"]}]);
  assert.match(cable.applicability,/US Performance fit and routing are unverified/);
  for(const wheel of wheels){
    const index=references(wheel);
    assert.equal(index.batteryGroundCable,cable);
    for(const q of [code,"3235 9834","323.59‑834","Volvo 3235-9834","negative battery cable",
      "12 V negative lead","negative cable","earth lead","battery earth cable","12-volt ground lead",cable.name,"32359834 negative lead"]){
      const result=index.search(q);
      assert.deepEqual(result.standalone,[cable],q);
      assert.deepEqual(result.kits,[],q);
      assert.equal(result.matchingReference(cable),cable.references[0]);
      assert(!result.accepts({component_id:"front-compartment-front-storage-bin",index:"front storage bin"}));
    }
    for(const q of ["0"+code,"0-"+code,code+".1",code+" 1","2 "+code,code+" R",code+" L",
      code+" right",code+" left",code+" sensor","positive cable","earth lead 4/221","BFB","4/221","15/42","4/238"])
      assert(!index.search(q).standalone.includes(cable),q);
    const ids=q=>index.search(q).standalone.map(g=>g.references[0].number).sort();
    assert.deepEqual(ids("battery negative"),["31652054",code]);
    assert.deepEqual(ids("4/221"),[...drawing.positions[4]].sort());
    assert.deepEqual(ids("15/42"),drawing.positions[7]);
  }
});

test("position 1 is a diagram reference only in the browser, wiring, fuses and CSV",()=>{
  assert.deepEqual(drawing.positions[1],[code]);
  assert.equal(drawing.relation,"location");
  assert.deepEqual(findAssemblies(code,"").map(x=>x.table),[drawing]);
  assert.deepEqual(wiringIndex(new Map())(code),[]);
  assert.deepEqual(searchFuses(code),[]);
  for(const wheel of wheels){
    const index=references(wheel);
    assert.equal(drawingReferences(index.byId).links(drawing,code,"1"),undefined);
    const rows=referenceCSV([],index,wheel).split("\r\n").filter(row=>row.includes(code));
    assert.equal(rows.length,1);
    const urls=cable.references[0].sources.map(key=>sources[key][1]);
    assert.deepEqual(rows[0].slice(1,-1).split('","'),["reference only","",cable.name,wheel,"candidate","oe",code,"",
      "candidate",cable.applicability,urls.join(" | "),"false"]);
  }
});

test("ambiguous or changed evidence disables the ground cable shortcut and name expansion",()=>{
  function reject(obj,key,value){
    const original=Object.getOwnPropertyDescriptor(obj,key);
    try{
      obj[key]=value;
      const index=references("study21");
      assert.equal(index.batteryGroundCable,undefined,key);
      assert(!index.search("negative lead").standalone.includes(cable),key);
    }finally{if(original)Object.defineProperty(obj,key,original);else delete obj[key];}
  }
  const [ref]=cable.references;
  for(const key of ref.sources)reject(sources,key,sources.wiring13_e36);
  reject(ref,"sources",ref.sources.slice(0,2));
  reject(ref,"status","known");
  reject(ref,"type","supplier");
  reject(ref,"aliases",["other"]);
  reject(cable,"applicability","Another variant");
  reject(cable,"wheel","study21");
  reject(cable,"references",[ref,ref]);
  reject(drawing,"relation","assembly");
  for(const values of [[],["31652054"],[code,code],[code,"31652054"]])reject(drawing.positions,"1",values);
  reject(drawing.positions,"9",["VOLVO-"+code]);
  reject(tables[0].positions,"99",["3235-9834"]);
  reject(catalogue,"standalone",[...catalogue.standalone,cable]);
  reject(catalogue.standalone[0].references[0],"aliases",[code]);
  reject(catalogue.kits[0].references[0],"aliases",["3235-9834"]);
  reject(catalogue.components.find(g=>g.wheel==="factory20").references[0],"aliases",["VOLVO-3235-9834"]);
  assert.equal(references("study21").batteryGroundCable,cable);
});
