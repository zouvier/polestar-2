import * as T from "three";

// The section uses the exact C++ loops written to the two DXF layers.
// A cut can be oblique if the two nearest points have different Y.
export function sectionPart(cut,region,color){
  const path=new T.ShapePath();
  for(const chain of cut[region]){
    path.moveTo(...chain[0]);
    for(const p of chain.slice(1))path.lineTo(...p);
    path.currentPath.closePath();
  }
  const geom=new T.ShapeGeometry(path.toShapes(false));
  const pos=geom.getAttribute("position");
  const [ux,uy]=cut.horizontal,[nx,ny]=cut.normal,k=cut.station_mm;
  for(let i=0;i<pos.count;++i){
    const u=pos.getX(i),z=pos.getY(i);
    pos.setXYZ(i,(u*ux+k*nx)*.001,z*.001,-(u*uy+k*ny)*.001);
  }
  geom.computeVertexNormals();geom.computeBoundingBox();
  const m=new T.Mesh(geom,new T.MeshBasicMaterial({color,side:T.DoubleSide,toneMapped:false}));
  m.name="Reference section "+region;m.raycast=()=>{};
  return m;
}

export function inspectionParts(cut){
  const layers=[
    sectionPart(cut,"component",0x253946),
    sectionPart(cut,"block",0xebac43)
  ];
  if(cut.shared?.length)layers.push(sectionPart(cut,"shared",0xd04928));
  for(const [i,part] of layers.entries()){
    part.renderOrder=80+i;
    part.material.depthTest=part.material.depthWrite=false;
  }
  return layers;
}
