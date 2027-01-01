import test from "node:test";
import assert from "node:assert/strict";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import tables from "../config/assemblies.json" with {type:"json"};
import {drawingReferences,sourceLink} from "./assembly-index.js";
import {fuses,searchFuses} from "./fuses.js";
import {references,sources} from "./part-numbers.js";
import {fuseLink,wiringIndex} from "./wiring.js";

const code="32359043",wheels=["factory20","square20","study19","study21"];
const cable=tables.find(t=>sourceLink(t.sheet)===sources.wiring13_e35[1]);
const group=catalogue.standalone.find(g=>g.references.some(r=>r.number===code));
const find=wiringIndex(new Map());

test("15/42 identifies only the drawing context on three shared BEV sheets",()=>{
  const pages=[[15,"14/146"],[67,"63/146"],[68,"68/146"]];
  for(const q of ["15/42","15 / 42","12 V battery fuse box","12 V battery fuse box (BFB)","BFB","bfb"]){
    const hits=find(q);
    assert.deepEqual(hits.map(s=>[s.page,s.printed]),pages);
    for(const {devices} of hits)assert.deepEqual(devices.map(d=>[d.id,d.label,d.relationship,d.parts]),
      [["15/42","12 V battery fuse box (BFB)","context",[]]]);
  }
  for(const q of ["15/42.1","15 / 42.1","15/42.BR","15/042","15/420",code])assert.deepEqual(find(q),[],q);
  for(const [id,pages] of [["4/221",[15,38]],["4/238",[30,48,54]]]){
    assert.deepEqual(find(id).map(s=>s.page),pages);
    assert(find(id).every(s=>s.devices.length===1&&s.devices[0].id===id&&!s.devices[0].parts.length));
  }
  assert.equal(fuseLink("15/42"),undefined);
  assert.deepEqual(searchFuses("15/42"),[]);
  assert.equal(fuses.length,80);
  assert.deepEqual(find("15/49").map(s=>[s.page,s.box]),[[7,"hood"]]);
  assert.deepEqual(find("15/50").map(s=>[s.page,s.box]),[[5,"glove"]]);
  for(const q of ["fuse","fuses","12v fuse","12 V fuses","12-V FUSES"]){
    assert.deepEqual(find(q).map(s=>s.page),[5,7]);
    assert.deepEqual(new Set(find(q).flatMap(s=>s.devices.map(d=>d.fuse))),new Set(fuses));
  }
});

test("only cable position 7 supplies the standalone candidate on every wheel setup",()=>{
  assert.deepEqual(cable.wiring,[15,38,67,68]);
  assert.equal(cable.relation,"location");
  assert.deepEqual(cable.near,["front-compartment-front-side-service-shroud-l","front-compartment-front-storage-bin"]);
  assert.deepEqual(cable.positions[6],["32142366"]);
  assert.deepEqual(cable.positions[7],[code]);
  assert.deepEqual(group.references,[{number:code,type:"oe",status:"candidate",sources:["unit_terminal_al","unit_terminal_pm","wiring13_e35"]}]);
  for(const wheel of wheels){
    const index=references(wheel),lookup=q=>index.search(q).standalone.map(g=>g.references[0].number);
    assert.equal(index.batteryFuseBox,group);
    assert.equal(drawingReferences(index.byId).links(cable,code,"7"),undefined);
    for(const q of ["BFB"," bFb ","15/42"," 15 \t/ 42 ","15/ 42",code,"3235 9043","323.59‑043",group.name]){
      const result=index.search(q);
      assert.deepEqual(result.kits,[]);
      assert.equal(result.standalone.length,1,q);
      assert.equal(result.standalone[0],group);
      assert.equal(result.matchingReference(group),group.references[0]);
    }
    assert.deepEqual(new Set(lookup("4/221")),new Set(cable.positions[4]));
    for(const q of ["15/42.1","15/42.BR","15/49","15/50","4/238","15/999","015/42","15/042",
      "BFB.1","BFB left","BFB 15/42","1 5 / 42","15/4","15/420","15/42 left","15 / 42 right","0"+code,code+" left",code+" right"])
      assert.deepEqual(lookup(q),[],q);
    for(const n of ["32142366","31252282","32264198"])assert.deepEqual(lookup(n),[n]);
    assert.deepEqual(lookup("battery fuse box"),["32264198",code,"31252282"]);
    assert.deepEqual(lookup("positive terminal fuse box"),["32264198",code,"32142366"]);
    assert(!index.search("15/42").accepts({index:"15/42"}));
  }
});

test("a changed source, position, grade or competing claim disables the device shortcut",()=>{
  function reject(obj,key,value){
    const original=Object.getOwnPropertyDescriptor(obj,key);
    try{
      obj[key]=value;
      const index=references("study19");
      assert.equal(index.batteryFuseBox,undefined,key);
      for(const q of ["15 / 42","BFB"])assert.deepEqual(index.search(q).standalone,[],key);
    }finally{if(original)Object.defineProperty(obj,key,original);else delete obj[key];}
  }
  const [ref]=group.references;
  for(const k of ref.sources)reject(sources,k,sources.wiring13_e36);
  reject(ref,"number","32142366");
  reject(ref,"sources",ref.sources.slice(0,2));
  reject(ref,"status","known");
  reject(ref,"type","manufacturer");
  reject(ref,"aliases",["32142366"]);
  reject(group,"references",[ref,ref]);
  reject(group,"wheel","factory20");
  reject(group,"applicability","Different variant");
  reject(cable,"sheet",tables[0].sheet);
  reject(cable,"relation","assembly");
  for(const values of [[],["32142366"],[code,"32142366"],[code,code]])reject(cable.positions,"7",values);
  reject(cable.positions,"9",["VOLVO-"+code]);
  reject(tables[0].positions,"999",[code]);
  for(const kind of ["standalone","kits"])reject(catalogue,kind,[...catalogue[kind],{...group}]);
  reject(catalogue,"kits",[...catalogue.kits,{references:[{number:"other",aliases:["VOLVO-"+code]}]}]);
  for(const wheel of wheels)reject(catalogue,"components",[...catalogue.components,
    {wheel,ids:["other"],references:[{number:"other",aliases:["3235-9043"]}]}]);
  assert.equal(references("factory20").batteryFuseBox,group);
});
