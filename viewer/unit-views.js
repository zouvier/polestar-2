import axleTables from "../config/assemblies.json" with {type:"json"};
import catalogue from "../config/part-numbers.json" with {type:"json"};
import {findAssemblies,sourceLink} from "./assembly-index.js";
import {normalize} from "./part-numbers.js";

// Each view illustrates a complete reference with a limited set of model
// pieces. Never infer membership from the drawing's nearby parts, a shared
// assembly_id or the results of a number search.
const pair=stem=>[stem+"-l",stem+"-r"];
function liftback(side,early,late){
  const hand=side[0].toLowerCase(),assembly="hatch-drive-"+hand;
  const bodies={};
  for(const [body,pieces] of [["barrel",["barrel","guide","base-eye"]],["plunger",["plunger","top-eye"]]]){
    for(const piece of pieces)bodies["hatch-linkage-gate-drive-"+piece+"-"+hand]="liftback/"+body+"-"+hand;
  }
  return {source:"sp24body062",position:"1",number:early,late,title:side+" power liftback drive unit",
    camera:side.toLowerCase(),assembly,members:Object.keys(bodies),bodies:Object.freeze(bodies),
    conditions:[early+" through chassis 66479 with a paired replacement note.",late+" from chassis 66480."],
    note:"Estimated barrel, guide, plunger and two eyes. Mounting pins, wiring and internal screw drive excluded. US fit unverified."};
}
const drives=[liftback("Left","31690370","31689669"),liftback("Right","31690371","31689670")];
const drivePosition=drives.flatMap(d=>[d.number,d.late]);

// A site is a physical allowlist, independent of the drawing's area shortcuts.
// Check the motion body even on fixed trim. An empty track means stationary.
function site(assembly,kind,role,track,members){
  return Object.freeze({assembly,kind,role,track,members:Object.freeze(members)});
}
function outlet(side,position,number,sources){
  const hand=side.toLowerCase(),prefix="cockpit-"+hand+"-";
  return {source:"hardware_dashEPC",drawing:"Cabin air ducts and vents",wiring:[118],position,number,sources,
    title:side+" dashboard air outlet assembly",requires:"Gloss black "+hand+" outlet.",camera:"rear",
    anchors:["cockpit-climate-face-branch-"+hand[0]],
    sites:[site("cockpit","Cockpit","interior","",["air-outlet","outlet-vanes","vent-blade-1",
      "vent-blade-2","vent-blade-3","vent-slider","vent-dial"].map(p=>prefix+p))],
    note:"Estimated outlet, vanes and dial. Duct and mounting screw excluded. Check US finish, duct connection and supplied controls."};
}
function stay(hand){
  const pieces=(body,names)=>site("hood-linkage-"+hand,"Bonnet hardware","hardware","hood/"+body+"-"+hand,
    names.map(p=>"bonnet-hardware-hood-strut-"+p+"-"+hand));
  return [pieces("case",["case","guide","upper-eye"]),pieces("rod",["rod","lower-eye"])];
}
function rocker(axle,hand){
  const door=axle+"-door-"+hand;
  return site(door,"Door trim","cabinside",door,
    ["","-inlay","-foot"].map(p=>"door-trim-"+axle+"-door-window-switch-1"+p+"-"+hand));
}
const switches={source:"wiring13_e31",drawing:"Door and liftback switches",wiring:[113,114,116]};
const windows=[
  {position:"2",title:"Front right window switch · LHD passenger",sites:[rocker("front","r")],
    anchors:["door-trim-front-door-window-switch-1-r"]},
  {position:"4",title:"Rear window switches · left and right",sites:[rocker("rear","l"),rocker("rear","r")],
    anchors:pair("door-trim-rear-door-window-switch-1")}
];
const views=[
  {source:"mech13_2601040",position:"1",number:"31686548",title:"Radiator",camera:"front",
    note:"Estimated core and shared frame only. The core uses a different reference. The drain and hoses are missing.",
    assembly:"cooling-module",members:["cooling-front-heat-exchanger-core","cooling-front-heat-exchanger-frame"]},
  {source:"mech13_2102000",position:"9",number:"31686296",title:"Upper motor mounts",camera:"high",
    note:"Two estimated mount stacks. The drawing lists the screws separately. Supplied pieces are unconfirmed.",
    assembly:"front-subframe",members:["cushion","ring","collar","bridge"].flatMap(name=>pair("subframes-front-drive-shelf-"+name))},
  {source:"mech13_2701000",position:"1",number:"32264188",title:"Accelerator pedal",camera:"back",
    note:"Estimated pedal face, tread and arm only. The sensor housing and separate mounting screw are missing.",
    assembly:"cockpit",members:["cockpit-accelerator","cockpit-accelerator-ribs","cockpit-accelerator-arm"]},
  {source:"mech13_260101050",position:"1",number:"31686169",title:"Twin cooling fans",camera:"rear",
    note:"Estimated shroud, both rotors, motors and controller covers. The listing covers the pair.",
    assembly:"cooling-module",members:["cooling-twin-fan-shroud",...pair("cooling-cooling-fan"),
      ...pair("cooling-fan-drive"),...pair("cooling-fan-controller")]},
  ...drives,
  {source:"wiring13_e34",drawing:"Steering wheel switches",wiring:[69],position:"1",number:"32266081",
    title:"Steering wheel audio switch assembly",requires:"MY24 E400V36. Audio controls at 1.",camera:"rear",
    anchors:["cockpit-steering-right-switch-base"],
    sites:[site("steering-wheel","Cockpit","interior","",["switch-base","switch-bed",
      ...["voice","display-mode","next","previous","volume-up","volume-down","confirm"].flatMap(k=>[k,k+"-legend"])]
      .map(p=>"cockpit-steering-right-"+p))],
    note:"Right spoke only. Estimated base, bed and seven keys with legends. Bezel, left controls and electronics excluded. Check US layout and supplied trim."},
  outlet("Left","16","31688645",["unit_vent_l_al"]),
  outlet("Right","17","31688646",["unit_vent_r_al","unit_vent_r_no"]),
  {...switches,position:"11",number:"32451697",title:"Liftback paired close and lock button unit",
    requires:"Position 11.",camera:"front",anchors:["closure-trim-liftback-switch-bezel"],
    sites:[site("liftback","Closure trim","trim","liftback",
      ["switch-bezel","close-switch","lock-switch"].map(p=>"closure-trim-liftback-"+p))],
    note:"Estimated two-key face and bezel only. Switch body and connector missing. Check the paired option and bezel contents."},
  {source:"sp24body025",drawing:"Hood, hinges and latches",wiring:[],position:"5",number:"31688415",
    title:"Hood gas spring · both sides",requires:"Two listed. Complete stay only.",camera:"high",
    anchors:["panels-hood"],sites:[...stay("l"),...stay("r")],
    note:"Two stays share one reference. Pack quantity and end fittings unconfirmed. Estimated eyes, case, guide and rod. Piston and mounting hardware excluded."},
  {source:"sp24body028",drawing:"Center console switch module",wiring:[94,101,137],position:"1",number:"32350222",lhd:true,
    title:"Centre console multimedia switch assembly · LHD",requires:"Listed under C101.",camera:"switchgear",
    sources:["unit_media_ctrl_no","unit_media_ctrl_al"],otherNumber:"32350223",
    anchors:["centre-console-audio-switch-housing","centre-console-hazard-key"],
    sites:[site("centre-console","Centre console","interior","",["audio-switch-housing","audio-switch-socket",
      "audio-switch-rim","hazard-key","windscreen-demister-key","rear-demister-key","windscreen-demister-legend",
      "rear-demister-legend","hazard-triangle","knob-skirt","knob","knob-mark","knob-pause-inner","knob-pause-outer"]
      .map(p=>"centre-console-"+p))],
    note:"32350222 · C101 only. Estimated controls, housing and socket shell. Electronics, loom plug, socket key and fixings excluded. Verify US layout and supplied trim."},
  {...switches,number:"32334084",title:"Passenger front and rear door window switch",
    requires:"Passenger front for either steering hand. Both rear doors.",camera:"switchgear",rows:windows,
    note:"LHD model. Estimated rocker cap, inlay and foot only. Switch body and connector missing. Check supply quantity."}
];

