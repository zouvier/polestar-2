import catalogue from "../config/part-numbers.json" with {type:"json"};
import tables from "../config/assemblies.json" with {type:"json"};

/** @typedef {{type:"oe"|"manufacturer"|"eurocode"|"supplier"|"hardware", number:string,
 * aliases?:string[], status:"known"|"candidate"|"possible", sources:string[]}} Reference
 * @typedef {{applicability:string, references:Reference[]}} Evidence
 * @typedef {Evidence & {ids:string[], wheel?:string, name?:never}} ComponentGroup
 * @typedef {Evidence & {name:string, service?:boolean, ids?:never, wheel?:never}} SeparateReference
 */
export const typeName={oe:"OE reference",manufacturer:"Manufacturer",eurocode:"Eurocode",supplier:"Supplier ID",hardware:"Hardware ID"};
export const statusName={known:"Documented",candidate:"Candidate / variant",possible:"Possible match",unknown:"Not identified"};
export const sources=catalogue.sources;
export const normalize=value=>value.toUpperCase().replace(/[\s.\u2010-\u2015-]/gu,"");
// Index aliases once. Keep authored IDs and numbers unchanged for links and exports.
const canonical=text=>text.toLowerCase().normalize("NFD").replace(/\p{M}/gu,"")
  .replace(/\b12[ -]?(?:volt|v)\b/g,"12v")
  .replace(/\b(left|right)[- ]hand\b/g,"$1")
  .replace(/\b([abc]) and ([abc]) pillars?\b/g,"$1 pillar and $2 pillar")
  .replace(/\bwindshield\b/g,"windscreen").replace(/\bcenter\b/g,"centre")
  .replace(/\b(on[ -]?board|obc) charger\b/g,"onboard charger").replace(/\bdc[ -]?dc\b/g,"dc/dc")
  .replace(/\btires?\b/g,"tyre").replace(/\bbonnet\b/g,"hood")
  .replace(/\b(?:tailgate|trunk)\b/g,"liftback").replace(/\bheadlamps?\b/g,"headlight")
  .replace(/\b(?:floor|foot) mats?\b/g,"foot mat").replace(/\b(?:phone |wireless )?charging (?:pad|mat)\b/g,"charging mat")
  .replace(/\b(?:hubcaps?|centre caps)\b/g,"centre cap").replace(/\b(?:doors|mirrors|seats|wipers|brakes|wheels|rims|windows|handles|clips|modules|mats|blades|pads|panels|discs|rotors|headlights|lights|fenders)\b/g,m=>m.slice(0,-1))
  .replace(/[-‐‑–—_·]/g," ").replace(/\s+/g," ").trim();

const withSide=name=>canonical(name.replace(/ ([LR])$/,(_,side)=>side==="L"?" left":" right"));
function rank(name,phrase,words){
  if(name===phrase)return 0;
  const tokens=name.split(" "),complete=words.every(w=>tokens.includes(w));
  if(complete&&tokens.length===words.length)return 1;
  if(name.startsWith(phrase+" "))return 2;
  if(name.includes(phrase))return 3;
  if(complete)return 4;
  return 5;
}

const seatPan=/^front-seats-plinth-[lr]$/;
// In these groups a separate L or R with a complete number denotes the model side.
const sideByCode=/^(?:front-bumper-(?:front-flank-sensor-sleeve|fog-bezel|fascia-wing-shoe)|brakes-rear-replacement-disc)-[lr]$/;

