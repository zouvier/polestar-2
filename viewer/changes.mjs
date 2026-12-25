import {readFileSync} from "node:fs";

// Embed only the latest two summaries. Never render Markdown as raw HTML.
export function recentChanges(markdown=readFileSync(new URL("../CHANGELOG.md",import.meta.url),"utf8")){
  const entries=markdown.replaceAll("\r\n","\n").split(/^## /m).slice(1,3);
  if(!entries.length)throw Error("Missing changelog entry");
  const escape=s=>s.replaceAll("&","&amp;").replaceAll("<","&lt;").replaceAll(">","&gt;");
  return entries.map(entry=>{
    const match=entry.match(/^(\d{4}-\d\d-\d\d) · \[([^\]\n]+)\]\((https:\/\/github\.com\/zouvier\/polestar-2\/(?:pull\/\d+|releases\/tag\/[\w.-]+))\)\n\n([^\n]+)/);
    if(!match)throw Error("Expected a dated PR or release link and a plain-text changelog summary");
    const [,date,label,url,summary]=match;
    return '<p><time>'+date+'</time> · <a href="'+url+'" target="_blank" rel="noopener noreferrer">'+escape(label)+'</a><br>'+escape(summary)+'</p>';
  }).join("\n");
}
