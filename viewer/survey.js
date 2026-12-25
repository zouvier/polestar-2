import {pointCSV,probeSTL,parsePoints,views,summary,probePlane,profileDXF,pointSection,profilePaths} from "./probes.js";
import {binarySTL,geometry,mm,world} from "./geometry.js";

const $=id=>document.getElementById(id);
const text=(id,label)=>$(id).textContent=label;
const show=(id,on)=>$(id).hidden=!on;
const fixed=n=>n==null?"—":n.toFixed(3);
const signed=x=>x==null?"Miss":(x>=.0005?"+":"")+fixed(Math.abs(x)<.0005?0:x);
const shade=d=>d==null?"miss":Math.abs(d)<.0005?"level":d>0?"out":"in";
const exampleID="panels-front-door-r";
const sampleText="Example only · simulated points on the right front door";
const coords=p=>p?p.map(x=>x.toFixed(3)).join("  "):"No crossing";
const svg=(name,attrs)=>{
  const el=document.createElementNS("http://www.w3.org/2000/svg",name);
  for(const [key,value] of Object.entries(attrs))el.setAttribute(key,String(value));
  return el;
};
function direction(view){
  const [k,s]=views.get(view);
  // A slight offset from the ray shows the depth difference at close range.
  return k===1?[.20,.13,-s]:k===0?[s,.13,.21]:[.23,s,.19];
}
function normal(r){
  const p=r.min.map((v,k)=>(v+r.max[k])/2);
  if(p[1]>1.21)return "top";
  if(p[0]<.4)return "front";
  if(p[0]>4.22)return "rear";
  if(p[1]<.25)return "bottom";
  return p[2]>0?"left":"right";
}
export function surveyTool({view,lookup,active,showPart,getMesh,onPins,save,toParts,contrast}){
  let rows=[],index=0,menu=[],target=null,working=false,picking=false,draft=null,kind="",serial=0,stats=null;
  let marks=[],stored=null,detail=false;
  const notice=(label,bad=false)=>{
    text("surveyNotice",label);
    $("surveyNotice").dataset.state=bad?"error":kind;
  };
  const current=()=>rows[index];
  const takeLargest=()=>rows.reduce((best,v,i)=>{
    if(v.delta_mm==null)return best;
    if(rows[best].delta_mm==null||Math.abs(v.delta_mm)>Math.abs(rows[best].delta_mm))return i;
    return best;
  },0);
  const pins=$("surveyPins");
  let clipPath=null;
  function project(w,h){
    if(clipPath){
      const {shape,origin,u,v}=clipPath;
      const [x,y]=view.project(origin),[x1,y1]=view.project(u),[x2,y2]=view.project(v);
      shape.setAttribute("transform","matrix("+[x1-x,y1-y,x2-x,y2-y,x,y].join(" ")+")");
    }
    for(const m of marks){
      const [x,y,z]=view.project(m.model),[u,v,d]=view.project(m.observed);
      if(Math.abs(z)>1||Math.abs(d)>1||Math.min(x,u)>w+16||Math.max(x,u)<-16||
         Math.min(y,v)>h+16||Math.max(y,v)<-16){
        m.group.style.display="none";continue;
      }
      m.group.style.display="";
      m.group.setAttribute("transform","translate("+x+" "+y+")");
      m.line.setAttribute("x2",u-x);m.line.setAttribute("y2",v-y);
      m.ring.setAttribute("cx",u-x);m.ring.setAttribute("cy",v-y);
    }
  }
  function markers(){
    marks=[];clipPath=null;pins.replaceChildren();
    if(detail&&current()){
      const r=current(),g=probePlane(r);
      const shape=svg("g",{class:"cutMesh"});
      pins.append(shape);
      const p=r.model_mm,u=[...p],v=[...p];
      u[1-g.k]+=1;v[2]+=1;
      clipPath={shape,origin:world(p),u:world(u),v:world(v)};
      const render=async()=>{
        const data=await bytes(r.component_id);
        if(clipPath?.shape!==shape)return;
        const section=pointSection(data,r);
        const {loops,loose}=profilePaths(section.lines,section.pos);
        if(loops)shape.append(svg("path",{d:loops,"fill-rule":"evenodd","vector-effect":"non-scaling-stroke"}));
        if(loose)shape.append(svg("path",{d:loose,fill:"none","vector-effect":"non-scaling-stroke"}));
        view.draw();
      };
      render().catch(e=>{if(clipPath?.shape===shape){aim();notice(e.message,true);}});
    }
    if(!active())return;
    const visible=detail?[]:rows.filter(r=>r.component_id===target.component_id);
    const every=Math.max(1,Math.ceil(visible.length/360));
    const points=visible.filter((r,i)=>i%every===0&&r!==current());
    if(current())points.push(current());
    if(draft)points.push(draft);
    for(const r of points){
      const main=r===draft||r===current()&&!draft;
      const group=svg("g",{class:shade(r.delta_mm)+(main?" chosen":"")});
      const dot=svg("circle",{r:main?4.8:3});
      const ring=svg("circle",{r:main?10:6,class:"ring"});
      const line=svg("line",{x1:0,y1:0});
      group.append(line,dot,ring);
      if(!main)group.onclick=()=>{
        if(!picking&&!working)go(rows.indexOf(r));
      };
      if(main)group.append(svg("circle",{r:14,class:"focus"}));
      pins.append(group);
      marks.push({group,dot,line,ring,model:world(r.model_mm||r.observed_mm),observed:world(r.observed_mm)});
    }
    onPins(project);view.draw();
  }
  async function bytes(id){
    const record=lookup(id);
    if(stored?.r===record)return stored.bytes;
    const mesh=getMesh(record);
    const geom=mesh?.geometry||await geometry(record);
    try{
      const data=await (await binarySTL(geom,record)).arrayBuffer();
      if(active())stored={r:record,bytes:data};
      return data;
    }finally{if(!mesh)geom.dispose();}
  }
  function idle(){
    if(kind==="example")return sampleText;
    if(kind==="json")return "C++ report · checked against installed STL";
    if(kind==="csv")return "Local CSV · registered coordinates required";
    if(kind==="manual")return "Entered coordinates · installed position";
    return "Load registered points or pick a spot on the component.";
  }
  function cancelPick(){
    picking=false;draft=null;
    $("pickSpot").setAttribute("aria-pressed","false");text("pickSpot","Pick on part");
    show("spotEntry",false);$("spotValue").value="";$("spotAxis").disabled=!!rows.length;
  }
  function draw(){
    show("pointReadings",!!rows.length);show("exportReadings",!!rows.length);
    text("surveyPart",target.component);
    show("pickSettings",!rows.length||kind==="manual");
    show("pointsDemo",!rows.length);show("pointsFile",!rows.length||kind!=="manual");
    $("spotAxis").disabled=!!rows.length||picking;
    if(!rows.length){
      $("pointSelect").replaceChildren();markers();return;
    }
    const r=current();
    if(menu!==rows){
      menu=rows;
      stats=summary(rows);
      const options=document.createDocumentFragment();
      rows.forEach((r,j)=>options.append(new Option(r.id+" · "+signed(r.delta_mm)+(r.status==="hit"?" mm":""),j)));
      $("pointSelect").replaceChildren(options);
    }
    $("pointSelect").value=String(index);
    $("maxPoint").disabled=!stats.hits;
    $("framePoint").disabled=!r.model_mm;
    $("spotDXF").disabled=!r.model_mm;
    const cut=probePlane(r);
    text("spotPlane",cut.plane+" at "+cut.axis.toUpperCase()+" "+fixed(cut.station)+" mm");
    text("spotCount",stats.hits+" hits · "+stats.misses+" misses");
    text("spotRms",stats.rms==null?"":fixed(stats.rms)+" mm RMS");
    text("spotDelta",signed(r.delta_mm)+(r.model_mm?" mm":""));
    $("pointDetails").dataset.color=shade(r.delta_mm);
    const side={out:"Outward",in:"Inward",level:"Level",miss:"Off part"}[shade(r.delta_mm)];
    text("spotDirection",side+" · "+r.view);
    text("spotInput",coords(r.observed_mm));text("spotModel",coords(r.model_mm));
    $("spotAxis").value=r.view;
    markers();
  }
  function setDetail(showing){
    detail=showing;
    if(!detail)view.setCut(null);
    show("sliceBadge",detail);$("stage").classList.toggle("surveyCut",detail);
    $("framePoint").setAttribute("aria-pressed",String(detail));
    text("framePoint",detail?"Close section":"See section");
    contrast(detail);
  }
  function aim(section=false){
    const m=getMesh(target),r=current();
    if(!m||!active())return;
    setDetail(Boolean(section&&r?.model_mm));
    const plane=detail?probePlane(r):null;
    if(plane){
      view.setCut(plane.axis,plane.station,false);
      text("sliceBadge",(kind==="example"?"Example · ":"")+r.id+"   "+signed(r.delta_mm)+" mm");
    }
    view.frame(plane?plane.camera:direction(r?.view||$("spotAxis").value),"ortho",m,.79);
    markers();
    if(detail){
      const a=world(r.model_mm||r.observed_mm),b=world(r.observed_mm);
      view.centerOn(a.lerp(b,.5),Math.max(.011,Math.min(5,Math.abs(r.delta_mm||0)*.0048)));
    }
  }
  async function go(j,force=false){
    if(working||!rows.length)return;
    const token=++serial,prev=current();
    cancelPick();
    index=(j+rows.length)%rows.length;
    const r=current(),changed=r.component_id!==target.component_id;
    target=lookup(r.component_id);
    if(changed)await showPart(target);
    if(token!==serial||!active())return;
    draw();notice(idle());
    if(changed||force||r.view!==prev?.view||detail)aim(detail);
  }
  function disable(lock){
    working=lock;$("spotAxis").disabled=lock||!!rows.length;
    for(const id of ["pointsFile","pointsDemo","prevPoint","nextPoint","pointSelect","pickSpot","forgetSpots","frameSurvey","framePoint","saveSpots","saveResiduals"])
      $(id).disabled=lock;
  }
  async function calculate(collect,source){
    if(working||!active())return;
    const token=++serial;
    disable(true);cancelPick();markers();
    try{
      notice("Checking points against installed part files…");
      const incoming=await collect();
      if(token!==serial||!active())return;
      const groups=new Map();
      for(const r of incoming){
        if(!groups.has(r.component_id))groups.set(r.component_id,[]);
        groups.get(r.component_id).push(r);
      }
      for(const [id,group] of groups){
        const data=await bytes(id);
        if(token!==serial||!active())return;
        probeSTL(data,group);
      }
      if(source==="example"){
        for(let i=0;i<incoming.length;i++){
          const r=incoming[i];
          if(!r.model_mm)throw Error("Door sample no longer crosses the panel.");
          r.observed_mm=[...r.model_mm];r.delta_mm=+(.67*Math.sin(.83*i-1.2)+.11).toFixed(3);
          r.observed_mm[1]+=r.delta_mm;
        }
      }
      rows=incoming;kind=incoming.every(r=>/^example-/.test(r.id))?"example":source;index=0;
      disable(false);
      await go(takeLargest(),true);
    }catch(e){
      if(token===serial&&active())notice(String(e.message||e).slice(0,230),true);
    }finally{
      if(token===serial)disable(false);
    }
  }
  function example(){
    const points=[];
    for(const z of [485,545,605])for(const x of [1820,1860,1900,1940,1980]){
      points.push({id:"example-"+(points.length+1),component_id:exampleID,view:"right",observed_mm:[x,900,z]});
    }
    return calculate(()=>points,"example");
  }
  function reset(){
    ++serial;
    rows=[];menu=[];index=0;stats=null;kind="";setDetail(false);
    cancelPick();disable(false);stored=null;
    pins.replaceChildren();marks=[];clipPath=null;onPins(null);
    $("pointSelect").replaceChildren();$("pointsInput").value="";
    $("spotInput").textContent=$("spotModel").textContent="";
  }
  async function pick(hit){
    if(!picking||working||!active())return;
    if(!hit||hit.object.userData.record!==target){notice("Pick a spot on "+target.component+".",true);return;}
    const token=++serial,side=$("spotAxis").value;
    const point=mm(hit.point).map(x=>+x.toFixed(6));
    const probe={id:"spot-"+(rows.length+1),component_id:target.component_id,view:side,observed_mm:point};
    try{
      const data=await bytes(target.component_id);
      if(token!==serial||!active()||!picking)return;
      probeSTL(data,[probe]);
      if(!probe.model_mm||Math.abs(probe.delta_mm)>.10){
        notice("The pick is behind the first surface or at an edge. Try a different spot or probe direction.",true);
        return;
      }
      draft=probe;
      const k=views.get(side)[0],axis="XYZ"[k];
      text("spotAsk","Observed "+axis+" in mm · model "+fixed(probe.model_mm[k]));
      notice("Station "+["X","Y","Z"].flatMap((a,i)=>i===k?[]:[a+" "+fixed(point[i])]).join(" · ")+" mm");
      show("spotEntry",true);$("spotValue").value="";
      markers();$("spotValue").focus();
    }catch(e){if(token===serial)notice(e.message,true);}
  }
  $("spotEntry").onsubmit=e=>{
    e.preventDefault();if(!draft||!picking||!active())return;
    const [k,s]=views.get(draft.view),v=$("spotValue").valueAsNumber;
    const p=[...draft.observed_mm];p[k]=v;
    if(!Number.isFinite(v)||Math.hypot(p[0]-2303,p[1],p[2]-735)>=5000){
      notice("Check the coordinate in vehicle millimetres.",true);return;
    }
    rows=[...rows,{...draft,observed_mm:p,delta_mm:s*(v-draft.model_mm[k])}];
    kind="manual";go(rows.length-1);
  };
  $("pickSpot").onclick=()=>{
    ++serial;
    if(picking){cancelPick();$("spotAxis").disabled=!!rows.length;notice(idle());markers();return;}
    if(detail)aim();
    picking=true;notice("Tap the first surface of "+target.component+" from the chosen side.");
    $("pickSpot").setAttribute("aria-pressed","true");text("pickSpot","Cancel pick");
    $("spotAxis").disabled=true;
  };
  $("spotAxis").onchange=()=>aim();
  $("forgetSpots").onclick=()=>{reset();draw();notice(idle());aim();};
  $("pointsDemo").onclick=example;
  $("pointsFile").onclick=()=>$("pointsInput").click();
  $("pointsInput").onchange=async e=>{
    const file=e.target.files[0];e.target.value="";
    if(!file||!active())return;
    if(file.size>16*1024*1024){notice("Use a CSV or JSON file up to 16 MB.",true);return;}
    const token=serial;
    try{
      const data=await file.text();
      if(token!==serial||!active())return;
      const parsed=parsePoints(data,target.component_id,lookup);
      await calculate(()=>parsed.rows,parsed.reported?"json":"csv");
    }catch(e){if(token===serial&&active())notice(e.message,true);}
  };
  $("prevPoint").onclick=()=>go(index-1);
  $("nextPoint").onclick=()=>go(index+1);
  $("pointSelect").onchange=e=>go(+e.target.value);
  $("framePoint").onclick=()=>aim(!detail);
  $("spotDXF").onclick=async()=>{
    const r=current(),token=serial;
    if(!r?.model_mm||working)return;
    try{
      const buf=await bytes(r.component_id);
      if(token!==serial||current()!==r||!active())return;
      const plane=probePlane(r);
      const data=profileDXF(buf,r,kind==="example"?"Synthetic example":"User input");
      save(new Blob([data],{type:"application/dxf"}),"p2-"+r.id+"-"+plane.plane+"-mm.dxf");
    }catch(e){if(token===serial&&active())notice(e.message,true);}
  };
  $("frameSurvey").onclick=()=>aim();
  $("maxPoint").onclick=()=>go(takeLargest());
  $("backPart").onclick=()=>toParts(target);
  for(const [id,output] of [["saveSpots",false],["saveResiduals",true]]){
    $(id).onclick=()=>save(new Blob([pointCSV(rows,output)],{type:"text/csv;charset=utf-8"}),
      "p2-"+(kind==="example"?"synthetic-":"")+(output?"differences":"points")+"-mm.csv");
  }
  return {
    async open(record,demo){
      reset();target=record;
      $("spotAxis").value=normal(target);notice(idle());draw();
      const token=serial;
      await showPart(target);
      if(token!==serial||!active())return;
      if(demo)return example();
      aim();
    },
    leave(){reset();target=null;},
    pick,
    read(){return active()&&target?{kind,detail,part:target.component_id,working,picking,stats,
      draft:draft?.model_mm??null,markers:marks.length,
      point:current()?{id:current().id,status:current().status,delta:current().delta_mm}:null}:null;}
  };
}
