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
  ...drives
];

function member(scope,r){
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

// Resolve the original reference object and its own drawing position.
// Only the two named drives admit alternatives. Both rows for one side must
// still belong to that same standalone group and cite that same drawing.
function standalone(view,codes){
  const matches=g=>g.references.some(r=>codes.includes(normalize(r.number))||
    r.aliases?.some(alias=>codes.includes(normalize(alias))));
  const groups=catalogue.standalone.filter(matches);
  if(groups.length!==1||catalogue.kits.some(matches)||catalogue.components.some(matches))return;
  const [group]=groups,refs=group.references;
  if(!group.name||"ids" in group||"wheel" in group||refs.length!==codes.length)return;
  if(view.late&&(group.name!==view.title||!group.applicability?.endsWith(view.conditions.join(" "))))return;
  if(codes.every((n,i)=>refs[i]?.number===n&&refs[i].type===(i?"manufacturer":"oe")&&
    !refs[i].aliases?.length&&refs[i].status==="candidate"&&refs[i].sources?.includes(view.source)))return refs;
}

export function unitViews(records,strict=false){
  const routes=[];
  for(const view of views){
    const {source,number,position,assembly,members}=view;
    const url=catalogue.sources[source]?.[1];
    const sheets=findAssemblies(number).filter(e=>sourceLink(e.table.sheet)===url);
    const table=sheets.length===1?sheets[0].table:null;
    const values=table?.positions[position];
    const codes=view.late?[number,view.late]:[number],expected=view.late?drivePosition:codes;
    const refs=standalone(view,codes);
    const scope=Object.freeze({field:"unit",id:[table?.sheet,position,view.late?assembly:number].join("/"),
      assembly,members:Object.freeze(members),bodies:view.bodies});
    if(table?.relation!=="assembly"||values?.length!==expected.length||!expected.every(n=>values.includes(n))||
       codes.some(n=>table.targets?.[position]?.[n]!==undefined)||!table.near.some(id=>members.includes(id))||
       !refs||members.length<2||members.length!==new Set(members).size||!availableUnit(scope,records)||
       routes.some(r=>r.scope.id===scope.id||refs.some(ref=>r.refs.includes(ref)))){
      if(strict)throw Error("Invalid related assembly "+source+" "+position+" "+number);
      continue;
    }
    routes.push({table,position,scope,refs,conditions:view.conditions,title:view.title,note:view.note,camera:view.camera,
      ref:refs.length===1?refs[0]:undefined,number:refs.length===1?number:undefined});
  }
  return {
    at:(table,position,number)=>routes.find(r=>r.table===table&&r.position===position&&r.refs.some(ref=>ref.number===number)),
    forReference:ref=>routes.find(r=>r.refs.includes(ref)),
    scopeFor:id=>routes.find(r=>r.scope.id===id)?.scope
  };
}
