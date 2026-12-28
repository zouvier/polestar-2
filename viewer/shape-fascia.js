// Estimated surface changes for the assembled view, in mm. A single map
// carries the folds through the skins, returns, lenses and their fittings.
const front=/^(?:panels-(?:hood|nose-header|front-bumper-cover|front-fender-[lr])$|badges-nose-|closure-structure-hood-|hood-fittings-|front-compartment-|cladding-(?:lower-front-lip|front-arch-|front-wheel-flare)|smartzone-|headlights-|front-bumper-|end-supports-|wheel-wells-front-)/;
const shaped=new WeakSet();

function ease(a,b,x){
  const t=(x-a)/(b-a);
  return t<=0?0:t>=1?1:t*t*(3-2*t);
}
function mix(a,b,t){return a+(b-a)*t;}
function hinge(x,r){
  return x<=-r?0:x>=r?x:(x+r)*(x+r)/(4*r);
}

// X aft, H height, W outboard. Ease the work off before the beam and
// the wheel. Use a rounded tangent break through the chamfer under the
// shield, moving the corner of the break up towards the optics.
const sq=x=>x*x;
function draw(x,h,w){
  const depth=x-.00015*w*w-.0007*sq(hinge(w-326,10));
  const arch=ease(493,319,x);
  const frame=ease(600,340,x);
  const step=ease(335,555,w);

  const t=hinge(h-419,15),d=t-hinge(h-537,13);
  const front=-5-.135*d-.00072*d*d;
  const side=11-.052*(h-455);
  const lower=mix(front,side,step);

  const rail=(hinge(413-h,11)-hinge(310-h,11))/103;
  const apron=mix(lower,-43+8*step,rail);
  const shield=4-.065*(h-600)+.000037*w*w;
  const bar=hinge(w-330,27)*.61;
  const lip=ease(531+bar,580+bar,h);
  const wall=mix(shield,-10,ease(420,512,w));
  const panel=mix(apron,wall,lip*ease(520,421,w));
  const corner=ease(575,770,w);
  const edge=mix(6,-6,corner)-.075*(h-517);

  const slab=mix(panel,mix(apron,edge,ease(404,492,h)),ease(442,594,w));
  const chin=arch*ease(222,273,h);
  const base=-8-10*rail-(32-19*step)*ease(402,543,h)+11*ease(549,601,h)*(1-step);

  // The upper shield stands almost vertical, with the header overhanging
  // the centre and sweeping back in plan towards the shoulder seam.
  const top=ease(581,694,h);
  const bridge=ease(613,704,h);
  const nose=ease(480,254,x);
  const header=-12*nose;
  const hood=-(14+6*ease(460,720,w))*nose;
  const bend=hinge(w-318,67);
  const brow=-23+.094*bend;
  const cover=mix(wall,brow,ease(728,753,h));
  const cap=mix(cover,header,ease(744,830,h));
  const apronX=mix(slab,wall,ease(550,635,h));
  const apronH=mix(base,-18+.047*(h-735),ease(550,609,h));
  const core=mix(apronX,cap,top);
  const inner=mix(apronH,hood,ease(735,814,h));
  const shieldDepth=ease(824,406,w);
  const cavity=ease(35+46*ease(530,602,h)*shieldDepth,98+62*top*shieldDepth,depth);
  const capX=mix(core,header*bridge,cavity);
  const capH=mix(inner,hood*bridge,cavity);
  const air=arch*mix(ease(48,9,x-.00013*w*w),1,ease(224,274,h));

  // Keep the guide near horizontal. Sweep the top edge of the lens
  // in one arc over the guide, then carry that plane around the wing.
  const pipe=723+23*ease(708,814,w);
  const rim=743+.103*hinge(w-579,21)+.62*hinge(w-722,17)-.72*hinge(w-842,16);
  const tilt=.051*(w-525);
  const guide=-17+tilt-(pipe-723);
  const crest=-18+.397*hinge(w-612,28)-.98*hinge(w-727,30)+.59*hinge(w-840,23);
  const lens=mix(-18,guide,ease(641,718,h));
  const turn=mix(lens,crest,ease(pipe-5,rim+1,h));
  const tail=ease(777,863,h)*ease(812,642,w);
  const height=mix(turn,hood,tail);
  const aim=-7+.076*(w-520)+.38*hinge(h-706,23);
  const rake=mix(mix(aim,brow,ease(725,769,h)*ease(745,576,w)),header,ease(768,869,h)*ease(835,602,w));
  const span=ease(458,613,w);
  const sweep=ease(574,709,h)*span;
  const depthX=mix(capX*mix(air,1,bridge),rake*frame,sweep);
  const heightH=mix(capH*mix(air,1,bridge),height*frame,sweep);
  const drift=.019*w+.045*hinge(w-481,27);
  const thickness=frame*ease(919,845,h);
  const narrow=mix(7*ease(514,730,w)*chin,drift*thickness,ease(530,730,h));
  const fog=ease(630,702,w)*ease(585,542,h)*ease(323,372,h)*arch;
  const dx=mix(depthX,-2-.076*(h-414),fog);
  // A shallow rise from the opening to the corner. Shear the rolled lip
  // about the inlet so its front rail overlaps the bottom of each channel.
  const ledge=((hinge(w-478,39)-hinge(w-682,36))/204)*(12-22*ease(724,856,w))*ease(444,338,x)*ease(232,287,h)*ease(374,318,h);
  const chord=x+dx-.00013*w*w;
  const sill=.36*(hinge(chord-34,8)-chord-4)*ease(303,260,h)*ease(470,343,w)*ease(151,95,chord)*ease(170,214,h);
  const dh=mix(heightH,-11,fog)+ledge+sill;
  // Turn in the outlet cheeks below the shield.
  const turnIn=22*ease(191,360,w)*ease(451,372,w)*ease(550,587,h)*ease(648,601,h)*ease(155,77,x);
  return [dx,dh,-narrow-turnIn];
}

