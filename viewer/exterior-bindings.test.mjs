import assert from "node:assert/strict";
import test from "node:test";
import {createHash} from "node:crypto";
import {readFileSync} from "node:fs";
import {join} from "node:path";
import {gunzipSync} from "node:zlib";
import {bindExterior} from "./exterior-bindings.js";
import {decodeExterior} from "./exterior-codec.js";

const records=ids=>new Map(ids.map(component_id=>[component_id,{component_id,layer:"exterior"}]));
function fixture(id,material,points){
  const position=[],normal=[],uv=[],index=[];
  for(const [x,y,z] of points){
    const k=position.length/3;
    position.push(x,y,z, x+.003,y,z, x,y+.003,z);
    normal.push(-0,0,1, 0,0,1, 0,1,0);
    uv.push(.1,k, .2,-0, .3,1);
    index.push(k+2,k,k+1);
  }
  return {id,material,position:new Float32Array(position),normal:new Float32Array(normal),
    uv:new Float32Array(uv),index:new Uint32Array(index)};
}

// Compare the exact bits in draw order, including repeated positions with
// distinct UVs, signed zero, the winding and the source material.
function faces(group){
  const result=[];
  for(let i=0;i<group.index.length;i+=3){
    const bits=[group.material];
    for(const k of group.index.subarray(i,i+3)){
      for(const [a,n] of [[group.position,3],[group.normal,3],[group.uv,2]])
        bits.push(...new Uint32Array(a.buffer,a.byteOffset+4*n*k,n));
    }
    result.push(bits.join(","));
  }
  return result;
}
function check(group,owners){
  const before=structuredClone(group);
  const result=bindExterior([group],records([group.id,...owners]));
  assert.deepEqual(group,before);
  assert.equal(result.length,new Set(owners).size);
  const expected=faces(before);
  for(const part of result){
    assert(part.index instanceof Uint32Array);
    assert.deepEqual(faces(part),expected.filter((_,i)=>owners[i]===part.id));
    const n=new Set(part.index).size;
    assert.equal(part.position.length,3*n);
    assert.equal(part.normal.length,3*n);
    assert.equal(part.uv.length,2*n);
  }
  return result;
}

test("each flare includes its low foot without taking the front lip",()=>{
  const lip="cladding-lower-front-lip",left="cladding-front-wheel-flare-l",right="cladding-front-wheel-flare-r";
  check(fixture(lip,"cladding",[
    [.43,.30,.86],[.43,.32,.86],[1.3,.24,-.88],[-.02,.22,-.43],[1.3,.24,.88],[.43,.32,-.86],
    [.43,.30,.86]
  ]),[lip,left,right,lip,left,right,lip]);
});

for(const side of ["l","r"]){
  const z=side==="l" ? .74 : -.74;
  const frame=(door,part)=>"door-frames-"+door+"-door-"+part+"-"+side;
  test("the mirror shell folds while the pedestal stays on the front door "+side,()=>{
    const shell=fixture("mirrors-mirror-lower-cover-"+side,"gloss",[[1.68,1,.9*Math.sign(z)]]);
    const shroud="mirrors-lower-shroud-"+side;
    const [bound]=check(shell,[shroud]);
    assert.equal(bound.position,shell.position);
    assert.throws(()=>bindExterior([shell],records([shell.id])),/Unknown exterior component/);
    const steady=[["mirrors-pedestal-","gloss"],["mirrors-reflector-","mirror"],
      ["side-glass-front-door-glass-","glass"],["side-glass-rear-door-glass-","glass"],
      ["cladding-lower-sill-","cladding"],["door-frames-rear-door-b-post-applique-","gloss"]];
    const groups=steady.map(([id,kind])=>fixture(id+side,kind,[[1.7,.99,z]]));
    const unchanged=bindExterior(groups,records(groups.map(g=>g.id)));
    groups.forEach((g,i)=>assert.equal(unchanged[i],g));
  });
  test("upper and lower trim have separate picks from the quarter and pressing "+side,()=>{
    const quarter=frame("rear","quarter-applique"),belt=frame("rear","belt-moulding");
    check(fixture(quarter,"gloss",[[2.7,1.35,z],[3.4,1.2,z],[2.7,1.02,z],[3.44,1.17,z]]),
      [frame("rear","upper-moulding"),quarter,belt,quarter]);
    check(fixture(frame("front","sash-outer-pressing"),"gloss",[[2.1,1.32,z]]),
      [frame("front","upper-moulding")]);
    check(fixture(belt,"seal",[[3,.96,z]]),[belt]);
  });
  test("split only returns that actually reach the window frame "+side,()=>{
    for(const front of [true,false]){
      const door=front?"front":"rear",id="panels-"+door+"-door-"+side;
      const sash=frame(door,"sash-outer-pressing");
      const a=front?1.49:2.54,b=front?2.45:3.4;
      const press=fixture(id,"paint",[[a,.96,z],[a,1.09,z],[b,1.3,z],[b,front?1.01:1.1,z]]);
      check(press,[id,sash,sash,id]);
      const skin=fixture(id,"paint",[[b,front?1.01:1.13,z]]);
      assert.equal(check(skin,[id])[0],skin);
    }
  });
}

