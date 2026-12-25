// Work from the installed vertices. No nominal dimensions are supplied to
// either the overlay or DXF. X on the sheet points left on the car and
// Y points forward, as seen looking up from below the selector.
import * as T from "three";
const names=["front-r","front-l","rear-r","rear-l"].map(k=>"centre-console-selector-sleeve-"+k);
const delta=(a,b)=>a.clone().sub(b);
const mid=(a,b)=>a.clone().add(b).multiplyScalar(.5);
const rounded=x=>+x.toFixed(3);
const number=d=>d.toFixed(1);

export function readPattern(meshes){
  const slots=names.map(name=>meshes.find(m=>m.name===name));
  if(slots.some(m=>!m))return null;
  const cloud=slots.map(m=>{
    const attr=m.geometry.getAttribute("position");
    return Array.from({length:attr.count},(_,i)=>new T.Vector3().fromBufferAttribute(attr,i).applyMatrix4(m.matrix));
  });
  // The sleeves are coaxial with the normal of their common mounting
  // plane. Locate the centre of each annulus in that plane, removing
  // dependence on the relative vertex counts of its bevels.
  let centers=cloud.map(pts=>new T.Box3().setFromPoints(pts).getCenter(new T.Vector3()));
  let x,y,n;
  for(let i=0;i<3;i++){
    const [fr,fl,rr,rl]=centers;
    x=delta(mid(fl,rl),mid(fr,rr)).normalize();
    y=delta(mid(fr,fl),mid(rr,rl)).normalize();
    n=x.clone().cross(y).normalize();
    y=n.clone().cross(x);
    centers=cloud.map((pts,j)=>{
      const origin=centers[j],center=origin.clone();
      for(const dir of [x,y,n]){
        let lo=Infinity,hi=-Infinity;
        for(const v of pts){
          const p=v.dot(dir)-origin.dot(dir);
          lo=Math.min(lo,p);hi=Math.max(hi,p);
        }
        center.addScaledVector(dir,(lo+hi)/2);
      }
      return center;
    });
  }
  const holes=cloud.map((pts,j)=>{
    const center=centers[j],d=delta(center,centers[0]);
    const rs=pts.map(v=>{
      const u=delta(v,center);
      return Math.hypot(u.dot(x),u.dot(y))*1000;
    });
    const inner=Math.min(...rs),outer=Math.max(...rs);
    if(!Number.isFinite(inner+outer)||inner<=0||outer<=inner||Math.abs(d.dot(n))>.00001)
      throw new Error("Selector sleeves do not share the drawing plane");
    return {center,x:rounded(d.dot(x)*1000),y:rounded(d.dot(y)*1000),inner:rounded(inner),outer:rounded(outer)};
  });
  return {holes,x,y,width:holes[1].x,length:-holes[2].y};
}

export function mountingDXF({holes,width,length}){
  // Dimensions are model-only. Use separate layers for bores and
  // shoulders, with no fabrication or drill instruction.
  const layers=[["0",7],["BORE",7],["FLANGE",5],["CENTRES",3],["REFERENCE",30]];
  const a=[999,"Polestar 2 MY24 / Shifter carrier / Estimated, unverified",0,"SECTION",2,"HEADER",
    9,"$ACADVER",1,"AC1015",9,"$INSUNITS",70,4,9,"$MEASUREMENT",70,1,0,"ENDSEC",0,"SECTION",
    2,"TABLES",0,"TABLE",2,"LAYER",5,"2",330,0,100,"AcDbSymbolTable",70,layers.length];
  for(const [key,color] of layers)a.push(0,"LAYER",100,"AcDbSymbolTableRecord",100,"AcDbLayerTableRecord",
    2,key,70,0,62,color,6,"CONTINUOUS");
  a.push(0,"ENDTAB",0,"ENDSEC",0,"SECTION",2,"ENTITIES");
  const begin=(type,layer,kind,x,y)=>a.push(0,type,100,"AcDbEntity",8,layer,100,kind,10,rounded(x),20,rounded(y),30,0);
  function line(layer,x,y,u,v){begin("LINE",layer,"AcDbLine",x,y);a.push(11,rounded(u),21,rounded(v),31,0);}
  function text(x,y,size,label){begin("TEXT","REFERENCE","AcDbText",x,y);a.push(40,size,1,label,100,"AcDbText");}
  for(const {x,y,inner,outer} of holes){
    for(const [key,radius] of [["BORE",inner],["FLANGE",outer]]){
      begin("CIRCLE",key,"AcDbCircle",x,y);a.push(40,radius);
    }
    line("CENTRES",x-9,y,x+9,y);line("CENTRES",x,y-9,x,y+9);
  }
  text(-18,35,3.7,"Shifter carrier  /  MY24 Polestar 2");
  text(-18,28,2.6,"ESTIMATED  /  fit unverified  /  mm");
  text(-18,21,2.45,"Underside   +X vehicle left   +Y front");
  text(-6,12,2.2,"Front R");text(width-6,12,2.2,"Front L");
  text(12,3,2.7,number(width)+" mm across");
  text(12,-length/2,2.7,number(length)+" mm along");
  text(12,-length-1,2.35,"Model bore D "+number(holes[0].inner*2));
  const base=-length-22;
  line("REFERENCE",-18,base,82,base);
  for(const x of [-18,82])line("REFERENCE",x,base-2,x,base+2);
  text(10,base+3,2.5,"100 mm scale check");
  a.push(0,"ENDSEC",0,"EOF","");
  return a.join("\n");
}

