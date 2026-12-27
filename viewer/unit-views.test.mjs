import test from "node:test";
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {fileURLToPath} from "node:url";
import axleTables from "../config/assemblies.json" with {type:"json"};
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
const audio=["switch-base","switch-bed","voice","voice-legend","display-mode","display-mode-legend",
  "next","next-legend","previous","previous-legend","volume-up","volume-up-legend","volume-down",
  "volume-down-legend","confirm","confirm-legend"].map(n=>"cockpit-steering-right-"+n);
model("steering-wheel","Cockpit","interior","",[...audio,...["rim","spoke-carrier","left-switch-base",
  "left-switch-bed","left-cruise","left-cruise-legend","left-control-bezel","right-control-bezel"]
  .map(n=>"cockpit-steering-"+n)]);
const positions=[
  ["32266081","1",audio,"rear"],
  ["31688645","16",vents("left"),"rear"],["31688646","17",vents("right"),"rear"],
  ["32451697","11",keys,"front"],["31688415","5",stays,"high"],["32350222","1",controls,"switchgear"],
  ["32334084","2",passenger,"switchgear"],["32334084","4",rear,"switchgear"]
];

// Real axle groups include other pieces with the same role and assembly.
// Model both sides here, even when only one is on the selected drawing.
const axleIDs=(axle,side,names,drive=false)=>names.map(n=>(drive?"drivetrain-":"suspension-")+axle+"-"+n+"-"+side);
const shaftParts=(axle,h)=>axleIDs(axle,h,["inboard-boot","outboard-boot","halfshaft","joint-shank"],true);
const armParts=h=>axleIDs("front",h,["wishbone-arm","ball-joint-carrier","ball-joint-stem","ball-joint-gaiter"]);
const both=["l","r"];
const leadBush=both.flatMap(h=>axleIDs("front",h,["wishbone-leading-liner","wishbone-leading-bush","wishbone-leading-sleeve"]));
const springBush=both.flatMap(h=>axleIDs("rear",h,["lower-pivot-bush","lower-pivot-sleeve"]));
const bearingParts=axle=>both.flatMap(h=>axleIDs(axle,h,["wheel-hub-proxy","bearing-envelope"]));
for(const axle of ["front","rear"])for(const h of both){
  const sus=axle+"-suspension-"+h,body=axle+"-drive";
  const ids=names=>axleIDs(axle,h,names);
  model(body,"Drivetrain","shaft","",[...shaftParts(axle,h),
    ...axleIDs(axle,h,["axle-bolt","axle-washer","output-collar","reduction-cover"],true)]);
  model(body,"Drivetrain","housing","",["drivetrain-"+axle+"-output-lip-"+(h==="l"?"left":"right")+"-insert"]);
  model(sus,"Suspension","hub","",ids(["wheel-hub-proxy"]));
  model(sus,"Suspension","link","",ids(["bearing-envelope","upright","upright-register-low-aft","wheel-speed-sensor"]));
  if(axle==="front"){
    model(sus,"Suspension","link","",[...armParts(h),...leadBush.filter(id=>id.endsWith("-"+h)),
      ...ids(["ball-joint-1-pin","ball-joint-1-nut","wishbone-leading-pin","wishbone-leading-nut",
        "wishbone-aft-liner","wishbone-aft-bush","wishbone-aft-sleeve","wishbone-aft-pin","upright-clamp-bolt","thrust-bearing"])]);
  }else{
    model(sus,"Suspension","link","",ids(["lower-pivot-bush","lower-pivot-sleeve","lower-pivot-pin","lower-pivot-nut",
      "lower-spring-arm","spring-fork-bush","spring-fork-sleeve","toe-inner-bush","camber-outer-bush","blade-outer-cover"]));
  }
}
const axleRows=[
  ["36003706","10",shaftParts("front","l"),"left"],["36003707","7",shaftParts("front","r"),"right"],
  ["36003828","4",shaftParts("rear","l"),"left"],["36003829","1",shaftParts("rear","r"),"right"],
  ["32333546","1",armParts("l"),"left"],["32333547","1",armParts("r"),"right"],
  ["32283990","2",leadBush],["32268170","8",springBush]
];
const axleSheet=(number,pos)=>findAssemblies(number).find(({table:t})=>t.relation==="assembly"&&t.positions[pos]?.includes(number)).table;
const hubCodes=["32370046","32451846"];
for(const code of hubCodes)axleRows.push([code,"5",bearingParts("front")],[code,"3",bearingParts("rear")]);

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
  const expected=[...items,...positions,...axleRows].map(([n,p])=>[n,p]);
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
  ["alias","32334084"],["combined","31688645","32451697","32334084"],
  ["audioPage","32266081"],["audioModel","32266081"],["audioAlias","32266081"],["mark","36003706"],
  ["shaftPage","36003706","36003707","36003828","36003829"],["shaftSource","36003828"],
  ["supplier","32333546","32333547","32283990","32268170"],["bearingSource","32451846","32370046"],
  ["option","32451846","32370046"],["variant","32268170","32451846","32370046"]]){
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

test("seven complete references add eight drawing scopes without assigning a number to any child",()=>{
  const views=unitViews(records,true),all=positions.flatMap(([,,ids])=>ids);
  assert.equal(all.length,66);assert.equal(new Set(all).size,66);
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

test("audio keys stay on the right spoke, separate from the left controls and trim",()=>{
  const table=sheet("32266081"),views=unitViews(records,true);
  const view=views.at(table,"1","32266081");
  assert.equal(view.scope.assembly,"steering-wheel");
  assert.match(view.note,/Right spoke only/);
  assert.deepEqual(view.ref.sources,["wiring13_e34"]);
  assert.equal(views.at(table,"2","32266082"),undefined);
  assert.equal(views.at(table,"2","32266081"),undefined);
  assert.equal(views.at(table,"1","32266082"),undefined);
  assert.equal(views.forReference(references("factory20").search("32266082").standalone[0].references[0]),undefined);
  const reject=()=>{
    const reduced=unitViews(records);
    assert.equal(reduced.forReference(view.ref),undefined);
    assert.equal(reduced.at(table,"1","32266081"),undefined);
    assert.throws(()=>unitViews(records,true),/Invalid related assembly wiring13_e34 1 32266081/);
  };
  change(table,"near",["cockpit-steering-left-switch-base"],reject);
  change(table,"positions",{"1":["32266082"],"2":["32266081"]},reject);
  change(table,"relation","location",reject);
  change(view.ref,"status","possible",reject);
  const [group]=references("factory20").search("32266081").standalone;
  change(group,"applicability",group.applicability.replace("Audio controls at 1.","Cruise controls at 2."),reject);
  change(group,"applicability",group.applicability.replace("MY24 E400V36","MY25 E400V37"),reject);
  change(group,"applicability",group.applicability+" RHD only.",reject);
  for(const id of audio){
    const r=records.get(id),wrong=new Map(records);
    wrong.set(id,{...r,component_id:id.replace("-right-","-left-")});
    assert.equal(unitViews(wrong).forReference(view.ref),undefined);
    assert(!inIsolation(view.scope,wrong.get(id)));
  }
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

test("the ten new groups share no pieces with each other or the twelve existing groups",()=>{
  const view=unitViews(records,true),choices=new Set(["32266081",...axleRows.map(([n])=>n)]);
  const prior=new Set(),added=new Set(),members=new Set(),selected=[];
  for(const group of catalogue.standalone)for(const ref of group.references){
    const unit=view.forReference(ref);
    if(!unit)continue;
    if(choices.has(ref.number)){
      assert.equal(ref.type,"oe");
      assert.equal(ref.status,"candidate");
      added.add(unit);selected.push(ref.number);
    }else prior.add(unit);
  }
  assert.equal(prior.size,12);assert.equal(added.size,10);
  assert.equal(selected.length,11);assert.deepEqual(new Set(selected),choices);
  for(const unit of added)for(const id of unit.scope.members){
    assert(!members.has(id),id);
    members.add(id);
  }
  assert.equal(members.size,58);
  for(const unit of prior)for(const id of unit.scope.members)assert(!members.has(id),id);
});

test("axle source identity, unlinked journal sheets and excluded RWD options remain scoped",()=>{
  const original=unitViews(records,true);
  for(const [n,pos] of axleRows){
    const table=axleSheet(n,pos),route=original.at(table,pos,n);
    const reject=()=>{
      const views=unitViews(records);
      for(const ref of route.refs)assert.equal(views.forReference(ref),undefined);
      assert.equal(views.at(table,pos,n),undefined);
      assert(views.at(sheet("32266081"),"1","32266081"));
      assert.throws(()=>unitViews(records,true),/Invalid related assembly/);
    };
    change(table,"wiring",[67],reject);
    for(const key of route.refs.flatMap(ref=>ref.sources)){
      const [label,url]=catalogue.sources[key];
      change(catalogue.sources,key,[label,url+"/other"],reject);
    }
    if(hubCodes.includes(n)||n==="32268170"){
      const {table:rwd}=findAssemblies(n).find(e=>e.table.relation==="variant");
      const position=hubCodes.includes(n)?"3":"8";
      change(rwd,"sheet",rwd.sheet+"-other",reject);
      change(rwd,"wiring",[67],reject);
      change(rwd.positions,position,[...rwd.positions[position],"36013414"],reject);
    }
  }
});

test("AWD shafts and suspension units isolate only reviewed sites on every wheel setup",()=>{
  const views=unitViews(records,true);
  const verify=(scope,ids)=>{
    assert(availableUnit(scope,records));assert.equal(views.scopeFor(scope.id),scope);
    assert(Object.isFrozen(scope)&&Object.isFrozen(scope.members)&&Object.isFrozen(scope.sites));
    assert.deepEqual([...scope.members].sort(),[...ids].sort());
    assert.deepEqual([...records.values()].filter(r=>inIsolation(scope,r)).map(r=>r.component_id).sort(),[...ids].sort());
  };
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel),links=drawingReferences(index.byId);
    for(const [n,pos,ids,side] of axleRows){
      const t=axleSheet(n,pos),match=index.search(n),[g]=match.standalone,ref=match.matchingReference(g);
      const local=views.at(t,pos,n),unit=views.forReference(ref);
      assert.equal(match.standalone.length,1);assert.equal(match.kits.length,0);
      assert.equal(ref.status,"candidate");assert.equal(ref.type,"oe");assert.equal(ref.number,n);
      assert.equal(views.forReference({...ref}),undefined);
      assert.equal(local.position,pos);assert(local.refs.includes(ref));assert(unit.refs.includes(ref));
      assert.equal(views.at(t,Number(pos),n),undefined);assert.equal(views.at(t,pos," "+n),undefined);
      assert.equal(views.at({...t},pos,n),undefined);assert.equal(links.links(t,n,pos),undefined);
      assert(![...records.values()].some(match.accepts));
      verify(local.scope,ids);
      for(const id of ids){
        assert.equal(index.byId.get(id),undefined);assert(!links.related(id).some(e=>e.hit?.has(n)));
      }
      if(side){
        assert(!index.search(n+(side==="left"?" right":" left")).standalone.length);
        assert(ids.every(id=>id.endsWith("-"+side[0])));
        assert(local.title.toLowerCase().includes(side));
      }
      if(hubCodes.includes(n)){
        assert.equal(views.at(t,pos,hubCodes.find(c=>c!==n)),local);
        assert.equal(unit,views.forReference(g.references.find(r=>r.number!==n)));
        verify(unit.scope,[...bearingParts("front"),...bearingParts("rear")]);
        assert.notEqual(local.scope,unit.scope);
        assert.match(local.title,pos==="5"?/Front.*AG02.*XA0F/:/Rear AWD.*XA0F/);
        assert.match(local.conditions[0],/32451846.*413599/);
        assert.match(local.conditions[1],/32370046.*413598.*Replaced by 32451846/);
        assert.match(local.note,/Factory 19.*XA0F only/);
      }else{
        assert.equal(local,unit);assert.equal(local.ref,ref);assert.equal(local.number,n);
        assert.equal(local.scope.id,[t.sheet,pos,n].join("/"));
        for(const mark of g.references.slice(1)){
          assert.equal(index.search(mark.number).matchingReference(g),mark);
          assert.equal(views.forReference(mark),undefined);
          assert.equal(views.at(t,pos,mark.number),undefined);
        }
      }
    }
    for(const n of ["36013414","36013415","36003784","36003804","36003824","36003895","36011192","32346249",
      "32395075","32221447","67086","67087","32246344","31681694","31476060","32436419","30735856","31437853"]){
      const match=index.search(n),[group]=match.standalone;
      assert.equal(match.standalone.length,1,n);
      const ref=match.matchingReference(group);
      assert.equal(views.forReference(ref),undefined);
      if(["36013414","36013415"].includes(n)){
        assert.equal(ref.status,"known");assert.deepEqual(ref.sources,["halfshaft24"]);
        assert.equal(findAssemblies(n).length,0);
      }
    }
  }
  const [rwd]=findAssemblies().filter(e=>e.table.name==="RWD rear suspension");
  for(const [pos,values] of Object.entries(rwd.table.positions))for(const n of values)assert.equal(views.at(rwd.table,pos,n),undefined);
  for(const n of ["32331434","32451810","32451845"])assert.equal(views.at(axleSheet("32451846","5"),"5",n),undefined);
  assert.match(views.at(axleSheet("32268170","8"),"8","32268170").note,/36\.2 mm/);
});

test("missing and wrong-hand members withdraw affected groups and dependent drawing anchors",()=>{
  const old=unitViews(records,true),tested=new Set();
  for(const [n,pos] of axleRows){
    const t=axleSheet(n,pos),route=old.at(t,pos,n),unit=old.forReference(route.refs[0]);
    if(tested.has(unit))continue;
    tested.add(unit);
    for(const id of unit.scope.members){
      const r=records.get(id),mirror=records.get(id.slice(0,-1)+(id.endsWith("l")?"r":"l"));
      assert(mirror);
      const axle=r.assembly_id.startsWith("front")?"rear":"front";
      const wrongSide={...r,assembly_id:r.assembly_id.replace(/-[lr]$/,id.endsWith("l")?"-r":"-l")};
      for(const bad of [null,mirror,{...r,assembly_id:axle+r.assembly_id.slice(r.assembly_id.indexOf("-"))},
        {...r,class:"Other"},{...r,role:"other"},{...r,motion_track:undefined},{...r,motion_track:"liftback"},
        ...(r.assembly_id.endsWith("drive")?[]:[wrongSide])]){
        const next=new Map(records);
        if(bad)next.set(id,bad);else next.delete(id);
        assert(!availableUnit(unit.scope,next),id);
        if(bad&&bad!==mirror)assert(!inIsolation(unit.scope,bad),id);
        if(bad&&bad!==mirror)continue;
        const reduced=unitViews(next);
        assert.equal(reduced.scopeFor(unit.scope.id),undefined);
        for(const ref of unit.refs)assert.equal(reduced.forReference(ref),undefined);
        for(const [code,at] of axleRows){
          const sheet=axleSheet(code,at),prior=old.at(sheet,at,code);
          // The two arm bodies also locate the separate leading bushings.
          const anchor=code==="32283990"&&/^suspension-front-wishbone-arm-[lr]$/.test(id);
          if(anchor||prior.refs.some(ref=>unit.refs.includes(ref))){
            assert.equal(reduced.at(sheet,at,code),undefined);
            assert.equal(reduced.scopeFor(prior.scope.id),undefined);
          }else assert(reduced.at(sheet,at,code),id+" should not affect "+code);
        }
        assert.throws(()=>unitViews(next,true),/Invalid related assembly/);
      }
    }
  }
  assert.equal(tested.size,9);
});

test("axle views reject stale codes, variant reuse, changed evidence and new assignments",()=>{
  const initial=unitViews(records,true),ix=references("factory20");
  const rwd=findAssemblies("32451846").find(e=>e.table.relation==="variant").table;
  const unrelated=sheet("31686548");
  for(const [n,pos,ids] of axleRows){
    const t=axleSheet(n,pos),group=ix.search(n).standalone[0];
    const prior=initial.at(t,pos,n),unit=initial.forReference(prior.refs[0]);
    const reject=()=>{
      const v=unitViews(records);
      for(const ref of prior.refs)assert.equal(v.forReference(ref),undefined);
      assert.equal(v.scopeFor(unit.scope.id),undefined);assert.equal(v.scopeFor(prior.scope.id),undefined);
      assert.equal(v.at(t,pos,n),undefined);
      assert.throws(()=>unitViews(records,true),/Invalid related assembly/);
    };
    for(const [k,value] of [["name","Other hand"],["ids",[]],["wheel","factory20"],
      ["applicability",group.applicability+" Replaced by 36013414."],["applicability","Unknown"],
      ["references",group.references.slice(1)],["references",[...group.references].reverse()]]){
      change(group,k,value,reject);
    }
    for(const ref of group.references){
      change(ref,"status","known",reject);change(ref,"status","possible",reject);
      change(ref,"number","36013415",reject);change(ref,"type",ref.type==="oe"?"manufacturer":"oe",reject);
      change(ref,"sources",ref.sources.slice(1),reject);change(ref,"aliases",["36013414"],reject);
      change(ref,"supersededBy","36013414",reject);
    }
    change(catalogue,"kits",[...catalogue.kits,{...group}],reject);
    change(catalogue,"standalone",[...catalogue.standalone,{...group}],reject);
    change(catalogue,"components",[...catalogue.components,{ids:[ids[0]],references:[{number:"other"}]}],reject);
    change(catalogue,"components",[...catalogue.components,{references:[{number:"other",aliases:[n.slice(0,4)+"-"+n.slice(4)]}]}],reject);
    const source=group.references[0].sources.find(k=>catalogue.sources[k][1].endsWith(t.sheet));
    assert(source);
    for(const k of group.references[0].sources)change(catalogue.sources,k,catalogue.sources.sp24body062,reject);
    change(group,"applicability","Other market. "+group.applicability,reject);
    // The reverse search index is already live. Even a newly inserted
    // drawing or a replaced table object must invalidate a stale match.
    axleTables.push({...unrelated,positions:{"7":[n]}});
    try{reject();}finally{axleTables.pop();}
    change(axleTables,axleTables.indexOf(t),{...t},reject);
    change(t,"relation","variant",reject);change(t,"name","Other axle",reject);change(t,"near",[],reject);
    change(t,"shared",{[n]:[pos]},reject);change(t,"targets",{[pos]:{[n]:[]}},reject);
    change(t.positions,pos,t.positions[pos].filter(code=>code!==n),reject);
    change(t.positions,pos,[...t.positions[pos],"36013414"],reject);
    change(t.positions,"99",[n],reject);change(unrelated.positions,"99",[n],reject);
    change(unrelated.positions,"99",["VOLVO-"+n],reject);
    if(hubCodes.includes(n)||n==="32268170"){
      for(const anchor of t.near.filter(id=>id.includes(hubCodes.includes(n)?"upright":"lower-spring-arm"))){
        const missing=new Map(records);missing.delete(anchor);
        assert.equal(unitViews(missing).forReference(prior.refs[0]),undefined);
        assert.throws(()=>unitViews(missing,true),/Invalid related assembly/);
        change(t,"near",t.near.filter(id=>id!==anchor),reject);
      }
    }
    if(!hubCodes.includes(n))change(unrelated.positions,"99",[group.references[1].number],reject);
    if(hubCodes.includes(n)||n==="32268170"){
      change(rwd,"relation","assembly",reject);change(rwd,"name","AWD rear suspension",reject);
      change(rwd.positions,"99",[n],reject);
    }
    if(hubCodes.includes(n)){
      for(const [from,to] of [["AG02","AG01"],["XA0F","XA0E"],["413598","413599"],["413599","413600"],["19","20"]])
        change(group,"applicability",group.applicability.replace(from,to),reject);
    }
    assert.notEqual(unitViews(records,true).scopeFor(prior.scope.id),prior.scope);
  }
});
