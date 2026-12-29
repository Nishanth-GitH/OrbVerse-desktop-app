// Draws the mock-ups for docs/FEATURES-EXTRAS-PLAN.md (command bar, split
// view, reading mode, screenshot tool) into ../pictures-new/Plan_*.png.
// Plain HTML with the design tokens of src/style.css, Geist and Lucide.
// Usage: node plan-extras.mjs [name ...]   (Playwright, 1200 x 760, scale 2)
import {createRequire} from 'module';
import path from 'path';
import fs from 'fs';
import os from 'os';

const require = createRequire(import.meta.url);
let pw;
for (const p of ['playwright', '/opt/node-tools/node_modules/playwright',
                 '/opt/node22/lib/node_modules/playwright']) {
  try { pw = require(p); break; } catch (e) {}
}
// node_modules: here, or the main checkout's when run from a git worktree.
const NM = [path.resolve('node_modules'),
            path.resolve('../../../../../design/source/node_modules')]
               .find(d => fs.existsSync(path.join(d, 'lucide-static')));
if (!NM) throw new Error('npm install first (lucide-static, @fontsource/*)');

const icon = (name, size = 16, extra = '') => {
  const svg = fs.readFileSync(path.join(NM, 'lucide-static/icons', name + '.svg'), 'utf8');
  return svg.replace(/<!--[\s\S]*?-->/g, '')
      .replace(/width="24"/, `width="${size}"`).replace(/height="24"/, `height="${size}"`)
      .replace(/stroke-width="2"/, 'stroke-width="1.5"')
      .replace('<svg', `<svg style="flex:none;display:block${extra}"`);
};
const font = (pkg, file) => 'file://' + path.join(NM, '@fontsource', pkg, 'files', file);

const css = `
@font-face{font-family:Geist;font-weight:400;src:url(${font('geist', 'geist-latin-400-normal.woff2')})}
@font-face{font-family:Geist;font-weight:500;src:url(${font('geist', 'geist-latin-500-normal.woff2')})}
@font-face{font-family:Geist;font-weight:600;src:url(${font('geist', 'geist-latin-600-normal.woff2')})}
@font-face{font-family:'Geist Mono';font-weight:400;src:url(${font('geist-mono', 'geist-mono-latin-400-normal.woff2')})}
@font-face{font-family:Newsreader;font-weight:400;src:url(${font('newsreader', 'newsreader-latin-400-normal.woff2')})}
[data-theme=dark]{--base:#191919;--fill:#272727;--pop:#242424;--sel:#323232;--ink:#F2F2F2;--dim:#A0A0A0;--off:#6B6B6B;--caution:#F5A524;--live:#FF7A70;--edge:0 12px 48px rgba(0,0,0,.55);--page:#161616;--pageink:#E9E6E1;--scrim:rgba(0,0,0,.45)}
[data-theme=light]{--base:#F7F7F7;--fill:#E9E9E9;--pop:#FFFFFF;--sel:#EFEFEF;--ink:#171717;--dim:#5E5E5E;--off:#8A8A8A;--caution:#9A4D00;--live:#C8281E;--edge:0 12px 48px rgba(0,0,0,.16);--page:#FBFAF7;--pageink:#1E1E1E;--scrim:rgba(0,0,0,.16)}
*{box-sizing:border-box}
body{margin:0;width:1200px;height:760px;overflow:hidden;background:var(--base);color:var(--ink);font:13px/20px Geist,sans-serif;-webkit-font-smoothing:antialiased}
.row{display:flex;align-items:center}
.dim{color:var(--dim)}
.mono{font-family:'Geist Mono',monospace;font-size:12px}
.menu{background:var(--pop);border-radius:18px;padding:8px;box-shadow:var(--edge)}
.mi{height:32px;padding:0 12px;border-radius:10px;display:flex;align-items:center;gap:12px}
.mi .ic{color:var(--dim);display:flex}
.btn{height:32px;padding:0 14px;border-radius:16px;background:var(--sel);display:inline-flex;align-items:center;gap:8px}
.btn.main{background:var(--ink);color:var(--base)}
.ib{width:32px;height:32px;border-radius:16px;display:flex;align-items:center;justify-content:center;color:var(--dim)}
.label{font-size:12px;line-height:16px;font-weight:500;color:var(--dim);padding:10px 12px 4px}
.art h1{font:400 52px/62px Newsreader,serif;margin:0 0 28px;color:var(--pageink)}
.art p{font:400 20px/33px Newsreader,serif;margin:0 0 22px;color:var(--pageink)}
`;

