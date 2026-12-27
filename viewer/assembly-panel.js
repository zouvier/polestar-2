import {assemblyCount,findAssemblies,drawingReferences,relations,sourceLink,systems} from "./assembly-index.js";
import {statusName} from "./part-numbers.js";
import {displayName} from "./categories.js";
import {icon} from "./icons.js";
import {pdfPage} from "./wiring.js";

const quantity=(n,name)=>n.toLocaleString("en-US")+" "+name+(n===1?"":"s");
export function assemblyPanel({$,node,select,focus,copyText,enterFinder,closeFinder,unitAt}){
  const panel=$("assemblyPanel"),search=$("assemblyQuery"),system=$("assemblySystem");
  const results=$("assemblyResults"),scroll=$("scroll"),hint=$("assemblyHint");
  let ids,crossref,selection,part;
  for(const key of systems)system.add(new Option(key,key));
  const active=()=>!panel.hidden;
  const offset=b=>b.getBoundingClientRect().top-scroll.getBoundingClientRect().top;
  function focusSearch(){focus(matchMedia("(pointer: coarse)").matches?$("assemblyBack"):search);}
  function setup(records,byId){
    ids=records;
    crossref=drawingReferences(new Map([...byId].filter(([id])=>ids.has(id))));
    if(!active())return;
    // Rebuild from the new wheel's links, preserving the reader's drilldown.
    const open=selection?.open||openRows();
    // An uncommitted wheel can remove an entire list of buttons. Keep its
    // original expansion state available if loading that wheel fails.
    if(selection?.table){selection.button=null;selection.open=open;}
    render(open);
  }
  function openRows(){
    const open=new Map();
    for(const row of results.querySelectorAll("details[open]")){
      const expanded=new Set([...row.querySelectorAll('.drawingRefs [aria-expanded="true"]')]
        .map(b=>b.closest("[data-position]").dataset.position));
      open.set(row.dataset.sheet,{expanded,all:!!row.querySelector(".callouts[data-all]")});
    }
    return open;
  }
  function clearSelection(){selection=null;}
  function commit(){
    // A failed wheel load can still restore the old links. Once the swap
    // succeeds, a missing reference needs a new, explicit choice.
    if(selection?.table&&!selection.button)selection=selection.value?{unavailable:true}:null;
  }
  function link(label,url){
    const a=node("a",label);
    a.href=url;a.target="_blank";a.rel="noopener noreferrer";
    return a;
  }
  function buttonFor(id,table,pos,value,status){
    const r=ids.get(id);
    const b=node("button",displayName(r.component));
    b.dataset.near=id;b.title=id;
    b.append(icon("next"));
    if(selection?.table===table&&selection.pos===pos&&selection.value===value&&
      selection.id===id&&selection.status===status)selection.button=b;
    b.onclick=()=>{
      if(!results.contains(b))return;
      selection={button:b,id,table,pos,value,status,offset:offset(b)};
      select(r,false,b);
    };
    return b;
  }
  function referenceButtons(line,table,pos,values,exact,expanded=false){
    const pairs=[],missing=[];
    for(const value of values){
      const links=crossref.links(table,value,pos);
      if(!links)missing.push(value);
      for(const [id,status] of links||[])pairs.push({id,status,value});
    }
    if(missing.length){
      const label=pairs.length?" for "+missing.join(", "):"";
      line.append(node("small","No direct 3D match here"+label+".","drawingRefs"));
      unitAt?.(line,table,pos,missing);
    }
    if(!pairs.length)return;
    const box=node("section",undefined,"drawingRefs"),list=node("div");
    function fill(){
      for(const {id,status,value} of pairs){
        const b=buttonFor(id,table,pos,value,status),label=node("span",b.textContent);
        label.prepend(node("small",value+" · "+statusName[status]));
        b.replaceChildren(label,icon("next"));
        list.append(b);
      }
      const repeated=values.some(v=>Object.values(table.positions).filter(row=>row.includes(v)).length>1);
      list.append(node("small",repeated?"This number appears at several positions. Check the diagram and quantity before use.":
        "A reference can cover an assembly or several pieces."));
    }
    if(exact&&pairs.length<=2)fill();
    else{
      const toggle=node("button",quantity(pairs.length,"3D reference"),"link");
      list.hidden=!expanded;toggle.setAttribute("aria-expanded",String(expanded));
      if(expanded)fill();
      toggle.onclick=()=>{
        list.hidden=!list.hidden;
        toggle.setAttribute("aria-expanded",String(!list.hidden));
        if(!list.childElementCount)fill();
        if(!list.hidden)list.firstChild.scrollIntoView({block:"nearest"});
      };
      box.append(toggle);
    }
    box.append(list);line.append(box);
  }
  function positions({table,hit,positionHits},prior){
    const found=(pos,value)=>positionHits?positionHits.get(pos)?.has(value):hit?.has(value);
    const block=node("div",undefined,"callouts");
    function fill(all){
      block.toggleAttribute("data-all",all);
      block.replaceChildren();
      for(const [pos,values] of Object.entries(table.positions)){
        const shown=all?values:values.filter(v=>found(pos,v));
        if(!shown.length)continue;
        const line=node("div"),title=node("b","Pos. "+pos),numbers=node("div");
        line.dataset.position=pos;
        for(const value of shown){
          const copy=node("button",value);
          copy.title="Copy "+value;
          copy.setAttribute("aria-label",copy.title+" · position "+pos);
          if(found(pos,value))copy.className="found";
          copy.onclick=()=>copyText(copy,"Part number copied");
          numbers.append(copy);
        }
        line.append(title,numbers);
        referenceButtons(line,table,pos,shown,!all&&hit.size===1,prior?.expanded.has(pos));block.append(line);
      }
    }
    fill(!hit||!!prior?.all);
    if(hit&&!prior?.all&&Object.entries(table.positions).some(([pos,list])=>list.some(value=>!found(pos,value)))){
      const more=node("button","Show all numbers on this diagram","link");
      more.onclick=()=>{
        fill(true);
        const first=block.querySelector(".found");
        focus(first);first.scrollIntoView({block:"nearest"});
      };
      block.append(more);
    }
    return block;
  }
  function content(entry,prior){
    const {table}=entry;
    const body=node("div",undefined,"drawingBody");
    const source=link("Open diagram on Sweden Parts ↗",sourceLink(table.sheet));
    if(entry.hit){
      body.append(node("small","Select a number to copy it."),positions(entry,prior));
    }
    body.append(source,node("p",table.note));
    const near=table.near.filter(id=>ids.has(id));
    body.append(node("h4",relations[table.relation]));
    if(near.length){
      body.append(node("small","Area only. These shortcuts do not assign a number to a part."),
        ...near.map(id=>buttonFor(id,table)));
    }else if(table.near.length)body.append(node("small","Try the 20″ Performance wheels to view this area."));
    if(table.wiring.length){
      const links=node("div",undefined,"drawingLinks");
      links.append(node("h4","Related wiring · SJ 1001860P"));
      for(const page of table.wiring)links.append(link("PDF p. "+page,pdfPage(page)));
      body.append(links);
    }
    if(!entry.hit)body.append(node("h4","Catalogue numbers"),node("small","Select a number to copy it. Check the source for chassis ranges and options."),positions(entry,prior));
    return body;
  }
  function drawing(entry,expand,prior){
    const {table,numbers,hit}=entry;
    const row=node("details"),summary=node("summary");
    row.dataset.sheet=table.sheet;
    const label=hit?quantity(hit.size,"matching number"):quantity(numbers.size,"number");
    summary.append(node("strong",table.name),node("small",table.system+" · "+label),icon("next"));
    row.append(summary);
    // Avoid building thousands of controls until a drawing is opened.
    const mount=()=>{if(row.open&&row.childElementCount===1)row.append(content(entry,prior));};
    row.ontoggle=mount;
    if(expand){row.open=true;mount();}
    return row;
  }
  function render(open){
    if(!open)selection=null;
    const found=part?crossref.related(part):findAssemblies(search.value,system.value);
    const numbers=new Set();
    for(const e of found)for(const n of e.hit||e.numbers)numbers.add(n);
    $("assemblyCount").textContent=quantity(found.length,"diagram")+" · "+quantity(numbers.size,"number");
    $("assemblyClear").hidden=!part&&!search.value&&!system.value;
    system.hidden=!!part;
    $("assemblyContext").textContent=part?displayName(ids.get(part)?.component||part):"";
    $("assemblyContext").hidden=!part;
    results.replaceChildren(...found.map(e=>drawing(e,open?open.has(e.table.sheet):found.length===1,open?.get(e.table.sheet))));
    if(!found.length)results.append(node("p","No diagrams found. Try a number or a shorter name."));
    if(!open)scroll.scrollTop=0;
  }
  function reset(){
    panel.hidden=true;selection=null;part="";
    search.value=system.value="";results.replaceChildren();
  }
  function open(from,q="",id=""){
    if(!active())enterFinder(from,reset);
    panel.hidden=false;part=id;search.value=q;system.value="";
    render();focusSearch();
  }
  // The same component can have several buttons, even at one position.
  function selectedReference(id,group){
    // Only an independent pick may fall back to the ordinary Parts search.
    if(selection?.unavailable)return null;
    if(!selection?.value)return;
    if(!selection.button?.isConnected||selection.id!==id)return null;
    return group?.references.find(r=>r.number===selection.value&&r.status===selection.status)??null;
  }
  function resume(fallback=true){
    if(!active())return false;
    if($("partsPanel").hidden)return true;
    const button=selection?.button;
    if(button?.isConnected){
      scroll.scrollTop+=offset(button)-selection.offset;
      focus(button);
      const r=button.getBoundingClientRect();
      if(r.top<$("findDrawing").getBoundingClientRect().bottom||r.bottom>scroll.getBoundingClientRect().bottom)
        button.scrollIntoView({block:"center"});
    }else if(fallback&&!panel.contains(document.activeElement)){scroll.scrollTop=0;focusSearch();}
    selection=null;return true;
  }
  function escape(){
    if(search.value||part){part=search.value="";render();focusSearch();}
    else if(system.value){system.value="";render();focus(system);}
    else closeFinder();
    return true;
  }
  const shortcut=$("assemblyShortcut");
  shortcut.querySelector("b").textContent=assemblyCount;
  shortcut.onclick=()=>open(shortcut);
  $("assemblyBack").onclick=closeFinder;
  $("assemblyClear").onclick=()=>{part=system.value=search.value="";render();focusSearch();};
  system.onchange=search.oninput=()=>{part="";render();};
  search.onkeydown=e=>{
    if(e.key==="Enter"&&!e.isComposing){e.preventDefault();results.querySelector("summary")?.focus();}
  };
  function suggest(query){
    hint.hidden=true;hint.replaceChildren();
    if(query.length<3)return false;
    const matches=findAssemblies(query);
    if(!matches.length)return false;
    hint.append(node("strong",matches.length===1?matches[0].table.name:quantity(matches.length,"assembly diagram")),
      node("small",matches.length===1?"Assembly diagram · Sweden Parts":"View catalogue positions"),icon("next"));
    hint.onclick=()=>open(hint,query);hint.hidden=false;
    return true;
  }
  function inspector(id){
    const b=$("partAssemblies"),count=crossref.related(id).length;
    b.hidden=!count&&!active();
    if(b.hidden)return;
    b.textContent=active()?"Back to assembly diagrams":"View "+quantity(count,"related diagram");
    b.onclick=()=>{
      $("back").click();
      if(!active())open(null,"",id);
    };
  }
  return {setup,active,open,resume,selectedReference,clearSelection,commit,escape,focusSearch,suggest,inspector};
}
