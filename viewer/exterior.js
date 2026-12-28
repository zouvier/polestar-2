import {isFrontDetail,seatFrontDetail} from "./front-detail.js";
import {shadeIntake,screens} from "./intake.js";
import {fitInterior} from "./interior-fit.js";
import {BackSide,BufferAttribute,BufferGeometry,Mesh,TextureLoader,SRGBColorSpace,LinearFilter} from "three";
import {verifiedBytes,inflate} from "./geometry.js";
import {decodeExterior} from "./exterior-codec.js";
import {seatAttachment} from "./attachments.js";

// The material palette belongs to the viewer. Surface groups bind to existing
// records so a click still opens a part from the component catalogue.
const finishes={
  baffle:"Wheel liner",vane:"Wheel liner",well:"Gloss black",web:"Wheel liner",throat:"Wheel liner",
  paint:"Magnesium",badge:"Magnesium",black:"Weather seal",gloss:"Gloss black",grille:"Wheel liner",
  cladding:"Textured sill",chrome:"Diamond cut",lens:"Clear polycarbonate",drl:"Daytime LED",
  reflector:"Satin trim",lampBlack:"Optical housing",sensor:"Gloss black",glass:"Tinted glass",
  roof:"Panoramic",mirror:"Mirror",seal:"Weather seal",red:"Light blade",tailLens:"Smoke polycarbonate",
  smoked:"Smoked lens",projector:"Headlamp lens",atlas:"Gloss black",reverseAtlas:"Gloss black"
};

async function texture(hash,color){
  const url=URL.createObjectURL(new Blob([await verifiedBytes(hash)],{type:color?"image/webp":"image/png"}));
  try{
    const map=await new TextureLoader().loadAsync(url);
    if(color)map.colorSpace=SRGBColorSpace;
    map.flipY=true;map.generateMipmaps=false;map.minFilter=LinearFilter;
    return map;
  }finally{URL.revokeObjectURL(url);}
}

function surface(mat,kind,base,mask){
  if(shadeIntake(mat,kind))return;
  // A mirrored insert can have its visible surface on the reverse side.
  if(kind==="reverseAtlas"){mat.side=BackSide;kind="atlas";}
  const pane=kind==="glass"||kind==="roof",lens=kind==="lens"||kind==="tailLens";
  const lit=kind==="red"||kind==="drl";
  if(!pane&&!lens&&!lit&&!["paint","atlas","smoked"].includes(kind))return;
  mat.map=base;
  const previous=mat.onBeforeCompile,key=mat.customProgramCacheKey();
  mat.customProgramCacheKey=()=>"Exterior "+kind+" "+key;
  mat.onBeforeCompile=(shader,renderer)=>{
    const output="#include <opaque_fragment>";
    if(lit)shader.fragmentShader=shader.fragmentShader.replace(output,"vec3 passive=outgoingLight;\n"+output);
    previous.call(mat,shader,renderer);
    shader.uniforms.exteriorMask={value:mask};
    const effect=pane?
      "diffuseColor.a=mix(diffuseColor.a,1.,smoothstep(.7,.97,channels.a));":
      lens?"diffuseColor.a=channels.a;":
      kind==="paint"?"diffuseColor.rgb=mix(texel,diffuseColor.rgb,channels.r);":
      lit?"diffuseColor.rgb*=texel;":"diffuseColor.rgb=texel;";
    shader.fragmentShader="uniform sampler2D exteriorMask;\n"+shader.fragmentShader.replace("#include <map_fragment>",`
      vec4 channels=texture2D(exteriorMask,vMapUv);
      vec3 texel=texture2D(map,vMapUv).rgb;
      ${effect}
    `);
    if(lit){
      const channel=kind==="red"?"channels.b":"channels.g";
      shader.fragmentShader=shader.fragmentShader
        .replace("#include <emissivemap_fragment>","#include <emissivemap_fragment>\n totalEmissiveRadiance*="+channel+";")
        .replace(output,"outgoingLight=mix(passive,outgoingLight,"+channel+");\n"+output);
    }
  };
}

