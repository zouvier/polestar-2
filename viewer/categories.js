// Use the authored class as the filter and URL key. Labels only explain
// unfamiliar terms. Counts and examples always come from the active records.
const labels=new Map([
  ["Greenhouse","Windscreen & roof glass"],
  ["Glazing seals","Glass seals & A-pillar trim"],
  ["Panels","Body panels"],
  ["Bulkhead fittings","Bulkhead & cabin filter"],
  ["Pillar hardware","Door hinges & pillar hardware"],
  ["Cowl hardware","Cowl & wipers"],
  ["Bonnet hardware","Hood hardware"],
  ["Backrest L","Left backrest"],
  ["Backrest R","Right backrest"]
]);

export function categories(records){
  const groups=new Map();
  for(const r of records){
    const key=r.class;
    if(!groups.has(key))groups.set(key,{key,label:labels.get(key)||key,items:[]});
    groups.get(key).items.push(r);
  }
  return [...groups.values()].sort((a,b)=>a.label.localeCompare(b.label,"en"));
}

export function examples(items){
  const names=[],seen=new Set();
  for(const {component} of items){
    // Don't use both example slots for numbered copies or the other side.
    const stem=component.replace(/(?: [LR]| \d+)+$/,"");
    if(seen.has(stem))continue;
    seen.add(stem);names.push(component);
    if(names.length===2)break;
  }
  return names.join(" · ");
}

// Navigation groups, never a replacement for authored category or assembly IDs.
// Keep a future class reachable even before it has a home here.
const areas=[
  ["body","Body & lights","Bumpers, panels, lamps",["Panels","Front bumper","Rear bumper","Headlights","Tail lamps","SmartZone","Cladding","Badges","Markings","Roof hardware","Body","Underbody","End supports"]],
  ["glass","Glass & wipers","Windscreen, mirrors",["Greenhouse","Glazing seals","Cowl hardware","Side glass","Mirrors"]],
  ["doors","Doors & lids","Handles, hood, hatch",["Door trim","Handles","Door frames","Door hardware","Door seals","Door structure","Window lifts","Jambs","Pillar hardware","Aperture supports","Bonnet hardware","Hood fittings","Hatch linkage","Closure trim","Closure structure"]],
  ["cabin","Cabin & cargo","Dash, console, mats",["Cockpit","Centre console","Cabin trim","Overhead","Cargo","Front compartment"]],
  ["seats","Seats & restraints","Cushions, armrest",["Front seats","Rear seats","Backrest L","Backrest R","Centre restraint","Rear armrest","Ski hatch"]],
  ["wheels","Wheels & chassis","Brakes, suspension",["Front wheels","Rear wheels","Brakes","Suspension","Subframes","Wheel wells"]],
  ["power","Battery & charging","Modules, charge port",["Battery","Battery modules","Battery disconnect","Battery thermal","Charging","Flap carrier"]],
  ["drive","Drive & cooling","Motors, air filter",["Drivetrain","Cooling","Bulkhead fittings"]]
];

export function vehicleAreas(sections){
  const byKey=new Map(sections.map(c=>[c.key,c]));
  const result=[];
  for(const [key,label,hint,classes] of areas){
    const groups=classes.map(name=>byKey.get(name)).filter(Boolean);
    for(const c of groups)byKey.delete(c.key);
    if(groups.length)result.push({key,label,hint,groups});
  }
  if(byKey.size)result.push({key:"other",label:"Other parts",hint:"More categories",groups:[...byKey.values()]});
  return result;
}

export function displayName(name){
  // The fixed side assembly extends all the way to the windscreen.
  return name.replace(/^Rear quarter ([LR])$/,"Rear quarter & roof rail $1")
    .replace("Upright register ","wheel bearing screw · ")
    .replace(/^(Front|Rear) Upright ([LR])$/,"$1 knuckle $2")
    .replace(/^Front Steering joint ([LR])$/,"Front inner tie rod $1")
    .replace(/^Front Steering link ([LR])$/,"Front outer tie rod end $1")
    .replace(/^Brake ribs$/,"Brake pedal pad")
    .replace(/ ([LR])$/,(_,letter)=>letter==="L"?" · Left":" · Right");
}

export function assemblies(items){
  const map=new Map();
  for(const r of items){
    const key=r.assembly_id;
    if(!map.has(key))map.set(key,{key,label:displayName(r.assembly),items:[]});
    map.get(key).items.push(r);
  }
  return [...map.values()].sort((a,b)=>a.label.localeCompare(b.label,"en",{numeric:true}));
}
