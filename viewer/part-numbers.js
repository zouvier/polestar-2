import catalogue from "../config/part-numbers.json" with {type:"json"};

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

export function indexPart(r,material){
  const sides=[r.component,r.assembly].map(n=>n.endsWith(" R")?"right":n.endsWith(" L")?"left":"");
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
  if(r.component==="Climate air filter")aliases.push("cabin filter");
  if(r.class==="Charging"||r.component==="Charge flap L")aliases.push("charge port");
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

const keys=ref=>[ref.number,...ref.aliases||[]].map(normalize);
const entries=/** @type {(ComponentGroup|SeparateReference)[]} */([...catalogue.components,...catalogue.kits,...catalogue.standalone]);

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

/** @param {string} wheel */
export function references(wheel){
  const byId=new Map(),byNumber=new Map(),evidenceText=new Map();
  for(const group of entries){
    if(group.wheel&&group.wheel!==wheel)continue;
    evidenceText.set(group,group.references.flatMap(ref=>
      [typeName[ref.type],...keys(ref),...ref.sources.map(key=>canonical(sources[key][0]))]).join(" ").toLowerCase());
    for(const id of group.ids||[]){
      if(byId.has(id))throw Error("Duplicate reference target "+id);
      byId.set(id,group);
    }
    for(const ref of group.references)for(const key of keys(ref)){
      if(!byNumber.has(key))byNumber.set(key,new Set());
      byNumber.get(key).add(group);
    }
  }
  function search(query){
    const phrase=canonical(query),words=phrase.split(" ");
    const side=words.find(w=>w==="left"||w==="right");
    const penalty=name=>side&&name.endsWith(side==="right"?" left":" right")?10:0;
    const number=normalize(query),exact=byNumber.get(number);
    const prefix=!exact&&number.length>=4&&/\d/.test(number);
    const digits=/^\d{4,}$/.test(number);
    const matches=(group,text)=>{
      if(exact)return exact.has(group);
      const evidence=evidenceText.get(group);
      if(prefix&&group?.references.some(r=>keys(r).some(key=>key.startsWith(number))))return true;
      // Don't turn a missing leading zero or an unrelated number in a citation
      // into a match. Printed identifiers and their prefixes take precedence.
      if(digits)return false;
      if(words.includes("a")&&words.includes("pillar")&&!text.includes("a pillar"))return false;
      return words.every(w=>text.includes(w)||(/^\d+$/.test(w)?
        evidence?.split(" ").includes(w):evidence?.includes(w)));
    };
    return {
      accepts:r=>matches(byId.get(r.component_id),r.index),
      rank:r=>{
        let score=rank(r.searchName,phrase,words);
        for(const alias of r.searchAliases||[])score=Math.min(score,rank(alias,phrase,words));
        return score+penalty(r.searchName);
      },
      assemblyRank:g=>{
        const name=g.items[0].searchAssembly;
        return rank(name,phrase,words)+penalty(name);
      },
      matchingReference:group=>group.references.find(r=>keys(r).includes(number))||
        group.references.find(r=>prefix&&keys(r).some(key=>key.startsWith(number)))||group.references[0],
      kits:catalogue.kits.filter(g=>matches(g,canonical(g.name))),
      standalone:catalogue.standalone.filter(g=>matches(g,canonical(g.name)))
    };
  }
  // Count installed model IDs once, regardless of how many codes a part has.
  // A shared number may identify several IDs. Kits and standalone references have no component ID.
  function partition(records){
    const lists={all:records,known:[],candidate:[],possible:[],unknown:[],kits:catalogue.kits,standalone:catalogue.standalone};
    for(const r of records)lists[status(byId.get(r.component_id))].push(r);
    return lists;
  }
  return {byId,search,partition};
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