// Only the exterior surfaces represented by the display package are
// replaced. Keep the concealed mechanisms, wiring and mountings, including
// those catalogued with an outer panel rather than an internal assembly.
const skins=new Set(["Panels","Door frames","Side glass","Greenhouse","Glazing seals","Body","Badges"]);
const fittings={
  "Cowl hardware":/^cowl-hardware-wiper-(?!arm-|arm$|blade-|washer-jet|pivot-[lr]$)/,
  "Front bumper":/^front-bumper-(fascia-|.*parking-(?!sensor)|front-flank-sensor-(?!face|ring))/,
  "Rear bumper":/^rear-bumper-(plate-(?!light)|apron-|kick-|.*harness|.*sensor-(?!face|ring))/,
  "Cladding":/^cladding-.*-(clip|support|spring|pin)-/,
  "Mirrors":/^mirrors-mirror-(.*-lead|.*-loom|.*-connector|.*-retainer|.*-screw|mounting-plate|cast-carrier)/,
  "Headlights":/^headlights-lamp-(service|access|harness|socket)/,
  "Tail lamps":/^tail-lamps-(lamp-stay-|liftback-upper-lamp-lead)/,
  "SmartZone":/^smartzone-(shield-(lower|side)-screw)/
};
export function retain(r){
  if(r.layer!=="exterior"||isFrontDetail(r.component_id))return true;
  const fitting=fittings[r.class];
  return fitting?fitting.test(r.component_id):!skins.has(r.class);
}

export async function loadExterior(src,material){
  const block=document.getElementById("exterior");
  if(!block)return null;
  const {version,layout,geometry,base,mask}=JSON.parse(block.textContent);
  if(version!==1||!layout?.length||layout.length>4096||!geometry?.length||geometry.length>32)
    throw Error("Invalid exterior manifest");
  const buffer=async()=>{
    const chunks=await Promise.all(geometry.map(verifiedBytes));
    const packed=new Uint8Array(await new Blob(chunks).arrayBuffer());
    return decodeExterior(await inflate(packed),layout);
  };
  const [data,color,channels]=await Promise.all([buffer(),texture(base,true),texture(mask,false)]);
  const records=new Map(src.layers.exterior.map(r=>[r.component_id,r]));
  const materials=new Map(src.materials.map((m,i)=>[m.name,i]));
  const fixed=data.map(({position,normal,uv,index,material:kind,id})=>{
    const r=records.get(id),mat=materials.get(finishes[kind]);
    if(!r||mat===undefined)throw Error("Unknown exterior component or finish");
    const g=new BufferGeometry();
    for(const [name,a,width] of [["position",position,3],["normal",normal,3],["uv",uv,2]])
      g.setAttribute(name,new BufferAttribute(a,width));
    g.setIndex(new BufferAttribute(index,1));
    g.computeBoundingBox();g.computeBoundingSphere();
    const m=new Mesh(g,null);
    m.name=id;m.userData.record=r;m.matrixAutoUpdate=false;
    const optic=kind==="red"?r.optic||"outer":kind==="drl"?"daytime":kind==="projector"?r.optic:"";
    m.userData.finish={...r,mat,optic,color:false,finish_role:kind==="paint"||kind==="badge"?"paint":"",skin:kind};
    return m;
  });
  for(const {id,geometry} of screens()){
    const r=records.get(id),m=new Mesh(geometry,null);
    m.name=id;m.matrixAutoUpdate=false;m.userData.record=r;
    m.userData.finish={...r,mat:materials.get(finishes.baffle),optic:"",color:false,finish_role:"",skin:"baffle"};
    fixed.push(m);
  }
  const variants=new WeakMap();
  let attached=[];
  function attach(mesh){
    const r=mesh.userData.record;
    if(variants.has(mesh))return variants.get(mesh);
    const geo=seatFrontDetail(r,seatAttachment(r,mesh.geometry));
    const m=new Mesh(geo,mesh.material);
    m.name=mesh.name;m.matrixAutoUpdate=false;m.userData.record=r;
    fitInterior(r,m);
    if(geo===mesh.geometry&&!m.matrix.elements.slice(12,15).some(Boolean)){
      variants.set(mesh,mesh);
      return mesh;
    }
    if(r.component_id==="front-bumper-front-tow-eye-cap-r")m.userData.finish={...r,color:true};
    if(geo!==mesh.geometry)mesh.geometry.addEventListener("dispose",()=>geo.dispose());
    variants.set(mesh,m);
    return m;
  }
  return {
    apply(mat,kind){surface(mat,kind,color,channels);},
    compose(meshes){
      attached=meshes.filter(m=>retain(m.userData.record)).map(attach);
      return fixed.concat(attached);
    },
    release(){attached=[];},
    signals(){
      for(const m of fixed)if(m.userData.finish.signal)m.material=material(m.userData.finish);
    },
    tint(){
      for(const m of fixed)m.material=material(m.userData.finish);
      for(const m of attached)m.material=material(m.userData.finish||m.userData.record);
    },
    stats(){return {groups:data.length,screens:fixed.length-data.length,retained:attached.length,
      lit:fixed.filter(m=>m.userData.finish.signal&&m.material.emissive.r>3).map(m=>m.name),
      triangles:layout.reduce((s,g)=>s+g[1]/3,0)};}
  };
}
