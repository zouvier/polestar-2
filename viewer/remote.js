import {closures,glass} from "./actuation.js";
import * as T from "three";
const $=id=>document.getElementById(id);
const reduced=matchMedia("(prefers-reduced-motion: reduce)");

// Never light an entire material group. For example the charge port and
// console also use the white LED finish, and the reflectors stay passive.
export function signalSurface(r){
  const n=r.component.replace(/ [LR]$/,"");
  if(r.class==="Headlights"&&(n==="Daytime light guide"||n==="LED comb"))return "front";
  if(r.class==="Mirrors"&&n==="Mirror light guide")return "mirror";
  if(r.class==="Tail lamps"&&/^Reverse (reflector [1-4]|flutes( [2-4])?)$/.test(n))return "rear";
  if(r.class==="Centre console"&&n==="Hazard triangle")return "switch";
  return "";
}
export function litFinish(mat,surface,on){
  if(!on||!surface)return;
  mat.color.set(0xff9c19);
  mat.emissive.copy(surface==="switch"?new T.Color(3.9,.03,.016):new T.Color(6.75,1.17,.006));
  mat.metalness=.04;
  mat.transparent=false;mat.opacity=1;mat.depthWrite=true;
}

// A local visual demonstration, never connected to a vehicle.
// The 2024 US manual distinguishes an ordinary lock from a liftback-only
// release, and the console flashers from the key's timed panic alarm.
export function remote({s,player,change,seeCar,home,lamps}){
  let locked=false,gate=false,pending=false,hazard=false,panic=false,on=false;
  let panicAt=0,lastPanic=-Infinity,flashes=0,burst=0,pulseTimer=0,autoTimer=0,panicTimer=0,gateTimer=0;
  const held=[];
  const say=msg=>$("response").textContent=msg;
  const closed=()=>closures.every(k=>s.channels[k]===0);
  const shutDoors=()=>closures.slice(1).every(k=>s.channels[k]===0);
  function refresh(){
    $("lockState").textContent=pending?"Lock pending":locked?(gate?"Locked":"Trunk unlocked"):"Unlocked";
    for(const id of ["hazard","trayHazard"])$(id).setAttribute("aria-pressed",String(hazard));
    $("panic").setAttribute("aria-pressed",String(panic));
    $("indicators").classList.toggle("on",on);
    $("signals").hidden=!hazard&&!panic;
    $("signalName").textContent=panic?"Panic · horn & lights":"Hazards";
    const progress=player.active?.goals.liftback!==undefined;
    $("fobTail").textContent=progress?(player.active.paused?"Resume":"Pause"):s.channels.liftback?"Close trunk":"Open trunk";
    $("remote").dataset.locked=locked?"true":"false";
  }
  function light(next){
    if(on!==next){on=next;if(next)flashes++;change();}
    refresh();
  }
  function blink(count=0){
    clearTimeout(pulseTimer);
    const id=++burst;
    if(!count&&!panic&&!hazard){light(false);return;}
    let left=count;
    if(reduced.matches){
      light(true);
      if(!panic&&!hazard)pulseTimer=setTimeout(()=>{if(id===burst)light(false);},880);
      return;
    }
    function tick(){
      if(id!==burst)return;
      left--;
      light(true);
      pulseTimer=setTimeout(()=>{
        if(id!==burst)return;
        light(false);
        if(hazard||panic||left>0)pulseTimer=setTimeout(tick,335);
      },395);
    }
    light(false);tick();
  }
  function safePulse(count){
    if(!hazard&&!panic&&closed())blink(count);
  }
  function cancelRelock(){
    clearTimeout(autoTimer);clearTimeout(gateTimer);autoTimer=gateTimer=0;
  }
  function relock(liftOnly=false){
    cancelRelock();
    const fn=()=>{
      if(!shutDoors())return;
      if(liftOnly){gate=locked;refresh();say("The unused tailgate release timed out.");}
      else lock(false,true);
    };
    if(liftOnly)gateTimer=setTimeout(fn,120000);else autoTimer=setTimeout(fn,120000);
  }
  function lock(hold=false,automatic=false){
    cancelRelock();
    const ready=closed();
    pending=!ready;
    locked=gate=shutDoors();
    const note=ready?(automatic?"Automatic relock after two minutes.":"Locked. One flash and mirrors fold in."):
      "Close the doors, hood and liftback for confirmation.";
    say(note+(hold?" Closing the windows.":""));
    refresh();
    const goals={...(ready?player.ends(["mirror-l","mirror-r"],true):{}),...(hold?player.ends(glass,false):{})};
    if(!ready&&!hold)return;
    player.run(goals,{source:"key",label:hold?"Closing windows":"Locking",duration:hold?2250:1110,start:()=>{safePulse(1);if(ready)lamps.lock(true);}});
  }
  function unlock(hold=false){
    if(panic&&performance.now()-panicAt<5000){
      say("Wait five seconds from activation, then press Unlock to end the panic alarm.");
      return;
    }
    if(panic){panic=false;clearTimeout(panicTimer);blink();}
    pending=false;locked=gate=false;lastPanic=-Infinity;
    cancelRelock();if(shutDoors())relock();
    const ready=closed();
    say((ready?"Unlocked. Two flashes and mirrors fold out.":"Unlocked. Confirmation requires all six panels closed.")+
      (hold?" Opening the windows.":""));
    refresh();
    const goals={...(ready?player.ends(["mirror-l","mirror-r"],false):{}),...(hold?player.ends(glass,true):{})};
    if(!ready&&!hold)return;
    player.run(goals,{source:"key",label:hold?"Opening windows":"Unlocking",duration:hold?2250:1110,start:()=>{safePulse(2);lamps.lock(false);}});
  }
  function trunk(hold=false){
    if(player.active?.goals.liftback!==undefined){
      player.pause();refresh();
      say(player.active.paused?"Trunk stopped. Tap again to continue.":"Trunk movement resumed.");return;
    }
    if(!hold){
      gate=false;
      if(locked&&!s.channels.liftback)relock(true);
      say((locked?"Doors stay locked. ":"")+"Tailgate released. Hold the key button or tap Open trunk to lift.");
      refresh();return;
    }
    cancelRelock();pending=false;
    const opening=!s.channels.liftback;
    if(opening)gate=false;
    say(opening?"The release and rear glass rise together with the liftback.":"Closing. The real car also gives an audible warning.");
    player.run(player.ends(["liftback"],opening),{view:"liftback",source:"key",label:opening?"Opening liftback":"Closing liftback",duration:2600});
    refresh();
  }
  function alarm(hold=false){
    if(panic){say("Use Unlock after five seconds to cancel the alarm.");return;}
    const now=performance.now();
    if(!hold&&now-lastPanic>3000){
      lastPanic=now;say("Press Panic again within three seconds, or hold it for three seconds.");return;
    }
    panic=true;panicAt=now;lastPanic=-Infinity;
    say("Panic alarm active. Lights and horn shown silently. Unlock after five seconds to cancel.");
    blink();
    panicTimer=setTimeout(()=>{
      panic=false;blink();refresh();say("Panic alarm ended after 2 minutes 45 seconds.");
    },165000);
  }
  function hazards(){
    hazard=!hazard;blink();
    say(hazard?"Hazards on. The console triangle switches all turn signals together.":"Hazards off.");
    refresh();change();
  }
  function reset(){
    for(const cancel of held)cancel();
    ++burst;clearTimeout(pulseTimer);clearTimeout(panicTimer);cancelRelock();
    hazard=panic=locked=gate=pending=false;lastPanic=-Infinity;
    lamps.reset();light(false);flashes=0;refresh();change();
    say("Tap Lock or Unlock. Hold either one to move all four windows.");
  }
  function pose(){
    if(!shutDoors())cancelRelock();
    if(s.channels.liftback)gate=false;
    if(closures.slice(2).some(k=>s.channels[k]))locked=gate=false;
    if(pending&&closed()&&!s.moving){lock();return;}
    refresh();
  }
  function wire(id,action,delay){
    const b=$(id);
    let timer=0,pressed=false,done=false;
    const finish=()=>{clearTimeout(timer);pressed=false;b.classList.remove("holding");};
    held.push(finish);
    function down(){
      if(pressed)return;
      pressed=true;done=false;b.classList.add("holding");
      timer=setTimeout(()=>{if(pressed){done=true;action(true);}},delay);
    }
    function up(){
      if(!pressed)return;
      finish();
      if(!done)action(false);
    }
    b.onpointerdown=e=>{
      if(e.button!==0||!e.isPrimary)return;
      b.setPointerCapture(e.pointerId);down();
    };
    b.onpointerup=e=>{if(e.isPrimary)up();};
    b.onpointercancel=b.onlostpointercapture=finish;
    b.oncontextmenu=e=>e.preventDefault();
    b.onkeydown=e=>{
      if(e.key===" "||e.key==="Enter"){e.preventDefault();if(!e.repeat)down();}
    };
    b.onkeyup=e=>{if(e.key===" "||e.key==="Enter"){e.preventDefault();up();}};
    b.onblur=finish;
    b.onclick=e=>{if(e.detail===0&&!pressed)action(false);};
  }
  wire("lock",hold=>lock(hold),650);wire("unlock",unlock,650);wire("panic",alarm,3000);wire("tail",trunk,700);
  $("hazard").onclick=hazards;
  $("fobTail").onclick=()=>trunk(true);
  $("seal").onclick=()=>lock(true);$("vent").onclick=()=>unlock(true);
  $("clearKey").onclick=()=>{player.reset();reset();home();};
  $("signalStop").onclick=()=>{
    hazard=panic=false;lastPanic=-Infinity;clearTimeout(panicTimer);blink();refresh();change();say("Signal demonstration ended.");
  };
  $("returnCar").onclick=seeCar;
  reduced.addEventListener("change",()=>blink());
  window.addEventListener("blur",()=>held.forEach(cancel=>cancel()));
  window.addEventListener("pagehide",()=>{player.stop();reset();});
  refresh();
  return {reset,pose,hazards,unlock,lock,refresh,
    release(){pending=locked=gate=false;cancelRelock();refresh();},
    get flashing(){return on;},
    isLit(surface){return surface==="switch"?hazard&&on:!!surface&&on;},
    stats(){return {locked,gate,pending,hazard,panic,on,flashes};}};
}
