import {test} from "node:test";
import assert from "node:assert/strict";
import drawings from "../config/wiring.json" with {type:"json"};
import links from "../config/fuse-links.json" with {type:"json"};
import {fuseKey,fuses,unassigned} from "./fuses.js";
import {drawingCount,fuseLink,pdfPage,relatedDrawings,subsystems,wiringIndex} from "./wiring.js";

const bar="tail-lamps-liftback-light-bar",camera="smartzone-front-camera-case";
const find=wiringIndex(new Map([[bar,{component:"Liftback light bar"}],["headlights-headlamp-cover-l",{component:"Headlamp cover L"}]]));
const numbers=(q,system)=>find(q,system).map(r=>r.page);

test("physical PDF pages, printed sheet labels and journal IDs remain distinct",()=>{
  const all=find();
  assert.equal(all.length,drawingCount);
  assert.equal(new Set(all.map(s=>s.page)).size,drawingCount);
  assert.deepEqual(new Set(subsystems.flatMap(system=>numbers("",system))),new Set(numbers("")));
  for(const {page,printed} of all){
    assert(Number.isInteger(page)&&page>=1&&page<=147);
    assert.match(printed,/^\d+\/146$/);
    assert.deepEqual(numbers("PDF p. "+page),[page]);
    assert.deepEqual(numbers("sheet "+printed),[page]);
    assert.equal(pdfPage(page),"https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page="+page);
  }
  assert.deepEqual(numbers("sheet 63"),[67]);
  assert.deepEqual(numbers("6/146"),[67]); // A brake device, not the printed fuse sheet.
  assert.deepEqual(numbers("sheet 6/146"),[7]);
  for(const q of ["0","page 147","16","4/999","???","1/4","4/277","EF99","CF55_2","hood 37","31689535"])assert.deepEqual(numbers(q),[],q);
});

test("only the exact reference owns its 3D links, including shared group keys",()=>{
  const keys=new Set();
  for(const sheet of drawings){
    assert(sheet.note.trim()&&sheet.title.trim());
    assert.deepEqual(sheet.devices.flatMap(d=>d.parts).sort(),[...sheet.parts].sort());
    assert.equal(new Set(sheet.devices.map(d=>d.id)).size,sheet.devices.length);
    for(const d of sheet.devices){
      assert(["component","group","context"].includes(d.relationship));
      assert.equal(d.relationship==="context",d.parts.length===0);
      const hits=find(d.id);
      assert(hits.every(s=>s.devices.length===1&&s.devices[0].id===d.id),d.id);
      assert.deepEqual(hits.find(s=>s.page===sheet.page).devices[0].parts,d.parts);
      assert(find(d.label).some(s=>s.page===sheet.page&&s.devices.some(x=>x.id===d.id)),d.label);
      for(const key of d.parts){
        keys.add(key);
        assert(relatedDrawings(key).includes(sheet));
        const hit=find(key).find(s=>s.page===sheet.page);
        assert.deepEqual(hit.devices.map(x=>x.id),[d.id]);
      }
    }
  }
  assert.equal(keys.size,234);
  assert.deepEqual(relatedDrawings("panels-front-door-r"),[]);
  assert.deepEqual(relatedDrawings(bar).map(d=>d.page),[38,129]);
  assert.deepEqual(numbers("4 / 17"),[17,36,67]);
  assert.deepEqual(numbers("4/277.1"),[40,104,144]);
  assert.deepEqual(numbers("bcM2"),numbers("4/17"));
  assert.deepEqual(numbers("CEM"),numbers("4/56"));
  assert.deepEqual(numbers("Headlamp cover · Left"),[18,127]);
  assert.deepEqual(numbers("Centre display"),[5,120]);
  assert.deepEqual(numbers("4/378","Networks"),[17,24]);
  assert.deepEqual(numbers("4/378","Lighting"),[]);
  assert.deepEqual(find("10/1").flatMap(d=>d.devices.map(r=>r.id)),["10/1","10/1"]);
});

