// Start with fresh JSON objects. The viewer builds its search indexes on first use.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import tables from "../config/assemblies.json" with {type:"json"};

const records=new Map(JSON.parse(readFileSync(0,"utf8")));
const switches=tables.find(t=>t.name==="Door and liftback switches");
const left=catalogue.standalone.find(g=>g.references.some(r=>r.number==="31688645"));
const changes={
  source(){catalogue.sources.unit_vent_l_al=catalogue.sources.unit_vent_r_al;},
  steering(){left.applicability+=" Right-hand drive only.";},
  pages(){switches.wiring=[67];},
  alias(){switches.positions["99"]=["VOLVO-32334084"];}
};
const [scenario,...blocked]=process.argv.slice(2);
if(scenario==="combined")for(const change of Object.values(changes))change();
else if(scenario!=="original")changes[scenario]();

const {unitViews}=await import("./unit-views.js");
const {references}=await import("./part-numbers.js");
const {findAssemblies}=await import("./assembly-index.js");
const index=references("factory20"),views=unitViews(records);
for(const [number,positions] of [["31688645",["16"]],["31688646",["17"]],["32451697",["11"]],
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
if(blocked.length)assert.throws(()=>unitViews(records,true),new RegExp("Invalid related assembly .* "+blocked[0]+"$"));
else unitViews(records,true);
