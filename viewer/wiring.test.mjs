import {test} from "node:test";
import assert from "node:assert/strict";
import drawings from "../config/wiring.json" with {type:"json"};
import links from "../config/fuse-links.json" with {type:"json"};
import catalogue from "../config/part-numbers.json" with {type:"json"};
import {fuseKey,fuses,unassigned} from "./fuses.js";
import {drawingReferences,findAssemblies,sourceLink} from "./assembly-index.js";
import {references} from "./part-numbers.js";
import {drawingCount,fuseLink,pdfPage,relatedDrawings,subsystems,wiringIndex} from "./wiring.js";

const bar="tail-lamps-liftback-light-bar",camera="smartzone-front-camera-case";
const find=wiringIndex(new Map([[bar,{component:"Liftback light bar"}],["headlights-headlamp-cover-l",{component:"Headlamp cover L"}]]));
const numbers=(q,system)=>find(q,system).map(r=>r.page);

test("physical PDF pages, printed sheet labels and journal IDs remain distinct",()=>{
  const all=find();
  assert.equal(all.length,drawingCount);
  assert.equal(new Set(all.map(s=>s.page)).size,drawingCount);
  assert.deepEqual(new Set(subsystems.flatMap(system=>numbers("",system))),new Set(numbers("")));
  for(const {page,printed} of all){
    assert(Number.isInteger(page)&&page>=1&&page<=147);
    assert.match(printed,/^\d+\/146$/);
    assert.deepEqual(numbers("PDF p. "+page),[page]);
    assert.deepEqual(numbers("sheet "+printed),[page]);
    assert.equal(pdfPage(page),"https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page="+page);
  }
  assert.deepEqual(numbers("sheet 63"),[67]);
  assert.deepEqual(numbers("6/146"),[67]); // A brake device, not the printed fuse sheet.
  assert.deepEqual(numbers("sheet 6/146"),[7]);
  for(const q of ["0","page 147","16","4/999","???","1/4","4/277","EF99","CF55_2","hood 37","31689535"])assert.deepEqual(numbers(q),[],q);
});

test("only the exact reference owns its 3D links, including shared group keys",()=>{
  const keys=new Set();
  for(const sheet of drawings){
    assert(sheet.note.trim()&&sheet.title.trim());
    assert.deepEqual(sheet.devices.flatMap(d=>d.parts).sort(),[...sheet.parts].sort());
    assert.equal(new Set(sheet.devices.map(d=>d.id)).size,sheet.devices.length);
    for(const d of sheet.devices){
      assert(["component","group","context"].includes(d.relationship));
      assert.equal(d.relationship==="context",d.parts.length===0);
      const hits=find(d.id);
      assert(hits.every(s=>s.devices.length===1&&s.devices[0].id===d.id),d.id);
      assert.deepEqual(hits.find(s=>s.page===sheet.page).devices[0].parts,d.parts);
      assert(find(d.label).some(s=>s.page===sheet.page&&s.devices.some(x=>x.id===d.id)),d.label);
      for(const key of d.parts){
        keys.add(key);
        assert(relatedDrawings(key).includes(sheet));
        const hit=find(key).find(s=>s.page===sheet.page);
        assert.deepEqual(hit.devices.map(x=>x.id),[d.id]);
      }
    }
  }
  assert.equal(keys.size,286);
  assert.deepEqual(relatedDrawings("panels-front-door-r"),[]);
  assert.deepEqual(relatedDrawings(bar).map(d=>d.page),[38,129]);
  assert.deepEqual(numbers("4 / 17"),[17,36,67]);
  assert.deepEqual(numbers("4/277.1"),[40,104,144]);
  assert.deepEqual(numbers("bcM2"),numbers("4/17"));
  assert.deepEqual(numbers("CEM"),numbers("4/56"));
  assert.deepEqual(numbers("Headlamp cover · Left"),[18,127]);
  assert.deepEqual(numbers("Centre display"),[5,120]);
  assert.deepEqual(numbers("4/378","Networks"),[17,24]);
  assert.deepEqual(numbers("4/378","Lighting"),[]);
  assert.deepEqual(find("10/1").flatMap(d=>d.devices.map(r=>r.id)),["10/1","10/1"]);
});

