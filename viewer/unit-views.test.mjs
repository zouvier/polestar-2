import test from "node:test";
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {fileURLToPath} from "node:url";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import {drawingReferences,findAssemblies} from "./assembly-index.js";
import {references,status} from "./part-numbers.js";
import {availableUnit,inIsolation,unitViews} from "./unit-views.js";

const records=new Map();
function add(assembly_id,...ids){
  for(const component_id of ids)records.set(component_id,{component_id,assembly_id,index:""});
}
add("cooling-module","cooling-front-heat-exchanger-core","cooling-front-heat-exchanger-frame",
  "cooling-radiator-inlet-chute","cooling-twin-fan-shroud","cooling-fan-tab-screw-lower-r");
add("cockpit","cockpit-accelerator","cockpit-accelerator-arm","cockpit-accelerator-ribs","cockpit-brake");
for(const s of ["l","r"]){
  add("cooling-module","cooling-cooling-fan-"+s,"cooling-fan-drive-"+s,"cooling-fan-controller-"+s,
    "cooling-fan-connector-"+s,"cooling-fan-rotor-screw-1-"+s);
  add("front-subframe",...["cushion","ring","collar","bridge","bridge-insert","seat-1-pin"].map(n=>"subframes-front-drive-shelf-"+n+"-"+s));
}
const drives=[["l","31690370","31689669"],["r","31690371","31689670"]];
const driveID=(name,side)=>"hatch-linkage-gate-drive-"+name+"-"+side;
const pieces=["barrel","guide","plunger","base-eye","top-eye"];
for(const [s] of drives){
  for(const name of [...pieces,"upper-pin","lower-pin","upper-retainer","lower-clevis"]){
    const id=driveID(name,s),body=["plunger","top-eye"].includes(name)?"plunger":"barrel";
    records.set(id,{component_id:id,assembly_id:"hatch-drive-"+s,index:"",class:"Hatch linkage",
      motion_track:"liftback/"+body+"-"+s});
  }
  add("hatch-drive-"+s,"hatch-linkage-gate-hinge-pivot-"+s);
}

// Include neighboring hardware and trim with otherwise valid metadata.
function model(assembly_id,kind,role,motion_track,ids){
  for(const component_id of ids)records.set(component_id,{component_id,assembly_id,class:kind,role,motion_track,index:""});
}
const controls=["audio-switch-housing","audio-switch-rim","audio-switch-socket","hazard-key","hazard-triangle",
  "rear-demister-key","rear-demister-legend","windscreen-demister-key","windscreen-demister-legend",
  "knob","knob-skirt","knob-mark","knob-pause-inner","knob-pause-outer"].map(s=>"centre-console-"+s);
model("centre-console","Centre console","interior","",[...controls,...["audio-fixing-rear-r","audio-return-l",
  "loom-switch-plug","loom-switch-lead","audio-socket-key","shift-bezel","selector-panel","shift-gate"].map(s=>"centre-console-"+s)]);
const keys=["switch-bezel","close-switch","lock-switch"].map(p=>"closure-trim-liftback-"+p);
model("liftback","Closure trim","trim","liftback",[...keys,"closure-trim-liftback-pull-l","closure-trim-liftback-pull-r"]);
const vents=side=>["air-outlet","outlet-vanes","vent-slider","vent-dial","vent-blade-1",
  "vent-blade-2","vent-blade-3"].map(p=>"cockpit-"+side+"-"+p);
const windowFace=door=>["","-inlay","-foot"].map(p=>"door-trim-"+door.slice(0,-2)+"-window-switch-1"+p+door.slice(-2));
const stays=[];
add("hood","panels-hood");
for(const hand of ["l","r"]){
  model("cockpit","Cockpit","interior","",[...vents(hand==="l"?"left":"right"),
    "cockpit-climate-face-branch-"+hand,"cockpit-speaker-grille","cockpit-climate-face-register"]);
  for(const axle of ["front","rear"]){
    const door=axle+"-door-"+hand;
    model(door,"Door trim","cabinside",door,[...windowFace(door),...["window-switch-1-recess","switch-surround","lock-key"]
      .map(p=>"door-trim-"+axle+"-door-"+p+"-"+hand)]);
  }
  const strut=name=>"bonnet-hardware-hood-strut-"+name+"-"+hand;
  for(const part of ["rod","case","guide","upper-eye","lower-eye"]){
    const track=["lower-eye","rod"].includes(part)?"rod":"case";
    model("hood-linkage-"+hand,"Bonnet hardware","hardware","hood/"+track+"-"+hand,[strut(part)]);
    stays.push(strut(part));
  }
  model("hood-linkage-"+hand,"Bonnet hardware","hardware","hood/case-"+hand,
    ["upper-eye-pin","rail-boss","hinge-forward-link"].map(p=>"bonnet-hardware-hood-"+p+"-"+hand));
}
model("front-door-l","Door trim","cabinside","front-door-l",["window-switch-2","window-switch-3",
  "window-switch-4","window-inhibit","memory-m"].map(p=>"door-trim-front-door-"+p+"-l"));
