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

test("chassis and exchange numbers stay searchable without implying a fitted rack",()=>{
  for(const code of ["36003597","36011990","36012272"]){
    const q=stock.search(code);
    assert.equal(q.standalone.length,1);
    assert(!q.kits.length&&!rows.some(q.accepts));
    const gear=q.standalone[0];
    assert.equal(q.matchingReference(gear).number,code);
    assert.match(gear.applicability,/318854.*318855.*419918.*419919/);
  }
  const original=stock.search("32336798").standalone[0];
  assert.equal(status(original),"possible");
  assert.match(original.applicability,/exchange/);
});

test("damper and hub fasteners keep their different evidence and limitations",()=>{
  const rods=["suspension-front-strut-rod-nut-l","suspension-front-strut-rod-nut-r"];
  for(const code of ["30741325","30746991"])
    assert.deepEqual(rows.filter(stock.search(code).accepts).map(r=>r.component_id).sort(),rods);
  const bearing=stock.byId.get("suspension-front-upright-register-high-aft-l");
  assert.equal(status(bearing),"possible");
  assert.match(bearing.applicability,/16 positions.*41.*55/);
});

test("ABS title searches keep pickup sides, separate harnesses and both rear choices",()=>{
  const parts=[];
  for(const axle of ["Front","Rear"])for(const hand of ["L","R"]){
    const base="suspension-"+axle.toLowerCase()+"-wheel-speed-sensor",side="-"+hand.toLowerCase();
    const name=axle+" wheel speed sensor",assembly=axle+" suspension "+hand;
    parts.push(indexed(base+side,name+" "+hand,assembly),indexed(base+"-screw"+side,name+" screw "+hand,assembly));
  }
  parts.push(indexed("drivetrain-rear-cover-head-1","Rear Cover head 1","Rear drive"));
  const hits=q=>parts.filter(stock.search(q).accepts).map(r=>r.component);
  const [fl,fr,rl,rr]=parts.filter(r=>r.component.includes("speed sensor ")&&!r.component.includes("screw")).map(r=>r.component);
  assert.deepEqual(hits("ABS"),[fl,fr,rl,rr]);
  assert.deepEqual(hits("front abs"),[fl,fr]);
  assert.deepEqual(hits("rear ABS"),[rl,rr]);
  assert.equal(rows.filter(stock.search("ABS").accepts).length,4);
  assert.deepEqual(hits("Rear ABS wheel speed sensor"),[rl,rr]);
  assert.deepEqual(hits("ABS sensors right"),[fr,rr]);
  assert.deepEqual(hits("left-hand front ABS wheel speed sensor"),[fl]);
  assert.deepEqual(hits("Rear ABS R"),[rr]);
  assert.equal(stock.search("Front ABS wheel speed sensors L").rank(parts[0]),0);
  for(const code of ["31362355","32424276"]){
    const query="rear ABS left "+code;
    assert.deepEqual(hits(query),[rl]);
    assert.equal(stock.search(query).matchingReference(stock.byId.get("suspension-rear-wheel-speed-sensor-l")).number,code);
  }
  for(const q of ["abs screw","ABS 30640964","rear ABS 32279594","front ABS harness","ABS housing","ab","bs"])assert.deepEqual(hits(q),[],q);
  assert.deepEqual(stock.search("ABS").standalone.map(g=>g.name),[
    "Front ABS harness grommet","Left front ABS harness","Right front ABS harness"
  ]);
  assert(stock.search("absorber").standalone.some(g=>g.name==="Steering column absorber"));
});