const chargerPages=[30,48,54],chargerCodes=["32324575","32324662"];
test("only the three drawing-only OBC rows cite the standalone module and board",()=>{
  assert.deepEqual(catalogue.sources.obc24,["Polestar · US/CA TJ 36664.1.0",
    "https://static.nhtsa.gov/odi/tsbs/2023/MC-10239100-0001.pdf"]);
  const hits=find("4 / 238"),rows=hits.flatMap(s=>s.devices);
  assert.deepEqual(hits.map(s=>s.page),chargerPages);
  assert.deepEqual(find().flatMap(s=>s.devices.filter(d=>d.obc)),rows);
  for(const d of rows){
    assert.deepEqual([d.id,d.relationship,d.parts],["4/238","context",[]]);
    assert.equal(d.obc.source,catalogue.sources.obc24);
    assert.equal(d.obc.scope,"US and Canada MY24 type 534, structure weeks 202317–202417.");
    assert.deepEqual(d.obc.refs.map(r=>[r.number,r.type,r.status,r.sources]),
      [["32324575","oe","known",["obc24"]],["32324662","hardware","known",["obc24"]]]);
    assert(!d.words.some(w=>chargerCodes.includes(w)));
  }
  for(const wheel of ["factory20","square20","study19","study21"]){
    const index=references(wheel);
    for(const ref of rows[0].obc.refs){
      const match=index.search(ref.number);
      assert.equal(match.standalone.length,1);
      assert.equal(match.standalone[0].references[0],ref);
      assert.deepEqual(match.kits,[]);
      assert(![...index.byId.keys()].some(component_id=>match.accepts({component_id,index:""})));
      assert.deepEqual(relatedDrawings(ref.number),[]);
    }
  }
});

test("Wiring and Parts agree on every single safe split of both charger numbers",()=>{
  const parts=references("factory20"),target=find("4/238");
  for(const code of chargerCodes){
    const [entry]=parts.search(code).standalone;
    for(const sep of " \u00a0.-\u2010\u2011\u2012\u2013\u2014\u2015"){
      for(let i=1;i<code.length;i++){
        const q=code.slice(0,i)+sep+code.slice(i);
        assert.deepEqual(parts.search(q).standalone,[entry],q);
        assert.deepEqual(find(q),target,q);
      }
    }
  }
});

test("whole charger codes bypass page parsing and never match a fuse or a neighbouring device",()=>{
  for(const code of chargerCodes){
    const a=code.slice(0,4),b=code.slice(4);
    for(const q of [code,"  "+a+" - "+b+"  ","32 32-"+b,"3.23\u00a02 – "+b,code.split("").join(" ")]){
      assert.deepEqual(find(q),find("4/238"),q);
      assert.deepEqual(numbers(q,"Drive & charging"),chargerPages,q);
      assert.deepEqual(numbers(q,"Networks"),[30],q);
      assert.deepEqual(numbers(q,"12 V fuses"),[],q);
      assert.deepEqual(numbers(q,"Lighting"),[],q);
    }
    for(const sep of ["--","–-","‑ –","..",".-","- .","/","_",",","+","\t","\n","\r","\u2007","\u200b","\u202e","−"])
      assert.deepEqual(numbers(a+sep+b),[],JSON.stringify(sep));
    for(const q of [a,code.slice(0,-1),code.slice(1),"0"+code,code+"0","-"+code,code+"-","#"+code,"."+code,code+".",
      "PDF "+code,"sheet "+code,"OBC "+code,code+"!",code+"A",code+"\n","\t"+code,code+"\u00a0","\ufeff"+code,"３"+code.slice(1)])
      assert.deepEqual(numbers(q),[],q);
  }
  for(const q of ["32361035","32361036","32406169","32383807","36003738","36003802","32426251","32265998",
    "32362923","32376031","32395039","00000030","4/238.1","4/238.１","4/238.","4/2380","4/0238","04/238"])
    assert.deepEqual(numbers(q),[],q);
});

