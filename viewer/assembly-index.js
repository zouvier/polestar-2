import tables from "../config/assemblies.json" with {type:"json"};
import {normalize,references,sources} from "./part-numbers.js";

// A position belongs to one drawing. A number can recur on different drawings
// or under several positions on one. None of these imply a component match.
export const systems=[...new Set(tables.map(t=>t.system))];
export const assemblyCount=tables.length;
export const sourceLink=sheet=>"https://sweden-parts.pl/schemat/"+sheet;
export const relations={
  assembly:"Related 3D parts",location:"Nearby 3D parts",
  variant:"Different configuration",absent:"No 3D location"
};
const words=value=>value.toLowerCase()
  .replace(/\b(wiring|cable|loom|harness)(?:es|s)?\b/g,"wire")
  .replace(/\bbonnet\b/g,"hood").replace(/\btyres?\b/g,"tire")
  .replace(/\bcentre\b/g,"center").replace(/\bwindscreen\b/g,"windshield")
  .replace(/\b(tailgate|liftgate)\b/g,"liftback")
  .replace(/\b([a-z]{3,})s\b/g,"$1").replace(/[^a-z0-9]+/g," ").trim();
function index(t){
  const numbers=new Set(Object.values(t.positions).flat());
  return {table:t,numbers,terms:words(t.name+" "+t.system)};
}

// Build the reverse index on first use. Catalogue numbers remain strings,
// including the printed VOLVO- prefix on one of the drawing entries.
let entries,byNumber,byPart;
function prepare(){
  if(entries)return;
  entries=tables.map(index);byNumber=new Map();byPart=new Map();
  for(const entry of entries){
    for(const value of entry.numbers){
      const key=normalize(value);
      for(const token of new Set([key,key.replace(/^VOLVO/,"")])){
        if(!byNumber.has(token))byNumber.set(token,new Set());
        byNumber.get(token).add(entry);
      }
    }
    for(const id of entry.table.near){
      if(!byPart.has(id))byPart.set(id,[]);
      byPart.get(id).push(entry);
    }
  }
}
export function relatedAssemblies(id){prepare();return byPart.get(id)||[];}

// Read the same own, enumerable data keys that the validator checks.
function ownField(obj,key){
  const d=obj&&Object.getOwnPropertyDescriptor(obj,key);
  return d?.enumerable?d.value:undefined;
}
function isRecord(obj){
  if(!obj||typeof obj!=="object"||![Object.prototype,null].includes(Object.getPrototypeOf(obj)))return false;
  const keys=Object.keys(obj);
  return keys.length>0&&keys.length===Reflect.ownKeys(obj).length&&keys.every(k=>ownField(obj,k)!==undefined);
}
function uniqueList(items,valid){
  if(!Array.isArray(items)||Object.getPrototypeOf(items)!==Array.prototype||
     Reflect.ownKeys(items).length!==items.length+1)return false;
  for(let i=0;i<items.length;i++)if(!valid(ownField(items,i)))return false;
  return new Set(items).size===items.length;
}
const isString=value=>typeof value==="string";
function targetsAt(table,pos,value){
  const targets=ownField(table,"targets");
  const numbers=isRecord(targets)&&ownField(targets,pos);
  return isRecord(numbers)?ownField(numbers,value):undefined;
}

// A different configuration can corroborate an exact documented number.
// It cannot introduce a part, or inherit the targets of another drawing.
function claims(ref,urls){
  const codes=new Set([ref.number,...ref.aliases||[]].map(normalize)),out=[];
  for(const entry of new Set(ref.sources.map(key=>urls.get(sources[key][1])))){
    if(!entry)continue;
    const {table}=entry;
    if(table.relation==="absent")continue;
    for(const [position,list] of Object.entries(table.positions)){
      for(const value of list){
        if(!codes.has(normalize(value)))continue;
        if(table.relation==="variant"&&(ref.status!=="known"||ref.number!==value))continue;
        const repeat=ownField(table,"shared"),positions=isRecord(repeat)&&ownField(repeat,value);
        const shared=uniqueList(positions,isString)&&positions.includes(position);
        const ids=targetsAt(table,position,value);
        // Only a missing scope may default to one unambiguous assembly.
        // An empty or malformed list never authorizes a fallback.
        const targets=ids===undefined?undefined:new Set(uniqueList(ids,isString)?ids:[]);
        out.push({entry,position,value,shared,targets});
      }
    }
  }
  return out;
}
const needsTargets=(rows,row)=>rows.length>1||row.shared||row.entry.table.relation!=="assembly";

// Destinations are disjoint by default. A shared ID must be approved at
// every participating position for this same printed number and citation.
function placements(rows,id){
  const selected=rows.filter(row=>row.targets?row.targets.has(id):!needsTargets(rows,row));
  return selected.filter(row=>{
    const peers=selected.filter(other=>other!==row&&other.value===row.value);
    const variant=row.entry.table.relation==="variant";
    if(!peers.length)return !row.shared&&!variant;
    return row.shared&&peers.every(other=>other.shared)&&
      (!variant||peers.some(other=>other.entry.table.relation==="assembly"));
  });
}
const bySource=()=>new Map(entries.map(e=>[sourceLink(e.table.sheet),e]));