test("ABS numbers filter modeled sides without choosing a rear chassis",()=>{
  const screw=stock.search("30640964"),matches=rows.filter(screw.accepts);
  assert.equal(matches.length,11);
  assert(!screw.standalone.length&&!screw.kits.length);
  assert(matches.every(r=>status(stock.byId.get(r.component_id))==="possible"));
  for(const [axle,codes] of [["Front",["32279594"]],["Rear",["31362355","32424276"]]]){
    for(const [letter,hand,other] of [["L","left","right"],["R","right","left"]]){
      const prefix="suspension-"+axle.toLowerCase()+"-wheel-speed-sensor";
      const side="-"+letter.toLowerCase(),assembly=axle+" suspension "+letter;
      const sensor=indexed(prefix+side,axle+" wheel speed sensor "+letter,assembly);
      const bolt=indexed(prefix+"-screw"+side,axle+" wheel speed sensor screw "+letter,assembly);
      const group=stock.byId.get(sensor.component_id);
      assert.match(group.applicability,/does not distinguish sides/);
      if(axle==="Rear")assert.match(group.applicability,/FC19 lists 31362355 through chassis 416943, 32424276 from 416944.*unconfirmed/);
      for(const code of codes){
        const match=stock.search(code+" "+hand);
        assert(match.accepts(sensor)&&!match.accepts(bolt));
        assert(!stock.search(code+" "+other).accepts(sensor));
        assert.equal(match.matchingReference(group).number,code);
        assert(!match.standalone.length&&!match.kits.length);
      }
      assert(stock.search("30640964 "+hand).accepts(bolt));
      assert(!stock.search("30640964 "+other).accepts(bolt));
      assert.match(stock.byId.get(bolt.component_id).applicability,/smooth shank.*thread and fit are unverified/);
    }
  }
});

test("rear strap screws keep four stud IDs and a possible match",()=>{
  const ids=["lower","upper"].flatMap(end=>["l","r"].map(side=>"suspension-rear-stabilizer-strap-"+end+"-stud-"+side));
  assert.deepEqual(rows.filter(stock.search("987 515").accepts).map(r=>r.component_id).sort(),ids);
  const group=stock.byId.get(ids[0]);
  assert(ids.every(id=>stock.byId.get(id)===group));
  assert.equal(status(group),"possible");
  assert.doesNotMatch(group.applicability,/short studs/i);
  assert.match(group.applicability,/M10 × 30.*nominal.*without threads/);
});

test("roof antenna tape stays a possible match for the gasket label",()=>{
  const id="body-roof-antenna-gasket";
  assert.deepEqual(rows.filter(stock.search("31383678").accepts).map(r=>r.component_id),[id]);
  const group=stock.byId.get(id);
  assert.equal(status(group),"possible");
  assert.doesNotMatch(group.applicability,/model represents a gasket/i);
  assert.match(group.applicability,/estimated perimeter tape.*fit unverified/i);
});

test("a shared glass drawing does not turn its title into part names",()=>{
  const rear=indexed("greenhouse-heated-rear-glass","Heated rear glass","Liftback");
  const pane=indexed("greenhouse-windscreen","Windscreen","Windscreen");
  const windscreen=stock.search("windshield");
  assert(windscreen.accepts(pane));
  assert(!windscreen.accepts(rear));
  assert(stock.search("31688224").accepts(rear));
  assert(!stock.search("31688224").accepts(pane));
});

test("a number cited across assemblies keeps a single description per target",()=>{
  const result=stock.search("999404");
  const screws=rows.filter(result.accepts);
  assert.equal(screws.length,12);
  assert(screws.every(r=>r.component_id.startsWith("window-lifts-")));
  assert.equal(result.standalone.length,0);
  const group=stock.byId.get(screws[0].component_id);
  assert.equal(status(group),"possible");
  assert.match(group.applicability,/rear door speaker/);
  assert.equal(group.references[0].sources.length,2);
  const camera=stock.search("32340119").standalone;
  assert.equal(camera.length,1);
  assert.match(camera[0].applicability,/143368/);
  assert.equal(camera[0].references[0].sources.length,5);
});

test("the selected number controls both the badge and its filter",()=>{
  const rear=rows.filter(r=>r.component_id.startsWith("cargo-sill-catch-screw-"));
  for(const [query,number,level] of [["","31308581","candidate"],["31308581","31308581","candidate"],["30622925","30622925","possible"]]){
    const match=stock.search(query);
    assert.equal(stock.partition(rear,match)[level].length,2);
    for(const r of rear)assert.equal(match.matchingReference(stock.byId.get(r.component_id)).number,number);
  }
});
