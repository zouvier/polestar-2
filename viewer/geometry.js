import {restoreSTL} from "./part-stl.js";
import {spreadOffset} from "./spread-path.js";
import {unpackIndices} from "./preview-indices.js";
import * as T from "three";

export const mm=({x,y,z})=>[x*1000,-z*1000,y*1000];
export const world=([x,y,z])=>new T.Vector3(x*.001,z*.001,-y*.001);
// The single-file viewer always uses its own inert templates. A separate
// loopback preview can request verified groups of these same gzip blocks.
const pages=new Map();
let directory;
async function groupBytes(id){
  if(!directory)directory=JSON.parse(document.getElementById("groups").textContent);
  const [index,start,end]=directory.entries[Number(id.slice(1))];
  const hash=directory.files[index];
  if(!/^b\d+$/.test(id)||!/^[0-9a-f]{64}$/.test(hash))throw Error("Unknown geometry group");
  const bytes=await verifiedBytes(hash);
  if(!(start>=0&&start<end&&end<=bytes.length))throw Error("Bad geometry offsets");
  return bytes.subarray(start,end);
}
function embeddedBytes(block){
  const text=block.content.firstChild.data;
  if(Uint8Array.fromBase64)return Uint8Array.fromBase64(text);
  const s=atob(text),bytes=new Uint8Array(s.length);
  for(let i=0;i<s.length;i++)bytes[i]=s.charCodeAt(i);
  return bytes;
}
export async function verifyHash(bytes,hash){
  const check=new Uint8Array(await crypto.subtle.digest("SHA-256",bytes));
  if(Array.from(check,v=>v.toString(16).padStart(2,"0")).join("")!==hash)
    throw Error("Model data changed. Reload this page.");
  return bytes;
}
export function verifiedBytes(hash){
  if(!/^[a-f0-9]{64}$/.test(hash))throw Error("Invalid geometry hash");
  let result=pages.get(hash);
  if(!result){
    result=(async()=>{
      const block=globalThis.document?.getElementById("asset-"+hash);
      if(block)return verifyHash(embeddedBytes(block),hash);
      if(globalThis.document&&!document.getElementById("groups"))throw Error("Embedded model data unavailable");
      const response=await fetch("blocks/"+hash+".bin",{mode:"same-origin",credentials:"omit"});
      if(!response.ok)throw Error("Geometry group unavailable");
      return verifyHash(new Uint8Array(await response.arrayBuffer()),hash);
    })();
    pages.set(hash,result);
    result.catch(()=>pages.delete(hash));
  }
  return result;
}
export function previewIndex(){
  const groups=document.getElementById("groups");
  if(!groups)return JSON.parse(document.getElementById("preview").textContent);
  directory??=JSON.parse(groups.textContent);
  return directory.preview;
}
// Adjacent cabin parts often share one compressed block. Let the bounded
// loaders start different blocks first instead of waiting on the same fetch.
// Only request order changes. Display order still comes from the catalogue.
export function previewOrder(records){
  if(!directory)return records;
  const seen=new Set(),first=[],rest=[];
  for(const r of records){
    const group=directory.entries?.[Number(r.blob.slice(1))]?.[0];
    (seen.has(group)?rest:first).push(r);
    seen.add(group);
  }
  return first.concat(rest);
}
export async function unpack(id){
  const block=document.getElementById(id);
  return inflate(block?embeddedBytes(block):await groupBytes(id));
}
export async function inflate(bytes){
  const stream=new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}