function member(scope,r){
  if(scope.sites)return scope.sites.some(s=>s.members.includes(r.component_id)&&r.assembly_id===s.assembly&&
    r.class===s.kind&&r.role===s.role&&r.motion_track===s.track);
  return scope.assembly===r.assembly_id&&scope.members.includes(r.component_id)&&
    (!scope.bodies||r.class==="Hatch linkage"&&r.motion_track===scope.bodies[r.component_id]);
}
export function availableUnit(scope,records){
  return scope.members.every(id=>{
    const r=records.get(id);
    return r?.component_id===id&&member(scope,r);
  });
}

export function inIsolation(scope,r){
  return scope.field==="unit"?member(scope,r):r[scope.field]===scope.id;
}

// A donor key can be repointed without changing the reference. Check the
// listing identity and printed number, leaving descriptive text editable.
const listings={
  unit_axle_fl_la:"https://www.laga.se/visa-produkt?part=A-89291592",
  unit_axle_fr_sk:"https://www.skandix.de/a/1103587/",
  unit_axle_rl_no:"https://finndel.no/delinfo.aspx?f=159&dnr=623607",
  unit_axle_rr_no:"https://finndel.no/delinfo.aspx?f=159&dnr=623605",
  unit_vent_l_al:"https://aletoparts.com/detail/front-panel-air-duct-deflector-left-polestar-2-21-/",
  unit_vent_r_al:"https://aletoparts.com/detail/front-panel-air-duct-deflector-right-polestar-2-21-/",
  unit_vent_r_no:"https://finndel.no/delinfo.aspx?dnr=65926&f=351",
  unit_media_ctrl_al:"https://aletoparts.com/detail/joystick-washer-multimedia-control-polestar-2-21-lhd/",
  unit_media_ctrl_no:"https://finndel.no/delinfo.aspx?f=159&dnr=623595"
};
function listingMatches(key,number){
  const source=catalogue.sources[key],title=source?.[0];
  const codes=typeof title==="string"&&title.match(/\b\d{8}\b/g);
  return codes?.length===1&&codes[0]===number&&source[1]===listings[key];
}
function applicable(view,text){
  if(typeof text!=="string"||!text.includes(view.requires))return false;
  const words=text.replace(/[.\u2010-\u2015-]/gu," ");
  if(/chassis|replac|supersed|\b(?:C102|r\s*h\s*d|right\s*hand\s*drive|\d{6,})\b/i.test(words))return false;
  return !view.lhd||/\b(?:l\s*h\s*d|left\s*hand\s*drive)\b/i.test(words);
}

// Resolve the original reference object and its own drawing position.
// Of these views only the two liftback drives admit alternatives. Both rows for one side must
// still belong to that same standalone group and cite that same drawing.
function standalone(view,codes){
  const matchesCode=n=>typeof n==="string"&&codes.includes(normalize(n));
  const matches=g=>g.references.some(r=>matchesCode(r.number)||r.aliases?.some(matchesCode));
  const groups=catalogue.standalone.filter(matches);
  if(groups.length!==1||catalogue.kits.some(matches)||catalogue.components.some(matches))return;
  const [group]=groups,refs=group.references;
  if(!group.name||"ids" in group||"wheel" in group||refs.length!==codes.length)return;
  if(view.late&&(group.name!==view.title||!group.applicability?.endsWith(view.conditions.join(" "))))return;
  if(view.drawing){
    // These are single candidates. A new source, option, chassis split
    // or replacement needs its own review before reusing this illustration.
    const sources=[...(view.sources||[]),view.source],ref=refs[0];
    if(group.name!==view.title||!applicable(view,group.applicability)||
       Object.keys(group).some(k=>!["name","applicability","references"].includes(k))||
       Object.keys(ref).some(k=>!["type","status","number","sources"].includes(k))||
       !Array.isArray(ref.sources)||ref.sources.length!==sources.length||
       !sources.every(k=>ref.sources.includes(k)&&catalogue.sources[k]?.[1])||
       view.sources?.some(key=>!listingMatches(key,view.number)))return;
  }
  if(codes.every((n,i)=>refs[i]?.number===n&&refs[i].type===(i?"manufacturer":"oe")&&
    !refs[i].aliases?.length&&refs[i].status==="candidate"&&refs[i].sources?.includes(view.source)))return refs;
}

