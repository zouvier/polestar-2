import {BufferAttribute, Vector3} from "three";

// Installed display only. The catalogue and the exposed access opening use
// the untouched native meshes. Keep the insert, optics and hardware together.
const plaque = "smartzone-performance-plaque";
const cap = "front-bumper-front-tow-eye-cap-r";
const instrument = /^smartzone-(?:sensor-(?:cover|seal|tray|carrier-(?:boss|screw)-(?:upper|lower)-[lr])|front-camera-(?:bezel|case|lens|socket)|front-radar-(?:case|face|socket)|pilot-optic(?:-ring)?|module-retainer)$/;

export function isFrontDetail(id) {
  return id === plaque || id === cap || instrument.test(id);
}

// Coordinates on the access cover in model mm. The two surfaces are local
// fits to the original pressed cover and the receiving curved bumper.
function pressing(u, v) {
  return .205 - .0179*u - .06687*v - .000652*u*u - .000877*u*v - .002444*v*v
    + u*u*(-.00001514*u + .0000135*v) + v*v*(-.00000515*u + .00002491*v);
}

function bumper(u, v) {
  return 49.547 - .44546*u - .07125*v + .000462*u*u + .000291*u*v + .000061*v*v;
}

// Very thin triangles run along the cuts in the native rim and clips.
// Preserve their winding through the change in curvature. Project the
// three depths toward the nearest positive signed area, keeping all split
// copies of each endpoint together. The outline and relief in YZ stay fixed.
function keepWinding(g, target) {
  const p = g.attributes.position, index = g.index.array, shared = new Map();
  const seams = Array.from({length:p.count}, (_,i) => {
    const key = p.getX(i)+","+p.getY(i)+","+p.getZ(i);
    if (!shared.has(key)) shared.set(key, []);
    shared.get(key).push(i);
    return shared.get(key);
  });
  const a = new Vector3(), b = new Vector3(), c = new Vector3();
  const face = (array, i, j, k) => {
    a.fromArray(array,3*i);
    return b.fromArray(array,3*j).sub(a).cross(c.fromArray(array,3*k).sub(a));
  };
  const original = new Vector3();
  for (let pass = 0; pass < 10; ++pass) {
    let adjusted = false;
    for (let t = 0; t < index.length; t+=3) {
      const i = index[t], j = index[t+1], k = index[t+2];
      original.copy(face(p.array,i,j,k));
      const area = original.dot(face(target,i,j,k)), stock = original.lengthSq();
      if (area >= .03*stock) continue;
      const weight = (u,v) => original.z*(target[3*u+1]-target[3*v+1])
        - original.y*(target[3*u+2]-target[3*v+2]);
      const x = weight(j,k), y = weight(k,i), z = weight(i,j);
      const shift = (.05*stock-area)/(x*x+y*y+z*z);
      if (!Number.isFinite(shift)) continue;
      for (const [id,w] of [[i,x],[j,y],[k,z]])
        for (const q of seams[id]) target[3*q] += shift*w;
      adjusted = true;
    }
    if (!adjusted) break;
  }
}

function fitCap(g) {
  const p = g.attributes.position;
  const positions = [], indices = Array.from(g.index.array);
  const colors = new Uint8Array(3*p.count).fill(255);
  for (let j = 0; j < p.count; ++j) {
    const x = 1000*p.getX(j) - 53, y = 1000*p.getY(j) - 534, z = 1000*p.getZ(j) + 494;
    // Resolve the original tilted cutting plane, preserving the return tabs.
    const u = -.32630492*x + .94526457*z;
    const v = .15776140*x + .98597441*y + .05445917*z;
    const depth = pressing(u,v) + .93200667*x - .16689656*y + .32172830*z;
    const relief = depth - .8*Math.max(-.3,Math.min(.3,depth));
    positions.push((bumper(u,v) - .64 + relief)/1000, .533 + v/1000, -.49 + .000894*u);
  }

  // A narrow reveal sits below the lid. Its inner edge laps under the
  // original rim, its outer return ends inside the bumper. Only this strip
  // uses the viewer's paint occlusion channel. The face stays full paint.
  const steps = 8, count = 8*steps;
  const rgb = new Uint8Array(colors.length + 9*count);
  rgb.set(colors);
  for (let i = 0; i < count; ++i) {
    const k = Math.floor(i/(2*steps)), t = (i % (2*steps))/steps;
    const a = (k + Math.min(t,1))*Math.PI/2;
    const w = 1 - 2*Math.max(t-1,0);
    const cu = 27.5*(k===0 ? w : k===3 ? 1 : k===2 ? -w : -1);
    const cv = 19*(k===1 ? w : k===0 ? 1 : k===3 ? -w : -1);
    const base = p.count + 3*i, next = p.count + 3*((i+1)%count);
    for (const [radius, height] of [[4.8,.30],[7.6,.30],[7.8,-.20]]) {
      const u = cu + radius*Math.cos(a), v = cv + radius*Math.sin(a);
      positions.push((bumper(u,v)-height)/1000, .533 + v/1000, -.49 + .000894*u);
    }
    rgb.fill(12,3*base,3*base+9);
    for (let j = 0; j < 2; ++j)
      indices.push(base+j,base+j+1,next+j, next+j,base+j+1,next+j+1);
  }
  const fitted = new Float32Array(positions);
  keepWinding(g, fitted);
  g.setAttribute("position", new BufferAttribute(fitted,3));
  g.setAttribute("color", new BufferAttribute(rgb,3,true));
  g.setIndex(indices);
  g.deleteAttribute("normal");
  g.computeVertexNormals();
}

export function seatFrontDetail(record, geometry) {
  const id = record.component_id;
  if (!geometry || !isFrontDetail(id)) return geometry;
  const copy = geometry.clone();
  if (id === plaque) {
    // Rigid placement keeps the original lettering, enamel and relief.
    copy.translate(-.03175,-.6715,-.3442);
    copy.rotateY(.032);
    copy.rotateZ(.0795);
    copy.translate(.0381,.6715,.3442);
  } else if (id === cap) {
    fitCap(copy);
  } else {
    // Level the complete sensor assembly on the center aperture.
    copy.translate(-.0176,-.674,0);
    copy.rotateZ(Math.atan(.092));
    copy.translate(.01318,.63595,0);
  }
  copy.computeBoundingBox();
  copy.computeBoundingSphere();
  return copy;
}
