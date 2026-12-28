import {BoxGeometry} from "three";

// The studio has large, unshadowed emitters. Model how much of them each
// cavity can see. Preserve the rounded leading edges and the open louvres.
const shades={
  baffle:"0.005",
  vane:"0.005",
  web:"0.55",
  well:"mix(1.,.006,smoothstep(.001,.011,depth))",
  throat:"mix(1.,.012,smoothstep(.004,.026,depth))"
};
export function shadeIntake(mat,kind){
  if(!(kind in shades))return false;
  mat.customProgramCacheKey=()=>"Intake "+kind;
  mat.onBeforeCompile=shader=>{
    shader.vertexShader="varying vec3 localPoint;\n"+shader.vertexShader.replace("#include <begin_vertex>","#include <begin_vertex>\nlocalPoint=position;");
    const tag="#include <aomap_fragment>";
    shader.fragmentShader="varying vec3 localPoint;\n"+shader.fragmentShader.replace(tag,tag+`
      float span=abs(localPoint.z);
      float setback=.144*span*span+3.25*pow(max(0.,span-.31),3.);
      float depth=localPoint.x-setback+${kind==="well"?".019":".012"};
      float access=${shades[kind]};
      reflectedLight.directDiffuse*=access;
      reflectedLight.indirectDiffuse*=access;
      reflectedLight.directSpecular*=access;
      reflectedLight.indirectSpecular*=access;
    `);
  };
  return true;
}

// Three thin internal screens fit behind the duct webs, ahead of the
// cooling fins. They are part of the display assembly, never the section.
export function screens(){
  // Follow the curved edge of the panel. Its downward-facing return
  // otherwise reflects a strip of studio light across the vane opening.
  const ceiling=new BoxGeometry(.058,.0016,.76,1,1,32).translate(.046,.5724,0);
  const points=ceiling.attributes.position;
  for(let i=0;i<points.count;i++)points.setX(i,points.getX(i)+.205*points.getZ(i)**2);
  ceiling.computeVertexNormals();
  const ducts=[
    ["smartzone-vent-vanes",.061,.574,.110,.808],
    ["front-bumper-lower-grille-duct",.092,.354,.116,.84],
    ["front-bumper-chin-inset",.066,.254,.065,.84]
  ].map(([id,x,y,h,w])=>({id,geometry:new BoxGeometry(.002,h,w).translate(x,y,0)}));
  return [...ducts,{id:"smartzone-vent-vanes",geometry:ceiling}];
}