const printedCode=value=>normalize(value).replace(/^VOLVO/,"");
const sameValues=(values,expected)=>Array.isArray(values)&&values.length===expected.length&&expected.every(n=>values.includes(n));
function drawingMatches(view,table,rows){
  // These are sheet-level journal links, not device or fit claims. The
  // reverse index also finds a printed VOLVO- prefix at other positions.
  const matches=value=>typeof value==="string"&&printedCode(value)===view.number;
  return table.name===view.drawing&&sameValues(table.wiring,view.wiring)&&
    Object.values(table.positions).filter(values=>Array.isArray(values)&&values.some(matches)).length===rows.length;
}

function makeScope(view,table,position,sites){
  const {bodies,number,late}=view;
  const assembly=sites?.length===1?sites[0].assembly:view.assembly;
  const members=sites?sites.flatMap(s=>s.members):view.members;
  return Object.freeze({field:"unit",id:[table?.sheet,position,late?assembly:number].join("/"),
    assembly,bodies,members:Object.freeze(members),sites:sites&&Object.freeze(sites)});
}

// These drawings use OE exchange or assembly numbers. A production marking,
// a supplier cross-reference and a separate service bulletin stay in Parts.
// The two hub revisions share a view on each axle, never across drawings.
const frontWheel={source:"mech13_6101100",drawing:"Front wheel suspension"};
const rearWheel={source:"mech13_6501100",drawing:"AWD rear suspension"};
function corner(axle,hand,names,role="link"){
  const drive=role==="shaft",kind=drive?"Drivetrain":"Suspension";
  const prefix=kind.toLowerCase()+"-"+axle+"-";
  const assembly=axle+(drive?"-drive":"-suspension-"+hand);
  return site(assembly,kind,role,"",names.map(n=>prefix+n+"-"+hand));
}
function shaft(axle,side,position,number,source,marks){
  const hand=side[0].toLowerCase(),sources=["mechanical_polsk",source];
  return {title:side+" "+axle+" drive shaft assembly",camera:"front",
    codes:[[number,...sources],...marks.map(n=>[n,...(n==="32339100"?["mechanical_polsk"]:sources)])],
    requires:side.toLowerCase()+" "+axle+" item "+position+". Exchange "+number+" for "+marks.join(" or ")+".",
    rows:[{source:"mechanical_polsk",drawing:"AWD halfshafts",position,values:[number],
      anchors:["drivetrain-"+axle+"-halfshaft-"+hand],
      sites:[corner(axle,hand,["halfshaft","inboard-boot","outboard-boot","joint-shank"],"shaft")]}],
    note:"Estimated shaft, two boots and outer joint shank. Lengths are mirrored. Rings, spacer and fasteners excluded. "+
      (axle==="rear"?"Check the US service bulletin by build. No separate rear boot service shown.":
        "The front shaft stops short of the drive. Check US build and drive option.")};
}
function arm(hand,number,mark){
  const side=hand==="l"?"left":"right";
  return {title:"Front control arm and ball joint · "+side,camera:"high",
    codes:[[number,"mechanical_sidem",frontWheel.source],[mark,"mechanical_sidem"]],
    requires:"front item 1 shows the "+side+" control arm assembly.",
    rows:[{...frontWheel,position:"1",values:["32333546","32333547"],anchors:["suspension-front-wishbone-arm-"+hand],
      sites:[corner("front",hand,["wishbone-arm","ball-joint-carrier","ball-joint-gaiter","ball-joint-stem"])]}],
    note:"Estimated arm, joint carrier, gaiter and stem. Bushings, washer, upright and fasteners excluded. Check US Performance revision and contents."};
}
const bothHands=fn=>["l","r"].flatMap(fn);
function wheelEnd(axle,position,values){
  const front=axle==="front";
  return {...(front?frontWheel:rearWheel),position,values,anchors:pair("suspension-"+axle+"-upright"),
    title:(front?"Front · AG02 + XA0F":"Rear AWD · XA0F")+" · hub and bearing",
    sites:bothHands(h=>[corner(axle,h,["bearing-envelope"]),corner(axle,h,["wheel-hub-proxy"],"hub")])};
}
const axleViews=[
  shaft("front","Left","10","36003706","unit_axle_fl_la",["32324586"]),
  shaft("front","Right","7","36003707","unit_axle_fr_sk",["32324587","32324588"]),
  shaft("rear","Left","4","36003828","unit_axle_rl_no",["32339098"]),
  shaft("rear","Right","1","36003829","unit_axle_rr_no",["32339099","32339100"]),
  arm("l","32333546","67870"),arm("r","32333547","67871"),
  {title:"Front control arm bushing · 45.1 mm",camera:"angle",
    codes:[["32283990","mechanical_sidem",frontWheel.source],["867602","mechanical_sidem"]],
    requires:"front item 2 shows the front horizontal pivot bushing.",
    rows:[{...frontWheel,position:"2",values:["32283990"],anchors:pair("suspension-front-wishbone-arm"),
      sites:bothHands(h=>corner("front",h,["wishbone-leading-liner","wishbone-leading-bush","wishbone-leading-sleeve"]))}],
    note:"Both leading pivots. Estimated liners, bushes and sleeves. The vertical rear pivots and hardware are separate. Verify revision and quantity."},
  {title:"Rear lower control arm bushing · 36.3 mm",camera:"angle",
    codes:[["32268170","mechanical_sidem",rearWheel.source],["867725","mechanical_sidem"]],
    requires:"AWD item 8 shows the inner spring arm pivot.",
    rows:[{...rearWheel,position:"8",values:["32268170"],anchors:pair("suspension-rear-lower-spring-arm"),
      sites:bothHands(h=>corner("rear",h,["lower-pivot-bush","lower-pivot-sleeve"]))}],
    note:"AWD inner pivots only. Estimated bushes and sleeves on both sides. The model uses 36.2 mm. Check size and quantity. Outer pivots and hardware excluded."},
  {title:"Wheel bearing assembly",camera:"angle",
    codes:[["32451846","hubSk",frontWheel.source,rearWheel.source],["32370046",frontWheel.source,rearWheel.source]],
    requires:"XA0F hub kit. Front item 5 requires AG02. Rear AWD item 3.",
    conditions:["32451846 replaces the earlier kit and is listed from chassis 413599.",
      "32370046 through chassis 413598. Replaced by 32451846."],
    rows:[wheelEnd("front","5",["32331434","32370046","32451810","32451845","32451846"]),
      wheelEnd("rear","3",["32370046","32451810","32451846"])],
    note:"Factory 19 · XA0F only. Front requires AG02. Rear AWD only. Estimated hubs and bearing housings. Seals and fasteners excluded. Check kit contents and chassis."}
];