test("charger name searches also find the separate manual entry for hood 27",()=>{
  for(const q of ["OBC","oBc","on-board charger","on board charger","Onboard charger (OBC)"]){
    assert.deepEqual(find(q),[...find("hood 27"),...find("4/238")],q);
    assert.deepEqual(numbers(q,"Drive & charging"),chargerPages,q);
    assert.deepEqual(numbers(q,"Networks"),[30],q);
    assert.deepEqual(numbers(q,"12 V fuses"),[7],q);
  }
  const [slot]=find("OBC","12 V fuses")[0].devices;
  assert.equal(fuseKey(slot.fuse),"hood:27");
  assert.equal(slot.obc,undefined);
  assert.deepEqual(slot.fuse.examples,[]);
  assert.deepEqual(numbers("charger"),[7,30,38,48,54,117]);
});

test("editing the charger notes or citation label leaves the scoped identifiers intact",()=>{
  const {standalone,sources}=catalogue,source=sources.obc24;
  try{
    catalogue.standalone=standalone.map(g=>chargerCodes.includes(g.references[0].number)?{
      ...g,applicability:g.applicability.split(". ")[0]+". Revised description.",note:"Additional context",
      references:g.references.map(r=>({...r,note:"Reworded"}))
    }:g);
    sources.obc24=["Polestar TJ 36664.1.0",source[1]];
    const search=wiringIndex(new Map());
    for(const code of chargerCodes){
      const results=search(code);
      assert.deepEqual(results.map(s=>s.page),chargerPages);
      assert.equal(results[0].devices[0].obc.source,sources.obc24);
    }
  }finally{catalogue.standalone=standalone;sources.obc24=source;}
});

test("missing, competing or variant charger evidence suppresses both numbers, preserving the drawings",()=>{
  const {standalone,kits,sources}=catalogue;
  const [unit,board]=chargerCodes.map(code=>standalone.find(g=>g.references[0].number===code));
  function reject(obj,key,value){
    const old=obj[key];
    try{
      obj[key]=value;
      const search=wiringIndex(new Map());
      for(const code of chargerCodes)assert.deepEqual(search(code),[]);
      assert.deepEqual(search("OBC").map(s=>s.page),[7,...chargerPages]);
      assert(search().every(s=>s.devices.every(d=>!d.obc)));
    }finally{obj[key]=old;}
  }
  for(const group of [unit,board]){
    const [ref]=group.references;
    reject(catalogue,"standalone",standalone.filter(g=>g!==group));
    reject(catalogue,"standalone",[...standalone,structuredClone(group)]);
    reject(group,"references",[]);
    reject(group,"references",[ref,ref]);
    reject(group,"references",[{...ref,aliases:["32406169"]}]);
    reject(group,"applicability",group.applicability.replace("202417","202418"));
    reject(group,"applicability",group.applicability.replace("type 534","type 534 FC19"));
    for(const extra of [{variant:"FC19"},{wheel:"study19"},{ids:["charging-inlet-base"]}])
      reject(catalogue,"standalone",standalone.map(g=>g===group?{...g,...extra}:g));
    reject(ref,"type",ref.type==="oe"?"hardware":"oe");
    reject(ref,"status","possible");
    reject(ref,"sources",["wiring13_e19"]);
    reject(ref,"number","32361035");
    reject(ref,"number","0"+ref.number);
  }
  reject(board.references[0],"number",unit.references[0].number);
  reject(sources,"obc24",undefined);
  reject(sources,"obc24",[sources.obc24[0],""]);
  reject(catalogue,"kits",[...kits,{...unit,name:"Unrelated kit"}]);
  reject(catalogue,"standalone",[...standalone,{name:"Other",references:[{number:"12345678",aliases:["3232-4662"]}]}]);
});