export function indexPart(r,material){
  const sides=[r.component,r.assembly].map(n=>n.endsWith(" R")?"right":n.endsWith(" L")?"left":"");
  r.searchSide=sides[0]||sides[1];
  r.searchName=withSide(r.component);
  r.searchAssembly=withSide(r.assembly);
  const aliases=[];
  if(/^Rear quarter [LR]$/.test(r.assembly))aliases.push("rear quarter & roof rail");
  if(r.component==="Steering rim")aliases.push("steering wheel");
  if(r.component.includes("A pillar applique"))aliases.push("a pillar trim","windscreen trim");
  if(r.component.includes("Performance rim"))aliases.push(r.component.split(" ")[0]+" wheel");
  if(r.class==="Mirrors"&&r.component.startsWith("Reflector "))aliases.push("mirror","side mirror","mirror glass");
  if(r.class==="Headlights"&&r.component.startsWith("Lower lamp housing"))aliases.push("headlight");
  if(r.class==="Cabin trim"&&r.component.startsWith("Rear mat"))aliases.push("rear foot mat");
  if(r.class==="Cabin trim"&&r.component.startsWith("Foot mat"))aliases.push("front foot mat");
  if(r.component==="Windscreen")aliases.push("front glass windshield");
  if(r.component==="Parcel shelf")aliases.push("load cover trunk shelf");
  if(r.component==="Charging mat")aliases.push("phone wireless charger");
  if(r.component_id==="centre-console-rear-port-module")aliases.push("rear tunnel console USB-C module");
  if(/^door-trim-(?:front|rear)-door-pocket-light-[lr]$/.test(r.component_id))aliases.push("door pocket lamp body");
  if(/^door-trim-rear-door-release-light-[lr]$/.test(r.component_id))
    aliases.push("rear door release lamp body","rear inner door opener light","rear interior handle light");
  if(seatPan.test(r.component_id))aliases.push("front seat cushion pan");
  if(r.component==="Climate air filter")aliases.push("cabin filter");
  if(r.class==="Charging"||r.component==="Charge flap L")aliases.push("charge port");
  if(r.component_id==="charging-status-window")aliases.push("charge port LED","charging indicator");
  if(r.component_id==="charging-lower-protective-cap")aliases.push("DC cap");
  if(r.class==="Cargo")aliases.push("trunk");
  if(r.class==="Brakes"&&r.component.includes("replacement disc"))aliases.push(r.component.split(" ")[0]+" rotor",r.component.split(" ")[0]+" brake disc");
  if(r.component.includes("Upright register"))aliases.push("wheel bearing screw","wheel hub mounting bolt");
  if(r.component.includes("lug bolt"))aliases.push("wheel bolt");
  if(r.component.includes("disc retainer"))aliases.push("brake disc screw","rotor screw");
  if(/Upright [LR]$/.test(r.component))aliases.push(r.component.startsWith("Front")?"steering knuckle":"rear knuckle","wheel carrier");
  if(/(Roll link|Stabilizer drop link) [LR]$/.test(r.component))aliases.push("stabilizer link","sway bar link");
  if(/^Front Steering link [LR]$/.test(r.component))aliases.push("outer tie rod end");
  if(/^Front Steering joint [LR]$/.test(r.component))aliases.push("inner tie rod");
  if(r.component==="Brake ribs")aliases.push("brake pedal pad","brake pedal lining");
  if(r.component.includes("Axle bolt "))aliases.push("driveshaft bolt","halfshaft bolt");
  if(aliases.length)r.searchAliases=aliases.map(alias=>canonical(alias+" "+sides[0]));
  r.index=canonical([r.component,r.component_id,r.assembly,r.assembly_id,r.class,r.role,material,...sides,...aliases].join(" "));
}

// Exact ABS titles belong to the pickup bodies only. A substring alias
// would also add them to unrelated partial searches such as "ab".
const absTitles=new Map();
for(const axle of ["front","rear"])for(const hand of ["left","right"]){
  absTitles.set("suspension-"+axle+"-wheel-speed-sensor-"+hand[0],axle+" abs wheel speed sensor "+hand);
}

const kitSet=new Set(catalogue.kits);
const entries=/** @type {(ComponentGroup|SeparateReference)[]} */([...catalogue.components,...catalogue.kits,...catalogue.standalone]);