// Check all the references in a unit, including the unprinted ones. Route
// only the original OE objects. Never borrow the grade of the first result.
const hubSource="https://www.skandix.de/en/spare-parts/suspension-steering/wheel-bearing/wheel-hub-mounting/wheel-bearing-front-axle-rear-axle-fits-left-and-right/1084821/";
const armSource="https://www.sidem.be/content/uploads/2025/09/EN-Catalog-2025-Sidem-BEV-catalog-Sep25-LR.pdf#page=140";
function axleReferences(view){
  const {codes,conditions}=view,numbers=codes.map(([n])=>n);
  const match=n=>typeof n==="string"&&numbers.includes(printedCode(n));
  const uses=g=>g.references.some(r=>match(r.number)||r.aliases?.some(match));
  const groups=catalogue.standalone.filter(uses);
  if(groups.length!==1||catalogue.components.some(uses)||catalogue.kits.some(uses))return;
  const [{name,applicability:text,references:refs}]=groups;
  if(name!==view.title||Object.keys(groups[0]).length!==3||refs.length!==codes.length)return;
  // Preserve both halves of the evidence. A side, build, donor or service
  // revision change in the approved reference needs review before reuse.
  const core="MY24 E400V36 "+view.requires;
  if(conditions){
    if(catalogue.sources.hubSk?.[1]!==hubSource||!catalogue.sources.hubSk[0]?.startsWith("SKANDIX ")||
       text!==core+" Factory 19 through chassis 413598 lists 32370046 replaced by 32451846, also listed from 413599. Confirm equipment. Assembly only.")return;
  }else if(view.rows[0].source==="mechanical_polsk"){
    const end=name.includes("rear")?"No separate rear boot service shown. Check the US and Canadian service bulletin by build range.":
      "Check US build and drive variant.";
    const key=codes[0][2];
    if(text!==core+" "+end||!listingMatches(key,numbers[0])||!catalogue.sources[key][0].endsWith(" · "+numbers[0]))return;
  }else{
    const page=view.rows[0].source===rearWheel.source?"141":"140";
    const contents=view.rows[0].position==="1"?"Complete arm with joint. Individual model pieces remain separate.":
      "Complete bushing by nominal outside diameter. No separate rubber or sleeve number.";
    if(catalogue.sources.mechanical_sidem?.[1]!==armSource||!catalogue.sources.mechanical_sidem[0]?.startsWith("SIDEM ")||
       text!=="SIDEM p. "+page+" for Polestar 2 type 534 from April 2019. "+contents+" Check US MY24 Performance revisions. "+core)return;
  }
  for(const [i,[number,...sources]] of codes.entries()){
    const r=refs[i];
    if(r.number!==number||r.status!=="candidate"||r.type!==(i&&!conditions?"manufacturer":"oe")||
       Object.keys(r).length!==4||!Array.isArray(r.sources)||r.sources.length!==sources.length||
       !sources.every((k,j)=>r.sources[j]===k&&catalogue.sources[k]?.[1]))return;
  }
  return refs.filter(r=>r.type==="oe");
}

