import data from "../config/fuses.json" with {type:"json"};

// The manual identifies a position by enclosure and slot. Examples point to
// existing meshes for orientation only. They carry no electrical connectivity.
export const fuseKey=r=>r.box+":"+r.slot;
export const fuses=data.positions;
const enclosure=r=>data.enclosures[r.box];

export function validateFuses(layers,positions=fuses){
  const ids=new Set([...layers.cabin,...layers.exterior].map(r=>r.component_id));
  const seen=new Set();
  for(const r of positions){
    const key=fuseKey(r),box=enclosure(r);
    if(!box?.source?.startsWith("https://www.polestar.com/us/manual/polestar-2/2024/article/")||
       !Number.isInteger(r.slot)||r.slot<1||seen.has(key)||!r.function||!r.type||
       !Number.isFinite(r.amps)||r.amps<=0||!Array.isArray(r.examples)||
       r.examples.some(id=>!ids.has(id)))throw Error("Invalid fuse reference "+key);
    seen.add(key);
  }
}

const words=s=>s.toLowerCase().replace(/\bcentre\b/g,"center").replace(/\bfuses\b/g,"fuse")
  .replace(/\btrunk\b/g,"cargo").replace(/\bsocket\b/g,"outlet").replace(/\bglove ?box\b/g,"glove compartment")
  .replace(/\brear (lights?|lamps?)\b/g,"rear lighting").replace(/\bthe\b/g," ")
  .replace(/\b(\d+(?:\.\d+)?)\s+([av])\b/g,"$1$2").replace(/\busb-c\b/g,"usb")
  .split(/[\s:#-]+/).filter(Boolean);

export function searchFuses(query){
  const terms=words(query);
  // Leave bare numbers, short fragments and broad body searches to Parts.
  if(!terms.some(w=>["fuse","slot","position","12v","micro","glove"].includes(w)||/^\d+(\.\d+)?a$/.test(w))&&
     !(terms.length>1&&terms.some(w=>["hood","usb","outlet","display","lighting","charging"].includes(w))))return [];
  return fuses.filter(r=>{
    const tokens=words(["12V fuse slot position",enclosure(r).label,r.slot,r.function,r.amps+"A",r.type,
      r.optional?"optional":""].join(" "));
    return terms.every(w=>tokens.includes(w));
  });
}

export function fuseRows(rows,node){
  const box=node("div",undefined,"fuseRows");
  box.append(node("small","Polestar 2 · US 2024 · Selected 12 V fuses"));
  for(const r of rows){
    const item=node("div"),source=node("a",enclosure(r).label+" · Slot "+r.slot+" ↗");
    source.href=enclosure(r).source;source.target="_blank";source.rel="noopener noreferrer";
    item.dataset.fuse=fuseKey(r);
    item.append(node("strong",r.function),node("span",r.amps+" A · "+r.type),source);
    if(r.optional)item.append(node("small","Optional · Installation unconfirmed"));
    box.append(item);
  }
  box.append(node("small","Equipment varies. Installation and circuit connections are unverified. For reference only."));
  return box;
}
