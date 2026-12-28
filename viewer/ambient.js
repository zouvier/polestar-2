import * as T from "three";

// Reconstruct local visibility from the current depth buffer. The test
// follows disassembly, cuts and moving hardware. It never moves a vertex
// or draws a line on the model. All distances in this pass are metres.
const fragment = `
uniform sampler2D lighting;
uniform highp sampler2D surface;
uniform vec2 dims;
uniform vec2 invProjection;
uniform float nearZ, farZ, perspective, strength;
uniform bool useAO,shaped;
float depthAt(vec2 pos) {
  float d=texelFetch(surface,ivec2(clamp(pos,vec2(0.),dims-1.)),0).x;
  if(perspective<.5)return mix(nearZ,farZ,d);
  return (nearZ*farZ)/(farZ-d*(farZ-nearZ));
}
vec3 displacement(vec2 pos,vec2 offset,float z,vec2 stepMM,vec2 ray){
  float h=depthAt(pos+offset)-z;
  return vec3(offset*stepMM+h*(ray+offset*stepMM*perspective/z),-h);
}
// Use the smaller one-sided gradient. At a narrow channel floor both
// neighbours can be discontinuous. In this case assume a facing floor.
vec3 slope(vec2 p,vec2 v,float z,vec2 stepMM,vec2 ray){
  vec3 a=displacement(p,v,z,stepMM,ray),b=-displacement(p,-v,z,stepMM,ray);
  vec3 pick=abs(a.z)<abs(b.z)?a:b;
  if(abs(pick.z)<=7.*stepMM.y)return pick;
  // Technical views retain the original channel-floor estimate.
  vec3 floorStep=vec3(v*stepMM,0.);
  if(!shaped)return floorStep;
  // A continuous surface near grazing incidence can exceed the step
  // limit on both sides. Keep its tangent if the signed steps agree.
  // A channel floor has opposing steps or a large change in depth rate.
  if(a.z*b.z<=0.)return floorStep;
  float mismatch=abs(a.z-b.z)/max(abs(a.z),abs(b.z));
  return mix(pick,floorStep,smoothstep(.14,.38,mismatch));
}
float visibility(vec2 p,float z){
  vec2 ray=(p*2./dims-1.)*invProjection*perspective;
  vec2 one=2.*invProjection*mix(1.,z,perspective)/dims;
  vec3 du=slope(p,vec2(1.,0.),z,one,ray);
  vec3 dv=slope(p,vec2(0.,1.),z,one,ray);
  vec3 n=normalize(cross(du,dv));
  float block=0.;
  float period=clamp(.012/max(one.y,.000001),3.,18.);
  vec2 dir=vec2(.97591676,.21814324);
  for(int i=0;i<8;i++){
    float horizon=0.;
    for(int k=0;k<3;k++){
      float radius=k==0?1.59:(k==1?period*.54+1.:period*1.51);
      vec2 sampleOffset=round(dir*radius);
      vec3 d=displacement(p,sampleOffset,z,one,ray);
      float len=max(length(d),.000001);
      float facing=max(0.,dot(n,d)/len-.072);
      float weight=(1.-smoothstep(.101,.247,len));
      horizon=max(horizon,facing*weight);
    }
    block+=horizon;
    dir=.70710678*vec2(dir.x-dir.y,dir.x+dir.y);
  }
  return .078+.922*pow(max(.0,1.-block*.134),2.35);
}
void main(){
  vec2 p=gl_FragCoord.xy;
  vec4 colour=texelFetch(lighting,ivec2(p),0);
  if(colour.a<.00001){gl_FragColor=vec4(0.);return;}
  float z=depthAt(p);
  if(useAO&&z<farZ*.995)colour.rgb*=visibility(p,z);
  gl_FragColor=vec4(colour.rgb/colour.a,colour.a);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
  // Fade the resolved surface once. Per-mesh transparency would add
  // thousands of alpha contributions and hide components deep inside.
  float value = dot(gl_FragColor.rgb,vec3(.2126,.7152,.0722));
  gl_FragColor.rgb=mix(vec3(value),gl_FragColor.rgb,.24+.76*strength);
  gl_FragColor*=vec4(colour.aaa,1.)*strength;
}`;

