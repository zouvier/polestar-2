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
// Only the two named drives admit alternatives. Both rows for one side must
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
    // These six are single candidates. A new source, option, chassis split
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

function drawingMatches(view,table,rows){
  // These are sheet-level journal links, not device or fit claims. The
  // reverse index also finds a printed VOLVO- prefix at other positions.
  const matches=value=>typeof value==="string"&&normalize(value).replace(/^VOLVO/,"")===view.number;
  return table.name===view.drawing&&Array.isArray(table.wiring)&&table.wiring.length===view.wiring.length&&
    view.wiring.every(page=>table.wiring.includes(page))&&
    Object.values(table.positions).filter(values=>Array.isArray(values)&&values.some(matches)).length===rows.length;
}

function makeScope(view,table,position,sites){
  const {bodies,number,late}=view;
  const assembly=sites?.length===1?sites[0].assembly:view.assembly;
  const members=sites?sites.flatMap(s=>s.members):view.members;
  return Object.freeze({field:"unit",id:[table?.sheet,position,late?assembly:number].join("/"),
    assembly,bodies,members:Object.freeze(members),sites:sites&&Object.freeze(sites)});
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
      return Array.isArray(values)&&values.length===expected.length&&expected.every(n=>values.includes(n))&&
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
  return {
    at:(table,position,number)=>routes.find(r=>r.table===table&&r.position===position&&r.refs.some(ref=>ref.number===number)),
    forReference:ref=>units.get(ref),
    scopeFor:id=>scopes.get(id)
  };
}
