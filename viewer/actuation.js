import {animate} from "animejs";

export const closures=["hood","liftback","front-door-l","front-door-r","rear-door-l","rear-door-r"];
export const glass=["front-window-l","front-window-r","rear-window-l","rear-window-r"];
const labels=["Hood","Trunk","Front left","Front right","Rear left","Rear right"];
const $=id=>document.getElementById(id);
const reduced=matchMedia("(prefers-reduced-motion: reduce)");

// The interpolator schedules progress only. Every displayed transform is an
// indexed, parent-composed sample from the C++ motion table. No mesh morphs.
export function player({s,channels,follow,prepare,update,end,explain,onDisplay,rate=1}){
  const buttons=new Map();
  let active=null,serial=0,limit=channels.liftback.max;
  const target=k=>k==="liftback"?limit:channels[k].max;
  const ends=(keys,open)=>Object.fromEntries(keys.map(k=>[k,open?target(k):0]));
  function display(){
    const running=!!active;
    onDisplay?.(active);
    $("running").hidden=!running;
    $("pause").textContent=active?.paused?"Resume":"Pause";
    if(active){
      $("motionState").textContent=active.label;
      $("travel").value=active.progress;
    }
    for(const [k,b] of buttons){
      const c=s.channels[k],moving=running&&Object.hasOwn(active.goals,k);
      const action=moving?(active.paused?"Resume":"Pause"):c?"Close":"Open";
      b.dataset.state=moving?"playing":c?"open":"shut";
      b.style.setProperty("--open",Math.round(c/channels[k].max*100)+"%");
      b.setAttribute("aria-pressed",String(c>0&&!moving));
      b.setAttribute("aria-label",action+" "+b.querySelector("strong").textContent);
      b.querySelector("small").textContent=action+" · "+c+"°";
    }
    $("setLift").textContent=limit===channels.liftback.max?"Set lift stop":"Reset "+limit+"° stop";
  }
  function stop(finish=false){
    const job=active;
    if(!job)return;
    ++serial;active=null;s.moving=false;
    job.tween?.cancel();
    if(finish){
      for(const [k,n] of Object.entries(job.goals))follow(k,n);
      update();
    }
    display();end(job.source);if(finish)job.complete?.();
  }
  function pause(){
    if(!active)return;
    active.paused=!active.paused;
    if(active.tween){if(active.paused)active.tween.pause();else active.tween.play();}
    display();
  }
  async function run(goals,{view=null,label="Moving",duration=1560,source="manual",start=null,complete=null}={}){
    const prior=active,token=++serial;
    prior?.tween?.cancel();
    const changes=Object.keys(goals).filter(k=>s.channels[k]!==goals[k]);
    if(!changes.length){
      active=null;s.moving=false;
      display();start?.();end(source);complete?.();return;
    }
    const from={...s.channels};
    const job={goals,label,source,complete,progress:0,tween:null,paused:false};
    active=job;s.moving=true;display();
    const ready=await prepare(goals,view,source);
    if(active!==job||token!==serial)return;
    // Never animate the previous scene when its replacement failed to load.
    if(ready===false){active=null;s.moving=false;display();return;}
    start?.();
    if(reduced.matches){stop(true);return;}
    const driver={fraction:0};
    const fine=source==="release";
    const scale=Math.max(...changes.map(k=>Math.abs(goals[k]-from[k])/(fine?3.5:channels[k].max)));
    job.tween=animate(driver,{
      fraction:1,autoplay:false,duration:Math.max(365,Math.round(duration*scale)),ease:"inOutSine",
      onUpdate(){
        if(active!==job)return;
        job.progress=driver.fraction;
        let changed=false;
        for(const k of changes){
          const raw=from[k]+(goals[k]-from[k])*driver.fraction;
          const step=fine?100:rate;
          const v=Math.round(step*raw)/step;
          if(v!==s.channels[k]){follow(k,v);changed=true;}
        }
        if(changed){display();update();}
      },
      onComplete(){
        if(active!==job)return;
        for(const k of changes)follow(k,goals[k]);
        active=null;s.moving=false;
        display();end(job.source);job.complete?.();
      }
    });
    if(!job.paused)job.tween.play();
  }
  function move(k){
    if(active&&Object.hasOwn(active.goals,k)){pause();return;}
    const open=!s.channels[k],name=labels[closures.indexOf(k)];
    $("actionInfo").textContent=explain(k,open);
    run(ends([k],open),{label:(open?"Opening ":"Closing ")+name.toLowerCase(),
      view:k,duration:k==="liftback"?2640:k==="hood"?1980:1490});
  }
  for(const [i,k] of closures.entries()){
    const b=document.createElement("button");
    b.dataset.opening=k;
    const icon=document.createElement("i");
    icon.dataset.icon=i===0?"bonnet":i===1?"tail":"door";
    const title=document.createElement("strong");title.textContent=labels[i];
    b.append(icon,title,document.createElement("small"));
    b.onclick=()=>move(k);buttons.set(k,b);$("openingButtons").append(b);
  }
  $("openAll").onclick=()=>{
    $("actionInfo").textContent="Six independent mechanisms shown together. This is a model control.";
    run(ends(closures,true),{view:"all",label:"Opening all six",duration:2630});
  };
  $("closeSix").onclick=()=>run(ends(closures,false),{view:"all",label:"Closing all six",duration:2260});
  $("pause").onclick=pause;
  $("setLift").onclick=()=>{
    const upper=channels.liftback.max,v=s.channels.liftback;
    if(limit!==upper){limit=upper;$("actionInfo").textContent="Full trial opening restored.";}
    else if(v<Math.ceil(upper/2)||v>=upper){
      $("actionInfo").textContent="Stop the liftback between halfway and full travel, then set the stop. The real car uses a three-second hold on the lower edge button.";
    }else{
      stop();limit=v;
      $("actionInfo").textContent="New model stop saved at "+v+"°. Close and reopen the trunk to try it.";
    }
    display();
  };
  reduced.addEventListener("change",()=>{if(reduced.matches)stop(true);});
  display();
  return {run,move,pause,stop,display,ends,target,
    reset(){stop();limit=channels.liftback.max;display();},
    state:()=>active?{goals:{...active.goals},paused:active.paused,progress:active.progress}:null,
    get active(){return active;}};
}
