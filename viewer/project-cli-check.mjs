// Run against a full project_cli_test.py --full result, without a browser.
import assert from "node:assert/strict";
import fs from "node:fs";
import {join} from "node:path";
import {Matrix4,Quaternion} from "three";
import validator from "gltf-validator";
import {poseMatrices,posedMatrix} from "./geometry.js";
import {fitInterior} from "./interior-fit.js";
import {fitClosure} from "./closure-fit.js";

const [bundle,results]=process.argv.slice(2);
const json=file=>JSON.parse(fs.readFileSync(join(bundle,file)));
const motion=json("reports/motion.json");
const parts=json("project-map.json").parts;

async function read(file){
  const b=fs.readFileSync(join(results,file));
  const {issues,info}=await validator.validateBytes(b,{uri:file,maxIssues:20});
  assert.equal(issues.numErrors+issues.numWarnings,0,JSON.stringify(issues.messages));
  const doc=JSON.parse(b.toString("utf8",20,20+b.readUInt32LE(12)));
  console.log(file,info.totalTriangleCount,"triangles, no GLB errors or warnings");
  return doc;
}

const door=await read("door.glb");
assert(door.nodes.filter(n=>n.mesh!==undefined).every(n=>n.extras.assembly_id==="front-door-l"));
const g=await read("pose.glb");
const poses=poseMatrices(motion,g.extras.pose);
let count=0,linkages=0,maxError=0;
for(const row of json("reports/parts.json").components){
  const part=parts[row.component_id],node=g.nodes[part.node];
  assert.equal(node.extras.component_id,row.component_id);
  if(!row.individual_stl){
    assert.equal(node.mesh,undefined);
    assert.equal(node.extras.shared_owner,row.shared_owner);
    continue;
  }
  count++;
  const actual=new Matrix4().makeRotationFromQuaternion(new Quaternion(...(node.rotation||[0,0,0,1])));
  actual.setPosition(...(node.translation||[0,0,0]));
  const mesh={userData:{},matrix:new Matrix4()};
  if(!row.motion_track){
    mesh.userData.seat=mesh.matrix.makeTranslation(...part.translation);
  }else if(row.solid_source==="translated"){
    // Exercise the viewer's linkage registration, including the struts
    // and door catches, independently of the native clearance reader.
    fitInterior(row,mesh);
    fitClosure(row,mesh);
    mesh.userData.seat=mesh.matrix;
    if(mesh.userData.linkage)linkages++;
  }
  const want=posedMatrix(mesh,row,poses);
  const error=Math.max(...want.elements.map((x,k)=>Math.abs(x-actual.elements[k])));
  assert(error<1e-10,row.component_id+" matrix error "+error);
  maxError=Math.max(maxError,error);
}
assert.equal(count,5396);
assert(linkages>0);
console.log(JSON.stringify({owners:count,linkages,maxError}));