const passenger=windowFace("front-door-r"),rear=[...windowFace("rear-door-l"),...windowFace("rear-door-r")];
const positions=[
  ["31688645","16",vents("left"),"rear"],["31688646","17",vents("right"),"rear"],
  ["32451697","11",keys,"front"],["31688415","5",stays,"high"],["32350222","1",controls,"switchgear"],
  ["32334084","2",passenger,"switchgear"],["32334084","4",rear,"switchgear"]
];

const items=[
  ["31686548","1",2,/^cooling-front-heat-exchanger-(core|frame)$/],
  ["31686296","9",8,/^subframes-front-drive-shelf-(cushion|ring|collar|bridge)-[lr]$/],
  ["32264188","1",3,/^cockpit-accelerator(-arm|-ribs)?$/],
  ["31686169","1",7,/^cooling-(twin-fan-shroud|(cooling-fan|fan-drive|fan-controller)-[lr])$/]
];
const sheet=code=>findAssemblies(code)[0].table;

test("drawing and unit row open the same limited group without a component claim",()=>{
  const views=unitViews(records,true);
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),direct=drawingReferences(index.byId);
    for(const [number,pos,count,allowed] of items){
      const table=sheet(number),match=index.search(number),[group]=match.standalone;
      assert.equal(match.standalone.length,1);
      assert.equal(group.ids,undefined);
      assert.equal(match.kits.length,0);
      assert(![...records.values()].some(match.accepts));
      const ref=match.matchingReference(group),route=views.forReference(ref);
      assert.equal(views.at(table,pos,number),route);
      assert.equal(route.scope.id,[table.sheet,pos,number].join("/"));
      assert.equal(views.forReference({...ref}),undefined);
      assert.equal(views.at(table,"99",number),undefined);
      assert.equal(views.at({...table},pos,number),undefined);
      assert.equal(direct.links(table,number,pos),undefined);
      const shown=[...records.values()].filter(r=>inIsolation(route.scope,r));
      assert.equal(shown.length,count);
      for(const r of records.values())assert.equal(shown.includes(r),allowed.test(r.component_id));
      for(const r of shown){
        const frame=r.component_id==="cooling-front-heat-exchanger-frame";
        assert.equal(status(index.byId.get(r.component_id)),frame?"possible":"unknown");
        assert(!direct.related(r.component_id).some(e=>e.hit?.has(number)));
      }
    }
  }
});

test("no inferred routes for missing, shared, conditional, superseded, kit or unrelated items",()=>{
  const views=unitViews(records,true),index=references("factory20");
  const active=[];
  for(const {table} of findAssemblies())for(const [pos,numbers] of Object.entries(table.positions)){
    for(const number of numbers)if(views.at(table,pos,number))active.push([number,pos]);
  }
  const expected=[...items,...positions].map(([n,p])=>[n,p]);
  for(const [,early,late] of drives)expected.push([early,"1"],[late,"1"]);
  assert.deepEqual(active.sort(),expected.sort());
  for(const number of ["32138752","32382460","32382636","31684226","32238225","32238226","32238224",
    "30668661","982759","30769467","32339809","32339884","32339836","32339837","36003979","32253803",
    "32339601","607463","32382007","31686551","30622986","30746915"]){
    for(const group of index.search(number).standalone)
      for(const ref of group.references)assert.equal(views.forReference(ref),undefined);
  }
  for(const kit of catalogue.kits)for(const ref of kit.references)assert.equal(views.forReference(ref),undefined);
});

