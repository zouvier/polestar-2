// Coordinates are in vehicle millimetres. Probe the installed visible
// surfaces, independently of transient pose, clipping and camera direction.
export const views=new Map(Object.entries({
  left:[1,-1],right:[1,1],front:[0,-1],rear:[0,1],top:[2,1],bottom:[2,-1]
}));
const header="id,view,x_mm,y_mm,z_mm";
const limit=10000;
const validID=/^[A-Za-z0-9_.-]{1,100}$/;
const validNumber=/^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?$/i;
const close=(x,y)=>Math.abs(x-y)<=.001;
const finitePoint=p=>Array.isArray(p)&&p.length===3&&p.every(Number.isFinite)&&
  Math.hypot(p[0]-2303,p[1],p[2]-735)<5000;
function validate(rows,lookup){
  if(!Array.isArray(rows)||!rows.length||rows.length>limit)
    throw Error("Choose a table with 1 to "+limit.toLocaleString("en-US")+" points.");
  const seen=new Set();
  for(const [i,r] of rows.entries()){
    const n="Point "+(i+1)+" · ";
    if(!r||typeof r.id!=="string"||!validID.test(r.id)||/^-/.test(r.id)||seen.has(r.id))
      throw Error(n+"use a unique ID with letters, digits, underscores, periods or internal dashes.");
    seen.add(r.id);
    if(!views.has(r.view))throw Error(n+"expected left, right, front, rear, top or bottom.");
    if(!finitePoint(r.observed_mm))throw Error(n+"check vehicle coordinates in mm.");
    const part=lookup(r.component_id);
    if(part?.shared_owner)throw Error(n+"use the parent surface "+part.shared_owner+".");
    if(!part?.mm&&!part?.display)throw Error(n+"component unavailable. Check the part ID and wheel setup.");
  }
}
function parseCSV(text,component){
  const [first,...lines]=text.trim().split(/\r?\n/);
  const withIDs=first===header+",component_id";
  if(first!==header&&!withIDs)throw Error("Expected "+header+" with optional ,component_id.");
  return lines.filter(line=>line.length).map((line,i)=>{
    const a=line.split(",");
    if(a.length!==(withIDs?6:5)||!a.slice(2,5).every(v=>validNumber.test(v.trim())))
      throw Error("Check point "+(i+1)+". Enter X, Y and Z in mm with a decimal point.");
    return {id:a[0],view:a[1],observed_mm:a.slice(2,5).map(Number),component_id:withIDs?a[5]:component};
  });
}
export function parsePoints(raw,component,lookup){
  const text=raw.replace(/^\uFEFF/,"").trim();
  if(text.startsWith("{")){
    let doc;
    try{doc=JSON.parse(text);}catch{throw Error("Cannot read that JSON file.");}
    if(doc.units!=="mm"||doc.fit_verified!==false||!Array.isArray(doc.samples)||!doc.components)
      throw Error("Use a p2 compare report made with --bundle and a component selection.");
    validate(doc.samples,lookup);
    const rows=doc.samples.map(r=>{
      const {id,view,observed_mm,component_id:key}=r;
      if(lookup(key).display)throw Error("Use registered CSV points to check the displayed surface for "+key+".");
      if(!Object.hasOwn(doc.components,key)||doc.components[key].component_id!==key||
        doc.components[key].stl_crc32!==lookup(key)?.stl_crc32||!Number.isInteger(doc.components[key].stl_crc32))
        throw Error("Part geometry differs for "+key+". Recheck the active wheel set and bundle.");
      if(r.status==="hit"?(!Number.isFinite(r.delta_mm)||!finitePoint(r.model_mm)):
           (r.status!=="miss"||r.delta_mm!==null||r.model_mm!=null))
        throw Error("Invalid hit or miss for "+id+".");
      return {id,view,observed_mm,component_id:key,reported:r};
    });
    return {rows,reported:true};
  }
  const rows=parseCSV(text,component);
  validate(rows,lookup);
  return {rows,reported:false};
}
export function pointCSV(rows,results=false){
  const fields=[header+",component_id"+(results?",status,model_x_mm,model_y_mm,model_z_mm,outward_delta_mm":"")];
  for(const r of rows){
    const a=[r.id,r.view,...r.observed_mm,r.component_id];
    if(results)a.push(r.status,...(r.model_mm||["","",""]),r.delta_mm??"");
    fields.push(a.join(","));
  }
  return fields.join("\r\n")+"\r\n";
}
function lower(nodes,u){
  let a=0,b=nodes.length;
  while(a<b){
    const i=(a+b)>>>1;
    if(nodes[i].x<u)a=i+1;
    else b=i;
  }
  return a;
}
// Traverse a triangular soup once per requested axis. Search a sorted
// array of query positions to skip empty projected bounding boxes.
function probeAxis(dv,n,index,points){
  const u=(index+1)%3,v=(index+2)%3;
  const nodes=points.map(row=>({x:row.observed_mm[u],y:row.observed_mm[v],
    sign:views.get(row.view)[1],best:-Infinity,row})).sort((a,b)=>a.x-b.x);
  const first=nodes[0].x,last=nodes[nodes.length-1].x;
  const ox=4*u,oy=4*v,oz=4*index;
  for(let t=0,k=96;t<n;t++,k+=50){
    const x0=dv.getFloat32(k+ox,true),x1=dv.getFloat32(k+12+ox,true),x2=dv.getFloat32(k+24+ox,true);
    const min=Math.min(x0,x1,x2),max=Math.max(x0,x1,x2);
    if(max<first||min>last)continue;
    const at=lower(nodes,min);
    if(at===nodes.length||nodes[at].x>max)continue;
    const y0=dv.getFloat32(k+oy,true),y1=dv.getFloat32(k+12+oy,true),y2=dv.getFloat32(k+24+oy,true);
    const bottom=Math.min(y0,y1,y2),top=Math.max(y0,y1,y2);
    const ax=x1-x0,bx=x2-x0,ay=y1-y0,by=y2-y0,d=ax*by-ay*bx;
    if(d===0)continue;
    for(let j=at;j<nodes.length&&nodes[j].x<=max;j++){
      const node=nodes[j];
      if(node.y<bottom||node.y>top)continue;
      const dx=node.x-x0,dy=node.y-y0;
      const a=(dx*by-dy*bx)/d,b=(dy*ax-dx*ay)/d;
      if(a< -1e-11||b< -1e-11||a+b>1+1e-11)continue;
      const value=(1-a-b)*dv.getFloat32(k+oz,true)+a*dv.getFloat32(k+12+oz,true)+b*dv.getFloat32(k+24+oz,true);
      node.best=Math.max(node.best,node.sign*value);
    }
  }
  for(const {row,best,sign} of nodes){
    const hit=best!==-Infinity;
    row.status=hit?"hit":"miss";
    row.model_mm=hit?[...row.observed_mm]:null;
    row.delta_mm=hit?sign*row.observed_mm[index]-best:null;
    if(hit)row.model_mm[index]=best*sign;
    const ref=row.reported;
    if(ref&&(ref.status!==row.status||hit&&(!close(ref.delta_mm,row.delta_mm)||
      !ref.model_mm.every((x,i)=>close(x,row.model_mm[i])))))
      throw Error("The installed part disagrees with point "+row.id+". Check the source and edge position.");
  }
}
export function probeSTL(buffer,points){
  const dv=new DataView(buffer),n=dv.getUint32(80,true);
  if(!n||84+50*n!==buffer.byteLength)throw Error("Cannot read installed STL.");
  for(let index=0;index<3;index++){
    const rows=points.filter(r=>views.get(r.view)[0]===index);
    if(rows.length)probeAxis(dv,n,index,rows);
  }
}
export function summary(rows){
  const values=rows.filter(r=>r.status==="hit").map(r=>r.delta_mm);
  const abs=values.map(Math.abs).sort((a,b)=>a-b),n=abs.length;
  return {hits:n,misses:rows.length-n,mean:n?values.reduce((a,b)=>a+b,0)/n:null,
    rms:n?Math.sqrt(values.reduce((a,b)=>a+b*b,0)/n):null,p95:n?abs[Math.ceil(n*.95)-1]:null,max:n?abs[n-1]:null};
}

