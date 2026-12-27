// One smooth field for the assembled shell, panes, returns and their backing.
// In the viewer X runs aft, Y is height and Z points left. Units are metres.
const fixed=new Set(["Suspension","Front seats","Rear seats","Backrest L","Backrest R",
  "Centre restraint","Ski hatch","Rear armrest","Centre console"]);

function ramp(t){
  return t<=0?0:t>=1?1:t*t*(3-2*t);
}
function slope(t,span){
  return t<=0||t>=1?0:6*t*(1-t)/span;
}

export function shapeProfile(record,geometry){
  if(fixed.has(record.class)||record.max?.[1]<=.71||record.max?.[0]<=.3)return false;
  const dash=record.class==="Cockpit";
  const fin=record.component_id==="body-roof-antenna";
  if(dash&&(record.min?.[0]>=1.51||record.max?.[1]<=.95))return false;
  const {position:p,normal:n}=geometry.attributes;
  let changed=false;
  for(let i=0;i<p.count;i++){
    const x=p.getX(i),y=p.getY(i),z=p.getZ(i);
    if(y<=.71||x<=.3||dash&&(x>=1.51||y<=.95))continue;
    // Ease the hood into the windscreen, flatten the roof crown a little
    // and carry the longer descent through the hatch and rear lip.
    const hood=(x-.3)/.8,rake=(x-1.2)/.48,roof=(x-1.8)/.65,tail=(x-3.1)/.52;
    const lift=(y-.71)/.25,rise=(y-1.08)/.18;
    const crown=.010*ramp(rise);
    const drop=.016*ramp(hood)+(.009+crown)*ramp(rake)-crown*ramp(roof)+.020*ramp(tail);
    const dx=.016*slope(hood,.8)+(.009+crown)*slope(rake,.48)-crown*slope(roof,.65)+.020*slope(tail,.52);
    const dy=.010*slope(rise,.18)*(ramp(rake)-ramp(roof));

    // Under the windscreen taper the movement out across the dash pad.
    const tie=dash?(1.51-x)/.18:1;
    const pad=dash?(y-.95)/.09:lift;
    const weight=ramp(tie)*ramp(pad);
    const wx=dash?-slope(tie,.18)*ramp(pad):0;
    const wy=ramp(tie)*slope(pad,dash?.09:.25);

    // Pull the upper rails in progressively. Start near the belt
    // and keep the centreline on the symmetry plane.
    const pillar=(x-1.55)/1.1,roll=(y-.915)/.49;
    const taper=.09*ramp(pillar),inset=taper*ramp(roll);
    const ix=.09*slope(pillar,1.1)*ramp(roll),iy=taper*slope(roll,.49);
    const side=z*(1-inset),height=y-weight*drop;

    // Round the outboard shoulder as it leaves the rear door. The fall
    // dies away before the lamp and towards the centre of the backlight.
    let fall=0,fx=0,fy=0,fz=0;
    if(x>3.1&&x<4.43&&height>.91&&Math.abs(side)>.545&&Math.abs(side)<.845){
      const door=(x-3.1)/.52,deck=(4.43-x)/.5,belt=(height-.91)/.22;
      const across=(Math.abs(side)-.695)/.15;
      const arch=1-across*across,corner=arch*arch;
      const along=.037*ramp(door)*ramp(deck);
      fall=along*ramp(belt)*corner;
      fx=.037*(slope(door,.52)*ramp(deck)-ramp(door)*slope(deck,.5))*ramp(belt)*corner;
      fy=along*slope(belt,.22)*corner;
      fz=-4*along*ramp(belt)*arch*across*Math.sign(side)/.15;
    }
    p.setY(i,height-fall);
    p.setZ(i,side);

    // Inverse transpose for each step of the shape change, preserving
    // authored split normals as well as normalized preview bytes.
    const h=n.getY(i)/(1-fy);
    const nz=(n.getZ(i)+fz*h)/(1-inset);
    let ny=(h+z*iy*nz)/(1-wy*drop-weight*dy);
    let nx=n.getX(i)+fx*h+(weight*dx+wx*drop)*ny+z*ix*nz;
    if(fin){
      // Sweep the blade aft above a plane following the roof pitch.
      // The root and its seal stay fixed below the transition.
      const blade=(height-1.419+.21*(x-3.27))/.040;
      const shear=.028*slope(blade,.040);
      p.setX(i,x+.028*ramp(blade));
      nx/=1+.21*shear;
      ny-=shear*nx;
    }
    const len=Math.sqrt(nx*nx+ny*ny+nz*nz)||1;
    n.setXYZ(i,nx/len,ny/len,nz/len);
    changed=true;
  }
  if(changed){
    p.needsUpdate=n.needsUpdate=true;
    geometry.boundingBox=geometry.boundingSphere=null;
  }
  return changed;
}
