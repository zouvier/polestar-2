import {assemblies,categories,displayName,examples,vehicleAreas} from "./categories.js";
import {batteryMonitorId,references,referenceCSV,sources,statusName,typeName} from "./part-numbers.js";
import {auxiliaryMatch,blankRows,fuses,fuseKey,isOverview,searchFuses,systems,unassigned,unassignedMatches} from "./fuses.js";
import {linkedFuses,wiringPanel} from "./wiring-panel.js";
import {assemblyPanel} from "./assembly-panel.js";
import {unitViews} from "./unit-views.js";
import {icon} from "./icons.js";

const count=n=>n.toLocaleString("en-US");
const statuses={all:"All parts",numbered:"Part numbers",possible:"Possible matches",known:"Documented",candidate:"Candidates",unknown:"Unidentified",separate:"Kits & units"};
const shortType={oe:"OE",manufacturer:"Manufacturer",supplier:"Supplier",hardware:"Hardware ID",eurocode:"Eurocode"};

// Keep evidence on the selected part, not under every copy of a shared number.
function evidence(box,group,node,warning){
  box.replaceChildren();
  if(!group){box.append(node("small","Part number · Not identified"));return;}
  // Consecutive identifiers with identical evidence can share one citation.
  // A new line still denotes a distinct identifier, never a printed alias.
  const entries=[];
  for(const ref of group.references){
    const prev=entries.at(-1);
    const code=[ref.number,...ref.aliases||[]].join(" / ");
    if(prev&&ref.type===prev.type&&ref.status===prev.status&&ref.sources.join()===prev.sources.join())prev.codes.push(code);
    else entries.push({...ref,codes:[code]});
  }
  for(const ref of entries){
    const line=node("div",undefined,"reference");
    line.append(node("small",typeName[ref.type]+" · "+statusName[ref.status]),...ref.codes.map(code=>node("code",code)));
    for(const key of ref.sources){
      const [label,url]=sources[key],link=node("a",label+" ↗");
      link.href=url;link.target="_blank";link.rel="noopener noreferrer";line.append(link);
    }
    box.append(line);
  }
  const note=node("small",group.applicability+" Exact fit unverified. Confirm with an authorized parts or service source.");
  if(warning){note.className="matchNote";warning.append(note);}
  else if(group.name)box.prepend(note);
  else box.append(note);
}

