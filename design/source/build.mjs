import fs from 'fs';
const ico=(n,s,fill='none')=>{const t=fs.readFileSync(`node_modules/lucide-static/icons/${n}.svg`,'utf8');
 const inner=t.replace(/<!--[\s\S]*?-->/,'').replace(/^[\s\S]*?<svg[\s\S]*?>/,'').replace(/<\/svg>\s*$/,'').replace(/\s*\n\s*/g,'').replace(/<(\w+)([^>]*?)\s*\/>/g,'<$1$2></$1>');
 return `<svg aria-hidden="true" width="${s}" height="${s}" viewBox="0 0 24 24" fill="${fill}" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round" style="flex: none; display: block">${inner}</svg>`};
const orbSvg=(kind,c,size=16,dash='26 40.84')=>{const w=b=>`<svg aria-hidden="true" width="${size}" height="${size}" viewBox="0 0 16 16" style="flex: none; display: block">${b}</svg>`;
 const track=`<circle cx="8" cy="8" r="6.5" fill="none" stroke="${c}" stroke-width="1" stroke-opacity="0.3"></circle>`;
 return {solid:w(`<circle cx="8" cy="8" r="4.5" fill="${c}"></circle>`),
 load:w(`<circle cx="8" cy="8" r="3" fill="${c}"></circle>${track}<circle class="sat" cx="8" cy="1.5" r="1.5" fill="${c}"></circle>`),
 dl:w(`<circle cx="8" cy="8" r="3" fill="${c}"></circle>${track}<circle cx="8" cy="8" r="6.5" fill="none" stroke="${c}" stroke-width="1.5" stroke-dasharray="${dash}" transform="rotate(-90 8 8)"></circle>`),
 warn:w(`<circle cx="8" cy="8" r="4" fill="none" stroke="${c}" stroke-width="2"></circle>`),
 priv:w(`<circle cx="8" cy="8" r="4.5" fill="none" stroke="${c}" stroke-width="1.25"></circle><path d="M8 3.5 A4.5 4.5 0 0 0 8 12.5Z" fill="${c}"></path>`)}[kind]};
