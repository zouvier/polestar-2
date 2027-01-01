import {displayName} from "./categories.js";
import {fuseRows} from "./fuses.js";
import {icon} from "./icons.js";
import {statusName} from "./part-numbers.js";
import {drawingCount,fuseLink,pdfPage,relatedDrawings,subsystems,wiringIndex} from "./wiring.js";

const relationship={component:"3D component",group:"3D group only",context:"Drawing only · no 3D link"};
const quantity=(n,name)=>n+" "+name+(n===1?"":"s");
function sourceLink(node,label,url){
  const a=node("a",label+" ↗","wiringPDF");
  a.href=url;a.target="_blank";a.rel="noopener noreferrer";
  return a;
}
const pdf=(node,page,label)=>sourceLink(node,label,pdfPage(page));

// The manual stays authoritative for ratings, options and unassigned slots.
// Never derive a journal ID from a fuse number or a component from its load.
export function linkedFuses(rows,node,examples){
  const box=fuseRows(rows,node,examples);
  box.firstChild.after(node("small","US/Canada MY24 · Interim shared CMA wiring · PDF online"));
  for(const item of box.querySelectorAll("[data-fuse]")){
    const link=fuseLink(item.dataset.fuse);
    if(!link)continue;
    const line=node("div",undefined,"fuseDrawing");
    line.append(pdf(node,link.page,link.id+" · PDF p. "+link.page),node("div",link.note));
    item.querySelector("a").after(line);
  }
  return box;
}

