// Use the authored class as the filter and URL key. Labels only explain
// unfamiliar terms. Counts and examples always come from the active records.
const labels=new Map([
  ["Greenhouse","Windscreen & roof glass"],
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