export const batteryMonitorId="4/221";
// The journal identifies a device, not an OE number. Only link standalone
// evidence that cites the cable drawing and occurs at position 4 alone.
function batteryMonitors(){
  const cables=tables.filter(t=>"https://sweden-parts.pl/schemat/"+t.sheet===sources.wiring13_e35?.[1]);
  const [table]=cables,values=table?.positions?.["4"];
  if(cables.length!==1||table.name!=="12 V cables and battery monitoring"||
     table.system!=="Electrical"||table.relation!=="location"||!Array.isArray(values))return new Set();
  const uses=new Map(values.map(n=>[n,0]));
  function count(value){
    const key=normalize(value).replace(/^VOLVO/,"");
    if(uses.has(key))uses.set(key,uses.get(key)+1);
  }
  for(const t of tables)for(const row of Object.values(t.positions))for(const n of row)count(n);
  for(const list of [catalogue.standalone,catalogue.kits,catalogue.components]){
    for(const g of list)for(const ref of g.references){
      count(ref.number);
      for(const alias of ref.aliases||[])count(alias);
    }
  }
  return new Set(catalogue.standalone.filter(g=>{
    const [ref]=g.references;
    // Exactly one printed position and one evidence record across all wheels.
    if(g.references.length!==1||"ids" in g||"wheel" in g||uses.get(ref.number)!==2||
       ref.type!=="oe"||ref.aliases?.length||!ref.sources.includes("wiring13_e35"))return false;
    if(g.name==="12 V battery negative terminal with monitoring sensor")
      return ref.status==="candidate"&&ref.sources.includes("terminalClamp");
    return /^12 V battery monitoring sensor · (middle|later) range$/.test(g.name)&&ref.status==="possible";
  }));
}

// These labels and numbers are fixed across wheels. Normalize each once,
// outside the search path, even when several parts share a source.
// A drawing can cover unrelated parts. Index the source name only so
// a query for the windscreen cannot pick up the liftback glass.
const sourceText=Object.fromEntries(Object.entries(sources).map(([k,[title]])=>[k,canonical(title.split(" · ")[0])]));
const names=new Map(),evidenceText=new Map(),codes=new Map(),primary=new Map();
const keys=ref=>codes.get(ref);
for(const group of entries){
  if(group.name)names.set(group,canonical(group.name));
  // Keep a part's default badge consistent with its strongest OE evidence.
  const level=group.ids&&status(group);
  primary.set(group,group.references.find(r=>r.status===level&&["oe","manufacturer"].includes(r.type))||group.references[0]);
  evidenceText.set(group,group.references.flatMap(ref=>{
    codes.set(ref,[ref.number,...ref.aliases||[]].map(normalize));
    return [typeName[ref.type],...keys(ref),...ref.sources.map(key=>sourceText[key])];
  }).join(" ").toLowerCase());
}

