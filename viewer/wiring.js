import drawings from "../config/wiring.json" with {type:"json"};
import links from "../config/fuse-links.json" with {type:"json"};
import catalogue from "../config/part-numbers.json" with {type:"json"};
import {displayName} from "./categories.js";
import {fuseKey,fuses} from "./fuses.js";
import {normalize} from "./part-numbers.js";

const journal="https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf";
export const pdfPage=page=>journal+"#page="+page;
export const fuseLink=key=>links.find(link=>link.part===key);
export const relatedDrawings=id=>drawings.filter(sheet=>sheet.parts.includes(id));

// Browsing groups can overlap. Physical PDF pages are the only page keys.
// Printed sheet numbers have gaps and reversals, so never infer an offset.
const systems={
  "12 V fuses":[5,7],
  "Audio, displays & USB":[34,94,117,118,120,121],
  "Brakes & steering":[17,26,36,67,68,69,107,129],
  "Climate & cooling":[40,87,101,102,143],
  "Doors, locks & mirrors":[19,98,108,109,110,111,112,113,114,116],
  "Drive & charging":[15,17,23,24,26,30,39,48,51,54,55,80,90],
  "Glass & wipers":[113,114,131,132],
  "Lighting":[18,38,126,127,129,134,135,136,137],
  "Networks":[17,18,19,23,24,25,26,30,34,36,37,38,39,40],
  "Safety & parking":[25,37,72,73,95,98,99],
  "Seats & comfort":[40,104,105,107,139,144]
};
export const subsystems=Object.keys(systems);
const distribution=[
  {page:5,printed:"4/146",title:"Glove box fuses",box:"glove",id:"CJB 15/50"},
  {page:7,printed:"6/146",title:"Under-hood fuses",box:"hood",id:"EJB 15/49"}
];
export const drawingCount=drawings.length+distribution.length;

const terms=text=>text.toLowerCase().replace(/\bcentre\b/g,"center").replace(/\bwindscreen\b/g,"windshield")
  .replace(/\bon[ -]board\b/g,"onboard")
  .replace(/\bheadlights?\b/g,"headlamp").replace(/\b(?:hatch|liftback|tailgate)\b/g,"liftgate")
  .replace(/\b12[ -]?v\b/g,"12v").replace(/\bglovebox\b/g,"glove box")
  .replace(/\busb[ -]?c\b/g,"usb").replace(/\bglove compartment\b/g,"glove box")
  .replace(/\b(?:fuses|lights|lamps|seats|doors|sensors|motors|inverters|switches|cameras|speakers|mirrors|modules|windows|controllers|fans)\b/g,w=>w==="switches"?"switch":w.slice(0,-1))
  .match(/[a-z0-9_]+(?:\/\d+(?:\.\d+)?)?/g)||[];

// The same bulletin also lists the HLCM. Select only the standalone OBC
// pair in the reviewed scope. The rest of each note is descriptive prose.
function chargerEvidence(){
  const title="Onboard charger (OBC)",source=catalogue.sources.obc24;
  const scope="US and Canada MY24 type 534, structure weeks 202317–202417.";
  if(!Array.isArray(source)||!source[0]||!source[1]?.startsWith("https://"))return;
  function one(name,type){
    const groups=catalogue.standalone.filter(g=>g.name===name);
    const [g]=groups;
    if(groups.length!==1||g.ids||g.wheel||g.variant||g.service||
       !g.applicability?.startsWith(scope)||!Array.isArray(g.references)||g.references.length!==1)return;
    const [ref]=g.references;
    if(ref?.type!==type||ref.status!=="known"||ref.aliases?.length||ref.variant||
       typeof ref.number!=="string"||!/^[1-9]\d{7}$/.test(ref.number)||
       !Array.isArray(ref.sources)||ref.sources.length!==1||ref.sources[0]!=="obc24")return;
    return g;
  }
  const unit=one(title,"oe"),board=one(title+" circuit board","hardware");
  if(!unit||!board)return;
  const refs=[unit.references[0],board.references[0]],codes=refs.map(r=>r.number);
  if(codes[0]===codes[1])return;
  // An alias elsewhere in Parts also makes the number ambiguous.
  const conflict=g=>g.references.some(r=>[r.number,...r.aliases||[]].some(n=>codes.includes(normalize(n))));
  if(catalogue.standalone.some(g=>g!==unit&&g!==board&&conflict(g))||
     catalogue.kits.some(conflict)||catalogue.components.some(conflict))return;
  return {refs,scope,source};
}