// Keep the sheet-level union for older callers. Direct buttons and reverse
// highlights both use the same qualified position, code and component ID.
export function drawingReferences(byId){
  let matches,reverse;
  function build(){
    if(matches)return;
    prepare();
    const urls=bySource(),cached=new Map();
    matches=new Map();reverse=new Map();
    for(const [id,group] of byId){
      const hits=new Map();
      for(const ref of group.references){
        if(!cached.has(ref))cached.set(ref,claims(ref,urls));
        for(const {entry,position,value} of placements(cached.get(ref),id)){
          const {table}=entry;
          if(!matches.has(table))matches.set(table,new Map());
          const sheet=matches.get(table);
          if(!sheet.has(value))sheet.set(value,{all:new Map(),at:new Map()});
          const {all,at}=sheet.get(value);
          if(!at.has(position))at.set(position,new Map());
          at.get(position).set(id,ref.status);
          all.set(id,ref.status);
          if(!hits.has(entry))hits.set(entry,{...entry,hit:new Set(),positionHits:new Map()});
          const {hit,positionHits}=hits.get(entry);
          hit.add(value);
          if(!positionHits.has(position))positionHits.set(position,new Set());
          positionHits.get(position).add(value);
        }
      }
      if(hits.size)reverse.set(id,[
        ...hits.values(),...relatedAssemblies(id).filter(entry=>!hits.has(entry))
      ]);
    }
  }
  return {
    links(table,value,position){
      build();
      const result=matches.get(table)?.get(value);
      return position===undefined?result?.all:result?.at.get(String(position));
    },
    related(id){build();return reverse.get(id)||relatedAssemblies(id);}
  };
}

// An empty list deliberately withholds a citation from direct navigation.
// Validate with the stock evidence, independent of the active wheel package.
function validateTargets(ids){
  prepare();
  const urls=bySource(),stock=references("factory20").byId,eligible=new Map();
  const key=(table,pos,value)=>[table.sheet,pos,value].join("/");
  for(const group of new Set(stock.values())){
    for(const ref of group.references){
      const rows=claims(ref,urls);
      for(const row of rows){
        const {entry:{table},position,value,targets}=row;
        if(targets===undefined){
          if(needsTargets(rows,row))throw Error("Missing diagram targets for "+table.name+" "+position+" "+value);
          continue;
        }
        const k=key(table,position,value);
        if(!eligible.has(k))eligible.set(k,new Set());
      }
      for(const id of group.ids){
        for(const {entry:{table},position,value,targets} of placements(rows,id)){
          if(targets)eligible.get(key(table,position,value)).add(id);
        }
      }
    }
  }
  for(const table of tables){
    const invalid=()=>{throw Error("Invalid diagram targets for "+table.name);};
    const targets=ownField(table,"targets"),shared=ownField(table,"shared");
    if(targets!==undefined){
      if(!isRecord(targets))invalid();
      for(const [pos,numbers] of Object.entries(targets)){
        if(!isRecord(numbers))invalid();
        for(const [value,list] of Object.entries(numbers)){
          const valid=eligible.get(key(table,pos,value));
          if(!valid||!uniqueList(list,id=>ids.has(id)&&valid.has(id)))
            throw Error("Invalid diagram targets for "+table.name+" "+pos+" "+value);
        }
      }
    }
    if(shared!==undefined){
      if(!isRecord(shared))invalid();
      for(const [value,positions] of Object.entries(shared)){
        if(!uniqueList(positions,p=>isString(p)&&targetsAt(table,p,value)?.length)||!positions.length)invalid();
      }
    }
  }
}

export function findAssemblies(query="",system=""){
  prepare();
  const text=query.trim();
  const code=normalize(text);
  const number=/^(?:VOLVO)?\d{4,}$/.test(code);
  const exact=number&&byNumber.has(code);
  const terms=words(text).split(" ");
  const matches=[];
  const pool=exact?byNumber.get(code):entries;
  for(const entry of pool){
    const {table,numbers}=entry;
    if(system&&system!==table.system)continue;
    let hit;
    if(number){
      hit=new Set();
      for(const value of numbers){
        const key=normalize(value);
        if(exact?key===code||key.replace(/^VOLVO/,"")===code:key.includes(code))hit.add(value);
      }
      if(!hit.size)continue;
    }else if(text&&(!terms[0]||!terms.every(term=>entry.terms.includes(term))))continue;
    matches.push({table,numbers,hit});
  }
  return matches;
}

// Validate drawing links against the stock model. A different wheel package
// can omit a stock rim. Never redirect a missing ID to another component.
export function validateAssemblies(layers,drawings){
  const ids=new Set([...layers.exterior,...layers.cabin,...layers.factory20].map(r=>r.component_id));
  const pages=new Set(drawings.map(d=>d.page));
  const keys=new Set();
  for(const t of tables){
    if(!isRecord(t)||!["sheet","name","note","system","relation"].every(k=>isString(ownField(t,k))&&t[k].trim())||
       !/^[a-z0-9-]+$/.test(t.sheet)||keys.has(t.sheet)||!Object.hasOwn(relations,t.relation)||
       !uniqueList(t.near,id=>ids.has(id))||
       (t.relation==="absent")!==(t.near.length===0)||!uniqueList(t.wiring,p=>pages.has(p)))
      throw Error("Invalid diagram links for "+t.name);
    keys.add(t.sheet);
    if(!isRecord(t.positions))throw Error("Missing positions for "+t.name);
    for(const [pos,values] of Object.entries(t.positions)){
      if(!/^\d+$/.test(pos)||!uniqueList(values,v=>isString(v)&&/^(VOLVO-)?\d{5,8}$/.test(v))||!values.length)
        throw Error("Invalid position "+pos+" for "+t.name);
    }
  }
  validateTargets(ids);
}
