// Estimated assembled contour in mm. X runs aft, Y up and Z outboard.
const backing=/^(?:closure-structure-hood-|front-compartment-(?:lamp-access-shield-|bin-perimeter-seal$|bin-shoulder-cover-))/;
const wing=/^(?:panels-(?:front-(?:fender-|bumper-cover)|nose-header)|front-bumper-|headlights-|cladding-front-|wheel-wells-front-|end-supports-(?:front-|lamp-)|bonnet-hardware-hood-|front-compartment-)/;
const shaped=new WeakSet();
const sq=x=>x*x;
function blend(t){
  return t<=0?0:t>=1?1:t*t*(3-2*t);
}
function bend(x,r){
  return x<=-r?0:x>=r?x:sq(x+r)/(4*r);
}

function surface(x,z){
  // Keep the centre shallow, with a quicker turn towards the nose.
  const d=x-1100,t=Math.max(0,-d/940);
  const centre=1016+.099*d-.000044*d*d-69*t*t*t*t*t;
  // The narrow fold opens outwards from the brow. Its inclined face
  // returns to a gentler slope on the shelf above each wheel.
  const aft=blend((x-430)/400);
  const rib=470+.124*(x-228),ledge=rib+80+38*aft;
  const across=Math.min(z/rib,1);
  const rise=26-3*aft;
  const drop=rise*(across*across+2*Math.max(0,z/rib-1));
  const arch=5*blend((z-563)/107)*sq(Math.max(0,1-sq((x-625)/338)));
  return centre+arch-drop-.211*bend(z-rib,9)+(.269-.02*aft)*bend(z-ledge,18);
}

function weight(x,z){
  // Keep the rolled edge and the sweep over each lamp on their seats.
  const lead=179+52*sq(z/600)+.0052*sq(bend(z-591,54));
  const rear=1093+163*sq(z/714);
  const rim=783+41*blend((x-395)/304);
  return blend((x-lead)/137)*blend((rear-x)/118)*blend((rim-z)/94);
}

// Only the portion of the backing under the new crown needs relief.
// Ease the web away from the skin and retain the deeper mounting lands.
function draw(x,y,z){
  const w=weight(x,z);
  return w?-.71*w*bend(y-surface(x,z)+11,6):0;
}

// Sweep down over the outer tip of the lamp. Rake the lower
// boundary aft above the wheel and use a straight run across the
// mounting lands so the two mating faces retain a common plane.
function fall(x,y,z){
  const ramp=y-685-.32*bend(x-594,15);
  const depth=bend(ramp,22)-bend(ramp-162,22);
  const fore=blend((x-339)/226),rear=blend((1280-x)/390);
  const seat=sq(Math.max(0,1-sq((x-466)/136)))*blend((y-738)/91);
  return .26*depth*fore*rear*blend((z-687)/154)-6*seat*blend((z-704)/110);
}

// Continue the taper below the shoulder and blend out in the skirt.
function tuck(x,y,z){
  const rise=bend(y-569,41)-bend(y-872,51);
  const front=blend((x-222)/267),rear=blend((1340-x)/628);
  const seam=sq(Math.max(0,1-sq((x-580)/154)))*blend((y-761)/82)*blend((869-z)/33);
  return (.179*rise*front*rear+10*seam)*blend((z-687)/202);
}

// Fair the roll between brow and side seam. Use a continuous arc
// across the two sweeps, easing out before the mounting plane.
function fair(x,y,z){
  if(x<=268||x>=850||y<=730||z<=600||z>=845)return 0;
  const t=blend((x-268)/151)*blend((850-x)/244);
  const bank=.0024-.00085*blend((x-420)/220);
  const crown=surface(x,z)-bank*sq(bend(z-654,30))-.14*bend(z-743,38);
  const excess=y-crown;
  const zone=blend((z-600)/73)*blend((845-z)/58)*blend((y-730)/88);
  return .85*t*zone*blend((excess+32)/20)*(bend(excess+6,8)-6);
}

// Carry one shallow bow across the two rolled edges. Follow their
// sweep in plan and let the turn end on the inboard tip of the lens.
function bow(x,y,z){
  if(z<=236||z>=755||y<=728||x>=405)return 0;
  const depth=x-.00016*z*z-.0006*sq(bend(z-390,26));
  const seat=blend((depth-18)/86)*blend((205-depth)/80);
  const middle=7.35*sq(Math.max(0,1-sq((z-438)/202)));
  const end=.24*(bend(z-595,18)-bend(z-676,24));
  return (middle+end)*seat*blend((y-728)/49)*blend((755-z)/80);
}

