// Estimated styling for the assembled view. Work in millimetres, folding
// both sides onto one X (aft), Y (outboard), Z (height) section.
const shaped=new WeakSet();
const skin=/^panels-(front-door|rear-door|front-fender|rear-quarter-and-roof-rail|charge-flap)-[lr]$/;
const canopy=/^(door-frames-|side-glass-|door-seals-|glazing-seals-(windscreen|plus-panoramic-glass|a-pillar-applique)|greenhouse-(windscreen|plus-panoramic-glass)|panels-roof-|aperture-supports-([abc]-pillar|roof-rail-facing|inner-roof-rail|roof-side-channel))/;
const sill=/^cladding-lower-sill-[lr]$/;
const trim=/^cladding-(front|rear)-door-cladding-[lr]$/;

function ease(a,b,x){
  const t=(x-a)/(b-a);
  return t<=0?0:t>=1?1:t*t*(3-2*t);
}
const sq=x=>x*x;
function ramp(x,r){
  return x<=-r?0:x>=r?x:sq(x+r)/(4*r);
}

// One crown across the two leaves. The lower facet starts on a short
// diagonal, rises gently across the split and runs out ahead of the tyre.
function flank(x,y,z){
  const rear=x>2200;
  const distance=Math.sqrt(sq(x-(rear?3595:860))+sq(z-345))-(rear?448:438);
  const wing=ease(2020,1310,x);
  const hip=ease(2750,3520,x);
  const turn=ease(3450,3920,x);
  const top=1010+.04*(x-2350)-82*wing+25*hip;
  // Ease into the existing rolls well before the glass, flap and wheel
  // openings. Long preview triangles can span the entire return.
  const foot=354+.015*(x-1340)+6*ease(1820,2510,x)-36*ease(2520,3190,x);
  const w=ease(foot-10,foot+55,z)*ease(top,top-118,z)*ease(685,1170,x)*ease(3900,3250,x)*
          ease(-14,117,distance);
  if(!w)return y;

  const line=461+.021*(x-1500);
  const fold=line-ramp(line-365-.76*(x-1400),26)-ramp(.30*(x-2620),63);
  const lower=ramp(fold-z,21)*ease(3170,2750,x);
  const shoulder=901+16*ease(1760,970,x)+17*hip-16*turn;
  const fall=ramp(751-z,47);
  const crown=shoulder-(.00014-.000065*hip-.000038*wing)*sq(fall);
  // Roll smoothly from the convex wall to the steep face above the
  // grip. Use a finite slope through the upper edge of the quarter.
  const rise=(.39+.155*hip)*ramp(z-846+36*hip,118-29*hip);
  const nose=.21*ramp(z-885,60)+.92*ramp(z-914,28);
  let target=crown+.164*lower-(rise*(1-wing)+nose*wing);
  // The pull still has two mounting feet. Retain a shallow pocket in
  // between, with a wider radius than the return on the engineering skin.
  const grip=x<2750?2260:3233;
  const h=z-(x<2750?925:950)-.022*(x-grip);
  target-=4*ease(154,98,Math.abs(x-grip))*ease(48,9,Math.abs(h));
  // Leave some of the original section to keep the two faces, rolled
  // hems and punch edges distinct. Carry the decal along with its panel.
  return y+.925*w*(target-y);
}

function form(kind,x,y,z,out){
  let u=x,v=y,h=z;
  if(kind==="skin"||kind==="decal"){
    v=flank(x,y,z)+(kind==="decal" ? .32 : 0);
  }
  if(kind==="pull"){
    const front=x<2750;
    const centre=front?2260:3233;
    const seat=(front?863:850)-(front ? .36 : .47)*(z-(front?925:950));
    const projection=y-seat;
    v-=.35*ramp(projection,3);
    h-=.01*(x-centre);
  }
  if(kind==="mirror"){
    const head=ease(960,1020,z);
    u+=head*(10-.065*(x-1660));
    h+=head*.07*ramp(z-1055,14);
  }
  if(kind==="sill"||kind==="trim"){
    // Stretch about the rising joint with the door cladding. A single
    // affine map preserves long triangles across the entire lower return.
    const level=z-(267.5+15*(x-1266)/1917);
    if(kind==="sill")h+=.33*level+1.5;
    else{
      h+=.065*level;
      v+=.027*level;
    }
  }
  if(kind==="canopy"||kind==="skin"){
    // The sash, window guide, glass and painted rail follow the same
    // rake. Pin the cowl, hatch and roof centreline.
    const sweep=ease(1390,1810,x)*ease(3250,2780,x)*ease(960,1220,z);
    u+=sweep*(8-27*ease(2400,1940,x))*ease(270,630,y);
  }
  out[0]=u;out[1]=v;out[2]=h;
}

// Apply the cofactor of the local deformation to each existing normal.
// Split normals stay split, including on the quantised preview.
export function shapeSide(record,geometry){
  const id=record.component_id??"";
  const kind=skin.test(id)?"skin":canopy.test(id)?"canopy":sill.test(id)?"sill":trim.test(id)?"trim":
    id.startsWith("handles-")?"pull":id.startsWith("mirrors-")?"mirror":
    id.startsWith("markings-front-door-power-decal-")?"decal":null;
  if(!kind||shaped.has(geometry))return false;
  const {position:p,normal:n}=geometry.attributes;
  const q=[],a=[],b=[],c=[],d=.025;
  let changed=false;
  for(let i=0;i<p.count;i++){
    const hand=p.getZ(i)<0?-1:1;
    const x=1000*p.getX(i),y=1000*hand*p.getZ(i),z=1000*p.getY(i);
    form(kind,x,y,z,q);
    if(q[0]===x&&q[1]===y&&q[2]===z)continue;
    form(kind,x+d,y,z,a);
    form(kind,x,y+d,z,b);
    form(kind,x,y,z+d,c);
    for(let j=0;j<3;j++){
      a[j]-=q[j];b[j]-=q[j];c[j]-=q[j];
    }
    const nx=n.getX(i),ny=n.getZ(i)*hand,nz=n.getY(i);
    const u=nx*(b[1]*c[2]-b[2]*c[1])+ny*(c[1]*a[2]-c[2]*a[1])+nz*(a[1]*b[2]-a[2]*b[1]);
    const v=nx*(b[2]*c[0]-b[0]*c[2])+ny*(c[2]*a[0]-c[0]*a[2])+nz*(a[2]*b[0]-a[0]*b[2]);
    const w=nx*(b[0]*c[1]-b[1]*c[0])+ny*(c[0]*a[1]-c[1]*a[0])+nz*(a[0]*b[1]-a[1]*b[0]);
    const length=Math.sqrt(u*u+v*v+w*w);
    if(length)n.setXYZ(i,u/length,w/length,hand*v/length);
    p.setXYZ(i,q[0]*.001,q[2]*.001,hand*q[1]*.001);
    changed=true;
  }
  if(!changed)return false;
  shaped.add(geometry);
  p.needsUpdate=n.needsUpdate=true;
  geometry.computeBoundingBox();
  geometry.computeBoundingSphere();
  return true;
}
