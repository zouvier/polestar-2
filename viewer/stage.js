import * as T from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { mm } from "./geometry.js";
import {stockFrame} from "./appearance-framing.js";
import { ambient } from "./ambient.js";

const $=id=>document.getElementById(id);
const directions={
  angle:[-6.35,2.4,7.7],back:[5.9,2.45,7.5],high:[-5,7,5.9],
  left:[0,0,1],right:[0,0,-1],front:[-1,0,0],rear:[1,0,0],
  top:[0,1,.00001],below:[0,-1,.00001],detail:[-.4,.22,1],battery:[-3.75,6.28,5.86],switchgear:[3.2,6.7,.56],angleR:[-6.35,2.4,-7.7],rearR:[4.1,2.6,-7.5],phone:[.704,1,.19],trayTop:[.00005,1,0],under:[-2,-6,4.55],seat:[4.25,5.8,5.5],seats:[-6.2,2.5,2.8]
};
const vec=()=>new T.Vector3();

// An analytic studio dome. Long rectangular sources trace the actual surface
// normals. No photo, backdrop mesh, car silhouette or extra WebGL context.
function studio(scene,renderer){
  const w=768,h=384,pixels=new Float32Array(w*h*4);
  const soft=(x,center,radius,feather)=>1-T.MathUtils.smoothstep(Math.abs(x-center),radius-feather,radius+feather);
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){
    const az=2*Math.PI*(x/w-.5),lat=Math.PI*(y/h-.5);
    const u=Math.cos(az)*Math.cos(lat),v=Math.sin(lat),z=Math.sin(az)*Math.cos(lat);
    const wall=soft(v,.26,.19,.119)*soft(u,-.11,.77,.06);
    const roof=soft(u,.03,.91,.03)*soft(z,-.27,.29,.06)*soft(v,.78,.37,.05);
    const rim=soft(v,.5,.08,.025)*soft(z,-.55,.45,.04);
    const edge=soft(v,.08,.46,.08)*soft(z,.25,.08,.03);
    const horizon=.37*soft(v,-.21,.19,.157);
    const c=.107+Math.max(0,v)*.34+wall*(z>0?1.16:1.97)+roof*3.3+rim*2.7+edge*1.6+horizon;
    const i=4*(x+y*w);
    pixels[i]=c*.98;pixels[i+1]=c;pixels[i+2]=c*1.035;pixels[i+3]=1;
  }
  const dome=new T.DataTexture(pixels,w,h,T.RGBAFormat,T.FloatType);
  dome.mapping=T.EquirectangularReflectionMapping;dome.needsUpdate=true;
  const pmrem=new T.PMREMGenerator(renderer);
  scene.environment=pmrem.fromEquirectangular(dome).texture;
  scene.environmentIntensity=.89;
  pmrem.dispose();dome.dispose();
  scene.add(new T.HemisphereLight(0xf6f9ff,0xbac1c9,.47));
  for(const [x,y,z,power,c] of [[-4,6,3,1.79,0xfffbf4],[3,3,-4,1.42,0xf5fbff],[-5,1,-4,.42,0xe4f0ff],[-1,-5,2,.57,0xd8e4ec]]){
    const lamp=new T.DirectionalLight(c,power);
    lamp.position.set(x,y,z);scene.add(lamp);
  }
}
function grounding(scene){
  const plane=new T.PlaneGeometry(1,1);
  const texels=new Uint8Array(128*128*4);
  for(let x=0;x<128;x++)for(let y=0;y<128;y++){
    const i=4*(x+y*128),u=(x-63.5)/64,v=(y-63.5)/64;
    const f=1-T.MathUtils.smoothstep(Math.hypot(u,v),.26,1);
    texels[i]=texels[i+1]=texels[i+2]=255;texels[i+3]=Math.round(255*f);
  }
  const texture=new T.DataTexture(texels,128,128);
  texture.minFilter=texture.magFilter=T.LinearFilter;texture.needsUpdate=true;
  const pad=new T.Group();scene.add(pad);
  function shadow(x,z,y,length,width,a){
    const m=new T.Mesh(plane,new T.MeshBasicMaterial({map:texture,color:0x1a252d,transparent:true,
      opacity:a,depthWrite:false,toneMapped:false}));
    m.scale.set(length,width,1);m.rotation.x=-Math.PI/2;m.position.set(x,y,z);pad.add(m);
  }
  function set(w){
    for(const s of pad.children)s.material.dispose();
    pad.clear();
    shadow(2.46,-.08,-.014,6.91,3.17,.34);
    shadow(2.33,0,-.011,5.85,2.25,.51);
    shadow(2.31,0,-.007,5.22,1.84,.55);
    for(const a of [w.front,w.rear]){
      for(const sign of [-1,1]){
        const z=sign*a.track_mm*.0005,y=-.003-a.nominal_radius_delta_mm/1000;
        shadow(a.x_mm*.001,z,y,.86,.51,.72);
        shadow(a.x_mm*.001,z,y,.43,.36,.9);
      }
    }
  }
  return {pad,set};
}

