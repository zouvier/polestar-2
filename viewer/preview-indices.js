// Only for the quantized web preview. Store zigzag deltas in two byte
// planes so gzip can compress the mostly empty high bytes together.
// The signed difference wraps at 16 bits, just like the vertex index.
export function packIndices(indices){
  const n=indices.length,bytes=new Uint8Array(2*n);
  let last=0;
  for(let i=0;i<n;i++){
    const delta=(indices[i]-last)<<16>>16;
    const code=(delta<<1)^(delta>>15);
    bytes[i]=code;
    bytes[i+n]=code>>>8;
    last=indices[i];
  }
  return bytes;
}

export function unpackIndices(bytes){
  const n=bytes.length/2;
  if(!Number.isInteger(n))throw Error("Incomplete preview index");
  const indices=new Uint16Array(n);
  let last=0;
  for(let i=0;i<n;i++){
    const code=bytes[i]|(bytes[i+n]<<8);
    indices[i]=last+((code>>>1)^-(code&1));
    last=indices[i];
  }
  return indices;
}
