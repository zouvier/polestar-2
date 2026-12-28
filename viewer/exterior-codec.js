// Split 32-bit lanes by byte significance and predict from the preceding
// vertex, never rounding a float. The same stream also handles local indices.
function transpose(source,destination,layout,encode){
  const words=encode?source:destination,bytes=encode?destination:source;
  let offset=0;
  for(const [vertices,indices] of layout){
    if(!Number.isSafeInteger(vertices)||vertices<3||!Number.isSafeInteger(indices)||indices<3||
       indices%3||offset+vertices*8+indices>words.length)throw Error("Invalid exterior layout");
    for(const [n,width] of [[vertices,3],[vertices,3],[vertices,2],[indices,1]]){
      for(let k=0;k<width;k++){
        const p=4*(offset+k*n);
        let last=0;
        for(let j=0;j<n;j++){
          const i=offset+j*width+k;
          if(encode){
            const delta=words[i]-last;
            last=words[i];
            bytes[p+j]=delta;
            bytes[p+n+j]=delta>>>8;
            bytes[p+2*n+j]=delta>>>16;
            bytes[p+3*n+j]=delta>>>24;
          }else{
            const delta=bytes[p+j]|bytes[p+n+j]<<8|bytes[p+2*n+j]<<16|bytes[p+3*n+j]<<24;
            last=(last+delta)>>>0;
            words[i]=last;
          }
        }
      }
      offset+=n*width;
    }
  }
  if(offset!==words.length||offset*4!==bytes.length)throw Error("Exterior length mismatch");
  return destination;
}
export function encodeExterior(words,layout){
  return transpose(words,new Uint8Array(words.byteLength),layout,true);
}
export function decodeExterior(bytes,layout){
  const data=transpose(bytes,new Uint32Array(bytes.byteLength/4),layout,false);
  let start=0;
  const take=n=>{
    const values=new Float32Array(data.buffer,start*4,n);
    start+=n;
    return values;
  };
  return layout.map(([v,i,material,id])=>{
    const position=take(3*v),normal=take(3*v),uv=take(2*v);
    const index=data.subarray(start,start+i);
    start+=i;
    for(const k of index)if(k>=v)throw Error("Invalid exterior index");
    return {position,normal,uv,index,material,id};
  });
}