const TABS = [
  {ic: 'waves', t: 'How a harbour keeps time', host: 'tidelines.example'},
  {ic: 'amphora', t: 'Stoneware, made to order', host: 'kiln.example'},
  {ic: 'radio', t: 'The night programme', host: 'longwave.example'},
  {ic: 'map', t: 'Survey sheets, 1890', host: 'oldmaps.example'},
];

// Tab row (40) + address row (44): the Orbverse 1 frame (V1_Main.png).
function frame({active = 0, split = null, domain = 'tidelines.example', shield = '14',
                tabs = TABS} = {}) {
  const tab = (x, i, on, w = 196) => `
    <div class="row" style="flex:none;width:${w}px;height:32px;border-radius:12px;
         background:${on ? 'var(--fill)' : 'transparent'};color:${on ? 'var(--ink)' : 'var(--dim)'};padding:0 6px 0 10px;gap:8px">
      ${icon(x.ic, 16)}<span style="flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${x.t}</span>
      ${on ? `<span class="row" style="width:24px;height:24px;justify-content:center">${icon('x', 14)}</span>` : ''}
    </div>`;
  let strip = '';
  tabs.forEach((x, i) => {
    if (split && i === split[1]) return;
    if (split && i === split[0]) {
      // A split pair: one fill pill, two halves, 2 px apart (no line).
      const a = tabs[split[0]], b = tabs[split[1]];
      strip += `<div class="row" style="flex:none;gap:2px;border-radius:12px;background:var(--fill);padding:0">
        <div class="row" style="width:168px;height:32px;padding:0 10px;gap:8px;border-radius:12px;color:var(--ink);background:color-mix(in srgb,var(--sel) 70%,var(--fill))">${icon(a.ic, 16)}<span style="flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${a.t}</span>${icon('columns-2', 14, ';color:var(--dim)')}</div>
        <div class="row" style="width:168px;height:32px;padding:0 10px;gap:8px;color:var(--dim)">${icon(b.ic, 16)}<span style="flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${b.t}</span></div>
      </div>`;
      return;
    }
    strip += tab(x, i, i === active && !split);
  });
  return `
  <div class="row" style="height:40px;padding-left:8px;gap:4px">
    ${strip}
    <div class="ib" style="margin-left:4px">${icon('plus', 16)}</div>
    <div style="flex:1"></div>
    ${['minus', 'maximize', 'x'].map(n => `<div class="row dim" style="width:46px;height:40px;justify-content:center">${icon(n, 14)}</div>`).join('')}
  </div>
  <div class="row" style="height:44px;padding:0 8px 6px;gap:8px">
    <div class="ib">${icon('arrow-left', 16)}</div>
    <div class="ib" style="opacity:.4">${icon('arrow-right', 16)}</div>
    <div class="row" style="flex:1;height:36px;border-radius:18px;background:var(--fill);padding:0 5px 0 12px">
      <div style="flex:1"></div>
      <div class="row" style="gap:6px"><span class="dim row">${icon('lock', 14)}</span><span>${domain}</span></div>
      <div style="flex:1"></div>
      <div class="row dim" style="gap:4px;padding:0 8px;font-size:12px">${icon('shield', 14)}${shield}</div>
      <div class="row dim" style="width:26px;height:26px;justify-content:center">${icon('rotate-cw', 14)}</div>
    </div>
    <div class="ib">${icon('ellipsis', 16)}</div>
  </div>`;
}

const article = (w = 640, pad = 280) => `
  <div class="art" style="position:absolute;left:0;right:0;top:84px;bottom:0;background:var(--page);padding:72px ${pad}px 0;overflow:hidden">
    <div style="max-width:${w}px">
    <h1>How a harbour keeps time</h1>
    <p>Every harbour runs on two clocks. One hangs in the station. The other is the water, and it loses about fifty minutes a day.</p>
    <p>The reason is the moon. The earth turns once in twenty-four hours, but the moon has moved on by then, so the same quay needs another fifty minutes to catch up with it.</p>
    <p>Twice a month the sun and moon pull along one line. Those are spring tides: the highest highs, the lowest lows.</p>
    </div>
  </div>`;

