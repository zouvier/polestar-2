// Fixed local SVG glyphs. Button text and aria-labels carry the semantics.
const glyphs={
  "part-body":"m2 15 1-3 4-1 4-4h6l4 4 1 1v4h-2m-4 0H9m-4 0H2v-1m7 1a2 2 0 1 1-4 0 2 2 0 1 1 4 0m11 0a2 2 0 1 1-4 0 2 2 0 1 1 4 0M7 11h14m-7-4v4",
  "part-glass":"M2 16 5 6Q12 4 19 6l3 10q-10-2-20 0ZM5 20l11-9m-8 2 1 2",
  "part-doors":"M3 11 9 5h11v14H3z M3 11h17m-5 3h2",
  "part-cabin":"M2 13V8q10-4 20 0v5h-5m-6 0h2M10 14a4 4 0 1 1-8 0 4 4 0 1 1 8 0m-8 0h8m-4 0v4m7-9h4v7h-4z",
  "part-seats":"M9 6 8 3H5L4 4l1 3h3l1-1Zm-3 2-2 1 3 9 2 1h10l1-3-2-2-7 1-2-6-3-1ZM9 21h10",
  "part-wheels":"M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M19 12a7 7 0 1 1-14 0 7 7 0 1 1 14 0m-7-7v7m-7-2 7 2 7-2m-11 8 4-6 4 6",
  "part-power":"M3 7h16v11H3zM19 11h2v3h-2M6 7V5h3v2m4 0V5h3v2m-4 2-3 4h4l-3 3",
  "part-drive":"M3 9h2V6h4l2-2h5v2h3v3h3v6h-3v3H7v-3H5v-1H3ZM10 9v6m3-6v6m3-6v6",
  "part-other":"m3 7 9-5 9 5-9 5-9-5zm0 5 9 5 9-5M3 17l9 5 9-5",
  filter:"M3 7h3m4 0h11M3 17h11m4 0h3M10 7a2 2 0 1 1-4 0 2 2 0 1 1 4 0m8 10a2 2 0 1 1-4 0 2 2 0 1 1 4 0",
  next:"m9 5 7 7-7 7",
  key:"M14 5a5 5 0 1 1 1 7.9L11 17H8v3H3v-4l8.1-8.1A5 5 0 0 1 14 5ZM17 8h.3",
  lock:"M5 10h14v11H5z M8 10V7a4 4 0 0 1 8 0v3m-4 4v3",
  unlock:"M5 10h14v11H5z M8 10V7a4 4 0 0 1 8 0m-4 7v3",
  hazard:"M12 3 22 20H2L12 3Zm0 6-4 7h8Z",
  tail:"m3 14 5-2 4-4 5 2 3 4v3H3Zm14-7 5-3M7 17v2m10-2v2",
  arrow:"m10 5-8 7 8 7v-4h11V9H10z",
  bonnet:"M4 17h16l1-5-4-1-3-3H8l-3 4-2 1z M2 6l5 4m1 7v2m9-2v2",
  door:"M3 11 9 5h11v14H3z M3 11h17m-5 3h2",
  info:"M12 16v-5h-1m1-3v.1M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0",
  expand:"M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6",
  contract:"M9 3v6H3m18 0h-6V3m0 18v-6h6M3 15h6v6",
  plus:"M5 12h14M12 5v14",minus:"M5 12h14",close:"m6 6 12 12M18 6 6 18",
  home:"M4 11a8 8 0 1 1 1.6 6M4 5v6h6",
  focus:"M3 8V3h5m8 0h5v5m0 8v5h-5m-8 0H3v-5m4-9h10v10H7z",
  back:"m10 5-7 7 7 7m-7-7h18",up:"m5 15 7-7 7 7",
  views:"m12 2 9 5v10l-9 5-9-5V7l9-5zM3 7l9 5 9-5m-9 5v10",
  parts:"m3 7 9-5 9 5-9 5-9-5zm0 5 9 5 9-5M3 17l9 5 9-5",
  motion:"M3 20V5l10-3v18H3zm6-8v2m7-6q5 4 1 9m2-12q6 7 1 14",
  explode:"m4 3 5 3v12l-5-3V3zm11 3 5 3v12l-5-3V6zM2 19h4m-3-2-2 2 2 2m15-16h4m-1-2 2 2-2 2",
  measure:"M2 15 15 2l7 7L9 22zM6 11l3 3m0-6 2 2m1-5 3 3",
  section:"m4 6 8-4 8 4v4m0 5v3l-8 4-8-4v-3m0-5V6m0 0 8 4 8-4m-8 4v12M1 13h22",
  compare:"M4 3h12v12H4zM8 15v6h12V9h-4m-8 3V9h5",
  drawing:"M3 3h13l5 5v13H3zm12 0v6h6M7 16l3-5 3 5zM16 16h1",
  print:"M6 9V3h12v6m-12 9H2V9h20v9h-4M6 14h12v7H6zM18 11h.2",
  wheel:"M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M19 12a7 7 0 1 1-14 0 7 7 0 1 1 14 0M7 7l10 10M7 17 17 7",
  search:"M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0m-2 5 6 6",
  copy:"M8 8h12v13H8zM5 16H3V3h12v2",
  download:"M12 3v12m-5-5 5 5 5-5M4 15v6h16v-6",
  file:"M5 3h9l5 5v13H5zM14 3v6h5M9 14h6m-3-3v6"
};
export function icon(name){
    const svg=document.createElementNS("http://www.w3.org/2000/svg","svg");
    svg.setAttribute("aria-hidden","true");svg.setAttribute("viewBox","0 0 24 24");
    const path=document.createElementNS(svg.namespaceURI,"path");
    path.setAttribute("d",glyphs[name]);
    path.setAttribute("fill","none");path.setAttribute("stroke","currentColor");
    path.setAttribute("stroke-width","1.55");path.setAttribute("stroke-linecap","round");
    path.setAttribute("stroke-linejoin","round");
    svg.append(path);return svg;
}
export function icons(){
  for(const button of document.querySelectorAll("[data-icon]"))button.prepend(icon(button.dataset.icon));
}
