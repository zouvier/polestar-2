import * as T from "three";

// These coordinates belong to each part's installed GLB, in metres. Keeping
// them independent of world transforms stops the pattern from sliding when
// a seat travels, a door swings or an assembly is separated.
function surface(mat,slot){
  const ash=slot==="ash";
  const face=slot==="perforated"||slot==="cushion";
  const coordinates=slot==="perforated"?"vec2(-rest.z,rest.y*.951+rest.x*.309)":
    slot==="cushion"?"vec2(-rest.z,rest.x)":"vec2(-rest.z,rest.y+rest.x*.87)";
  mat.customProgramCacheKey=()=>"P2 trim "+slot;
  mat.onBeforeCompile=shader=>{
    const v="varying vec3 p2Rest;\n";
    shader.vertexShader=v+shader.vertexShader.replace("#include <begin_vertex>",
      "#include <begin_vertex>\n p2Rest=position;");
    const grain=`
      vec2 grain=vec2(rest.x+rest.y*.5,-rest.z);
      float along=grain.x+2.*sin(grain.y*.023+grain.x*.022)+.4*sin(grain.y*.061);
      float g=sin(along*.69)+.5*sin(along*1.44)+.34*sin(along*3.76);
      diffuseColor.rgb*=1.+.049*g*(1.-smoothstep(.4,4.,fwidth(along)));
    `;
    const hide=`
      vec2 p=${coordinates};
      // The direction of the short embossed strokes alternates between
      // adjacent bands. The individual holes resolve only at close range.
      float column=floor((p.x+11.)/22.);
      float signX=mod(column,2.)*2.-1.;
      float u=mod(p.x+11.,22.);
      float ribbon=p.y+signX*(u-11.)*.88;
      float k=mod(ribbon+21.,42.);
      float seam=max(.3,min(fwidth(p.y)+fwidth(p.x),8.));
      float light=smoothstep(3.-seam,3.+seam,k)*(1.-smoothstep(18.-seam,18.+seam,k));
      float mask=1.-smoothstep(1.,7.,fwidth(p.x)+fwidth(p.y));
      float stripe=1.+mask*(.041*signX+.106*(light-.5));
      vec2 fine=vec2(p.x+1.18*mod(floor(p.y/2.06),2.),p.y)/vec2(2.36,2.06);
      float d=length(fract(fine)-.5);
      float a=max(.019,.55*length(fwidth(fine)));
      float hole=1.-smoothstep(.193-a,.193+a,d);
      hole=mix(.112,hole,1.-smoothstep(.18,.55,a));
      diffuseColor.rgb*=stripe*(1.-.66*hole);
    `;
    const nap=`
      // Short fibres stay fixed in the rest coordinates through a fold.
      vec3 q=rest*2.7;
      vec3 cell=fract(floor(q)*vec3(.1031,.1030,.0973));
      cell+=dot(cell,cell.zyx+33.33);
      float n=fract((cell.x+cell.y)*cell.z);
      diffuseColor.rgb*=1.+(n-.5)*.37*(1.-smoothstep(.47,1.76,length(fwidth(q))));
    `;
    const leather=`
      float fine=sin(rest.x*5.+rest.y*6.5)*sin(rest.z*7.3+rest.y*2.);
      diffuseColor.rgb*=1.+.022*fine*(1.-smoothstep(.18,1.,length(fwidth(rest))));
    `;
    shader.fragmentShader=v+shader.fragmentShader.replace("#include <color_fragment>",
      "#include <color_fragment>\n{ vec3 rest=p2Rest*1000.;\n"+(ash?grain:slot==="nap"?nap:face?hide:leather)+"\n}");
  };
}

const $=id=>document.getElementById(id);
const valid=v=>/^#[a-fA-F0-9]{6}$/.test(v);
export async function configuration(palette,refresh){
  const maps={};
  await Promise.all(Object.entries(palette.trim||{}).map(async ([slot,raw])=>{
    const map=await new T.TextureLoader().loadAsync("data:image/png;base64,"+raw);
    map.name="Zinc Nappa · "+slot;
    map.colorSpace=T.SRGBColorSpace;
    map.wrapS=map.wrapT=T.RepeatWrapping;
    map.flipY=false;
    map.anisotropy=4;
    maps[slot]=map;
  }));
  const {exterior,interior}=palette;
  const state={paint:palette.paint,seats:palette.seats};
  const storage="p2.v2.appearance."+state.paint+"."+state.seats;
  const options={paint:exterior,seats:interior};
  try{
    const old=JSON.parse(localStorage.getItem(storage));
    for(const k in options)if(options[k].some(v=>v.id===old?.[k])||valid(old?.[k]))state[k]=old[k];
  }catch{/* Local files can be opened with disabled storage. */}
  const chosen=k=>options[k].find(v=>v.id===state[k])||
    {...options[k][0],id:"custom",hex:state[k],name:"Custom "+state[k].toUpperCase()};
  function sync(){
    for(const k in state){
      const active=chosen(k);
      $(k+"Name").textContent=active.name;
      $(k+"Picker").value=active.hex;
      $(k+"Hex").value=active.hex;
      for(const item of $(k+"Choices").querySelectorAll("button"))
        item.setAttribute("aria-pressed",String(active.id===item.dataset.finish));
    }
    $("paintDot").style.setProperty("--paint",chosen("paint").hex);
    $("ashName").textContent=chosen("seats").ash.name+" trim";
    $("seatDescription").textContent=chosen("seats").nappa?
      "Zinc-style leather with perforated inserts. Ventilation hardware and the exact stitch pattern are unverified.":
      "WeaveTech colour study on the same seat geometry.";
  }
  function set(k,id){
    state[k]=id;
    try{localStorage.setItem(storage,JSON.stringify(state));}catch{}
    sync();refresh();
  }
  for(const [k,choices] of Object.entries(options)){
    for(const v of choices){
      const b=document.createElement("button");
      b.dataset.finish=v.id;
      b.textContent=v.name.replace(" WeaveTech","");
      b.title=v.name+" · "+v.hex.toUpperCase();
      b.style.setProperty("--paint",v.hex);b.onclick=()=>set(k,v.id);
      $(k+"Choices").append(b);
    }
    const picker=$(k+"Picker"),entry=$(k+"Hex");
    picker.oninput=()=>set(k,picker.value);
    const commit=()=>{const id=entry.value.trim().toLowerCase();
      if(valid(id))set(k,id);else sync();};
    entry.onchange=commit;
    entry.onkeydown=e=>{if(e.key==="Enter"){commit();entry.blur();}};
  }
  $("resetPaint").onclick=()=>{
    state.seats=palette.seats;set("paint",palette.paint);
  };
  sync();
  function swatch(r){
    const id=r.finish_role;
    if(!id)return null;
    if(id==="paint")return chosen("paint");
    const skin=chosen("seats");
    if(id==="ash"||id==="stitch")return skin[id];
    if(id==="nap"&&skin.nap)return skin.id==="custom"?{...skin,roughness:skin.nap.roughness}:{...skin.nap,nappa:skin.nappa};
    return skin;
  }
  function dress(mat,r){
    const c=swatch(r),slot=r.finish_role;
    if(!c)return;
    mat.color.set(c.hex);mat.name=c.name;mat.roughness=c.roughness;mat.metalness=c.metalness;
    const tile=r.trim_tile||slot;
    if(c.nappa&&r.uv&&maps[tile]){
      mat.map=maps[tile];
      mat.bumpMap=maps[tile];
      mat.bumpScale=.000105;
    }else if(slot==="ash"||c.nappa)surface(mat,slot);
  }
  return {state,dress,swatch};
}