test("parking harness groups stay separate from sensors and the two open connections",()=>{
  const parking=find("95")[0];
  assert.equal(parking.printed,"94/146");
  assert.equal(parking.page,95);
  assert.equal(parking.parts.length,69);
  assert.deepEqual(parking.devices.filter(d=>d.relationship==="context").map(d=>d.id),["4/184","94/512","94/541"]);
  const sensors=parking.devices.filter(d=>d.id.startsWith("7/"));
  const pair=stem=>["-l","-r"].map(side=>stem+side);
  for(const [end,ids,faces,inline,size] of [
    ["Front",["7/349","7/351","7/348","7/350","7/352","7/353"],
     ["inner-parking-sensor","corner-sensor","front-flank-sensor-face"],"94/512",34],
    ["Rear",["7/345","7/347","7/344","7/346","7/354","7/355"],
     ["rear-inboard-sensor-face","rear-outboard-sensor-face","rear-flank-sensor-face"],"94/541",23]
  ]){
    const prefix=end.toLowerCase()+"-bumper-";
    const rows=sensors.filter(d=>d.label.startsWith(end+" "));
    assert.deepEqual(rows.map(d=>d.id),ids);
    assert.deepEqual(rows.map(d=>d.parts),faces.flatMap(pair).map(face=>[prefix+face]));
    assert.deepEqual(rows.map(d=>d.relationship),ids.map((_,i)=>end==="Front"&&i<4?"component":"group"));
    const group=end+"_Bumper";
    for(const query of [group,end+" bumper harness",end+" bumper wiring"]){
      const results=find(query,"Safety & parking");
      assert.deepEqual(results.map(s=>s.page),[95]);
      assert.deepEqual(results[0].devices.map(d=>d.id),[group]);
    }
    const loom=parking.devices.find(d=>d.id===group);
    assert.equal(loom.relationship,"group");
    assert.equal(loom.parts.length,size);
    assert(loom.parts.every(id=>id.startsWith(prefix)));
    assert.equal(loom.parts.filter(id=>id.includes("-plug-")).length,6);
    assert.deepEqual(find(inline).flatMap(s=>s.devices.map(d=>[s.page,d.id,d.relationship,d.parts])),
      [[95,inline,"context",[]]]);
  }
  assert.equal(new Set(parking.parts).size,parking.parts.length);
});

test("fuse drawings augment assigned US slots only and preserve the remaining visual examples",()=>{
  assert.deepEqual(links.map(link=>link.part).sort(),fuses.map(fuseKey).sort());
  for(const r of fuses){
    const link=fuseLink(fuseKey(r));
    assert(link.note.trim());
    assert.equal(link.page,r.box==="hood"?7:5);
    assert.deepEqual(find(link.id).flatMap(d=>d.devices.map(x=>x.fuse)),[r]);
    assert.deepEqual(find(fuseKey(r)).flatMap(d=>d.devices.map(x=>x.fuse)),[r]);
  }
  for(const r of unassigned)assert.equal(fuseLink(fuseKey(r)),undefined);
  const examples=key=>fuses.find(r=>fuseKey(r)===key).examples;
  assert.deepEqual(examples("hood:19"),[]);
  assert.deepEqual(examples("glove:12"),[bar]);
  assert.deepEqual(examples("glove:56"),[]);
  assert.deepEqual(examples("glove:85"),[]);
  assert.deepEqual(relatedDrawings(camera).map(s=>s.page),[99]);
  assert.equal(fuses.flatMap(r=>r.examples).length,44);
  assert.deepEqual(numbers("rear lighting"),[5,7]);
  assert.deepEqual(numbers("glove box slot 12"),[5]);
  assert.equal(find("12 V fuses").flatMap(s=>s.devices).length,fuses.length);
  assert.deepEqual(numbers("ef01"),[7]);
  assert.deepEqual(numbers("TCAM"),[5,121]);
});
