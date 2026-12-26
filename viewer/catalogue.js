import {assemblies,categories,displayName,examples,vehicleAreas} from "./categories.js";
import {references,referenceCSV,sources,statusName,typeName} from "./part-numbers.js";
import {auxiliaryMatch,blankRows,fuses,fuseKey,fuseRows,isOverview,searchFuses,systems,unassigned,unassignedMatches} from "./fuses.js";
import {icon} from "./icons.js";

const count=n=>n.toLocaleString("en-US");
const pageSize=35;
const statuses={all:"All parts",numbered:"With numbers",known:"Documented",candidate:"Candidates",unknown:"Unidentified",kits:"Optional kits"};
const shortType={oe:"OE",manufacturer:"Manufacturer",supplier:"Supplier",eurocode:"Eurocode"};

// Keep evidence on the selected part, not under every copy of a shared number.
function evidence(box,group,node){
  box.replaceChildren();
  if(!group){box.append(node("small","Part number · Not identified"));return;}
  for(const ref of group.references){
    const line=node("div",undefined,"reference");
    line.append(node("small",typeName[ref.type]+" · "+statusName[ref.status]),node("code",[ref.number,...ref.aliases||[]].join(" / ")));
    for(const key of ref.sources){
      const [label,url]=sources[key],link=node("a",label+" ↗");
      link.href=url;link.target="_blank";link.rel="noopener noreferrer";line.append(link);
    }
    box.append(line);
  }
  box.append(node("small",group.applicability+" Exact fit unverified. Confirm with an authorized parts or service source."));
}