// Optional local regression against the assembled display pack. Point
// EXTERIOR_SITE at a directory containing index.html and its blocks/.
const site=process.env.EXTERIOR_SITE;
if(site)test("assembled exterior keeps every triangle and the native motion owners",()=>{
  const html=readFileSync(join(site,"index.html"),"utf8");
  const manifest=JSON.parse(html.match(/id="exterior">(.*?)<\/script>/)[1]);
  const source=html.match(/<script id="program"[^>]*data-source="(b\d+)"/)[1];
  const encoded=html.split('<template id="'+source+'"><!--')[1].split("-->")[0];
  const model=JSON.parse(gunzipSync(Buffer.from(encoded,"base64")));
  const preview=JSON.parse(html.match(/id="groups">(.*?)<\/script>/)[1]).preview.ranges;
  const native=new Map(model.layers.exterior.map(r=>[r.component_id,{...r,layer:"exterior"}]));
  const bytes=manifest.geometry.map(hash=>{
    assert.match(hash,/^[\da-f]{64}$/);
    const b=readFileSync(join(site,"blocks",hash+".bin"));
    assert.equal(createHash("sha256").update(b).digest("hex"),hash);
    return b;
  });
  const groups=decodeExterior(gunzipSync(Buffer.concat(bytes)),manifest.layout);
  assert.equal(groups.length,354);
  const bound=bindExterior(groups,native);
  assert.equal(bound.length,364);
  assert.equal(new Set(bound.map(g=>g.id)).size,231);
  const totals={};
  for(const g of bound){
    const r=native.get(g.id);
    assert(r.display&&!r.shared_owner&&!r.mm,g.id);
    // Only the cowl also has a retained technical mesh. Packed groups
    // render directly, without a second shell in the preview or full scene.
    if(r.blob){
      assert.equal(g.id,"front-compartment-lower-windscreen-cowl");
      assert(preview[r.blob],g.id);
    }else assert(!r.v&&!r.i&&!r.min&&!r.max,g.id);
    const key=r.motion_track||"fixed";
    totals[key]=(totals[key]||0)+g.index.length/3;
  }
  const expected={fixed:342074,hood:5872,liftback:56184,"charge-flap":532};
  for(const side of ["l","r"])for(const [name,n] of Object.entries({
    "front-door":19256,"front-window":168,mirror:7448,"rear-door":35852,"rear-window":120
  }))expected[name+"-"+side]=n;
  assert.deepEqual(totals,expected);
  function track(id,key,parent=""){
    assert(bound.some(g=>g.id===id),id);
    assert.equal(native.get(id).motion_track,key,id);
    if(key)assert.equal(model.channels[key].parent,parent,id);
  }
  for(const side of ["l","r"]){
    const front="front-door-"+side,rear="rear-door-"+side;
    track("mirrors-pedestal-"+side,front);
    track("mirrors-lower-shroud-"+side,"mirror-"+side,front);
    track("side-glass-front-door-glass-"+side,"front-window-"+side,front);
    track("side-glass-rear-door-glass-"+side,"rear-window-"+side,rear);
    track("door-frames-rear-door-quarter-applique-"+side,rear);
    track("cladding-lower-sill-"+side,"");
    track("cladding-front-wheel-flare-"+side,"");
    track("tail-lamps-outer-light-guide-"+side,"");
    track("tail-lamps-liftback-upper-light-guide-"+side,"liftback");
  }
  track("glazing-seals-heated-rear-glass-frit","liftback");
  track("panels-hood","hood");
  track("panels-charge-flap-l","charge-flap");
  for(const group of groups){
    const parts=bindExterior([group],native);
    if(parts[0]!==group)assert.deepEqual(parts.flatMap(faces).sort(),faces(group).sort(),group.id);
  }
});
