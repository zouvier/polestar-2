import test from "node:test";
import assert from "node:assert/strict";
import catalogue from "../config/part-numbers.json" with {type:"json"};
import {displayName} from "./categories.js";
import {indexPart,normalize,references,referenceCSV,status} from "./part-numbers.js";

const stock=references("factory20");
const rows=[...stock.byId.keys()].map(component_id=>({component_id,index:""}));

test("each printed number resolves to its complete set of positions or its own reference",()=>{
  const members=new Map(),separate=new Map();
  for(const [id,g] of stock.byId)for(const r of g.references){
    for(const printed of [r.number,...r.aliases||[]]){
      const code=normalize(printed);
      if(!members.has(code))members.set(code,new Set());
      members.get(code).add(id);
    }
  }
  for(const kind of ["kits","standalone"])for(const g of catalogue[kind]){
    assert(!g.ids&&!g.wheel&&g.name);
    for(const r of g.references)for(const printed of [r.number,...r.aliases||[]]){
      const code=normalize(printed);
      assert(!members.has(code),code);
      assert(!separate.has(code)||separate.get(code)===g,code);
      separate.set(code,g);
    }
  }
  for(const code of [...members.keys(),...separate.keys()]){
    const q=stock.search(code.toLowerCase().replace(/(.{3})(?=.)/g,"$1– "));
    assert.deepEqual(new Set(rows.filter(q.accepts).map(r=>r.component_id)),members.get(code)||new Set(),code);
    assert.deepEqual([...q.kits,...q.standalone],separate.has(code)?[separate.get(code)]:[],code);
  }
});

test("wheel-specific references stay on the authored setup",()=>{
  for(const g of catalogue.components.filter(g=>g.wheel)){
    for(const wheel of ["factory20","square20","study19","study21"]){
      const refs=references(wheel);
      for(const id of g.ids)assert.equal(refs.byId.get(id)===g,wheel===g.wheel,id+" "+wheel);
    }
  }
});

test("kit and unit titles remain searchable when they contain an identifier",()=>{
  for(const scope of ["kits","standalone"])for(const item of catalogue[scope]){
    assert(stock.search(item.name)[scope].includes(item),item.name);
  }
  for(const [module,board] of [["32386674","32386672"],["32386675","32386673"],
    ["32369968","32369969"],["32369970","32369971"]]){
    for(const [q,expected] of [[module,module],["TRM "+module,module],[board,board],
      ["board for "+module,board],["board for "+module.slice(0,4)+" "+module.slice(4),board]]){
      const match=stock.search(q);
      assert.equal(match.standalone.length,1,q);
      assert.equal(match.matchingReference(match.standalone[0]).number,expected,q);
      assert(!rows.some(match.accepts));
    }
  }
});

test("module, circuit board and software codes have distinct meanings",()=>{
  for(const [code,type] of [["32324575","oe"],["32324662","hardware"],["32361035","oe"],["32361036","hardware"],
    ["32334072","hardware"],["32364072","hardware"]]){
    const match=stock.search(code);
    assert.equal(match.standalone.length,1);
    const ref=match.matchingReference(match.standalone[0]);
    assert.equal(ref.number,code);assert.equal(ref.type,type);
    assert(!rows.some(match.accepts));
  }
  for(const code of ["32398277","32398278","32296318","32477111"]){
    const q=stock.search(code);
    assert.deepEqual([...q.kits,...q.standalone,...rows.filter(q.accepts)],[],code);
  }
  const exported=referenceCSV([],stock,"factory20");
  assert.match(exported,/"reference only","","[^"]+","factory20","unknown","hardware","32324662"/);
  assert.match(exported,/"optional kit","","Front lowering kit","factory20","known","oe","32395039"/);
  assert(!exported.includes('"component"'));
});

test("the wheel bearing screw keeps its original ID, possible match warning and both search names",()=>{
  const id="suspension-front-upright-register-high-aft-l",component="Front Upright register high aft L";
  const r={component_id:id,component,assembly:"Front suspension L",class:"Suspension"};
  indexPart(r,"Chrome");
  for(const query of [id,"wheel bearing screw left","upright register","3074-6608"])assert(stock.search(query).accepts(r),query);
  assert.equal(displayName(component),"Front wheel bearing screw · high aft · Left");
  assert.equal(status(stock.byId.get(id)),"possible");
});

test("unresolved positions include a scope note and export the same warning",()=>{
  const possible=stock.partition(rows).possible;
  const csv=referenceCSV(possible,stock,"factory20");
  for(const {component_id:id} of possible){
    const group=stock.byId.get(id);
    assert(group.applicability&&group.references.every(ref=>ref.status==="possible"));
    assert(csv.includes('"component","'+id+'","","factory20","possible"'));
  }
  assert(csv.includes('"service kit","","Wheel bearing and hub repair kit"'));
  assert(csv.includes('"reference only","","Body control module (BCM)'));
});

test("retain leading zeroes and keep donor markings separate from order numbers",()=>{
  for(const code of ["32352953","32349194","32357501","32358766","32373205","32373710","32333823"]){
    const match=stock.search(code);
    assert.equal(match.standalone.length,1);
    assert.equal(match.matchingReference(match.standalone[0]).type,"hardware");
    assert(!rows.some(match.accepts));
  }
  assert(rows.some(stock.search("03137370000").accepts));
  assert(!rows.some(stock.search("3137370000").accepts));
});

function indexed(component_id,component,assembly){
  const r={component_id,component,assembly};
  indexPart(r,"");
  return r;
}

test("side words filter the part itself, not an upright or a reference title",()=>{
  for(const [letter,side,other] of [["L","left","right"],["R","right","left"]]){
    const hand=letter.toLowerCase(),assembly="Front suspension "+letter;
    const joint=indexed("suspension-front-upright-"+hand,"Front Upright "+letter,assembly);
    const screw=indexed("suspension-front-upright-register-high-aft-"+hand,"Front Upright register high aft "+letter,assembly);
    assert(stock.search("front knuckle "+side).accepts(joint));
    assert(!stock.search("front knuckle "+other).accepts(joint));
    assert(stock.search("3074 6608 "+side).accepts(screw));
    assert(!stock.search("30746608 "+other).accepts(screw));
    assert(!stock.search("31681837 right").accepts(joint));
  }
});

test("codes stay attached to their own result when words or separators are added",()=>{
  const arm=indexed("suspension-rear-lower-spring-arm-l","Rear Lower spring arm L","Rear suspension L");
  const glass=indexed("greenhouse-windscreen","Windscreen","Glazing");
  for(const q of ["32246372 left","left 3224 6372","spring 3224-6372 arm","left 3224637"]){
    const match=stock.search(q);
    assert(match.accepts(arm),q);
    assert.equal(match.matchingReference(stock.byId.get(arm.component_id)).number,"32246372");
  }
  assert(stock.search("windshield 3168 8222").accepts(glass));
  assert(!stock.search("windshield 3168 8223").accepts(glass));
  assert(!stock.search("arm 3168 8222").accepts(glass));
  const q=stock.search("TCAM 32364072");
  assert.equal(q.standalone.length,1);
  assert.equal(q.matchingReference(q.standalone[0]).number,"32364072");
  const disc=indexed("brakes-rear-replacement-disc-l","Rear replacement disc L","Rear brake L");
  for(const code of ["9C93921","rear 9.C939.21","3137370000"])assert(!stock.search(code).accepts(disc),code);
  const discMatch=stock.search("rear 09.C939.21 left");
  assert(discMatch.accepts(disc));
  assert.equal(discMatch.matchingReference(stock.byId.get(disc.component_id)).number,"09.C939.21");
});