test("a changed or ambiguous drawing row cannot inherit the charger numbers",()=>{
  const sheet=drawings.find(s=>s.page===48),original=sheet.devices;
  const charger=original.find(d=>d.id==="4/238"),others=original.filter(d=>d!==charger);
  try{
    for(const rows of [[],[charger,charger],[{...charger,id:"4/238.1"}],[{...charger,label:"Other charger"}],
      [{...charger,relationship:"group",parts:["charging-inlet-base"]}]]){
      sheet.devices=[...others,...rows];
      const search=wiringIndex(new Map());
      for(const code of chargerCodes)assert.deepEqual(search(code).map(s=>s.page),[30,54]);
    }
  }finally{sheet.devices=original;}
});

test("parking harnesses, estimated junctions and sensor faces keep distinct links",()=>{
  const parking=find("95")[0];
  assert.equal(parking.printed,"94/146");
  assert.equal(parking.page,95);
  assert.deepEqual(numbers("sheet 94/146"),[95]);
  assert.deepEqual(numbers("PAS_3_G3","Safety & parking"),[95]);
  for(const q of ["PDF 96","PDF 97","PAS_G3","PAS_2_G3","94/512.1","94/541.1"])
    assert(!find(q).some(s=>s.parts?.some(id=>parking.parts.includes(id))),q);
  assert.match(parking.note,/Optional PAS_3_G3.*six sensors per bumper/);
  assert.match(parking.note,/Body.*floor side only.*tail cap in Rear_Bumper/);
  assert.match(parking.note,/left-side placements.*estimates.*pinouts are unverified/);
  assert.doesNotMatch(parking.note,/connections are open|cap is a placeholder/i);
  assert.equal(parking.parts.length,80);
  assert.deepEqual(parking.devices.filter(d=>d.relationship==="context").map(d=>d.id),["4/184"]);
  const transfer=["takeoff","lead","shell"].map(p=>"front-bumper-parking-transfer-"+p);
  const body=["socket","holder","guide","lead"].map(p=>"end-supports-front-extension-parking-"+p+"-l");
  const floor=["socket","grommet","branch","edge-clip"].map(p=>"cargo-rear-floor-loom-"+p);
  const sensors=parking.devices.filter(d=>d.id.startsWith("7/"));
  const pair=stem=>["-l","-r"].map(side=>stem+side);
  for(const [end,ids,faces,inline,size] of [
    ["Front",["7/349","7/351","7/348","7/350","7/352","7/353"],
     ["inner-parking-sensor","corner-sensor","front-flank-sensor-face"],"94/512",36],
    ["Rear",["7/345","7/347","7/344","7/346","7/354","7/355"],
     ["rear-inboard-sensor-face","rear-outboard-sensor-face","rear-flank-sensor-face"],"94/541",23]
  ]){
    const prefix=end.toLowerCase()+"-bumper-";
    const rows=sensors.filter(d=>d.label.startsWith(end+" "));
    assert.deepEqual(rows.map(d=>d.id),ids);
    assert.deepEqual(rows.map(d=>d.label),["inner","outer","side"].flatMap(place=>
      ["left","right"].map(hand=>[end,hand,place,"sensor"].join(" "))));
    assert.deepEqual(rows.map(d=>d.parts),faces.flatMap(pair).map(face=>[prefix+face]));
    assert.deepEqual(rows.map(d=>d.relationship),ids.map((_,i)=>end==="Front"&&i<4?"component":"group"));
    const group=end+"_Bumper";
    for(const query of [group,end+" bumper harness",end+" bumper wiring"]){
      const results=find(query,"Safety & parking");
      assert.deepEqual(results.map(s=>s.page),[95]);
      assert.deepEqual(results[0].devices.map(d=>d.id),[group]);
    }
    const loom=parking.devices.find(d=>d.id===group);
    assert.equal(loom.relationship,"group");
    assert.equal(loom.parts.length,size);
    assert(loom.parts.every(id=>id.startsWith(prefix)));
    assert.equal(loom.parts.filter(id=>id.includes("-plug-")).length,6);
    const front=end==="Front",junction=front?[transfer[2],...body]:floor;
    const label=front?"Front bumper to body connector":"Rear bumper to floor connector";
    assert.deepEqual(numbers(inline+(front?" rear":" front")),[]);
    assert.deepEqual(numbers(inline+" right"),[]);
    if(front)assert.deepEqual(loom.parts.slice(-2),transfer.slice(0,2));
    else assert(loom.parts.includes("rear-bumper-rear-parking-harness-tail-cap"));
    for(const q of [inline,inline.replace("/"," / "),label]){
      assert.deepEqual(find(q).flatMap(s=>s.devices.map(d=>[s.page,d.id,d.label,d.relationship,d.parts])),
        [[95,inline,label,"group",junction]]);
    }
    for(const id of junction){
      assert.deepEqual(relatedDrawings(id).map(s=>s.page),[95],id);
      assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>d.id)),[inline],id);
    }
  }
  for(const id of body)assert.deepEqual(numbers(id.slice(0,-1)+"r"),[]);
  assert.equal(new Set(parking.parts).size,parking.parts.length);
});

