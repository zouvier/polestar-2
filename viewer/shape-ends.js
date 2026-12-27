// Styling estimates for the assembled view. Work in mm, with x aft,
// z up and y the distance from the centreline on either side. Apply the
// same deformation to a pressing and everything seated in it.
const nose=/^(?:panels-(?:hood|nose-header|front-bumper-cover)$|badges-nose-|closure-structure-hood-|front-compartment-lamp-access-shield-[lr]$|cladding-lower-front-lip$|smartzone-|headlights-(?!lower-lamp-housing|lamp-service|lamp-access|lamp-harness)|front-bumper-(?:fog-|air-curtain-|corner-(?:optic|sensor)|projector-|(?:lower|upper)-(?:fog|vane)|front-tow-eye|lower-grille-|chin-|intake-louvre-))/;
const tail=/^(?:panels-(?:liftback|rear-bumper-cover)$|badges-hatch-|closure-structure-liftback-|cladding-lower-rear-valance$|rear-bumper-(?:rear-(?:reflex|tow-eye|outboard-sensor-(?:face|ring)|inboard-sensor-(?:face|ring))|plate-|hatch-camera|rear-camera|reflex-|reflector-)|tail-lamps-(?!lamp-stay|liftback-high-stop|outer-tail-lamp-carrier))/;
const shaped=new WeakSet();

function ease(a,b,x){
  const t=(x-a)/(b-a);
  return t<=0?0:t>=1?1:t*t*(3-2*t);
}

function front(x,z,y){
  // Roll the centre into a long shoulder with a crease opening out
  // towards the screen. Taper to zero before the cowl and wing seam.
  const cross=y-(490+.13*x);
  const span=ease(810,735,y)*ease(1080,675,x);
  const fold=ease(-52,87,cross)*ease(795,666,y);
  const crown=ease(94,270,x)*ease(735,841,z)*span;
  const hood=crown*(5*ease(125,477,y)+8*fold);
  // One inclined plane across the shield, its surround and the sensor.
  const wrap=ease(815,645,y)*ease(475,125,x);
  const brow=ease(413,488,z)*wrap;
  const cheek=ease(884,749,y)*ease(410,230,x);
  const lens=ease(480,714,y)*ease(545,753,z)*cheek;
  const turn=ease(581,739,y)*ease(602,226,x)*span*ease(674,800,z);
  const shelf=ease(550,630,y)*ease(524,600,z)*ease(680,620,z)*cheek;
  // Tip the splitter below the intake and rake the outer ducts.
  const lip=ease(503,335,z)*ease(410,186,x)*ease(875,735,y);
  const corner=ease(510,730,y);
  const dx=wrap*(542-z)*.027*ease(530,602,z)+13*lens-5*shelf+
    lip*(ease(295,331,z)*ease(405,331,z)*(-.21*x)*ease(160,30,x)-8*corner);
  const dz=-hood-.047*(z-491)*brow-4*lens-18*turn+2*shelf-
    lip*(7*corner+5*ease(175,227,z));
  return [dx,dz];
}

function rear(x,z,y){
  // Rake the trailing edge over the light bar. Cut back into the
  // upper recess and carry the shelf into each turned end.
  const deck=ease(4280,4505,x)*ease(616,365,y);
  const crest=ease(969,1064,z)*deck;
  const face=ease(4100,4350,x)*ease(793,658,y);
  const blade=ease(721,812,z)*ease(1000,975,z)*(1000-z)/160*face;
  const recess=ease(843,924,z)*ease(1000,960,z)*ease(604,424,y)*face;
  // Keep a planar licence seat and pull the shoulder back into the skirt.
  const skirt=ease(4090,4400,x)*ease(718,622,z)*ease(277,430,z);
  const corner=ease(370,643,y)*ease(828,741,y);
  const bevel=ease(477,611,z)*ease(690,635,z);
  const inset=ease(475,310,y)*ease(363,448,z)*ease(652,612,z);
  const dx=-crest*13-blade*4-7*recess+skirt*(corner*(4-7*bevel)-7*inset);
  const dz=-crest*8-4*blade-skirt*(5+7*corner);
  return [dx,dz];
}

export function shapeEnds(record,geometry){
  const id=record.component_id;
  const form=nose.test(id)?front:tail.test(id)?rear:null;
  if(!form||shaped.has(geometry))return false;
  const {position:p,normal:n}=geometry.attributes;
  let changed=false;
  for(let i=0;i<p.count;i++){
    const x=p.getX(i)*1000,z=p.getY(i)*1000,left=p.getZ(i)*1000;
    const y=Math.abs(left);
    const [dx,dz]=form(x,z,y);
    if(!dx&&!dz)continue;
    // Transport the original split normals by the inverse transpose of
    // the local deformation. The lateral coordinate is unchanged, so the
    // third row of the Jacobian is [0,0,1]. BufferAttribute handles both
    // the packed preview normals and the full float stream.
    const h=.125;
    const [xx,zx]=form(x+h,z,y);
    const [xz,zz]=form(x,z+h,y);
    const [xy,zy]=form(x,z,y+h);
    const a=1+(xx-dx)/h,b=(xz-dx)/h,c=Math.sign(left)*(xy-dx)/h;
    const d=(zx-dz)/h,e=1+(zz-dz)/h,f=Math.sign(left)*(zy-dz)/h;
    const nx=e*n.getX(i)-d*n.getY(i),nz=a*n.getY(i)-b*n.getX(i);
    const ny=(a*e-b*d)*n.getZ(i)-c*nx-f*nz;
    const length=Math.sqrt(nx*nx+ny*ny+nz*nz);
    if(length)n.setXYZ(i,nx/length,nz/length,ny/length);
    p.setXYZ(i,(x+dx)/1000,(z+dz)/1000,left/1000);
    changed=true;
  }
  if(changed){
    shaped.add(geometry);
    p.needsUpdate=n.needsUpdate=true;
    geometry.computeBoundingBox();
    geometry.computeBoundingSphere();
  }
  return changed;
}
