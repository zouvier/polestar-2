// An original can be off screen and still be useful on the very next click.
// Account for decoded vertex and index arrays, separate from preview proxies
// and the verified compressed blocks. This is not a process or GPU memory cap.
function bytes(geo){
  let n=geo.index?.array.byteLength??0;
  for(const a of Object.values(geo.attributes))n+=a.array.byteLength;
  return n;
}

export function meshCache(load,{budget,grace}){
  const entries=new Map();
  let active=new Set(),revision=0,pending=false,timer,background=false;
  function drop(r,entry){
    entry.mesh.geometry.dispose();
    entries.delete(r);
  }
  function trim(){
    clearTimeout(timer);
    if(pending)return;
    let total=0;
    const inactive=[];
    for(const [r,e] of entries){
      if(!e.mesh||active.has(r))continue;
      total+=e.bytes;
      inactive.push([r,e]);
    }
    inactive.sort((a,b)=>a[1].used-b[1].used);
    for(const [r,e] of inactive){
      if(total<=budget)break;
      drop(r,e);
      total-=e.bytes;
    }
  }
  function request(r){
    const existing=entries.get(r);
    if(existing)return existing.ready;
    const e={used:0};
    entries.set(r,e);
    e.ready=load(r).then(mesh=>{
      e.mesh=mesh;
      e.bytes=bytes(mesh.geometry);
      // A superseded view can finish a few requests after the new view
      // has settled. They were never displayed and are safe to discard.
      if(!pending&&!active.has(r))drop(r,e);
    }).catch(err=>{entries.delete(r);throw err;});
    return e.ready;
  }
  return {
    get:r=>entries.get(r)?.mesh,
    get size(){return entries.size;},
    request,
    begin(){
      clearTimeout(timer);
      pending=true;
    },
    abort(){
      pending=false;
      // Leave the last displayed scene intact. Late arrivals are discarded
      // by request() unless another view has started using them.
      for(const [r,e] of entries)if(e.mesh&&!e.used&&!active.has(r))drop(r,e);
      trim();
    },
    // Only the latest sync commits, after the displayed scene was swapped.
    commit(exact,selected,layer){
      pending=false;
      active=new Set(exact);
      if(selected)active.add(selected);
      ++revision;
      let spare=0;
      for(const [r,e] of entries){
        if(!e.mesh)continue;
        if(r.layer!=="cabin"&&r.layer!=="exterior"&&r.layer!==layer)drop(r,e);
        else if(active.has(r))e.used=revision;
        else spare+=e.bytes;
      }
      if(spare<=budget)return;
      if(background)trim();
      else timer=setTimeout(trim,grace);
    },
    background(hidden){
      background=hidden;
      if(hidden)trim();
    }
  };
}