test("AWD and LHD examples keep alternative equipment and absent sensors separate",()=>{
  assert.deepEqual(numbers("sheet 14/146"),[15]);
  assert.deepEqual(numbers("4/378"),[15,17,24,48,51]);
  assert.deepEqual(find("15")[0].devices.filter(d=>!d.parts.length).map(d=>d.id),["1/1","4/221","4/56","15/42"]);
  assert.deepEqual(numbers("4/563"),[]); // RWD converter
  assert.deepEqual(numbers("sheet 79/146"),[80]);
  for(const [id,page,part,fuse] of [["7/51",80,"accelerator","hood:15"],["7/124",129,"brake","hood:22"]]){
    const [hit]=find(id);
    assert.deepEqual(numbers(id),[page]);
    assert.equal(hit.devices[0].relationship,"group");
    assert.deepEqual(hit.devices[0].parts,["cockpit-"+part,"cockpit-"+part+"-arm"]);
    assert(fuseLink(fuse).note.includes("p. "+page+")"));
  }
  for(const [id,side] of [["9/43","l"],["9/44","r"]]){
    assert.deepEqual(numbers(id,"Glass & wipers"),[131]);
    const [jet]=find(id)[0].devices;
    assert.equal(jet.relationship,"component");
    assert.deepEqual(jet.parts,["cowl-hardware-wiper-washer-jet-"+side]);
  }
  assert.deepEqual(numbers("6/32"),[]); // V316 rear wiper
});

test("fan, lamp and wiper sockets identify their equipment groups only",()=>{
  for(const [part,page,id] of [
    ["cooling-fan-connector-l",87,"4/71"],["cooling-fan-connector-r",87,"4/71"],
    ["headlights-lamp-harness-socket-l",127,"10/1"],["headlights-lamp-harness-socket-r",127,"10/2"],
    ["cowl-hardware-wiper-motor-receptacle",131,"4/250"]
  ]){
    assert.deepEqual(find(part).flatMap(s=>s.devices.map(d=>[s.page,d.id,d.relationship])),[[page,id,"group"]]);
  }
});

test("wheel speed sensors use the four unsuffixed brake references, one per corner",()=>{
  assert.deepEqual(numbers("ABS wheel speed sensors","Brakes & steering"),[67]);
  const {note}=find("sheet 63")[0];
  assert.match(note,/four estimated pickups/i);
  assert.match(note,/separate estimated plug and short lead section\. Twin bands mark the cut/);
  assert.match(note,/No encoder or onward harness is modeled/);
  assert.match(note,/V331.*FC19.*termination.*pinout.*fit.*unverified/);
  assert.doesNotMatch(note,/no sensor wiring/i);
  for(const [id,axle,side] of [
    ["7/31","front","Left"],["7/32","front","Right"],["7/56","rear","Left"],["7/57","rear","Right"]
  ]){
    const prefix="suspension-"+axle+"-",suffix="-"+side[0].toLowerCase();
    const key=prefix+"wheel-speed-sensor"+suffix;
    assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>[s.page,s.printed,d.label,d.relationship,d.parts])),
      [[67,"63/146",side+" "+axle+" wheel speed sensor (ABS)","component",[key]]]);
    assert.deepEqual(relatedDrawings(key).map(s=>s.page),[67]);
    for(const name of ["wheel-speed-plug-and-lead-section","wheel-speed-sensor-screw","upright","bearing-envelope"])
      assert.deepEqual(relatedDrawings(prefix+name+suffix),[]);
    for(const variant of [".1",".2"])assert.deepEqual(numbers(id+variant),[]);
  }
});

