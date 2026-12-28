// Display only. Each complete native pull shares one rigid placement, including
// its seals, keyless pad, sockets and hardware. Coordinates are local metres.
const handle = /^handles-(front|rear)-door-.+-([lr])$/;
const marking = /^markings-front-door-power-decal-([lr])$/;

function fitMarking(copy, side) {
  const p = copy.attributes.position;
  // The back, film and raised ink share XY samples. Measure the native relief
  // first, then lay it on the lower, nearly planar facet of the front door.
  const back = new Map();
  for (let i = 0; i < p.count; ++i) {
    const x = p.getX(i), y = p.getY(i), z = side * p.getZ(i);
    if (!back.has(x)) back.set(x, new Map());
    const column = back.get(x);
    column.set(y, Math.min(column.get(y) ?? Infinity, z));
  }
  for (let i = 0; i < p.count; ++i) {
    const x = p.getX(i), y = p.getY(i);
    const depth = side * p.getZ(i) - back.get(x).get(y);
    const u = x - 1.5692, v = y - .4146;
    const surface = .864123 + .02055 * u - .23757 * v;
    p.setXYZ(i, 1.595 + u, .382 + v, side * (surface + .00032 + depth));
  }
  p.needsUpdate = true;
  // Keep the original split edges. Accumulate in float even for previews.
  copy.deleteAttribute("normal");
  copy.computeVertexNormals();
}

export function seatAttachment(record, geometry) {
  const id = record.component_id;
  const pull = handle.exec(id), decal = marking.exec(id);
  if (!geometry || (!pull && !decal)) return geometry;
  const copy = geometry.clone();
  if (pull) {
    const side = pull[2] === "l" ? 1 : -1;
    // Align to the pocket rather than the shoulder above it. The front
    // recess is deeper, and the rear one toes inward toward the quarter.
    if (pull[1] === "front") {
      copy.translate(-2.26, -.928, -side * .881);
      copy.rotateY(-side * .009);
      copy.translate(2.2675, .8975, side * .8315);
    } else {
      copy.translate(-3.233, -.955, -side * .866);
      copy.rotateY(side * .024);
      copy.translate(3.2475, .929, side * .8305);
    }
  } else {
    fitMarking(copy, decal[1] === "l" ? 1 : -1);
  }
  copy.computeBoundingBox();
  copy.computeBoundingSphere();
  return copy;
}