// On the compact mesh the two faces use different chords across the
// roll. Allow the underside to clear the outer chords, easing out on
// the return and at the two ends of the shoulder.
function allowance(x,y,z){
  const front=blend((x-285)/76)*blend((760-x)/110)*blend((y-702-.26*x)/16);
  const rear=blend((x-1060)/100)*blend((1280-x)/60)*blend((750-z)/55)*blend((y-990)/6);
  return blend((z-560)/60)*(1.12*front+.56*rear);
}

export function shapeBonnet(record,geometry){
  const id=record.component_id,panel=id==="panels-hood",inner=backing.test(id);
  if(!panel&&!inner&&!wing.test(id)||shaped.has(geometry))return false;
  const {position:p,normal:n}=geometry.attributes;
  const h=.125,compact=panel&&p.count<record.v;
  let changed=false;
  for(let i=0;i<p.count;i++){
    const x=p.getX(i)*1000,y=p.getY(i)*1000,left=p.getZ(i)*1000,z=Math.abs(left);
    if(x<=18||x>=1340||y<=528)continue;
    const side=Math.sign(left);
    let nx=n.getX(i),ny=n.getY(i),nz=n.getZ(i);
    let dy=0;
    if(panel){
      const w=weight(x,z);
      if(w){
        // Only the two sheet faces reach this blend. Preserve the
        // underside setback. Differentiate the blended height graph.
        const level=y+(ny<0?1.17:0);
        dy=w*(surface(x,z)-level);
        const dx=(weight(x+h,z)*(surface(x+h,z)-level)-dy)/h;
        const dz=(weight(x,z+h)*(surface(x,z+h)-level)-dy)/h;
        nx=nx*(1-w)-dx*ny;nz=nz*(1-w)-side*dz*ny;
      }
    }else if(inner&&z<824){
      dy=draw(x,y,z);
      if(dy){
        ny/=1+(draw(x,y+h,z)-dy)/h;
        nx-=(draw(x+h,y,z)-dy)/h*ny;
        nz-=side*(draw(x,y,z+h)-dy)/h*ny;
      }
    }
    // Compose the shears and transport split normals by each
    // inverse transpose in the same order as the position.
    const level=y+dy,drop=fall(x,level,z);
    if(drop){
      ny/=1-(fall(x,level+h,z)-drop)/h;
      nx+=(fall(x+h,level,z)-drop)/h*ny;
      nz+=side*(fall(x,level,z+h)-drop)/h*ny;
      dy-=drop;
    }
    const height=y+dy,pull=tuck(x,height,z);
    const across=z-pull,cut=fair(x,height,across);
    const lip=bow(x,height-cut,across);
    if(pull){
      nz/=1-(tuck(x,height,z+h)-pull)/h;
      nx+=side*(tuck(x+h,height,z)-pull)/h*nz;
      ny+=side*(tuck(x,height+h,z)-pull)/h*nz;
      p.setZ(i,(left-side*pull)*.001);
    }
    if(cut){
      ny/=1-(fair(x,height+h,across)-cut)/h;
      nx+=(fair(x+h,height,across)-cut)/h*ny;
      nz+=side*(fair(x,height,across+h)-cut)/h*ny;
      dy-=cut;
    }
    if(lip){
      const top=height-cut;
      ny/=1-(bow(x,top+h,across)-lip)/h;
      nx+=(bow(x+h,top,across)-lip)/h*ny;
      nz+=side*(bow(x,top,across+h)-lip)/h*ny;
      dy-=lip;
    }
    const inside=height-cut-lip;
    const extra=compact&&ny<0?allowance(x,inside,across):0;
    if(!dy&&!pull&&!extra)continue;
    if(extra){
      ny/=1-(allowance(x,inside+h,across)-extra)/h;
      nx+=(allowance(x+h,inside,across)-extra)/h*ny;
      nz+=side*(allowance(x,inside,across+h)-extra)/h*ny;
      dy-=extra;
    }
    const inv=1/(Math.sqrt(nx*nx+ny*ny+nz*nz)||1);
    n.setXYZ(i,nx*inv,ny*inv,nz*inv);
    p.setY(i,(y+dy)*.001);
    changed=true;
  }
  if(!changed)return false;
  shaped.add(geometry);
  p.needsUpdate=n.needsUpdate=true;
  geometry.boundingBox=geometry.boundingSphere=null;
  return true;
}