test("each lock motor has only its own latch case, socket and loom plug",()=>{
  for(const [id,page,printed,end,side,module] of [
    ["6/36",110,"107/146","front","Left","4/213"],["6/55",108,"108/146","front","Right","4/214"],
    ["6/57",110,"107/146","rear","Left","4/215"],["6/56",109,"109/146","rear","Right","4/216"]
  ]){
    const part=name=>"door-hardware-"+end+"-door-"+name+"-"+side[0].toLowerCase();
    const parts=["latch-case","latch-socket","lock-loom-plug"].map(part);
    assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>[s.page,s.printed,d.label,d.relationship,d.parts])),
      [[page,printed,side+" "+end+" lock motor","group",parts]]);
    for(const key of parts)assert.deepEqual(relatedDrawings(key).map(s=>s.page),[page],key);
    for(const name of ["lock-loom-keeper","lock-loom-lead","lock-loom-feed-clip","latch-guide",
                       "carrier-jacket","carrier-saddle-1","carrier-saddle-2","carrier-saddle-3"])
      assert.deepEqual(relatedDrawings(part(name)),[]);
    const context=find(module).find(s=>s.page===page);
    assert.deepEqual(context.devices.map(d=>[d.relationship,d.parts]),[["context",[]]]);
  }
});

test("LHD passenger lock illumination follows the switch, separate from passive entry",()=>{
  const keys=side=>["lock","unlock"].map(name=>"door-trim-front-door-"+name+"-key-"+side);
  assert.deepEqual(find("3/82").flatMap(s=>s.devices.map(d=>[s.page,s.printed,d.relationship,d.parts])),
    [[108,"108/146","group",keys("r")],[136,"135/146","group",keys("r")]]);
  for(const key of keys("r"))assert.deepEqual(relatedDrawings(key).map(s=>s.page),[108,136]);
  assert.deepEqual(numbers("3/80"),[]); // Left passenger switch on RHD cars
  assert.deepEqual(numbers("4/195","Doors, locks & mirrors"),[110,113]);
  for(const key of keys("l"))assert.deepEqual(relatedDrawings(key).map(s=>s.page),[110]);
  for(const [id,end,side] of [["3/273","front","l"],["3/274","front","r"],
    ["3/275","rear","l"],["3/276","rear","r"]]){
    const pad="handles-"+end+"-door-keyless-pad-"+side;
    assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>[s.page,d.parts])),[[111,[pad]]]);
  }
});

test("rear switch illumination keeps the same side and keys as locking and window control",()=>{
  for(const [id,side,part,pages] of [
    ["3/315","l","lock-key",[110,135]],["3/316","r","lock-key",[109,136]],
    ["3/85","l","window-switch-1",[113,135]],["3/86","r","window-switch-1",[114,136]]
  ]){
    const key="door-trim-rear-door-"+part+"-"+side;
    assert.deepEqual(find(id).map(s=>[s.page,s.devices[0].parts]),pages.map(page=>[page,[key]]));
  }
  assert.deepEqual(numbers("3/20","Lighting"),[136]); // LHD passenger side
});

test("console interfaces belong to device groups and tunnel junctions stay unlocated",()=>{
  for(const [name,id,page] of [["selector-socket","4/197",90],["audio-switch-socket","4/222",101],
    ["seat-heater-surround","4/170",105],["charging-module-header","4/312",117],["rear-port-module","17/60.2",117]]){
    const hits=find("centre-console-"+name);
    assert.deepEqual(hits.map(s=>s.page),[page]);
    assert.deepEqual(hits[0].devices.map(d=>[d.id,d.relationship]),[[id,"group"]]);
  }
  assert.deepEqual(numbers("center tunnel harness"),[90,101,105,117]);
  for(const [id,pages] of [["94/411",[90,101,117]],["94/406",[101,105,117]]]){
    assert.deepEqual(numbers(id),pages);
    for(const sheet of find(id))assert.deepEqual(sheet.devices.map(d=>[d.relationship,d.parts]),[["context",[]]]);
  }
  for(const id of ["94/433","94/434","4/222.1"])assert.deepEqual(numbers(id),[]);
});