// This controller owns only the list. Browsing and filtering must never load
// geometry or change the scene. Selecting a record hands off to the inspector.
export function partBrowser({$,show,text,node,click,press,save,select,showUnit,inView,hidden,copyText}){
  const search=$("search"),category=$("category"),assembly=$("assembly"),scroll=$("scroll");
  const box=$("fuseBox"),system=$("fuseSystem");
  for(const [key,label] of Object.entries(systems))system.add(new Option(label,key));
  let records,wheel,numbers,sections,areas,groups,ids,area,views;
  let tab="areas",coverage="all",scope="both",scoped=false,expanded=false,previousItems;
  const focus=el=>{
    // Tapping a category must not raise a virtual keyboard over its results.
    if(el===search&&matchMedia("(pointer: coarse)").matches)return;
    el?.focus({preventScroll:true});
  };
  // Both finders share one Parts return point. Switching through a part
  // replaces the current finder without saving its scroll over the original.
  let finder;
  function enterFinder(origin,reset){
    if(finder)finder.reset();
    else{
      // Results has already restored the selected row for an inspector link.
      const row=document.activeElement?.closest("#results [data-id],#fuseMatches [data-example]");
      finder={origin:origin||row,prior:scroll.scrollTop};
    }
    finder.reset=reset;
  }
  function resetFinder(){
    finder?.reset();finder=null;
  }
  function closeFinder(){
    if(!finder)return;
    const {origin,prior}=finder;
    resetFinder();scroll.scrollTop=prior;
    const fallback=matchMedia("(pointer: coarse)").matches?$("filtersButton"):search;
    focus(origin?.isConnected?origin:fallback);
  }
  function unitButton(parent,view,values,drawing=false){
    if(!view||!showUnit)return;
    const box=node("section",undefined,"unitView"),button=node("button","Show assembly in 3D");
    const numbers=view.refs.filter(r=>values.includes(r.number)).map(r=>r.number);
    button.dataset.unitView=view.scope.id;
    button.setAttribute("aria-label","Show assembly in 3D · "+view.title+" · "+numbers.join(" / ")+" · Related model only");
    button.onclick=()=>showUnit(view);
    box.append(node("strong",view.title+" · Related model only"));
    if(drawing&&view.conditions){
      const ranges=view.conditions.filter((_,i)=>numbers.includes(view.refs[i].number));
      box.append(node("small",ranges.join(" ")));
    }
    box.append(node("small",view.note+" The unit number does not identify individual pieces."),button);
    parent.append(box);
  }
  const drawings=assemblyPanel({$,node,select,focus,copyText,enterFinder,closeFinder,
    unitAt(line,table,pos,values){
      const cable=numbers.batteryGroundCable;
      if(cable&&pos==="1"&&values.includes(cable.references[0].number)){
        line.append(node("small",cable.name+" · Candidate only. US Performance fit and routing are unverified.","drawingRefs"));
      }
      // Several chassis choices on a drawing can share one view per side.
      for(const view of new Set(values.map(n=>views.at(table,pos,n))))unitButton(line,view,values,true);
    }});
  const wiring=wiringPanel({$,node,select,focus,enterFinder,closeFinder});
  function monitorLink(){
    const box=node("section",undefined,"unitView"),button=node("button","12 V BMS · Wiring "+batteryMonitorId);
    button.onclick=()=>wiring.open(button,batteryMonitorId);
    box.append(node("small","12 V battery monitoring sensor · No 3D link. The drawings do not confirm a part number, fit or wiring path."),button);
    return box;
  }
  function fuseBoxLink(){
    const button=node("button","Battery fuse box · Wiring 15/42","wide");
    button.onclick=()=>wiring.open(button,"15/42");
    return button;
  }
  function groundCableLink(){
    const button=node("button","Ground cable · Diagram position 1","wide");
    button.onclick=()=>drawings.open(button,numbers.batteryGroundCable.references[0].number);
    return button;
  }
  const fuseBoxGuide=fuseBoxLink(),groundGuide=groundCableLink();
  $("viewTraction").before(groundGuide,monitorLink(),fuseBoxGuide);
  const top=()=>{scroll.scrollTop=0;};
  const jump=$("partsTop");
  scroll.addEventListener("scroll",()=>{
    const visible=!$("refCSV").hidden&&scroll.scrollTop>scroll.clientHeight;
    if(jump.hidden===visible)jump.hidden=!visible;
  });
  click("partsTop",()=>{top();if(wiring.active())wiring.focusSearch();else if(drawings.active())drawings.focusSearch();else focus(search);});

  function setup(items,config){
    records=items;wheel=config;previousItems=null;
    ids=new Map(items.map(r=>[r.component_id,r]));
    numbers=references(wheel);
    fuseBoxGuide.hidden=!numbers.batteryFuseBox;
    groundGuide.hidden=!numbers.batteryGroundCable;
    views=unitViews(ids);
    wiring.setup(ids);drawings.setup(ids,numbers.byId);
    sections=categories(items);
    areas=vehicleAreas(sections);
    area=areas.find(a=>a.key===area?.key);
    const prior=category.value;
    category.replaceChildren(new Option("All categories",""),
      ...sections.map(c=>new Option(c.label+" · "+count(c.items.length),c.key)));
    if(sections.some(c=>c.key===prior))category.value=prior;
    updateAssemblies(sectionItems());
    const tiles=areas.map(a=>{
      const b=node("button");b.dataset.area=a.key;
      const size=a.groups.reduce((sum,c)=>sum+c.items.length,0);
      b.append(icon("part-"+a.key),node("b",count(size)),node("strong",a.label),node("small",a.hint));
      b.onclick=()=>{area=a;render();top();focus($("browseBack"));};
      return b;
    });
    $("areaTiles").replaceChildren(...tiles);
    const lists=numbers.partition(records);
    $("findKits").querySelector("b").textContent=count(lists.kits.length+lists.standalone.length);
    $("findFuses").querySelector("b").textContent=count(fuses.length);
  }
  function sectionItems(){
    let items=sections.find(c=>c.key===category.value)?.items||records;
    return scoped?items.filter(inView):items;
  }
  function updateAssemblies(items){
    if(previousItems===items)return;
    const prior=assembly.value;
    previousItems=items;groups=assemblies(items);
    assembly.replaceChildren(new Option("All assemblies",""),
      ...groups.map(g=>new Option(g.label+" · "+count(g.items.length),g.key)));
    if(groups.some(g=>g.key===prior))assembly.value=prior;
  }
  function reset(query="",filter="all",key="",withinView=false){
    resetFinder();
    search.value=query;
    box.value=system.value="";
    // Preserve existing #parts?status=kits links when entering the combined list.
    scope=filter==="kits"||filter==="standalone"?filter:"both";
    coverage=scope!=="both"?"separate":Object.hasOwn(statuses,filter)?filter:"all";
    category.value=coverage!=="separate"&&sections.some(c=>c.key===key)?key:"";
    assembly.value="";scoped=withinView;expanded=false;area=null;tab=coverage==="numbered"?"numbered":"areas";
  }
  function browse(next="areas"){
    reset("",next==="numbered"?"numbered":"all");tab=next;render();top();
    focus(document.querySelector('[data-browse="'+next+'"]'));
  }
  function choose(key,isAssembly=false){
    reset();
    if(isAssembly){tab="assemblies";updateAssemblies(records);assembly.value=key;}
    else{category.value=key;area=areas.find(a=>a.groups.some(c=>c.key===key));}
    render();top();focus(search);
  }
  function guide(query){
    const byAssembly=tab==="assemblies";
    if(!area&&!byAssembly)return;
    show("browseBack",!byAssembly);
    const match=numbers.search(query);
    const rows=byAssembly?groups.filter(g=>!query||g.items.some(match.accepts)):area.groups;
    if(byAssembly&&query)rows.sort((a,b)=>match.assemblyRank(a)-match.assemblyRank(b));
    text("guideTitle",byAssembly?count(rows.length)+(rows.length===1?" assembly":" assemblies"):area.label);
    $("guideRows").replaceChildren(...rows.map(c=>{
      const b=node("button");
      b.dataset[byAssembly?"assembly":"category"]=c.key;
      b.append(node("strong",c.label),node("b",count(c.items.length)),node("small",examples(c.items)),icon("next"));
      b.onclick=()=>choose(c.key,byAssembly);
      return b;
    }));
    if(!rows.length){
      const clear=node("button","Search all parts","wide");
      clear.onclick=()=>{tab="all";refresh();focus(search);};
      $("guideRows").append(node("p","No matching assemblies."),clear);
    }
  }

  // The catalogue is one continuous list. Only create links and fit notes
  // for rows a reader opens. A collapsed row still has its name and code.
  function separateRow(group,match,isKit){
    const row=node("details",undefined,"references"),summary=node("summary",group.name);
    const ref=match.matchingReference(group),more=group.references.length-1;
    const label=node("small"),hint=ref.type==="hardware"?"Hardware ID":isKit?(group.service?"Service kit":"Kit only"):"Reference only";
    label.append(node("code",ref.number),more?" +"+more+" more":""," · "+hint+" · "+(ref.status==="candidate"?"Candidate":statusName[ref.status]));
    const view=!isKit&&showUnit&&views.forReference(ref);
    if(view)label.append(" · Related assembly in 3D");
    summary.append(label);
    row.dataset.kind=isKit?"kit":"unit";
    row.dataset.status=ref.status;
    const box=node("div");
    row.append(summary,box);
    row.addEventListener("toggle",()=>{
      if(!row.open||box.childElementCount)return;
      evidence(box,group,node);
      if(group===numbers.batteryGroundCable)box.append(groundCableLink());
      if(!isKit&&numbers.isBatteryMonitor(group))box.append(monitorLink());
      if(group===numbers.batteryFuseBox){
        box.append(node("small","The MY24 cable drawing lists this candidate at position 7. SJ 1001860P identifies the box without assigning an OE number. US fit is unknown."),fuseBoxLink());
      }
      unitButton(box,view,[ref.number]);
    });
    return row;
  }
  function componentRow(r,match){
    const b=node("button",undefined,"result"),group=numbers.byId.get(r.component_id);
    b.dataset.id=r.component_id;b.title=r.component_id;
    const name=displayName(r.component);
    b.append(node("strong",(hidden(r)?"Hidden · ":"")+name));
    if(group){
      const ref=match.matchingReference(group);
      const confidence=ref.status==="candidate"?"Candidate · unverified":statusName[ref.status];
      b.dataset.status=ref.status;
      const line=node("small",undefined,"refLabel");
      line.append(node("code",shortType[ref.type]+" "+ref.number)," · "+confidence);
      b.append(line);
    }else{
      const label=displayName(r.assembly);
      const section=sections.find(c=>c.key===r.class)?.label||r.class;
      b.append(node("small",label===name||label===section?section:label+" · "+section));
    }
    b.onclick=()=>select(r,false,b);
    return b;
  }
  function filterPanel(lists,total){
    const n=lists.known.length+lists.candidate.length+lists.possible.length;
    const separate=lists.kits.length+lists.standalone.length;
    const numbered=n+(scoped||category.value||assembly.value?0:separate);
    press("coverage",coverage);
    for(const b of document.querySelectorAll("[data-coverage]")){
      const key=b.dataset.coverage;
      b.querySelector("b").textContent=count(key==="numbered"?numbered:key==="separate"?separate:lists[key].length);
    }
    text("coverage",count(n)+" of "+count(lists.all.length)+" referenced");
    text("applyParts",total?"Show "+count(total)+(total===1?" result":" results"):"Show results");
    $("filtersButton").setAttribute("aria-expanded",String(expanded));
    show("refFilters",expanded);
    category.disabled=assembly.disabled=coverage==="separate";
  }
  function chips(){
    const fields=[];
    function add(label,remove){
      const b=node("button",label);
      b.setAttribute("aria-label","Remove filter: "+label);
      b.append(icon("close"));b.onclick=()=>{remove();refresh();focus(search);};
      fields.push(b);
    }
    if(scoped)add("Current view",()=>{scoped=false;});
    if(category.value)add(sections.find(c=>c.key===category.value).label,()=>{category.value="";});
    if(assembly.value)add(groups.find(g=>g.key===assembly.value).label,()=>{assembly.value="";});
    if(coverage!=="all"&&coverage!=="numbered")add(statuses[coverage],()=>{coverage="all";});
    $("filtersButton").classList.toggle("filtered",fields.length>0);
    $("activeFilters").replaceChildren(...fields);
    return fields.length>0;
  }
  function appendExamples(panel,idsToShow,origin=""){
    for(const id of new Set(idsToShow)){
      const r=ids.get(id),b=node("button",displayName(r.component));
      b.dataset.example=id;b.dataset.origin=origin;
      b.append(icon("next"));b.onclick=()=>select(r,origin||true,b);
      panel.append(b);
    }
  }
  function electrical(query,labels){
    const aux=auxiliaryMatch(query),index=isOverview(query)||/^((12 ?v )?fuses?)$/i.test(query);
    show("powerTools",aux||index);show("auxReference",aux);show("fuseScope",index);
    $("allFuses").setAttribute("aria-pressed",String(index));
    $("auxBattery").setAttribute("aria-pressed",String(aux));
    if(aux)labels.push("12 V battery reference");
    const rows=searchFuses(query).filter(r=>!index||((!box.value||r.box===box.value)&&(!system.value||r.system===system.value)));
    const blank=unassignedMatches(query);
    const panel=$("fuseMatches");
    panel.replaceChildren();panel.hidden=!rows.length&&!blank.length&&!index;
    if(rows.length||index)labels.push(count(rows.length)+" fuse reference"+(rows.length===1?"":"s"));
    if(rows.length){
      // Keep the examples with their own slot even when the same function
      // is listed in both boxes. Short searches still take a single tap.
      panel.append(linkedFuses(rows,node,(item,r)=>{
        const grouped=rows.length>3;
        const detail=node(grouped?"details":"div",undefined,"fuseExamples");
        detail.append(node(grouped?"summary":"h4","3D examples · Visual context only"));
        appendExamples(detail,r.examples,fuseKey(r));item.append(detail);
      }));
    }else if(index)panel.append(node("p","No entries for this combination. Try both boxes or all systems."));
    if(blank.length){
      labels.push(count(blank.length)+" unassigned");
      panel.append(blankRows(blank,node));
    }
    if(index&&!system.value){
      const details=node("details",undefined,"emptySlots");
      const slots=unassigned.filter(r=>!box.value||r.box===box.value);
      details.append(node("summary","No listed function · "+slots.length+" positions"),blankRows(slots,node));
      panel.append(details);
    }
    return aux||!panel.hidden;
  }
  function render(){
    // A failed detail load restores the list without invoking Back.
    if(wiring.active()||drawings.resume(false))return;
    let items=sectionItems();
    updateAssemblies(items);
    if(assembly.value)items=groups.find(g=>g.key===assembly.value).items;
    const query=search.value.trim(),id=query.toLowerCase();
    const numbered=coverage==="numbered",filtered=chips(),byAssembly=!filtered&&tab==="assemblies";
    const browsing=byAssembly||(!filtered&&!query&&tab==="areas");
    show("browseParts",!expanded&&(numbered||browsing||(!filtered&&!query)));
    show("areaHome",browsing&&!area&&!byAssembly);
    show("categoryGuide",browsing&&(!!area||byAssembly));
    show("partList",!expanded&&!browsing);
    press("browse",tab);
    const separate=coverage==="separate";
    show("separateRefs",separate);
    search.placeholder=byAssembly&&!expanded?"Assembly or part name":separate?"Kit, unit or number":category.value?"Search this category":assembly.value?"Search this assembly":"Name, number or ID";
    if(browsing&&!expanded){
      electrical("",[]);
      guide(query);$("results").replaceChildren();filterPanel(numbers.partition(items),0);
      return;
    }
    const match=numbers.search(query),exact=ids.has(id);
    // Every total describes this same search, category and assembly. Filtering
    // a result list never mutates the order of the authored manifest.
    const matches=query?items.filter(r=>exact?r.component_id===id:match.accepts(r)):items;
    const lists=numbers.partition(matches,match);
    lists.kits=match.kits;
    lists.standalone=match.standalone;
    const list=separate?[]:numbered?[...lists.known,...lists.candidate,...lists.possible]:lists[coverage];
    if(numbered&&!query){
      const {compare}=new Intl.Collator("en",{numeric:true});
      list.sort((a,b)=>compare(displayName(a.component),displayName(b.component)));
      const byName=(a,b)=>compare(a.name,b.name);
      match.kits=match.kits.slice().sort(byName);
      match.standalone=match.standalone.slice().sort(byName);
    }
    if(query&&list.length>1){
      const ranks=new Map(list.map(r=>[r,match.rank(r)]));
      list.sort((a,b)=>ranks.get(a)-ranks.get(b));
    }
    const mixed=!filtered&&(numbered||query)&&!exact;
    const kits=(separate?scope!=="standalone":mixed)?match.kits:[];
    const units=(separate?scope!=="kits":mixed)?match.standalone:[];
    const total=list.length+kits.length+units.length;
    if(separate){
      press("scope",scope);
      for(const b of document.querySelectorAll("[data-scope]")){
        const key=b.dataset.scope;
        b.querySelector("b").textContent=count(key==="both"?match.standalone.length+match.kits.length:match[key].length);
      }
    }
    filterPanel(lists,total);
    // Filters need counts only. Leave the full list out of the hidden panel.
    if(expanded)return;
    const labels=[];
    const hasDrawing=drawings.suggest(filtered||exact?"":query);
    const hasReference=electrical(numbered||filtered||exact?"":query,labels)||hasDrawing;
    if(hasDrawing&&!total)labels.push("Catalogue reference");
    if(separate)labels.push(count(total)+(total===1?" reference":" references"));
    else{
      if(list.length||(!total&&!hasReference))labels.push(count(list.length)+(list.length===1?" part":" parts"));
      if(kits.length+units.length)labels.push(count(kits.length+units.length)+" reference"+(kits.length+units.length===1?"":"s"));
    }
    text("listCount",labels.join(" · "));
    const jumpToRefs=numbered&&!!list.length&&!!(kits.length+units.length);
    show("jumpRefs",jumpToRefs);
    const possible=g=>match.matchingReference(g).status==="possible";
    show("possibleNote",list.some(r=>{
      const group=numbers.byId.get(r.component_id);
      return group&&possible(group);
    })||kits.some(possible)||units.some(possible));
    $("results").replaceChildren(...list.map(r=>componentRow(r,match)),
      ...(jumpToRefs?[node("h4","Kits & units · reference only")]:[]),
      ...kits.map(g=>separateRow(g,match,true)),...units.map(g=>separateRow(g,match,false)));
    if(!total&&!hasReference){
      const hint=filtered?"Try the whole vehicle.":"Try a shorter name or check the part number.";
      const clear=node("button",filtered&&query?"Search whole vehicle":"Browse all areas","wide");
      clear.onclick=()=>{reset(filtered?query:"");refresh();focus(search);};
      $("results").append(node("p","No matches. "+hint),clear);
    }
  }

  function refresh(){render();top();}
  function toggleFilters(open){
    expanded=open;render();top();
    focus(open?$("resetFilters"):$("filtersButton"));
  }
  function filter(key){
    if(key==="separate"){scope="both";area=null;category.value=assembly.value="";scoped=false;tab="areas";}
    if(key==="numbered"){area=null;tab="numbered";}
    else if(tab==="numbered")tab="all";
    coverage=key;
    if(expanded)render();
    else refresh();
  }
  function backToAreas(){
    const key=area?.key;
    browse();
    if(key)focus(document.querySelector('[data-area="'+key+'"]'));
  }
  function escape(){
    if(wiring.active())return wiring.escape();
    if(drawings.active())return drawings.escape();
    if(expanded)toggleFilters(false);
    else if(search.value){search.value="";refresh();focus(search);}
    else if(category.value||assembly.value||scoped||coverage!=="all"){reset();refresh();focus(search);}
    else if(area)backToAreas();
    else if(tab!=="areas")browse();
    else return false;
    return true;
  }
  click("filtersButton",()=>toggleFilters(!expanded));
  click("applyParts",()=>{
    if(!scoped&&!assembly.value&&!category.value&&coverage==="all")tab="all";
    toggleFilters(false);
  });
  click("resetFilters",()=>{reset(search.value);refresh();focus(search);});
  click("browseBack",backToAreas);
  click("jumpRefs",()=>{
    const first=$("results").querySelector("summary");
    first?.scrollIntoView({block:"center"});focus(first);
  });
  click("findKits",()=>{filter("separate");focus(search);});
  for(const b of document.querySelectorAll("[data-scope]"))b.onclick=()=>{scope=b.dataset.scope;refresh();};
  box.onchange=system.onchange=()=>refresh();
  click("allFuses",()=>{reset("fuses");refresh();});
  click("auxBattery",()=>{reset("12 V battery");refresh();});
  click("findFuses",()=>{reset("fuses");refresh();focus(search);if(document.activeElement===search)search.select();});
  for(const b of document.querySelectorAll("[data-browse]"))b.onclick=()=>browse(b.dataset.browse);
  for(const b of document.querySelectorAll("[data-coverage]"))b.onclick=()=>filter(b.dataset.coverage);
  category.onchange=()=>{assembly.value="";area=null;scoped=false;render();};
  assembly.onchange=render;
  search.oninput=()=>{expanded=false;box.value=system.value="";refresh();};
  search.onkeydown=e=>{
    if(e.key==="Enter"&&!e.isComposing){
      const result=$("partList").hidden?$("guideRows").querySelector("button"):
        $("results").querySelector("button,summary")||(!$("assemblyHint").hidden&&$("assemblyHint"))||(!$("auxReference").hidden&&$("auxReference").querySelector("a"))||
        $("fuseMatches").querySelector("summary,button")||$("fuseMatches").querySelector("a");
      if(result){e.preventDefault();result.focus();}
    }
  };
  click("refCSV",()=>save(new Blob([referenceCSV(records,numbers,wheel)],{type:"text/csv;charset=utf-8"}),"part-references-"+wheel+".csv"));
  function showReferences(id){
    wiring.inspector(id);drawings.inspector(id);
    const context=$("partFuses"),rows=fuses.filter(r=>r.examples.includes(id));
    context.hidden=!rows.length;
    if(context.dataset.component!==id){
      context.dataset.component=id;context.open=false;
      context.querySelector("div").replaceChildren(...(rows.length?[linkedFuses(rows,node)]:[]));
    }
    const box=$("partReferences"),group=numbers.byId.get(id);
    const chosen=drawings.selectedReference(id,group);
    const ref=chosen===undefined&&group?numbers.search(search.value).matchingReference(group):chosen;
    // Put an uncertain identification before the 3D controls, even on a phone.
    const anchor=ref?.status==="possible"?$("partName"):$("resolution");
    if(box.previousElementSibling!==anchor)anchor.after(box);
    if(ref===null)return box.replaceChildren(node("small","Wheel setup changed. Choose a reference on the diagram again."));
    if(!ref)return evidence(box,null,node);
    const line=node("div",undefined,"numberLine");
    const number=node("code",ref.number),copy=node("button",undefined,"icon");
    copy.setAttribute("aria-label","Copy "+typeName[ref.type]+" "+ref.number);
    copy.append(icon("copy"));
    copy.onclick=()=>copyText(number,"Reference copied");
    line.append(number,node("small",shortType[ref.type]+" · "+(ref.status==="candidate"?"Candidate":statusName[ref.status])),copy);
    const possible=ref.status==="possible";
    line.classList.toggle("possible",possible);
    const details=node("details"),body=node("div");
    const n=group.references.length;
    details.append(node("summary","Sources & fit"+(n>1?" · "+n+" references":"")),body);
    details.open=box.dataset.component===id&&!!box.querySelector("details[open]");
    box.dataset.component=id;box.replaceChildren(line);
    evidence(body,group,node,possible?box:null);
    box.append(details);
  }
  // The scene has just restored every hidden part. Preserve the open unit,
  // keyboard focus and scroll position while removing stale Hidden labels.
  function clearHiddenLabels(){
    for(const b of $("results").querySelectorAll("button[data-id]")){
      b.firstChild.textContent=displayName(ids.get(b.dataset.id).component);
    }
  }
  return {setup,reset,render,escape,choose,showReferences,wiring,drawings,focusSearch:()=>focus(search),
    clearHiddenLabels,unitScope:id=>views.scopeFor(id)};
}
