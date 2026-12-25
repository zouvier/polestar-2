// The offline viewer gets access only to files chosen by the user. The loopback
// viewer can change between visits, so both paths check the exact model hash.
export function stepFiles({$,current,save,message}){
  const local=location.protocol==="file:",linked=new Map();
  const ask=step=>local&&!linked.has(step.file);
  let requested="",pending=null;
  function detail(r){
    const part=r?.individual_step,kit=r?.assembly_step;
    const show=(id,on)=>$(id).hidden=!on,text=(id,value)=>$(id).textContent=value;
    show("stepFile",!!part);show("stepNote",!!part);
    show("stepAssembly",!!kit);show("assemblyNote",!!kit);
    if(!part)return;
    const hint=ask(part)||kit&&ask(kit);
    text("stepFile",ask(part)?"Link cad folder for STEP":"Download part STEP");
    const type=part.representation==="native"?"Native CAD solid.":"Faceted solid from the installed STL.";
    text("stepNote",type+(hint?" Choose the cad folder from this package once. Files stay on this device.":""));
    if(kit){
      text("stepAssembly",ask(kit)?"Link cad folder for assembly":"Download assembly STEP");
      text("assemblyNote",r.assembly+" · "+kit.solids+" separate "+(kit.solids===1?"solid":"solids")+" · "+
        (kit.bytes/1048576).toFixed(1)+" MiB\n"+kit.native+" native · "+kit.faceted+" faceted");
    }
    for(const id of ["stepFile","stepAssembly"]){
      $(id).disabled=!!pending;
      if(pending?.button===id&&pending?.id===r.component_id)text(id,"Checking file…");
    }
  }
  $("stepFolder").onchange=()=>{
    const input=$("stepFolder");
    if(!input.files.length)return;
    const files=new Map();
    for(const f of input.files){
      const path=f.webkitRelativePath.split("/");
      path[0]="cad";
      const key=path.join("/");
      if(/^cad\/(products|faceted|assemblies)\/([a-z0-9_-]+\/)?[a-z0-9_-]+\.step$/.test(key))files.set(key,f);
    }
    input.value="";
    if(!files.has(requested)){
      message("Select the cad folder that comes with this model.");
      return;
    }
    linked.clear();
    for(const [key,file] of files)linked.set(key,file);
    detail(current());
    message("CAD folder linked. Choose a STEP download.");
  };
  async function download(field,button){
    const r=current(),step=r?.[field];
    if(!step||pending)return;
    if(ask(step)){requested=step.file;$("stepFolder").click();return;}
    const name=step.file.split("/").pop();
    pending={button,id:r.component_id};detail(r);
    try{
      const source=local?linked.get(step.file):await fetch(step.file,{cache:"no-store"});
      if(!local&&!source.ok)throw Error("File unavailable");
      const buffer=await source.arrayBuffer();
      if(step.bytes&&step.bytes!==buffer.byteLength)throw Error("Unexpected file length");
      const bytes=new Uint8Array(await crypto.subtle.digest("SHA-256",buffer));
      const hash=Array.from(bytes,b=>b.toString(16).padStart(2,"0")).join("");
      if(hash!==step.sha256)throw Error("Changed STEP file");
      save(new Blob([buffer],{type:"model/step"}),name);
    }catch{
      if(local)linked.clear();
      message(local?"Cannot verify this STEP. Link the cad folder for this model.":"Cannot verify this STEP. Reload the model and try again.");
    }finally{
      pending=null;detail(current());
    }
  }
  $("stepFile").onclick=()=>download("individual_step","stepFile");
  $("stepAssembly").onclick=()=>download("assembly_step","stepAssembly");
  return detail;
}