// Only reviewed positive conditions are searchable. Keep alternatives on one
// printed reference, with a narrower title where the positions also differ.
// Never index applicability prose, exclusions or the other numbers in a group.
const branches=new Map(),qualifiers=new Set();
function condition(group,ref,options,title){
  const terms=options.split(" ");
  // A moved or removed reference must not inherit another entry's tags.
  const evidence=((group.name||"")+" "+group.applicability).toLowerCase().split(/\W+/);
  if(terms.some(w=>w!=="chassis"&&!evidence.includes(w)))return;
  if(!branches.has(group))branches.set(group,[]);
  branches.get(group).push({ref,terms,title});
  for(const term of terms)if(term!=="from"&&term!=="through")qualifiers.add(term);
}
for(const group of entries){
  for(const ref of group.references){
    const add=(terms,title)=>condition(group,ref,terms,title);
    const parking=(terms,position)=>add(terms,position+" parking sensor");
    const code=ref.number;
    if(code==="32271064"||code==="32271066"||code==="31680784"){
      for(const vp of ["vp0a","vp07"]){
        if(code==="32271064")parking(vp,"front centre black long");
        if(code==="32271066"){
          parking(vp,"front outer black");
          parking("fb02 "+vp,"front side paintable");
          parking("fb02 "+vp+" from chassis 25262","rear side");
        }
        if(code==="31680784"){
          parking(vp,"rear centre black long");
          parking(vp,"rear outer black long");
        }
      }
      if(code==="32271066")parking("fb02 vp0a through chassis 25261","rear side");
      if(code==="31680784")parking("vp09","rear centre black long");
    }
    if(code==="32327111"){
      parking("vp09","front outer paintable");
      parking("fb02 vp07 through chassis 25261","rear side");
      parking("vp09 from chassis 25262","rear side");
    }
    if(code==="32327109")parking("vp09","front centre black long");
    if(code==="31680782")parking("vp09","rear outer black long");
    if(code==="31663680"||code==="31663681")add("jt02");
    if(code==="36011922")add("jt02 vp07 fk6f tv02");
    if(code==="36011917")add("jt02 vp07 tv02");
    if(code==="36011910")add("jt02 vp07 tv01");
    if(code==="36003517")for(const vp of ["vp0a","vp05","vp07"])add(vp);
    if(["32289274","32289275","32289276","32289367","32289368","30640824","32289278","32289277"].includes(code))add("pd03");
    if(code==="30622905")add("pd03","door release lamp screw pf4 × 15");
    if(code==="32289271")for(const place of ["cargo","liftback","lower front door"])add("pd03",place+" led lamp");
    if(/^323891(?:27|28|29|30)$/.test(code)){
      const harness=code==="32389127"||code==="32389129"?"k902 nn01 ":"k902 nn02 ";
      const pd01=code==="32389127"||code==="32389128";
      add(harness+(pd01?"pd01":"pd03")+" through chassis 409999","tunnel harness");
      if(pd01)add(harness+"from chassis 410000","tunnel harness"); // No late PD condition.
    }
    if(["32416128","32416129","32269719","32346680","32333158","32333159"].includes(code))add("ra0a");
    if(code==="32346494")add("ra03 d201");
    if(code==="32281624")add("ra0a from chassis 15017");
    if(code==="32294899")add("r15c");
    if(code==="32294897"||code==="32294898")add((code==="32294897"?"r15c":"r00f")+" through chassis 409999");
    if(code==="32410265")for(const rim of ["r15c","r159","r162"])add(rim);
    if(code==="31322885")add("chassis 62967 126189");
    if(code==="31686551"){add("ep02 through chassis 416943");add("ep03 from chassis 416944");}
  }
  // Only explicit breakpoints following their own printed number.
  // A boundary is a search key, never a test of whether a chassis fits.
  for(const [,number,limit,point,start,end] of group.applicability.matchAll(
    /\b(\d{6,8}) (?:is listed )?(?:(through|from) (?:chassis )?(\d{5,6})|(?:for(?: chassis)?|chassis) (\d{5,6})–(\d{5,6}))\b/g)){
    const ref=group.references.find(r=>r.number===number);
    if(!ref)continue;
    const option=["31362355","32424276"].includes(number)?"fc19 ":
      ["32269244","32269245","32346747","32346748"].includes(number)?"ra0a ":
      ["32373351","32414710","32373355","32414705"].includes(number)?"ep02 ":"";
    const scope=["999231","31109412"].includes(number)?"rear frame flange screw":undefined;
    condition(group,ref,option+(limit?limit+" chassis "+point:"chassis "+start+" "+end),scope);
  }
}

// A bare prefix stays a number search even when its wheel is inactive.
// Otherwise changing wheels could turn "322948" into a door chassis lookup.
const reservedPrefixes=new Set();
for(const aliases of codes.values())for(const key of aliases){
  for(const n of [5,6])if(qualifiers.has(key.slice(0,n)))reservedPrefixes.add(key.slice(0,n));
}

// Validate before building the viewer. Multiple components may share a number,
// but a component has just one evidence group within a wheel configuration.
export function validateReferences(layers){
  for(const group of entries){
    if(!group.applicability||!group.references.length)throw Error("Missing reference evidence");
    for(const ref of group.references){
      if(!Object.hasOwn(typeName,ref.type)||!["known","candidate","possible"].includes(ref.status)||
         !ref.sources.length||ref.sources.some(k=>!sources[k]?.[1]?.startsWith("https://"))||
         !keys(ref).every(n=>/^[A-Z0-9]+$/.test(n)))throw Error("Invalid reference "+ref.number);
    }
  }
  const modeled=new Set(catalogue.components.flatMap(g=>g.references.flatMap(keys)));
  for(const g of [...catalogue.kits,...catalogue.standalone]){
    if(!g.name||g.ids||g.wheel)throw Error("A separate reference cannot identify individual parts");
    for(const ref of g.references)if(keys(ref).some(n=>modeled.has(n)))
      throw Error("A separate reference was also assigned to a model part "+ref.number);
  }
  for(const group of catalogue.components)if(!group.ids?.length||group.name)throw Error("Missing component IDs");
  for(const [wheel,items] of Object.entries(layers)){
    if(["cabin","exterior"].includes(wheel))continue;
    const ids=new Set([...layers.exterior,...layers.cabin,...items].map(r=>r.component_id));
    for(const id of references(wheel).byId.keys())if(!ids.has(id))throw Error("Unknown reference target "+id);
  }
}

