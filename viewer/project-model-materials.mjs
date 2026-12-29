// Bake the parked viewer's texture channels into portable glTF materials.
// No external images, shader injection or WebP extension at load time.
import assert from "node:assert/strict";
import {fileURLToPath} from "node:url";
import {build} from "esbuild";
import {chromium} from "playwright";
import {BufferAttribute,Color,MathUtils,Vector3} from "three";
import {finishes} from "./exterior.js";
import {finish} from "./geometry.js";

const plateId="rear-bumper-plate-insert";

// Use the same decoder and original Path2D strokes as the viewer. The blank
// secure context is fulfilled entirely in memory. Decode straight channels:
// Canvas premultiplication loses information in the packed optical mask.
export async function bakeTextures({base,mask},appearance,materials){
  const bundle=await build({entryPoints:[fileURLToPath(new URL("./plate.js",import.meta.url))],
    bundle:true,write:false,platform:"browser",format:"iife",globalName:"plateArt"});
  const executablePath=process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH;
  const browser=await chromium.launch({headless:true,...(executablePath?{executablePath}:{channel:"chrome"})});
  try{
    const page=await browser.newPage({serviceWorkers:"block"});
    await page.route("**/*",route=>route.fulfill({contentType:"text/html",body:"<!doctype html>"}));
    await page.goto("http://127.0.0.1/");
    await page.addScriptTag({content:bundle.outputFiles[0].text});
    const paint=appearance.exterior.find(v=>v.id===appearance.paint);
    const graphite=materials.find(m=>m.name==="Forged graphite").pbrMetallicRoughness.baseColorFactor;
    const panes=["glass","roof"].map(k=>[k,finish(materials.find(m=>m.name===finishes[k]),false).opacity]);
    const encoded=await page.evaluate(async ({base,mask,paint,graphite,plateId,panes})=>{
      const size=2048;
      async function decode(text,type){
        const decoder=new ImageDecoder({type,data:Uint8Array.fromBase64(text),
          premultiplyAlpha:"none",colorSpaceConversion:"none"});
        const {image}=await decoder.decode();
        const {format,displayWidth,displayHeight}=image;
        if(displayWidth!==size||displayHeight!==size||!/^(?:RGB|BGR)[AX]$/.test(format))
          throw Error("Unexpected project texture format");
        const b=new Uint8Array(image.allocationSize());
        const [{stride,offset}]=await image.copyTo(b);
        image.close();decoder.close();
        if(stride!==4*size||offset!==0)throw Error("Unexpected texture stride");
        if(format.startsWith("B"))for(let i=0;i<b.length;i+=4){
          const blue=b[i];b[i]=b[i+2];b[i+2]=blue;
        }
        return b;
      }
      const rgb=await decode(base,"image/webp"),channels=await decode(mask,"image/png");
      const linear=Array.from({length:256},(_,i)=>i<=10?i/3294.6:((i/255+.055)/1.055)**2.4);
      const srgb=x=>Math.round(255*(x<=.0031308?12.92*x:1.055*x**(1/2.4)-.055));
      const canvas=document.createElement("canvas"),ctx=canvas.getContext("2d");
      const png=()=>canvas.toDataURL("image/png").split(",")[1];
      const maps={};
      canvas.width=canvas.height=1;ctx.fillStyle="white";ctx.fillRect(0,0,1,1);
      maps.neutral=png();
      canvas.width=canvas.height=size;
      const raster=ctx.createImageData(size,size),out=raster.data;
      // Flip the rows, preserving the exact UV float arrays in every GLB.
      function atlas(name,shade){
        for(let row=0;row<size;row++){
          let i=row*size*4,k=(size-1-row)*size*4;
          for(let x=0;x<size;x++,i+=4,k+=4)shade(i,k);
        }
        ctx.putImageData(raster,0,0);maps[name]=png();
      }
      out.fill(255);
      atlas("colour",(i,k)=>{
        out[k]=rgb[i];out[k+1]=rgb[i+1];out[k+2]=rgb[i+2];
      });
      atlas("paint",(i,k)=>{
        const t=channels[i]/255;
        if(t)for(let j=0;j<3;j++)out[k+j]=srgb(linear[rgb[i+j]]*(1-t)+paint[j]*t);
      });
      for(const [key,channel] of [["drl",1],["red",2]]){
        atlas(key,(i,k)=>{out[k]=out[k+1]=out[k+2]=srgb(channels[i+channel]/255);});
      }
      out.fill(255);
      atlas("lens",(i,k)=>{out[k+3]=channels[i+3];});
      for(const [key,a] of panes){
        atlas(key,(i,k)=>{
          const x=Math.max(0,Math.min(1,(channels[i+3]/255-.7)/.27));
          out[k]=out[k+1]=out[k+2]=srgb((1-a)*(1-x*x*(3-2*x)));
          out[k+3]=255;
        });
      }
      const material={addEventListener(){}},shader={uniforms:{},vertexShader:"",fragmentShader:""};
      plateArt.plate(material,{component_id:plateId});
      material.onBeforeCompile(shader);
      const ink=shader.uniforms.plateInk.value.image;
      canvas.width=ink.width;canvas.height=ink.height;
      const pixels=ink.getContext("2d").getImageData(0,0,ink.width,ink.height),d=pixels.data;
      const tint=[.94,.97,1];
      for(let i=0;i<d.length;i+=4){
        const dark=1-(d[i]+.55*d[i+2])/255,light=d[i+1]/255;
        for(let k=0;k<3;k++)d[i+k]=srgb(graphite[k]*dark+tint[k]*light);
      }
      ctx.putImageData(pixels,0,0);maps.ZOUVIER=png();
      return maps;
    },{base:base.toString("base64"),mask:mask.toString("base64"),
      paint:new Color(paint.hex).toArray(),graphite,plateId,panes});
    return Object.fromEntries(Object.entries(encoded).map(([key,value])=>[key,Buffer.from(value,"base64")]));
  }finally{await browser.close();}
}

