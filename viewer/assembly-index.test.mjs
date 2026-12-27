import {test} from "node:test";
import assert from "node:assert/strict";
import tables from "../config/assemblies.json" with {type:"json"};
import drawings from "../config/wiring.json" with {type:"json"};
import {references} from "./part-numbers.js";
import {drawingReferences,findAssemblies,relatedAssemblies,systems,sourceLink,validateAssemblies} from "./assembly-index.js";

test("every catalogue position is reachable without merging shared numbers",()=>{
  const all=new Map();
  let positions=0,pairs=0;
  for(const table of tables){
    for(const list of Object.values(table.positions)){
      positions++;
      for(const value of list){
        if(!all.has(value))all.set(value,new Set());
        all.get(value).add(table);
        pairs++;
      }
    }
    assert.equal(new URL(sourceLink(table.sheet)).hostname,"sweden-parts.pl");
    assert(findAssemblies(table.name).some(entry=>entry.table===table),table.name);
  }
  assert.deepEqual([systems.length,tables.length,positions,pairs,all.size],[7,237,2879,5265,4139]);
  for(const [value,expected] of all){
    const matches=findAssemblies(value);
    assert.equal(matches.length,expected.size,value);
    for(const m of matches){
      assert(expected.has(m.table),value);
      assert.deepEqual([...m.hit],[value]);
    }
  }
});

test("search preserves printed values, non-unique matches and option boundaries",()=>{
  const find=q=>findAssemblies(q).map(e=>e.table.name);
  assert.deepEqual(find("32 301-649"),["Front bumper harness"]);
  assert.deepEqual(find("front bumper loom"),find("32301649"));
  assert.deepEqual(find("front bumper wiring"),find("32301649"));
  assert.deepEqual(find("rear bumper wiring"),["Rear bumper harness"]);
  assert.deepEqual(find("tyres"),find("tires"));
  assert.deepEqual(find("32310773"),find("VOLVO-32310773"));
  assert.deepEqual([...findAssemblies("32310773")[0].hit],["VOLVO-32310773"]);
  assert.equal(findAssemblies("30622715").length,6);
  assert.deepEqual(findAssemblies("32301649","Body & interior"),[]);
  assert.deepEqual(findAssemblies("00000000000"),[]);
  assert.deepEqual(findAssemblies("#"),[]);
  assert.deepEqual(findAssemblies("31395156")[0].table.near,[]);
  assert.equal(findAssemblies("32294429")[0].table.relation,"variant");
  assert.equal(findAssemblies("32248989")[0].table.relation,"location");
});

test("drawing links lead only to existing stock parts and journal pages",()=>{
  const stock=[...new Set(tables.flatMap(t=>t.near))].map(component_id=>({component_id}));
  const layers={factory20:stock,exterior:[],cabin:[]};
  validateAssemblies(layers,drawings);
  assert.throws(()=>validateAssemblies({...layers,factory20:stock.slice(1)},drawings),/Invalid diagram links/);
  assert.throws(()=>validateAssemblies(layers,[]),/Invalid diagram links/);
  for(const {component_id:id} of stock){
    assert.deepEqual(relatedAssemblies(id).map(r=>r.table),tables.filter(t=>t.near.includes(id)));
  }
  assert.deepEqual(relatedAssemblies("unknown"),[]);
  assert.deepEqual(findAssemblies("32301649")[0].table.wiring,[95,99,126]);
});

test("parking loom shortcuts preserve whole harness options and plug reference limits",()=>{
  const stock=references("factory20").byId,ref=drawingReferences(stock);
  const parking=drawings.find(s=>s.page===95);
  const table=name=>tables.find(t=>t.name===name);
  const housings=table("Sensor connector housings");
  const plugs=ref.links(housings,"31682642");
  assert.equal(plugs.size,8);
  assert.equal(housings.relation,"location");
  assert.equal(housings.near.length,12);
  const harnessPlugs=parking.parts.filter(id=>id.includes("-plug-"));
  assert.deepEqual(new Set(housings.near),new Set(harnessPlugs));
  assert(table("Inline harness connectors").wiring.includes(95));
  for(const [end,count,span] of [["Front",11,"front-bumper-parking-loom-crossover"],
                                  ["Rear",9,"rear-bumper-rear-parking-harness-bridge"]]){
    const harness=table(end+" bumper harness"),sensors=table(end+" parking sensors");
    assert.equal(harness.relation,"assembly");
    assert.deepEqual(Object.keys(harness.positions),["1"]);
    assert.equal(harness.positions["1"].length,count);
    for(const number of harness.positions["1"])assert.equal(ref.links(harness,number),undefined);
    assert.equal(harness.near[0],span);
    assert(harness.wiring.includes(95)&&sensors.wiring.includes(95));
    const loom=parking.devices.find(d=>d.id===end+"_Bumper");
    const extras=end==="Front"?["front-bumper-inner-parking-sensor-l","front-bumper-fog-lamp-r","smartzone-front-camera-case"]:[];
    assert.deepEqual(harness.near,[...loom.parts,...extras]);
    for(const id of loom.parts){
      if(!plugs.has(id))assert(!stock.has(id),id);
    }
    for(const d of parking.devices.filter(d=>d.label.startsWith(end+" "))){
      for(const id of d.parts){
        const target=d.id===end+"_Bumper"?harness:sensors;
        assert(ref.related(id).some(e=>e.table===target&&!e.hit),id);
        if(!id.includes("-plug-"))continue;
        assert(housings.near.includes(id));
        if(/^front-bumper-(inner|corner)-parking-plug-/.test(id))assert(!stock.has(id));
        else assert.equal(plugs.get(id),"candidate");
      }
    }
  }
});

test("3D references agree on the drawing and number in both directions",()=>{
  const ref=drawingReferences(references("factory20").byId);
  const ids=new Set(),values=new Set();
  let rows=0,links=0;
  for(const t of tables){
    for(const number of new Set(Object.values(t.positions).flat())){
      const parts=ref.links(t,number);
      if(!parts)continue;
      values.add(number);rows++;links+=parts.size;
      for(const [id,status] of parts){
        ids.add(id);
        assert(["known","candidate","possible"].includes(status));
        const back=ref.related(id).filter(e=>e.table===t);
        assert.equal(back.length,1);
        assert(back[0].hit.has(number));
      }
    }
  }
  assert.deepEqual([ids.size,values.size,rows,links],[1057,603,665,1327]);
  const shared=findAssemblies("30746914");
  assert.equal(shared.length,2);
  assert.equal(ref.links(shared.find(e=>e.table.name==="Front seat belts").table,"30746914").size,2);
  assert.equal(ref.links(shared.find(e=>e.table.name==="Split rear backrest frame").table,"30746914"),undefined);
  const seal="door-seals-front-door-glass-run-l";
  const [entry]=ref.related(seal);
  assert.deepEqual([...entry.hit],["31108768"]);
  assert.equal(ref.links(entry.table,"31108768").get(seal),"possible");
  assert.equal(ref.links(entry.table,"31108769").has(seal),false);
  assert.equal(ref.links(findAssemblies("32301649")[0].table,"32301649"),undefined);
});