function addAxleViews(records,strict,units,scopes,routes){
  // Re-read positions. A later reuse on a different sheet must not inherit a
  // cached match. The RWD comparison is allowed to exist but never to route.
  const uses=new Map(axleViews.flatMap(v=>v.codes.map(([n])=>[n,[]])));
  const indexed=new Set(findAssemblies().map(e=>e.table));
  for(const table of axleTables){
    for(const [pos,values] of Object.entries(table.positions)){
      if(Array.isArray(values))for(const n of values)if(typeof n==="string")uses.get(printedCode(n))?.push({table,pos,n});
    }
  }
  function anchor(k){
    const r=records.get(k),[family,axle]=k.split("-"),hand=k.at(-1);
    if(r?.component_id!==k||r.motion_track!=="")return false;
    if(family==="drivetrain")return r.assembly_id===axle+"-drive"&&r.class==="Drivetrain"&&r.role==="shaft";
    return r.assembly_id===axle+"-suspension-"+hand&&r.class==="Suspension"&&r.role==="link";
  }
  for(const view of axleViews){
    const refs=axleReferences(view),{title,conditions,camera,note,rows}=view;
    const number=view.codes[0][0],id={number:conditions?number+"+"+view.codes[1][0]:number};
    const local=[];
    function valid(){
      if(!refs||refs.some(ref=>units.has(ref))||view.codes.slice(refs.length).some(([n])=>uses.get(n).length))return false;
      for(const row of rows){
        const {source,drawing,position,anchors,sites,values}=row;
        const matches=uses.get(number).filter(u=>sourceLink(u.table.sheet)===catalogue.sources[source][1]);
        if(matches.length!==1)return false;
        const [{table}]=matches;
        if(table.relation!=="assembly"||table.name!==drawing||!sameValues(table.wiring,[])||!Array.isArray(table.near)||
           !anchors.every(k=>table.near.includes(k)&&anchor(k))||
           !sameValues(table.positions[position],values))return false;
        const scope=makeScope(id,table,position,sites);
        if(!availableUnit(scope,records)||scope.members.length<2||scopes.has(scope.id))return false;
        local.push({table,position,scope,title:row.title||title,camera,note,conditions,refs,
          ref:conditions?undefined:refs[0],number:conditions?undefined:number});
      }
      for(const ref of refs){
        const slots=uses.get(ref.number),rear=rows.find(r=>r.source===rearWheel.source);
        if(slots.length!==rows.length+(rear?1:0))return false;
        for(const {table,pos,n} of slots){
          if(!indexed.has(table)||n!==ref.number||table.targets?.[pos]?.[n]!==undefined||table.shared?.[n]!==undefined)return false;
          if(local.some(r=>r.table===table&&r.position===pos))continue;
          if(!rear||table.relation!=="variant"||table.name!=="RWD rear suspension"||
             table.sheet!=="zawieszenie-tylne-rwd-p-033106501205-10900c8af8a4bacd2"||pos!==rear.position||
             !sameValues(table.wiring,[])||!sameValues(table.positions[pos],rear.values))return false;
        }
      }
      const members=local.flatMap(r=>r.scope.members);
      return new Set(members).size===members.length&&!catalogue.components.some(g=>g.ids?.some(k=>members.includes(k)));
    }
    if(!valid()){
      if(strict)throw Error("Invalid related assembly "+rows[0].source+" "+rows[0].position+" "+number);
      continue;
    }
    // The Parts row for a hub spans four sites. Only actual drawing rows
    // enter the route list. Both revisions retain their own search and copy.
    const unit=local.length===1?local[0]:{title,camera,note,conditions,refs,
      scope:makeScope(id,{sheet:local.map(r=>r.table.sheet).join("+")},rows.map(r=>r.position).join("+"),rows.flatMap(r=>r.sites))};
    for(const ref of refs)units.set(ref,unit);
    for(const r of local){routes.push(r);scopes.set(r.scope.id,r.scope);}
    scopes.set(unit.scope.id,unit.scope);
  }
}

// These service numbers describe whole assemblies. Keep the exact equipment
// branches and original reference objects. Never number a modeled member.
// Door tracks move with the trim. The front belts stay on the body posts.
const consoleSite=names=>site("centre-console","Centre console","interior","",names.map(k=>"centre-console-"+k));
const columnSite=(role,names)=>site("steering-column","Cockpit",role,"",names.map(k=>"cockpit-column-"+k));
const doorKeys=(hand,keys,extras=[])=>site("front-door-"+hand,"Door trim","cabinside","front-door-"+hand,
  [...keys.flatMap(k=>[k,k+"-inlay",k+"-foot"]),...extras].map(k=>"door-trim-front-door-"+k+"-"+hand));
const jointEnds=["lower","upper"];
const columnSites=[
  columnSite("column",["rack-coupling","sliding-sleeve","intermediate-shaft","sleeve-band","wheel-shaft",
    "guide-tube","guide-stop","reach-tube","rear-dust-ring","guide-end-ring","slotted-jacket",
    "lever-support","lever-arm","adjuster-grip"]),
  columnSite("joint",jointEnds.flatMap(end=>["cross","input-fork","output-fork"].map(k=>end+"-"+k))),
  columnSite("bearing",["front-bearing","front-bearing-shield","rear-bearing",
    ...jointEnds.flatMap(end=>["input","output"].flatMap(k=>["a","b"].map(h=>end+"-"+k+"-cup-"+h)))]),
  columnSite("bracket",["left-hanger","right-hanger","hanger-spring"]),
  columnSite("hardware",["lever-pivot","left-front-pivot","left-rear-pivot","right-front-pivot","right-rear-pivot"]),
  columnSite("seal",["sleeve-wiper"])
];
const displaySite=site("centre-display","Cockpit","interior","",["cockpit-centre-display",
  ...["surround","lower-mark","backing","case","receiver-tray","radio-casting","control-shield",
    "upper-locator","lower-locator","rectangular-receptacle","signal-socket","socket-key","coax-shield","coax-insert"]
    .map(k=>"cockpit-centre-display-"+k)]);
// The complete position also contains other colours and restraint codes.
// Check the set for drift, then route only the two reviewed EL01 choices.
const beltPosition=["31675950","31675951","31675952","31675953","31675954","31675955",
  "32131221","32131222","32131225","32131226","32131229","32131230","32333792","32333793",
  "32333794","32333795","32333796","32333798","32333799","32333800","32333801","32333802",
  "32333803","32333804","32386825","32386826","32386827","32386828","32386829","32386830",
  "32386831","32386832","32386833","32386834","32386835","32386836"];
