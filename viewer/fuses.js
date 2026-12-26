import data from "../config/fuses.json" with {type:"json"};

// A slot number is unique only within its box. Systems and model examples are
// browsing aids. Only the manual labels, ratings and limitations are technical data.
export const fuseKey=r=>r.box+":"+r.slot;
export const fuses=data.positions;
export const systems={
  access:"Doors & cargo",climate:"Climate & cooling",drive:"Drive & charging",glass:"Glass & wipers",
  lighting:"Lights",media:"Displays & audio",power:"Power & ports",safety:"Safety & sensors",seats:"Seats & steering"
};
const enclosure=r=>data.enclosures[r.box];
export const unassigned=Object.entries(data.enclosures).flatMap(([box,entry])=>
  Object.entries(entry.unassigned).flatMap(([type,slots])=>slots.map(slot=>({box,slot,type}))));

export function validateFuses(layers,positions=fuses,blank=unassigned){
  const ids=new Set([...layers.cabin,...layers.exterior].map(r=>r.component_id));
  const seen=new Set();
  for(const r of [...positions,...blank]){
    const key=fuseKey(r),box=enclosure(r);
    if(!/^https:\/\/www\.polestar\.com\/us\/manual\/polestar-2\/2024\/article\/[a-f0-9]{32}\/$/.test(box?.source)||
       !Number.isInteger(r.slot)||r.slot<1||seen.has(key)||!["Micro","MCase","MCase (slotted)"].includes(r.type))
      throw Error("Invalid fuse position "+key);
    seen.add(key);
  }
  for(const r of positions){
    if(!Object.hasOwn(systems,r.system)||!r.function?.trim()||
       !Number.isFinite(r.amps)||r.amps<=0||!Array.isArray(r.examples)||
       (r.optional!==undefined&&r.optional!==true)||(r.variant!==undefined&&!r.variant.trim())||
       new Set(r.examples).size!==r.examples.length||r.examples.some(id=>!ids.has(id)))
      throw Error("Invalid fuse reference "+fuseKey(r));
  }
}

const words=s=>s.toLowerCase().replace(/\bcentre\b/g,"center").replace(/\bfuse(?:s|[ -]?box)\b/g,"fuse")
  .replace(/\btrunk\b/g,"cargo").replace(/\bsocket\b/g,"outlet").replace(/\bglove[ -]?box\b/g,"glove compartment")
  .replace(/\brear (lights?|lamps?)\b/g,"rear lighting").replace(/\bthe\b/g," ")
  .replace(/\bon[ -]board\b/g,"onboard").replace(/\b(?:headlamps?|headlights)\b/g,"headlight")
  .replace(/\b(?:wipers|washers|seats|modules|sensors|controllers|coils|doors)\b/g,w=>w.slice(0,-1))
  .replace(/\btailgate window\b/g,"rear window").replace(/\b(?:liftback|hatch)\b/g,"tailgate").replace(/\bbonnet\b/g,"hood")
  .replace(/\bwindscreen\b/g,"windshield").replace(/\b(?:inverter|converter)\b/g,"converter")
  .replace(/\b(?:control module|controller)\b/g,"controller").replace(/\b(?:traction|high[ -]voltage)\b/g,"hv")
  .replace(/\b(?:obd[ -]?(?:ii|2))\b/g,"obd").replace(/\b(?:a\/c|ac)\b/g,"ac")
  .replace(/\b(?:12[ -]?volt|12[ -]?v)\b/g,"12v").replace(/\b(\d+(?:\.\d+)?)\s*(?:a|amps?)\b/g,"$1a")
  .replace(/\busb[ -]?c\b/g,"usb").replace(/\b(?:f|slot|position|fuse)[- ]?0*(\d+)\b/g,"fuse $1")
  .split(/[\s:#°,()/-]+/).filter(Boolean);

export function auxiliaryMatch(query){
  const terms=words(query);
  if(!terms.some(w=>["h6","agm","70ah","760a"].includes(w))&&
     !(terms.includes("battery")&&terms.some(w=>["12v","auxiliary","aux","low"].includes(w))))return false;
  const tokens=words("aux auxiliary battery 12v H6 AGM low voltage 70Ah 70 Ah 760A CCA EN");
  return terms.every(w=>tokens.includes(w));
}

export const isOverview=query=>/^(electrical|12v)$/i.test(words(query).join(" "));
const direct=terms=>terms.some(w=>["fuse","slot","position","12v","micro","mcase","obd","blis","srs","tcam","ows","obc","asdm"].includes(w)||/^\d+(\.\d+)?a$/.test(w))||
  (terms.some(w=>["hood","glove"].includes(w))&&terms.some(w=>/^\d+$/.test(w)));
const descriptive=terms=>terms.length>1&&terms.some(w=>["usb","outlet","lighting","charging","display","headlight","wiper","washer","relay","controller","module","radar","heated","key","sensor","camera","pump","blower","amplifier","converter","instrument","siren","power","tensioner","keypad","shifter","charger","spot","gear","tailgate"].includes(w));
const index=fuses.map(r=>[r,words(["12V fuse slot position",enclosure(r).label,r.slot,r.function,r.amps+"A",r.type,
  r.optional?"optional":"",r.variant||"",r.type.startsWith("MCase")?"workshop":""].join(" "))]);

export function searchFuses(query){
  const terms=words(query);
  if(isOverview(query))return fuses;
  // Don't bury broad part searches, OE numbers or the auxiliary battery.
  if(auxiliaryMatch(query)||(!direct(terms)&&!descriptive(terms)))return [];
  return index.filter(([,tokens])=>terms.every(w=>tokens.includes(w))).map(([r])=>r);
}

// Dashes in the manual aren't evidence of a usable circuit, a rating or a spare.
export function unassignedMatches(query){
  const terms=words(query);
  if(!terms.some(w=>/^\d+$/.test(w))||!terms.some(w=>["fuse","slot","position","glove","hood"].includes(w)))return [];
  return unassigned.filter(r=>{
    const tokens=words("12V fuse slot position "+enclosure(r).label+" "+r.slot+" "+r.type);
    return terms.every(w=>tokens.includes(w));
  });
}

function manual(r,node,label){
  const a=node("a",label+" ↗");
  a.href=enclosure(r).source;a.target="_blank";a.rel="noopener noreferrer";
  return a;
}
export function blankRows(rows,node){
  const box=node("div",undefined,"fuseRows");
  for(const r of rows)box.append(manual(r,node,enclosure(r).label+" · Slot "+r.slot+" · "+r.type));
  box.append(node("small","No function or rating listed. Availability unknown."));
  return box;
}
export function fuseRows(rows,node,examples){
  const box=node("div",undefined,"fuseRows");
  box.append(node("small","Polestar 2 · US 2024 · 12 V fuses"));
  for(const r of rows){
    const item=node("div"),source=manual(r,node,enclosure(r).label+" · Slot "+r.slot);
    item.dataset.fuse=fuseKey(r);
    item.append(node("strong",r.function),node("span",r.amps+" A · "+r.type),source);
    if(r.optional)item.append(node("small","Optional · Installation unconfirmed"));
    if(r.variant)item.append(node("small",r.variant+" · Installation unconfirmed"));
    if(r.type.startsWith("MCase"))item.append(node("small","Workshop replacement only"));
    if(examples&&r.examples.length)examples(item,r);
    box.append(item);
  }
  box.append(node("small","Equipment varies. Installation and circuit connections are unverified. For reference only."));
  return box;
}