const page = (theme, body) => `<!doctype html><html><head><meta charset="utf-8"><style>${css}</style></head>
  <body data-theme="${theme}"><div style="position:relative;width:1200px;height:760px">${body}</div></body></html>`;

// ---- 1. Command bar -------------------------------------------------------
function commandBar(theme, typing) {
  const row = (ic, title, meta, opts = {}) => `
    <div class="mi" style="height:36px;${opts.on ? 'background:var(--sel)' : ''}">
      <span class="ic">${icon(ic, 16)}</span>
      <span style="flex:none;max-width:330px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${title}</span>
      <span class="dim" style="flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">${meta || ''}</span>
      ${opts.keys ? `<span class="dim mono">${opts.keys}</span>` : ''}
      ${opts.on ? `<span class="row dim" style="gap:6px">${opts.verb || 'Open'}${icon('corner-down-left', 14)}</span>` : ''}
    </div>`;
  const b = (s) => `<span style="font-weight:600">${s}</span>`;
  const list = typing ? `
      <div class="label">Actions</div>
      ${row('trash-2', `${b('Clear')} browsing data`, '', {on: true, verb: 'Run', keys: 'Ctrl Shift Del'})}
      ${row('eraser', `${b('Clear')} this site’s data and reload`, 'tidelines.example')}
            <div class="label">Settings</div>
      ${row('settings', 'Delete data when Orbverse closes', 'Privacy and security')}
      ${row('settings', `${b('Clear')} browsing data`, 'Privacy and security')}
      <div class="label">History</div>
      ${row('history', `${b('Clear')}water ferry times`, 'ferry.example')}
      <div class="label">Bookmarks</div>
      ${row('bookmark', `${b('Clear')} glaze recipes`, 'kiln.example')}` : `
      <div class="label">Recent</div>
      ${row('shield-off', 'Turn protections off for this site', 'tidelines.example', {on: true, verb: 'Run', keys: 'Alt Shift S'})}
      ${row('layers', 'New workspace', '', {})}
      <div class="label">Open tabs</div>
      ${row('amphora', 'Stoneware, made to order', 'kiln.example', {})}
      ${row('radio', 'The night programme', 'longwave.example', {})}
      ${row('map', 'Survey sheets, 1890', 'oldmaps.example', {})}
      <div class="label">Actions</div>
      ${row('columns-2', 'Open split view', '', {keys: 'Alt Shift N'})}
      ${row('book-open', 'Reading mode', '', {keys: 'Alt Shift R'})}
      ${row('camera', 'Take a screenshot', '', {keys: 'Ctrl Shift S'})}`;
  return page(theme, `${frame()}${article()}
    <div role="dialog" aria-label="Command bar" class="menu" style="position:absolute;left:300px;top:92px;width:600px;padding:8px">
      <div class="row" style="height:44px;border-radius:22px;background:var(--sel);padding:0 16px;gap:12px">
        <span class="dim row">${icon('search', 16)}</span>
        <span style="flex:1;font-size:15px;line-height:23px">${typing ? 'clear<span style="display:inline-block;width:1.5px;height:18px;background:var(--ink);vertical-align:-3px;margin-left:1px"></span>' : '<span class="dim">Search tabs, history, bookmarks, settings and actions</span>'}</span>
        <span class="dim mono">Ctrl K</span>
      </div>
      <div style="padding-top:2px">${list}</div>
      <div class="row dim" style="height:32px;padding:0 12px;gap:16px;font-size:12px;margin-top:4px">
        <span class="row" style="gap:6px">${icon('arrow-up-down', 14)}Move</span>
        <span class="row" style="gap:6px">${icon('corner-down-left', 14)}Open</span>
        <span class="row" style="gap:6px"><span class="mono">&gt;</span>Actions only</span>
        <span style="flex:1"></span><span class="row" style="gap:6px"><span class="mono">Esc</span>Close</span>
      </div>
    </div>`);
}

