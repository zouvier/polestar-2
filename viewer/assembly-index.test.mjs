import {test} from "node:test";
import assert from "node:assert/strict";
import tables from "../config/assemblies.json" with {type:"json"};
import drawings from "../config/wiring.json" with {type:"json"};
import {references,sources} from "./part-numbers.js";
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
  const stock=[...new Set([...tables.flatMap(t=>t.near),...references("factory20").byId.keys()])].map(component_id=>({component_id}));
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

function checkDrawingLinks(wheel,expected){
  const ref=drawingReferences(references(wheel).byId);
  const ids=new Set(),values=new Set();
  let rows=0,links=0,positions=0,buttons=0;
  for(const t of tables){
    for(const number of new Set(Object.values(t.positions).flat())){
      const parts=ref.links(t,number);
      const union=new Map();
      for(const [pos,values] of Object.entries(t.positions)){
        if(!values.includes(number))continue;
        const at=ref.links(t,number,pos);
        if(t.relation==="absent")assert.equal(at,undefined);
        if(t.relation==="variant"&&at){
          assert.deepEqual([t.name,pos,number,...at],["Front grille and bumper fittings","12","39795011",
            ["front-bumper-front-tow-eye-cap-r","known"]]);
        }
        if(at){positions++;buttons+=at.size;}
        for(const [id,status] of at||[])union.set(id,status);
        for(const id of parts?.keys()||[]){
          const back=ref.related(id).find(e=>e.table===t);
          assert.equal(!!back.positionHits.get(pos)?.has(number),!!at?.has(id));
        }
      }
      assert.deepEqual(parts,union.size?union:undefined);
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
  assert.deepEqual([ids.size,values.size,rows,links,positions,buttons],expected,wheel);
}

test("3D references agree on the drawing and number in both directions",()=>{
  checkDrawingLinks("factory20",[1102,596,636,1229,656,1241]);
  for(const wheel of ["square20","study19","study21"])checkDrawingLinks(wheel,[1066,590,630,1193,650,1205]);
  const ref=drawingReferences(references("factory20").byId);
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

const diagram=name=>{
  const table=tables.find(t=>t.name===name);
  assert(table,name);
  return table;
};
const stock=references("factory20").byId,links=drawingReferences(stock);
function expectAt(name,position,value,count,pattern,status){
  const table=diagram(name),pos=String(position);
  assert(table.positions[pos].includes(value),[name,pos,value].join(" "));
  const direct=links.links(table,value,pos);
  if(!count){
    assert.equal(direct,undefined,name+" "+pos);
    return;
  }
  assert.equal(direct?.size,count,name+" "+pos);
  for(const [id,level] of direct){
    assert.match(id,pattern);
    if(status)assert.equal(level,status);
    const back=links.related(id).find(e=>e.table===table);
    assert(back.positionHits.get(pos).has(value));
  }
  return direct;
}

test("ABS location notes distinguish modeled pickups from missing leads",()=>{
  for(const axle of ["Front","Rear"]){
    const t=diagram(axle+" ABS wheel speed sensors");
    assert.equal(t.relation,"location");
    assert.deepEqual(t.wiring,[67]);
    const base="suspension-"+axle.toLowerCase()+"-";
    assert.deepEqual(t.near,["l","r"].flatMap(s=>[base+"upright-"+s,base+"bearing-envelope-"+s]));
    assert.match(t.note,/modeled seat, sensor and separate screw/);
    assert.match(t.note,/axes are unmeasured/);
    assert.match(t.note,/Leads and encoders are missing/);
    assert.doesNotMatch(t.note,/sensors, leads and mounts are missing|lack meshes/i);
  }
  assert.match(diagram("Rear ABS wheel speed sensors").note,/FC19.*416944.*Factory, chassis and fit are unconfirmed/);
});

test("ABS variants share the pickup pair while each screw stays on its own drawing",()=>{
  const front=diagram("Front ABS wheel speed sensors"),rear=diagram("Rear ABS wheel speed sensors");
  const pair=(axle,kind="")=>["l","r"].map(side=>"suspension-"+axle+"-wheel-speed-sensor"+kind+"-"+side);
  const heads=Array.from({length:7},(_,i)=>"drivetrain-rear-cover-head-"+(i+1));
  assert.match(rear.note,/FC19 lists 31362355 through chassis 416943 and 32424276 from 416944/);
  assert.match(stock.get(heads[0]).applicability,/IHRA cover, item 6.*fit are unverified/);
  for(const [table,key,pos,codes,ids,level] of [
    [front,"mech13_5903920","1",["32279594"],pair("front"),"candidate"],
    [rear,"mech13_5903940","1",["31362355","32424276"],pair("rear"),"candidate"],
    [front,"mech13_5903920","2",["30640964"],pair("front","-screw"),"possible"],
    [rear,"mech13_5903940","2",["30640964"],pair("rear","-screw"),"possible"],
    [diagram("Rear axle inverter"),"wiring13_e14","6",["30640964"],heads,"possible"]
  ]){
    assert.equal(sourceLink(table.sheet),sources[key][1]);
    assert.deepEqual(table.positions[pos],codes);
    for(const code of codes){
      assert.deepEqual(table.targets[pos][code],ids);
      assert.deepEqual(links.links(table,code,pos),new Map(ids.map(id=>[id,level])));
    }
    for(const id of ids){
      assert.deepEqual(stock.get(id).references,codes.map(number=>({type:"oe",number,status:level,sources:[key]})));
      const hits=links.related(id).filter(e=>e.hit);
      assert.deepEqual(hits.map(e=>e.table),[table]);
      assert.deepEqual(hits[0].positionHits,new Map([[pos,new Set(codes)]]));
    }
  }
});

test("audio and unrelated mounting citations stay searchable without direct targets",()=>{
  expectAt("Cabin speakers and subwoofer",15,"999404",0);
  expectAt("Steering column and lock",15,"32221099",0);
  expectAt("Electric steering rack",6,"32221099",1,/^cockpit-column-rack-wiper$/);
  expectAt("Front subframe and lower beam",14,"30746615",0);
  expectAt("Front wheel suspension",12,"30746615",2,/wishbone-leading-pin-/);
  expectAt("Headlamp washers",9,"31352294",0);
  expectAt("Windscreen cowl and drains",5,"30622606",2,/washer-branch-/);
  expectAt("Windscreen cowl and drains",6,"30622606",0);
  expectAt("Liftback exterior handle",1,"32417394",0);
  for(const [name,value] of [["Rear axle inverter","30640964"],["Window regulators","999404"]]){
    for(const id of links.links(diagram(name),value).keys()){
      assert.deepEqual(links.related(id).filter(e=>e.hit?.has(value)).map(e=>e.table.name),[name]);
    }
  }
});

test("door hardware follows the correct end in both directions",()=>{
  for(const [code,a,b,front,rear,level] of [
    ["999404",3,11,6,6,"possible"],["974687",4,12,4,2,"candidate"],["986035",8,16,8,4,"possible"]
  ]){
    const table=diagram("Window regulators");
    const left=expectAt(table.name,a,code,front,/^window-lifts-front-door-/,level);
    const right=expectAt(table.name,b,code,rear,/^window-lifts-rear-door-/,level);
    assert.equal(links.links(table,code).size,left.size+right.size);
    for(const [pos,map] of [[a,left],[b,right]])for(const id of map.keys()){
      const entry=links.related(id).find(e=>e.table===table);
      assert.deepEqual([...entry.positionHits.keys()],[String(pos)]);
    }
    assert.equal(links.links(table,code,"1"),undefined);
    assert.equal(links.links(table,code,"99"),undefined);
  }
  expectAt("Exterior mouldings",5,"30622612",26,/^cladding-front-door-blade-clip-/);
  expectAt("Exterior mouldings",7,"30622612",18,/^cladding-rear-door-blade-clip-/);
  expectAt("Front compartment covers",3,"30622612",6,/deck-clip-(274|387|537)-/);
  expectAt("Front compartment covers",5,"30622612",4,/deck-clip-(110|223)-/);
  expectAt("Front compartment covers",10,"30622612",0);
  expectAt("Exterior rocker mouldings",5,"30622612",16,/-rocker-clip-/);
  expectAt("Front door handles and locks",4,"32239115",1,/^handles-front-door-pull-rear-seal-r$/);
  expectAt("Rear door handles and locks",3,"32239115",2,/^handles-rear-door-pull-rear-seal-[lr]$/);
  expectAt("Side doors and hinges",13,"30622875",8,/^pillar-hardware-front-/);
  expectAt("Side doors and hinges",15,"30622875",8,/^pillar-hardware-rear-/);
});

test("separate axles, joints, sides and equipment without splitting shared leaders",()=>{
  const front="Front wheel suspension",rear="AWD rear suspension";
  expectAt(front,7,"30746608",8,/^suspension-front-upright-register-/,"possible");
  expectAt(rear,5,"30746608",8,/^suspension-rear-upright-register-/,"possible");
  expectAt("RWD rear suspension",4,"30746608",0);
  expectAt(rear,12,"30622791",2,/-camber-inner-pin-/);
  expectAt(rear,14,"30622791",2,/-camber-outer-pin-/);
  expectAt(rear,22,"30746612",4,/-(toe-inner|spring-fork)-pin-/);
  expectAt(rear,23,"30746612",2,/-toe-outer-pin-/);
  for(const pos of [5,8])expectAt("19-inch front brakes",pos,"30622811",4,/^suspension-front-upright-.*-caliper-pin-/);
  for(const pos of [11,15])expectAt("18-inch rear brakes",pos,"30640777",4,/^suspension-rear-upright-.*-caliper-pin-/);
  for(const [side,end] of [["Left",/-l$/],["Right",/-r$/]]){
    expectAt(side+" front seat padding and trim",12,"32206474",1,end);
    expectAt(side+" power seat base",2,"32137607",4,end);
    expectAt(side+" power seat base",8,"32332033",1,end);
  }
  expectAt("Front fitted carpet",3,"8641612",2,/-l$/);
  expectAt("Front fitted carpet",8,"8641612",2,/-r$/);
  expectAt("Front and hatch emblems",1,"40007887",1,/nose-star-b$/);
  expectAt("Front and hatch emblems",2,"40007887",1,/nose-star-a$/);
  expectAt("Front and hatch emblems",5,"40007887",2,/nose-star-[ab]$/);
  expectAt("Front bumper cover",2,"39795011",1,/front-tow-eye-cap-r$/,"known");
  expectAt("Front grille and bumper fittings",12,"39795011",1,/front-tow-eye-cap-r$/,"known");
  expectAt("20-inch alloy rims",1,"32294897",2,/^front-wheels-/);
  const alternate=drawingReferences(references("study19").byId);
  assert.equal(alternate.links(diagram("20-inch alloy rims"),"32294897","1"),undefined);
  for(const name of ["Front grille and bumper fittings","Studless winter wheels","Non-active front dampers"]){
    const table=diagram(name);
    assert(table.near.length);
    for(const id of table.near)assert(links.related(id).some(e=>e.table===table&&!e.hit));
  }
});

test("same part, distinct confidence and separate service and market options",()=>{
  const name="Liftback latch and striker";
  const prior=expectAt(name,5,"30622925",2,/cargo-sill-catch-screw-/,"possible");
  const next=expectAt(name,5,"31308581",2,/cargo-sill-catch-screw-/,"candidate");
  assert.deepEqual([...prior.keys()],[...next.keys()]);
  for(const code of ["32281579","32281580"])expectAt("Brake hydraulics and booster",2,code,0);
  expectAt("Single charging inlet loom · CJ05 and CJ06",24,"32265998",1,/^charging-lower-protective-cap$/);
});

const all=[...new Set([...stock.keys(),...tables.flatMap(t=>t.near)])].map(component_id=>({component_id}));
const check=()=>validateAssemblies({factory20:all,exterior:[],cabin:[]},drawings);
function changed(obj,key,value,run){
  const before=Object.getOwnPropertyDescriptor(obj,key);
  try{
    if(value===undefined)delete obj[key];
    else obj[key]=value;
    run();
  }finally{
    if(before)Object.defineProperty(obj,key,before);
    else delete obj[key];
  }
}

test("unreviewed repeats fail closed and stale scoped targets fail validation",()=>{
  const table=diagram("Exterior mouldings"),numbers=table.targets["5"];
  const expected=numbers["30622612"];
  try{
    delete numbers["30622612"];
    assert.equal(drawingReferences(stock).links(table,"30622612","5"),undefined);
    assert.throws(check,/Missing diagram targets/);
    for(const bad of [[expected[0],expected[0]],["not-a-component"],["cockpit-column-rack-wiper"]]){
      numbers["30622612"]=bad;
      assert.throws(check,/Invalid diagram targets/);
    }
  }finally{numbers["30622612"]=expected;}
  check();
});

test("carrier hardware keeps its possible grade and only two window positions",()=>{
  const code="30622725",name="Window regulators",table=diagram(name);
  const expected=new Set();
  for(const [end,count,pos] of [["front",13,"5"],["rear",12,"13"]]){
    const matches=expectAt(name,pos,code,2*count,/^window-lifts-.*-door-lift-plate-bolt-/,"possible");
    for(const hand of ["l","r"])for(let i=1;i<=count;i++){
      const id="window-lifts-"+end+"-door-lift-plate-bolt-"+i+"-"+hand;
      expected.add(id);
      assert(matches.has(id));
      const g=stock.get(id);
      assert.deepEqual(g.references,[{type:"oe",number:code,status:"possible",
        sources:["wiring13_e02","wiring13_e03","wiring13_e61","wiring13_e62","sp24body026"]}]);
      assert.match(g.applicability,/grade/i);
      const hits=links.related(id).filter(e=>e.hit);
      assert.equal(hits.length,1);
      assert.equal(hits[0].table,table);
      assert.deepEqual([...hits[0].positionHits.keys()],[pos]);
      assert(!matches.has(id.replace("-bolt-","-insert-")));
    }
  }
  const search=references("factory20").search(code);
  assert.equal(search.kits.length+search.standalone.length,0);
  assert.deepEqual(new Set([...stock.keys()].filter(component_id=>search.accepts({component_id,index:""}))),expected);
  assert.deepEqual(new Set(links.links(table,code).keys()),expected);
  const entries=findAssemblies(code);
  assert.equal(entries.length,9);
  let keys=0;
  for(const {table:t} of entries){
    if(t!==table)assert.equal(links.links(t,code),undefined,t.name);
    for(const [pos,values] of Object.entries(t.positions)){
      if(!values.includes(code))continue;
      keys++;
      if(t!==table||!["5","13"].includes(pos))assert.equal(links.links(t,code,pos),undefined);
    }
  }
  assert.equal(keys,12);
});

test("only the documented right cap crosses the open-grille boundary",()=>{
  const id="front-bumper-front-tow-eye-cap-r",code="39795011";
  const cover=diagram("Front bumper cover"),grille=diagram("Front grille and bumper fittings");
  assert.deepEqual([cover.relation,grille.relation],["assembly","variant"]);
  assert.deepEqual(findAssemblies(code).map(e=>e.table),[cover,grille]);
  assert.deepEqual(stock.get(id).references,[{type:"oe",number:code,status:"known",
    sources:["ext39795011painted","ext39795011sweden","sp24body102"]}]);
  for(const wheel of ["factory20","square20","study19","study21"]){
    const byId=references(wheel).byId,ref=drawingReferences(byId);
    const hits=ref.related(id).filter(e=>e.hit);
    assert.deepEqual(hits.map(e=>e.table),[cover,grille]);
    for(const [table,pos] of [[cover,"2"],[grille,"12"]]){
      assert.deepEqual(table.targets[pos][code],[id]);
      assert.deepEqual(table.shared[code],[pos]);
      assert.deepEqual([...ref.links(table,code,pos)],[[id,"known"]]);
      const back=hits.find(e=>e.table===table);
      assert.deepEqual(back.hit,new Set([code]));
      assert.deepEqual(back.positionHits,new Map([[pos,new Set([code])]]));
    }
    assert.equal(ref.links(grille,code,"2"),undefined);
    assert.equal(ref.links(cover,code,"12"),undefined);
    for(const value of ["39795922","39795931"]){
      assert.equal(ref.links(cover,value,"3"),undefined);
      assert.equal(ref.links(grille,value,"11"),undefined);
    }
    byId.delete(id);
    const missing=drawingReferences(byId);
    assert.equal(missing.links(cover,code),undefined);
    assert.equal(missing.links(grille,code),undefined);
    assert(!missing.related(id).some(e=>e.hit));
  }
});

test("a variant needs its own approval and the same documented part on a cited assembly",()=>{
  const id="front-bumper-front-tow-eye-cap-r",code="39795011",ref=stock.get(id).references[0];
  const cover=diagram("Front bumper cover"),grille=diagram("Front grille and bumper fittings");
  const reject=()=>{
    assert.throws(check,/diagram targets/);
    const index=drawingReferences(stock);
    assert.equal(index.links(grille,code),undefined);
    assert(!index.related(id).some(e=>e.table===grille&&e.hit));
  };
  for(const [table,pos,key] of [[cover,"2","ext39795011sweden"],[grille,"12","sp24body102"]]){
    changed(table.targets[pos],code,undefined,reject);
    changed(table.targets[pos],code,["rear-bumper-rear-tow-eye-cap-r"],reject);
    changed(table,"shared",undefined,reject);
    changed(table.shared,code,[pos,pos],()=>assert.throws(check,/diagram targets/));
    changed(ref,"sources",ref.sources.filter(k=>k!==key),reject);
  }
  changed(ref,"status","candidate",reject);
  changed(ref,"status","possible",reject);
  changed(ref,"number","3979-5011",reject);
  changed(grille.targets,"11",{"39795922":[id]},()=>{
    assert.throws(check,/Invalid diagram targets/);
    assert.equal(drawingReferences(stock).links(grille,"39795922","11"),undefined);
  });
  // Another occurrence on the same sheet never inherits the reviewed position.
  changed(grille.positions,"99",[code],()=>{
    assert.throws(check,/Missing diagram targets/);
    assert.equal(drawingReferences(stock).links(grille,code,"99"),undefined);
  });
  // Removing both reuse declarations permits an explicit exclusion, keeping the active part.
  changed(grille,"shared",undefined,()=>changed(cover,"shared",undefined,()=>{
    changed(grille.targets["12"],code,[],()=>{
      check();
      const index=drawingReferences(stock);
      assert.equal(index.links(grille,code),undefined);
      assert.equal(index.links(cover,code,"2").get(id),"known");
    });
    changed(grille,"targets",undefined,()=>changed(cover,"targets",undefined,reject));
  }));
  check();
});

test("an eligible citation cannot borrow another position's targets",()=>{
  const regulators=diagram("Window regulators");
  const inverter=diagram("Rear axle inverter");
  const front=diagram("Front ABS wheel speed sensors"),rear=diagram("Rear ABS wheel speed sensors");
  for(const [table,pos,code,wrong] of [
    [regulators,"3","999404",regulators.targets["11"]["999404"]],
    [diagram("Cabin speakers and subwoofer"),"15","999404",regulators.targets["3"]["999404"]],
    [front,"2","30640964",inverter.targets["6"]["30640964"]],
    [rear,"2","30640964",inverter.targets["6"]["30640964"]],
    [inverter,"6","30640964",front.targets["2"]["30640964"]],
    [inverter,"6","30640964",rear.targets["2"]["30640964"]],
    [front,"2","30640964",rear.targets["2"]["30640964"]],
    [rear,"2","30640964",front.targets["2"]["30640964"]],
    [regulators,"5","30622725",regulators.targets["13"]["30622725"]],
    [diagram("Traction battery through chassis 241237"),"49","30622725",regulators.targets["5"]["30622725"]]
  ]){
    for(const bad of [[wrong[0]],wrong]){
      changed(table.targets[pos],code,bad,()=>{
        assert.throws(check,/Invalid diagram targets/);
        const current=drawingReferences(stock);
        assert.equal(current.links(table,code,pos),undefined);
        assert(!current.related(wrong[0]).some(e=>e.table===table&&e.positionHits?.get(pos)?.has(code)));
      });
    }
  }
  changed(regulators.targets["3"],"999404",[],()=>{
    check();
    const current=drawingReferences(stock);
    assert.equal(current.links(regulators,"999404",3),undefined);
    assert.equal(current.links(regulators,"999404",11).size,6);
  });
  check();
});

test("target maps require own enumerable keys and dense arrays of unique IDs",()=>{
  const table=diagram("Window regulators"),code="999404",box=table.targets["3"],ids=box[code];
  const reject=()=>{
    assert.throws(check,/diagram targets/);
    assert.equal(drawingReferences(stock).links(table,code,"3"),undefined);
  };
  const hidden=Object.defineProperty({},code,{value:ids});
  const getter=Object.defineProperty({},code,{enumerable:true,get(){throw Error("unexpected getter");}});
  for(const obj of [Object.create(box),hidden,getter,Object.assign([],box),null,"",{}]){
    changed(table.targets,"3",obj,reject);
  }
  const sparse=ids.slice();delete sparse[0];
  for(const bad of [ids[0],{...ids},null,[null],sparse,Object.assign(ids.slice(),{extra:true})]){
    changed(box,code,bad,reject);
  }
  for(const bad of [Object.create(table.targets),Object.assign([],table.targets),null,[]]){
    changed(table,"targets",bad,reject);
  }
  const plain=diagram("Front bumper harness");
  for(const key of ["shared","targets"]){
    for(const bad of [null,[],{},42,{"1":{}}]){
      changed(plain,key,bad,()=>assert.throws(check,/Invalid diagram targets/));
    }
  }
  changed(table,"positions",Object.assign([],table.positions),()=>assert.throws(check,/positions/));
  changed(table,"relation",["assembly"],()=>assert.throws(check,/Invalid diagram links/));
  changed(table.targets,"3",Object.assign(Object.create(null),box),()=>{
    check();
    assert.deepEqual([...drawingReferences(stock).links(table,code,"3").keys()].sort(),[...ids].sort());
  });
  check();
});