function beltSite(hand){
  return site("front-belt-"+hand,"Front seats","interior","",["gold-webbing","latch-plate","latch-sleeve",
    ...["spindle","winding","reel-carrier","exit-spindle","reel-cap","reel-flank","reel-shield"].map(k=>"post-belt-"+k)]
    .map(k=>"front-seats-"+k+"-"+hand));
}
const cabinViews=[
  {source:"sp24body070",drawing:"Tunnel console",wiring:[90,117,120],position:"22",
    codes:[["31469033","unit_vent_rear_al","unit_vent_rear_no","sp24body070"]],camera:"rear",
    title:"Rear centre console air outlet assembly",
    applicability:"2021 Norwegian donor and 2021–25 Polestar 2 listing. Black rear outlet with chrome trim. US 2024 console version unconfirmed.",
    anchor:"centre-console-rear-port-module",
    sites:[consoleSite(["rear-vents","outlet-piping",...["outlet-well","outlet-slide","outlet-bright-lip",
      "outlet-thumbwheel","outlet-dial-edge",...[1,2,3,4,5,6,7].map(i=>"rear-vent-vane-"+i)].flatMap(pair)])],
    note:"Estimated twin outlet, vanes and controls. Duct, bracket, console cover and USB module excluded. Check US trim."},
  {source:"wiring13_e32",drawing:"Rear seat heater switch panel",wiring:[105],position:"1",
    codes:[["31456674","unit_rear_heat_al","unit_rear_heat_si","wiring13_e32"]],camera:"rear",
    title:"Rear seat heater switch assembly · centre console",
    applicability:"Polestar 2 from 2021 and a 2021 Danish donor. Rear heater switch unit only. US 2024 Plus equipment and switch revision unconfirmed. MY24 E400V36 lists the charcoal rear console panel under NN02.",
    anchor:"centre-console-seat-heater-surround",
    sites:[consoleSite(["seat-heater-surround",...["seat-heater-key","seat-heater-relief",
      "heater-lens-1","heater-lens-2","heater-lens-3"].flatMap(pair)])],
    note:"NN02 charcoal panel only. Estimated two keys, six indicators and surround. Electronics and harness excluded. Check US equipment."},
  {source:"mech13_4302150",drawing:"Electronic gear selector",wiring:[26,39,67,90],position:"1",
    codes:[["32335832","unit_selector_pm","unit_selector_no","mech13_4302150"],["32324874","mech13_4302150"]],
    conditions:["32335832 through chassis 241237.","32324874 from chassis 241238."],camera:"seat",
    title:"Centre console gear selector assembly",
    applicability:"MY24 E400V36 factory 19. 32335832 through chassis 241237, supported by earlier donor listings. 32324874 from 241238. Complete selector only. Confirm build, trim and US equipment.",
    anchor:"centre-console-selector-housing",
    sites:[consoleSite(["hollow-gear-selector","selector-throat","selector-cap","selector-light","shift-boot",
      "selector-housing","selector-tail-seat","selector-socket","selector-socket-insert","selector-pivot-cover",
      "selector-pivot-boot","selector-rail-l","selector-rail-r"])],
    note:"Factory 19 only. Both ranges use one estimated lever and housing. The model follows the earlier design. Trim, loom plug and fasteners excluded. Check the build and V331 branch."},
  {source:"wiring13_e71",drawing:"Center display",wiring:[120],position:"1",
    codes:[["36012873","unit_display_no","unit_display_no_2","wiring13_e71"]],camera:"rear",
    title:"Centre infotainment display assembly",
    applicability:"2024 Norwegian long range dual motor. A second 2024 donor lists the same display number. US hardware version unconfirmed. Covers the multimedia display only. MY24 E400V36 lists this exchange unit with two hardware variants.",
    anchor:"cockpit-centre-display",sites:[displaySite,site("centre-display","Cockpit","lens","",["cockpit-centre-display-lens"])],
    note:"Exchange display only. Estimated screen, case and rear interfaces based on a different marking. Carrier, cables and head unit excluded. Confirm hardware revision."},
  {source:"wiring13_e34",drawing:"Steering wheel switches",wiring:[69],position:"2",
    codes:[["32266082","wiring13_e34"]],camera:"rear",
    title:"Steering wheel cruise control switch assembly",
    applicability:"Polestar 2 MY24 E400V36. Cruise controls at 2. US Performance fit unverified.",
    anchor:"cockpit-steering-left-switch-base",
    sites:[site("steering-wheel","Cockpit","interior","",["switch-base","switch-bed",
      ...["decrease-distance","increase-distance","left-arrow","resume-and-increase","pilot-assist",
        "reduce-speed","cruise"].flatMap(k=>[k,k+"-legend"])].map(k=>"cockpit-steering-left-"+k))],
    note:"Left spoke only. Estimated base, bed and seven key faces with legends. Bezel, audio controls and electronics excluded. Check US button layout."},
  {source:"mech13_6401200",drawing:"Steering column and lock",wiring:[26,111],position:"1",
    codes:[["32325176","mech13_6401200","mech13_column"]],positionCodes:["32246996","32325176"],camera:"back",
    title:"Steering column · RR01",
    applicability:"MY24 E400V36 column item 1. Aleto lists LHD with intermediate shaft. Verify RR01, US build and included parts.",
    anchor:"cockpit-column-intermediate-shaft",sites:columnSites,
    note:"RR01 only. Estimated LHD column, shafts, joints and adjustment lever. Lock, wiring, covers and mounting screws excluded. Confirm shaft supply and US equipment."},
  {source:"mech13_5204100",drawing:"Brake pedal and switch",wiring:[129],position:"1",
    codes:[["32264200","unit_brake_pedal_ig","review_339543","mech13_5204100"]],camera:"back",
    title:"Brake pedal assembly",
    applicability:"2022–23 Polestar 2 from a Canadian recycler. Full brake pedal only. US 2024 Performance finish and steering configuration unconfirmed. MY24 E400V36 item 1 lists the assembly.",
    anchor:"cockpit-brake",sites:[site("cockpit","Cockpit","interior","",["cockpit-brake","cockpit-brake-arm"])],
    note:"Estimated pedal and arm only. Separate rubber pad, switch, mounting frame and clips excluded. Check steering hand and finish."},
  {...switches,position:"1",codes:[["32319766","unit_window_master_no","wiring13_e31"]],
    positionCodes:["32319766","32319767"],camera:"switchgear",title:"Driver door window switch panel",
    applicability:"2024 Norwegian 310 kW donor, driver door, code L302. Complete window switch panel. US left-hand-drive switch layout and equipment unverified. MY24 E400V36 position 1 specifies L302.",
    anchor:"door-trim-front-door-window-switch-1-l",
    sites:[doorKeys("l",["window-switch-1","window-switch-2","window-switch-3","window-switch-4",
      "window-inhibit","mirror-left-key","mirror-right-key"],["mirror-joystick","mirror-switch-collar"])],
    note:"L302 only. Left driver door in this LHD model. Estimated window and mirror controls. Door locks, surround and electronics excluded. Verify US layout."},
  {...switches,position:"3",codes:[["32256749","wiring13_e31"]],camera:"switchgear",
    title:"Passenger front door lock switch",
    applicability:"Polestar 2 MY24 E400V36. Listed for both steering hands. US Performance fit unverified.",
    anchor:"door-trim-front-door-window-switch-1-r",sites:[doorKeys("r",["lock-key","unlock-key"])],
    note:"Both steering hands listed. Right front passenger door in this LHD model. Estimated lock and unlock faces, inlays and feet. Window switch and switch body excluded."},
  ...[["l","Left","32131225","unit_belt_fl_al"],["r","Right","32131226","unit_belt_fr_al"]].map(([hand,side,n,key])=>({
    source:"unit_belts_sp",drawing:"Front seat belts",wiring:[72],position:"1",camera:hand==="l"?"rearR":"back",
    codes:[[n,"unit_belts_sp",key]],positionCodes:beltPosition,title:side+" front gold seat belt assembly · EL01",
    applicability:"2023–26 Polestar 2 catalogue, item 1, EL01 with ET02 and EM02. A 2022 Performance donor supports the number. US 2024 restraint code and revision unconfirmed.",
    anchor:"front-seats-gold-webbing-"+hand,sites:[beltSite(hand)],
    note:side+" front only. EL01 with ET02 and EM02. Estimated parked webbing, reel and tongue. Buckle, height adjuster and mountings excluded. Verify restraint code and revision."}))
];