test("missing or misclassified geometry suppresses the entire route and fails build validation",()=>{
  const table=sheet("31686169"),view=unitViews(records).at(table,"1","31686169");
  for(const id of view.scope.members){
    const next=new Map(records);
    for(const bad of [null,{...records.get(id),assembly_id:"cabin-blower"},{...records.get(id),component_id:"cockpit-brake"}]){
      if(bad)next.set(id,bad);else next.delete(id);
      assert(!availableUnit(view.scope,next));
      assert.equal(unitViews(next).forReference(view.ref),undefined);
      assert.throws(()=>unitViews(next,true),/Invalid related assembly.*31686169/);
    }
  }
  const rotor=records.get("cooling-cooling-fan-l");
  assert(inIsolation({field:"component_id",id:rotor.component_id},rotor));
  assert(!inIsolation({field:"component_id",id:"cooling-cooling-fan-r"},rotor));
  assert(inIsolation({field:"assembly_id",id:"cooling-module"},rotor));
});

function change(obj,key,value,check){
  const present=Object.hasOwn(obj,key),old=obj[key];
  try{obj[key]=value;check();}finally{if(present)obj[key]=old;else delete obj[key];}
}

for(const args of [["original"],["source","31688645"],["steering","31688645"],["pages","32451697","32334084"],
  ["alias","32334084"],["combined","31688645","32451697","32334084"]]){
  test("cold related-unit evidence · "+args[0],()=>{
    const fixture=fileURLToPath(new URL("./unit-evidence-fixture.mjs",import.meta.url));
    execFileSync(process.execPath,["--single-threaded",fixture,...args],{input:JSON.stringify([...records])});
  });
}

test("the listing URL and printed number must agree even if the source key stays the same",()=>{
  const {sources}=catalogue;
  for(const [key,other,number] of [
    ["unit_vent_l_al","unit_vent_r_al","31688645"],["unit_vent_r_al","unit_vent_l_al","31688646"],
    ["unit_vent_r_no","unit_media_ctrl_no","31688646"],["unit_media_ctrl_no","unit_vent_r_no","32350222"],
    ["unit_media_ctrl_al","unit_vent_l_al","32350222"]
  ]){
    const [label,url]=sources[key],[wrongLabel,wrongUrl]=sources[other];
    const [group]=references("factory20").search(number).standalone;
    for(const wrong of [[label,wrongUrl],[wrongLabel,url],[label,url+"other"]]){
      change(sources,key,wrong,()=>{
        assert.equal(unitViews(records).forReference(group.references[0]),undefined);
        assert.throws(()=>unitViews(records,true),new RegExp(number));
      });
    }
    change(sources,key,["Listing · "+number,url],()=>unitViews(records,true));
  }
});

test("steering scope and related journal pages are independent of extra descriptive text and ordering",()=>{
  const index=references("factory20");
  for(const [number,pos] of positions){
    const table=sheet(number),[group]=index.search(number).standalone;
    const reject=()=>{
      const reduced=unitViews(records);
      assert.equal(reduced.forReference(group.references[0]),undefined);
      assert.equal(reduced.at(table,pos,number),undefined);
      assert.throws(()=>unitViews(records,true),/Invalid related assembly/);
    };
    for(const note of ["Right hand drive","RIGHT‑HAND‑DRIVE","R.H.D. only","RHD"]){
      change(group,"applicability",group.applicability+" "+note,reject);
    }
    if(number==="32350222"){
      for(const other of ["right-hand-drive","unspecified"]){
        change(group,"applicability",group.applicability.replace("left-hand-drive",other),reject);
      }
      change(group,"applicability",group.applicability.replace("left-hand-drive","LHD"),()=>unitViews(records,true));
    }
    change(group,"applicability",group.applicability+" Check local finish.",()=>unitViews(records,true));
    change(table,"wiring",[67],reject);
    change(table,"wiring",[...table.wiring,67],reject);
    if(table.wiring.length)change(table,"wiring",table.wiring.slice(1),reject);
    change(table,"wiring",table.wiring.slice().reverse(),()=>unitViews(records,true));
    change(table.positions,"99",["VOLVO-"+number],reject);
  }
});

test("a second use of a number never inherits another position or sheet's view",()=>{
  const fan=sheet("31686169"),other=sheet("31686548"),ref=unitViews(records).at(fan,"1","31686169").ref;
  const reject=()=>{
    assert.equal(unitViews(records).forReference(ref),undefined);
    assert.throws(()=>unitViews(records,true),/Invalid related assembly/);
  };
  for(const kind of ["location","absent","variant"])change(fan,"relation",kind,reject);
  change(ref,"sources",["unit_dual_fan_al"],reject);
  change(ref,"number","31686548",reject);
  change(fan.positions,"1",["31686169","31686548"],reject);
  change(catalogue,"standalone",[...catalogue.standalone,{name:"Ambiguous",references:[{...ref}]}],reject);
  change(fan,"positions",{...fan.positions,"2":["31686169"]},()=>{
    change(other.positions,"2",["31686169"],()=>{
      const views=unitViews(records,true);
      assert(views.at(fan,"1","31686169"));
      assert.equal(views.at(fan,"2","31686169"),undefined);
      assert.equal(views.at(other,"2","31686169"),undefined);
    });
  });
});

