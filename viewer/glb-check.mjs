import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import validator from 'gltf-validator';
const dir=path.dirname(fileURLToPath(import.meta.url));
const root=path.resolve(process.argv[2] || path.join(dir,'../out/P2-v2'));
const files=['vehicle.glb',...fs.readdirSync(path.join(root,'layers')).filter(f=>f.endsWith('.glb')).sort().map(f=>'layers/'+f)];
let result={};
for(const file of files){
  const bytes=fs.readFileSync(path.join(root,file));
  const info=await validator.validateBytes(new Uint8Array(bytes),{uri:file,maxIssues:100});
  const {numErrors,numWarnings,messages}=info.issues;
  result[file]={numErrors,numWarnings,triangles:info.info.totalTriangleCount,meshes:info.info.drawCallCount,
                issues:messages.filter(m=>m.severity<2).slice(0,8)};
  console.log(file, numErrors,'errors',numWarnings,'warnings');
  if(numWarnings||numErrors){
    console.error(JSON.stringify(result[file].issues.slice(0,3)));
    process.exitCode=1;
  }
}
fs.writeFileSync(path.join(root,'reports/glb-check.json'),JSON.stringify(result,null,2)+'\n');