function plateUV(geo){
  geo.computeBoundingBox();
  const center=geo.boundingBox.getCenter(new Vector3()),p=geo.attributes.position;
  const uv=new BufferAttribute(new Float32Array(p.count*2),2);
  for(let i=0;i<p.count;i++){
    const x=p.getX(i)-center.x,y=p.getY(i)-center.y,z=p.getZ(i)-center.z;
    const v=(y-.053*x)/Math.hypot(1,.053);
    // Keep the back on unprinted graphite. Canvas rows run downwards.
    uv.setXY(i,.5-z/.3048,x+.053*y>=0?.5-v/.1524:0);
  }
  geo.setAttribute("uv",uv);
}

function extension(out,mat,key,values){
  out.extensionsUsed??=[];
  if(!out.extensionsUsed.includes(key))out.extensionsUsed.push(key);
  mat.extensions??={};
  mat.extensions[key]=values;
}

// The intake shader attenuates light according to depth. Store that field on
// the existing vertices and attenuate the dielectric highlight in the duct.
function shadeDuct(out,mat,geo,skin){
  const p=geo.attributes.position,colors=new Float32Array(3*p.count);
  let minimum=1;
  for(let i=0;i<p.count;i++){
    const z=Math.abs(p.getZ(i)),well=skin==="well";
    const depth=p.getX(i)-.144*z*z-3.25*Math.max(0,z-.31)**3+(well?.019:.012);
    const a=skin==="web"?.55:skin==="vane"||skin==="baffle"?.005:
      well?1-.994*MathUtils.smoothstep(depth,.001,.011):1-.988*MathUtils.smoothstep(depth,.004,.026);
    colors.fill(a,i*3,i*3+3);minimum=Math.min(minimum,a);
  }
  geo.setAttribute("color",new BufferAttribute(colors,3));
  if(skin==="well")mat.pbrMetallicRoughness.metallicFactor=0;
  extension(out,mat,"KHR_materials_specular",{specularFactor:minimum});
}

export function projectMaterials(writer,materials,textures){
  const {out}=writer,indices=new Map(),samplers=new Map();
  const byName=new Map(materials.map(m=>[m.name,m]));
  function map(name){
    const filter=name==="ZOUVIER"?9987:9729;
    if(!samplers.has(filter))samplers.set(filter,out.samplers.push({
      magFilter:9729,minFilter:filter,wrapS:33071,wrapT:33071})-1);
    if(!indices.has(name))indices.set(name,writer.texture(name,textures[name],samplers.get(filter)));
    return {index:indices.get(name)};
  }
  function retained(r,mat,geo){
    if(r.component_id!==plateId)return mat;
    plateUV(geo);
    const value=structuredClone(mat);
    value.name="ZOUVIER";
    value.pbrMetallicRoughness.baseColorTexture=map("ZOUVIER");
    value.pbrMetallicRoughness.baseColorFactor=[1,1,1,1];
    return value;
  }
  function exterior(r,skin,geo){
    const mat=structuredClone(byName.get(finishes[skin]));
    assert(mat,"Missing finish "+skin);
    const pbr=mat.pbrMetallicRoughness;
    mat.extras={...mat.extras,skin};
    const pane=skin==="glass"||skin==="roof";
    if(pane||r.motion_track&&["paint","gloss","seal","cladding"].includes(skin))mat.doubleSided=true;
    // Neutral white keeps the UV seam data addressable on plain swatches.
    let name="neutral";
    if(["paint","atlas","reverseAtlas","smoked"].includes(skin)){
      name=skin==="paint"?"paint":"colour";
      pbr.baseColorFactor=[1,1,1,1];
    }else if(pane||skin==="lens"||skin==="tailLens"){
      name=pane?skin:"lens";
      pbr.baseColorFactor[3]=1;
      if(pane){
        // Use a thin transmissive pane so the surface writes depth. Alpha
        // blending alone projects seat and headliner occlusion onto the glass.
        const roof=skin==="roof",side=r.class==="Side glass";
        delete mat.alphaMode;
        pbr.baseColorFactor=[1,1,1,1];
        pbr.roughnessFactor=roof?.45:.29;
        pbr.metallicFactor=0;
        mat.emissiveFactor=roof?[.079,.094,.11]:side?[.027,.04,.054]:[.04,.053,.066];
        extension(out,mat,"KHR_materials_transmission",{transmissionFactor:1});
        extension(out,mat,"KHR_materials_ior",{ior:1.001});
        extension(out,mat,"KHR_materials_specular",{specularFactor:roof?.04:.13});
      }
    }else if(skin==="red"||skin==="drl"){
      name="colour";
      const red=skin==="red";
      mat.emissiveTexture=map(skin);
      const glow=red?[4.1,.022,.019]:[1.52,1.66,1.82];
      const strength=red?4.5:2.24;
      mat.emissiveFactor=glow.map((v,i)=>(v+mat.emissiveFactor[i]*(red?[.27,.35,.39][i]:.84))/strength);
      extension(out,mat,"KHR_materials_emissive_strength",{emissiveStrength:strength});
    }else if(["well","throat","vane","web","baffle"].includes(skin)){
      shadeDuct(out,mat,geo,skin);
    }
    pbr.baseColorTexture=map(name);
    return mat;
  }
  return {retained,exterior};
}