test("each liftback drive shares one side view across two chassis ranges and no pin links",()=>{
  const table=sheet("31690370"),views=unitViews(records,true);
  assert.notEqual(views.at(table,"1","31690370").scope.id,views.at(table,"1","31690371").scope.id);
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),direct=drawingReferences(index.byId);
    for(const [side,early,late] of drives){
      const view=views.at(table,"1",early),name=side==="l"?"left":"right";
      assert.equal(view.camera,name);
      assert.equal(view,views.at(table,"1",late));
      assert.equal(view.scope.assembly,"hatch-drive-"+side);
      assert.deepEqual([...records.values()].filter(r=>inIsolation(view.scope,r)).map(r=>r.component_id),
        pieces.map(p=>driveID(p,side)));
      for(const id of view.scope.members)assert.equal(status(index.byId.get(id)),"unknown");
      for(const code of [early,late]){
        const hit=index.search(code),[group]=hit.standalone,ref=hit.matchingReference(group);
        assert.equal(hit.standalone.length,1);assert.equal(hit.kits.length,0);
        assert(![...records.values()].some(hit.accepts));
        assert.equal(ref.number,code);assert.equal(ref.type,code===early?"oe":"manufacturer");
        assert.equal(ref.status,"candidate");assert(ref.sources.includes("sp24body062"));
        assert.equal(views.forReference(ref),view);assert.equal(views.forReference({...ref}),undefined);
        assert.equal(views.at({...table},"1",code),undefined);assert.equal(views.at(table,"2",code),undefined);
        assert.equal(direct.links(table,code,"1"),undefined);
        assert(!index.search(code+(side==="l"?" right":" left")).standalone.length);
        for(const id of view.scope.members)assert(!direct.related(id).some(e=>e.hit?.has(code)));
      }
      assert.match(view.conditions[0],new RegExp(early+" through chassis 66479.*paired replacement"));
      assert.match(view.conditions[1],new RegExp(late+" from chassis 66480"));
      assert.doesNotMatch(view.conditions[1],/paired/);
      for(const level of ["upper","lower"]){
        const id=driveID(level+"-pin",side),group=index.byId.get(id);
        assert.equal(status(group),"possible");assert.equal(group.references[0].number,"30640955");
        assert.equal(views.forReference(group.references[0]),undefined);
        assert(direct.related(id).some(e=>e.hit?.has("30640955")));
      }
    }
    for(const [pos,numbers] of Object.entries(table.positions))if(pos!=="1"){
      for(const code of numbers)assert.equal(views.at(table,pos,code),undefined);
    }
  }
});

test("a missing or changed drive body suppresses both choices on that side only",()=>{
  const table=sheet("31690370");
  for(const [side,early,late] of drives){
    const view=unitViews(records,true).at(table,"1",early),other=side==="l"?"31690371":"31690370";
    for(const id of view.scope.members){
      const r=records.get(id);
      for(const bad of [null,{...r,component_id:driveID("upper-pin",side)},{...r,assembly_id:"other"},
        {...r,class:"Other"},{...r,motion_track:undefined},{...r,motion_track:"liftback"},
        {...r,motion_track:"liftback/"+(r.motion_track.includes("barrel")?"plunger":"barrel")+"-"+side},
        {...r,motion_track:r.motion_track.replace(/.$/,side==="l"?"r":"l")}]){
        const next=new Map(records);
        if(bad)next.set(id,bad);else next.delete(id);
        const routes=unitViews(next);
        assert(!availableUnit(view.scope,next));
        assert.equal(routes.scopeFor(view.scope.id),undefined);
        for(const code of [early,late])assert.equal(routes.at(table,"1",code),undefined);
        assert(routes.at(table,"1",other));
        assert.throws(()=>unitViews(next,true),/Invalid related assembly sp24body062/);
      }
    }
  }
});

