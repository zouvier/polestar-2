import {test} from "node:test";
import assert from "node:assert/strict";
import tables from "../config/assemblies.json" with {type:"json"};
import drawings from "../config/wiring.json" with {type:"json"};
import {indexPart,references,sources} from "./part-numbers.js";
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
  const index=references("factory20"),stock=index.byId,ref=drawingReferences(stock);
  const parking=drawings.find(s=>s.page===95);
  const table=name=>tables.find(t=>t.name===name);
  const housings=table("Sensor connector housings");
  const plugs=ref.links(housings,"31682642");
  assert.equal(plugs.size,8);
  assert.equal(housings.relation,"location");
  assert.equal(housings.near.length,12);
  const harnessPlugs=parking.parts.filter(id=>id.includes("-plug-"));
  assert.deepEqual(new Set(housings.near),new Set(harnessPlugs));
  const inline=table("Inline harness connectors"),floor=table("Floor and right ABS wiring");
  assert.equal(sourceLink(inline.sheet),sources.wiring13_e27[1]);
  assert.equal(sourceLink(floor.sheet),sources.wiring13_e56[1]);
  assert.deepEqual(inline.wiring,[95,110,113,114]);
  assert.deepEqual(floor.wiring,[67,95,104,116]);
  for(const t of [inline,floor])assert.equal(t.relation,"location");
  const front=parking.devices.find(d=>d.id==="94/512").parts;
  const rear=parking.devices.find(d=>d.id==="94/541").parts;
  const cap="rear-bumper-rear-parking-harness-tail-cap";
  assert.deepEqual(inline.near,["aperture-supports-hinge-post-l","aperture-supports-hinge-post-r",
    "aperture-supports-b-pillar-l","aperture-supports-b-pillar-r",...front,cap,rear[0]]);
  assert.deepEqual(floor.near,["aperture-supports-front-sill-facing-l","aperture-supports-front-sill-facing-r",
    "front-seats-seat-controller-l","cargo-sill-catch-plate","suspension-front-upright-r",...rear]);
  assert.match(inline.note,/94\/512.*94\/541.*left-side placements are estimates/);
  assert.match(floor.note,/94\/541.*short branch.*clip/);
  for(const number of ["31409362","31409361","31344077","31344076"]){
    assert(inline.positions["1"].includes(number));
    assert.equal(ref.links(inline,number),undefined);
    const rows=index.search(number).standalone;
    if(number.startsWith("314"))assert.deepEqual(rows,[]);
    else assert.deepEqual(rows.map(r=>r.references),[
      [{type:"oe",number,status:"possible",sources:["wiring13_e27","wiring13_journal"]}]
    ]);
  }
  assert.deepEqual(floor.positions["1"],["32316013","32316014"]);
  for(const number of floor.positions["1"])assert.equal(ref.links(floor,number),undefined);
  for(const id of [...front,...rear,cap]){
    assert(!stock.has(id),id);
    const expected=[];
    if(rear.includes(id))expected.push(floor);
    if(front.includes(id)||id===cap||id===rear[0])expected.push(inline);
    if(id===cap)expected.push(table("Rear bumper harness"));
    const links=ref.related(id);
    assert(links.every(e=>!e.hit),id);
    assert.deepEqual(links.map(e=>e.table.name),expected.map(t=>t.name),id);
  }
  for(const [end,count,span] of [["Front",11,"front-bumper-parking-loom-crossover"],
                                  ["Rear",9,"rear-bumper-rear-parking-harness-bridge"]]){
    const harness=table(end+" bumper harness"),sensors=table(end+" parking sensors");
    assert.equal(harness.relation,"assembly");
    assert.equal(sourceLink(harness.sheet),sources[end==="Front"?"wiring13_e63":"wiring13_e64"][1]);
    assert.match(harness.note,end==="Front"?/estimated 94\/512.*left.*stops before/:/tail cap.*estimated 94\/541.*left/);
    assert.doesNotMatch(harness.note,/remains open|ends short of any floor wiring|location .*is unknown/i);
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
    for(const d of parking.devices.filter(d=>d.id===loom.id||(d.id.startsWith("7/")&&d.label.startsWith(end+" ")))){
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

test("open carrier jackets do not identify a door loom or connector",()=>{
  const stock=references("factory20").byId;
  for(const end of ["Front","Rear"]){
    const t=tables.find(t=>t.name===end+" door harnesses");
    assert.equal(t.relation,"location");
    assert.match(t.note,/open carrier jackets.*contents and door crossings are unknown/i);
    assert.doesNotMatch(t.note,/only local mirror leads|wiring is missing/i);
    for(const side of ["l","r"])for(const piece of ["jacket","saddle-1","saddle-2","saddle-3"]){
      const id="door-hardware-"+end.toLowerCase()+"-door-carrier-"+piece+"-"+side;
      assert(!stock.has(id),id);
      assert.deepEqual(relatedAssemblies(id),[],id);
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
  checkDrawingLinks("factory20",[1120,610,652,1248,672,1260]);
  for(const wheel of ["square20","study19","study21"])checkDrawingLinks(wheel,[1084,604,646,1212,666,1224]);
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

test("only the four pocket lights represent the possible PD03 lamp body",()=>{
  const lamps=diagram("Cabin and door lighting"),code="32289274";
  const expected=[
    [135,"10/309","door-trim-front-door-pocket-light-l"],
    [136,"10/310","door-trim-front-door-pocket-light-r"],
    [135,"10/311","door-trim-rear-door-pocket-light-l"],
    [136,"10/312","door-trim-rear-door-pocket-light-r"]
  ];
  assert.deepEqual(lamps.targets["10"][code],expected.map(row=>row[2]));
  for(const [page,key,id] of expected){
    const device=drawings.find(d=>d.page===page).devices.find(d=>d.id===key);
    assert.deepEqual([device.relationship,device.parts],["component",[id]]);
  }
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),ref=drawingReferences(index.byId);
    assert.equal(index.search(code).standalone.length,0);
    assert.deepEqual(ref.links(lamps,code,10),new Map(expected.map(([, ,id])=>[id,"possible"])));
    for(const [, ,id] of expected){
      const group=index.byId.get(id);
      assert.match(group.applicability,/PD03.*lens.*ILLMID/);
      assert.deepEqual(group.references,[{type:"oe",number:code,status:"possible",sources:["wiring13_e29","wiring13_journal"]}]);
      assert.deepEqual(ref.related(id).filter(e=>e.hit).map(e=>[e.table.name,...e.positionHits.keys()]),[[lamps.name,"10"]]);
    }
    for(const [pos,values] of Object.entries(lamps.positions))for(const value of values){
      const links=ref.links(lamps,value,pos);
      if(pos==="10"&&value===code)assert.deepEqual(links,ref.links(lamps,code,10));
      else if(pos==="7"&&value==="32289275")assert.deepEqual(links,new Map([["door-trim-rear-door-release-light-l","possible"]]));
      else if(pos==="8"&&value==="32289276")assert.deepEqual(links,new Map([["door-trim-rear-door-release-light-r","possible"]]));
      else assert.equal(links,undefined);
    }
    assert.equal(ref.links(diagram("Glove compartment"),"32289271",7),undefined);
    assert.equal(ref.links(diagram("Mirror, lamp and audio connectors"),"9187023",1),undefined);
  }
});

test("ABS location notes limit each estimated lead to the marked cut",()=>{
  for(const [axle,left,right] of [["Front","7/31","7/32"],["Rear","7/56","7/57"]]){
    const t=diagram(axle+" ABS wheel speed sensors");
    assert.equal(t.relation,"location");
    assert.deepEqual(t.wiring,[67]);
    const base="suspension-"+axle.toLowerCase()+"-";
    assert.deepEqual(t.near,["l","r"].flatMap(s=>[base+"upright-"+s,base+"bearing-envelope-"+s]));
    assert.match(t.note,/modeled seat, sensor and separate screw/);
    assert.match(t.note,/axes are unmeasured/);
    assert.match(t.note,/separate plug and short lead section are estimates\. Twin bands mark the cut/);
    assert.match(t.note,/No encoder or onward harness is modeled\. Termination.*pinout.*unverified/);
    assert.match(t.note,/parts drawing does not distinguish sides/);
    assert(t.note.includes(`Page 67 links ${left} (left) and ${right} (right) to the sensors only`));
    assert.doesNotMatch(t.note,/leads and encoders are missing|sensors, leads and mounts are missing|lack meshes/i);
    for(const side of ["l","r"]){
      const plug=base+"wheel-speed-plug-and-lead-section-"+side;
      assert(!stock.has(plug));
      assert.deepEqual(links.related(plug),[]);
    }
  }
  assert.equal(links.links(diagram("Sensor connector housings"),"8688180"),undefined);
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

test("front SAP retainers refer to the receiver sleeves, never cable saddles or sensors",()=>{
  const table=diagram("Front grille and bumper fittings"),stem="front-bumper-front-flank-sensor-";
  assert.equal(table.relation,"variant");
  assert.equal(sourceLink(table.sheet),sources.sp24body102[1]);
  assert.deepEqual(table.positions["32"],["31690333","31690334"]);
  assert.deepEqual(table.near.filter(id=>id.startsWith(stem)),[stem+"sleeve-l"]);
  for(const [hand,side,number] of [["l","left","31690333"],["r","right","31690334"]]){
    const id=stem+"sleeve-"+hand,group=stock.get(id);
    assert.deepEqual(group.ids,[id]);
    assert.deepEqual(group.references,[{type:"oe",number,status:"possible",sources:["sp24body102"]}]);
    assert(group.applicability.includes("Front "+side+" SAP retainer"));
    assert.match(group.applicability,/open grille.*Excludes sensor and cable saddle/);
    for(const piece of ["saddle","face","body","ring","harness"])assert(!stock.has(stem+piece+"-"+hand));
    assert.equal(links.links(table,number,"32"),undefined);
    assert(!links.related(id).some(e=>e.hit));
  }
});

test("an exact reference plus L or R filters the side of a receiver, bezel, wing shoe or rear disc",()=>{
  const index=references("factory20");
  for(const [stem,name,left,right] of [
    ["front-bumper-fascia-wing-shoe","Fascia wing shoe","31663662","31663663"],
    ["front-bumper-fog-bezel","Fog bezel","31663680","31663681"],
    ["front-bumper-front-flank-sensor-sleeve","Front flank sensor sleeve","31690333","31690334"],
    ["brakes-rear-replacement-disc","Rear replacement disc","09.C939.11","09.C939.11"],
    ["brakes-rear-replacement-disc","Rear replacement disc","09.C939.21","09.C939.21"]
  ]){
    const pair=["L","R"].map(side=>{
      const r={component_id:stem+"-"+side.toLowerCase(),component:name+" "+side,assembly:""};
      indexPart(r,"");
      return r;
    });
    const hits=text=>pair.filter(index.search(text).accepts);
    for(const [i,hand,code] of [[0,"L",left],[1,"R",right]]){
      assert.deepEqual(hits(code+" "+hand),[pair[i]]);
      assert.deepEqual(hits(hand+" "+code),[pair[i]]);
      assert.deepEqual(hits(code+" L R"),[]);
      assert.deepEqual(hits(code+" "+(i?"L":"R")),left===right?[pair[1-i]]:[]);
      assert.equal(index.search(code+" "+hand).matchingReference(stock.get(pair[i].component_id)).number,code);
    }
  }
});

test("front fog trim keeps its JT02 side and cannot select a JT01 cover or a lamp",()=>{
  const table=diagram("Front grille and bumper fittings"),index=references("factory20");
  assert.deepEqual(table.positions["22"],["31663680","31663681","32132266","32132267"]);
  const bezels=["L","R"].map(side=>{
    const r={component_id:"front-bumper-fog-bezel-"+side.toLowerCase(),component:"Fog bezel "+side,assembly:"Front bumper"};
    indexPart(r,"");
    return r;
  });
  const found=query=>bezels.filter(index.search(query).accepts);
  for(const [i,hand,other,number] of [[0,"left","right","31663680"],[1,"right","left","31663681"]]){
    const group=stock.get(bezels[i].component_id),[ref]=group.references;
    assert.equal(ref.number,number);
    assert.equal(ref.status,"candidate");
    assert(ref.sources.includes("sp24body102"));
    assert.match(group.applicability,/item 22.*JT02/);
    assert.deepEqual(found("JT02 fog bezel "+hand),[bezels[i]]);
    assert.deepEqual(found(number+" JT02 "+hand),[bezels[i]]);
    for(const tail of ["JT01","JT02 "+other,"JT02 VP07","JT02 lamp"])assert.deepEqual(found(number+" "+tail),[]);
  }
  for(const code of [...table.positions["22"],"31689174","31689175"]){
    assert.equal(links.links(table,code),undefined);
    if(!code.startsWith("3166368"))assert.deepEqual(found(code),[]);
  }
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

test("interior lighting items 7 and 8 select only the corresponding rear opener light",()=>{
  const ref=drawingReferences(stock);
  for(const [position,number,side,other] of [["7","32289275","l","r"],["8","32289276","r","l"]]){
    const id="door-trim-rear-door-release-light-"+side;
    const [{table}]=findAssemblies(number);
    assert.deepEqual([...ref.links(table,number,position)],[[id,"possible"]]);
    assert.equal(ref.links(table,number,position==="7"?"8":"7"),undefined);
    const [reverse]=ref.related(id);
    assert.equal(reverse.table,table);
    assert.deepEqual([...reverse.positionHits.keys()],[position]);
    changed(table.targets[position],number,["door-trim-rear-door-release-light-"+other],()=>{
      assert.throws(check,/Invalid diagram targets/);
    });
  }
});

test("expansion tank variants share one estimate and the cap stays separate",()=>{
  const sheet=diagram("Radiator and expansion tank");
  const tank="cooling-expansion-tank-r",cap="cooling-expansion-tank-cap-r";
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),drawing=drawingReferences(index.byId);
    for(const [position,code,id] of [["9","32138752",tank],["9","32382460",tank],["10","32382636",cap]]){
      assert.deepEqual([...drawing.links(sheet,code,position)],[[id,"candidate"]]);
      assert.equal(drawing.links(sheet,code,position==="9"?"10":"9"),undefined);
      assert.equal(index.search(code).standalone.length,0);
    }
    assert.match(index.byId.get(tank).applicability,/32138752 through chassis 248443 or 32382460 from chassis 248444/);
    assert(index.byId.get(cap).applicability.includes("241635/241636"));
    assert(!index.byId.has("cooling-expansion-tank-cradle-r"));
    assert.deepEqual([...index.byId.keys()].filter(id=>id.startsWith("cooling-expansion-tank-")).sort(),[cap,tank]);
  }
});

test("Battery pump links keep the two ratings and circuit variants separate",()=>{
  const name="Battery coolant circuit",table=diagram(name);
  assert.equal(table.relation,"location");
  assert.deepEqual(table.wiring,[39]);
  assert.match(table.note,/EP01 return pipe or an EP02 valve.*Hose 24 is EP02/);
  expectAt(name,1,"32238226",1,/^cooling-battery-pump-50-w$/,"candidate");
  expectAt(name,2,"32238224",1,/^cooling-battery-pump-110-w$/,"candidate");
  expectAt(name,18,"32252943",1,/^cooling-battery-pump-brace-110-w$/,"possible");
  expectAt(name,19,"32208554",1,/^cooling-battery-pump-brace-50-w$/,"candidate");
  for(const position of [20,21]){
    for(const value of table.positions[position])expectAt(name,position,value,0);
  }
  expectAt(name,28,"32208553",1,/^cooling-battery-pump-carrier$/,"possible");
  assert.equal(links.links(table,"32238225"),undefined);
  expectAt(name,22,"32339884",0);
  expectAt(name,22,"32339809",0);
  expectAt(name,24,"32339878",0);
});

test("Drive pump positions keep separate circuits, valves and mounting hardware",()=>{
  const name="Drive coolant pump and valves";
  expectAt(name,1,"32238225",1,/^drivetrain-front-drive-coolant-pump-50-w-l$/,"candidate");
  expectAt(name,2,"32208554",1,/^drivetrain-front-drive-coolant-pump-50-w-brace-l$/,"candidate");
  expectAt(name,3,"32208557",1,/^drivetrain-front-drive-coolant-pump-bracket-l$/,"possible");
  for(const position of [4,5,13]){
    for(const value of diagram(name).positions[position])expectAt(name,position,value,0);
  }
  const brace="drivetrain-front-drive-coolant-pump-50-w-brace-l";
  assert(!links.links(diagram("Battery coolant circuit"),"32208554","19")?.has(brace));
  assert.equal(links.links(diagram(name),"32238226"),undefined);
});

test("The shared brace number resolves once per circuit and drawing",()=>{
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),drawing=drawingReferences(index.byId);
    assert.equal(index.search("32208554").standalone.length,0);
    for(const [name,position,source,id] of [
      ["Battery coolant circuit","19","mech13_2601120","cooling-battery-pump-brace-50-w"],
      ["Drive coolant pump and valves","2","mech13_2601072","drivetrain-front-drive-coolant-pump-50-w-brace-l"]
    ]){
      assert.deepEqual([...drawing.links(diagram(name),"32208554",position)],[[id,"candidate"]]);
      assert.deepEqual(index.byId.get(id).references,[
        {type:"oe",number:"32208554",status:"candidate",sources:[source]}
      ]);
      assert.deepEqual(drawing.related(id).filter(r=>r.hit?.has("32208554")).map(r=>r.table.name),[name]);
    }
  }
});

test("a front cushion pan stays on its own powered base at item 17",()=>{
  const code="32260827";
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),draw=drawingReferences(index.byId);
    const match=index.search("3226 0827");
    assert.equal(match.standalone.length+match.kits.length,0);
    const ids=[...index.byId.keys()].filter(component_id=>match.accepts({component_id,index:""}));
    assert.deepEqual(ids.sort(),["front-seats-plinth-l","front-seats-plinth-r"]);
    for(const [side,source] of [["Left","sp24body098"],["Right","sp24body099"]]){
      const hand=side[0].toLowerCase(),id="front-seats-plinth-"+hand;
      const table=diagram(side+" power seat base");
      assert.deepEqual(index.byId.get(id).references,[
        {type:"oe",number:code,status:"candidate",sources:[source]}
      ]);
      assert.deepEqual([...draw.links(table,code,17)],[[id,"candidate"]]);
      assert.equal(draw.links(table,code,22),undefined);
      assert.equal(draw.links(table,code,27),undefined);
      assert.equal(draw.links(table,"32260826",20),undefined);
      assert.deepEqual(draw.links(table,"32206587",27),new Map([["front-seats-extension-bed-"+hand,"possible"]]));
      const wires=["inner-centre","inner-edge","outer-centre","outer-edge"];
      assert.deepEqual(draw.links(table,"32206519",22),new Map(wires.map(w=>["front-seats-"+w+"-squab-wire-"+hand,"possible"])));
      const back=draw.related(id).filter(e=>e.hit);
      assert.deepEqual(back.map(e=>e.table.name),[table.name]);
      assert.deepEqual(back[0].positionHits,new Map([["17",new Set([code])]]));
    }
  }
});
