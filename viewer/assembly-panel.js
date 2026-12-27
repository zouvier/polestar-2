import {assemblyCount,findAssemblies,drawingReferences,relations,sourceLink,systems} from "./assembly-index.js";
import {statusName} from "./part-numbers.js";
import {displayName} from "./categories.js";
import {icon} from "./icons.js";
import {pdfPage} from "./wiring.js";

const quantity=(n,name)=>n.toLocaleString("en-US")+" "+name+(n===1?"":"s");
export function assemblyPanel({$,node,select,focus,copyText,enterFinder,closeFinder}){
  const panel=$("assemblyPanel"),search=$("assemblyQuery"),system=$("assemblySystem");
  const results=$("assemblyResults"),scroll=$("scroll"),hint=$("assemblyHint");
  let ids,crossref,selection,part;
  for(const key of systems)system.add(new Option(key,key));
  const active=()=>!panel.hidden;
  function focusSearch(){focus(matchMedia("(pointer: coarse)").matches?$("assemblyBack"):search);}
  function setup(records,byId){
    ids=records;
    crossref=drawingReferences(new Map([...byId].filter(([id])=>ids.has(id))));
    if(active())render();
  }
  function link(label,url){
    const a=node("a",label);
    a.href=url;a.target="_blank";a.rel="noopener noreferrer";
    return a;
  }
  function buttonFor(id,value){
    const r=ids.get(id);
    const b=node("button",displayName(r.component));
    b.dataset.near=id;b.title=id;
    b.append(icon("next"));
    b.onclick=()=>{selection={button:b,value,top:scroll.scrollTop};select(r);};
    return b;
  }
  function referenceButtons(line,table,pos,values,exact){
    const pairs=[],missing=[];
    for(const value of values){
      const links=crossref.links(table,value,pos);
      if(!links)missing.push(value);
      for(const [id,status] of links||[])pairs.push({id,status,value});
    }
    if(missing.length){
      const label=pairs.length?" for "+missing.join(", "):"";
      line.append(node("small","No direct 3D match here"+label+".","drawingRefs"));
    }
    if(!pairs.length)return;
    const box=node("section",undefined,"drawingRefs"),list=node("div");
    function fill(){
      for(const {id,status,value} of pairs){
        const b=buttonFor(id,value),label=node("span",b.textContent);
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
      list.hidden=true;toggle.setAttribute("aria-expanded","false");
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
  function positions({table,hit,positionHits}){
    const found=(pos,value)=>positionHits?positionHits.get(pos)?.has(value):hit?.has(value);
    const block=node("div",undefined,"callouts");
    function fill(all){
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
        referenceButtons(line,table,pos,shown,!all&&hit.size===1);block.append(line);
      }
    }
    fill(!hit);
    if(hit&&Object.entries(table.positions).some(([pos,list])=>list.some(value=>!found(pos,value)))){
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
  function content(entry){
    const {table}=entry;
    const body=node("div",undefined,"drawingBody");
    const source=link("Open diagram on Sweden Parts ↗",sourceLink(table.sheet));
    if(entry.hit){
      body.append(node("small","Select a number to copy it."),positions(entry));
    }
    body.append(source,node("p",table.note));
    const near=table.near.filter(id=>ids.has(id));
    body.append(node("h4",relations[table.relation]));
    if(near.length){
      body.append(node("small","Area only. These shortcuts do not assign a number to a part."),
        ...near.map(id=>buttonFor(id)));
    }else if(table.near.length)body.append(node("small","Try the 20″ Performance wheels to view this area."));
    if(table.wiring.length){
      const links=node("div",undefined,"drawingLinks");
      links.append(node("h4","Related wiring · SJ 1001860P"));
      for(const page of table.wiring)links.append(link("PDF p. "+page,pdfPage(page)));
      body.append(links);
    }
    if(!entry.hit)body.append(node("h4","Catalogue numbers"),node("small","Select a number to copy it. Check the source for chassis ranges and options."),positions(entry));
    return body;
  }
  function drawing(entry,expand){
    const {table,numbers,hit}=entry;
    const row=node("details"),summary=node("summary");
    row.dataset.sheet=table.sheet;
    const label=hit?quantity(hit.size,"matching number"):quantity(numbers.size,"number");
    summary.append(node("strong",table.name),node("small",table.system+" · "+label),icon("next"));
    row.append(summary);
    // Avoid building thousands of controls until a drawing is opened.
    const mount=()=>{if(row.open&&row.childElementCount===1)row.append(content(entry));};
    row.ontoggle=mount;
    if(expand){row.open=true;mount();}
    return row;
  }
  function render(){
    selection=null;
    const found=part?crossref.related(part):findAssemblies(search.value,system.value);
    const numbers=new Set();
    for(const e of found)for(const n of e.hit||e.numbers)numbers.add(n);
    $("assemblyCount").textContent=quantity(found.length,"diagram")+" · "+quantity(numbers.size,"number");
    $("assemblyClear").hidden=!part&&!search.value&&!system.value;
    system.hidden=!!part;
    $("assemblyContext").textContent=part?displayName(ids.get(part)?.component||part):"";
    $("assemblyContext").hidden=!part;
    results.replaceChildren(...found.map(e=>drawing(e,found.length===1)));
    if(!found.length)results.append(node("p","No diagrams found. Try a number or a shorter name."));
    scroll.scrollTop=0;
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
  function selectedNumber(id){
    if(selection?.button.isConnected&&selection.button.dataset.near===id)return selection.value;
  }
  function resume(fallback=true){
    if(!active())return false;
    if(selection?.button.isConnected){
      scroll.scrollTop=selection.top;
      focus(selection.button);
    }else if(fallback&&!panel.contains(document.activeElement))focusSearch();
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
  return {setup,active,open,resume,selectedNumber,escape,focusSearch,suggest,inspector};
}