// Match reviewed drawing and supplier identities, including sources whose
// captions do not print a part number. A redirected listing needs review.
const cabinSources={
  mech13_4302150:["Sweden Parts · gear selector","https://sweden-parts.pl/schemat/dzwignia-skrzyni-biegow-kabina-pasazerska-p-033104302150-30900c8af89e62ea9"],
  mech13_5204100:["Sweden Parts · brake pedal","https://sweden-parts.pl/schemat/uklad-sterowania-hamulcami-pedal-hamulca-p-033105204100-10900c8af88f7c038"],
  mech13_6401200:["Sweden Parts · steering column","https://sweden-parts.pl/schemat/kolumna-kierownicy-p-033106401200-10900c8af88fd5faa"],
  mech13_column:["Aleto · LHD column","https://aletoparts.com/detail/steering-column-polestar-2-21-with-cardan-shaft-lhd/"],
  review_339543:["Finndel · brake pedal, 2022 AWD","https://finndel.no/delinfo.aspx?dnr=339543&f=760"],
  sp24body070:["Sweden Parts · MY24 E400V36 · Tunnel console","https://sweden-parts.pl/schemat/skrzynia-biegow-konsola-tunelowa-p-033108852100-10900c8af89efb665"],
  unit_belt_fl_al:["Aleto · 2022 driver belt","https://aletoparts.com/detail/drivers-seat-belt-with-squib-polestar-2-21-25-performance-dry-cleanable/"],
  unit_belt_fr_al:["Aleto · 2022 passenger belt","https://aletoparts.com/detail/polestar-2-21-25-performance-passenger-seat-belt-dry-clean-ready/"],
  unit_belts_sp:["Sweden Parts · MY24 E400V36 · Front restraint assemblies","https://sweden-parts.pl/schemat/przedni-pas-bezpieczenstwa-p-033108854100-10900c8af89e1f400"],
  unit_brake_pedal_ig:["Ingenext · 32264200","https://ingenext.ca/products/polestar-2-brake-control-brake-pedal-32264200"],
  unit_display_no:["Finndel · Heddal 2024 display","https://finndel.no/delinfo.aspx?dnr=78057&f=351"],
  unit_display_no_2:["Finndel · Ragn-Sells 2024 display","https://finndel.no/delinfo.aspx?dnr=907229&f=502"],
  unit_rear_heat_al:["Aleto · 31456674","https://aletoparts.com/detail/polestar-2-21-rear-seat-heated-control-buttons/"],
  unit_rear_heat_si:["Sindal · 31456674","https://www.sindal-autoophug.dk/kontakt-saedevarme-polestar-2-polestar-2-21-22/p/7a39a4ee-992a-42e7-9d1e-9132b6339c74"],
  unit_selector_no:["Finndel · 2024 · 32335832","https://finndel.no/delinfo.aspx?f=159&dnr=623614"],
  unit_selector_pm:["Pacific Motors · 2024 · 32335832","https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/transmission-shifter-gear-selector-lever-switch-w-trim-32335832-polestar-2-2024"],
  unit_vent_rear_al:["Aleto · 31469033","https://aletoparts.com/detail/polestar-2-21-25-center-console-air-vent-black-with-chrome-trim/"],
  unit_vent_rear_no:["Finndel · 2021 · 31469033","https://finndel.no/delinfo.aspx?dnr=31795&f=750"],
  unit_window_master_no:["Finndel · 2024 · L302","https://finndel.no/delinfo.aspx?f=159&dnr=623604"],
  wiring13_e31:["Sweden Parts · Door and tailgate switches","https://sweden-parts.pl/schemat/przelacznik-drzwi-p-033103606200-20900c8af8a4e2a0e"],
  wiring13_e32:["Sweden Parts · Rear seat heating control","https://sweden-parts.pl/schemat/przelacznik-element-grzejny-siedzenia-p-033103604710-10900c8af88f06662"],
  wiring13_e34:["Sweden Parts · Steering wheel switches","https://sweden-parts.pl/schemat/przelacznik-kierownica-p-033103604410-10900c8af88ea7669"],
  wiring13_e71:["Sweden Parts · Centre console display","https://sweden-parts.pl/schemat/wyswietlacz-w-srodkowej-konsoli-p-033103903300-10900c8af88ea766b"]
};
function addCabinViews(records,strict,units,scopes,routes){
  // Read the current catalogue and drawing positions once. A second use,
  // even as a prefixed alias on a different sheet, makes a code ambiguous.
  const claims=new Map(),locations=new Map();
  const assigned=new Set(catalogue.components.flatMap(g=>g.ids||[]));
  const occupied=new Set([...scopes.values()].flatMap(s=>s.members));
  for(const {codes} of cabinViews)for(const [code] of codes){
    claims.set(code,[]);locations.set(code,[]);
  }
  for(const list of [catalogue.standalone,catalogue.kits,catalogue.components]){
    for(const g of list)for(const ref of g.references){
      for(const n of [ref.number,...ref.aliases||[]])if(typeof n==="string")claims.get(printedCode(n))?.push(g);
    }
  }
  for(const t of axleTables)for(const [pos,values] of Object.entries(t.positions)){
    if(Array.isArray(values))for(const n of values)if(typeof n==="string")locations.get(printedCode(n))?.push({t,pos,n});
  }
  for(const view of cabinViews){
    const {source,drawing,wiring,position,codes,conditions,title,sites,anchor,camera,note}=view;
    const numbers=codes.map(([n])=>n),number=numbers[0];
    const group=claims.get(number)[0],table=locations.get(number)[0]?.t;
    const scope=makeScope({number:numbers.join("+"),assembly:sites[0].assembly},table,position,sites);
    const {members}=scope;
    function valid(){
      if(!group||!catalogue.standalone.includes(group)||group.name!==title||
         group.applicability!==view.applicability||Object.keys(group).length!==3||
         group.references.length!==codes.length||!table||table.name!==drawing||
         table.relation!=="assembly"||!sameValues(table.wiring,wiring)||
         sourceLink(table.sheet)!==cabinSources[source][1]||
         !sameValues(table.positions[position],view.positionCodes||numbers)||
         !Array.isArray(table.near)||!table.near.includes(anchor)||
         records.get(anchor)?.component_id!==anchor)return false;
      // A nearby socket or passenger window switch is a locator only.
      if(!members.includes(anchor)){
        const r=records.get(anchor),s=sites[0];
        if(r.assembly_id!==s.assembly||r.class!==s.kind||r.role!==s.role||r.motion_track!==s.track)return false;
      }
      if(members.length<2||new Set(members).size!==members.length||scopes.has(scope.id)||
         members.some(k=>assigned.has(k)||occupied.has(k))||!availableUnit(scope,records))return false;
      return codes.every(([n,...sources],i)=>{
        const owners=claims.get(n),slots=locations.get(n),ref=group.references[i],indexed=findAssemblies(n);
        return owners.length===1&&owners[0]===group&&slots.length===1&&slots[0].t===table&&
          slots[0].pos===position&&slots[0].n===n&&indexed.length===1&&indexed[0].table===table&&
          table.targets?.[position]?.[n]===undefined&&table.shared?.[n]===undefined&&
          !units.has(ref)&&ref?.number===n&&ref.type==="oe"&&ref.status==="candidate"&&
          Object.keys(ref).length===4&&Array.isArray(ref.sources)&&ref.sources.length===sources.length&&
          sources.includes(source)&&sources.every((k,j)=>ref.sources[j]===k&&
            cabinSources[k].every((v,index)=>catalogue.sources[k]?.[index]===v));
      });
    }
    if(!valid()){
      if(strict)throw Error("Invalid related assembly "+source+" "+position+" "+number);
      continue;
    }
    const refs=group.references;
    const unit={table,position,scope,refs,conditions,title,note,camera,
      ref:refs.length===1?refs[0]:undefined,number:refs.length===1?number:undefined};
    for(const id of members)occupied.add(id);
    for(const r of refs)units.set(r,unit);
    routes.push(unit);scopes.set(scope.id,scope);
  }
}

