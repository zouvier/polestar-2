import catalogue from "../config/part-numbers.json" with {type:"json"};

/** @typedef {{type:"oe"|"manufacturer"|"eurocode"|"supplier", number:string,
 * aliases?:string[], status:"known"|"candidate", sources:string[]}} Reference
 * @typedef {{applicability:string, references:Reference[]}} Evidence
 * @typedef {Evidence & {ids:string[], wheel?:string, name?:never}} ComponentGroup
 * @typedef {Evidence & {name:string, ids?:never, wheel?:never}} AccessoryKit
 */
export const typeName={oe:"OE reference",manufacturer:"Manufacturer",eurocode:"Eurocode",supplier:"Supplier ID"};
export const statusName={known:"Documented",candidate:"Candidate / variant",unknown:"Not identified"};
export const sources=catalogue.sources;
export const normalize=value=>value.toUpperCase().replace(/[\s.\u2010-\u2015-]/gu,"");
const keys=ref=>[ref.number,...ref.aliases||[]].map(normalize);
const entries=/** @type {(ComponentGroup|AccessoryKit)[]} */([...catalogue.components,...catalogue.kits]);

// Validate before building the viewer. Multiple components may share a number,
// but a component has just one evidence group within a wheel configuration.
export function validateReferences(layers){
  for(const group of entries){
    if(!group.applicability||!group.references.length)throw Error("Missing reference evidence");
    for(const ref of group.references){
      if(!Object.hasOwn(typeName,ref.type)||!["known","candidate"].includes(ref.status)||
         !ref.sources.length||ref.sources.some(k=>!sources[k]?.[1]?.startsWith("https://"))||
         !keys(ref).every(n=>/^[A-Z0-9]+$/.test(n)))throw Error("Invalid reference "+ref.number);
    }
  }
  for(const kit of catalogue.kits)if(!kit.name||kit.ids||kit.wheel)throw Error("A kit cannot identify individual parts");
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
      [typeName[ref.type],...ref.sources.map(key=>sources[key][0])]).join(" ").toLowerCase());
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
    const words=query.trim().toLowerCase().replace(/\bwindshield\b/g,"windscreen").split(/\s+/);
    const exact=byNumber.get(normalize(query));
    const matches=(group,text)=>exact?exact.has(group):words.every(w=>text.includes(w)||evidenceText.get(group)?.includes(w));
    return {
      accepts:r=>matches(byId.get(r.component_id),r.index),
      kits:catalogue.kits.filter(g=>matches(g,g.name.toLowerCase()))
    };
  }
  // Count installed model IDs once, regardless of how many codes a part has.
  // A shared number may identify several IDs. Kits have no component ID.
  function partition(records){
    const lists={all:records,known:[],candidate:[],unknown:[],kits:catalogue.kits};
    for(const r of records)lists[status(byId.get(r.component_id))].push(r);
    return lists;
  }
  return {byId,search,partition};
}

/** @param {Evidence|undefined} group */
export function status(group){
  if(!group)return "unknown";
  const codes=group.references.filter(r=>["oe","manufacturer"].includes(r.type));
  return codes.some(r=>r.status==="known")?"known":codes.length?"candidate":"unknown";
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
  for(const kit of catalogue.kits)add("optional kit","",kit.name,kit);
  const quote=x=>'"'+String(x??"").replaceAll('"','""')+'"';
  return rows.map(row=>row.map(quote).join(",")).join("\r\n")+"\r\n";
}
