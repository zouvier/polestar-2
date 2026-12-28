// Part of the lining is catalogued with the body. Keep the surfaces seen
// through a window or from the seats, including the edges at the door
// pockets, pillars, dashboard and rear glass. Leave buried parts on demand.
export function cabinSurround({component_id:id,class:group}){
  switch(group){
    case "Door trim":
    case "Door seals":return true;
    case "Door hardware":return /-door-(carrier-|post-clip-|latch-|lock-loom-feed-clip-)/.test(id);
    case "Pillar hardware":return id.includes("-striker-loop-");
    case "Jambs":return /-aperture-|-[bc]-post-trim-|^jambs-(quarter-|c-post-|c-pillar-|tailgate-opening-seal)/.test(id);
    case "Aperture supports":
      return /-(jamb-facing|[abc]-pillar|roof-rail-facing|inner-roof-rail|roof-side-channel)-/.test(id)||
        /-(rake|header|upper-hinge|upper-lock|lower-lock|quarter)-shut-face-/.test(id)||
        /^aperture-supports-(windscreen-header|rear-roof-crossmember|tailgate-channel|tailgate-top-ledge|front-bulkhead|toe-corner)/.test(id);
    case "Bulkhead fittings":return /^bulkhead-fittings-climate-(lower-tub|end-plate-|distribution-box)/.test(id);
    case "Closure trim":return /-trim-panel$|-window-trim|-stop-lamp-trim$/.test(id);
    case "Closure structure":return id==="closure-structure-liftback-inner-pressing";
    case "Hatch linkage":return id.startsWith("hatch-linkage-gate-hinge-support-");
    default:return false;
  }
}

// Leave the inner mounting lands at their native heights. Fit only the
// outboard wall to the door opening, including the rear door's swing near
// the sill. Coarse inner triangles need more room beside the outer wall.
function fitPost(record,mesh){
  const copy=mesh.geometry.clone(),p=copy.attributes.position;
  const coarse=p.count<record.v&&record.component_id.includes("-inner-");
  for(let i=0;i<p.count;i++){
    const h=p.getY(i)*1000,z=p.getZ(i)*1000,r=Math.abs(z);
    const limit=Math.min(760,700+.6*Math.max(0,640-h)-.345*Math.max(0,h-990)-.5*Math.max(0,h-1268));
    let radius=r-.8*Math.max(0,r-limit);
    if(coarse)radius-=Math.min(15,.9*Math.max(0,radius-(678-.28*Math.max(0,h-930))));
    p.setZ(i,Math.sign(z)*radius*.001);
  }
  // Preserve split edges and accumulate normals in floating point even
  // when the source is the compact, quantized preview.
  copy.deleteAttribute("normal");
  copy.computeVertexNormals();
  copy.computeBoundingBox();copy.computeBoundingSphere();
  mesh.geometry=copy;
}