// Build only on first use, from the active model's display names. Match each
// reference independently, so a device never inherits its neighbour's 3D keys.
export function wiringIndex(records){
  const evidence=chargerEvidence();
  function deviceIndex(device){
    const names=device.parts.flatMap(key=>[key,displayName(records.get(key)?.component||"")]);
    return {...device,words:terms([device.id,device.label,...names].join(" "))};
  }
  function fuseIndex(r){
    const link=fuseLink(fuseKey(r)),short=link.id.split("_")[0];
    const box=r.box==="glove"?"glove box":"under hood";
    const words=terms([link.id,short,short.replace("F0","F"),box,"slot fuse 12v",r.slot,r.function,r.variant||""].join(" "));
    return {id:link.id,label:r.function,fuse:r,words};
  }
  const pages=[...distribution,...drawings].map(sheet=>{
    const devices=sheet.box?fuses.filter(r=>r.box===sheet.box&&fuseLink(fuseKey(r))?.page===sheet.page).map(fuseIndex):
      sheet.devices.map(deviceIndex);
    if([30,48,54].includes(sheet.page)){
      const rows=devices.filter(d=>d.id==="4/238"),[charger]=rows;
      if(rows.length===1&&charger.label==="Onboard charger"&&charger.relationship==="context"&&!charger.parts.length){
        charger.words.push("obc");
        if(evidence)charger.obc=evidence;
      }
    }
    return {...sheet,devices,heading:terms(sheet.title+" "+(sheet.id||"")),notes:terms(sheet.note||"")};
  });
  return function find(query="",system=""){
    // Validate before Parts normalization can erase unsafe whitespace or
    // repeated punctuation. Only one dot or dash may separate two digits.
    const code=/^ *\d(?:[ \u00a0]*(?:[.\u2010-\u2015-][ \u00a0]*)?\d){7} *$/u.test(query)?normalize(query):"";
    const q=query.trim().toLowerCase();
    const page=q.match(/^(?:pdf\s*)?(?:page|p\.?)?\s*#?\s*(\d+)$/);
    const printed=q.match(/^sheet\s*(\d+)(?:\/146)?$/);
    const words=terms(q.replace(/\s*\/\s*/g,"/"));
    // Tokenization must not discard a malformed variant suffix on this ID.
    if(words.length===1&&words[0]==="4/238"&&query.replaceAll(" ","")!==words[0])return [];
    // A fuse overview lists manual slots. A battery fuse box is a separate device.
    const fuseOverview=words.includes("fuse")&&words.every(w=>w==="fuse"||w==="12v");
    const matches=(tokens,w)=>tokens.some(token=>token===w||(/^[a-z]{3,}$/.test(w)&&token.startsWith(w)));
    const results=[];
    for(const sheet of pages){
      if(system&&!systems[system]?.includes(sheet.page))continue;
      if(fuseOverview&&!sheet.box)continue;
      if(code){
        const devices=sheet.devices.filter(d=>d.obc?.refs.some(ref=>ref.number===code));
        if(devices.length)results.push({...sheet,devices});
        continue;
      }
      if(!q||page||printed){
        if(!q||page&&sheet.page===Number(page[1])||printed&&sheet.printed===printed[1]+"/146")
          results.push(sheet);
        continue;
      }
      if(!words.length)continue;
      const exact=sheet.devices.filter(d=>d.parts?.includes(q));
      if(exact.length){results.push({...sheet,devices:exact});continue;}
      const devices=sheet.devices.filter(d=>words.every(w=>matches(d.words,w)));
      if(devices.length)results.push({...sheet,devices});
      else if(words.every(w=>matches(sheet.heading,w))||words.every(w=>matches(sheet.notes,w)))results.push(sheet);
    }
    return results;
  };
}