export function wiringPanel({$,node,select,focus,enterFinder,closeFinder}){
  const panel=$("wiringPanel"),scroll=$("scroll"),query=$("wiringQuery"),system=$("wiringSystem"),results=$("wiringResults");
  const active=()=>!panel.hidden;
  const focusSearch=()=>focus(matchMedia("(pointer: coarse)").matches?$("wiringBack"):query);
  const offset=button=>button.getBoundingClientRect().top-scroll.getBoundingClientRect().top;
  let ids,find,selection;
  for(const name of subsystems)system.add(new Option(name,name));
  $("wiringShortcut").querySelector("b").textContent=drawingCount;
  $("wiringScope").prepend(pdf(node,1,"SJ 1001860P")," · Online PDF · ");
  function setup(records){
    ids=records;find=null;
    if(!active())return;
    // Wheel changes replace the records and buttons. The same device and
    // component can appear on several physical pages of the journal.
    const prior=selection;
    if(!prior||!ids.has(prior.id)||query.value!==prior.query||system.value!==prior.system)return render();
    const pages=new Set([...results.querySelectorAll("details[open]")].map(row=>+row.dataset.page));
    render(pages);
    const button=[...results.querySelectorAll("details[open] [data-model]")].find(b=>
      b.dataset.model===prior.id&&b.closest("[data-device]").dataset.device===prior.device&&
      +b.closest("details").dataset.page===prior.page);
    if(button)selection={...prior,button};
  }
  function deviceRow(d,page){
    const row=node("div",undefined,"wireDevice");
    row.dataset.device=d.id;row.dataset.relationship=d.relationship;
    row.append(node("code",d.id)," ",node("strong",d.label),node("small",relationship[d.relationship]));
    if(d.obc){
      const {refs,source,scope}=d.obc;
      for(const ref of refs){
        const line=node("small"),label=ref.type==="oe"?"Polestar OE module":"Board hardware ID";
        line.append(node("code",ref.number)," "+label+" · "+statusName[ref.status]);
        row.append(line);
      }
      row.append(sourceLink(node,...source),node("small",scope+
        " Installed revision, fit and separate board availability unverified."));
    }
    for(const id of d.parts){
      const part=ids.get(id);
      if(!part){row.append(node("small","Part unavailable in this model."));continue;}
      const button=node("button",displayName(part.component));
      button.dataset.model=id;button.title=id;
      button.setAttribute("aria-label",button.textContent+" · "+relationship[d.relationship]+" · "+d.id);
      button.append(icon("next"));
      button.onclick=()=>{
        if(!results.contains(button))return;
        selection={button,id,page,device:d.id,query:query.value,system:system.value,offset:offset(button)};
        select(part,false,button);
      };
      row.append(button);
    }
    return row;
  }
  function drawing(sheet,expand){
    const row=node("details"),summary=node("summary");
    row.dataset.page=sheet.page;
    const first=sheet.devices[0];
    const caption=query.value&&sheet.devices.length===1?first.id+" · "+first.label:
      "Sheet "+sheet.printed+" · "+quantity(sheet.devices.length,sheet.box?"fuse":"device");
    summary.append(node("b","PDF "+sheet.page),node("strong",sheet.title),icon("next"),
      node("small",caption));
    row.append(summary);
    // Keep long device lists and the manual table out of the DOM until opened.
    const fill=()=>{
      if(!row.open||row.childElementCount>1)return;
      const body=node("div",undefined,"wireBody");
      const link=node("div",undefined,"split");
      link.append(pdf(node,sheet.page,"Open PDF page "+sheet.page),node("small","Sheet "+sheet.printed));
      body.append(link);
      if(sheet.box)body.append(node("p",sheet.id+" · Use the US manual for ratings and equipment limits."),
        linkedFuses(sheet.devices.map(d=>d.fuse),node));
      else body.append(node("p",sheet.note),...sheet.devices.map(d=>deviceRow(d,sheet.page)));
      body.append(node("small","Week 202317 onward · US dual motor, left-hand drive. Shared drawings may contain errors. Model links illustrate device types or groups. Fit and connections are unverified."));
      row.append(body);
    };
    row.ontoggle=()=>{
      fill();
      if(row.open&&summary===document.activeElement)summary.scrollIntoView({block:"start"});
    };
    if(expand){row.open=true;fill();}
    return row;
  }
  function render(pages){
    selection=null;
    find??=wiringIndex(ids);
    const matches=find(query.value,system.value);
    $("wiringClear").hidden=!query.value&&!system.value;
    $("wiringCount").textContent=quantity(matches.length,"drawing");
    results.replaceChildren(...matches.map(sheet=>drawing(sheet,pages?pages.has(sheet.page):matches.length===1)));
    if(!matches.length){
      const hint=system.value?"No matching drawing in "+system.value+".":
        "No match in this index. Try a part name, a device ID or a PDF page number. Some sheets have no model links.";
      results.append(node("p",hint));
      if(system.value){
        const all=node("button","Search all systems","wide");
        all.onclick=()=>{system.value="";render();focusSearch();};
        results.append(all);
      }
    }
    scroll.scrollTop=0;
  }
  function reset(){
    panel.hidden=true;selection=null;
    query.value=system.value="";
    results.replaceChildren();
  }
  function open(origin,q=""){
    if(!active()){
      enterFinder(origin,reset);
      query.value=q;panel.hidden=false;render();
    }
    focusSearch();
  }
  function escape(){
    if(query.value){query.value="";render();focusSearch();}
    else if(system.value){system.value="";render();focus(system);}
    else closeFinder();
    return true;
  }
  // A failed pick consumes its Back target. Never substitute another copy
  // of the same part after a search or a wheel change rebuilt the rows.
  function failedPick(button){
    if(selection?.button!==button)return false;
    const prior=selection;
    selection=null;
    return query.value===prior.query&&system.value===prior.system&&button.closest("details")?.open;
  }
  function resume(){
    if(!active())return false;
    const button=selection?.button;
    if(button?.isConnected){
      // Keep the row in place even if an earlier result changed height.
      scroll.scrollTop+=offset(button)-selection.offset;
      focus(button);
      const r=button.getBoundingClientRect();
      if(r.top<$("findWiring").getBoundingClientRect().bottom||r.bottom>scroll.getBoundingClientRect().bottom)
        button.scrollIntoView({block:"center"});
    }else{scroll.scrollTop=0;focusSearch();}
    selection=null;
    return true;
  }
  $("wiringShortcut").onclick=$("powerWiring").onclick=e=>open(e.currentTarget);
  $("wiringBack").onclick=closeFinder;
  $("wiringClear").onclick=()=>{system.value=query.value="";render();focusSearch();};
  system.onchange=query.oninput=()=>render();
  query.onkeydown=e=>{
    if(e.key!=="Enter"||e.isComposing)return;
    e.preventDefault();results.querySelector("summary,button")?.focus();
  };

  function inspector(id){
    if(selection&&selection.id!==id)selection=null;
    const box=$("partWiring");
    const pages=relatedDrawings(id);
    const label=active()?"Back to wiring":pages.length?"Show in wiring finder":"Browse wiring";
    if(box.dataset.component===id){box.querySelector("button").textContent=label;return;}
    box.dataset.component=id;
    const browse=node("button",label,"link");
    browse.onclick=()=>{
      $("back").click();
      if(!active())open(null,pages.length?id:"");
    };
    box.replaceChildren();
    if(pages.length){
      const details=node("details");
      details.append(node("summary","Wiring · "+quantity(pages.length,"drawing")),
        node("small","US / Canada MY24 · Interim CMA diagrams. Shared variants. Equipment and routing unverified."));
      for(const sheet of pages){
        const item=node("div");
        item.append(pdf(node,sheet.page,sheet.title+" · PDF p. "+sheet.page),node("small","Sheet "+sheet.printed));
        for(const d of sheet.devices.filter(d=>d.parts.includes(id))){
          const line=node("div");
          line.append(node("code",d.id)," "+d.label+" · "+relationship[d.relationship]);
          item.append(line);
        }
        item.append(node("p",sheet.note));details.append(item);
      }
      details.ontoggle=()=>{if(details.open)details.scrollIntoView({block:"start"});};
      details.append(browse);box.append(details);
    }else box.append(node("small","No wiring drawing linked"),browse);
  }
  const isOrigin=id=>active()&&selection?.id===id;
  return {setup,active,open,escape,focusSearch,failedPick,resume,inspector,isOrigin};
}
