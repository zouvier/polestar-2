import {Box3,CanvasTexture,Vector3} from "three";

// Original strokes in mm, with a 70 mm cap height. Give the round bowls
// a small overshoot and tuck the V between the U and the barred I.
const letters=[
  [0,"M0 0H32V8L9 62H32V70H0V62L23 8H0Z"],
  [40,"M0 16Q0 -1 17 -1T34 16V54Q34 71 17 71T0 54Z M9 16V54Q9 63 17 63T25 54V16Q25 7 17 7T9 16Z"],
  [82,"M0 0H9V54Q9 63 17 63T25 54V0H34V54Q34 71 17 71T0 54Z"],
  [122,"M0 0H9L19 55L29 0H38L25 70H13Z"],
  [166,"M0 0H21V8H15V62H21V70H0V62H6V8H0Z"],
  [195,"M0 0H30V8H9V30H27V38H9V62H30V70H0Z"],
  [233,"M0 0H17Q33 0 33 16V25Q33 36 25 40L34 70H24L16 42H9V70H0Z M9 8V34H17Q24 34 24 25V16Q24 8 17 8Z"]
];

function lettering(){
  const canvas=document.createElement("canvas");
  canvas.width=1024;canvas.height=512;
  const ctx=canvas.getContext("2d");
  ctx.fillStyle="black";ctx.fillRect(0,0,canvas.width,canvas.height);
  ctx.translate(canvas.width/2,canvas.height/2);
  ctx.scale(canvas.width/304.8,canvas.height/152.4);
  const word=new Path2D();
  for(const [x,path] of letters)word.addPath(new Path2D(path),{e:x-133.5,f:-35});
  // Red covers the graphite, green models the rolled ink edge, blue
  // shades its foot. Mipmaps filter all three together at a distance.
  for(const [y,color] of [[1.5,"#0000ff"],[.65,"#ff6800"],[-.65,"#ffff00"],[0,"#ffd900"]]){
    ctx.save();ctx.translate(0,y);ctx.fillStyle=color;ctx.fill(word,"evenodd");ctx.restore();
  }
  const texture=new CanvasTexture(canvas);
  texture.anisotropy=4;
  return texture;
}

// ZOUVIER is a finish on the outward face only. The insert has no UVs.
// Both detail levels keep the same planar seat, even in the shaped view.
export function plate(material,record){
  if(record?.component_id!=="rear-bumper-plate-insert")return;
  const ink=lettering(),center=new Vector3();
  material.addEventListener("dispose",()=>ink.dispose());
  material.onBeforeRender=(_renderer,_scene,_camera,geometry)=>{
    // Follow the current mesh without caching bounds on the source geometry.
    if(geometry?.boundingBox)geometry.boundingBox.getCenter(center);
    else if(geometry?.attributes?.position)new Box3().setFromBufferAttribute(geometry.attributes.position).getCenter(center);
    else center.set(0,0,0);
  };
  material.customProgramCacheKey=()=>"P2 rear plate";
  material.onBeforeCompile=shader=>{
    shader.uniforms.plateCenter={value:center};
    shader.uniforms.plateInk={value:ink};
    const varying="varying vec3 plateLocal;\n";
    shader.vertexShader=varying+"uniform vec3 plateCenter;\n"+shader.vertexShader.replace("#include <begin_vertex>",`
      #include <begin_vertex>
      // Rear view looks along -X. Vehicle right is -Z, up follows the plate rake.
      vec3 p=(position-plateCenter)*1000.;
      vec2 n=normalize(vec2(1.,.053));
      plateLocal=vec3(-p.z,dot(p.xy,vec2(-n.y,n.x)),dot(p.xy,n));
    `);
    shader.fragmentShader=varying+"uniform sampler2D plateInk;\n"+shader.fragmentShader.replace("#include <color_fragment>",`
      #include <color_fragment>
      vec2 st=.5+plateLocal.xy/vec2(304.8,152.4);
      vec3 mask=texture2D(plateInk,st).rgb*step(0.,plateLocal.z);
      diffuseColor.rgb=diffuseColor.rgb*(1.-mask.r-.55*mask.b)+vec3(.94,.97,1.)*mask.g;
    `);
  };
}
