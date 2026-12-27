// Start with fresh JSON objects. The viewer builds its search indexes on first use.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import tables from "../config/assemblies.json" with {type:"json"};

const records=new Map(JSON.parse(readFileSync(0,"utf8")));
const switches=tables.find(t=>t.name==="Door and liftback switches");
const left=catalogue.standalone.find(g=>g.references.some(r=>r.number==="31688645"));
const sheet=name=>tables.find(t=>t.name===name);
const audio=sheet("Steering wheel switches"),shafts=sheet("AWD halfshafts"),rwd=sheet("RWD rear suspension");
const bearings=catalogue.standalone.find(g=>g.references.some(r=>r.number==="32451846"));
const cabinGroup=n=>catalogue.standalone.find(g=>g.references.some(r=>r.number===n));
const changes={
  beltHand(){catalogue.sources.unit_belt_fl_al=catalogue.sources.unit_belt_fr_al;},
  selectorSplit(){
    const g=cabinGroup("32324874");
    g.applicability=g.applicability.replace("241238","241239");
  },
  wrongDriver(){switches.positions["1"]=["32319766","32319768"];},
  displayReuse(){sheet("Driver display and glass").positions["99"]=["VOLVO-36012873"];},
  rearTrim(){sheet("Tunnel console").near=["centre-console-selector-surround"];},
  source(){catalogue.sources.unit_vent_l_al=catalogue.sources.unit_vent_r_al;},
  steering(){left.applicability+=" Right-hand drive only.";},
  pages(){switches.wiring=[67];},
  alias(){switches.positions["99"]=["VOLVO-32334084"];},
  audioPage(){audio.wiring=[67];},
  audioModel(){
    const group=catalogue.standalone.find(g=>g.references.some(r=>r.number==="32266081"));
    group.applicability=group.applicability.replace("MY24 E400V36","MY25 E400V37");
  },
  audioAlias(){audio.positions["99"]=["VOLVO-32266081"];},
  shaftPage(){shafts.wiring=[67];},
  shaftSource(){catalogue.sources.unit_axle_rl_no[1]=catalogue.sources.unit_axle_rr_no[1];},
  supplier(){catalogue.sources.mechanical_sidem[1]=catalogue.sources.hubSk[1];},
  bearingSource(){catalogue.sources.hubSk[1]=catalogue.sources.unit_axle_fr_sk[1];},
  option(){bearings.applicability=bearings.applicability.replace("AG02","AG01");},
  variant(){rwd.sheet=shafts.sheet+"-other";},
  mark(){shafts.positions["99"]=["VOLVO-32324586"];}
};
const [scenario,...blocked]=process.argv.slice(2);
if(scenario==="combined")for(const key of ["source","steering","pages","alias"])changes[key]();
else if(scenario!=="original")changes[scenario]();

const {unitViews}=await import("./unit-views.js");
const {references}=await import("./part-numbers.js");
const {findAssemblies}=await import("./assembly-index.js");
const index=references("factory20"),views=unitViews(records);
for(const [number,positions] of [["32266081",["1"]],["31688645",["16"]],["31688646",["17"]],["32451697",["11"]],
  ["31688415",["5"]],["32350222",["1"]],["32334084",["2","4"]]]){
  const [{table,hit}]=findAssemblies(number),[group]=index.search(number).standalone;
  const [ref]=group.references,expected=!blocked.includes(number);
  if(number==="32334084"&&["alias","combined"].includes(scenario))assert(hit.has("VOLVO-"+number));
  assert.equal(ref.status,"candidate");
  assert.equal(!!views.forReference(ref),expected,scenario+" "+number);
  for(const pos of positions){
    assert.equal(!!views.at(table,pos,number),expected);
    assert.equal(!!views.scopeFor([table.sheet,pos,number].join("/")),expected);
  }
  assert.equal(!!views.scopeFor([table.sheet,positions.join("+"),number].join("/")),expected);
}
assert.equal(views.at(switches,"99","VOLVO-32334084"),undefined);
for(const [number,name,pos] of [
  ["36003706","AWD halfshafts","10"],["36003707","AWD halfshafts","7"],
  ["36003828","AWD halfshafts","4"],["36003829","AWD halfshafts","1"],
  ["32333546","Front wheel suspension","1"],["32333547","Front wheel suspension","1"],
  ["32283990","Front wheel suspension","2"],["32268170","AWD rear suspension","8"],
  ...["32451846","32370046"].flatMap(n=>[[n,"Front wheel suspension","5"],[n,"AWD rear suspension","3"]])
]){
  const match=index.search(number),[group]=match.standalone,ref=match.matchingReference(group);
  const expected=!blocked.includes(number);
  assert.equal(ref.number,number);assert.equal(ref.status,"candidate");
  assert.equal(!!views.forReference(ref),expected,scenario+" "+number);
  assert.equal(!!views.at(sheet(name),pos,number),expected);
  assert.equal(views.at(rwd,pos,number),undefined);
  for(const other of group.references)if(other.type==="manufacturer")assert.equal(views.forReference(other),undefined);
}
for(const [n,pos] of [["31456674","1"],["31469033","22"],["32335832","1"],["32324874","1"],
  ["36012873","1"],["32266082","2"],["32325176","1"],["32264200","1"],["32319766","1"],
  ["32256749","3"],["32131225","1"],["32131226","1"]]){
  const g=cabinGroup(n),ref=g.references.find(r=>r.number===n),expected=!blocked.includes(n);
  const {table}=findAssemblies(n).find(({table:t})=>t.positions[pos]?.includes(n));
  assert.equal(!!views.forReference(ref),expected,scenario+" "+n);
  assert.equal(!!views.at(table,pos,n),expected);
}
if(blocked.length)assert.throws(()=>unitViews(records,true),new RegExp("Invalid related assembly .* "+blocked[0]+"$"));
else unitViews(records,true);