// This controller owns only the list. Browsing and filtering must never load
// geometry or change the scene. Selecting a record hands off to the inspector.
export function partBrowser({$,show,text,node,click,press,save,select,inView,hidden,copyText}){
  const search=$("search"),category=$("category"),assembly=$("assembly"),scroll=$("scroll");
  const box=$("fuseBox"),system=$("fuseSystem");
  for(const [key,label] of Object.entries(systems))system.add(new Option(label,key));
  let records,wheel,numbers,sections,areas,groups,ids,area;
  let tab="areas",coverage="all",scoped=false,page=0,expanded=false,previousItems;
  const focus=el=>{
    // Tapping a category must not raise a virtual keyboard over its results.
    if(el===search&&matchMedia("(pointer: coarse)").matches)return;
    el?.focus({preventScroll:true});
  };
  const top=()=>{scroll.scrollTop=0;};

  function setup(items,config){
    records=items;wheel=config;page=0;previousItems=null;
    ids=new Map(items.map(r=>[r.component_id,r]));
    numbers=references(wheel);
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
    $("withNumbers").querySelector("b").textContent=count(lists.known.length+lists.candidate.length);
    $("findKits").querySelector("b").textContent=count(lists.kits.length);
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
    search.value=query;
    box.value=system.value="";
    coverage=Object.hasOwn(statuses,filter)?filter:"all";
    category.value=coverage!=="kits"&&sections.some(c=>c.key===key)?key:"";
    assembly.value="";scoped=withinView;page=0;expanded=false;area=null;tab="areas";
  }
  function browse(next="areas"){
    reset();tab=next;render();top();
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

  function kitRow(kit){
    const row=node("details",undefined,"references"),summary=node("summary",kit.name+" · Optional kit only");
    summary.append(node("small",kit.references.map(ref=>ref.number).join(" / ")));
    const box=node("div");
    evidence(box,kit,node);row.append(summary,box);
    return row;
  }
  function componentRow(r,match){
    const b=node("button",undefined,"result"),group=numbers.byId.get(r.component_id);
    b.dataset.id=r.component_id;b.title=r.component_id;
    const name=displayName(r.component);
    b.append(node("strong",(hidden(r)?"Hidden · ":"")+name),icon("next"));
    if(group){
      const ref=match.matchingReference(group);
      const confidence=ref.status==="candidate"?"Candidate · unverified":"Documented";
      const line=node("small",undefined,"refLabel");
      line.append(node("code",shortType[ref.type]+" "+ref.number)," · "+confidence);
      b.append(line);
    }else{
      const label=displayName(r.assembly);
      const section=sections.find(c=>c.key===r.class)?.label||r.class;
      b.append(node("small",label===name||label===section?section:label+" · "+section));
    }
    b.onclick=()=>select(r);
    return b;
  }
  function filterPanel(lists,total){
    const n=lists.known.length+lists.candidate.length;
    press("coverage",coverage);
    for(const b of document.querySelectorAll("[data-coverage]")){
      const key=b.dataset.coverage;
      b.querySelector("b").textContent=count(key==="numbered"?n:lists[key].length);
    }
    text("coverage",count(n)+" of "+count(lists.all.length)+" referenced");
    text("applyParts",total?"Show "+count(total)+(total===1?" result":" results"):"Show results");
    $("filtersButton").setAttribute("aria-expanded",String(expanded));
    show("refFilters",expanded);
    category.disabled=assembly.disabled=coverage==="kits";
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
    if(coverage!=="all")add(statuses[coverage],()=>{coverage="all";});
    $("filtersButton").classList.toggle("filtered",fields.length>0);
    $("activeFilters").replaceChildren(...fields);
    return fields.length>0;
  }
  function pagination(total){
    const pages=Math.ceil(total/pageSize),range=$("pageRange");
    page=Math.max(0,Math.min(page,pages-1));
    show("partPages",pages>1);
    if(pages>1){
      if(range.dataset.total!==String(total)){
        range.replaceChildren(...Array.from({length:pages},(_,n)=>
          new Option(count(n*pageSize+1)+"–"+count(Math.min(total,(n+1)*pageSize)),n)));
        range.dataset.total=String(total);
      }
      range.selectedIndex=page;
      $("previousPage").disabled=page===0;$("nextPage").disabled=page===pages-1;
    }
  }
  function appendExamples(panel,idsToShow,origin=""){
    for(const id of new Set(idsToShow)){
      const r=ids.get(id),b=node("button",displayName(r.component));
      b.dataset.example=id;b.dataset.origin=origin;
      b.append(icon("next"));b.onclick=()=>select(r,origin||true);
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
      // Keep short queries one tap from the model. In the complete index,
      // place each example beside its slot and preserve the origin on Back.
      const grouped=rows.length>3;
      panel.append(fuseRows(rows,node,grouped?(item,r)=>{
        const detail=node("details");
        detail.append(node("summary","3D examples · Visual context only"));
        appendExamples(detail,r.examples,fuseKey(r));item.append(detail);
      }:null));
      if(!grouped){
        const idsToShow=rows.flatMap(r=>r.examples);
        if(idsToShow.length)panel.append(node("h4","3D examples · Visual context only"));
        appendExamples(panel,idsToShow);
      }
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
    let items=sectionItems();
    updateAssemblies(items);
    if(assembly.value)items=groups.find(g=>g.key===assembly.value).items;
    const query=search.value.trim(),id=query.toLowerCase();
    const filtered=chips(),byAssembly=!filtered&&tab==="assemblies";
    const browsing=byAssembly||(!filtered&&!query&&tab==="areas");
    show("browseParts",!expanded&&(browsing||(!filtered&&!query)));
    show("areaHome",browsing&&!area&&!byAssembly);
    show("categoryGuide",browsing&&(!!area||byAssembly));
    show("partList",!expanded&&!browsing);
    press("browse",tab);
    search.placeholder=byAssembly&&!expanded?"Assembly or part name":coverage==="kits"?"Kit name or number":category.value?"Search this category":assembly.value?"Search this assembly":"Name, number or ID";
    if(browsing&&!expanded){
      electrical("",[]);
      guide(query);$("results").replaceChildren();filterPanel(numbers.partition(items),0);
      return;
    }
    const match=numbers.search(query),exact=ids.has(id);
    // Every total describes this same search, category and assembly. Filtering
    // a result list never mutates the order of the authored manifest.
    const matches=query?items.filter(r=>exact?r.component_id===id:match.accepts(r)):items;
    const lists=numbers.partition(matches);
    lists.kits=match.kits;
    const list=coverage==="kits"?[]:coverage==="numbered"?[...lists.known,...lists.candidate]:lists[coverage];
    if(query&&list.length>1){
      const ranks=new Map(list.map(r=>[r,match.rank(r)]));
      list.sort((a,b)=>ranks.get(a)-ranks.get(b));
    }
    const kits=coverage==="kits"||(!filtered&&query)?match.kits:[];
    const total=list.length+kits.length;
    filterPanel(lists,total);
    pagination(total);
    const labels=[];
    const hasReference=electrical(filtered||expanded||exact||page?"":query,labels);
    if(list.length||(!hasReference&&!kits.length&&coverage!=="kits"))labels.push(count(list.length)+(list.length===1?" part":" parts"));
    if(kits.length||coverage==="kits")labels.push(count(kits.length)+" optional kit"+(kits.length===1?"":"s"));
    text("listCount",labels.join(" · "));
    const start=page*pageSize,end=start+pageSize;
    $("results").replaceChildren(...kits.slice(start,end).map(kitRow),
      ...list.slice(Math.max(0,start-kits.length),Math.max(0,end-kits.length)).map(r=>componentRow(r,match)));
    if(!total&&!hasReference){
      const hint=filtered?"Try the whole vehicle.":"Try a shorter name or check the part number.";
      const clear=node("button",filtered&&query?"Search whole vehicle":"Browse all areas","wide");
      clear.onclick=()=>{reset(filtered?query:"");refresh();focus(search);};
      $("results").append(node("p","No matches. "+hint),clear);
    }
  }

  function refresh(n=0){page=n;render();top();}
  function toggleFilters(open){
    expanded=open;render();top();
    focus(open?$("resetFilters"):$("filtersButton"));
  }
  function filter(key){
    if(key==="kits"){area=null;category.value=assembly.value="";scoped=false;tab="areas";}
    coverage=key;
    if(expanded){page=0;render();}
    else refresh();
  }
  function backToAreas(){
    const key=area?.key;
    browse();
    if(key)focus(document.querySelector('[data-area="'+key+'"]'));
  }
  function escape(){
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
  click("withNumbers",()=>{filter("numbered");focus(search);});
  click("findKits",()=>{filter("kits");focus(search);});
  box.onchange=system.onchange=()=>refresh();
  click("allFuses",()=>{reset("fuses");refresh();});
  click("auxBattery",()=>{reset("12 V battery");refresh();});
  click("findFuses",()=>{reset("fuses");refresh();focus(search);if(document.activeElement===search)search.select();});
  for(const b of document.querySelectorAll("[data-browse]"))b.onclick=()=>browse(b.dataset.browse);
  for(const b of document.querySelectorAll("[data-coverage]"))b.onclick=()=>filter(b.dataset.coverage);
  category.onchange=()=>{assembly.value="";area=null;scoped=false;page=0;render();};
  assembly.onchange=()=>{page=0;render();};
  search.oninput=()=>{expanded=false;box.value=system.value="";refresh();};
  search.onkeydown=e=>{
    if(e.key==="Enter"&&!e.isComposing){
      const result=$("partList").hidden?$("guideRows").querySelector("button"):
        $("results").querySelector("button,summary")||(!$("auxReference").hidden&&$("auxReference").querySelector("a"))||
        $("fuseMatches").querySelector("summary,button")||$("fuseMatches").querySelector("a");
      if(result){e.preventDefault();result.focus();}
    }
  };
  $("pageRange").onchange=()=>refresh($("pageRange").selectedIndex);
  click("previousPage",()=>refresh(page-1));click("nextPage",()=>refresh(page+1));
  click("refCSV",()=>save(new Blob([referenceCSV(records,numbers,wheel)],{type:"text/csv;charset=utf-8"}),"part-references-"+wheel+".csv"));
  function showReferences(id){
    const context=$("partFuses"),rows=fuses.filter(r=>r.examples.includes(id));
    context.hidden=!rows.length;
    if(context.dataset.component!==id){
      context.dataset.component=id;context.open=false;
      context.querySelector("div").replaceChildren(...(rows.length?[fuseRows(rows,node)]:[]));
    }
    const box=$("partReferences"),group=numbers.byId.get(id);
    if(!group)return evidence(box,null,node);
    const ref=numbers.search(search.value).matchingReference(group);
    const line=node("div",undefined,"numberLine");
    const number=node("code",ref.number),copy=node("button",undefined,"icon");
    copy.setAttribute("aria-label","Copy "+typeName[ref.type]+" "+ref.number);
    copy.append(icon("copy"));
    copy.onclick=()=>copyText(number,"Reference copied");
    line.append(number,node("small",shortType[ref.type]+" · "+(ref.status==="candidate"?"Candidate":"Documented")),copy);
    const details=node("details"),body=node("div");
    const n=group.references.length;
    details.append(node("summary","Sources & fit"+(n>1?" · "+n+" references":"")),body);
    details.open=box.dataset.id===id&&!!box.querySelector("details[open]");
    evidence(body,group,node);
    box.dataset.id=id;box.replaceChildren(line,details);
  }
  return {setup,reset,render,escape,choose,showReferences,focusSearch:()=>focus(search)};
}
