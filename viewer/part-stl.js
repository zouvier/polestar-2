// GLB stores binary32 metres. Converting those coordinates back to mm
// can move one corner across a nearby edge. The inspector stores the
// few low bits needed to recover the installed STL for each component.
export const header="P2 MY24 | mm | reconstructed display model | no physical fit validation";
export function predictedMM(pos){
  const out=new Float32Array(pos.length);
  for(let i=0;i<pos.length;i+=3){
    out[i]=pos[i]*1000;out[i+1]=-pos[i+2]*1000;out[i+2]=pos[i+1]*1000;
  }
  return out;
}

export function restoreSTL(pos,indices,delta){
  const xyz=predictedMM(pos),bits=new Uint32Array(xyz.buffer),n=pos.length/3;
  if(delta.length<n||(delta.length-n)%8)throw Error("Truncated STL correction data");
  for(let i=0;i<n;i++){
    const code=delta[i];
    if(code>26)throw Error("Bad STL coordinate adjustment");
    bits[3*i]+=code%3-1;
    bits[3*i+1]+=Math.floor(code/3)%3-1;
    bits[3*i+2]+=Math.floor(code/9)-1;
  }
  // Coordinates very close to an axis can be many ulps apart between
  // two evaluations of the same surface. Store those values literally.
  const patch=new DataView(delta.buffer,delta.byteOffset,delta.byteLength);
  let p=n;
  while(p<delta.length){
    const index=patch.getUint32(p,true);
    if(index<0x80000000)break;
    const i=index-0x80000000;
    if(i>=bits.length)throw Error("Invalid coordinate reference");
    bits[i]=patch.getUint32(p+4,true);
    p+=8;
  }
  return indexedSTL(xyz,indices,patch,p);
}

// Coordinates are already in installed vehicle millimetres. This path also
// accepts project surfaces without the original binary32 correction stream.
export function indexedSTL(xyz,indices,patch=null,p=0){
  const bits=new Uint32Array(xyz.buffer,xyz.byteOffset,xyz.length);
  const bytes=new Uint8Array(84+50*(indices.length/3)),view=new DataView(bytes.buffer);
  bytes.set(new TextEncoder().encode(header));view.setUint32(80,indices.length/3,true);
  for(let i=0,k=84;i<indices.length;i+=3,k+=50){
    const a=3*indices[i],b=3*indices[i+1],c=3*indices[i+2];
    const x=xyz[b]-xyz[a],y=xyz[b+1]-xyz[a+1],z=xyz[b+2]-xyz[a+2];
    const u=xyz[c]-xyz[a],v=xyz[c+1]-xyz[a+1],w=xyz[c+2]-xyz[a+2];
    const nx=y*w-z*v,ny=z*u-x*w,nz=x*v-y*u,len=Math.sqrt(nx*nx+ny*ny+nz*nz);
    if(!(len>0))throw Error("Invalid STL triangle");
    view.setFloat32(k,nx/len,true);view.setFloat32(k+4,ny/len,true);view.setFloat32(k+8,nz/len,true);
    for(let j=0;j<3;j++){
      view.setUint32(k+12+4*j,bits[a+j],true);
      view.setUint32(k+24+4*j,bits[b+j],true);
      view.setUint32(k+36+4*j,bits[c+j],true);
    }
  }
  // Rare differences such as a signed-zero normal are stored explicitly.
  // The correction table cannot change any vertex or triangle index.
  for(;patch&&p<patch.byteLength;p+=8){
    const i=patch.getUint32(p,true);
    if(i>=indices.length)throw Error("Invalid normal reference");
    view.setUint32(84+50*Math.floor(i/3)+4*(i%3),patch.getUint32(p+4,true),true);
  }
  return bytes;
}