test("drive controls require the original side, drawing, applicability and two distinct standalone rows",()=>{
  const table=sheet("31690370"),index=references("factory20");
  for(const [,early,late] of drives){
    const [group]=index.search(early).standalone,[oe,mark]=group.references;
    function reject(){
      const routes=unitViews(records);
      for(const code of [early,late])assert.equal(routes.at(table,"1",code),undefined);
      for(const ref of [oe,mark])assert.equal(routes.forReference(ref),undefined);
      assert.throws(()=>unitViews(records,true),/Invalid related assembly sp24body062/);
    }
    for(const refs of [[oe],[mark],[oe,oe],[mark,oe],[oe,mark,{...mark}]])change(group,"references",refs,reject);
    change(group,"name","Other side",reject);
    change(group,"applicability",group.applicability.replace("66480","66481"),reject);
    change(group,"ids",["hatch-linkage-gate-drive-barrel-l"],reject);
    change(group,"wheel","factory20",reject);
    for(const ref of [oe,mark]){
      change(ref,"sources",ref.sources.filter(s=>s!=="sp24body062"),reject);
      change(ref,"sources",undefined,reject);
      change(ref,"aliases",["30640955"],reject);
      change(ref,"status","possible",reject);
      change(ref,"type",ref===oe?"manufacturer":"oe",reject);
      change(table,"targets",{"1":{[ref.number]:[]}},reject);
      change(table.positions,"1",table.positions[1].filter(n=>n!==ref.number),reject);
    }
    change(table.positions,"1",[...table.positions[1],"30640955"],reject);
    change(table,"relation","location",reject);
    change(table,"near",table.near.filter(id=>!id.includes("drive-barrel")),reject);
    change(catalogue.sources,"sp24body062",catalogue.sources.sp24body051,reject);
    change(catalogue,"standalone",[...catalogue.standalone,{...group}],reject);
    change(catalogue,"kits",[...catalogue.kits,{...group}],reject);
    change(catalogue,"components",[...catalogue.components,{references:[{...oe,number:"other",aliases:[late]}]}],reject);
  }
});

test("six complete references add seven drawing scopes without assigning a number to any child",()=>{
  const views=unitViews(records,true),all=positions.flatMap(([,,ids])=>ids);
  assert.equal(all.length,50);assert.equal(new Set(all).size,50);
  function verify(scope,ids){
    assert.equal(views.scopeFor(scope.id),scope);
    assert(Object.isFrozen(scope)&&Object.isFrozen(scope.members)&&Object.isFrozen(scope.sites));
    assert(availableUnit(scope,records));
    assert.deepEqual([...scope.members].sort(),[...ids].sort());
    assert.deepEqual([...records.values()].filter(r=>inIsolation(scope,r)).map(r=>r.component_id).sort(),[...ids].sort());
  }
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),direct=drawingReferences(index.byId);
    for(const [number,position,ids,camera] of positions){
      const table=sheet(number),match=index.search(number),[group]=match.standalone;
      assert.equal(match.standalone.length,1);assert.equal(match.kits.length,0);
      assert(![...records.values()].some(match.accepts));
      const ref=match.matchingReference(group),unit=views.forReference(ref),view=views.at(table,position,number);
      assert.equal(view.ref,ref);assert.equal(view.camera,camera);
      assert.equal(ref.status,"candidate");assert.equal(ref.type,"oe");
      assert.equal(views.forReference({...ref}),undefined);
      assert.equal(views.at({...table},position,number),undefined);
      assert.equal(views.at(table,position," "+number),undefined);
      assert.equal(views.at(table,Number(position),number),undefined);
      assert.equal(view.scope.id,[table.sheet,position,number].join("/"));
      assert.equal(direct.links(table,number),undefined);
      for(const id of ids){
        assert.equal(index.byId.get(id),undefined);
        assert(!direct.related(id).some(e=>e.hit?.has(number)));
      }
      verify(view.scope,ids);
      if(number==="32334084"){
        verify(unit.scope,[...passenger,...rear]);
        assert.notEqual(unit.scope.id,view.scope.id);
        assert.equal(views.at(table,"2+4",number),undefined);
        assert.match(view.title,position==="2"?/Front right.*LHD passenger/:/Rear.*left and right/);
        assert.match(view.note,/connector missing/);
      }else assert.equal(view,unit);
    }
  }
  assert.equal(views.at(sheet("32350222"),"1","32350223"),undefined);
  assert.match(views.at(sheet("32350222"),"1","32350222").note,/32350222.*C101 only/);
  assert.match(views.at(sheet("31688415"),"5","31688415").note,/Pack quantity.*unconfirmed.*Piston/);
  assert.match(views.at(sheet("32451697"),"11","32451697").note,/two-key.*connector missing/);
});