// Resolve a single standalone candidate before narrowing the index by wheel.
// A drawing position and an OE reference are independent of any Wiring ID.
function cableCandidate(slot,name,required){
  const url=sources.wiring13_e35?.[1];
  const sheets=tables.filter(t=>"https://sweden-parts.pl/schemat/"+t.sheet===url);
  if(sheets.length!==1)return;
  const [sheet]=sheets,position=sheet.positions?.[slot];
  if(sheet.name!=="12 V cables and battery monitoring"||sheet.system!=="Electrical"||
     sheet.relation!=="location"||sheet.targets||sheet.shared||
     !Array.isArray(position)||position.length!==1||typeof position[0]!=="string"||!/^\d{8}$/.test(position[0]))return;
  const [number]=position;

  // Count printed aliases and appearances on other drawings too.
  const same=value=>typeof value==="string"&&normalize(value).replace(/^VOLVO/,"")===number;
  for(const t of tables)for(const [pos,values] of Object.entries(t.positions)){
    if(t===sheet&&pos===slot)continue;
    if(!Array.isArray(values)||values.some(same))return;
  }
  const uses=g=>g.references.some(r=>same(r.number)||r.aliases?.some(same));
  const groups=catalogue.standalone.filter(uses);
  if(groups.length!==1||catalogue.kits.some(uses)||catalogue.components.some(uses))return;
  const [group]=groups,[ref]=group.references;
  if(group.name!==name||Object.keys(group).length!==3||
     group.references.length!==1||ref.number!==number||ref.type!=="oe"||ref.status!=="candidate"||Object.keys(ref).length!==4||
     !Array.isArray(ref.sources)||ref.sources.length!==required.length||!required.every(k=>ref.sources.includes(k)))return;
  return group;
}

function terminalFuseBox(){
  const group=cableCandidate("7","12 V battery positive terminal fuse box · 2022 donor",
    ["unit_terminal_al","unit_terminal_pm","wiring13_e35"]);
  if(!group?.applicability?.endsWith("MY24 E400V36 also lists this fuse box at the 12 V positive terminal."))return;
  const number=group.references[0].number;
  if(sources.unit_terminal_al?.[0]!=="Aleto · "+number||
     sources.unit_terminal_al[1]!=="https://aleto.ua/detail/klemma-plyusovaya-polestar-2-21-/"||
     sources.unit_terminal_pm?.[1]!=="https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/battery-positive-terminal-fuse-box-block-junction-"+number+"-oem-polestar-2-2022")return;
  return group;
}

function groundCable(){
  const group=cableCandidate("1","12 V battery ground cable",["wiring13_e35","groundCableVolvo","groundCableDonor"]);
  if(!group?.applicability?.startsWith("Polestar 2 MY24 E400V36 1EDT AWD. Negative lead at position 1."))return;
  const number=group.references[0].number;
  if(sources.groundCableVolvo?.[1]!=="https://www.volvocarsoempartsdirect.com/oem-parts/volvo-2024-2025-volvo-battery-cable-"+number||
     sources.groundCableDonor?.[1]!=="https://www.nvb.biz/product?pid=2024+Polestar+2+Negative+Battery+Cable&sku=7045")return;
  return group;
}

