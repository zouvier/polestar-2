import tables from "../config/assemblies.json" with {type:"json"};
import {normalize,sources} from "./part-numbers.js";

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
// The source and the printed code must both agree. A shared part number on
// another drawing cannot assign a fastener to this location. Preserve each
// reference's confidence, even when the group has stronger evidence elsewhere.
export function drawingReferences(byId){
  let matches,reverse;
  function build(){
    if(matches)return;
    prepare();
    matches=new Map();reverse=new Map();
    const urls=new Map(entries.map(e=>[sourceLink(e.table.sheet),e]));
    for(const [id,group] of byId){
      const hits=new Map();
      for(const ref of group.references){
        const codes=new Set([ref.number,...ref.aliases||[]].map(normalize));
        for(const key of ref.sources){
          const entry=urls.get(sources[key][1]);
          if(!entry)continue;
          for(const value of entry.numbers){
            if(!codes.has(normalize(value)))continue;
            if(!matches.has(entry.table))matches.set(entry.table,new Map());
            const rows=matches.get(entry.table);
            if(!rows.has(value))rows.set(value,new Map());
            rows.get(value).set(id,ref.status);
            if(!hits.has(entry))hits.set(entry,new Set());
            hits.get(entry).add(value);
          }
        }
      }
      if(hits.size)reverse.set(id,[
        ...Array.from(hits,([entry,hit])=>({...entry,hit})),
        ...relatedAssemblies(id).filter(entry=>!hits.has(entry))
      ]);
    }
  }
  return {
    links(table,value){build();return matches.get(table)?.get(value);},
    related(id){build();return reverse.get(id)||relatedAssemblies(id);}
  };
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
    if(!/^[a-z0-9-]+$/.test(t.sheet)||keys.has(t.sheet)||!t.name||!t.note||!t.system||
       !Object.hasOwn(relations,t.relation)||(t.relation==="absent")!==(t.near.length===0)||
       new Set(t.near).size!==t.near.length||!t.near.every(id=>ids.has(id))||
       new Set(t.wiring).size!==t.wiring.length||!t.wiring.every(p=>pages.has(p)))
      throw Error("Invalid diagram links for "+t.name);
    keys.add(t.sheet);
    if(!Object.keys(t.positions).length)throw Error("Missing positions for "+t.name);
    for(const [pos,values] of Object.entries(t.positions)){
      if(!/^\d+$/.test(pos)||!values.length||new Set(values).size!==values.length||
         !values.every(v=>typeof v==="string"&&/^(VOLVO-)?\d{5,8}$/.test(v)))
        throw Error("Invalid position "+pos+" for "+t.name);
    }
  }
}
