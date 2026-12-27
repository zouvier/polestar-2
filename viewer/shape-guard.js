// A smooth map can still fold a long, thin triangle between samples.
// Preserve its signed area in its original tangent plane. Only damaged
// faces and their direct neighbours need another look.
export function guardShape(original,sculpted){
  const p=original.attributes.position.array;
  const q=sculpted.attributes.position.array;
  const index=original.index.array;
  const n=original.attributes.normal.array,m=sculpted.attributes.normal.array;
  const bits=new Uint32Array(p.buffer,p.byteOffset,p.length);
  let head,next,pass=0;
  const dirty=new Set();

  // Look up incident faces by original location, including the other
  // copies at a split normal. Build the adjacency only on first repair.
  function bucket(i){
    return ((Math.imul(bits[i],73856093)^Math.imul(bits[i+1],19349663)^
      Math.imul(bits[i+2],83492791))>>>0)&(head.length-1);
  }
  function move(a,x,y,z){
    if(!head){
      head=new Int32Array(2**Math.ceil(Math.log2(p.length)));
      next=new Int32Array(index.length);
      for(let k=0;k<index.length;k++){
        const h=bucket(3*index[k]);
        next[k]=head[h];head[h]=k+1;
      }
    }
    x+=q[a];y+=q[a+1];z+=q[a+2];
    for(let k=head[bucket(a)]-1;k>=0;k=next[k]-1){
      const b=3*index[k];
      if(p[a]!==p[b]||p[a+1]!==p[b+1]||p[a+2]!==p[b+2])continue;
      q[b]=x;q[b+1]=y;q[b+2]=z;
      dirty.add(k-k%3);
    }
  }
  function check(k){
    const a=3*index[k],b=3*index[k+1],c=3*index[k+2];
    let x=p[b]-p[a],y=p[b+1]-p[a+1],z=p[b+2]-p[a+2];
    let u=p[c]-p[a],v=p[c+1]-p[a+1],w=p[c+2]-p[a+2];
    let nx=y*w-z*v,ny=z*u-x*w,nz=x*v-y*u;
    x=q[b]-q[a];y=q[b+1]-q[a+1];z=q[b+2]-q[a+2];
    u=q[c]-q[a];v=q[c+1]-q[a+1];w=q[c+2]-q[a+2];
    const sx=y*w-z*v,sy=z*u-x*w,sz=x*v-y*u;
    let dot=sx*nx+sy*ny+sz*nz;
    if(dot>0){
      // A split normal can point across a sliver even before shaping.
      // Preserve which side of the surface the original face showed.
      const i=m[a]+m[b]+m[c],j=m[a+1]+m[b+1]+m[c+1],l=m[a+2]+m[b+2]+m[c+2];
      const front=sx*i+sy*j+sz*l;
      if(front>=0)return;
      if(nx*(n[a]+n[b]+n[c])+ny*(n[a+1]+n[b+1]+n[c+1])+nz*(n[a+2]+n[b+2]+n[c+2])<0)return;
      const scale=Math.sqrt((nx*nx+ny*ny+nz*nz)/(i*i+j*j+l*l))*.2;
      nx=i*scale;ny=j*scale;nz=l*scale;
      dot=front*scale;
    }
    // Project along the gradient of signed area. Share the offset among
    // all three corners so the centre of the face does not move.
    const bx=v*nz-w*ny,by=w*nx-u*nz,bz=u*ny-v*nx;
    const cx=ny*z-nz*y,cy=nz*x-nx*z,cz=nx*y-ny*x;
    const ax=-bx-cx,ay=-by-cy,az=-bz-cz;
    const norm=ax*ax+ay*ay+az*az+bx*bx+by*by+bz*bz+cx*cx+cy*cy+cz*cz;
    if(!norm)return;
    // Leave room for neighbouring constraints. On a stalled sliver
    // take at least a float-sized step (positions are in metres).
    const area=nx*nx+ny*ny+nz*nz;
    const goal=pass<3 ? .26 : .62;
    const s=Math.max((goal*area-dot)/norm,pass<2?0:8e-7/Math.sqrt(norm));
    move(a,s*ax,s*ay,s*az);
    move(b,s*bx,s*by,s*bz);
    move(c,s*cx,s*cy,s*cz);
  }
  for(let k=0;k<index.length;k+=3)check(k);
  if(!head)return;
  // A repair can disturb a thin adjacent return. Revisit only its ring,
  // bounding work even for a mesh with unsatisfiable local constraints.
  for(;pass<96&&dirty.size;pass++){
    const faces=Array.from(dirty);
    dirty.clear();
    for(const k of faces)check(k);
  }
  sculpted.attributes.position.needsUpdate=true;
  sculpted.boundingBox=sculpted.boundingSphere=null;
}
