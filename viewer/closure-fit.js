import {Vector3} from "three";

// Estimated installed fits, in glTF millimetres. Use the same profile for
// both hands of a part and every member of each laminated seal.
const mix=(a,b,t)=>a+(b-a)*t;
const ramp=(x,a,b)=>Math.max(0,Math.min(1,(x-a)/(b-a)));
function profile(x,points){
  for(let k=2;k<points.length;k+=2)
    if(x<=points[k])return mix(points[k-1],points[k+1],ramp(x,points[k-2],points[k]));
  return points.at(-1);
}

const stripA=[1440,21,1540,8,1650,10,1800,15,1950,30,2050,43,2250,47,2450,62,2550,69];
const stripC=[2550,60,2720,53,3010,59,3280,57,3400,59,3465,67];
const runA=[1550,32,1650,39,1830,49,2050,64,2250,67,2490,80];
const runC=[2600,83,2850,78,3110,81,3350,81];

function door(x,y,z,front,strip){
  const post=front?ramp(x,2120,2420):ramp(x,2860,2620);
  if(strip){
    const top=ramp(y,front?955:1000,front?1044:1100),foot=ramp(y,970,780);
    const rail=profile(x,front?stripA:stripC);
    const bPost=profile(y,[990,57,1027,81,1070,29,1190,37,1320,58,1370,66]);
    const depth=mix(rail,bPost,post*(1-ramp(y,1290,1360)));
    const rearCorner=front?0:profile(x,[3160,0,3300,10,3370,18,3460,0]);
    const rise=front?profile(x,[1880,-25,2040,-19,2160,-26]):-26-rearCorner;
    return [x+foot*(front?mix(6,-9,ramp(x,1480,2320)):mix(4,-19,ramp(x,2540,3070))),
      y+mix(-21,rise,top),z-mix(57,depth,top)];
  }
  // The glass run and wiper share the sash. Blend the sill into the
  // sloping edge of the A pillar and the short rear quarter return.
  const rail=profile(x,front?runA:runC);
  const height=front?profile(x,[1850,9,2050,8,2150,-4,2510,-6]):
    profile(x,[2900,0,3230,-3,3360,-15]);
  const lift=ramp(y,995,front?1070:1090);
  const depth=mix(rail,mix(54,rail,ramp(y,1090,1340)),post);
  return [x+(front?21:-17)*post*(1-ramp(y,front?1170:1250,front?1345:1350)),
    y+mix(-19,height,lift),z-mix(48,depth,lift)];
}

const pressX=[3460,42,3610,0,3980,0,4230,-27,4350,-68,4400,-80];
const pressY=[3460,-57,3560,-40,3630,-34,3970,-34,4040,-24,4120,-22,4170,-22,4220,-41,4400,-47];
const pressZ=[3460,-72,3610,-61,3820,-43,4000,-29,4100,-23,4170,-28,4250,-16,4310,-14,4420,12];
function pressing(x,y,z){
  const flank=ramp(z,410,565);
  const rim=ramp(z,539+.084*(x-3510),594+.04*(x-3510))*ramp(x,3560,3640)*ramp(x,4090,3970);
  return [x+profile(x,pressX)-48*ramp(z,410,565)*ramp(y,1070,977),
    y+mix(-28,profile(x,pressY),ramp(y,800,1030))+8*rim,
    z+flank*profile(x,pressZ)];
}
function channel(x,y,z){
  const outer=ramp(z,500,profile(x,[3500,597,3620,637,4140,665,4300,660,4410,635]));
  const shoulder=outer*ramp(y,830,988);
  return [x-47+(39+23*ramp(y,955,995))*shoulder*ramp(x,4300,4420),y-42+shoulder*profile(x,[3500,74,3730,65,3940,51,4160,44,4300,43,4400,60]),
    z-42+shoulder*profile(x,[3500,-56,3650,-50,3830,-37,4050,-23,4190,-14,4330,0,4410,9])];
}
function lining(x,y,z){
  return [x,y-30,z+ramp(x,3618,3980)*(z-480)*.47];
}

// Thin cuts in the original seals can span several profile stations.
// Restore positive projected area at those cuts. Translate split copies
// of the same vertex together so that a hard normal cannot open a seam.
function preserveWinding(source,copy){
  const index=source.index?.array;
  if(!index)return;
  const p=source.attributes.position,q=copy.attributes.position;
  const a=new Vector3(),b=new Vector3(),c=new Vector3(),normal=new Vector3();
  const dir=new Vector3(),shift=new Vector3(),splits=new Map();
  function offset(i){
    if(!splits.has(i)){
      const peers=[];
      for(let j=0;j<p.count;j++)
        if(p.getX(j)===p.getX(i)&&p.getY(j)===p.getY(i)&&p.getZ(j)===p.getZ(i))peers.push(j);
      splits.set(i,peers);
    }
    for(const j of splits.get(i))
      q.setXYZ(j,q.getX(j)+shift.x,q.getY(j)+shift.y,q.getZ(j)+shift.z);
  }
  for(let pass=0;pass<10;pass++){
    let changed=false;
    for(let t=0;t<index.length;t+=3){
      const i=index[t],j=index[t+1],k=index[t+2];
      a.fromBufferAttribute(p,i);
      normal.crossVectors(b.fromBufferAttribute(p,j).sub(a),c.fromBufferAttribute(p,k).sub(a));
      a.fromBufferAttribute(q,i);
      const area=normal.dot(dir.crossVectors(b.fromBufferAttribute(q,j).sub(a),c.fromBufferAttribute(q,k).sub(a)));
      const stock=normal.lengthSq();
      if(area>=.03*stock)continue;
      // The three area gradients are perpendicular to the opposite edges.
      b.cross(normal);c.cross(normal);
      dir.subVectors(b,c);
      const step=(.35*stock-area)/(dir.lengthSq()+b.lengthSq()+c.lengthSq());
      if(!Number.isFinite(step))continue;
      shift.copy(dir).multiplyScalar(step);offset(i);
      shift.copy(c).multiplyScalar(step);offset(j);
      shift.copy(b).multiplyScalar(-step);offset(k);
      changed=true;
    }
    if(!changed)break;
  }
}

const seals=/^door-seals-(front|rear)-door-(weatherstrip(?:-tape)?|glass-run|glass-wiper)-[lr]$/;
export function fitClosure(record,mesh){
  const id=record.component_id,seal=seals.exec(id);
  let fit;
  if(seal)fit=(x,y,z)=>door(x,y,z,seal[1]==="front",seal[2].startsWith("weatherstrip"));
  else if(id==="closure-structure-liftback-inner-pressing")fit=pressing;
  else if(id==="closure-structure-liftback-bottom-return"){
    mesh.matrix.makeTranslation(-.080,-.028,0);
    return true;
  }else if(/^closure-trim-liftback-side-window-trim-[lr]$/.test(id))fit=lining;
  else if(/^aperture-supports-tailgate-channel-[lr]$/.test(id))fit=channel;
  else return false;
  const copy=mesh.geometry.clone(),p=copy.attributes.position;
  for(let i=0;i<p.count;i++){
    const sign=Math.sign(p.getZ(i));
    const [x,y,z]=fit(1000*p.getX(i),1000*p.getY(i),1000*Math.abs(p.getZ(i)));
    p.setXYZ(i,x*.001,y*.001,sign*z*.001);
  }
  preserveWinding(mesh.geometry,copy);
  copy.deleteAttribute("normal");
  copy.computeVertexNormals();
  copy.computeBoundingBox();
  copy.computeBoundingSphere();
  mesh.geometry=copy;
  mesh.matrix.identity();
  return true;
}