export function ambient(renderer) {
  const gl=renderer.getContext(),size=new T.Vector2();
  // Some mobile chipsets support a float colour attachment only without
  // antialiasing. Leave the normal renderer in place on such devices.
  let enabled=renderer.extensions.has("EXT_color_buffer_float");
  let samples=0,target,simple;
  if(enabled){
    const counts=format=>[...gl.getInternalformatParameter(gl.RENDERBUFFER,format,gl.SAMPLES)];
    const depth=counts(gl.DEPTH_COMPONENT24);
    samples=counts(gl.RGBA16F).filter(s=>depth.includes(s)&&s<=4&&s>=2).sort((a,b)=>b-a)[0]||0;
    enabled=!!samples;
  }
  const mesh=new T.BufferGeometry(),u={
    lighting:{value:null},surface:{value:null},dims:{value:size},strength:{value:1},useAO:{value:true},shaped:{value:false},
    nearZ:{value:0},farZ:{value:0},perspective:{value:0},invProjection:{value:new T.Vector2()}
  };
  mesh.setAttribute("position",new T.Float32BufferAttribute([-1,-1,0,3,-1,0,-1,3,0],3));
  const material=new T.ShaderMaterial({uniforms:u,fragmentShader:fragment,depthTest:false,depthWrite:false,
    vertexShader:"void main(){gl_Position=vec4(position,1.);}"});
  const panel=new T.Mesh(mesh,material);
  panel.frustumCulled=false;
  const scene=new T.Scene(),camera=new T.OrthographicCamera(-1,1,1,-1,0,1);
  scene.add(panel);
  let counts={};
  function draw(model,view,strength=1,shaped=false){
    renderer.getDrawingBufferSize(size);
    // Keep both the colour pipeline and contact shadows stable through a drag or zoom.
    const ready=enabled&&size.x*size.y<=3600000;
    const ghost=strength<1;
    if(ready){
      if(!target){
        target=new T.WebGLRenderTarget(size.x,size.y,{type:T.HalfFloatType,samples,
          depthTexture:new T.DepthTexture(size.x,size.y,T.UnsignedIntType)});

      }
      target.setSize(size.x,size.y);
      u.lighting.value=target.texture;u.surface.value=target.depthTexture;
      renderer.setRenderTarget(target);
    }else if(ghost){
      // Keep focus usable on devices without MSAA float attachments.
      if(!simple)simple=new T.WebGLRenderTarget(size.x,size.y,{depthTexture:new T.DepthTexture(size.x,size.y)});
      simple.setSize(size.x,size.y);
      u.lighting.value=simple.texture;u.surface.value=simple.depthTexture;
      renderer.setRenderTarget(simple);
    }
    renderer.render(model,view);
    counts={triangles:renderer.info.render.triangles,drawCalls:renderer.info.render.calls,ambient:ready};
    if(!ready&&!ghost)return;
    u.strength.value=strength;u.useAO.value=ready;u.shaped.value=shaped;
    u.nearZ.value=view.near;u.farZ.value=view.far;
    u.perspective.value=view.isPerspectiveCamera?1:0;
    const m=view.projectionMatrix.elements;
    u.invProjection.value.set(1/m[0],1/m[5]);
    renderer.setRenderTarget(null);
    renderer.render(scene,camera);
    if(ghost){
      // Layer 1 contains only the original selected meshes, in their
      // posed matrices. Draw them unobstructed, retaining their own depth.
      const mask=view.layers.mask;
      view.layers.set(1);
      renderer.autoClear=false;
      try{
        renderer.clearDepth();
        renderer.render(model,view);
        counts.triangles+=renderer.info.render.triangles;
        counts.drawCalls+=renderer.info.render.calls;
      }finally{renderer.autoClear=true;view.layers.mask=mask;}
    }
  }
  return {draw,counts:()=>counts};
}
