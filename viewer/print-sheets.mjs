// Print the actual generator paths and live text with Chromium's SVG renderer.
// The output pages are inputs to tools/book.py, which sets physical scale.
import {chromium} from "playwright";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";

const [root, scratch] = process.argv.slice(2);
if (!root || !scratch) throw Error("Use tools/book.py with a complete generated model");
const browser = await chromium.launch({channel:"chrome", headless:true});
try {
  const page = await browser.newPage();
  await page.context().setOffline(true);
  for (const [stem, input, w, h] of [
    ["vehicle","dimensions.svg",1880,1280],
    ["panels","sections/closures.svg",4400,3640]
  ]) {
    let svg = fs.readFileSync(path.join(root, input), "utf8");
    assert(svg.includes('viewBox="0 0 '+w+' '+h+'"'));
    if(stem==="panels"){
      svg=svg.replace("Full size    /    model mm","Outer skins    /    model mm")
        .replace("1 SVG unit = 1 mm","1:15 on A3")
        .replace("Check the scale bar after import.","Use the DXF for CAD.");
    }
    await page.setContent('<!doctype html><meta charset=utf-8><style>'+
      '@page {size:'+w+'px '+h+'px;margin:0}'+
      'body{margin:0}svg{display:block;width:'+w+'px;height:'+h+'px;print-color-adjust:exact}'+
      '</style>'+svg);
    await page.evaluate(()=>document.fonts.ready);
    assert.equal(await page.locator("svg").count(),1);
    const save = name=>page.pdf({path:path.join(scratch,name+".pdf"),preferCSSPageSize:true,printBackground:true});
    await save(stem);
    if (stem === "vehicle") {
      // src/drawings.cpp. Retain the original registration and full vector paths.
      const k=1880/(410*20);
      const groups=await page.evaluate(()=>["left","plan"].map(n=>document.getElementById("p2-view-"+n).outerHTML));
      for(const [i,key,low,height] of [[0,"left",508-1500*k,1508],[1,"plan",853-1010*k,2020]]){
        await page.setContent('<!doctype html><meta charset=utf-8><style>'+
          '@page{size:4624px '+height+'px;margin:0}body{margin:0}svg{display:block;print-color-adjust:exact}</style>'+
          '<svg xmlns="http://www.w3.org/2000/svg" width="4624" height="'+height+'" viewBox="'+
          [87-9*k,low,4624*k,height*k].join(" ")+'" preserveAspectRatio="none">'+groups[i]+'</svg>');
        await save(key);
      }
    }
  }
} finally {
  await browser.close();
}
