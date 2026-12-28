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

test("charge port searches distinguish the indicator, DC cap, tether and painted door",()=>{
  const led="charging-status-window",cap="charging-lower-protective-cap",flap="panels-charge-flap-l";
  const parts=[[led,"Status window"],[cap,"Lower protective cap"],["charging-cap-tether","Cap tether"],
    ["charging-dc-recess","DC recess"],["charging-release-button","Release button"]].map(([component_id,component])=>{
    const r={component_id,component,class:"Charging",assembly:"Charge port L"};
    indexPart(r,component_id===led?"Daytime LED":"");
    return r;
  });
  parts.push(indexed(flap,"Charge flap L","Charge flap L"));
  // The LED material alone can match the words, but only the alias ranks as an exact title.
  assert.equal(stock.search("charge port LED").rank(parts[0]),0);
  for(const [query,id] of [["charge port LED",led],["charging indicator",led],[led,led],["DC cap",cap],
    [cap,cap],["32265998",cap],["DC cap 3226-5998",cap],[flap,flap],["31663691",flap],
    ["charging indicator 32265998"],["charge port LED 31663691"],["DC cap 31663691"],["cap tether 32265998"]]){
    const q=stock.search(query);
    assert.deepEqual(parts.filter(q.accepts).map(r=>r.component_id),id?[id]:[],query);
    assert.deepEqual([...q.kits,...q.standalone],[],query);
  }
  assert.equal(status(stock.byId.get(led)),"unknown");
  assert.equal(status(stock.byId.get("charging-cap-tether")),"unknown");
  assert.equal(status(stock.byId.get(cap)),"possible");
  assert.equal(status(stock.byId.get(flap)),"candidate");
});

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

test("the cushion pan title, plinth name and OE number identify the same two trays",()=>{
  const trays=["L","R"].map(hand=>indexed("front-seats-plinth-"+hand.toLowerCase(),"Plinth "+hand,"Front seat "+hand));
  const adjacent=[indexed("front-seats-extension-bed-l","Extension bed L","Front seat L"),
    indexed("front-seats-seat-adjustment-panel-r","Seat adjustment panel R","Front seat R"),
    indexed("door-trim-front-door-pocket-plinth-r","Front door pocket plinth R","Front door R")];
  const title="Front seat cushion pan";
  for(const query of [title,"FRONT-SEAT CUSHION PAN","cush pan","front seat cush pan","plinth 3226-0827","32260827 "+title]){
    const match=stock.search(query);
    assert.deepEqual([...trays,...adjacent].filter(match.accepts),trays,query);
    assert.deepEqual([...match.kits,...match.standalone],[],query);
  }
  for(const tray of trays){
    const side=tray.searchSide,hand=side[0].toUpperCase();
    for(const query of [tray.component,displayName(tray.component),title+" "+side,hand+" "+title,
      "front seat plinth "+hand,"32260827 "+hand,side+"-hand 3226 0827","cush pan "+side]){
      assert.deepEqual(trays.filter(stock.search(query).accepts),[tray],query);
    }
    assert(stock.search("seat cushion pa").accepts(tray));
    assert.equal(stock.search(title+" "+side).rank(tray),0);
  }
  for(const query of ["l","r","plinth"])assert.deepEqual(trays.filter(stock.search(query).accepts),trays);
  assert(stock.search("front door pocket plinth right").accepts(adjacent[2]));
  for(const query of ["seat pan clip","cushion panel","rear cushion pan","pan 32206587","32206519 cushion",
    "32260827 extension","32260827 wire mat","32260827 left right","plinth L R","32260827 NG04"]){
    assert.deepEqual(trays.filter(stock.search(query).accepts),[],query);
  }
});