export function viewport(onPick,onMove,onFail){
  const canvas=$("car"),stage=$("stage"),scene=new T.Scene(),model=new T.Group();
  const renderer=new T.WebGLRenderer({canvas,antialias:true,alpha:true,powerPreference:"high-performance"});
  renderer.outputColorSpace=T.SRGBColorSpace;
  renderer.toneMapping=T.ACESFilmicToneMapping;
  renderer.toneMappingExposure=.73;
  renderer.setClearColor(0x000000,0);
  canvas.addEventListener("webglcontextlost",()=>onFail(Error("Graphics context lost. Close heavy tabs and reopen this local file.")));
  studio(scene,renderer);scene.add(model);
  const fixtures=scene.children.filter(o=>o.isLight).map(lamp=>[lamp,lamp.intensity]);
  const studioLevel=scene.environmentIntensity;
  function dusk(active){
    scene.environmentIntensity=studioLevel*(active?.155:1);
    for(const [lamp,level] of fixtures)lamp.intensity=level*(active?.18:1);
    draw();
  }
  const light=ambient(renderer);
  const floorLight=new T.DirectionalLight(0xf2f8ff,0);
  floorLight.position.set(2,-4,2.5);scene.add(floorLight);
  const ground=grounding(scene);
  const persp=new T.PerspectiveCamera(30,1,.001,150),ortho=new T.OrthographicCamera(-1,1,1,-1,.001,150);
  const controls=new OrbitControls(persp,canvas);
  controls.rotateSpeed=.86;controls.enableDamping=false;controls.minDistance=.006;controls.maxDistance=65;controls.minZoom=.035;
  controls.maxZoom=500;controls.zoomSpeed=1.37;controls.screenSpacePanning=true;
  const caster=new T.Raycaster(),plane=new T.Plane();
  scene.traverse(obj=>{if(obj.isLight)obj.layers.enable(1);});
  let accents=[],strength=1,gestureUntil=0,aimPadding=1,shaped=false;
  let pickContext=false;
  function accent(meshes,opacity,allowContext=false){
    pickContext=allowContext;
    for(const mesh of accents)mesh.layers.set(0);
    accents=opacity<1?meshes:[];
    strength=accents.length?opacity:1;
    for(const mesh of accents)mesh.layers.set(1);
    draw();
  }
  function rapid(){
    // The interaction flag is diagnostic only. An idle camera needs no redraw.
    gestureUntil=performance.now()+185;
  }
  let camera=persp,w=1,h=1,tick=0,floor=false,focused=null,locked=false,manual=false,projection="persp",lastDir=directions.angle;
  let activeView="angle",clip=false,frameCount=0;
  function project(v){
    const p=v.clone().project(camera);
    return [(1+p.x)*.5*w,(1-p.y)*.5*h,p.z];
  }
  function draw(){
    if(tick)return;
    tick=requestAnimationFrame(()=>{
      tick=0;
      ground.pad.visible=floor&&strength===1&&!clip&&camera.position.y>.015&&camera===persp;
      // A constant near plane of 1 mm loses several mm of depth resolution
      // across the whole vehicle. Scale it down only as the user zooms in.
      if(camera===persp){
        persp.near=T.MathUtils.clamp(camera.position.distanceTo(controls.target)*.04,.0006,.28);
        persp.updateProjectionMatrix();
      }
      // Bring up a low studio fill only when looking up at dark shields.
      const elevation=(controls.target.y-camera.position.y)/Math.max(.0001,controls.target.distanceTo(camera.position));
      floorLight.intensity=11*T.MathUtils.smoothstep(elevation,.10,.97);
      light.draw(scene,camera,strength,shaped);
      const arrow=$("orbitCar");
      if(arrow){
        const v=direction();
        arrow.style.transform="rotate("+Math.atan2(v[2],-v[0])+"rad)";
      }
      markerPositions();for(const callback of projectPins.values())callback(w,h);
      stage.dataset.frames=++frameCount;
    });
  }
  function update(){
    locked=true;controls.update();locked=false;draw();
  }
  controls.addEventListener("change",()=>{
    if(!locked){rapid();manual=true;activeView="";onMove();}
    draw();
  });
  function dimensions(){
    w=Math.max(1,stage.clientWidth);h=Math.max(1,stage.clientHeight);
    controls.rotateSpeed=T.MathUtils.clamp(.84*h/Math.min(780,w),.36,1.14);
    const ratio=Math.min(Math.max(devicePixelRatio,1.6),2,Math.sqrt(3500000/(w*h)));
    renderer.setDrawingBufferSize(w,h,ratio);
    persp.fov=Math.min(37,31/(w/h));
    persp.aspect=w/h;persp.updateProjectionMatrix();
    ortho.left=-w/h;ortho.right=w/h;ortho.updateProjectionMatrix();
  }
  function direction(){
    return camera.position.clone().sub(controls.target).normalize().toArray();
  }
  // Sample actual surfaces for framing only. This avoids empty bounding-box
  // corners crowding the car out of the hero view. Picks use every triangle.
  function frame(view,mode=projection,focus=null,padding=1,extra=[]){
    if(!model.children.length)return;
    dimensions();
    if(view==="keep")view=direction();
    activeView=typeof view==="string"?view:"";
    let dir=directions[view]||view;
    if(view==="angle"&&w/h<.95)dir=[-8.6,3.55,5.2];
    lastDir=dir;
    const z=vec().fromArray(dir).normalize(),x=vec().crossVectors(camera.up,z).normalize(),y=vec().crossVectors(z,x);
    projection=mode;
    camera=mode==="persp"?persp:ortho;
    controls.object=camera;
    focused=focus;aimPadding=padding;
    // For an adjustable spacing, frame the two end positions once. The
    // slider leaves the orbit target, zoom and view direction untouched.
    const preset=stock&&!focus&&!extra.length&&typeof view==="string"&&stockFrame(view,w/h<.95);
    const bounds=model.children;
    const subjects=focus?(Array.isArray(focus)?focus:[focus]).flatMap(m=>m.userData?.frameLimits||m):
      extra.length?bounds.concat(extra):bounds;
    // Both framing passes take extrema of linear functions of a vertex.
    // If all eight corners lie inside the extrema already sampled, no point
    // of this mesh can extend the frame. Never use a corner to set the fit.
    // A stride could skip a thin tip of an isolated part or related model.
    const unit=stage.hasAttribute("data-unit-only");
    const fitControls=unit||stage.hasAttribute("data-part-only")&&$("orbitIn").offsetWidth>0;
    const scan=(inside,extend)=>{
      for(const mesh of subjects){
        const a=mesh.geometry.getAttribute("position").array,e=mesh.matrix.elements;
        const project=(p,q,r,visit)=>{
          const X=e[0]*p+e[4]*q+e[8]*r+e[12];
          const Y=e[1]*p+e[5]*q+e[9]*r+e[13];
          const Z=e[2]*p+e[6]*q+e[10]*r+e[14];
          return visit(x.x*X+x.y*Y+x.z*Z,y.x*X+y.y*Y+y.z*Z,z.x*X+z.y*Y+z.z*Z);
        };
        const box=mesh.geometry.boundingBox;
        if(box&&a.length>24){
          const {min,max}=box;
          let i=0;
          for(;i<8;++i)if(!project(i&1?max.x:min.x,i&2?max.y:min.y,i&4?max.z:min.z,inside))break;
          if(i===8)continue;
        }
        const k=fitControls?3:3*Math.max(1,Math.ceil(a.length/7500));
        for(let i=0;i<a.length;i+=k)project(a[i],a[i+1],a[i+2],extend);
      }
    };
    const eps=1e-5; // metres, leave a margin around rounded bounds
    let lo=Infinity,hi=-Infinity,b=Infinity,t=-Infinity,near=-Infinity,far=Infinity;
    if(preset){
      [near,lo,hi,b,t]=preset;
      far=near;
    }
    else scan((u,v,d)=>u>lo+eps&&u<hi-eps&&v>b+eps&&v<t-eps&&d>far+eps&&d<near-eps,(u,v,d)=>{
      lo=Math.min(lo,u);hi=Math.max(hi,u);b=Math.min(b,v);t=Math.max(t,v);
      near=Math.max(near,d);far=Math.min(far,d);
    });
    if(!Number.isFinite(lo))return;
    const pad=$("rail").offsetWidth?Math.max(84,($("rail").offsetWidth+(w-$("rail").offsetLeft-$("rail").offsetWidth)+11)):Math.max(13,w*.045);
    let rw=Math.max(.55,1-2*pad/w)*padding,rh=Math.min(.85,1-Math.min(.29,70/h))*padding;
    if(fitControls){
      // Keep the orbit point at the centre. Measure only the portion over
      // the canvas (Exploded view can dock both controls below it).
      const area=stage.getBoundingClientRect(),middle=area.top+area.height/2;
      for(const el of [$("flags"),$("orbit")]){
        const r=el.getBoundingClientRect();
        if(!r.height||r.top>=area.bottom||r.bottom<=area.top)continue;
        const width=w-2*(Math.min(r.right-area.left,area.right-r.left)+5);
        const height=h-2*(Math.min(r.bottom-area.top,area.bottom-r.top)+5);
        // A corner control can clear a wide unit above it or a tall unit beside it.
        if(unit?width*(t-b)>height*(hi-lo):r.top<middle&&r.bottom>middle)
          rw=Math.min(rw,Math.max(.01,width/w));
        else rh=Math.min(rh,Math.max(.01,height/h));
      }
    }
    let u=(lo+hi)*.5,v=(b+t)*.5,d=(near+far)*.5;
    let span=Math.max(.001,(hi-lo)/(rw*w/h),(t-b)/rh),dist=8;
    if(camera===persp){
      // Solve the two perspective constraints on each axis, including the
      // near corners. Midpoint of the admissible interval centers the subject.
      const ySlope=Math.tan(persp.fov*Math.PI/360)*rh;
      const xSlope=ySlope*w/h*rw/rh;
      let l=Infinity,r=-Infinity,bt=Infinity,tp=-Infinity;
      if(preset)[d,l,r,bt,tp]=stockFrame(view,w/h<.95,xSlope,ySlope);
      else scan((a,b,c)=>a-(c-d)*xSlope>l+eps&&a+(c-d)*xSlope<r-eps&&
        b-(c-d)*ySlope>bt+eps&&b+(c-d)*ySlope<tp-eps,(a,b,c)=>{
        l=Math.min(l,a-(c-d)*xSlope);r=Math.max(r,a+(c-d)*xSlope);
        bt=Math.min(bt,b-(c-d)*ySlope);tp=Math.max(tp,b+(c-d)*ySlope);
      });
      u=(l+r)*.5;v=(bt+tp)*.5;
      dist=Math.max(.012,(r-l)*.5/xSlope,(tp-bt)*.5/ySlope);
    }else ortho.zoom=2/span;
    controls.target.copy(x).multiplyScalar(u).addScaledVector(y,v).addScaledVector(z,d);
    camera.position.copy(controls.target).addScaledVector(z,dist);
    camera.updateProjectionMatrix();manual=false;update();onMove();
  }
  const resize=new ResizeObserver(entries=>{
    if(!stage.matches("[data-part-only],[data-unit-only]")&&!entries.some(e=>e.target===stage))return;
    if(!manual&&model.children.length)frame(activeView||lastDir,projection,focused,aimPadding);
    else{dimensions();draw();}
  });
  for(const el of [stage,$("flags"),$("orbit")])resize.observe(el);
  function zoom(mult){
    rapid();
    if(camera===persp){
      const s=camera.position.clone().sub(controls.target).multiplyScalar(mult);
      camera.position.copy(controls.target).add(s);
    }else{
      ortho.zoom=T.MathUtils.clamp(ortho.zoom/mult,.035,500);ortho.updateProjectionMatrix();
    }
    manual=true;update();
  }
  function orbit(yaw,pitch){
    const s=new T.Spherical().setFromVector3(camera.position.clone().sub(controls.target));
    s.theta+=yaw;
    s.phi=T.MathUtils.clamp(s.phi+pitch,.00001,Math.PI-.00001);
    camera.position.setFromSpherical(s.makeSafe()).add(controls.target);
    activeView="";manual=true;update();onMove();
  }
  canvas.onkeydown=e=>{
    const v={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key];
    if(!v)return;
    e.preventDefault();
    const k=e.shiftKey?Math.PI/4:Math.PI/24;
    orbit(v[0]*k,v[1]*k);
  };
  function setCut(axis,value,flipped){
    clip=!!axis;
    if(clip){
      plane.normal.set(...({x:[1,0,0],y:[0,0,-1],z:[0,1,0]})[axis]);
      plane.constant=-value*.001;
      if(flipped)plane.negate();
    }
    renderer.clippingPlanes=clip?[plane]:[];draw();
  }
  function ray(x,y){
    caster.setFromCamera(new T.Vector2(2*x/w-1,1-2*y/h),camera);
    const clipped=h=>h.object.visible&&(!clip||plane.distanceToPoint(h.point)>=-1e-8);
    if(accents.length){
      caster.layers.set(1);
      const chosen=caster.intersectObjects(accents,false).find(clipped);
      if(chosen||strength===0||(!pickContext&&accents.length>1))return chosen;
    }
    caster.layers.set(0);
    return caster.intersectObjects(model.children,false).find(clipped);
  }
  const pointers=new Set();
  let start=null;
  canvas.addEventListener("pointerdown",e=>{
    pointers.add(e.pointerId);
    start=pointers.size===1&&e.button===0?[e.clientX,e.clientY]:null;
  });
  canvas.addEventListener("pointermove",e=>{
    if(start&&Math.hypot(e.clientX-start[0],e.clientY-start[1])>5)start=null;
  });
  canvas.addEventListener("pointercancel",e=>{pointers.delete(e.pointerId);start=null;});
  canvas.addEventListener("pointerup",e=>{
    pointers.delete(e.pointerId);
    if(!start||pointers.size||stage.dataset.busy==="true")return;
    start=null;
    const rect=canvas.getBoundingClientRect();
    onPick(ray(e.clientX-rect.left,e.clientY-rect.top));
  });
  // A touch pick can put a drawer under the finger on pointerup. Keep
  // the browser's subsequent compatibility click off that new control.
  canvas.addEventListener("touchend",e=>{
    if(!e.cancelable||e.touches.length)return;
    const t=e.changedTouches[0];
    if(document.elementFromPoint(t.clientX,t.clientY)!==canvas)e.preventDefault();
  },{passive:false});
  let points=[],marker=null,approximate=false;
  const projectPins=new Map();
  const line=$("markers").querySelector("line"),circles=$("markers").querySelectorAll("circle");
  function markerPositions(){
    const p=points.map(a=>project(a));
    const target=$("locator");
    if(marker){
      const [x,y,z]=project(marker);
      target.hidden=x<0||x>w||y<0||y>h||Math.abs(z)>1||(clip&&plane.distanceToPoint(marker)<0);
      target.style.left=x+"px";target.style.top=y+"px";
    }else target.hidden=true;
    for(let i=0;i<2;i++){
      const c=circles[i];
      c.style.display=p[i]?"":"none";
      if(!p[i])continue;
      c.setAttribute("cx",p[i][0]);c.setAttribute("cy",p[i][1]);
      line.setAttribute("x"+(i+1),p[i][0]);line.setAttribute("y"+(i+1),p[i][1]);
    }
    const badge=$("distance");
    line.style.display=p.length===2?"":"none";badge.hidden=p.length!==2;
    if(p.length===2){
      badge.textContent=(approximate?"≈ ":"")+(points[0].distanceTo(points[1])*1000).toFixed(approximate?0:1)+" mm";
      badge.style.left=T.MathUtils.clamp((p[0][0]+p[1][0])*.5,55,w-55)+"px";
      badge.style.top=T.MathUtils.clamp((p[0][1]+p[1][1])*.5,52,h)+"px";
    }
  }
  let stock=false;
  function set(meshes,wheel,showFloor,styled=false,stockView=false){
    stock=stockView;
    shaped=styled;
    model.clear();
    for(const mesh of meshes)model.add(mesh);
    if(focused&&!(Array.isArray(focused)?focused.every(m=>meshes.includes(m)):meshes.includes(focused)))focused=null;
    if(wheel.id!==ground.key){ground.set(wheel);ground.key=wheel.id;}
    floor=showFloor;draw();
  }
  dimensions();
  return {model,set,frame,draw,zoom,orbit,rapid,accent,setCut,project,dusk,
    mark(p,estimate=false){points=p;approximate=estimate;draw();},
    pins(redraw,key="survey"){if(redraw)projectPins.set(key,redraw);else projectPins.delete(key);draw();},
    centerOn(center,span){
      const delta=center.clone().sub(controls.target);
      camera.position.add(delta);controls.target.copy(center);
      if(camera===ortho)ortho.zoom=T.MathUtils.clamp(2/span,.035,500);
      camera.updateProjectionMatrix();manual=true;update();draw();
    },
    witness(p,span,center=p){
      marker=p;
      if(span&&p){
        const shift=center.clone().sub(controls.target);
        camera.position.add(shift);controls.target.copy(center);
        if(camera===ortho)ortho.zoom=T.MathUtils.clamp(2/span,.035,500);
        camera.updateProjectionMatrix();manual=true;update();
      }
      draw();
    },
    marker(mesh){marker=mesh?mesh.geometry.boundingBox.getCenter(vec()):null;draw();},
    hold(){manual=true;focused=null;},
    framedOn(mesh){return !!mesh&&!manual&&(focused===mesh||Array.isArray(focused)&&focused.includes(mesh));},
    get manual(){return manual;},
    get underneath(){return camera.position.y<-.05;},get view(){return activeView;},get projection(){return projection;},
    stats(){return {...light.counts(),
      frameCount,strength,accents:accents.length,interactive:performance.now()<gestureUntil,view:activeView,projection,clip,plane:clip?plane.normal.toArray().concat(plane.constant):null,
      target:mm(controls.target),camera:mm(camera.position)};}
  };
}