/** @param {string} wheel */
export function references(wheel){
  const batteryFuseBox=terminalFuseBox(),batteryGroundCable=groundCable();
  const byId=new Map(),byNumber=new Map();
  const monitors=batteryMonitors();
  for(const group of entries){
    if(group.wheel&&group.wheel!==wheel)continue;
    for(const id of group.ids||[]){
      if(byId.has(id))throw Error("Duplicate reference target "+id);
      byId.set(id,group);
    }
    for(const ref of group.references)for(const key of keys(ref)){
      if(!byNumber.has(key))byNumber.set(key,new Set());
      byNumber.get(key).add(group);
    }
  }
  // Search printed identifiers separately from descriptive text. Prefer the
  // longest complete code, then a prefix. Keep the other words as filters.
  const prefixes=new Set(reservedPrefixes);
  let longest=0;
  for(const key of byNumber.keys()){
    longest=Math.max(longest,key.length);
    for(let n=4;n<key.length;n++)if(/\d/.test(key.slice(0,n)))prefixes.add(key.slice(0,n));
  }
  function splitCode(tokens){
    const pieces=tokens.map(normalize);
    let number="",start=0,end=0,score=0;
    for(let i=0;i<pieces.length;i++){
      let key="";
      for(let j=i;j<pieces.length;j++){
        key+=pieces[j];
        if(key.length>longest)break;
        // Some breakpoints are also number prefixes. Keep the bare prefix
        // and every complete number, even a complete split number.
        if(j===i&&prefixes.has(key)&&!byNumber.has(key)&&qualifiers.has(tokens[i])&&
          ["through","from","chassis"].includes(tokens[i-1]))continue;
        // A complete number outranks even the longest prefix.
        const weight=byNumber.has(key)?longest+key.length:prefixes.has(key)?key.length:0;
        if(weight>score){number=key;start=i;end=j+1;score=weight;}
      }
    }
    return {number,words:[...tokens.slice(0,start),...tokens.slice(end)]};
  }
  function search(query){
    // Only spaces around the slash may vary. Do not strip punctuation from a device ID.
    const monitorQuery=query.includes("/")&&query.trim().replace(/\s*\/\s*/g,"/")===batteryMonitorId;
    const fuseBoxQuery=/^\s*(?:15\s*\/\s*42|bfb)\s*$/i.test(query);
    const tokens=canonical(query).split(" ");
    // A plus between two option codes is a conjunction, never part of a number.
    const {number,words}=splitCode(query.includes("+")?tokens.flatMap(token=>{
      const parts=token.split("+");
      return parts.every(w=>qualifiers.has(w))?parts:[token];
    }):tokens);
    const abs=words.includes("abs");
    // The first direction names a rail or a switch. A following side
    // still selects the seat or door, including raw L/R and displayed labels.
    const local=words.findIndex((w,i)=>(w==="left"||w==="right")&&
      ((words[i+1]==="glide"&&["inner","outer"].includes(words[i-1]))||
       (words[i+1]==="key"&&words[i-1]==="mirror")));
    const filtered=words.some(w=>qualifiers.has(w));
    if(abs||local>=0||filtered)for(const [i,w] of words.entries()){
      if((abs||filtered)&&w==="sensors")words[i]="sensor";
      if(w==="l"||w==="r")words[i]=w==="l"?"left":"right";
    }
    const phrase=words.join(" ");
    const exact=byNumber.get(number);
    const hasCode=ref=>keys(ref).some(key=>exact?key===number:key.startsWith(number));
    // Preserve literal catalogue titles ("VP0A or VP07"). A conjunction
    // must instead describe one branch, including the selected number.
    const choices=filtered?new Map():null;
    if(choices)for(const [group,rows] of branches){
      const name=names.get(group);
      if(name===phrase||words.includes("or")&&name?.endsWith(" "+phrase))continue;
      const choice=rows.find(({ref,terms,title})=>(!number||hasCode(ref))&&words.every(w=>
        qualifiers.has(w)||w==="from"||w==="through"?terms.includes(w):
        w==="+"||w==="and"||!title||title.split(" ").includes(w)));
      choices.set(group,choice);
    }
    const matches=(group,text,side,name)=>{
      if(monitorQuery)return monitors.has(group);
      if(number&&!(exact?exact.has(group):group?.references.some(hasCode))){
        // "Board for <module>" is a title, not an alias for the board.
        // A module number alone must still find only the module.
        if(!group?.name||!words.includes("board")||!text.endsWith("board for "+number))return false;
      }
      if(words.includes("a")&&words.includes("pillar")&&!text.includes("a pillar"))return false;
      const choice=choices?.get(group);
      if(!choice&&choices?.has(group))return false;
      const evidence=choice?undefined:evidenceText.get(group);
      return words.every((w,i)=>{
        if((w==="bms"||w==="(bms)")&&monitors.has(group))return true;
        if(batteryGroundCable&&group===batteryGroundCable){
          // Extra digits or a side must not match a substring of "12 V" or "cable".
          if(number&&/^(?:\d+|l|r)$/.test(w))return false;
          if(w==="negative"||w==="earth"||w==="lead")return true;
        }
        if(choice&&(choice.title||choice.terms.includes(w)||w==="+"||w==="and"))return true;
        if(i===local){
          const end=local+2,hand=words[end]==="left"||words[end]==="right";
          return name?.includes(words.slice(local,hand?end+1:end).join(" "));
        }
        // Keep ABS harness titles separate from absorbers and source descriptions.
        if(w==="abs")return text.split(" ").includes(w);
        // A shared listing may mention both hands. "Upright" is not a side.
        if(w==="left"||w==="right")return side?side===w:text.split(" ").includes(w);
        // In Plinth L/R and the pan title, the other hand can occur inside a word.
        if((w==="l"||w==="r")&&side&&(number||words.length>1)&&
           (seatPan.test(group?.ids?.[0])||exact&&sideByCode.test(group?.ids?.[0])))return side[0]===w;
        // A partial number in a citation must not match a different code.
        return text.includes(w)||(!/\d/.test(w)&&evidence?.includes(w));
      });
    };
    // Most exact searches need to inspect only the evidence group(s)
    // for this code. A full title may also refer to another product.
    const separate=items=>{
      if(fuseBoxQuery)return items===catalogue.standalone&&batteryFuseBox?[batteryFuseBox]:[];
      if(!query)return items;
      if(exact&&!words.length)return [...exact].filter(g=>g.name&&kitSet.has(g)===(items===catalogue.kits));
      return items.filter(g=>matches(g,names.get(g)));
    };
    return {
      accepts:r=>!fuseBoxQuery&&matches(byId.get(r.component_id),abs?absTitles.get(r.component_id)||"":r.index,r.searchSide,r.searchName),
      rank:r=>{
        let score=rank(abs?absTitles.get(r.component_id)||"":r.searchName,phrase,words);
        for(const alias of r.searchAliases||[])score=Math.min(score,rank(alias,phrase,words));
        return score;
      },
      assemblyRank:g=>rank(g.items[0].searchAssembly,phrase,words),
      matchingReference:group=>choices?.get(group)?.ref||(number&&group.references.find(hasCode))||primary.get(group),
      kits:separate(catalogue.kits),
      standalone:separate(catalogue.standalone)
    };
  }
  // Count installed model IDs once, regardless of how many codes a part has.
  // A shared number may identify several IDs. Kits and standalone references have no component ID.
  function partition(records,match){
    const lists={all:records,known:[],candidate:[],possible:[],unknown:[],kits:catalogue.kits,standalone:catalogue.standalone};
    for(const r of records){
      const group=byId.get(r.component_id);
      const ref=group&&match?.matchingReference(group);
      const level=ref&&["oe","manufacturer"].includes(ref.type)?ref.status:status(group);
      lists[level].push(r);
    }
    return lists;
  }
  return {byId,search,partition,batteryFuseBox,batteryGroundCable,isBatteryMonitor:group=>monitors.has(group)};
}