test("a wrong ID, hand, body or missing piece fails the full unit and its scoped drawings",()=>{
  const views=unitViews(records,true);
  for(const [number,pos,ids] of positions){
    const table=sheet(number),view=views.at(table,pos,number),unit=views.forReference(view.ref);
    for(const id of ids){
      const r=records.get(id),next=new Map(records);
      const otherTrack=r.motion_track==="liftback"?"hood":r.motion_track.replace(/-[lr]$/,m=>m==="-l"?"-r":"-l")||"liftback";
      if(number==="31688415"){
        const swapped=r.motion_track.replace(/case|rod/,part=>part==="case"?"rod":"case");
        assert(!inIsolation(view.scope,{...r,motion_track:swapped}),id);
      }
      for(const bad of [{...r,component_id:id+"-extra"},{...r,assembly_id:"front-door-l"},
        {...r,class:"Other"},{...r,role:"other"},{...r,motion_track:undefined},
        {...r,motion_track:otherTrack}]){
        next.set(id,bad);
        assert(!availableUnit(view.scope,next),id);
        assert(!availableUnit(unit.scope,next),id);
        assert(!inIsolation(unit.scope,bad),id);
      }
      next.delete(id);
      const reduced=unitViews(next);
      assert.equal(reduced.forReference(view.ref),undefined);
      assert.equal(reduced.scopeFor(unit.scope.id),undefined);
      for(const [code,p] of positions)if(code===number){
        assert.equal(reduced.at(table,p,number),undefined);
        assert.equal(reduced.scopeFor(views.at(table,p,number).scope.id),undefined);
      }else assert(reduced.at(sheet(code),p,code));
      assert.throws(()=>unitViews(next,true),new RegExp("Invalid related assembly.*"+number));
    }
  }
});

test("unit routes reject ambiguous evidence, replacement numbers, variants and changed drawing boundaries",()=>{
  const index=references("factory20");
  for(const [number,pos,ids] of positions){
    const [group]=index.search(number).standalone,[ref]=group.references,table=sheet(number);
    const reject=()=>{
      const reduced=unitViews(records);
      assert.equal(reduced.forReference(ref),undefined);
      assert.equal(reduced.at(table,pos,number),undefined);
      assert.throws(()=>unitViews(records,true),/Invalid related assembly/);
    };
    change(group,"name","Unknown side",reject);
    change(group,"wheel","factory20",reject);
    change(group,"ids",[],reject);
    change(group,"applicability","Other option",reject);
    change(group,"applicability",group.applicability+" From chassis 66480.",reject);
    if(number==="32350222"){
      change(group,"applicability",group.applicability.replace("C101","C102"),reject);
      for(const values of [[number],["32350223"],[number,"32319767"]])change(table.positions,pos,values,reject);
    }
    change(group,"applicability",group.applicability+" Replaced by 30640955.",reject);
    change(group,"references",[ref,{...ref,number:"30640955"}],reject);
    change(ref,"sources",ref.sources.slice(0,-1),reject);
    change(ref,"sources",[...ref.sources,"sp24body062"],reject);
    change(ref,"aliases",["30640955"],reject);
    change(ref,"status","known",reject);
    change(ref,"type","manufacturer",reject);
    change(ref,"supersededBy","30640955",reject);
    change(table,"name","Adjacent assembly",reject);
    change(table,"relation","variant",reject);
    change(table,"near",[],reject);
    if(number==="32334084")change(table,"near",table.near.filter(id=>!id.endsWith("-1-l")),reject);
    if(number==="31688645")change(table,"near",table.near.filter(id=>!id.endsWith("-branch-l")),reject);
    change(table,"targets",{[pos]:{[number]:[]}},reject);
    change(table,"shared",{[number]:[pos]},reject);
    change(table.positions,pos,[],reject);
    change(table.positions,pos,[...table.positions[pos],"30640955"],reject);
    change(table.positions,"99",[number],reject);
    change(catalogue.sources,ref.sources.at(-1),catalogue.sources.sp24body062,reject);
    change(catalogue,"standalone",[...catalogue.standalone,{...group}],reject);
    change(catalogue,"kits",[...catalogue.kits,{...group}],reject);
    change(catalogue,"components",[...catalogue.components,{ids:[ids[0]],references:[{...ref,number:"30640955"}]}],reject);
    change(catalogue,"components",[...catalogue.components,{references:[{...ref,number:"other",
      aliases:[number.slice(0,4)+"-"+number.slice(4)]}]}],reject);
  }
});
