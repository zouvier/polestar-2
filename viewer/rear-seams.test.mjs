import assert from "node:assert/strict";
import test from "node:test";
import {checkRearLayout} from "./rear-seam-check.mjs";

const header="panels-roof-header",seal="glazing-seals-heated-rear-glass-seal";
const rail="panels-rear-quarter-and-roof-rail-",post="aperture-supports-c-pillar-inner-";
const pressing="closure-structure-liftback-inner-pressing";

// Small metadata fixtures from the generated parts reports (vehicle mm).
// Only the stream test needs geometry bytes and the full display sightlines.
function sample(extended=true,stepped=true){
  const parts=[],exterior=[],ranges={};
  function add(component_id,assembly_id,lo,hi,vertices,triangles,compact){
    const motion_track=assembly_id==="liftback"?"liftback":"";
    const ids={component_id,assembly_id,motion_track};
    const geometry={min_mm:lo,max_mm:hi,spans_mm:hi.map((x,k)=>x-lo[k]),vertices,triangles};
    parts.push({...ids,geometry});
    const blob="b"+parts.length;
    const metres=x=>Math.fround(x*.001);
    exterior.push({...ids,blob,i:triangles*3,min:[lo[0],lo[2],-hi[1]].map(metres),max:[hi[0],hi[2],-lo[1]].map(metres)});
    ranges[blob]=[0,...compact];
  }
  if(extended)add(header,"roof-header",[3265.033339,-618.516273,1324.007791],[3530.22828,618.516273,1438.378182],87552,175100,[7877,45930,224]);
  else add(header,"roof-header",[3265.033339,-612.75,1323.53241],[3492.828715,612.75,1438.378182],75360,150716,[6578,38430]);
  if(stepped)add(seal,"liftback",[3558.88898,-637.122191,1106.811384],[4260.138739,637.122191,1377.49645],10070,20140,[5168,25452,4915]);
  else add(seal,"liftback",[3558.88898,-635.390285,1106.811384],[4260.138739,635.390285,1377.49645],10026,20052,[420,2406]);
  add(pressing,"liftback",[3463,-627,782],[4498.231324,627,1378.987642],122391,244842,stepped?[1313,6675]:[192,723]);
  add(rail+"l","rear-quarter-l",[1277.340399,-921.060566,594],[4450.254012,-510.495811,1438.879409],133048,266120,extended?[12824,70830,36]:[12790,70626]);
  add(rail+"r","rear-quarter-r",[1277.340399,510.495811,594],[4450.254012,921.060566,1438.879409],129706,259432,extended?[12315,68028,35]:[12282,67830]);
  add(post+"l","body-structure",[3069,-719.831104,323],[3543.743051,-562.038333,1293],18989,37974,extended?[1755,9222]:[1767,9102]);
  add(post+"r","body-structure",[3069,562.038333,323],[3543.743051,719.831104,1293],18988,37972,extended?[1784,9426]:[909,4554]);
  const row=id=>exterior.find(r=>r.component_id===id);
  const source=id=>parts.find(r=>r.component_id===id);
  return {parts,exterior,row,source,ranges,check:()=>checkRearLayout(parts,exterior,ranges)};
}

test("the fixed fold and moving foot select independent checks",()=>{
  for(const extended of [true,false])for(const stepped of [true,false]){
    const {roof,glass}=sample(extended,stepped).check();
    assert.deepEqual(roof.map(r=>r.component_id),extended?[header,rail+"l",post+"l",rail+"r",post+"r"]:[]);
    assert.deepEqual(glass.map(r=>r.component_id),stepped?[seal,pressing]:[]);
  }
});

test("each rear member requires a source, a single layer entry, a range and the right track",()=>{
  for(const id of [header,rail+"l",post+"l",rail+"r",post+"r",seal,pressing]){
    for(const field of ["parts","exterior"]){
      const s=sample(),rows=s[field];
      const [item]=rows.splice(rows.findIndex(r=>r.component_id===id),1);
      assert.throws(s.check,/Expected one/);
      rows.push(item,item);
      assert.throws(s.check,/Expected one/);
    }
    const s=sample(),row=s.row(id);
    row.motion_track=s.source(id).motion_track="hood";
    assert.throws(s.check,/track/);
    const t=sample();
    delete t.ranges[t.row(id).blob];
    assert.throws(t.check,/range/);
  }
});

test("a stale source or a missing correction count cannot skip a rear check",()=>{
  for(const id of [header,seal,rail+"l",rail+"r"]){
    const s=sample(),range=s.ranges[s.row(id).blob];
    const count=range.pop();
    assert.throws(s.check,/precision/);
    for(const n of [0,count-1,count+1]){
      range[3]=n;
      assert.throws(s.check,/precision/);
    }
    const t=sample();
    delete t.source(id).geometry.vertices;
    assert.throws(t.check,/source counts/);
  }
  const s=sample();
  for(const range of Object.values(s.ranges))range.length=3;
  assert.throws(s.check,/precision/);
});

test("short, narrow and displaced profiles fail even when the report and manifest agree",()=>{
  for(const [id,k,x] of [[header,0,3490],[header,1,610],[header,1,615],[seal,1,635],[seal,1,636.5],[seal,2,1376]]){
    const s=sample(),g=s.source(id).geometry,r=s.row(id);
    g.max_mm[k]=x;
    g.spans_mm[k]=x-g.min_mm[k];
    if(k===1)r.min[2]=Math.fround(-x*.001);
    else r.max[k===0?0:1]=Math.fround(x*.001);
    assert.throws(s.check,/selector|extent/);
  }
  const s=sample();
  s.row(header).max[0]=3.49;
  s.row(seal).max[2]=.635;
  assert.throws(s.check,/bound/);
  const t=sample();
  t.row(seal).max[2]=.635;
  t.row(seal).motion_track="";
  assert.throws(t.check,/track/);
});