// The user's own logo files, used byte for byte. As pictures, so their masks never clash.
const uri=n=>'data:image/svg+xml;base64,'+fs.readFileSync(`src/logo/orbverse-${n}.svg`).toString('base64');
const logo=(n,h,alt='Orbverse')=>`<img alt="${alt}" src="${uri(n)}" width="${/word/.test(n)?Math.round(h*4546/782):h}" height="${h}" style="flex: none; display: block; width: ${/word/.test(n)?Math.round(h*4546/782):h}px; height: ${h}px">`;
const NAMES=[
'waves', 'mountain-snow', 'amphora', 'grid-2x2', 'wheat', 'radio', 'ship', 'map', 'globe', 'search', 'arrow-right', 'file', 'settings', 'history', 'download', 'bookmark', 'key-round', 'puzzle', 'flask-conical', 'printer', 'info', 'list-tree', 'cpu', 'shield', 'activity', 'badge-check', 'app-window', 'trash-2', 'film', 'tv', 'speaker', 'house', 'credit-card', 'languages', 'code', 'anchor', 'moon', 'book-open', 'sailboat', 'sparkles', 'terminal', 'lock', 'camera', 'mic', 'bell', 'clipboard', 'user', 'users', 'layers', 'check', 'folder', 'triangle-alert', 'map-pin', 'monitor', 'upload', 'external-link', 'zoom-in', 'hourglass', 'wifi-off', 'ban', 'plus', 'hat-glasses', 'panel-right', 'refresh-cw', 'leaf', 'timer', 'file-warning', 'circle-alert', 'log-in', 'shield-off', 'shield-check', 'arrow-left', 'cookie', 'eye-off', 'list-filter', 'wrench', 'sparkle', 'clock', 'log-out', 'gauge', 'image-plus', 'paperclip', 'palette', 'file-pen-line', 'rotate-ccw', 'x', 'copy', 'pin', 'pin-off', 'volume-x', 'volume-2', 'eraser', 'sun', 'sun-moon', 'columns-2', 'rows-2', 'scroll-text', 'square-dashed-mouse-pointer', 'zoom-out', 'maximize', 'panel-left', 'arrow-left-right', 'fold-horizontal', 'image'];
const orbs=(p,s=16)=>NAMES.map(k=>`<sc-if value="{{ ${p}.${k.replace(/-/g,'_')} }}" hint-placeholder-val="{{ ${k==='globe'} }}">${ico(k,s)}</sc-if>`).join('')+`<sc-if value="{{ ${p}.orbverse }}" hint-placeholder-val="{{ false }}">${logo('icon',s,'')}</sc-if>`;
const menu=(i,l,k,h)=>`<button class="hov" onClick="{{ ${h} }}" style="flex: none; height: 34px; padding: 0 10px; border-radius: 8px; display: flex; align-items: center; gap: 10px; text-align: left"><span style="display: flex; color: var(--dim)">${ico(i,16)}</span><span style="flex: 1">${l}</span><span style="color: var(--dim)">${k}</span></button>`;
const ART={onboard:fs.readFileSync('src/onboard.html','utf8').trim(),xtras:fs.readFileSync('src/xtras.html','utf8').trim(),reader:fs.readFileSync('src/reader.html','utf8').trim(),scene:fs.readFileSync('src/scene.svg','utf8').trim(),winter:fs.readFileSync('src/winter.svg','utf8').trim(),frost:fs.readFileSync('src/frost.svg','utf8').trim(),dusk:fs.readFileSync('src/dusk.svg','utf8').trim(),pines:fs.readFileSync('src/pines.svg','utf8').trim(),searchbar:fs.readFileSync('src/searchbar.html','utf8').trim(),hit:fs.readFileSync('src/hit.html','utf8').trim(),shot:fs.readFileSync('src/shot.html','utf8').trim(),line:fs.readFileSync('src/line.html','utf8').trim(),ai:fs.readFileSync('src/ai.html','utf8').trim(),results:fs.readFileSync('src/results.html','utf8').trim(),sift:fs.readFileSync('src/sift.html','utf8').trim(),peek:fs.readFileSync('src/peek.html','utf8').trim()};
export const expand=t=>t.replace(/@@(\w+)@@/g,(_,k)=>ART[k]).replace(/@@(\w+)@@/g,(_,k)=>ART[k]).replace(/@@(\w+)@@/g,(_,k)=>ART[k]).replace(/\[\[logo ([\w-]+) (\d+)(?: (quiet))?\]\]/g,(_,n,h,q)=>logo(n,+h,q?'':'Orbverse')).replace(/<<menu ([^|]+)\|([^|]+)\|([^|]*)\|(\w+)>>/g,(_,a,b,c,d)=>menu(a,b,c,d)).replace(/\[\[orb (\w+) (\S+) (\d+)\]\]/g,(_,k,c,s)=>orbSvg(k,c,+s)).replace(/\[\[([\w-]+) (\d+)(?: (\w+))?\]\]/g,(_,n,s,f)=>ico(n,s,f)).replace(/<<([\w.]+)(?: (\d+))?>>/g,(_,p,s)=>orbs(p,+s||16));
const FONT='<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Geist:wght@400;500;600&amp;family=Geist+Mono&amp;family=Newsreader:opsz,wght@6..72,400&amp;display=swap">';
const css=fs.readFileSync('src/style.css','utf8');
const page=(title,body,js,props)=>`<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>${title}</title>
<script src="./support.js"></script>
</head>
<body>
<x-dc>
<helmet>
${FONT}
<style>
${css}</style>
</helmet>
${expand(body).trim()}
</x-dc>
<script type="text/x-dc" data-dc-script data-props='${JSON.stringify(props)}'>
${js}</script>
</body>
</html>
`;
const main=fs.readFileSync('src/main.html','utf8'), js=fs.readFileSync('src/data.js','utf8')+fs.readFileSync('src/qr.js','utf8')+fs.readFileSync('src/kit.js','utf8')+fs.readFileSync('src/app.js','utf8').replace('class Component',()=>fs.readFileSync('src/more.js','utf8')+fs.readFileSync('src/newtab.js','utf8')+fs.readFileSync('src/results.js','utf8')+fs.readFileSync('src/ai.js','utf8')+fs.readFileSync('src/extra.js','utf8')+fs.readFileSync('src/v1.js','utf8')+fs.readFileSync('src/onboard.js','utf8')+fs.readFileSync('src/xtras.js','utf8')+'\nclass Component');
const B=(await import('./boards.mjs')).default;
const out='design-files';fs.mkdirSync(out,{recursive:true});
const idx={v:3,createdOnFiles:{v:1,at:'2026-12-27T18:07:25Z'},title:'Orbverse browser',launch:{view:'canvas',page:'window'},pages:B.pages,boards:{},order:[],notes:B.notes,designSystems:[]};
for(const b of B.boards){
 let h;
 if(b.start!==undefined) h=page(b.title,main,`const START = ${JSON.stringify(b.start)};\nconst THEME = '${b.theme||'dark'}';\nconst WIDTH = ${b.w};\n`+js,{theme:{editor:'enum',options:['dark','light','system'],default:b.theme||'dark'},tabsOnSide:{editor:'boolean',default:false},$preview:{width:b.w,height:b.h}});
 else h=page(b.title,fs.readFileSync(`src/${b.src}`,'utf8'),'class Component extends DCLogic {\n  renderVals() { return {}; }\n}\n',{$preview:{width:b.w,height:b.h}});
 fs.writeFileSync(`${out}/${b.file}`,h);
 idx.boards[b.file]={x:b.x,y:b.y,w:b.w,h:b.h,title:b.title,page:b.page,...(b.start!==undefined?{expand:'fill',is_interactive:true}:{})};idx.order.push(b.file);
}
fs.writeFileSync(`${out}/canvas.json`,JSON.stringify(idx,null,1));