// Broad front apron with a rising return below the light. The two
// tangent breaks stay parallel across the central intake.
function apron(x,h,w,offset){
  const a=w+offset[2],level=h+offset[1];
  const cheek=ease(378,535,a);
  const shelf=496+.67*hinge(a-336,22)-.59*hinge(a-462,20);
  const pass=ease(598,550,h)*ease(445,520,h)*ease(shelf+24,shelf-5,level)*ease(828,687,a)*ease(350,425,a);
  if(!pass)return;
  const nose=-4+.000125*a*a+.0008*sq(hinge(a-272,31))+.00024*sq(hinge(a-660,28));
  const pitch=.274-.175*ease(313,529,a);
  const breakLine=hinge(level-shelf,7);
  const wall=nose-pitch*(level-410);
  const upper=wall+breakLine*(1.25-.82*cheek+.45*ease(595,784,a));
  const shift=upper-x-offset[0];
  offset[0]+=.84*pass*shift/(1+sq(sq(shift/26)))*mix(1,ease(486,525,h),ease(588,646,a));
}

export function shapeFascia(record,geometry){
  const id=record.component_id;
  if(record.min?.[0]>=.600||!front.test(id)||shaped.has(geometry))return false;
  const {position:p,normal:n}=geometry.attributes;
  const housing=/^headlights-(?:lower-lamp-housing|lamp-(?:service-plate|access-lid|harness-socket|socket-insert))/.test(id);
  const intake=id==="front-bumper-lower-grille-duct";
  const guide=id==="front-bumper-chin-inlet";
  const support=/^end-supports-front-(?:beam-(?:upper|lower)-cleat|extension-box|reinforcement|tow-eye)/.test(id);

  const rail=id.startsWith("front-bumper-intake-louvre-")?+id.slice(-1):0;
  const press=id==="panels-front-bumper-cover";
  const plug=id==="front-bumper-front-tow-eye-cap-r";
  const service=id.includes("lamp-access-lid");
  const compact=p.count<record.v;
  const cover=compact&&id.includes("headlamp-cover");
  const blades=id==="smartzone-vent-vanes";
  const camera=/^smartzone-(?:sensor-cover|front-camera-bezel|pilot-|front-camera-lens)/.test(id);
  // Leave clearance for the separate covers, reflector feet and clips.
  // All movement at a seat is constant across its mating face.
  const seat=id==="smartzone-performance-plaque" ? .55 :
    id.startsWith("smartzone-shield-lower-screw") ? 2.3 :
    id==="smartzone-vent-vanes" ? -1 :
    id.includes("guide-backing") ? .25 :
    id.includes("reflector-foot-ribs") ? -.4 :
    id.includes("reflector-foot") ? -.25 : 0;
  const lift=id.includes("parking-loom-inner-saddle") ? .05 : 0;
  const inset=id.includes("upper-amber-reflector") ? .3 :
    id.includes("upper-marker-prisms") ? -.01 : 0;
  const bezel=id.includes("amber-marker-bezel");

  // A hard edge may have two normals at exactly the same point.
  // Use one side of the sheet for every copy so those edges stay closed.
  const surround=compact&&id==="smartzone-lower-shield-surround";
  const liners=compact&&(cover||intake||surround);
  const directions=liners ? new Map() : null;
  const key=i=>p.getX(i)+","+p.getY(i)+","+p.getZ(i);
  if(liners){
    for(let i=0;i<p.count;i++){
      const k=key(i),d=intake?-n.getY(i):n.getX(i);
      directions.set(k,(directions.get(k)||0)+d);
    }
  }

  // Turn the five channels towards the radiator behind the lip.
  // Keep the three blades thin and parallel on their separate seats.
  function form(x,h,w,inside){
    if(rail){
      const mid=313+21.8*rail;
      const station=x-.00015*w*w;
      const run=station-35+5*rail;
      return [-19+5*rail-.38*run,-13+2*rail-.38*(h-mid)-.044*(station-37)-.16*run,0];
    }
    if(support&&x<268)return [.12*hinge(260-x,6),0,0];
    // Match the cap to the local panel tangent without bending its fine ribs.
    if(plug){
      const across=w-495,up=h-530;
      return [-.8*(x-56)+.46*across-.105*up,-23.6+.1*across-.08*up,-.1-.025*across];
    }
    const offset=draw(x,h,w);
    // Keep long returns of the shell and service plate on one plane.
    if(housing){
      const tie=ease(407,364,x)*(compact ? 1-.72*ease(275,365,x)*ease(601,650,h)*ease(692,767,w) : 1);
      const bow=.00055*sq(hinge(h-542,17))*ease(258,352,x)*ease(715,800,w)*ease(680,590,h);
      offset[0]=mix(offset[0],.8+.047*(x-306)+.112*(h-601),tie);
      offset[1]=mix(offset[1],-10-.05*(h-600)+.045*(x-277),tie);
      offset[2]=mix(offset[2],-10-.092*(h-580)+.011*(x-284)+bow,tie);
      const upper=ease(298,345,x)*ease(441,415,x)*ease(592,642,h)*ease(752,802,w);
      if(!compact)offset[1]=mix(offset[1],-12-.06*(h-660),upper);
      if(service)offset[0]+=.17;
    }
    if(support)return offset.map(d=>d*ease(268,290,x));
    offset[0]+=seat;
    offset[1]+=lift;
    offset[2]-=inset;
    if(bezel)offset[2]-=.24*ease(739,755,h);

    // Drop the floor toward the radiator and turn it up at the ends.
    if(intake){
      const run=x+offset[0]-.00015*w*w;
      const rise=ease(425,543,w);
      const rake=.34*(hinge(run,9)-hinge(run-42,17))-2*ease(68,10,run);
      const throat=-19+.13*(x-18)+.31*hinge(x-127,14);
      const wall=mix(offset[1]-rake,throat,rise*ease(53,110,x));
      offset[1]=mix(offset[1],wall,ease(397,342,h));
      if(inside)offset[1]-=3.5*ease(17,48,run)*ease(371,333,h)*ease(550,502,w);
    }
    if(guide){
      const chord=x-.000122*w*w;
      offset[1]+=.87*hinge(chord-56,2)*(1-.029*(h-257))-
        1.2*ease(269,252,h)*ease(54,36,chord);
    }
    // Keep the narrow webs in the fine vent straight from root to tip.
    // The compact part spans those returns with much longer chords.
    if(blades&&!compact){
      offset[0]=3.1+.000031*w*w-.058*(h-600)-.1*hinge(w-348,23)+1.5*ease(588,602,h);
      offset[1]=-24.8+.197*(h-593)+1.2*ease(601,576,h);
      offset[2]=-.008*w-.145*(hinge(w-205,47)-hinge(w-352,41));
    }
    // Allow for the inner chord of the compact lens over the shoulder.
    if(cover&&inside)offset[0]+=.8*ease(737,771,h)*ease(849,805,h)*ease(201,276,x)*ease(428,332,x);
    if(surround&&inside){
      const cheek=ease(376,411,w)*ease(470,434,w)*ease(525,565,h)*ease(659,624,h);
      offset[0]+=.65*cheek+.85*ease(465,486,w)*ease(615,675,h)*ease(735,697,h);
    }
    if(press)apron(x,h,w,offset);
    if(camera)offset[0]+=.73*ease(20,14,x-.065*(h-650));
    return offset;
  }
  let changed=false;
  for(let i=0;i<p.count;i++){
    const x=p.getX(i)*1000,h=p.getY(i)*1000,left=p.getZ(i)*1000;
    if(x>=600)continue;
    const w=Math.abs(left),s=Math.sign(left);
    const inside=liners&&directions.get(key(i))>0;
    const [u,v,widen]=form(x,h,w,inside);
    if(!u&&!v&&!widen)continue;
    // Inverse transpose via the cofactor columns. Preserve split normals
    // including those expanded from the compact preview.
    const step=.125;
    const [ux,vx,wx]=form(x+step,h,w,inside);
    const [uh,vh,wh]=form(x,h+step,w,inside);
    const [uw,vw,ww]=form(x,h,w+step,inside);
    const a=step+ux-u,b=uh-u,c=s*(uw-u);
    const d=vx-v,e=step+vh-v,f=s*(vw-v);
    const g=s*(wx-widen),j=s*(wh-widen),k=step+ww-widen;
    const A=n.getX(i),B=n.getY(i),C=n.getZ(i);
    const X=(e*k-f*j)*A+(f*g-d*k)*B+(d*j-e*g)*C;
    const Y=(c*j-b*k)*A+(a*k-c*g)*B+(b*g-a*j)*C;
    const Z=(b*f-c*e)*A+(c*d-a*f)*B+(a*e-b*d)*C;
    const length=Math.sqrt(X*X+Y*Y+Z*Z)||1;
    n.setXYZ(i,X/length,Y/length,Z/length);
    p.setXYZ(i,(x+u)/1000,(h+v)/1000,(left+s*widen)/1000);
    changed=true;
  }
  if(changed){
    shaped.add(geometry);
    p.needsUpdate=n.needsUpdate=true;
    geometry.boundingBox=geometry.boundingSphere=null;
  }
  return changed;
}
