// Makes one HTML file that opens in any browser, with React, the fonts and every screen inside it.
import fs from 'fs';import {parseDocument} from 'htmlparser2';import {expand} from './build.mjs';import B from './boards.mjs';import N from './boards-new.mjs';B.boards.push(...N);B.boards.forEach((b)=>{if(/^Results/.test(b.file))b.title='Future (Orbverse Search v2, not in v1): '+b.title;});
const [,,reactDir,out]=process.argv;
const REN={class:'className',for:'htmlFor',autocomplete:'autoComplete',spellcheck:'spellCheck',tabindex:'tabIndex',colspan:'colSpan',rowspan:'rowSpan'};
const name=k=>REN[k]||(/^(aria|data)-/.test(k)?k:k.replace(/-(\w)/g,(_,c)=>c.toUpperCase()));
const node=n=>{
 if(n.type==='text')return n.data.trim()||!/\n/.test(n.data)&&n.data?n.data.replace(/\s+/g,' '):null;
 if(n.type!=='tag')return null;
 const kids=n.children.map(node).filter(x=>x!==null),a=n.attribs;
 if(n.name==='sc-if')return ['?',a.value.replace(/[{}\s]/g,''),kids];
 if(n.name==='sc-for')return ['*',a.list.replace(/[{}\s]/g,''),a.as,kids];
 const p={};for(const k in a){if(k==='style')p.style=a[k].split(/;(?![^(]*\))/).filter(x=>x.trim()).map(d=>{const i=d.indexOf(':'),q=d.slice(0,i).trim();return[q.startsWith('--')?q:q.replace(/-(\w)/g,(_,c)=>c.toUpperCase()),d.slice(i+1).trim()]});else p[name(k)]=a[k]}
 return [n.name,p,kids]};
const tree=h=>parseDocument(expand(h).trim(),{lowerCaseTags:false,lowerCaseAttributeNames:false,decodeEntities:true}).children.map(node).filter(x=>x!==null&&typeof x!=='string');
const rd=f=>fs.readFileSync('src/'+f,'utf8');
const T={app:tree(rd('main.html'))};const S={};
for(const b of B.boards){const k=b.file.replace('.dc.html','');if(b.src)T[k]=tree(rd(b.src));S[k]={title:b.title,theme:b.theme||'dark',w:b.w,start:b.start,page:b.src?k:'app'}}
const font=(f,p,w)=>`@font-face{font-family:'${f}';font-weight:${w};font-display:swap;src:url(data:font/woff2;base64,${fs.readFileSync(`node_modules/@fontsource/${p}/files/${p}-latin-${w}-normal.woff2`).toString('base64')}) format('woff2')}`;
const fonts=[font('Geist','geist',400),font('Geist','geist',500),font('Geist','geist',600),font('Geist Mono','geist-mono',400),font('Newsreader','newsreader',400)].join('\n');
const safe=s=>s.replace(/<\/script/gi,'<\\/script');
const js=rd('data.js')+rd('qr.js')+rd('kit.js')+rd('app.js').replace('class Component',()=>rd('more.js')+rd('newtab.js')+rd('results.js')+rd('ai.js')+rd('extra.js')+rd('v1.js')+rd('onboard.js')+rd('xtras.js')+'\nclass Component');
const run=`
const h=React.createElement;
class DCLogic{constructor(p){this.props=p||{};this.state={}}setState(o,f){this.state={...this.state,...(typeof o==='function'?o(this.state):o)};if(this.host)this.host.setState(x=>({n:x.n+1}),f)}componentDidMount(){}componentWillUnmount(){}renderVals(){return{}}}
const make=(START,THEME,WIDTH)=>{${js}
return Component};
const get=(p,s)=>{if(p==='true')return true;if(p==='false')return false;let v=s;for(const k of p.split('.')){if(v==null)return undefined;v=v[k]}return v};
const val=(t,s)=>{const m=t.match(/^\\{\\{([^}]*)\\}\\}$/);if(m)return get(m[1].trim(),s);return t.replace(/\\{\\{([^}]*)\\}\\}/g,(_,p)=>{const v=get(p.trim(),s);return v==null?'':v})};
const draw=(n,s,k)=>{
 if(typeof n==='string')return val(n,s);
 if(n[0]==='?')return get(n[1],s)?h(React.Fragment,{key:k},...n[2].map((c,i)=>draw(c,s,i))):null;
 if(n[0]==='*')return (get(n[1],s)||[]).map((it,i)=>h(React.Fragment,{key:k+'.'+i},...n[3].map((c,j)=>draw(c,{...s,[n[2]]:it,$index:i},j))));
 const p={key:k};for(const a in n[1]){if(a==='style'){p.style={};n[1].style.forEach(([q,v])=>{p.style[q]=val(v,s)})}else p[a]=val(n[1][a],s)}
 return h(n[0],p,...n[2].map((c,i)=>draw(c,s,i)))};
class Host extends React.Component{
 constructor(p){super(p);this.state={n:0};const b=SCREENS[p.name];if(b.page==='app'){const C=make(b.start,b.theme,b.w);this.logic=new C({});this.logic.host=this}}
 componentDidMount(){if(this.logic)this.logic.componentDidMount()}
 componentWillUnmount(){if(this.logic){this.logic.componentWillUnmount();this.logic.host=null}}
 render(){const b=SCREENS[this.props.name],v=this.logic?this.logic.renderVals():{};return TREES[b.page].map((n,i)=>draw(n,v,i))}}
const root=ReactDOM.createRoot(document.getElementById('root'));
const show=()=>{const k=decodeURIComponent(location.hash.slice(1)),name=SCREENS[k]?k:'Main';document.title=SCREENS[name].title;document.body.style.background=name==='Main'?'':'#191919';root.render(h(Host,{key:name,name}))};
addEventListener('hashchange',show);show();`;
fs.writeFileSync(out,`<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Orbverse</title>
<style>
${fonts}
${rd('style.css')}</style>
</head>
<body>
<div id="root"></div>
<script>${safe(fs.readFileSync(reactDir+'/react/umd/react.production.min.js','utf8'))}</script>
<script>${safe(fs.readFileSync(reactDir+'/react-dom/umd/react-dom.production.min.js','utf8'))}</script>
<script>const SCREENS=${safe(JSON.stringify(S))};
const TREES=${safe(JSON.stringify(T))};</script>
<script>${safe(run)}</script>
</body>
</html>
`);console.log(out,fs.statSync(out).size);
