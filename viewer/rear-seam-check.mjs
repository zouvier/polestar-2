// Stream regression only. The original parts report is independent of the
// manifest, display selector and packed bytes. Vehicle mm become GLB (X,Z,-Y) m.
import assert from "node:assert/strict";
import {Box3,DoubleSide,FrontSide,Mesh,MeshBasicMaterial,Raycaster,Vector3} from "three";
import {previewGeometry,world} from "./geometry.js";

export function checkRearLayout(parts,exterior,ranges){
  const blobs=new Set();
  function member(id,assembly,track=""){
    const one=rows=>{
      const matches=rows.filter(r=>r.component_id===id);
      assert.equal(matches.length,1,"Expected one "+id);
      return matches[0];
    };
    const source=one(parts),row=one(exterior),range=ranges[row.blob];
    assert(Array.isArray(range)&&(range.length===3||range.length===4),"Missing preview range for "+id);
    assert(!blobs.has(row.blob),"Duplicate rear blob for "+id);
    blobs.add(row.blob);
    for(const r of [source,row]){
      assert.equal(r.assembly_id,assembly,"Wrong assembly for "+id);
      assert.equal(r.motion_track,track,"Wrong track for "+id);
    }
    for(const field of ["explode_mm","stack_mm","spread_path_mm"])
      assert.deepEqual(row[field],source[field],"Wrong "+field+" for "+id);
    const {min_mm:lo,max_mm:hi,spans_mm,vertices,triangles}=source.geometry;
    assert(Number.isSafeInteger(vertices)&&vertices>0&&Number.isSafeInteger(triangles)&&triangles>0,
      "Missing source counts for "+id);
    assert.deepEqual(spans_mm,hi.map((x,k)=>x-lo[k]),"Wrong span for "+id);
    assert.equal(row.i,3*triangles,"Wrong source index count for "+id);
    const project=(a,b)=>[a[0],a[2],-b[1]].map(x=>Math.fround(.001*x));
    assert.deepEqual(row.min,project(lo,hi),"Wrong lower bound for "+id);
    assert.deepEqual(row.max,project(hi,lo),"Wrong upper bound for "+id);
    return {row,geometry:source.geometry,range};
  }
  const header=member("panels-roof-header","roof-header");
  const seal=member("glazing-seals-heated-rear-glass-seal","liftback","liftback");
  const pressing=member("closure-structure-liftback-inner-pressing","liftback","liftback");
  // Only the known earlier native tessellations can omit the new turns.
  // Header and bead changed independently. Neither selectors nor optional
  // range counts can downgrade a current report to an older profile.
  function current({geometry:g,row},width,extent,legacy){
    const earlier=legacy.find(([v,t])=>g.vertices===v&&g.triangles===t);
    for(const y of [-row.min[2],row.max[2]])assert.equal(y>width,!earlier,"Wrong transverse selector for "+row.component_id);
    if(row===header.row)assert.equal(row.max[0]>3.5,!earlier,"Wrong longitudinal header selector");
    // Regression samples from the native models, in mm to three decimals.
    const bounds=[...g.min_mm,...g.max_mm].map(x=>Number(x.toFixed(3)));
    assert.deepEqual(bounds,earlier?earlier[2]:extent,"Unexpected model extent for "+row.component_id);
    return !earlier;
  }
  const extended=current(header,.613,[3265.033,-618.516,1324.008,3530.228,618.516,1438.378],[
    [20814,41624,[3265.033,-612.75,1367.461,3457.75,612.75,1438.373]],
    [75360,150716,[3265.033,-612.75,1323.532,3492.829,612.75,1438.378]]
  ]);
  const stepped=current(seal,.636,[3558.889,-637.122,1106.811,4260.139,637.122,1377.496],[
    [6114,12228,[3558.889,-635.39,1106.806,4260.174,635.39,1377.496]],
    [10026,20052,[3558.889,-635.39,1106.811,4260.139,635.39,1377.496]]
  ]);
  function precision({range,row},count){
    assert.equal(range.length===4?range[3]:0,count,"Wrong preview precision for "+row.component_id);
    return row;
  }
  const roof=[precision(header,extended?224:0)];
  for(const side of ["l","r"]){
    const rail=member("panels-rear-quarter-and-roof-rail-"+side,"rear-quarter-"+side);
    const post=member("aperture-supports-c-pillar-inner-"+side,"body-structure");
    roof.push(precision(rail,extended?(side==="l"?36:35):0),precision(post,0));
  }
  const glass=[precision(seal,stepped?4915:0),precision(pressing,0)];
  return {roof:extended?roof:[],glass:stepped?glass:[]};
}

