import {animate} from "animejs";

// The five rear guides have different reference frames as soon as the
// liftback is opened. Use their rest coordinates, in glTF metres, so the
// travelling boundary stays on the individual optics through that motion.
export function optic(record){
  const label=record.component.replace(/ [LR]$/,"");
  if(record.class==="Tail lamps"){
    if(label==="Liftback lower light guide")return "blade";
    if(label==="Outer light guide")return "outer";
    if(label==="Liftback upper light guide")return "return";
    if(label==="Side guide reflection")return "echo";
  }
  if(record.class==="Headlights"){
    if(label==="Daytime light guide"||label==="LED comb")return "daytime";
    if(label==="Projector eye"||label==="Low beam reflector")return "low";
  }
  if(record.class==="Rear bumper"&&label==="Plate light lens")return "plate";
  if((record.class==="Overhead"&&["Reading light","Rear ceiling lens"].includes(label))||
     (record.class==="Cockpit"&&label==="Footwell lamp lens"))return "interior";
  return "";
}

const run={
  // Each side starts in the centre, travels to the quarter panel, climbs
  // the outer turn and returns toward the emblem along the short blade.
  blade:"abs(p2Point.z)",
  outer:`(p2Point.y < .856 ? .625+run :
    p2Point.y > .970 ? 1.132-run : .805+(p2Point.y-.841))`,
  echo:".806+(p2Point.y-.841)",
  return:"1.132+.628-abs(p2Point.z)"
};

// These shader settings illustrate an earlier lighting sequence. The
// spot velocity and delay have no quantitative photometric significance.
export function lights(view){
  const progress={value:1.},evening={value:0.},welcome={value:0.};
  const reduced=matchMedia("(prefers-reduced-motion: reduce)");
  let pulse=null,to=1,timeout=0,night=false;
  const $=id=>document.getElementById(id);
  function decorate(mat,kind){
    if(!kind)return;
    const front=kind==="daytime"||kind==="low";
    mat.customProgramCacheKey=()=>"P2 lamp "+kind;
    mat.onBeforeCompile=shader=>{
      shader.uniforms.p2Light=progress;
      shader.uniforms.p2Evening=evening;
      shader.uniforms.p2Welcome=welcome;
      const label="#include <begin_vertex>";
      shader.vertexShader="varying vec3 p2Point;\n"+shader.vertexShader.replace(label,label+"\np2Point=position;");
      const tail=`
        float run = length(vec2(4.464-p2Point.x,abs(p2Point.z)-.633));
        float s = ${run[kind]};
        float extent = mix(-.05,1.42,p2Light);
        float beam = 1.0 - smoothstep(extent-.036,extent+.032,s);
        outgoingLight = outgoingLight * vec3(.27,.35,.39) +
          ${kind==="echo"?"0.28":"1.0"} * beam * vec3(4.1,.022,.019);
      `;
      const head=`
        float beam = smoothstep(.015,.84,p2Light);
        ${kind==="low"?
          "outgoingLight += p2Evening*beam*vec3(2.8,3.05,3.45);":
          "outgoingLight = outgoingLight*mix(.27,.84,beam) + beam*vec3(1.52,1.66,1.82);"}
      `;
      // Only light the actual lenses. The same finishes also occur on trim.
      const auxiliary=`
        float beam = p2Welcome*smoothstep(.04,.64,p2Light);
        outgoingLight += beam*${kind==="plate"?"p2Evening*vec3(2.1,2.25,2.55)":"vec3(1.9,1.58,1.12)"};
      `;
      const effect=front?head:kind==="interior"||kind==="plate"?auxiliary:tail;
      const mark="#include <opaque_fragment>";
      shader.fragmentShader="varying vec3 p2Point;\nuniform float p2Light,p2Evening,p2Welcome;\n"+
        shader.fragmentShader.replace(mark,effect+mark);
    };
  }
  function fill(v){
    progress.value=v;
    view.draw();
  }
  function stop(){
    clearTimeout(timeout);timeout=0;
    pulse?.cancel();pulse=null;
  }
  function sweep(on,wait=0){
    stop();to=on?1:0;
    if(on)welcome.value=1;
    if(reduced.matches){fill(to);return;}
    const start=on?0:progress.value;
    fill(start);
    if(to===start)return;
    const job={v:start};
    pulse=animate(job,{v:to,delay:wait,duration:on?1320:930,ease:"inOutSine",
      onUpdate:()=>{view.rapid();fill(job.v);},
      onComplete:()=>{pulse=null;fill(to);}});
  }
  function eveningMode(active){
    night=active;evening.value=Number(night);
    $("dusk").setAttribute("aria-pressed",String(night));
    $("studio").classList.toggle("dusk",night);
    view.dusk(night);
  }
  function lock(locked){
    sweep(!locked,locked?160:820);
    if(!locked)timeout=setTimeout(()=>sweep(false),120000);
  }
  function leave(){
    welcome.value=0;eveningMode(false);
  }
  function reset(){
    stop();to=1;leave();fill(1);
  }
  $("dusk").onclick=()=>eveningMode(!night);
  reduced.addEventListener("change",()=>{
    if(reduced.matches&&pulse){pulse.cancel();pulse=null;fill(to);}
  });
  return {decorate,sweep,lock,reset,leave,eveningMode,
    stats:()=>({night,progress:progress.value,playing:!!pulse,target:to})};
}
