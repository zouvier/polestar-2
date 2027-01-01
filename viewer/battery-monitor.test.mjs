import test from "node:test";
import assert from "node:assert/strict";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import drawings from "../config/wiring.json" with {type:"json"};
import {drawingReferences,findAssemblies,sourceLink} from "./assembly-index.js";
import {references} from "./part-numbers.js";
import {drawingCount,subsystems,wiringIndex} from "./wiring.js";

const find=wiringIndex(new Map());
const [{table}]=findAssemblies("12 V cables and battery monitoring");
const variants=[
  ["31652054","candidate",/through chassis 310000/],
  ["32412660","possible",/310001–317729/],
  ["32301076","possible",/From chassis 317730/]
];
const groups=variants.map(([n])=>catalogue.standalone.find(g=>g.references.some(r=>r.number===n)));

test("4/221 is a context row on two physical pages, with no model or fuse assignment",()=>{
  const rows=drawings.flatMap(s=>s.devices),links=rows.flatMap(d=>d.parts);
  assert.deepEqual([drawingCount,drawings.length,rows.length,new Set(rows.map(d=>d.id)).size],[62,60,257,166]);
  assert.deepEqual(["component","group","context"].map(k=>rows.filter(d=>d.relationship===k).length),[46,145,66]);
  assert.deepEqual([links.length,new Set(links).size],[365,286]);
  const device=["4/221","12 V battery monitoring sensor (BMS)","context",[]];
  for(const q of ["4/221","4 / 221","BMS","12-V bms","battery monitoring sensor",device[1]]){
    assert.deepEqual(find(q).map(s=>[s.page,s.printed,s.devices.map(d=>[d.id,d.label,d.relationship,d.parts])]),
      [[15,"14/146",[device]],[38,"38/146",[device]]],q);
  }
  for(const system of subsystems)assert.deepEqual(find("4/221",system).map(s=>s.page),
    system==="Drive & charging"?[15]:["Lighting","Networks"].includes(system)?[38]:[],system);
  for(const q of ["4/221.1","4/2210","4//221","14/221","4/221x","BMS traction","BMS siren",...variants.map(v=>v[0])])
    assert.deepEqual(find(q),[],q);
});

test("the cable position connects only three distinct standalone references to Wiring",()=>{
  assert.equal(sourceLink(table.sheet),catalogue.sources.wiring13_e35[1]);
  assert.deepEqual(table.wiring,[15,38,67,68]);
  assert.deepEqual(new Set(table.positions["4"]),new Set(variants.map(v=>v[0])));
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),direct=drawingReferences(index.byId);
    const items=[...index.byId.keys()].map(component_id=>({component_id,index:""}));
    const lists=index.partition(items);
    assert.deepEqual([lists.kits.length,lists.standalone.length],[58,2167]);
    assert.deepEqual([...lists.kits,...lists.standalone,...index.byId.values()].filter(index.isBatteryMonitor),groups);
    function check(q,expected){
      const match=index.search(q);
      assert.deepEqual(match.standalone,expected,q);
      assert.deepEqual(match.kits,[],q);
      assert(!items.some(match.accepts),q);
      for(const g of expected)assert.equal(match.matchingReference(g),g.references[0]);
    }
    for(const q of ["4/221"," 4 / 221 ","12 V BMS","12V bms","12-volt BMS","12 V battery monitoring sensor","12 V battery monitoring sensor (BMS)"])check(q,groups);
    for(const [i,[n,status,range]] of variants.entries()){
      const g=groups[i],ref=g.references[0];
      assert.deepEqual([g.references.length,ref.type,ref.status],[1,"oe",status]);
      assert.match(g.applicability,range);
      assert.equal(direct.links(table,n,"4"),undefined);
      for(const code of [n,n.slice(0,4)+"-"+n.slice(4),n.slice(0,2)+" "+n.slice(2,5)+"–"+n.slice(5),"12 V BMS "+n])
        check(code,[g]);
    }
    for(const q of ["4/22","4/221.","4/221/","4/221.1","4//221","4 221","4/2210","4/221x","4/221 31652054","BMS traction"])check(q,[]);
    for(const n of ["31252171","32359834","31652493","31652494","36003806"]){
      const [other]=index.search(n).standalone;
      assert(other&&!index.isBatteryMonitor(other),n);
    }
  }
});

test("a moved, ambiguous or changed reference loses the shortcut without losing its siblings",()=>{
  const [terminal,...sensors]=groups,[ref]=terminal.references;
  function reject(obj,key,value,remaining=sensors){
    const prior=obj[key];
    try{
      obj[key]=value;
      const index=references("square20");
      assert(!index.isBatteryMonitor(terminal),key);
      for(const q of ["4/221","12 V BMS"])assert.deepEqual(index.search(q).standalone,remaining,key);
    }finally{if(prior===undefined)delete obj[key];else obj[key]=prior;}
  }
  reject(table.positions,"4",table.positions["4"].filter(n=>n!==ref.number));
  reject(table.positions,"99",["VOLVO-"+ref.number]);
  reject(catalogue.standalone[0].references[0],"aliases",[ref.number]);
  reject(catalogue.kits[0].references[0],"aliases",["3165-2054"]);
  reject(catalogue.components.find(g=>g.wheel==="factory20").references[0],"aliases",["31 652 054"]);
  reject(terminal,"references",[ref,catalogue.kits[0].references[0]]);
  reject(terminal,"references",[ref,sensors[0].references[0]],[sensors[1]]);
  reject(terminal,"name","12 V battery ground cable");
  reject(ref,"sources",["terminalClamp"]);
  reject(ref,"type","manufacturer");
  reject(ref,"status","possible");
});