export function checkRearSeams(parts,exterior,preview,bytes){
  const {roof,glass}=checkRearLayout(parts,exterior,preview.ranges);
  function mesh(row){
    const id=row.component_id,range=preview.ranges[row.blob];
    const geo=previewGeometry(row,bytes,range,preview.indexEncoding);
    const {position,normal}=geo.attributes,ix=geo.index.array;
    assert(ix.length>0&&ix.length%3===0&&ix.length<row.i/2,"Expected compact "+id);
    if(range[3]){
      // Check the displayed vertices, not the box copied from the manifest.
      // The reduction loses small fractions of a millimetre at these extrema.
      const box=new Box3().setFromBufferAttribute(position);
      for(const key of ["min","max"])for(let k=0;k<3;k++){
        const delta=Math.abs(box[key].getComponent(k)-row[key][k])*1000;
        assert.equal(Math.round(delta),0,"Displaced preview bound for "+id);
      }
      // Count real restorations. A fourth field with grid values is insufficient.
      const grid=previewGeometry(row,bytes,range.slice(0,3),preview.indexEncoding);
      const saved=grid.attributes.position.array,p=position.array;
      let restored=0;
      for(let i=0;i<p.length;i+=3){
        if(p[i]===saved[i]&&p[i+1]===saved[i+1]&&p[i+2]===saved[i+2])continue;
        restored++;
        // A correction must still fall in this vertex's original quantization cell.
        for(let k=0;k<3;k++){
          const lo=row.min[k],span=row.max[k]-lo,q=Math.round((p[i+k]-lo)/span*65535);
          assert.equal(Math.fround(lo+q/65535*span),saved[i+k],"Misplaced precision for "+id);
        }
      }
      grid.dispose();
      assert.equal(restored,range[3],"Missing restored precision for "+id);
    }
    for(let i=0;i<ix.length;i+=3){
      const [a,b,c]=Array.from(ix.subarray(i,i+3),j=>new Vector3().fromBufferAttribute(position,j));
      const sum=new Vector3();
      for(let j=i;j<i+3;j++)sum.add(new Vector3().fromBufferAttribute(normal,ix[j]));
      assert(b.sub(a).cross(c.sub(a)).dot(sum)>0,"Invalid face on "+id);
    }
    return new Mesh(geo,new MeshBasicMaterial({side:DoubleSide}));
  }
  const ray=(start,end)=>{
    const d=end.sub(start),far=d.length();
    return new Raycaster(start,d.normalize(),0,far);
  };
  const fixed=roof.map(mesh),moving=glass.map(mesh);
  if(fixed.length){
    const [header,leftRail,leftPost,rightRail,rightPost]=fixed;
    for(const hand of [-1,1]){
      const meshes=hand<0?[header,leftRail,leftPost]:[header,rightRail,rightPost];
      // Body mm at Z = 1400. Both folds, post, rail in front of post, clear.
      for(const [x,y,u,v,counts] of [[3446.18,627.21,-.2,-.4,[2,0,0]],
        [3446.28,627.11,-.2,-.4,[4,0,0]],[3446.234,627.323,-.2,-.4,[0,0,2]],
        [3446.234,627.4,-.2,-.4,[0,2,2]],[3446.379,627.420,-.204,-.404,[0,0,0]]]){
        const at=z=>world([x-u*(z-1400),hand*(y-v*(z-1400)),z]);
        const probe=ray(at(1400),at(1210));
        assert.deepEqual(meshes.map(m=>probe.intersectObject(m).length),counts,"Rear return "+hand+" at "+x+", "+y);
        if(counts[1])assert(probe.intersectObjects(meshes)[0]?.object===meshes[1],"Hidden rail on "+hand);
      }
    }
  }
  if(moving.length){
    // Through the bead a miss must stop on the pressing. The final
    // front-face control reaches the pressing if the bead is grid-only.
    for(const [x,y,z,u,v,k,side=DoubleSide] of [
      [3830.37,600.467965,1263.117781,.25,-.18,1],[3850.37,602.615233,1254.991403,.25,-.18,1],
      [4095.37,627.743911,1156.120316,.10,-.52,0],[4050.15,620.746,1200,0,0,0],
      [3830.37,600.4955330541993,1263.117781,.25,-.18,0,FrontSide]
    ])for(const hand of [-1,1]){
      for(const m of moving)m.material.side=side;
      const at=d=>world([x+d*u,hand*(y+d*v),z-d]);
      const hit=ray(at(-20),at(70)).intersectObjects(moving)[0];
      assert(hit?.object===moving[k],"Rear glass return "+hand+" at "+x+", "+y);
    }
  }
  for(const m of [...fixed,...moving]){m.geometry.dispose();m.material.dispose();}
}