// ---- 2. Split view --------------------------------------------------------
function splitView(theme) {
  const leftW = 596;
  return page(theme, `${frame({split: [0, 1]})}
    <div style="position:absolute;left:0;top:84px;width:${leftW}px;bottom:0;background:var(--page);border-top-right-radius:12px;overflow:hidden" class="art">
      <div style="padding:64px 40px 0 36px">
        <h1 style="font-size:46px;line-height:54px">How a harbour keeps time</h1>
        <p>Every harbour runs on two clocks. One hangs in the station. The other is the water, and it loses about fifty minutes a day.</p>
        <p>The reason is the moon. The earth turns once in twenty-four hours, but the moon has moved on by then.</p>
      </div>
    </div>
    <!-- divider: 8 px gap, handle shown on hover / focus -->
    <div style="position:absolute;left:${leftW + 2}px;top:${84 + 300}px;width:4px;height:32px;border-radius:2px;background:var(--dim)"></div>
    <div style="position:absolute;left:${leftW + 8}px;top:84px;right:0;bottom:0;background:#E4E9EA;border-top-left-radius:12px;overflow:hidden">
      <div style="padding:64px 56px;color:#1E2526">
        <div style="font:500 40px/46px Geist">Stoneware, made to order</div>
        <svg width="150" height="190" viewBox="0 0 150 190" style="display:block;margin:70px 0 0 190px"><path d="M104 70c34-4 40 52 2 62" stroke="#5F6E73" stroke-width="12" fill="none" stroke-linecap="round"/><rect x="42" y="8" width="52" height="40" rx="4" fill="#2E4650"/><ellipse cx="68" cy="118" rx="52" ry="66" fill="#5F6E73"/><path d="M16 110c0-36 18-62 26-64h52c8 2 26 28 26 64-30-10-74 8-104 0z" fill="#2E4650"/></svg>
        <div style="font:500 15px/22px Geist;margin-top:22px">Jug, 1.2 litres</div>
      </div>
      <!-- inactive side: mini bar (favicon, title, menu) -->
      <div class="row" style="position:absolute;right:12px;bottom:12px;height:32px;padding:0 4px 0 12px;gap:8px;border-radius:16px;background:var(--pop);box-shadow:var(--edge);color:var(--ink)">
        ${icon('amphora', 14, ';color:var(--dim)')}<span>kiln.example</span>
        <span class="ib" style="width:24px;height:24px;background:var(--sel)">${icon('ellipsis', 14)}</span>
      </div>
      <div class="menu" style="position:absolute;right:12px;bottom:52px;width:264px">
        <div class="mi" style="background:var(--sel)"><span class="ic">${icon('arrow-left-right', 16)}</span><span style="flex:1">Swap sides</span></div>
        <div class="mi"><span class="ic">${icon('rows-2', 16)}</span><span style="flex:1">Stack top and bottom</span></div>
        <div class="mi"><span class="ic">${icon('fold-horizontal', 16)}</span><span style="flex:1">Equal sizes</span><span class="dim">Double-click</span></div>
        <div style="height:8px"></div>
        <div class="mi"><span class="ic">${icon('app-window', 16)}</span><span style="flex:1">Separate views</span></div>
        <div class="mi"><span class="ic">${icon('x', 16)}</span><span style="flex:1">Close this side</span></div>
      </div>
    </div>`);
}