export function unitViews(records,strict=false){
  const routes=[],units=new Map(),scopes=new Map();
  for(const view of views){
    const {source,number,late}=view,rows=view.rows||[view];
    const url=catalogue.sources[source]?.[1],matches=findAssemblies(number);
    const sheets=matches.filter(e=>sourceLink(e.table.sheet)===url);
    const table=sheets.length===1?sheets[0].table:null;
    const codes=late?[number,late]:[number];
    const expected=late?drivePosition:view.otherNumber?[number,view.otherNumber]:codes;
    const refs=standalone(view,codes);
    const position=rows.map(r=>r.position).join("+");
    const scope=makeScope(view,table,position,view.rows?rows.flatMap(r=>r.sites):view.sites);
    const {members}=scope;
    const validRow=row=>{
      const values=table.positions?.[row.position];
      // The console's other option is checked but never routed. The outlets
      // and stays have only area anchors, which must stay out of the view.
      return sameValues(values,expected)&&
        codes.every(n=>table.targets?.[row.position]?.[n]===undefined)&&
        Array.isArray(table.near)&&(row.anchors?row.anchors.every(id=>table.near.includes(id)&&records.get(id)?.component_id===id):
          table.near.some(id=>members.includes(id)));
    };
    if(table?.relation!=="assembly"||!rows.every(validRow)||
       (view.drawing&&(matches.length!==1||!drawingMatches(view,table,rows)||table.shared?.[number]!==undefined||
         catalogue.components.some(g=>g.ids?.some(id=>members.includes(id)))))||
       !refs||members.length<2||members.length!==new Set(members).size||!availableUnit(scope,records)||
       scopes.has(scope.id)||refs.some(ref=>units.has(ref))){
      if(strict)throw Error("Invalid related assembly "+source+" "+position+" "+number);
      continue;
    }
    const unit={table,position,scope,refs,conditions:view.conditions,title:view.title,note:view.note,camera:view.camera,
      ref:refs.length===1?refs[0]:undefined,number:refs.length===1?number:undefined};
    for(const ref of refs)units.set(ref,unit);
    scopes.set(scope.id,scope);
    // One standalone switch reference spans three installed locations.
    // Its drawing buttons must isolate only the sites at that position.
    if(view.rows){
      for(const {position,title,sites} of rows){
        const local=makeScope(view,table,position,sites);
        routes.push({...unit,position,title,scope:local});
        scopes.set(local.id,local);
      }
    }else routes.push(unit);
  }
  addAxleViews(records,strict,units,scopes,routes);
  addCabinViews(records,strict,units,scopes,routes);
  return {
    at:(table,position,number)=>routes.find(r=>r.table===table&&r.position===position&&r.refs.some(ref=>ref.number===number)),
    forReference:ref=>units.get(ref),
    scopeFor:id=>scopes.get(id)
  };
}