const loom=name=>"centre-console-loom-"+name;
const supports=["sleeve","pocket-clip","side-clip","storage-clip"].map(loom);
const branches=[
  ["4/312",[38,117],["charger-plug","charger-lead"]],
  ["4/222",[94,101,137],["switch-plug","switch-lead"]],
  ["4/197",[39,90],["selector-plug","selector-lead"]],
  ["17/60.2",[117],["rear-usb-tail"]],
  ["4/170",[38,105],["rear-switch-tail"]]
];

test("center tunnel shortcuts show the assembly without assigning any whole harness number",()=>{
  const [entry]=findAssemblies("center tunnel harness");
  const {table}=entry,stock=references("factory20").byId,ref=drawingReferences(stock);
  assert.equal(sourceLink(table.sheet),"https://sweden-parts.pl/schemat/wiazka-przewodow-tunel-p-033103705300-20900c8af8a3ec271");
  assert.equal(table.relation,"assembly");
  assert.deepEqual(table.positions,{"1":["32389127","32389128","32389129","32389130"]});
  for(const code of entry.numbers){
    assert(findAssemblies(code).some(e=>e.table===table&&e.hit.has(code)));
    assert.equal(ref.links(table,code),undefined);
  }
  const parts=[...supports,...branches.flatMap(([,,names])=>names.map(loom))];
  const landmarks=["charging-module-header","audio-switch-socket","selector-socket","seat-heater-surround","rear-port-module"];
  assert.equal(table.near[0],loom("sleeve"));
  assert.deepEqual([...table.near].sort(),[...parts,...landmarks.map(name=>"centre-console-"+name)].sort());
  for(const id of parts){
    assert(!stock.has(id),id);
    assert.deepEqual(ref.related(id).map(e=>[e.table.name,e.hit]),[["Center tunnel harness",undefined]]);
  }
  assert.deepEqual(table.wiring,[38,39,90,94,101,105,117,137]);
  assert.deepEqual(numbers("center console loom"),table.wiring);
});

test("fixed lamp stubs stay with their own body lamp on both sheets",()=>{
  for(const [side,device] of [["l","10/314"],["r","10/315"]]){
    const id="tail-lamps-lamp-stay-lead-jacket-"+side;
    const group=["tail-lamps-outer-tail-lamp-cover-"+side,"tail-lamps-outer-light-guide-"+side,id];
    assert.deepEqual(relatedDrawings(id).map(s=>[s.page,s.printed]),[[38,"38/146"],[129,"128/146"]]);
    assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>[s.page,d.id,d.relationship,d.parts])),
      [38,129].map(page=>[page,device,"group",group]));
    for(const cut of ["factory20","square20","study19","study21"])assert(!references(cut).byId.has(id));
    assert.equal(fuseLink(id),undefined);
    for(const page of relatedDrawings(id))assert.match(page.note,/Both ends of each stub are unassigned/);
    for(const other of ["10/314.1","10/415","10/416","10/417"])
      assert(!find(other).some(s=>s.devices.some(d=>d.parts.includes(id))));
  }
});

test("upper liftgate leads belong only to their own lamp on the rear lighting sheet",()=>{
  for(const [side,device] of [["l","10/415"],["r","10/417"]]){
    const id="tail-lamps-liftback-upper-lamp-lead-"+side;
    const group=["tail-lamps-liftback-upper-light-"+side,"tail-lamps-liftback-upper-light-guide-"+side,id];
    assert.deepEqual(relatedDrawings(id).map(s=>[s.page,s.printed]),[[129,"128/146"]]);
    assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>[s.page,d.id,d.relationship,d.parts])),
      [[129,device,"group",group]]);
    for(const cut of ["factory20","square20","study19","study21"])assert(!references(cut).byId.has(id));
    assert.equal(fuseLink(id),undefined);
    assert.match(relatedDrawings(id)[0].note,/Neither reaches the lower bar in the model/);
  }
  assert.deepEqual(numbers("10/416"),[38,129]);
  assert.deepEqual(numbers("10/19"),[129]);
});