// ---- 3. Reading mode (full tab, Chromium's immersive presentation) --------
function reading(theme, menu) {
  const tb = (ic, lbl, on) => `<span class="ib" aria-label="${lbl}" style="${on ? 'background:var(--sel);color:var(--ink)' : ''}">${icon(ic, 16)}</span>`;
  return page(theme, `${frame()}
    <div style="position:absolute;left:0;right:0;top:84px;bottom:0;background:var(--base)">
      <div class="row" style="height:48px;padding:0 12px 0 20px;gap:4px">
        <span class="row dim" style="gap:8px">${icon('book-open', 16)}Reading mode</span>
        <div style="flex:1"></div>
        <span class="btn" style="background:transparent;color:var(--dim);padding:0 10px">Geist${icon('chevron-down', 14)}</span>
        ${tb('a-arrow-down', 'Smaller text')}${tb('a-arrow-up', 'Larger text')}
        ${tb('type', 'Text and colours', menu)}${tb('audio-lines', 'Read aloud')}
        <span style="width:8px"></span>
        ${tb('panel-right', 'Show in side panel')}${tb('x', 'Close reading mode')}
      </div>
      <div style="width:648px;margin:44px auto 0">
        <div style="font:500 36px/44px Geist;margin-bottom:6px">How a harbour keeps time</div>
        <div class="dim" style="margin-bottom:28px">tidelines.example · 4 min read</div>
        <p style="font:400 17px/29px Geist;margin:0 0 18px">Every harbour runs on two clocks. One hangs in the station. The other is the water, and it loses about fifty minutes a day.</p>
        <p style="font:400 17px/29px Geist;margin:0 0 18px">The reason is the moon. The earth turns once in twenty-four hours, but the moon has moved on by then, so the same quay needs another fifty minutes to catch up with it. High water today at noon means high water tomorrow at ten to one.</p>
        <p style="font:400 17px/29px Geist;margin:0 0 18px">Twice a month the sun and moon pull along one line. Those are spring tides: the highest highs, the lowest lows, and the days when a boat can sit on the mud where it floated the week before.</p>
        <p style="font:400 17px/29px Geist;margin:0">Pilots once kept a single number for each port, called its establishment. It was the wait between the moon passing overhead and the tide arriving at the wall.</p>
      </div>
      ${menu ? `
      <div class="menu" role="dialog" aria-label="Reading settings" style="position:absolute;right:60px;top:44px;width:280px;padding:8px">
        <div class="label" style="padding-top:6px">Colours</div>
        <div class="mi" style="background:var(--sel)"><span class="ic">${icon('sun-moon', 16)}</span><span style="flex:1">Match Orbverse</span>${icon('check', 16)}</div>
        <div class="mi"><span class="ic">${icon('sun', 16)}</span><span style="flex:1">Light</span></div>
        <div class="mi"><span class="ic">${icon('moon', 16)}</span><span style="flex:1">Dark</span></div>
        <div style="height:8px"></div>
        <div class="label" style="padding-top:0">Text size</div>
        <div class="row" style="height:36px;padding:0 12px;gap:12px">
          <span class="dim" style="font-size:12px">A</span>
          <div style="flex:1;height:4px;border-radius:2px;background:var(--off);position:relative">
            <div style="position:absolute;left:0;top:0;bottom:0;width:45%;border-radius:2px;background:var(--ink)"></div>
            <div style="position:absolute;left:calc(45% - 8px);top:-6px;width:16px;height:16px;border-radius:8px;background:var(--ink)"></div>
          </div>
          <span class="dim" style="font-size:17px">A</span>
        </div>
        <div class="label" style="padding-top:4px">Line spacing</div>
        <div class="row" style="margin:2px 12px 6px;height:32px;border-radius:16px;background:var(--sel);padding:2px">
          <span class="row" style="flex:1;justify-content:center;height:28px;border-radius:14px">Tight</span>
          <span class="row" style="flex:1;justify-content:center;height:28px;border-radius:14px;background:var(--fill)">Normal</span>
          <span class="row" style="flex:1;justify-content:center;height:28px;border-radius:14px">Loose</span>
        </div>
        <div style="height:4px"></div>
        <div class="mi"><span class="ic">${icon('image', 16)}</span><span style="flex:1">Show images</span>
          <span class="row" style="width:36px;height:22px;border-radius:11px;background:var(--ink);padding:3px;justify-content:flex-end"><span style="width:16px;height:16px;border-radius:8px;background:var(--base)"></span></span></div>
        <div class="mi"><span class="ic">${icon('link', 16)}</span><span style="flex:1">Show links</span>
          <span class="row" style="width:36px;height:22px;border-radius:11px;background:var(--off);padding:3px"><span style="width:16px;height:16px;border-radius:8px;background:var(--pop)"></span></span></div>
      </div>` : ''}
    </div>`);
}

