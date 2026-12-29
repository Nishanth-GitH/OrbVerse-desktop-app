// Draws a PNG of each new screen from Orbverse.html. Usage: node shoot.mjs [name ...]
import {createRequire} from 'module';import path from 'path';import fs from 'fs';
const require=createRequire(import.meta.url);
let pw;try{pw=require('playwright')}catch(e){pw=require('/opt/node22/lib/node_modules/playwright')}
const N=(await import('./boards-new.mjs')).default;
const html=path.resolve('../Orbverse.html'),out=path.resolve('../pictures-new');fs.mkdirSync(out,{recursive:true});
const want=process.argv.slice(2);// Headless Chromium hides scrollbars by default; the overlay scrollbars (DESIGN §13) should show.
const b=await pw.chromium.launch({ignoreDefaultArgs:['--hide-scrollbars']});
for(const x of N){const name=x.file.replace('.dc.html','');if(want.length&&!want.includes(name))continue;
 const p=await b.newPage({viewport:{width:x.w,height:x.h},deviceScaleFactor:x.scale||1});
 await p.goto('file://'+html+'#'+name);await p.evaluate(()=>document.fonts.ready);await p.waitForTimeout(x.wait||400);
 if(x.hover)await p.hover(x.hover);else if(x.mouse)await p.mouse.move(...x.mouse);else await p.mouse.move(x.w-40,x.h-40);
 if(x.act)await p.evaluate(x.act);
 await p.waitForTimeout(300);await p.screenshot({path:`${out}/${name}.png`});await p.close();}
await b.close();console.log('done');
