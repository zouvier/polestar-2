import {BufferAttribute,BufferGeometry} from "three";
import {shapeSide} from "./shape-side.js";
import {shapeEnds} from "./shape-ends.js";
import {shapeProfile} from "./shape-profile.js";
import {shapeFascia} from "./shape-fascia.js";
import {shapeBonnet} from "./shape-bonnet.js";
import {shapeQuarter} from "./shape-quarter.js";
import {guardShape} from "./shape-guard.js";

// Include the short returns and fittings behind the fascia and front wings.
const backing=/^(end-supports|front-compartment)-/;
const lower=/^(panels|cladding|markings|badges|closure-structure|front-bumper|rear-bumper|smartzone|headlights|tail-lamps)-/;

// The source mesh stays in the original cache, including when a full-detail
// selection replaces one preview mesh. Only positions and normals can change.
export function bodyView(makeMesh){
  const views=new WeakMap();
  return function display(mesh){
    const r=mesh.userData.record;
    if(!r||r.layer!=="exterior"&&r.layer!=="cabin")return mesh;
    if(r.max?.[1]<=.71&&!lower.test(r.component_id)&&
       !(r.min?.[0]<.6&&backing.test(r.component_id))&&
       !(r.min?.[0]<1.34&&r.component_id.startsWith("wheel-wells-front-")))return mesh;
    if(views.has(mesh))return views.get(mesh);

    const source=mesh.geometry,copy=new BufferGeometry();
    copy.setIndex(source.index);
    for(const [name,attr] of Object.entries(source.attributes)){
      if(name==="normal"&&attr.normalized){
        const f=new BufferAttribute(new Float32Array(3*attr.count),3);
        for(let i=0;i<attr.count;i++)f.setXYZ(i,attr.getX(i),attr.getY(i),attr.getZ(i));
        copy.setAttribute(name,f);
      }else copy.setAttribute(name,name==="position"||name==="normal"?attr.clone():attr);
    }
    const side=shapeSide(r,copy),ends=shapeEnds(r,copy),profile=shapeProfile(r,copy);
    const fascia=shapeFascia(r,copy),bonnet=shapeBonnet(r,copy),quarter=shapeQuarter(r,copy);
    if(!side&&!ends&&!profile&&!fascia&&!bonnet&&!quarter){
      views.set(mesh,mesh);
      return mesh;
    }
    guardShape(source,copy);
    copy.computeBoundingBox();
    copy.computeBoundingSphere();
    const twin=makeMesh(r,copy);
    views.set(mesh,twin);
    // Shared immutable buffers live as long as their source geometry.
    source.addEventListener("dispose",()=>copy.dispose());
    return twin;
  };
}
