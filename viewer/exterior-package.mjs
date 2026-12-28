// Optional display package for a streamed build. The standalone document,
// technical records, immutable blocks and calibrated geometry stay independent.
import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import {readFileSync,writeFileSync,existsSync} from "node:fs";
import {join} from "node:path";

export function installExterior(html,descriptor,source,destination=source){
  const marker='<template id="b';
  assert(html.includes('id="groups"')&&html.includes(marker)&&!html.includes('id="exterior"'));
  const {version,layout,geometry,base,mask}=descriptor;
  assert.equal(version,1);
  assert(Array.isArray(layout)&&layout.length&&layout.length<=4096);
  assert(Array.isArray(geometry)&&geometry.length&&geometry.length<=32);
  for(const [v,i,finish,id] of layout){
    assert(Number.isSafeInteger(v)&&v>=3&&Number.isSafeInteger(i)&&i>=3&&!(i%3));
    assert(/^[a-zA-Z]+$/.test(finish)&&/^[a-z0-9_-]+$/.test(id));
  }
  for(const hash of [...geometry,base,mask]){
    assert(/^[a-f0-9]{64}$/.test(hash));
    const file=hash+".bin",target=join(destination,file);
    const data=readFileSync(join(source,file));
    assert.equal(createHash("sha256").update(data).digest("hex"),hash);
    if(!existsSync(target))writeFileSync(target,data,{flag:"wx"});
    if(source!==destination)assert(data.equals(readFileSync(target)));
  }
  const json=JSON.stringify({version,layout,geometry,base,mask});
  assert(!json.includes("<"));
  return html.replace(marker,'<script type="application/json" id="exterior">'+json+'</script>\n'+marker);
}