/** @param {Evidence|undefined} group */
export function status(group){
  if(!group)return "unknown";
  const codes=group.references.filter(r=>["oe","manufacturer"].includes(r.type));
  return ["known","candidate","possible"].find(key=>codes.some(r=>r.status===key))||"unknown";
}

// The live catalogue is independent of geometry and the archived downloads.
// One row per reference, including an explicit row for each unidentified ID.
export function referenceCSV(records,index,wheel){
  const rows=[["scope","component_id","name","wheel","oe_manufacturer_status","number_type","number","aliases","reference_status","applicability","sources","fit_verified"]];
  function add(scope,id,name,group){
    for(const ref of group?.references||[null]){
      rows.push([scope,id,name,wheel,status(group),ref?.type,ref?.number,ref?.aliases?.join(" | "),
        ref?.status,group?.applicability,ref?.sources.map(k=>sources[k][1]).join(" | "),false]);
    }
  }
  for(const r of records)add("component",r.component_id,r.component,index.byId.get(r.component_id));
  for(const kit of catalogue.kits)add(kit.service?"service kit":"optional kit","",kit.name,kit);
  for(const item of catalogue.standalone)add("reference only","",item.name,item);
  const quote=x=>'"'+String(x??"").replaceAll('"','""')+'"';
  return rows.map(row=>row.map(quote).join(",")).join("\r\n")+"\r\n";
}
