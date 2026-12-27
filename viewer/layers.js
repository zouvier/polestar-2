// Keep the grouping used for on-demand transport identical to the scene.
const concealed=new Set(["Closure structure","Door structure","Pillar hardware","Door hardware",
  "Jambs","Aperture supports","Hatch linkage","Subframes","End supports","Battery","Battery modules","Battery thermal","Battery disconnect","Drivetrain",
  "Suspension","Front compartment","Bonnet hardware","Hood fittings"]);
// The cowl and its two end covers are visible below the parked wipers.
export function exposedCowl(id){
  return id==="front-compartment-lower-windscreen-cowl"||/^front-compartment-cowl-corner-cover-[lr]$/.test(id);
}
export function hiddenStructure(layer,r){
  if(layer!=="exterior"||!concealed.has(r.class))return false;
  if(r.class==="Jambs"||r.class==="Door structure"||exposedCowl(r.component_id))return false;
  return r.class!=="Aperture supports"||!/jamb|sill|pillar|wheelhouse|liner|arch|hinge post|shut face/i.test(r.component);
}