export function selectorNotes(view,save,active){
  let data=null;
  const $=k=>document.getElementById(k);
  const svg=$("switchMarks");
  function elem(tag,parent,className){
    const e=document.createElementNS("http://www.w3.org/2000/svg",tag);
    e.setAttribute("class",className);
    parent.append(e);return e;
  }
  const rings=names.map(()=>{
    const ring=elem("g",svg,"seat");
    const path=elem("path",ring,"outline");
    elem("path",ring,"cross").setAttribute("d","M-5 0H5M0 -5V5");
    return {ring,path};
  });
  const labels=[1,2].map(end=>{
    const g=elem("g",svg,"leader");
    const line=elem("path",g,"tick");
    const tag=elem("g",g,"dimension");
    const rect=elem("rect",tag,"bg");
    for(const [k,v] of Object.entries({x:-34,y:-10.5,rx:4,width:68,height:21}))rect.setAttribute(k,v);
    const caption=elem("text",tag,"caption");
    return {end,g,line,tag,caption};
  });
  view.pins((w,h)=>{
    const visible=Boolean(data&&active()&&$("switchDims").getAttribute("aria-pressed")==="true");
    svg.style.display=visible?"":"none";
    if(!visible)return;
    const {holes,x:axis,y:up}=data;
    const anchors=holes.map(({center,outer},i)=>{
      const [x,y,z]=view.project(center),{ring,path}=rings[i];
      ring.style.display=Math.abs(z)>1?"none":"";
      ring.setAttribute("transform","translate("+x+" "+y+")");
      let d="";
      for(let j=0;j<40;j++){
        const a=j*Math.PI/20;
        const p=center.clone().addScaledVector(axis,.001*outer*Math.cos(a)).addScaledVector(up,.001*outer*Math.sin(a));
        const [u,v]=view.project(p);
        d+=(j?"L":"M")+(u-x).toFixed(2)+" "+(v-y).toFixed(2);
      }
      path.setAttribute("d",d+"Z");
      return [x,y];
    });
    const [x,y]=anchors[0];
    let prev;
    for(const {end,g,line,tag,caption} of labels){
      const [u,v]=anchors[end],a=(x+u)/2;
      const compact=Math.abs(x-u)<104&&Math.abs(y-v)<32;
      const b=(y+v)/2+(compact?-25:0);
      if(Math.hypot((u-x)/56,(v-y)/56)<1 || a<36||a>w-36||b<16||b>h-16||
        (prev&&Math.abs(prev[0]-a)<73&&Math.abs(prev[1]-b)<26)){g.style.display="none";continue;}
      g.style.display="";prev=[a,b];
      line.setAttribute("d","M"+x+" "+y+"L"+u+" "+v+(compact?"M"+a+" "+(y+v)/2+"V"+(b+8):""));
      tag.setAttribute("transform","translate("+a+" "+b+")");
      caption.textContent=number(end===1?data.width:data.length)+" mm";
    }
  },"selector");
  $("switchDims").onclick=()=>{
    const button=$("switchDims");
    button.setAttribute("aria-pressed",String(button.getAttribute("aria-pressed")!=="true"));
    view.draw();
  };
  $("switchDXF").onclick=()=>{
    if(data)save(new Blob([mountingDXF(data)],{type:"application/dxf"}),"P2-shifter-sleeves-estimate-mm.dxf");
  };
  return {
    measure(meshes){
      data=readPattern(meshes);
      $("switchDXF").disabled=!data;
      $("switchReadout").textContent=data?number(data.length)+" × "+number(data.width)+" mm · Ø "+number(2*data.holes[0].inner):"";
    },
    stats(){return data&&[data.length,data.width,2*data.holes[0].inner];}
  };
}
