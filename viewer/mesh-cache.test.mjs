import {test} from "node:test";
import assert from "node:assert/strict";
import {meshCache} from "./mesh-cache.js";

const nextTurn=()=>new Promise(resolve=>setTimeout(resolve,0));
const part=(n,layer="exterior")=>({n,layer});
function fixture(budget){
  const calls=[],disposed=[];
  let resolve;
  const gate=new Promise(done=>resolve=done);
  const cache=meshCache(async r=>{
    calls.push(r);
    if(r.slow)await gate;
    if(r.fail)throw Error("Bad mesh");
    return {geometry:{
      attributes:{position:{array:new Uint8Array(r.n-2)}},
      index:{array:new Uint16Array(1)},dispose:()=>disposed.push(r)
    }};
  },{budget,grace:0});
  async function show(visible,selected=null,wheel="factory20"){
    cache.begin();
    await Promise.all(visible.map(cache.request));
    cache.commit(visible,selected,wheel);
  }
  return {cache,calls,disposed,show,release:resolve};
}

test("restoring an assembly keeps originals available on immediate reuse",async()=>{
  const {cache,calls,disposed,show}=fixture(8);
  const door=Array.from({length:254},()=>part(6));
  await show(door);
  await show([door[0]]);
  await show(door);
  await nextTurn();
  assert.equal(cache.size,door.length);
  assert.equal(calls.length,door.length);
  assert.deepEqual(disposed,[]);
});

test("idle cleanup budgets vertex and index bytes by recency, never the active or selected parts",async()=>{
  const {cache,disposed,show}=fixture(10);
  const a=part(4),b=part(8),c=part(6),d=part(80),e=part(80);
  await show([a,b,c,d]);
  await show([a,c]);
  await show([e],d);
  assert.equal(cache.size,5);
  await nextTurn();
  assert.deepEqual(disposed,[b]);
  for(const r of [a,c,d,e])assert(cache.get(r));
});

test("background cleanup protects work in progress and releases old wheel layers",async()=>{
  const {cache,calls,disposed,show,release}=fixture(0);
  const cap=part(6,"factory20"),seat=part(14,"cabin"),next=part(12,"square20");
  await show([cap,seat]);
  await show([]);
  next.slow=true;
  cache.begin();
  const pending=cache.request(next);
  assert.equal(cache.request(next),pending);
  cache.background(true);
  await nextTurn();
  assert.deepEqual(disposed,[]);
  release();
  await pending;
  cache.commit([seat,next],null,"square20");
  assert.deepEqual(calls,[cap,seat,next]);
  assert.deepEqual(disposed,[cap]);
  await show([next],null,"square20");
  assert.deepEqual(disposed,[cap,seat]);
  assert(cache.get(next));
});

test("a late request cannot revive a discarded variant and failed requests can retry",async()=>{
  const {cache,disposed,show,release}=fixture(64);
  const cap=part(4,"factory20"),tyre=part(4,"square20");
  cap.slow=true;
  cache.begin();
  const stale=cache.request(cap);
  await show([tyre],null,"square20");
  release();
  await stale;
  assert.deepEqual(disposed,[cap]);
  assert.equal(cache.size,1);
  const retry=part(3);
  retry.fail=true;
  await assert.rejects(show([retry]),/Bad mesh/);
  assert.equal(cache.size,1);
  retry.fail=false;
  await show([retry]);
  assert.equal(cache.size,1);
  assert.deepEqual(disposed,[cap,tyre]);
});

test("aborting a load preserves the displayed scene and drops partial and late results",async()=>{
  const {cache,show,release,disposed}=fixture(0);
  const visible=part(2),partial=part(3),slow=part(4);
  slow.slow=true;
  await show([visible]);
  cache.begin();
  const pending=cache.request(slow);
  await cache.request(partial);
  cache.abort();
  release();
  await pending;
  assert.deepEqual(disposed,[partial,slow]);
  assert(cache.get(visible));
  await show([partial,slow]);
  cache.background(true);
  assert.deepEqual(disposed,[partial,slow,visible]);
});
