import {isPack} from "./battery.js";

const pair=part=>["l","r"].map(side=>"underbody-"+part+"-"+side);
const flaps=new Set(["rear-service-panel","service-flap-keeper","service-flap-screw"].flatMap(pair));
const shields=new Set([
  "underbody-centre-underfloor","underbody-rear-axle-shield",
  ...["rocker-undertray","sill-undertray-return","aft-return-cap"].flatMap(pair),...flaps
]);

// Simplified seats intersect each service screw. Use the original
// seats with that selection, preserving the preview's other meshes and IDs.
export function previewOriginals(chosen,needed){
  if(!chosen)return [];
  const screw=/^underbody-service-flap-screw-([lr])$/.exec(chosen.component_id);
  if(!screw)return [chosen];
  return [chosen,...needed.filter(r=>r.component_id==="underbody-rear-axle-shield"||
    r.component_id==="underbody-rear-service-panel-"+screw[1])];
}

// Compute once per pose, then add to the fresh world matrices.
export function underfloorMotion({mode,pack,isolated,compare,explode,stack}){
  const whole=mode==="car"||(mode==="battery"&&pack==="car");
  const underbody=isolated?.field==="assembly_id"&&isolated.id==="underbody";
  if(compare||!stack||(!underbody&&(!whole||isolated)))return null;

  const w=stack/100,shared=Math.min(explode/100,w);
  // Keep each screw, panel and keeper on the shield bore until the tip
  // drops 262 * .08 = 20.96 mm below its start. Rejoin normal spread at 16%.
  const hold=Math.max(0,Math.min(w,.16-w));
  // The pack clears the rear deflectors with a short forward shift, then
  // recenters. Assembly spacing already makes some room below the cabin.
  const forward=Math.min(600*w,6,12*(1-w));
  const drop=660*w-330*shared;
  // Lead the lateral returns for the first 5%, follow the tray's 117 mm
  // descent and account for the 342 - 252 mm difference in assembly travel.
  const lower=drop+Math.min(1100*w,55)+117*w-90*shared;
  return (mesh,r)=>{
    const m=mesh.matrix.elements;
    if(!underbody&&isPack(r)){
      m[12]-=forward*.001;
      m[13]-=drop*.001;
    }else if(shields.has(r.component_id)){
      if(!underbody)m[13]-=lower*.001;
      // Vehicle lateral +Y maps to world -Z. Cancel just the held travel.
      if(hold&&flaps.has(r.component_id))m[14]+=r.stack_mm[1]*.001*hold;
    }
  };
}
