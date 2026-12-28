// Rigid seating offsets for the installed display only, in millimetres.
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
  else if(r.class==="Hatch linkage"){x=-56;y=-46;z=inward*30;}
  else if(r.class==="Bonnet hardware"){z=inward*33;y=-48;}
  else if(r.class==="Charging"||r.class==="Flap carrier")z=-48;
  else if(r.class==="Door hardware"){z=inward*62;y=-33;}
  else if(r.class==="Door seals"){z=inward*63;y=-55;}
  else if(r.class==="Door structure"){z=inward*54;y=-25;}
  else if(id.startsWith("aperture-supports-")||id.startsWith("jambs-")){
    if(/windscreen-header|rear-roof-crossmember/.test(id))y=-39;
    else if(/a-pillar|front-rake/.test(id)){x=26;y=-43;z=inward*40;}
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
