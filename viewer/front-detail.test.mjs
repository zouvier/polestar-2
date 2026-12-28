import test from "node:test";
import assert from "node:assert/strict";
import {BoxGeometry, BufferAttribute, Vector3} from "three";
import {isFrontDetail, seatFrontDetail} from "./front-detail.js";

const cap = "front-bumper-front-tow-eye-cap-r";
const plaque = "smartzone-performance-plaque";
const sensor = ["sensor-cover", "sensor-seal", "sensor-tray", "front-camera-bezel",
  "front-camera-case", "front-camera-lens", "front-camera-socket", "front-radar-face",
  "front-radar-case", "front-radar-socket", "module-retainer", "pilot-optic", "pilot-optic-ring"];
for (const end of ["upper", "lower"]) for (const side of ["l", "r"])
  for (const type of ["screw", "boss"]) sensor.push(`sensor-carrier-${type}-${end}-${side}`);

const record = component_id => Object.freeze({component_id});
const near = (a, b) => assert(Math.abs(a - b) < 4e-7, `${a} differs from ${b} m`);
const center = g => g.boundingBox.getCenter(new Vector3());

test("scope excludes the surrounding panels, other sensors, sleeve and opposite side", () => {
  const g = new BoxGeometry();
  for (const id of ["", "smartzone-smartzone-face", "smartzone-vent-vanes", "smartzone-shield-cassette",
    "smartzone-front-camera-lens-back", "smartzone-sensor-connector", "smartzone-shield-side-screw-l",
    "front-bumper-front-tow-eye-cap-l", "end-supports-front-tow-eye-sleeve-r", "rear-bumper-rear-tow-eye-cap-r"]) {
    assert.equal(isFrontDetail(id), false);
    assert.equal(seatFrontDetail(record(id),g), g);
  }
  for (const id of [cap, plaque, ...sensor.map(name => "smartzone-" + name)]) {
    assert(isFrontDetail(id));
    assert.equal(seatFrontDetail(record(id),null), null);
  }
});

test("badge stays on positive Z with original relief, topology and ink", () => {
  const g = new BoxGeometry(.0018,.0344,.041).translate(.03175,.6715,.3442);
  const n = g.attributes.position.count, ink = new Uint8Array(n*4).fill(255);
  ink.set([8,8,8,255],4);
  g.setAttribute("color", new BufferAttribute(ink,4,true));
  const before = g.clone(), h = seatFrontDetail(record(plaque),g);
  assert.notEqual(g,h);
  assert.deepEqual(g.attributes.position.array,before.attributes.position.array);
  assert.deepEqual(g.attributes.normal.array,before.attributes.normal.array);
  assert.deepEqual(h.attributes.color.array,before.attributes.color.array);
  assert.deepEqual(h.index.array,before.index.array);
  near(center(h).x,.0381);
  near(center(h).y,.6715);
  near(center(h).z,.3442);
  for (let i = 0; i < n; ++i) {
    const a = new Vector3().fromBufferAttribute(before.attributes.position,i);
    const b = new Vector3().fromBufferAttribute(h.attributes.position,i);
    near(a.distanceTo(new Vector3(.03175,.6715,.3442)),b.distanceTo(center(h)));
    assert.equal(a.y>.6715,b.y>.6715);
    assert.equal(a.z>.3442,b.z>.3442);
  }
});

test("all 21 sensor parts use one rigid transform with the optic facing forward", () => {
  const origin = new Vector3(.0176,.674,0), target = new Vector3(.01318,.63595,0);
  assert.equal(sensor.length,21);
  for (const [i,name] of sensor.entries()) {
    const offset = new Vector3(i*.001,.034,0);
    const oldCenter = offset.clone().applyAxisAngle(new Vector3(0,0,1),-Math.atan(.092)).add(origin);
    const g = new BoxGeometry(.002,.004,.003).translate(...oldCenter.toArray());
    const src = g.clone(), h = seatFrontDetail(record("smartzone-" + name),g);
    assert.deepEqual(g.attributes.position.array,src.attributes.position.array);
    assert.deepEqual(h.index.array,src.index.array);
    near(center(h).distanceTo(target.clone().add(offset)),0);
    assert(h.boundingSphere.radius>0);
  }
});

test("painted lid and recessed reveal share one display mesh without affecting the source", () => {
  const g = new BoxGeometry(.003,.005,.005).translate(.053,.534,-.494);
  g.deleteAttribute("uv");
  const snapshot = g.clone(), h = seatFrontDetail(record(cap),g);
  const {position:p,normal:n,color:c} = h.attributes, native = g.attributes.position.count;
  assert.equal(g.getAttribute("color"),undefined);
  assert.deepEqual(g.attributes.position.array,snapshot.attributes.position.array);
  assert.deepEqual(g.index.array,snapshot.index.array);
  assert.deepEqual(h.index.array.slice(0,g.index.count),g.index.array);
  assert.equal(c.count,p.count);
  assert.equal(n.count,p.count);
  assert(c.normalized);
  for (let i = 0; i < p.count; ++i) {
    assert(p.getZ(i)<-.45 && p.getZ(i)>-.53);
    assert(i<native ? c.getX(i)===1 : c.getX(i)<.1);
  }
  assert(h.index.count>g.index.count);
  assert(h.index.array.slice(g.index.count).every(index => index>=native && index<p.count));
  assert.deepEqual(seatFrontDetail(record(cap),g).attributes.position.array,p.array);
});