test("console leads follow only their device groups, never a shared circuit or a connector ID",()=>{
  for(const id of supports){
    assert.deepEqual(relatedDrawings(id),[]);
    assert.deepEqual(find(id),[]);
  }
  for(const [device,pages,names] of branches){
    for(const key of names.map(loom)){
      assert.deepEqual(relatedDrawings(key).map(s=>s.page),pages,key);
      assert.deepEqual(find(key).flatMap(s=>s.devices.map(d=>[s.page,d.id,d.relationship])),
        pages.map(p=>[p,device,"group"]),key);
    }
  }
  // The selector also appears on other networks. Page 38 shows a different powertrain.
  assert.deepEqual(numbers("4/197"),[26,39,67,90]);
  assert.deepEqual(numbers("4/222"),[38,94,101,137]);
  assert.deepEqual(numbers("17/60"),[]);
  assert.deepEqual(numbers("17/42"),[120]);
  assert.deepEqual(find("17/42")[0].devices[0].parts,["centre-console-front-socket-housing"]);
  for(const id of ["4/281","9/8","9/10"]){
    assert.deepEqual(find(id).flatMap(s=>s.devices.map(d=>[s.page,d.relationship,d.parts])),[[105,"context",[]]]);
  }
  const links=drawings.flatMap(s=>s.devices.flatMap(d=>d.parts.filter(id=>id.startsWith(loom("")))));
  assert.equal(links.length,17);
  assert.equal(new Set(links).size,8);
});

test("fuse drawings augment assigned US slots only and preserve the remaining visual examples",()=>{
  assert.deepEqual(links.map(link=>link.part).sort(),fuses.map(fuseKey).sort());
  for(const r of fuses){
    const link=fuseLink(fuseKey(r));
    assert(link.note.trim());
    assert.equal(link.page,r.box==="hood"?7:5);
    assert.deepEqual(find(link.id).flatMap(d=>d.devices.map(x=>x.fuse)),[r]);
    assert.deepEqual(find(fuseKey(r)).flatMap(d=>d.devices.map(x=>x.fuse)),[r]);
  }
  for(const r of unassigned)assert.equal(fuseLink(fuseKey(r)),undefined);
  const examples=key=>fuses.find(r=>fuseKey(r)===key).examples;
  assert.deepEqual(examples("hood:19"),[]);
  assert.deepEqual(examples("glove:12"),[bar]);
  assert.deepEqual(examples("glove:56"),[]);
  assert.deepEqual(examples("glove:85"),[]);
  assert.deepEqual(relatedDrawings(camera).map(s=>s.page),[99]);
  assert.equal(fuses.flatMap(r=>r.examples).length,44);
  assert.deepEqual(numbers("rear lighting"),[5,7]);
  assert.deepEqual(numbers("glove box slot 12"),[5]);
  assert.equal(find("12 V fuses").flatMap(s=>s.devices).length,fuses.length);
  assert.deepEqual(numbers("ef01"),[7]);
  assert.deepEqual(numbers("TCAM"),[5,121]);
});

test("rear opener lighting has its own device on each courtesy drawing",()=>{
  for(const [id,side,page,printed] of [["10/243","l",135,"134/146"],["10/244","r",136,"135/146"]]){
    const key="door-trim-rear-door-release-light-"+side;
    const hits=find(id,"Lighting");
    assert.deepEqual(hits.map(s=>[s.page,s.printed,s.devices.map(d=>[d.id,d.relationship,d.parts])]),
      [[page,printed,[[id,"component",[key]]]]]);
    assert.deepEqual(relatedDrawings(key).map(s=>s.page),[page]);
    assert.deepEqual(find(key).flatMap(s=>s.devices.map(d=>d.id)),[id]);
  }
  for(const front of ["10/241","10/242"])assert.deepEqual(numbers(front),[]);
});