// ---- 4. Screenshot tool ---------------------------------------------------
function screenshot(theme, done) {
  const sel = {x: 262, y: 236, w: 676, h: 300};
  const seg = (ic, lbl, on) => `<span class="row" style="height:32px;padding:0 12px;gap:8px;border-radius:16px;${on ? 'background:var(--sel);color:var(--ink)' : 'color:var(--dim)'}">${icon(ic, 16)}${lbl}</span>`;
  const capture = done ? '' : `
    <!-- scrim on the page only, clear selection -->
    <svg width="1200" height="676" style="position:absolute;left:0;top:84px">
      <defs><mask id="m"><rect width="1200" height="676" fill="#fff"/><rect x="${sel.x}" y="${sel.y - 84}" width="${sel.w}" height="${sel.h}" rx="4" fill="#000"/></mask></defs>
      <rect width="1200" height="676" fill="var(--scrim)" mask="url(#m)" style="fill:rgba(0,0,0,.45)"/>
      <rect x="${sel.x}" y="${sel.y - 84}" width="${sel.w}" height="${sel.h}" rx="4" fill="none" stroke="#F2F2F2" stroke-width="1.5"/>
      ${[[0, 0], [1, 0], [0, 1], [1, 1]].map(([a, c]) => `<circle cx="${sel.x + a * sel.w}" cy="${sel.y - 84 + c * sel.h}" r="5" fill="#F2F2F2"/>`).join('')}
    </svg>
    <div class="mono row" style="position:absolute;left:${sel.x + sel.w - 96}px;top:${sel.y + sel.h + 10}px;height:24px;padding:0 10px;border-radius:12px;background:var(--pop);color:var(--ink)">676 × 300</div>
    <div class="row menu" style="position:absolute;left:50%;transform:translateX(-50%);top:100px;padding:4px;gap:2px;border-radius:20px">
      ${seg('square-dashed-mouse-pointer', 'Selection', true)}${seg('app-window', 'Visible area')}${seg('scroll-text', 'Full page')}
      <span style="width:1px"></span>
      <span class="ib" aria-label="Cancel (Esc)" style="width:32px;margin-left:4px">${icon('x', 16)}</span>
    </div>`;
  const card = !done ? '' : `
    <div class="menu" role="dialog" aria-label="Screenshot" style="position:absolute;right:8px;top:82px;width:340px;padding:18px;display:flex;flex-direction:column;gap:14px">
      <div class="row" style="gap:8px"><span style="font-weight:500;flex:1">Screenshot</span><span class="dim mono">1200 × 4180</span>
        <span class="ib" style="width:28px;height:28px;margin-right:-6px">${icon('x', 14)}</span></div>
      <div style="height:180px;border-radius:12px;overflow:hidden;background:var(--page);position:relative">
        <div style="transform:scale(.27);transform-origin:0 0;width:1200px;padding:60px 280px" class="art">
          <h1>How a harbour keeps time</h1>
          <p>Every harbour runs on two clocks. One hangs in the station. The other is the water, and it loses about fifty minutes a day.</p>
          <p>The reason is the moon. The earth turns once in twenty-four hours, but the moon has moved on by then.</p>
          <p>Twice a month the sun and moon pull along one line. Those are spring tides.</p>
        </div>
      </div>
      <div class="dim" style="margin-top:-4px">Full page · tidelines.example</div>
      <div class="row" style="gap:8px;justify-content:flex-end">
        <span class="btn">${icon('download', 16)}Save</span>
        <span class="btn main">${icon('copy', 16)}Copy</span>
      </div>
    </div>
    <div role="status" class="row" style="position:absolute;left:50%;transform:translateX(-50%);bottom:16px;height:40px;padding:0 18px;gap:10px;border-radius:20px;background:var(--pop);box-shadow:var(--edge)">
      ${icon('check', 16, ';color:var(--dim)')}<span>Saved to Downloads</span></div>`;
  return page(theme, `${frame()}${article()}${capture}${card}`);
}

const SCREENS = {
  Plan_CommandBar: () => commandBar('dark', true),
  Plan_CommandBarEmptyLight: () => commandBar('light', false),
  Plan_SplitView: () => splitView('dark'),
  Plan_ReadingMode: () => reading('dark', true),
  Plan_ReadingModeLight: () => reading('light', false),
  Plan_ScreenshotSelect: () => screenshot('dark', false),
  Plan_ScreenshotDone: () => screenshot('dark', true),
};

const out = path.resolve('../pictures-new');
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'orb-plan-'));
const want = process.argv.slice(2);
const b = await pw.chromium.launch();
for (const [name, make] of Object.entries(SCREENS)) {
  if (want.length && !want.includes(name)) continue;
  const file = path.join(tmp, name + '.html');
  fs.writeFileSync(file, make());
  const p = await b.newPage({viewport: {width: 1200, height: 760}, deviceScaleFactor: 2});
  await p.goto('file://' + file);
  await p.evaluate(() => document.fonts.ready);
  await p.waitForTimeout(200);
  await p.screenshot({path: path.join(out, name + '.png')});
  await p.close();
}
await b.close();
fs.rmSync(tmp, {recursive: true, force: true});
console.log('done');