// The same initial preview is embedded or streamed. Keep it out of the
// exact geometry cache used by the STL correction and surface check paths.
export async function loadPreview({hash}){
  if(!/^[0-9a-f]{64}$/.test(hash))throw Error("Invalid preview hash");
  return inflate(await verifiedBytes(hash));
}
export function previewGeometry(record,bytes,range,encoding="raw"){
  if(encoding!=="raw"&&encoding!=="delta16")throw Error("Unknown preview index encoding");
  if(!Array.isArray(range)||(range.length!==3&&range.length!==4))throw Error("Invalid preview range");
  const [start,n,count]=range,precise=range.length===4?range[3]:0;
  // The encoder remaps to at most 65535 vertices. Bound index work too,
  // even without source counts. Allow up to 12 MiB of compact indices per part.
  if(!Number.isSafeInteger(start)||start<0||start%4||
     !Number.isInteger(n)||n<3||n>65535||
     !Number.isInteger(count)||count<=0||count%3||count>3*2**21||
     (record.v!==undefined&&(!Number.isSafeInteger(record.v)||n>record.v))||
     (record.i!==undefined&&(!Number.isSafeInteger(record.i)||record.i%3||count>record.i)))
    throw Error("Invalid preview range");
  if(!Number.isInteger(precise)||precise<0||precise>n)throw Error("Invalid preview position count");
  // All lengths are relative to this view, which may end inside a larger buffer.
  const size=n*(9+(record.uv?8:0)+(record.color?4:0))+count*2;
  const needed=precise?4*Math.ceil(size/4)+14*precise:size;
  if(!ArrayBuffer.isView(bytes)||needed>bytes.byteLength-start)throw RangeError("Invalid preview size");
  // The GPU positions and sparse corrections use the same float32 endpoints.
  const valid=v=>v?.length===3&&Number.isFinite(v[0])&&Number.isFinite(v[1])&&Number.isFinite(v[2]);
  if(!valid(record.min)||!valid(record.max))throw Error("Invalid preview bounds");
  const min=Array.from(record.min,Math.fround),max=Array.from(record.max,Math.fround);
  if(!valid(min)||!valid(max)||record.min.some((x,k)=>x>record.max[k]))throw Error("Invalid preview bounds");
  let offset=start;
  const geo=new T.BufferGeometry();
  function take(Type,length){
    const data=new Type(bytes.buffer,bytes.byteOffset+offset,length);
    offset+=data.byteLength;
    return data;
  }
  if(record.uv){
    const uv=take(Float32Array,n*2);
    geo.setAttribute("uv",new T.BufferAttribute(uv,2));
  }
  const q=take(Uint16Array,n*3),pos=new Float32Array(q.length);
  for(let i=0;i<q.length;i++){
    const k=i%3;
    pos[i]=q[i]===65535?max[k]:record.min[k]+q[i]/65535*(record.max[k]-record.min[k]);
  }
  geo.setAttribute("position",new T.BufferAttribute(pos,3));
  const indices=encoding==="delta16"?unpackIndices(take(Uint8Array,2*count)):take(Uint16Array,count);
  for(let i=0;i<count;i++)if(indices[i]>=n)throw Error("Invalid preview index");
  geo.setIndex(new T.BufferAttribute(indices,1));
  geo.setAttribute("normal",new T.BufferAttribute(take(Int8Array,n*3),3,true));
  if(record.color)geo.setAttribute("color",new T.BufferAttribute(take(Uint8Array,n*4),4,true));
  if(precise!==0){
    // Sparse source positions follow the padded attributes. Leave the
    // compact GPU layout unchanged and accept old three-field ranges.
    offset+=(4-offset%4)%4;
    const points=take(Float32Array,3*precise),ids=take(Uint16Array,precise);
    for(let i=0;i<precise;i++){
      if(ids[i]>=n||(i&&ids[i]<=ids[i-1]))throw Error("Invalid preview vertex");
      for(let k=0;k<3;k++){
        const x=points[3*i+k];
        if(!(x>=min[k]&&x<=max[k]))throw Error("Invalid preview coordinate");
        pos[3*ids[i]+k]=x;
      }
    }
  }
  geo.boundingBox=new T.Box3(new T.Vector3(...min),new T.Vector3(...max));
  geo.boundingSphere=geo.boundingBox.getBoundingSphere(new T.Sphere());
  return geo;
}
export async function geometry(record){
  return decodeGeometry(record,await unpack(record.blob));
}
export function decodeGeometry(record,b){
  let offset=0;
  const geo=new T.BufferGeometry(),n=record.v*3;
  for(const name of ["position","normal"]){
    const f=new Float32Array(n),u=new Uint32Array(f.buffer);
    for(let k=0;k<3;k++){
      let prev=0,p=offset+k*record.v;
      for(let j=k;j<n;j+=3,p++){
        prev^=b[p]|(b[p+n]<<8)|(b[p+2*n]<<16)|(b[p+3*n]<<24);
        u[j]=prev;
      }
    }
    offset+=4*n;
    geo.setAttribute(name,new T.BufferAttribute(f,3));
  }
  if(record.color){
    geo.setAttribute("color",new T.BufferAttribute(b.slice(offset,offset+record.v*4),4,true));
    offset+=record.v*4;
  }
  if(record.uv){
    const size=record.v*8;
    const uv=b.slice(offset,offset+size);
    geo.setAttribute("uv",new T.BufferAttribute(new Float32Array(uv.buffer,uv.byteOffset,record.v*2),2));
    offset+=size;
  }
  const index=record.v<65536?new Uint16Array(record.i):new Uint32Array(record.i);
  let last=0;
  for(let j=0;j<index.length;j++){
    let v=0,shift=0,c;
    do{
      if(offset>=b.length||shift>28)throw Error("Invalid triangle stream");
      c=b[offset++];v|=(c&127)<<shift;shift+=7;
    }while(c&128);
    last+=(v>>>1)^-(v&1);
    if(last<0||last>=record.v)throw Error("Index outside component");
    index[j]=last;
  }
  if(offset!==b.length)throw Error("Invalid block size");
  geo.setIndex(new T.BufferAttribute(index,1));
  geo.boundingBox=new T.Box3(new T.Vector3(...record.min),new T.Vector3(...record.max));
  geo.boundingSphere=geo.boundingBox.getBoundingSphere(new T.Sphere());
  return geo;
}

