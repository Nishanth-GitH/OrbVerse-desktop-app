// ---- Extras merged 2026-12-29 (docs/DESIGN.md §11, "Prototype update 2026-12-29, extras"). ----
// Command bar (extras/0001), split view (0020, 0021), reading mode (0022-0024), screenshot tool (0040, 0041),
// auto picture-in-picture (0042), forgotten sites (0043), the Alt+Shift+S toast (0044), private new tab
// suggestions (0045), shortcut tile hue by site (0046), speed report startup history (0047) and thin overlay
// scrollbars (ui/0025-0027). Loads after onboard.js. Templates: src/xtras.html (overlays in the page area)
// and src/reader.html (the reading view inside a pane). Wording comes from the grdp files named in that section.

ICONS.push('rotate-ccw', 'x', 'copy', 'pin', 'pin-off', 'volume-x', 'volume-2', 'eraser', 'sun', 'sun-moon', 'columns-2', 'rows-2', 'scroll-text', 'square-dashed-mouse-pointer', 'zoom-out', 'maximize', 'panel-left', 'arrow-left-right', 'fold-horizontal', 'image');

// Shortcut tiles: the tint follows the site (FNV-1a 32 of the domain, mod 8, plus 1), so it stays when tiles move.
// The code hashes the registrable domain; the sample hosts stand in for real ones. No domain: grey.
const XHUE = ['Gray', 'Blue', 'Orange', 'Cyan', 'Pink', 'Green', 'Purple', 'Yellow', 'Red'];
function tileHue(c) {
  const host = ((c && c.id && SITES[c.id] && SITES[c.id].host) || (c && c.host) || '').toLowerCase().replace(/^www\./, '').split('/')[0];
  if (!host || /^[\d.]+$/.test(host) || host.indexOf('.') < 0) return 'Gray';
  let h = 2166136261;
  for (let i = 0; i < host.length; i++) { h ^= host.charCodeAt(i); h = Math.imul(h, 16777619) >>> 0; }
  return XHUE[(h % 8) + 1];
}

// Settings, Appearance: auto picture-in-picture (extras/0042), after "Preview links with Alt+click". Off by default.
Object.assign(DEFAULTS, { autopip: false });
SETTINGS.appearance[1][0].rows.push(T('Pop out playing videos when you switch tabs', 'autopip', 'A video with sound keeps playing in a small window. Video calls ask first.'));

// Settings, Privacy: "Sites forgotten when closed" under "Delete when Orbverse closes" (extras/0043).
SETTINGS.privacy[1][3].rows.push({ kind: 'go', t: 'Sites forgotten when closed', v: '', to: null, d: 'Their cookies and site data are deleted when you close their last tab', fg: true });

// Speed report: "Last 10 starts" in the Startup card (extras/0047). Example numbers, newest last.
const STARTS = [702, 655, 612, 688, 640, 598, 630, 645, 590, 410];
const XSPEED = Object.getOwnPropertyDescriptor(PAGES['speed-report'], 'sections').get;
Object.defineProperty(PAGES['speed-report'], 'sections', { configurable: true, get() {
  const out = XSPEED.call(this).slice();
  out[0] = Object.assign({}, out[0], { rows: out[0].rows.concat({ kind: 'kv', t: 'Last 10 starts', v: '', chart: true }) });
  return out;
} });

// ---- Command bar ----
const CB_SECT = { privacy: 'Privacy and security', sites: 'Site settings', appearance: 'Appearance', search: 'Search engine', performance: 'Performance', autofill: 'Autofill and passwords', startup: 'On startup', downloads: 'Downloads', languages: 'Languages', accessibility: 'Accessibility', system: 'System', profiles: 'Profiles and workspaces', extensions: 'Extensions', about: 'About Orbverse' };
// A part of the 45-row settings index (command_bar_settings.cc): title, synonyms, section, where it goes.
const CB_SETTINGS = [
  ['Clear browsing data', 'delete history cache', 'privacy', 'clear'], ['Delete data when Orbverse closes', 'clear cookies exit', 'privacy', 'settings/privacy'],
  ['Third-party cookies', 'cookie', 'privacy', 'settings/privacy'], ['Security', 'safe dns https', 'privacy', 'settings/privacy'], ['Ad blocker', 'ads trackers block', 'privacy', 'settings/adblock'],
  ['Your ad blocker rules', 'filters', 'privacy', 'settings/rules'], ['Site settings', 'permissions', 'sites', 'settings/sites'], ['Notifications', 'alerts', 'sites', 'settings/sites'],
  ['Location', 'gps', 'sites', 'settings/sites'], ['Camera', 'webcam', 'sites', 'settings/sites'], ['Microphone', 'mic', 'sites', 'settings/sites'], ['Pop-ups and redirects', 'popup', 'sites', 'settings/sites'],
  ['Protected content', 'drm widevine netflix', 'sites', 'settings/protected'], ['Automatic picture-in-picture', 'pip video', 'sites', 'settings/sites'],
  ['Theme and appearance', 'dark light mode', 'appearance', 'settings/appearance'], ['Window colour', 'tint color', 'appearance', 'settings/colour'], ['New tab page', 'ntp shortcuts', 'appearance', 'settings/newtab'],
  ['Fonts', 'text', 'appearance', 'settings/fonts'], ['Search engine', 'google default', 'search', 'settings/search'], ['Manage search engines and site search', 'keyword', 'search', 'settings/shortcuts'],
  ['Performance', 'memory saver sleep', 'performance', 'settings/performance'], ['Speed report', 'startup', 'performance', 'speed-report'], ['Passwords', 'login', 'autofill', 'passwords'],
  ['Payment methods', 'card', 'autofill', 'settings/cards'], ['Addresses and more', 'address', 'autofill', 'settings/addresses'], ['On startup', 'restore', 'startup', 'settings/startup'],
  ['Default browser', 'links', 'startup', 'settings/startup'], ['Download location', 'save folder', 'downloads', 'settings/downloads'], ['Languages', 'spelling', 'languages', 'settings/languages'],
  ['Accessibility', 'captions', 'accessibility', 'settings/accessibility'], ['Live captions', 'subtitles', 'accessibility', 'settings/accessibility'], ['System and proxy', 'gpu', 'system', 'settings/system'],
  ['Reset settings to their defaults', 'restore', 'system', 'settings/system'], ['Profiles', 'person', 'profiles', 'profiles'], ['Workspaces', 'spaces', 'profiles', 'workspaces'], ['Extensions', 'add-ons', 'extensions', 'extensions'],
  ['About Orbverse', 'version update', 'about', 'about']
];
// Pages seen before (stand-ins next to the open sample sites).
const CB_HIST = [{ t: 'Clearwater ferry times', host: 'ferry.example', id: 'ferry' }, { t: 'Spring tide tables, 2027', host: 'tidelines.example', id: 'tide' }];
const CB_MARKS = [{ t: 'Clear glaze recipes', host: 'kiln.example', id: 'kiln' }];
const CB_CAPS = { tabs: 5, actions: 4, settings: 3, history: 4, marks: 3 };
const CB_SUGGEST = ['screenshot', 'split', 'reading'];