// Seating offsets for the installed display only, in millimetres.
// The windscreen, roof and quarter skins use their supplied vertices. Move
// the adjacent trim inboard so that it stays behind the glazing.
export function fitInterior(r,mesh){
  const id=r.component_id;
  const inward=id.endsWith("-l")?-1:1;
  let x=0,y=0,z=0;
  if(id.startsWith("overhead-a-pillar-lining-")){x=21;y=-39;z=inward*16;}
  else if(id==="overhead-headliner-surround")y=-13;
  else if(id==="overhead-windscreen-sensor-shroud")y=-6;
  else if(/^closure-trim-liftback-(side-window|upper-window|stop-lamp)-trim/.test(id))y=-26;
  else if(/^door-trim-(front|rear)-door-waist-return-/.test(id)){z=inward*30;y=-28;}
  else if(id.startsWith("wheel-wells-rear-quarter-web-")){z=inward*40;y=-41;}
  else if(id.startsWith("wheel-wells-rear-quarter-lamp-support-")){z=inward*32;y=-36;}
  else if(id.startsWith("wheel-wells-rear-quarter-vent-panel-")){z=inward*21;x=-22;}
  else if(id.startsWith("cargo-side-liner-"))z=inward*9;
  else if(id.startsWith("front-compartment-cowl-corner-cover-"))y=-20;
  else if(id==="end-supports-front-lower-crossmember")x=77;
  else if(id==="cooling-radiator-inlet-chute")x=18;
  else if(id==="overhead-rearview-shroud-key")y=-6;
  else if(id.startsWith("front-compartment-lamp-access-shield-")){x=45;y=-69;z=inward*40;}
  else if(id.startsWith("front-compartment-hinge-slot-rim-")){y=-26;z=inward*19;}
  else if(id.startsWith("front-compartment-front-side-service-shroud-")){y=-8;z=inward*8;}
  else if(id.startsWith("end-supports-front-wing-support-")){y=-29;z=inward*28;}
  else if(id.startsWith("end-supports-front-headlamp-bridge-")){x=15;z=inward*24;}
  else if(id==="end-supports-front-reinforcement")x=9;
  else if(/^rear-bumper-plate-(?!light)/.test(id))x=4;
  else if(id==="closure-structure-hood-inner-pressing"){x=29;y=-74;}
  else if(id.startsWith("closure-structure-liftback-")){x=-80;y=id.endsWith("inner-pressing")?-62:-58;}
  else if(r.class==="Hatch linkage"){
    // Keep both clevises in the same frame as the sliding drive. A
    // forward shift of the drive lifts its upper bolts through the glass
    // as the hatch rotates. The roof hinge has a separate mounting land.
    if(id.includes("-drive-"))y=-33;
    else{x=-56;y=-46;}
    z=inward*30;mesh.userData.linkage=true;
  }
  else if(r.class==="Bonnet hardware"){z=inward*33;y=-48;mesh.userData.linkage=true;}
  else if(r.class==="Charging"||r.class==="Flap carrier"){
    x=8;y=-30;z=-32;mesh.userData.linkage=true;
  }
  else if(r.class==="Door hardware"||r.class==="Pillar hardware"){
    z=inward*62;y=-33;
    mesh.userData.linkage=/-hinge-|-check-|-latch-/.test(id);
  }
  else if(r.class==="Door seals"){z=inward*63;y=-55;}
  else if(r.class==="Door structure"){z=inward*54;y=-25;}
  else if(id.startsWith("aperture-supports-")||id.startsWith("jambs-")){
    if(/windscreen-header|rear-roof-crossmember/.test(id))y=-39;
    else if(/a-pillar|front-rake/.test(id)){x=26;y=-43;z=inward*40;}
    else if(/^aperture-supports-b-pillar-(inner-)?[lr]$/.test(id))return fitPost(r,mesh);
    else if(/tailgate|lamp-pocket|gate-pocket|cargo-back/.test(id)){
      x=-47;y=-42;if(/-[lr]$/.test(id))z=inward*42;
    }else if(/roof-rail|roof-side|roof-carrier/.test(id)){y=-58;z=inward*58;}
    else if(/shut-face|post-transition|pillar|quarter-jamb|c-jamb|aperture-header|aperture-seal|hinge-post|wheel-arch-jamb/.test(id)){
      z=inward*58;y=-33;
    }
  }
  else if(r.class==="Roof hardware"){y=-45;z=inward*30;}
  else if(r.class==="Cowl hardware")y=-62;
  else if(r.class==="Cladding")z=inward*40;
  else if(r.class==="Headlights"){x=44;z=inward*29;y=-36;}
  else if(r.class==="Tail lamps"){x=-42;z=inward*36;y=-27;}
  else if(r.class==="Mirrors"){z=inward*46;y=-23;}
  else if(r.class==="Front bumper"&&!id.includes("tow-eye")){x=69;y=-20;z=inward*24;}
  else if(r.class==="Rear bumper"&&!id.includes("plate")){x=-66;y=-26;z=inward*36;}
  else if(id.startsWith("smartzone-shield-"))x=42;
  if(x||y||z)mesh.matrix.makeTranslation(x*.001,y*.001,z*.001);
}