test("door pocket lamp title and number keep the door and side filters",()=>{
  const items=[];
  for(const end of ["Front","Rear"])for(const side of ["L","R"]){
    const stem="door-trim-"+end.toLowerCase()+"-door-",hand="-"+side.toLowerCase();
    const door=end+" door";
    items.push(indexed(stem+"pocket-light"+hand,door+" pocket light "+side,door+" "+side));
    items.push(indexed(stem+"map-pocket"+hand,door+" map pocket "+side,door+" "+side));
    if(end==="Front")items.push(indexed(stem+"ground-light"+hand,door+" ground light "+side,door+" "+side));
  }
  const hits=q=>items.filter(stock.search(q).accepts).map(r=>r.component);
  const all=items.filter(r=>r.component.includes("pocket light")).map(r=>r.component);
  for(const q of ["Door pocket lamp body","3228 9274","door pocket light 32289274"])assert.deepEqual(hits(q),all);
  assert.deepEqual(hits("front right pocket lamp"),["Front door pocket light R"]);
  assert.deepEqual(hits("rear left 3228-9274"),["Rear door pocket light L"]);
  for(const q of ["ground 32289274","pocket 32289271","pocket lamp housing","door pocket lamp 9187023"])
    assert.deepEqual(hits(q),[],q);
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

test("rear opener lights keep the handed PD03 numbers and the release lamp title",()=>{
  for(const [side,hand,opposite,code] of [["l","left","right","32289275"],["r","right","left","32289276"]]){
    const id="door-trim-rear-door-release-light-"+side;
    const record=indexed(id,"Rear door release light "+side.toUpperCase(),"Rear door "+side.toUpperCase());
    const group=stock.byId.get(id);
    assert.deepEqual(group.ids,[id]);
    assert.equal(status(group),"possible");
    assert.match(group.applicability,/PD03.*front and rear.*ILLMID/);
    assert.deepEqual(rows.filter(stock.search(code).accepts).map(r=>r.component_id),[id]);
    for(const text of ["door release lamp","inner door opener light","interior handle light",code+" "+hand]){
      assert(stock.search(text).accepts(record));
    }
    for(const text of [opposite,"front","pocket","lock","connector"])assert(!stock.search(code+" "+text).accepts(record));
    assert.equal(stock.search(code).standalone.length,0);
  }
});

test("a local direction on a glide or mirror control is independent of its seat or door",()=>{
  const items=[];
  for(const hand of ["left","right"]){
    for(const seat of ["L","R"])for(const end of ["Inner","Outer"])
      items.push(indexed("front-seats-"+end.toLowerCase()+"-"+hand+"-glide-"+seat.toLowerCase(),
        end+" "+hand+" glide "+seat,"Front seat "+seat));
    for(const detail of [""," inlay"," foot"])
      items.push(indexed("door-trim-front-door-mirror-"+hand+"-key"+detail.replace(" ","-")+"-l",
        "Front door mirror "+hand+" key"+detail+" L","Front door L"));
  }
  const hits=text=>items.filter(stock.search(text).accepts);
  for(const r of items)for(const text of [r.component,displayName(r.component)]){
    assert.deepEqual(hits(text),[r],text);
    assert.equal(stock.search(text).rank(r),0,text);
  }
  assert.equal(hits("inner left glide").length,2);
  assert.equal(hits("left mirror right key").length,3);
  assert.deepEqual(hits("right mirror left key"),[]);
  assert.equal(hits("left mirror key").length,6);
  assert.deepEqual(hits("right glide"),items.filter(r=>r.assembly==="Front seat R"));
  assert.deepEqual(hits("mirror right key R"),[]);
});

function numbersFor(text){
  const q=stock.search(text);
  const groups=[...rows.filter(q.accepts).map(r=>stock.byId.get(r.component_id)),...q.kits,...q.standalone];
  return [...new Set(groups.map(g=>q.matchingReference(g).number))].sort();
}

test("a parking query must fit a single position, equipment option and chassis branch",()=>{
  for(const [text,numbers] of [
    ["VP07 parking sensors",["31680784","32271064","32271066","32327111"]],
    ["fb02+VP07",["32271066","32327111"]],
    ["rear side FB02 and VP07 through chassis 25261",["32327111"]],
    ["rear side FB02 + VP07 from 25262",["32271066"]],
    ["VP09 rear side 25262",["32327111"]],
    ["3232-7111 VP07",["32327111"]],
    ["31680784 center VP09",["31680784"]],
    ["Rear outer parking sensor · VP09",["31680782"]],
    ["VP0A or VP07",["32271064","32271066"]]
  ])assert.deepEqual(numbersFor(text),numbers,text);
  for(const text of ["VP07 VP09","VP0A VP07","VP09 FB02","VP07 25261 25262","32327111 VP07 front",
    "32327111 VP09 25261","32327111 VP07 25262","32327111 VP09 rear outer","32271066 VP07 25261",
    "32271066 front outer FB02","31680784 outer VP09","31680782 centre VP09","32271064 rear VP07",
    "32327111 VP07 plug","32327111 VP07 MY21","32327111 VP07 SG01","31682642 VP07"])
    assert.deepEqual(numbersFor(text),[],text);
});

test("option searches keep lamp identity, side and grade and reject adjacent uses",()=>{
  const expected=["32289274","32289275","32289276"];
  const lamps=rows.filter(r=>expected.includes(stock.byId.get(r.component_id).references[0].number))
    .map(({component_id:id})=>{
      const end=id.includes("-rear-")?"Rear":"Front",side=id.at(-1).toUpperCase();
      return indexed(id,end+" door "+(id.includes("pocket")?"pocket":"release")+" light "+side,end+" door "+side);
    });
  const matches=text=>lamps.filter(stock.search(text).accepts);
  assert.equal(matches("PD03").length,6);
  assert.equal(matches("rear left PD03").length,2);
  for(const code of expected){
    const q=stock.search("pd03 "+code),selected=lamps.filter(q.accepts);
    assert.equal(selected.length,code==="32289274"?4:1);
    assert.deepEqual(stock.partition(selected,q).possible,selected);
    assert.equal(q.kits.length+q.standalone.length,0);
  }
  for(const text of ["32289275 PD03 right","32289276 PD03 L","32289275 front PD03","32289274 PD03 opener",
    "32289274 PD01","32289274 connector PD03","32289276 PD03 V331"])assert.deepEqual(matches(text),[],text);
  for(const text of ["32289271 PD03 glovebox","32289271 PD03 courtesy","30622905 PD03 panel",
    "32389127 PD01 from 410000","32389129 PD03 410000","32389130 NN01 PD03","PD01 PD03"])
    assert.deepEqual(numbersFor(text),[],text);
  assert.deepEqual(numbersFor("K902 NN01 PD03 409999"),["32389129"]);
  assert.deepEqual(numbersFor("K902 NN01 from 410000"),["32389127"]);
});

test("a search boundary selects its own reference and never a sibling, donor or excluded kit",()=>{
  for(const [text,code] of [
    ["left liftback drive chassis 66480","31689669"],["right liftback drive through 66479","31690371"],
    ["exchange steering gear chassis 318855–419918","36011990"],["FC19 416944","32424276"],
    ["3074 6991 from chassis 410000","30746991"],["36011917 VP07 TV02","36011917"],
    ["from chassis 323491","32427254"],["chassis 322948","32407148"],["323491","32349194"],
    ["EP02 32373351 through 248443","32373351"],["rear frame from 410000","31109412"],
    ["JT02 VP07 TV01","36011910"],["rear anti roll bar RA0A","32346680"],["32294899 R15C","32294899"]
  ])assert.deepEqual(numbersFor(text),[code],text);
  for(const text of ["31690370 66480","31689669 66479","31689669 right 66480","36003597 318855",
    "36011990 419919","31362355 FC19 416944","32424276 416943","30741325 410000","30746991 409999",
    "31109412 front 410000","999231 drive 409999","32373351 EP03","32373351 EP02 248444",
    "36011917 VP07 FK6F","36011922 TV01","36011910 TV02","32346494 RA0A","32281624 RA03",
    "32395039 RA0A","32395040 RA0A","32134984 R15C","PO-028001 R15C"])
    assert.deepEqual(numbersFor(text),[],text);
});

test("switching wheels cannot reinterpret a rim prefix as a chassis condition",()=>{
  for(const wheel of ["factory20","square20","study19","study21"]){
    const ix=references(wheel),prefix=ix.search("322948"),boundary=ix.search("chassis 322948");
    assert.equal(rows.filter(prefix.accepts).length,wheel==="factory20"?8:0,wheel);
    assert.equal(prefix.kits.length+prefix.standalone.length,0);
    const [door]=rows.filter(boundary.accepts);
    assert.equal(door.component_id,"panels-rear-door-r");
    assert.equal(boundary.matchingReference(ix.byId.get(door.component_id)).number,"32407148");
  }
});