// For side views cut at constant X (Y,Z plan in the file). For every
// other view use constant Y and (X,Z). A half-open rule gives the same
// polygonal section as crossing a face from slightly above the station.
// Emit individual lines without connecting unrelated contours or holes.
export function probePlane(r){
  const [axis]=views.get(r.view);
  const k=axis===1?0:1;
  return {k,plane:k?"XZ":"YZ",station:r.observed_mm[k],axis:"xy"[k],
    camera:k===0?[-1,0,0]:[0,0,1]};
}
export function pointSection(buffer,r){
  const {k,station}=probePlane(r),plane=(p)=>[p[1-k],p[2]];
  const dv=new DataView(buffer),n=dv.getUint32(80,true),lines=[],unique=new Set();
  if(!n||84+50*n!==buffer.byteLength||!r.model_mm)throw Error("Select a point on the surface.");
  for(let t=0,b=96;t<n;t++,b+=50){
    const a=dv.getFloat32(b+k*4,true),u=dv.getFloat32(b+k*4+12,true),v=dv.getFloat32(b+k*4+24,true);
    if(Math.min(a,u,v)>station||Math.max(a,u,v)<=station)continue;
    const section=[],x=[a,u,v];
    for(let i=0;i<3;i++){
      const j=(i+1)%3;
      if((x[i]>station)===(x[j]>station))continue;
      const [lo,hi]=x[i]<x[j]?[i,j]:[j,i];
      const f=(station-x[lo])/(x[hi]-x[lo]);
      section.push([1-k,2].map(d=>{
        const m=dv.getFloat32(b+12*lo+4*d,true);
        return m+f*(dv.getFloat32(b+12*hi+4*d,true)-m);
      }));
    }
    const [p,q]=section;
    if(!p||!q||Math.hypot(q[0]-p[0],q[1]-p[1])<1e-9)continue;
    const id=section.map(r=>r.join(",")).sort().join("/");
    if(!unique.has(id)){unique.add(id);lines.push(section);}
  }
  const pos=plane(r.model_mm),input=plane(r.observed_mm);
  const matches=lines.some(([[x,y],[i,j]])=>{
    const dx=i-x,dy=j-y,d=dx*dx+dy*dy;
    const t=Math.max(0,Math.min(1,((pos[0]-x)*dx+(pos[1]-y)*dy)/d));
    return Math.hypot(x+dx*t-pos[0],y+dy*t-pos[1])<.001;
  });
  if(!matches)throw Error("This station touches an edge. Choose a point away from corners.");
  return {lines,pos,input};
}
export function profileDXF(buffer,r,origin){
  const {lines,pos,input}=pointSection(buffer,r);
  const {axis,station,plane}=probePlane(r);
  const a=[999,"P2 "+r.component_id+" "+r.id+" "+plane+" at "+axis.toUpperCase()+"="+station+
    " mm / "+origin+" / Fit unverified",0,"SECTION",2,"HEADER",9,"$ACADVER",1,"AC1015",
    9,"$INSUNITS",70,4,0,"ENDSEC",0,"SECTION",2,"TABLES",0,"TABLE",2,"LAYER",5,"2",330,0,
    100,"AcDbSymbolTable",70,5];
  for(const [name,color] of [["0",7],["PROFILE",7],["MODEL",5],["INPUT",30],["DELTA",3]])
    a.push(0,"LAYER",100,"AcDbSymbolTableRecord",100,"AcDbLayerTableRecord",2,name,70,0,62,color,6,"CONTINUOUS");
  a.push(0,"ENDTAB",0,"ENDSEC",0,"SECTION",2,"ENTITIES");
  const entity=(name,layer,[x,y],kind)=>a.push(0,name,100,"AcDbEntity",8,layer,100,kind,10,x,20,y,30,0);
  const line=(layer,p,q)=>{
    entity("LINE",layer,p,"AcDbLine");a.push(11,q[0],21,q[1],31,0);
  };
  for(const [p,q] of lines)line("PROFILE",p,q);
  entity("POINT","MODEL",pos,"AcDbPoint");entity("POINT","INPUT",input,"AcDbPoint");
  if(Math.abs(r.delta_mm)>1e-9)line("DELTA",pos,input);
  a.push(0,"ENDSEC",0,"EOF","");
  return a.join("\n");
}

// Stitch only degree-two vertices. Open edges, including non-manifold
// tangent contacts, stay visible as individual strokes without a fill.
export function profilePaths(lines,[x,y]){
  const nodes=new Map(),edges=[];
  const node=p=>{
    const id=p.join("/");
    if(!nodes.has(id))nodes.set(id,{p:[p[0]-x,p[1]-y],edges:[]});
    return nodes.get(id);
  };
  for(const [p,q] of lines){
    const a=node(p),b=node(q);
    const e={a,b};a.edges.push(e);b.edges.push(e);edges.push(e);
  }
  const loops=[],loose=[];
  for(const edge of edges){
    if(edge.used)continue;
    const start=edge.a;
    let e=edge,v=start,points=[v.p];
    while(e&&!e.used){
      e.used=true;
      v=e.a===v?e.b:e.a;points.push(v.p);
      if(v.edges.length!==2||v===start)break;
      e=v.edges.find(next=>!next.used);
    }
    const closed=v===start&&v.edges.length===2;
    (closed?loops:loose).push("M"+points.map(p=>p.join(" ")).join("L")+(closed?"Z":""));
  }
  return {loops:loops.join(""),loose:loose.join("")};
}