// Rigid registration uses homogeneous world matrices in GLB axes. Child
// tracks are in the unposed vehicle frame and follow the door's full motion.
export function poseMatrices({tracks,channels,release,playback},values){
  const poses={};
  function pose(key){
    if(poses[key])return poses[key];
    const channel=key.split("/")[0],parent=channels[channel].parent;
    const angle=values[channel];
    // Always source a full rigid transform. The latch study has a finer
    // sampling interval over the short roll-out than the rest of the door.
    const fine=release?.[key]?.[Math.round(angle*100)];
    const row=playback?.[key]?.[Math.round(angle*10)];
    const sample=Number.isInteger(angle)?tracks[key][angle]:
      fine||(row&&{q:row,mm:[row[4],row[5],row[6]]});
    if(!sample)throw Error("Pose outside the sampled range for "+key);
    const {q:[x,y,z,w],mm}=sample;
    const m=new T.Matrix4().makeRotationFromQuaternion(new T.Quaternion(x,z,-y,w)).setPosition(world(mm));
    if(parent)m.premultiply(pose(parent));
    return poses[key]=m;
  }
  for(const k of Object.keys(tracks))pose(k);
  return poses;
}
// Reuse the same rest registration for animation, travel framing and picks.
// A linked mechanism (both ends of a strut, a hinge and its pins) shares
// one vehicle-frame translation. A fitted panel carries its own local seat.
export function posedMatrix(mesh,r,poses,m=new T.Matrix4()){
  if(r.motion_track)m.copy(poses[r.motion_track]);else m.identity();
  const seat=mesh.userData?.seat;
  if(seat){
    if(mesh.userData.linkage)m.premultiply(seat);
    else m.multiply(seat);
  }
  return m;
}
export function position(mesh,r,poses,explode,stack){
  const m=posedMatrix(mesh,r,poses,mesh.matrix);
  if(explode||stack){
    const t=world(r.explode_mm).multiplyScalar(explode/100).addScaledVector(world(r.stack_mm),stack/100);
    if(r.spread_path_mm)t.add(world(spreadOffset(r.spread_path_mm,explode/100,stack/100)));
    // In the last fifth of Within, pass the trailing bushes forward of
    // the lock plugs only near full opening and with the glass near the
    // top of its stroke. The lock, keeper and loom stay registered.
    if(stack>80&&(r.component_id==="window-lifts-front-door-trailing-lift-carriage-glass-bush-l"||
                  r.component_id==="window-lifts-front-door-trailing-lift-carriage-glass-bush-r")){
      const door=poses[r.assembly_id].elements,glass=m.elements,rad=Math.PI/180;
      // Half the rotation trace minus one half gives the door cosine.
      // The glass axis is horizontal. Dotting the two up vectors removes
      // the parent rotation and gives the relative glass cosine on either hand.
      const swing=(door[0]+door[5]+door[10]-1)/2;
      const lift=door[4]*glass[4]+door[5]*glass[5]+door[6]*glass[6];
      const opening=T.MathUtils.clamp((.5-swing)/(.5-Math.cos(64*rad)),0,1);
      const raised=T.MathUtils.clamp((lift-Math.cos(7*rad))/(Math.cos(5*rad)-Math.cos(7*rad)),0,1);
      t.x-=.012*((stack-80)/20)*opening*raised;
    }
    m.elements[12]+=t.x;m.elements[13]+=t.y;m.elements[14]+=t.z;
  }
  mesh.matrixWorldNeedsUpdate=true;
}
export function finish(m,vertexColors,selected=false,record,styling){
  const {baseColorFactor:[r,g,b,opacity],roughnessFactor,metallicFactor}=m.pbrMetallicRoughness;
  const glazing=m.name==="Tinted glass"||m.name==="Panoramic";
  const mat=new T.MeshStandardMaterial({
    name:m.name,color:new T.Color(r,g,b),vertexColors,roughness:roughnessFactor,metalness:metallicFactor,
    side:m.doubleSided?T.DoubleSide:T.FrontSide,opacity:glazing?(m.name==="Tinted glass"?.945:.989):opacity,transparent:m.alphaMode==="BLEND",
    depthWrite:glazing||m.alphaMode!=="BLEND",emissive:new T.Color(...(m.emissiveFactor||[0,0,0]))
  });
  if(glazing&&!selected){
    // Laminated surfaces retain a soft studio reflection, even where the
    // direct sources hit the glass at a grazing angle. Leave depth writes
    // enabled so contact shadows use the outer pane rather than a seat.
    mat.customProgramCacheKey=()=>"P2 glazing";
    mat.onBeforeCompile=shader=>{
      const tag="#include <opaque_fragment>";
      shader.fragmentShader=shader.fragmentShader.replace(tag,`
        vec3 eye=isOrthographic?vec3(0.,0.,1.):normalize(vViewPosition);
        float grazing=pow(1.-clamp(dot(normal,eye),0.,1.),4.);
        vec3 reflected=inverseTransformDirection(reflect(-eye,normal),viewMatrix);
        float sky=smoothstep(-.12,.9,reflected.y);
        float band=smoothstep(.04,.26,reflected.y)*(1.-smoothstep(.27,.43,reflected.y));
        vec3 tone=vec3(.011,.016,.022)+vec3(.013,.022,.030)*(sky+.6*band);
        outgoingLight=(tone+.31*outgoingLight/(.7+outgoingLight*5.))*(1.+1.32*grazing);
        diffuseColor.a=mix(diffuseColor.a,1.,grazing);
      `+tag);
    };
  }
  if(record&&styling)styling.dress(mat,record);
  if(vertexColors && (record?.finish_role==="paint"||m.name==="Magnesium")){
    // The P2 paint channel carries the sampled accessibility of the
    // flange and recess. Ambient reflections share the same occlusion.
    mat.customProgramCacheKey=()=>"P2 paint AO";
    mat.onBeforeCompile=shader=>{
      const tag="#include <aomap_fragment>";
      shader.fragmentShader=shader.fragmentShader.replace(tag,tag+`
        float access = clamp(vColor.r,0.0,1.0);
        float occlusion = pow(access,.63);
        reflectedLight.directDiffuse *= 1.0/max(occlusion,.12);
        reflectedLight.indirectDiffuse *= 1.0/max(occlusion,.12);
        reflectedLight.indirectSpecular *= occlusion;
        reflectedLight.directSpecular *= occlusion;
        reflectedLight.indirectDiffuse *= occlusion;
      `);
    };
  }
  if(selected){
    mat.color.lerp(new T.Color(0xf09a19),.81);
    mat.emissive.add(new T.Color(0x713800));
    mat.transparent=false;mat.opacity=1;mat.depthWrite=true;
  }
  return mat;
}

// Export the immutable vertex buffer, never a world, clipping or pose matrix.
export async function binarySTL(geo,record){
  if(!record.mm)throw Error("This build has no STL for "+record.component_id);
  const data=restoreSTL(geo.getAttribute("position").array,geo.index.array,await unpack(record.mm));
  return checkedSTL(data,record);
}
export function checkedSTL(data,record){
  if(record.stl_crc32!==undefined){
    const table=new Uint32Array(256);
    for(let i=0;i<256;i++){
      let v=i;
      for(let j=0;j<8;j++)v=(v>>>1)^(v&1?0xedb88320:0);
      table[i]=v;
    }
    let crc=-1;
    for(let i=0;i<data.length;i++)crc=table[(crc^data[i])&255]^(crc>>>8);
    if((~crc>>>0)!==record.stl_crc32)throw Error("Installed STL did not match the component catalogue");
  }
  return new Blob([data],{type:"model/stl"});
}
