// The display pack uses rest coordinates in glTF metres. Its original pick
// identifies the source group, not necessarily every part drawn by that group.
// Use existing edges only. The viewer gets motion, visibility and selection
// from the new owner, but the display finish stays with the surface.
function partition(group,owner){
  const {position:p,index}=group;
  const parts=new Map();
  for(let i=0;i<index.length;i+=3){
    const a=3*index[i],b=3*index[i+1],c=3*index[i+2];
    const id=owner((p[a]+p[b]+p[c])/3,(p[a+1]+p[b+1]+p[c+1])/3,(p[a+2]+p[b+2]+p[c+2])/3);
    if(!parts.has(id))parts.set(id,[]);
    parts.get(id).push(index[i],index[i+1],index[i+2]);
  }
  // Focus, ray tests and clipping need local bounds. Compact by source
  // index, never by position, so split normals and UV seams survive.
  return Array.from(parts,([id,faces])=>{
    if(faces.length===index.length)return id===group.id?group:{...group,id};
    const vertices=new Map();
    const local=Uint32Array.from(faces,k=>{
      if(!vertices.has(k))vertices.set(k,vertices.size);
      return vertices.get(k);
    });
    function attribute(source,width){
      const out=new Float32Array(vertices.size*width);
      for(const [from,to] of vertices)
        for(let j=0;j<width;j++)out[to*width+j]=source[from*width+j];
      return out;
    }
    return {position:attribute(p,3),normal:attribute(group.normal,3),uv:attribute(group.uv,2),
      index:local,material:group.material,id};
  });
}

function bindGroup(group){
  const {id,material,position}=group,side=id.at(-1);
  if(material==="gloss"){
    // Only the pedestal stays on the door during a fold. The dark shell
    // under the painted cap is the moving shroud, above the pivot.
    if(/^mirrors-mirror-lower-cover-[lr]$/.test(id))
      return {...group,id:"mirrors-lower-shroud-"+side};
    if(/^door-frames-front-door-sash-outer-pressing-[lr]$/.test(id))
      return {...group,id:"door-frames-front-door-upper-moulding-"+side};
    if(/^door-frames-rear-door-quarter-applique-[lr]$/.test(id)){
      // Follow the two angled joins where the strips widen into the quarter.
      const upper="door-frames-rear-door-upper-moulding-"+side;
      const belt="door-frames-rear-door-belt-moulding-"+side;
      return partition(group,(x,y)=>x-Math.abs(y-1.2)>3.222?id:y>1.2?upper:belt);
    }
  }
  if(id==="cladding-lower-front-lip"&&material==="cladding"){
    // At the front of each arch the lip ends at the 305 mm shoulder.
    // The trailing feet of the flares extend below that line.
    return partition(group,(x,y,z)=>x<.5&&y<.305?id:
      z>0?"cladding-front-wheel-flare-l":"cladding-front-wheel-flare-r");
  }
  const door=material==="paint"&&/^panels-(front|rear)-door-[lr]$/.exec(id);
  if(door&&position.some((v,i)=>i%3===1&&v>1.2)){
    // Only the inner return continues over the window. Pick the waist
    // seam on each post separately, including the rising rear belt line.
    const sash="door-frames-"+door[1]+"-door-sash-outer-pressing-"+side;
    return partition(group,(x,y)=>{
      const waist=door[1]==="front" ? (x<2 ? .988 : 1.017)
        : (x<3 ? .784+.1*x : 1.292-.05*x);
      return y>waist?sash:id;
    });
  }
  return group;
}

export function bindExterior(data,records){
  const bound=data.flatMap(bindGroup);
  for(const {id} of bound)if(!records.has(id))throw Error("Unknown exterior component "+id);
  return bound;
}
