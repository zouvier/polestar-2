import test from "node:test";
import assert from "node:assert/strict";
import {BoxGeometry, BufferAttribute, Vector3} from "three";
import {seatAttachment} from "./attachments.js";

const near = (actual, expected) => assert(Math.abs(actual - expected) < 5e-7,
  `${actual} differs from ${expected} m`);
const record = component_id => Object.freeze({component_id});
const center = g => g.boundingBox.getCenter(new Vector3());

test("unrelated components keep the native instance", () => {
  const g = new BoxGeometry();
  for (const id of ["panels-front-door-l", "front-compartment-shelf-handle",
    "markings-rear-door-power-decal-r", "handles-front-door-pull", ""]) {
    assert.equal(seatAttachment(record(id), g), g);
  }
});

test("all thirteen members of each pull assembly move as a rigid unit", () => {
  const members = ["pull-carrier", "pivot-socket", "release-socket",
    "pull-front-seal", "pull-rear-seal", "pull-pivot", "release-finger",
    "pull-locator", "pull-stud", "upper-carrier-pilot", "lower-carrier-pilot",
    "pull", "keyless-pad"];
  for (const door of ["front", "rear"]) for (const side of ["l", "r"]) {
    const sign = side === "l" ? 1 : -1;
    const [x, y, z, targetX, targetY] = door === "front" ?
      [2.26, .928, .881, 2.2675, .8975] : [3.233, .955, .866, 3.2475, .929];
    const pivot = new Vector3(x, y, sign * z);
    const shifted = [];
    for (const [j, name] of members.entries()) {
      const g = new BoxGeometry(.008, .006, .002).translate(x + .005*j, y, sign*z);
      const before = g.clone();
      const h = seatAttachment(record(`handles-${door}-door-${name}-${side}`), g);
      assert.notEqual(h, g);
      for (const attr of ["position", "normal", "uv"])
        assert.deepEqual(g.attributes[attr].array, before.attributes[attr].array);
      assert.deepEqual(h.index.array, before.index.array);
      const c = center(h);
      if (j === 0) {
        near(c.x, targetX);
        near(c.y, targetY);
        assert(c.z * sign > .82 && c.z * sign < .84);
      } else {
        near(c.distanceTo(shifted[0]), .005*j);
      }
      shifted.push(c);
      const start = new Vector3().fromBufferAttribute(g.attributes.position, 0);
      const end = new Vector3().fromBufferAttribute(h.attributes.position, 0);
      near(end.distanceTo(shifted[0]), start.distanceTo(pivot));
    }
  }
});

for (const side of ["l", "r"]) test(`decal ${side} retains film, ink, coloring and orientation`, () => {
  const sign = side === "l" ? 1 : -1;
  const id = record("markings-front-door-power-decal-" + side);
  for (const depth of [.00019, .00027]) {
    const g = new BoxGeometry(.136, .0508, depth).translate(1.5692, .4146, sign * .884);
    const p = g.attributes.position;
    g.setAttribute("color", new BufferAttribute(new Uint8Array(4*p.count).fill(127), 4, true));
    for (let i = 0; i < p.count; i++)
      p.setZ(i, p.getZ(i) - sign * .4 * (p.getY(i) - .4146));
    const source = g.clone();
    const result = seatAttachment(id, g), out = result.attributes.position;
    const again = seatAttachment(id, g);
    assert.deepEqual(g.attributes.position.array, source.attributes.position.array);
    assert.deepEqual(result.attributes.color.array, source.attributes.color.array);
    assert.deepEqual(result.index.array, source.index.array);
    assert.deepEqual(out.array, again.attributes.position.array);
    assert(result.boundingSphere.radius > 0);
    for (let i = 0; i < p.count; ++i) {
      near(out.getX(i) - p.getX(i), .0258);
      near(out.getY(i) - p.getY(i), -.0326);
      const skin = .864123 + .02055*(out.getX(i) - 1.595) - .23757*(out.getY(i) - .382);
      const upper = p.getZ(i)*sign + .4*(p.getY(i)-.4146) > .884;
      near(sign*out.getZ(i) - skin, .00032 + (upper ? depth : 0));
    }
  }
});