// Subsequence: every query character in order, spread over at most three times the query length (command_bar_matcher.cc).
const cbFuzzy = (t, q) => {
  if (q.length < 3) return null;
  const at = []; let from = 0;
  for (const ch of q) { if (ch === ' ') continue; const p = t.indexOf(ch, from); if (p < 0) return null; at.push(p); from = p + 1; }
  return at.length && at[at.length - 1] - at[0] + 1 <= 3 * q.length ? at : null;
};
const cbScore = (text, q) => {
  const t = text.toLowerCase();
  if (!q) return 0;
  if (t.startsWith(q) || t.split(/[^a-z0-9]+/).some((w) => w.startsWith(q))) return 3;
  if (t.includes(q)) return 2;
  return cbFuzzy(t, q) ? 1 : 0;
};
// Matched characters in weight 600, the rest 400.
const cbSegs = (text, q) => {
  if (!q) return [{ t: text, w: '400' }];
  const t = text.toLowerCase(), words = [];
  let at = t.startsWith(q) ? 0 : -1;
  if (at < 0) { const m = t.search(new RegExp('(^|[^a-z0-9])' + q.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'))); if (m >= 0) at = t.indexOf(q, m); }
  if (at < 0) at = t.indexOf(q);
  if (at >= 0) return [{ t: text.slice(0, at), w: '400' }, { t: text.slice(at, at + q.length), w: '600' }, { t: text.slice(at + q.length), w: '400' }].filter((s) => s.t);
  const hits = new Set(cbFuzzy(t, q) || []);
  for (let j = 0; j < text.length; j++) {
    const w = hits.has(j) ? '600' : '400', last = words[words.length - 1];
    if (last && last.w === w) last.t += text[j]; else words.push({ t: text[j], w });
  }
  return words;
};

const XRM = () => typeof matchMedia === 'function' && matchMedia('(prefers-reduced-motion: reduce)').matches;
const X_EXTEND = MORE.extend, X_ONKEY = MORE.onKey, X_MOUNT = MORE.componentDidMount, X_ROW = MORE.row, X_ACT = MORE.act, X_SETSTATE = MORE.setState;
const X_MATCHES = MORE.matches, X_PICK = MORE.pick, X_TOGGLEPROT = MORE.toggleProt, X_CALM = MORE.calm;
const READ_FONTS = [['Geist', 'Geist, Arial, sans-serif'], ['Serif', 'Georgia, serif'], ['Sans', "'Segoe UI Variable', 'Segoe UI', Arial, sans-serif"], ['Mono', "'Cascadia Mono', 'Geist Mono', monospace"]];
const READ_COLS = [['Default', 'sun-moon'], ['Light', 'sun'], ['Dark', 'moon']];
const READ_LINES = [['Standard', 1.7], ['Loose', 1.95], ['Very loose', 2.2]];

Object.assign(MORE, {
  calm(extra) { return Object.assign({ rdMenu: null, splMenu: false }, X_CALM.call(this, extra)); },
  // The old "reading mode" (a restyled page) becomes Chromium's reading mode in a full tab.
  setState(o, f) {
    if (o && typeof o === 'object' && o.plainly === true) { o = Object.assign({}, o); delete o.plainly; this.later(() => this.readToggle(), 0); }
    return X_SETSTATE.call(this, o, f);
  },
  // ---- toasts (Chromium's toast framework: top centre of the page) ----
  xtoast(kind, extra, ms) {
    clearTimeout(this.xtT);
    this.raw({ xt: Object.assign({ kind, n: (this.state.xt ? this.state.xt.n || 0 : 0) + 1 }, extra) });
    this.xtT = setTimeout(() => this.raw({ xt: null }), ms || 4000); this.timers.push(this.xtT);
  },
  // Alt+Shift+S and the command bar's row: flip Protections, reload, then the toast with Undo (extras/0044).
  toggleProtCmd() {
    const h = this.hostNow(); if (!h) return;
    const wasOff = (this.state.protOff || []).includes(h);
    X_TOGGLEPROT.call(this);
    this.xtoast('prot', { host: h, off: !wasOff }, 8000);
  },
  // ---- command bar ----
  cbOpen() {
    if (this.state.cb) return this.cbClose();
    this.cbFrom = typeof document !== 'undefined' ? document.activeElement : null;
    this.raw(Object.assign(this.calm({ cb: { q: '', sel: 0 }, cbOut: false }), { focus: this.state.focus && false }));
  },
  cbClose(then) {
    const back = this.cbFrom;
    const done = () => { this.raw({ cb: null, cbOut: false }); if (back && back.focus && document.contains(back)) back.focus({ preventScroll: true }); else if (this.root) this.root.focus({ preventScroll: true }); if (then) then(); };
    if (XRM() || !this.state.cb) return done();
    this.raw({ cbOut: true }); this.timers.push(setTimeout(done, 120));
    return undefined;
  },
  cbActions() {
    const st = this.state, w = this.win(), c = this.cur(), id = this.at(c), priv = st.win === 'priv', h = this.hostNow(), sp = !!(st.split && w.tabs.some((t) => t.k === st.split));
    const off = h && (st.protOff || []).includes(h), forget = h && (st.forget || []).includes(h), awake = h && (st.awake || []).includes(h), mode = this.mode();
    const i = w.tabs.findIndex((t) => t.k === w.cur);
    const A = (key, t, ic, keys, run, syn, sub) => ({ key, t, ic, keys: keys || '', run, syn: syn || '', sub: sub || '' });
    return [
      A('new_tab', 'New tab', 'plus', 'Ctrl T', () => this.open()), A('new_window', 'New window', 'app-window', 'Ctrl N', () => this.newWindow()),
      A('new_private', 'New private window', 'hat-glasses', 'Ctrl Shift N', () => this.priv(), 'incognito'), A('reopen', 'Reopen closed tab', 'rotate-ccw', 'Ctrl Shift T', () => this.reopen(), 'undo restore'),
      A('close_tab', 'Close this tab', 'x', 'Ctrl W', () => this.shut(w.cur)),
      w.tabs.length > 1 && A('close_others', 'Close other tabs', 'x', '', () => this.keep((t) => t.k === w.cur || t.pin)),
      i < w.tabs.length - 1 && A('close_right', 'Close tabs to the right', 'x', '', () => this.keep((t, j) => w.tabs.indexOf(t) <= i)),
      A('duplicate', 'Duplicate this tab', 'copy', '', () => { const k = 't' + (++this.n); this.put({ tabs: w.tabs.slice(0, i + 1).concat(Object.assign({}, c, { k, pin: false }), w.tabs.slice(i + 1)), cur: k }, this.calm()); }),
      A(c.pin ? 'unpin' : 'pin', c.pin ? 'Unpin this tab' : 'Pin this tab', c.pin ? 'pin-off' : 'pin', '', () => this.change(c.k, { pin: !c.pin })),
      SITES[id] && A(c.mute ? 'unmute' : 'mute', c.mute ? 'Unmute this site' : 'Mute this site', c.mute ? 'volume-2' : 'volume-x', '', () => this.change(c.k, { mute: !c.mute }), 'sound'),
      SITES[id] && A('bookmark', 'Bookmark this tab', 'bookmark', 'Ctrl D', () => this.star(), 'star favourite'),
      A('clear_data', 'Clear browsing data', 'trash-2', 'Ctrl Shift Del', () => this.visit('clear'), 'delete history'),
      h && A('clear_site', 'Clear this site’s data and reload', 'eraser', '', () => { this.raw({ loading: true }); this.settle(); }, 'cookies', h),
      h && !priv && A('protections', off ? 'Turn protections on for this site' : 'Turn protections off for this site', off ? 'shield' : 'shield-off', 'Alt Shift S', () => this.toggleProtCmd(), 'tracker blocker', h),
      h && !priv && A('forget', forget ? 'Stop forgetting this site when I close it' : 'Forget this site when I close it', 'cookie', '', () => this.setState({ forget: forget ? st.forget.filter((x) => x !== h) : (st.forget || []).concat(h) }), 'cookies', h),
      h && !priv && A('awake', awake ? 'Let this site sleep' : 'Keep this site awake', 'moon', '', () => this.setState({ awake: awake ? st.awake.filter((x) => x !== h) : (st.awake || []).concat(h) }), 'sleeping memory', h),
      !priv && A('new_workspace', 'New workspace', 'layers', '', () => this.visit('workspaces')), !priv && A('manage_workspaces', 'Manage workspaces', 'layers', '', () => this.visit('workspaces')),
      !priv && A('next_workspace', 'Next workspace', 'layers', '', () => { const all = ['Home', 'Work', 'Trip'], at = all.indexOf(this.state.wsAt || 'Home'); this.switchWs(all[(at + 1) % 3]); }),
      !sp && A('split', 'Open split view', 'columns-2', 'Alt Shift N', () => this.splitOpen()),
      sp && A('split_swap', 'Split view: swap sides', 'arrow-left-right', '', () => this.splitDo('swap')),
      sp && A('split_separate', 'Split view: separate views', 'app-window', '', () => this.splitDo('separate')),
      sp && A('split_close_other', 'Split view: close other side', 'x', '', () => this.splitDo('close')),
      sp && A('split_focus_other', 'Split view: go to other side', 'columns-2', '', () => this.splitDo('focus')),
      sp && A('split_equal', 'Split view: equal sizes', 'fold-horizontal', '', () => this.splitDo('equal')),
      A('reading', 'Reading mode', 'book-open', 'F9', () => this.readToggle(), 'reader article'),
      A('screenshot', 'Take a screenshot', 'camera', 'Ctrl Shift S', () => this.capOpen(), 'capture snip'),
      A('screenshot_visible', 'Screenshot the visible area', 'app-window', '', () => this.capOpen('visible'), 'capture'),
      A('screenshot_full', 'Screenshot the full page', 'scroll-text', '', () => this.capOpen('full'), 'capture'),
      A('screenshot_selection', 'Screenshot a selection', 'square-dashed-mouse-pointer', '', () => this.capOpen('sel'), 'capture'),
      A('search_tabs', 'Search tabs', 'list-tree', 'Ctrl Shift A', () => this.show('tabs')),
      A('history', 'Show history', 'history', 'Ctrl H', () => this.visit('history')), A('downloads', 'Show downloads', 'download', 'Ctrl J', () => this.visit('downloads')),
      A('bookmarks', 'Show bookmarks', 'bookmark', 'Ctrl Shift O', () => this.visit('bookmarks')), A('passwords', 'Show passwords', 'key-round', '', () => this.visit('passwords')),
      A('extensions', 'Manage extensions', 'puzzle', '', () => this.visit('extensions')), A('settings', 'Open settings', 'settings', '', () => this.visit('settings'), 'preferences options'),
      A('task_manager', 'Open task manager', 'activity', 'Shift Esc', () => this.visit('tasks')),
      A('zoom_in', 'Zoom in', 'zoom-in', 'Ctrl +', () => this.zoom(10)), A('zoom_out', 'Zoom out', 'zoom-out', 'Ctrl −', () => this.zoom(-10)), A('zoom_reset', 'Reset zoom', 'zoom-in', 'Ctrl 0', () => this.zoom(0)),
      A('find', 'Find on this page', 'search', 'Ctrl F', () => this.find()), A('print', 'Print', 'printer', 'Ctrl P', () => this.visit('print')), A('fullscreen', 'Full screen', 'maximize', 'F11', () => this.full(!this.state.full)),
      A('devtools', 'Developer tools', 'code', 'F12', () => {}),
      mode !== 'dark' && A('dark', 'Switch to dark', 'moon', '', () => this.write('theme', 'Dark'), 'theme mode'), mode !== 'light' && A('light', 'Switch to light', 'sun', '', () => this.write('theme', 'Light'), 'theme mode'),
      mode !== 'system' && A('system', 'Match the system light or dark setting', 'sun-moon', '', () => this.write('theme', 'System'), 'theme mode auto'),
      this.vert() ? A('tabs_top', 'Tabs on top', 'panel-left', '', () => this.write('tabs', 'On top')) : A('tabs_side', 'Tabs on the side', 'panel-left', '', () => this.write('tabs', 'On the side'), 'vertical')
    ].filter(Boolean);
  },
  cbModel() {
    const st = this.state, cb = st.cb || { q: '', sel: 0 }, w = this.win(), priv = st.win === 'priv', raw = cb.q.trim(), only = raw[0] === '>', q = (only ? raw.slice(1) : raw).trim().toLowerCase();
    const acts = this.cbActions(), engine = this.opt('engine');
    const tabRow = (t) => { const s = this.site(this.at(t)); return { kind: 'tab', t: s.title, sub: s.own ? alias(s.host) : s.host, ic: s.icon, verb: 'Switch', go: () => this.pick(t.k), split: () => this.splitOpen(t.k), newTab: () => this.pick(t.k) }; };
    const pageRow = (kind, x) => ({ kind, t: x.t, sub: x.host, ic: kind === 'history' ? 'history' : 'bookmark', verb: 'Open', go: () => this.go(x.id), split: () => this.cbSplitTo(x.id), newTab: () => this.aside({ id: x.id }) });
    const actRow = (a) => ({ kind: 'action', key: a.key, t: a.t, sub: a.sub, ic: a.ic, keys: a.keys, verb: 'Run', go: a.run });
    const setRow = (x) => ({ kind: 'setting', t: x[0], sub: CB_SECT[x[2]], ic: 'settings', verb: 'Open', go: () => this.visit(x[3]), split: () => this.cbSplitTo('o:' + x[3]), syn: x[1] });
    const groups = [];
    if (!q) {
      if (only) groups.push({ h: 'Actions', rows: acts.map(actRow) });
      else {
        const recent = priv ? [] : (st.cbRecent || []).map((k) => acts.find((a) => a.key === k)).filter(Boolean).slice(0, 3);
        if (recent.length) groups.push({ h: 'Recent', rows: recent.map(actRow) });
        const others = w.tabs.filter((t) => t.k !== w.cur && this.at(t) !== 'new').slice(0, 5);
        if (others.length) groups.push({ h: 'Open tabs', rows: others.map(tabRow) });
        const sug = { screenshot: 'screenshot', split: (st.split ? null : 'split'), reading: 'reading' };
        groups.push({ h: 'Actions', rows: CB_SUGGEST.map((k) => acts.find((a) => a.key === sug[k])).filter((a) => a && !recent.includes(a)).map(actRow) });
      }
    } else {
      const sc = (r, extra) => Math.max(cbScore(r.t, q), extra ? Math.min(2, cbScore(extra, q)) : 0);
      const pick = (rows, cap, extraOf) => rows.map((r) => ({ r, s: sc(r, extraOf && extraOf(r)) })).filter((x) => x.s > 0).sort((a, b) => b.s - a.s).slice(0, cap);
      const histIds = st.hist.filter((id) => SITES[id]).map((id) => ({ t: SITES[id].title, host: SITES[id].host, id }));
      const S2 = {
        tabs: only ? [] : pick(w.tabs.filter((t) => this.at(t) !== 'new').map(tabRow), CB_CAPS.tabs, (r) => r.sub),
        actions: pick(acts.map(actRow), CB_CAPS.actions, (r) => (acts.find((a) => a.key === r.key) || {}).syn),
        settings: only ? [] : pick(CB_SETTINGS.map(setRow), CB_CAPS.settings, (r) => r.syn),
        history: only || priv ? [] : pick(CB_HIST.concat(histIds).map((x) => pageRow('history', x)), CB_CAPS.history, (r) => r.sub),
        marks: only ? [] : pick(CB_MARKS.concat(st.marks.filter((id) => SITES[id]).map((id) => ({ t: SITES[id].title, host: SITES[id].host, id }))).map((x) => pageRow('marks', x)), CB_CAPS.marks, (r) => r.sub)
      };
      const best = (k) => (S2[k][0] ? S2[k][0].s : 0);
      let order = ['tabs', 'actions', 'settings', 'history', 'marks'];
      if (best('actions') > 0 && order.every((k) => best('actions') >= best(k))) order = ['actions'].concat(order.filter((k) => k !== 'actions'));
      const H = { tabs: 'Open tabs', actions: 'Actions', settings: 'Settings', history: 'History', marks: 'Bookmarks' };
      order.forEach((k) => { if (S2[k].length) groups.push({ h: H[k], rows: S2[k].map((x) => x.r) }); });
      if (!groups.length) groups.push({ h: '', rows: [{ kind: 'none', t: 'No matches', sub: '', ic: 'search', idle: true }] });
      if (!only) groups.push({ h: '', rows: [{ kind: 'search', t: 'Search ' + engine + ' for “' + raw + '”', sub: '', ic: 'search', verb: 'Open', go: () => this.submit(raw, 'search') }] });
    }
    const flat = [].concat(...groups.map((g) => g.rows)).filter((r) => !r.idle);
    return { groups, flat, q };
  },
  cbRun(r, how) {
    if (!r || r.idle) return;
    const st = this.state;
    if (r.kind === 'action' && st.win !== 'priv') this.raw({ cbRecent: [r.key].concat((st.cbRecent || []).filter((k) => k !== r.key)).slice(0, 3) });
    const f = how === 'split' && r.split ? r.split : how === 'tab' && r.newTab ? r.newTab : r.go;
    this.cbClose(() => f && f());
  },
  cbSplitTo(id) { // Alt+Enter: open the result in a new tab, split with this one
    const w = this.win(), k = 't' + (++this.n), i = w.tabs.findIndex((t) => t.k === w.cur);
    this.put({ tabs: w.tabs.slice(0, i + 1).concat({ k, stack: [id], i: 0 }, w.tabs.slice(i + 1)), cur: w.cur }, this.calm({ split: k, splRatio: 0.5 }));
  },
  cbKey(e) {
    const st = this.state, m = this.cbModel(), n = m.flat.length, sel = Math.min(st.cb.sel, Math.max(0, n - 1)), k = e.key;
    const to = (i) => { this.raw({ cb: Object.assign({}, st.cb, { sel: i }) }); this.later(() => { const el = typeof document !== 'undefined' && document.querySelector('[data-cb-sel="true"]'); if (el && el.scrollIntoView) el.scrollIntoView({ block: 'nearest' }); }, 0); };
    const stop = () => { e.preventDefault(); if (e.stopPropagation) e.stopPropagation(); };
    if ((e.ctrlKey || e.metaKey) && k.toLowerCase() === 'k') { stop(); return this.cbClose(); }
    if (k === 'Escape') { stop(); return st.cb.q ? this.raw({ cb: { q: '', sel: 0 } }) : this.cbClose(); }
    if (k === 'ArrowDown') { stop(); return n && to((sel + 1) % n); }
    if (k === 'ArrowUp') { stop(); return n && to((sel - 1 + n) % n); }
    if (k === 'PageDown' || k === 'PageUp') { // jump a section
      stop(); const starts = []; let at = 0; m.groups.forEach((g) => { const real = g.rows.filter((r) => !r.idle).length; if (real) starts.push(at); at += real; });
      const cur = starts.filter((s) => s <= sel).pop() || 0, j = starts.indexOf(cur);
      return to(k === 'PageDown' ? starts[Math.min(j + 1, starts.length - 1)] : (sel > cur ? cur : starts[Math.max(0, j - 1)]));
    }
    if (k === 'Enter') { stop(); return this.cbRun(m.flat[sel], e.altKey ? 'split' : e.shiftKey ? 'tab' : ''); }
    if (k === 'Tab') { stop(); return undefined; }
    return undefined;
  },
  cbVals() {
    const st = this.state;
    if (!st.cb) return { on: false };
    const m = this.cbModel(), n = m.flat.length, sel = Math.min(st.cb.sel, Math.max(0, n - 1));
    let i = -1;
    const groups = m.groups.map((g) => ({ h: g.h, rows: g.rows.map((r) => {
      const me = r.idle ? -1 : ++i, on = me === sel;
      return { id: 'cbr' + Math.max(me, 0), on: on ? 'true' : 'false', bg: on ? 'var(--sel)' : 'transparent', ic: icon(r.ic), segs: cbSegs(r.t, r.kind === 'search' || r.idle ? '' : m.q), tone: r.idle ? 'var(--dim)' : 'var(--ink)', sub: r.sub || '', keys: r.keys || '', verb: on ? r.verb || '' : '',
        run: () => this.cbRun(r, ''), enter: () => { if (me >= 0 && this.state.cb && this.state.cb.sel !== me) this.raw({ cb: Object.assign({}, this.state.cb, { sel: me }) }); } };
    }) }));
    const W = this.state.w, H = typeof window !== 'undefined' ? window.innerHeight : 760;
    return { on: true, q: st.cb.q, groups, active: 'cbr' + sel, count: (n === 1 ? '1 result' : n ? n + ' results' : 'No results'), cls: st.cbOut ? 'cbout' : 'popin', w: Math.min(600, W - 32) + 'px', maxH: Math.min(560, H - 140) + 'px',
      ref: (el) => { this.cbEl = el; if (el && document.activeElement !== el && !this.state.cbOut) el.focus({ preventScroll: true }); },
      type: (e) => this.raw({ cb: { q: e.target.value, sel: 0 } }) };
  },
  // ---- split view ----
  splitOpen(k) {
    const st = this.state, w = this.win();
    if (st.split && !k) return this.splitDo('separate');
    const other = k || (w.tabs.find((t) => t.k !== w.cur && !t.g && this.at(t) !== 'new') || w.tabs.find((t) => t.k !== w.cur) || {}).k;
    if (!other || other === w.cur) return undefined;
    // The two tabs of a split sit next to each other in the strip (one pill).
    const rest = w.tabs.filter((t) => t.k !== other), at = rest.findIndex((t) => t.k === w.cur), mate = Object.assign({}, w.tabs.find((t) => t.k === other), { g: rest[at].g, pin: false });
    return this.put({ tabs: rest.slice(0, at + 1).concat(mate, rest.slice(at + 1)), cur: w.cur }, this.calm({ split: other, splRatio: 0.5, splFlip: false, splStack: false }));
  },
  splitDo(what) {
    const st = this.state, w = this.win();
    if (!st.split) return undefined;
    if (what === 'swap') return this.raw({ splFlip: !st.splFlip, splMenu: false });
    if (what === 'equal') return this.raw({ splRatio: 0.5, splMenu: false });
    if (what === 'stack') return this.raw({ splStack: !st.splStack, splMenu: false });
    if (what === 'separate') return this.raw({ split: null, splMenu: false });
    if (what === 'close') return this.shut(st.split);
    if (what === 'focus') return this.pick(st.split);
    return undefined;
  },
  pick(k) {
    const st = this.state, w = this.win(), was = w.cur, wasFilm = this.at(this.cur()) === 'film' && st.play && st.play.on;
    if (st.split && k === st.split) { this.raw({ splFlip: !st.splFlip, splMenu: false }); } // the panes stay where they are
    (X_PICK || Component.prototype.pick).call(this, k);
    // Auto picture-in-picture (extras/0042): a playing video pops out when you switch away, and comes back.
    if (this.opt('autopip') && k !== was) {
      if (wasFilm) this.raw({ pip: true });
      else if (this.at(this.win().tabs.find((t) => t.k === k)) === 'film') this.raw({ pip: false });
    }
  },
  splitVals(v) {
    const st = this.state, w = this.win(), other = st.split && w.tabs.find((t) => t.k === st.split), vert = this.vert();
    if (!other || !v.panes || v.panes.length < 2) return { on: false };
    const r = Math.max(0.2, Math.min(0.8, st.splRatio || 0.5)), flip = !!st.splFlip, stack = !!st.splStack, side = vert ? 220 : 0, aside = st.side ? 300 : 0;
    // panes[0] is the active tab. Which side it sits on is kept in splFlip.
    if (flip) v.panes.reverse();
    const first = r, inner = '12px';
    v.panes[0].flex = first + ' 1 0'; v.panes[1].flex = (1 - first) + ' 1 0';
    v.panes[0].round = stack ? '0 0 ' + inner + ' ' + inner : '0 ' + inner + ' ' + inner + ' 0';
    v.panes[1].round = stack ? inner + ' ' + inner + ' 0 0' : inner + ' 0 0 ' + inner;
    v.paneDir = stack ? 'column' : 'row';
    const along = (f) => 'calc(' + side + 'px + ' + f + ' * (100% - ' + (side + aside + 8) + 'px))', down = (f) => 'calc(' + f + ' * (100% - 8px))';
    const s = this.site(this.at(other)), drag = !!this.splDrag;
    const inactiveFirst = flip; // the inactive pane is panes[0] after a flip
    const bar = stack
      ? (inactiveFirst ? { bx: 'auto', br: (aside + 12) + 'px', by: 'auto', bb: 'calc(' + (1 - r) + ' * (100% - 8px) + 20px)', align: 'flex-end' } : { bx: 'auto', br: (aside + 12) + 'px', by: 'auto', bb: '12px', align: 'flex-end' })
      : (inactiveFirst ? { bx: (side + 12) + 'px', br: 'auto', by: 'auto', bb: '12px', align: 'flex-start' } : { bx: 'auto', br: (aside + 12) + 'px', by: 'auto', bb: '12px', align: 'flex-end' });
    const items = [
      { t: 'Swap sides', ic: icon('arrow-left-right'), k: '', run: () => this.splitDo('swap') },
      { t: stack ? 'Side by side' : 'Stack top and bottom', ic: icon(stack ? 'columns-2' : 'rows-2'), k: '', run: () => this.splitDo('stack') },
      { t: 'Equal sizes', ic: icon('fold-horizontal'), k: 'Double-click', run: () => this.splitDo('equal') },
      { t: 'Separate views', ic: icon('app-window'), k: '', run: () => this.splitDo('separate'), gap: true },
      { t: 'Close this side', ic: icon('x'), k: '', run: () => this.splitDo('close') }
    ].map((m) => Object.assign({ gap: false }, m));
    return Object.assign({ on: true, aria: stack ? 'horizontal' : 'vertical', pct: String(Math.round(r * 100)), drag: drag ? 'true' : 'false', cursor: stack ? 'row-resize' : 'col-resize',
      gx: stack ? side + 'px' : along(r), gy: stack ? down(r) : '0', gw: stack ? 'calc(100% - ' + (side + aside) + 'px)' : '8px', gh: stack ? '8px' : '100%', hw: stack ? '32px' : '4px', hh: stack ? '4px' : '32px',
      host: s.host, ic: icon(s.icon), menu: !!st.splMenu, menuOn: st.splMenu ? 'true' : 'false', items,
      toggleMenu: () => this.raw({ splMenu: !this.state.splMenu }), focusOther: () => this.splitDo('focus'), equal: () => this.splitDo('equal'),
      down: (e) => this.splitDrag(e, stack), key: (e) => { const d = { ArrowLeft: -0.05, ArrowUp: -0.05, ArrowRight: 0.05, ArrowDown: 0.05 }[e.key]; if (d) { e.preventDefault(); this.raw({ splRatio: Math.max(0.2, Math.min(0.8, (this.state.splRatio || 0.5) + d)) }); } if (e.key === 'Enter') { e.preventDefault(); this.splitDo('equal'); } } }, bar);
  },
  splitDrag(e, stack) {
    if (e.button !== 0) return;
    const box = e.currentTarget.parentNode.getBoundingClientRect(), side = this.vert() ? 220 : 0, aside = this.state.side ? 300 : 0;
    e.preventDefault(); this.splDrag = true; this.raw({});
    const move = (ev) => {
      const r = stack ? (ev.clientY - box.top - 4) / (box.height - 8) : (ev.clientX - box.left - side - 4) / (box.width - side - aside - 8);
      this.raw({ splRatio: Math.max(0.2, Math.min(0.8, r)) });
    };
    const up = () => { this.splDrag = false; window.removeEventListener('mousemove', move); window.removeEventListener('mouseup', up); this.raw({}); };
    window.addEventListener('mousemove', move); window.addEventListener('mouseup', up);
  },
  // The split is one pill in the tab strip: two halves 2 px apart, the active half sel mixed into fill.
  splitStrip(v) {
    const st = this.state, w = this.win();
    if (!st.split || !v.segs || this.vert()) return;
    let si = -1, last = null; const at = {};
    w.tabs.forEach((t) => { if (!(t.g && last && last.g === t.g)) { si++; last = t; } at[t.k] = si; });
    const a = at[w.cur], b = at[st.split];
    if (a === undefined || b === undefined) return;
    const segA = v.segs[a], segB = v.segs[b];
    const faceOf = (seg, k) => { const idx = w.tabs.filter((t) => at[t.k] === at[k]).findIndex((t) => t.k === k); return seg.tabs[idx]; };
    const fa = faceOf(segA, w.cur), fb = faceOf(segB, st.split);
    if (!fa || !fb) return;
    Object.assign(fa, { bg: 'color-mix(in srgb, var(--sel) 50%, var(--fill))', splitIc: true, rad: '12px' });
    Object.assign(fb, { bg: 'transparent', on: 'false', rad: '12px' });
    if (a === b) { segA.tint = segA.named ? segA.tint : 'var(--fill)'; return; }
    if (Math.abs(a - b) === 1 && !segA.named && !segB.named) {
      const first = a < b ? segA : segB, second = a < b ? segB : segA;
      first.tabs = first.tabs.concat(second.tabs); first.tint = 'var(--fill)'; first.pill = true;
      v.segs.splice(v.segs.indexOf(second), 1);
    }
  },
  // ---- reading mode (Chromium's reading mode in a full tab, restyled; F9) ----
  readToggle() {
    const st = this.state, k = this.win().cur, on = (st.rdTabs || []).includes(k);
    this.raw(Object.assign(this.calm({ rdTabs: on ? st.rdTabs.filter((x) => x !== k) : (st.rdTabs || []).concat(k) }), { rdMenu: null }));
  },
  readVals(page) {
    const st = this.state, d = this.theme() === 'dark' ? 1 : 0, set = (k, val) => this.raw({ [k]: val, rdMenu: null });
    const col = st.rdCol || 'Default', font = st.rdFont || 'Geist', line = st.rdLine || 'Standard', size = st.rdSize || 17, menu = st.rdMenu;
    const dark = col === 'Dark' || (col === 'Default' && d);
    const pal = col === 'Default' ? { bg: 'var(--base)', ink: 'var(--ink)', dim: 'var(--dim)', sel: 'var(--fill)', pop: 'var(--pop)' }
      : dark ? { bg: '#191919', ink: '#F2F2F2', dim: '#A0A0A0', sel: '#272727', pop: '#242424' } : { bg: '#F7F7F7', ink: '#171717', dim: '#5E5E5E', sel: '#E9E9E9', pop: '#FFFFFF' };
    const tog = (m) => () => this.raw({ rdMenu: this.state.rdMenu === m ? null : m });
    const img = st.rdImg !== false, speak = !!st.rdSpeak;
    return Object.assign(pal, {
      font, face: READ_FONTS.find((f) => f[0] === font)[1], size: size + 'px', lh: String(READ_LINES.find((l) => l[0] === line)[1]), img, links: true,
      fontOpen: menu === 'font', fontOn: menu === 'font' ? 'true' : 'false', fontBg: menu === 'font' ? pal.sel : 'transparent', fontMenu: tog('font'),
      colOpen: menu === 'col', colOn: menu === 'col' ? 'true' : 'false', colBg: menu === 'col' ? pal.sel : 'transparent', colMenu: tog('col'),
      lineOpen: menu === 'line', lineOn: menu === 'line' ? 'true' : 'false', lineBg: menu === 'line' ? pal.sel : 'transparent', lineMenu: tog('line'),
      fonts: READ_FONTS.map((f) => ({ t: f[0], face: f[1], on: f[0] === font ? 'true' : 'false', tick: f[0] === font, run: () => set('rdFont', f[0]) })),
      cols: READ_COLS.map((f) => ({ t: f[0], ic: icon(f[1]), on: f[0] === col ? 'true' : 'false', tick: f[0] === col, run: () => set('rdCol', f[0]) })),
      lines: READ_LINES.map((f) => ({ t: f[0], on: f[0] === line ? 'true' : 'false', tick: f[0] === line, run: () => set('rdLine', f[0]) })),
      smaller: () => this.raw({ rdSize: Math.max(13, size - 1) }), larger: () => this.raw({ rdSize: Math.min(28, size + 1) }),
      imgOn: img ? 'true' : 'false', imgLabel: img ? 'Hide images' : 'Show images', toggleImg: () => this.raw({ rdImg: !img }),
      speakOn: speak ? 'true' : 'false', speakBg: speak ? pal.sel : 'transparent', speak: () => this.raw({ rdSpeak: !speak }),
      side: () => { this.readToggle(); this.raw({ side: 'reading' }); }, close: () => this.readToggle()
    });
  },
  // ---- screenshot tool (Ctrl+Shift+S) ----
  capOpen(mode) {
    const last = this.state.capLast || 'sel';
    this.raw(this.calm({ cb: null }));
    if (mode === 'visible' || mode === 'full') return this.capTake(mode);
    return this.raw({ cap: { m: 'bar', mode: mode || last, box: null } });
  },
  capTake(kind, box) {
    const st = this.state, s = this.site(this.at(this.cur())), H = typeof window !== 'undefined' ? window.innerHeight : 760;
    const pw = Math.round((this.state.w - (this.vert() ? 220 : 0) - (st.side ? 300 : 0)) / (st.split ? 2 : 1)), ph = Math.max(300, H - 84 - (this.opt('bar') ? 34 : 0));
    const size = kind === 'full' ? [pw, s.paras ? 4180 : 2140] : kind === 'visible' ? [pw, ph] : [box.w, box.h];
    // The bar hides itself before the capture, so it isn't in the picture.
    this.raw({ cap: null, capLast: kind });
    this.later(() => { this.raw({ cap: { m: 'card', kind, w: size[0], h: size[1] } }); this.later(() => { if (this.capCopyEl) this.capCopyEl.focus({ preventScroll: true }); }, 30); }, 60);
  },
  capVals() {
    const st = this.state, c = st.cap, d = this.theme() === 'dark' ? 1 : 0;
    if (!c) return { bar: false, scrim: false, card: false };
    const modes = [['sel', 'Selection', 'square-dashed-mouse-pointer'], ['visible', 'Visible area', 'app-window'], ['full', 'Full page', 'scroll-text']];
    const base = { bar: c.m === 'bar', scrim: c.m === 'bar' && c.mode === 'sel', card: c.m === 'card', cancel: () => this.raw({ cap: null }), veil: 'rgba(0,0,0,.45)', box: false };
    if (c.m === 'bar') {
      const b = c.box;
      return Object.assign(base, {
        modes: modes.map((m) => ({ t: m[1], ic: icon(m[2]), on: c.mode === m[0] ? 'true' : 'false', bg: c.mode === m[0] ? 'var(--sel)' : 'transparent', ink: c.mode === m[0] ? 'var(--ink)' : 'var(--dim)', run: () => (m[0] === 'sel' ? this.raw({ cap: { m: 'bar', mode: 'sel', box: null } }) : this.capTake(m[0])) })),
        box: !!(b && b.w > 2 && b.h > 2), veil: b && b.w > 2 ? 'transparent' : 'rgba(0,0,0,.45)',
        bx: b ? b.x + 'px' : '0', by: b ? b.y + 'px' : '0', bw: b ? b.w + 'px' : '0', bh: b ? b.h + 'px' : '0', size: b ? b.w + ' × ' + b.h : '',
        down: (e) => { const r = e.currentTarget.getBoundingClientRect(); this.capAt = { x: e.clientX - r.left, y: e.clientY - r.top, r }; this.raw({ cap: Object.assign({}, c, { box: { x: this.capAt.x, y: this.capAt.y, w: 0, h: 0 } }) }); },
        move: (e) => { const a = this.capAt; if (!a) return; const x = e.clientX - a.r.left, y = e.clientY - a.r.top; this.raw({ cap: Object.assign({}, this.state.cap, { box: { x: Math.round(Math.min(x, a.x)), y: Math.round(Math.min(y, a.y)), w: Math.round(Math.abs(x - a.x)), h: Math.round(Math.abs(y - a.y)) } }) }); },
        up: () => { const bx = this.state.cap && this.state.cap.box; this.capAt = null; if (bx && bx.w > 8 && bx.h > 8) this.capTake('sel', bx); }
      });
    }
    const s = this.site(this.at(this.cur())), kind = { sel: 'Selection', visible: 'Visible area', full: 'Full page' }[c.kind], size = c.w.toLocaleString('en-GB') + ' × ' + c.h.toLocaleString('en-GB');
    const paras = (s.paras || ['', '', '']).slice(0, 3).map((p) => (typeof p === 'string' ? p : (p.segs || []).map((x) => x.t).join('')));
    return Object.assign(base, {
      caption: kind + (s.own || this.at(this.cur()) === 'new' ? '' : ' · ' + s.host) + ' · ' + size,
      tbg: s.bg ? s.bg[d] : 'var(--base)', tink: s.ink ? s.ink[d] : 'var(--ink)', ttitle: s.title, tparas: paras, tw: c.kind === 'sel' ? '86%' : '62%', tpad: c.kind === 'sel' ? '14px' : '22px', tsize: c.kind === 'sel' ? '13px' : '12px',
      copyRef: (el) => { this.capCopyEl = el; },
      copy: () => { this.raw({ cap: null }); this.xtoast('copied'); }, save: () => { this.raw({ cap: null }); this.xtoast('saved'); }
    });
  },
  capKey(e) {
    const c = this.state.cap, k = e.key, stop = () => { e.preventDefault(); if (e.stopPropagation) e.stopPropagation(); };
    if (k === 'Escape') { stop(); return this.raw({ cap: null }); }
    if (c.m !== 'bar') return undefined;
    const order = ['sel', 'visible', 'full'], i = order.indexOf(c.mode);
    if (k === 'ArrowRight' || k === 'ArrowLeft') { stop(); return this.raw({ cap: { m: 'bar', mode: order[(i + (k === 'ArrowRight' ? 1 : 2)) % 3], box: null } }); }
    if (k === 'Enter') { stop(); return this.capTake(c.mode === 'sel' ? 'visible' : c.mode); } // in selection mode Enter takes the visible area
    return undefined;
  },
  // ---- keys ----
  onKey(e) {
    const st = this.state, k = e.key, low = k.toLowerCase(), mod = e.ctrlKey || e.metaKey, act = (f) => { e.preventDefault(); f(); };
    if (st.cb) return this.cbKey(e);
    if (st.cap) { const r = this.capKey(e); if (e.defaultPrevented) return r; }
    if (mod && !e.shiftKey && !e.altKey && low === 'k') return act(() => this.cbOpen());
    if (mod && e.shiftKey && !e.altKey && low === 's') return act(() => this.capOpen());
    if (e.altKey && e.shiftKey && !mod && low === 'n') return act(() => (st.split ? this.splitDo('separate') : this.splitOpen()));
    if (k === 'F9' && !mod) return act(() => this.readToggle());
    if (e.altKey && e.shiftKey && !mod && low === 'r') return act(() => this.readToggle());
    if (e.altKey && e.shiftKey && !mod && low === 's' && this.hostNow() && st.win !== 'priv') return act(() => this.toggleProtCmd());
    if (k === 'Escape' && st.splMenu) return act(() => this.raw({ splMenu: false }));
    if (k === 'Escape' && (st.rdTabs || []).includes(this.win().cur) && !st.panel && !st.focus && !st.finding) return act(() => (st.rdMenu ? this.raw({ rdMenu: null }) : this.readToggle()));
    return X_ONKEY.call(this, e);
  },
  act(name) {
    if (name && name.slice(0, 7) === 'forget:') { const h = name.slice(7); return this.setState({ forget: (this.state.forget || []).filter((x) => x !== h) }); }
    if (name === 'clearstarts') return this.setState({ starts: [] });
    return X_ACT.call(this, name);
  },
  row(r) {
    const o = X_ROW.call(this, r);
    o.isChart = false;
    if (r.fg) { // Privacy: the forgotten sites open inline under their row
      const n = (this.state.forget || []).length;
      Object.assign(o, { v: n ? n + (n === 1 ? ' site' : ' sites') : 'None', goLabel: 'Sites forgotten when closed', run: () => this.setState({ fgOpen: !this.state.fgOpen }) });
    }
    if (r.chart) {
      const list = this.state.starts || STARTS, sorted = list.slice().sort((a, b) => a - b), med = list.length ? Math.round(list.length % 2 ? sorted[(list.length - 1) / 2] : (sorted[list.length / 2 - 1] + sorted[list.length / 2]) / 2) : 0;
      const top = Math.max(...list, 1);
      Object.assign(o, { isChart: true, isKv: false, main: true, t: r.t, d: list.length ? 'Median ' + med + ' ms · fastest ' + sorted[0] + ' ms' : 'No starts measured yet', bars: list.map((ms, i) => ({ h: Math.max(4, Math.round(28 * ms / top)) + 'px', c: i === list.length - 1 ? 'var(--ink)' : 'var(--dim)', tip: ms + ' ms' })), clear: () => this.act('clearstarts'), hasBars: list.length > 0 });
    }
    return o;
  },
  // Private window new tab page: Google's suggestions only, never history (extras/0045).
  matches() {
    const st = this.state;
    if (this.ntp() && st.win === 'priv') {
      const q = st.q.trim(), ql = q.toLowerCase();
      if (!st.typed || !q || !this.opt('suggest')) return [];
      const ai = (st.nmode || 'ai') === 'ai', engine = this.opt('engine');
      const first = { ic: icon(ai ? 'sparkle' : 'search'), lead: ai ? 'Ask AI Mode: ' : 'Search ' + engine + ': ', strong: q, hint: '', ntp: true, run: () => this.submit(q, ai ? 'ai' : 'search') };
      const sugg = SUGG.filter((s) => s.startsWith(ql) && s !== ql).slice(0, 5).map((s) => ({ ic: icon('search'), lead: '', strong: s, hint: '', ntp: true, run: () => this.submit(s, ai ? 'ai' : 'search') }));
      return [first].concat(sugg).slice(0, 6).map((r) => Object.assign(r, { title: r.lead + r.strong, host: '', kind: r.hint }));
    }
    return X_MATCHES.call(this);
  },
  componentDidMount() {
    X_MOUNT.call(this);
    if (typeof window !== 'undefined') window.ORB = this; // for tests (Playwright)
    if (typeof document === 'undefined' || V1.xDoc) return;
    V1.xDoc = true;
    // Keys pressed while nothing in the window has focus still reach it (Ctrl+K works anywhere).
    document.addEventListener('keydown', (e) => { const me = V1.me; if (me && me.host && !(me.root && me.root.contains(e.target))) me.onKey(e); });
    // A click outside the command bar closes it; outside the split menu or a reading-mode menu closes those.
    document.addEventListener('mousedown', (e) => {
      const me = V1.me; if (!me || !me.host) return;
      const inside = (sel) => e.target.closest && e.target.closest(sel);
      if (me.state.cb && !inside('[data-cb]')) me.cbClose();
      if (me.state.splMenu && !inside('[data-splitbar]')) me.raw({ splMenu: false });
      if (me.state.rdMenu && !inside('[role=toolbar]')) me.raw({ rdMenu: null });
      if (me.state.cap && me.state.cap.m === 'card' && !inside('[data-cap]')) me.raw({ cap: null });
    }, true);
    // Overlay scrollbars: the thin pill shows while you scroll and fades out shortly after (DESIGN §13).
    document.addEventListener('scroll', (e) => {
      const el = e.target && e.target.classList ? e.target : null; if (!el) return;
      el.classList.add('sbon'); clearTimeout(el.sbT); el.sbT = setTimeout(() => el.classList.remove('sbon'), 900);
    }, true);
    // ...and while the pointer moves over a scrolling area (Chromium does not restyle a scrollbar on :hover of its box).
    let hov = [];
    document.addEventListener('mouseover', (e) => {
      const now = [];
      for (let el = e.target; el && el.nodeType === 1; el = el.parentElement) {
        const o = getComputedStyle(el).overflowY;
        if ((o === 'auto' || o === 'scroll') && el.scrollHeight > el.clientHeight + 1) now.push(el);
      }
      hov.filter((el) => !now.includes(el)).forEach((el) => el.classList.remove('sbhov'));
      now.forEach((el) => el.classList.add('sbhov')); hov = now;
    }, true);
  },
  extend(v) {
    v = X_EXTEND.call(this, v);
    const st = this.state, w = this.win(), d = this.theme() === 'dark' ? 1 : 0;
    // Reading mode replaces the page of a tab that has it on.
    if ((st.rdTabs || []).includes(w.cur) && v.panes && v.panes[0]) {
      const p = v.panes[0], s = this.site(this.at(this.cur()));
      Object.keys(p).forEach((key) => { if (/^is[A-Z]/.test(key) && typeof p[key] === 'boolean') p[key] = false; });
      const paras = p.paras && p.paras.length ? p.paras : (s.paras || ['This page has little text to show in reading mode.']).map((t) => ({ segs: [{ t: typeof t === 'string' ? t : '' }] }));
      const rd = this.readVals(p);
      Object.assign(p, { isReader: true, rd, paras, title: s.title, bg: rd.bg, ink: rd.ink, links: p.links && p.links.length ? p.links : [] });
    }
    (v.panes || []).forEach((p) => { if (p.flex === undefined) p.flex = '1 1 0'; if (p.isReader === undefined) p.isReader = false; });
    v.paneDir = 'row';
    const split = this.splitVals(v);
    // Tab faces: radius and the split icon on the active half.
    (v.segs || []).forEach((g) => (g.tabs || []).forEach((t) => { if (t.rad === undefined) t.rad = '12px'; if (t.splitIc === undefined) t.splitIc = false; }));
    this.splitStrip(v);
    (v.segs || []).forEach((g) => (g.tabs || []).forEach((t) => { if (t.rad === undefined) t.rad = '12px'; if (t.splitIc === undefined) t.splitIc = false; }));
    // Privacy: the forgotten sites list, inline under its row (extras/0043).
    (v.panes || []).forEach((p) => {
      if (!p.isKit || !p.sections) return;
      p.sections.forEach((sec) => {
        const at = sec.rows.findIndex((r) => r.goLabel === 'Sites forgotten when closed');
        if (at < 0 || !st.fgOpen) return;
        const list = st.forget || [];
        const rows = list.length ? list.map((h) => this.row(Object.assign(B(h, 'Remove', '', 'forget:' + h), { icon: 'globe' }))) : [this.row({ kind: 'kv', t: 'None. Turn on “Forget this site when I close it” in a site’s lock-icon menu.', v: '' })];
        rows.forEach((r) => { r.isChart = false; r.btnLabel = 'Remove ' + r.t; });
        sec.rows.splice(at + 1, 0, ...rows);
      });
    });
    const t = st.xt, toast = !t ? { on: false } : t.kind === 'prot'
      ? { on: true, t: (t.off ? 'Protections off for ' : 'Protections on for ') + t.host, ic: icon(t.off ? 'shield-off' : 'shield'), pr: '6px', undo: () => { this.raw({ xt: null }); X_TOGGLEPROT.call(this); }, close: () => this.raw({ xt: null }) }
      : { on: true, t: t.kind === 'copied' ? 'Copied' : 'Saved to Downloads', ic: icon('check'), pr: '18px', undo: null, close: () => this.raw({ xt: null }) };
    v.x = { cb: this.cbVals(), split, cap: this.capVals(), toast };
    v.openCmd = () => { this.raw({ panel: null }); this.cbOpen(); };
    v.openShot = () => { this.raw({ panel: null }); this.capOpen(); };
    v.toggleRead = () => { this.raw({ panel: null }); this.readToggle(); };
    v.readLabel = (st.rdTabs || []).includes(w.cur) ? 'Close reading mode' : 'Reading mode';
    v.toggleSplit = () => (st.split ? this.splitDo('separate') : this.splitOpen());
    return v;
  }
});
