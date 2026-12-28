// Meet the underside of the rear door trim with the painted quarter return.
// The trim already follows its sash and sits close to the door at the front.
// Carry the fold and the back of the fixed panel together up the shoulder.
const seated=new WeakSet();
function ease(t){
  return t<=0?0:t>=1?1:t*t*(3-2*t);
}
function slope(t,length){
  return t<=0||t>=1?0:6*t*(1-t)/length;
}

export function shapeQuarter(record,geometry){
  if(!/^panels-rear-quarter-and-roof-rail-[lr]$/.test(record.component_id)||seated.has(geometry))return false;
  const {position:p,normal:n}=geometry.attributes;
  let changed=false;
  for(let i=0;i<p.count;i++){
    const x=p.getX(i),y=p.getY(i),z=p.getZ(i);
    if(x<=3.39||x>=3.64)continue;
    // Distance above the rising belt. Ease out along the upright and
    // towards the rear deck without carrying the change to the wheel arch.
    const h=y-1.058-.21*(x-3.44);
    if(h<=-.085||h>=.070)continue;
    const lead=(x-3.39)/.045,tail=(3.64-x)/.095;
    const rise=(h+.085)/.075,fall=(.070-h)/.066;
    const span=ease(lead)*ease(tail),band=ease(rise)*ease(fall);
    const ds=slope(lead,.045)*ease(tail)-ease(lead)*slope(tail,.095);
    const dh=slope(rise,.075)*ease(fall)-ease(rise)*slope(fall,.066);
    // Continue the diagonal door shut to the corner, then run out the
    // forward shift. Pull the lip inboard as the panel rises.
    const toe=(3.515-x)/.05,a=.55*ease(toe),ax=-.55*slope(toe,.05);
    const height=.0126-.0026*a;
    const lift=height*span*band,dy=height*span*dh;
    const dx=(height*ds-.0026*ax*span)*band-.21*dy;
    const c=.60*Math.sign(z);
    p.setXYZ(i,x-a*lift,y+lift,z-c*lift);

    // Transport each split normal by the cofactor of that same field.
    const nx=n.getX(i),ny=n.getY(i),nz=n.getZ(i),u=1-ax*lift;
    const vx=(1+dy)*nx-dx*(ny-c*nz);
    const vy=a*dy*nx+(u-a*dx)*ny+c*u*dy*nz;
    const vz=(u*(1+dy)-a*dx)*nz;
    const len=Math.sqrt(vx*vx+vy*vy+vz*vz)||1;
    n.setXYZ(i,vx/len,vy/len,vz/len);
    changed=true;
  }
  if(changed){
    seated.add(geometry);
    p.needsUpdate=n.needsUpdate=true;
    geometry.boundingBox=geometry.boundingSphere=null;
  }
  return changed;
}
