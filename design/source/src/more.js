// The rest of Chromium's features: windows, several tabs at once, saved groups, site shortcuts, video, PDF, source, casting.
const CUTS = [{ key: 'tide', name: 'Tidelines', host: 'tidelines.example' }, { key: 'pot', name: 'Kiln', host: 'kiln.example' }, { key: 'map', name: 'Old maps', host: 'oldmaps.example' }];
const OWNCUTS = [{ key: '@tabs', name: 'Open tabs' }, { key: '@bookmarks', name: 'Bookmarks' }, { key: '@history', name: 'History' }];
const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];
const DEVICES = [['tv', 'Living room TV'], ['speaker', 'Kitchen speaker'], ['tv', 'Bedroom TV']];
const FILM = 1680; // the sample video's length in seconds
const clock = (s) => Math.floor(s / 60) + ':' + String(Math.floor(s % 60)).padStart(2, '0');
const some = (n, one, many) => (n === 1 ? one : n + ' ' + many);
// Mixes a little of a colour into a gray, so the whole window takes the tint.
const mix = (a, b, p) => '#' + [1, 3, 5].map((i) => Math.round(parseInt(a.slice(i, i + 2), 16) * (1 - p) + parseInt(b.slice(i, i + 2), 16) * p).toString(16).padStart(2, '0')).join('').toUpperCase();
const TONES = [{ base: '#F7F7F7', fill: '#E9E9E9', pop: '#FFFFFF', sel: '#EFEFEF' }, { base: '#191919', fill: '#272727', pop: '#242424', sel: '#323232' }];
const tones = (d, tint) => {
  const t = TONES[d]; if (!HUES[tint] || tint === 'Gray') return t;
  const h = HUES[tint][d], p = d ? { base: 0.07, fill: 0.1, pop: 0.08, sel: 0.035 } : { base: 0.06, fill: 0.1, pop: 0.02, sel: 0.08 }, o = {};
  Object.keys(t).forEach((k) => { o[k] = mix(t[k], h, p[k]); });
  return o;
};
// Two high waters a day, each 12 hours 25 minutes after the last.
const tideRows = (m) => {
  const day = 1440, from = Math.round((Date.UTC(2027, m, 1) - Date.UTC(2027, 0, 1)) / 864e5), n = new Date(Date.UTC(2027, m + 1, 0)).getUTCDate(), out = [];
  for (let i = 0; i < n; i += 1) {
    const at = (from + i) * day, t = []; let k = Math.ceil((at - 252) / 745.2);
    while (252 + k * 745.2 < at + day) { const x = Math.floor(252 + k * 745.2 - at); t.push(String(Math.floor(x / 60)).padStart(2, '0') + ':' + String(x % 60).padStart(2, '0')); k += 1; }
    out.push({ d: String(i + 1), a: t[0] || '', b: t[1] || '' });
  }
  return out;
};
const MORE = {
  // several tabs
  press(e, k) {
    const st = this.state, w = this.win();
    if (e && (e.ctrlKey || e.metaKey)) {
      if (k === w.cur) return;
      const now = st.many.length ? st.many : [w.cur], next = now.includes(k) ? now.filter((x) => x !== k) : now.concat(k);
      this.setState({ many: next.length > 1 ? next : [], hover: null }); return;
    }
    if (e && e.shiftKey) {
      const a = w.tabs.findIndex((t) => t.k === w.cur), b = w.tabs.findIndex((t) => t.k === k);
      this.setState({ many: a === b ? [] : w.tabs.slice(Math.min(a, b), Math.max(a, b) + 1).map((t) => t.k), hover: null }); return;
    }
    this.pick(k);
  },
  changeAll(ks, f, extra) { const w = this.win(); this.put({ cur: w.cur, tabs: this.tidy(w.tabs.map((t) => (ks.includes(t.k) ? Object.assign({}, t, f) : t))) }, Object.assign({ panel: null, many: [] }, extra)); },
  manyMenu() {
    const st = this.state, w = this.win(), ks = st.many, n = ks.length, picked = w.tabs.filter((t) => ks.includes(t.k));
    const groups = Object.keys(st.groups).filter((g) => w.tabs.some((x) => x.g === g) && !picked.every((t) => t.g === g));
    return [['Group ' + n + ' tabs', '', () => { this.regroup(ks[0]); const g = this.state.of; if (g) this.join(ks, g); }]]
      .concat(groups.map((g) => ['Add to ' + (st.groups[g].name || 'unnamed group'), '', () => this.changeAll(ks, { g, pin: false })]), n === 2 ? [['Split view with both', '', () => { const other = ks.find((k) => k !== w.cur); if (ks.includes(w.cur)) this.splitWith(other); }]] : [],
        [['Pin ' + n + ' tabs', '', () => this.changeAll(ks, { pin: true, g: undefined })], ['Mute ' + n + ' sites', '', () => this.changeAll(ks, { mute: true })], ['Add ' + n + ' to reading list', '', () => { const ids = picked.map((t) => this.at(t)).filter((id) => SITES[id]); this.setState({ many: [], read: ids.concat(st.read.filter((x) => !ids.includes(x))) }); }], this.moveLine(st.of), 0,
          ['Close ' + n + ' tabs', '', () => this.keep((t) => !ks.includes(t.k))], ['Close others', '', () => this.keep((t) => ks.includes(t.k) || t.pin)]]);
  },
  join(ks, g) { // regroup() made the group on one tab; bring the others in
    this.later(() => { const w = this.win(); this.put({ cur: w.cur, tabs: this.tidy(w.tabs.map((t) => (ks.includes(t.k) ? Object.assign({}, t, { g, pin: false }) : t))) }, { many: [] }); }, 0);
  },
  // windows
  moving(of) { const st = this.state, w = this.win(); return st.many.includes(of) ? st.many : of[0] === 'g' ? w.tabs.filter((t) => t.g === of).map((t) => t.k) : [of]; },
  moveLine(of) {
    const st = this.state;
    return st.wins.length ? ['Move to a window', '', () => this.show('wins', { of, x: st.x, y: st.y, many: st.many })] : ['Move to a new window', '', () => this.moveTo(null, this.moving(of))];
  },
  swap(main, wname, wins, extra) { this.setState(this.calm(Object.assign({ win: 'main', main, wname, wins, split: null, loading: false, app: false }, extra))); },
  here() { const st = this.state; return { name: st.wname, app: st.app, main: st.main }; },
  moveTo(i, ks) {
    const st = this.state, w = this.win(); if (st.win === 'priv') return;
    const go = w.tabs.filter((t) => ks.includes(t.k)), rest = w.tabs.filter((t) => !ks.includes(t.k)); if (!go.length) return;
    const left = rest.length ? [{ name: st.wname, main: { tabs: rest, cur: rest.some((t) => t.k === w.cur) ? w.cur : rest[0].k } }] : [];
    if (i === null) { if (rest.length) this.swap({ tabs: go, cur: go[0].k }, '', st.wins.concat(left)); return; }
    const to = st.wins[i];
    this.swap({ tabs: this.tidy(to.main.tabs.concat(go)), cur: go[0].k }, to.name, st.wins.filter((x, n) => n !== i).concat(left));
  },
  newWindow() { const k = 't' + (++this.n); this.byUser = true; const old = this.here(); this.swap({ tabs: [{ k, stack: ['new'], i: 0 }], cur: k }, '', this.state.wins.concat(old), { focus: true, q: '' }); },
  closeWin() {
    const st = this.state; if (st.win === 'priv') { this.priv(); return; }
    const last = st.wins[st.wins.length - 1]; if (last) this.swap(last.main, last.name, st.wins.slice(0, -1), { app: !!last.app });
  },
  install() { const id = this.at(this.cur()); if (!SITES[id] || this.state.win === 'priv') return; const k = 't' + (++this.n); this.swap({ tabs: [{ k, stack: [id], i: 0 }], cur: k }, '', this.state.wins.concat(this.here()), { app: true }); },
  winName(x) { if (x.name) return x.name; const t = x.main.tabs.find((y) => y.k === x.main.cur) || x.main.tabs[0]; return this.site(this.at(t)).title; },
  rowMenu() {
    return [['New tab', 'Ctrl T', () => this.open()], ['Reopen closed tab', 'Ctrl Shift T', () => this.reopen()], ['Bookmark all tabs', 'Ctrl Shift D', () => this.starAll()], ['Name window', '', () => this.show('name', { x: this.state.x })], 0, [this.vert() ? 'Tabs on top' : 'Tabs on the side', '', () => this.setState({ vert: !this.vert() })], ['Task manager', 'Shift Esc', () => this.visit('tasks')]];
  },
  starAll() { const m = this.state.marks, ids = this.win().tabs.map((t) => this.at(t)).filter((id, i, a) => SITES[id] && !m.includes(id) && a.indexOf(id) === i); this.setState({ marks: m.concat(ids) }); },
  full(on) { this.setState(this.calm({ full: on, peek: false, hint: on })); if (on) this.later(() => this.setState({ hint: false }), 3500); },
  // saved groups
  hoard(g) {
    const st = this.state, w = this.win(), has = st.kept.some((x) => x.id === g);
    if (has) { this.setState({ kept: st.kept.filter((x) => x.id !== g), panel: null }); return; }
    this.setState({ kept: st.kept.concat({ id: g, name: st.groups[g].name || 'Group', hue: st.groups[g].hue, ids: w.tabs.filter((t) => t.g === g).map((t) => this.at(t)) }), panel: null, set: Object.assign({}, st.set, { bar: true }) });
  },
  bring(g) { // open a saved group, or go to it if it's open
    const st = this.state, w = this.win(), x = st.kept.find((y) => y.id === g), t = w.tabs.find((y) => y.g === g);
    if (t) { this.put({ tabs: w.tabs, cur: t.k }, this.calm({ groups: Object.assign({}, st.groups, { [g]: Object.assign({}, st.groups[g], { shut: false }) }) })); return; }
    const tabs = x.ids.map((id) => ({ k: 't' + (++this.n), stack: [id], i: 0, g })); if (!tabs.length) return;
    this.put({ tabs: this.tidy(w.tabs.concat(tabs)), cur: tabs[0].k }, this.calm({ split: null, groups: Object.assign({}, st.groups, { [g]: { name: x.name, hue: x.hue } }) }));
  },
  keptMenu(g) { const open = this.win().tabs.some((t) => t.g === g); return [[open ? 'Go to group' : 'Open group', '', () => this.bring(g)], ['Stop saving', '', () => this.hoard(g)]].concat(open ? [['Close group', '', () => this.keep((t) => t.g !== g)]] : []); },
  // site shortcuts
  enter(cut) { this.byUser = true; this.setState({ scope: cut, q: '', typed: true, sel: 0, focus: true }); if (this.input && this.input.focus) this.input.focus(); },
  cut(q) { return CUTS.length && this.state.cuts.concat(OWNCUTS).find((c) => c.key.toLowerCase() === q); },
  // a tab for something that isn't a site
  tab(id) { const w = this.win(), same = w.tabs.find((t) => this.at(t) === id); if (same) { this.pick(same.k); return; } const k = 't' + (++this.n), i = w.tabs.findIndex((t) => t.k === w.cur) + 1; this.put({ tabs: this.tidy(w.tabs.slice(0, i).concat({ k, stack: [id], i: 0 }, w.tabs.slice(i))), cur: k }, this.calm({ split: null, loading: false })); },
  source() { const id = this.at(this.cur()); if (SITES[id]) this.tab('v:' + id); },
  point(e, k) { // wait a moment, then show the page under its tab
    clearTimeout(this.hovT);
    const at = e && e.currentTarget && e.currentTarget.getBoundingClientRect && e.currentTarget.getBoundingClientRect(); if (!at || !this.root) return;
    const r = this.root.getBoundingClientRect(), side = this.vert();
    this.hovT = setTimeout(() => { if (!this.state.panel) this.setState({ hover: { k, x: side ? 224 : at.left - r.left, y: side ? Math.min(at.top - r.top, r.height - 220) : 42 } }); }, this.state.hover ? 60 : 450);
    this.timers.push(this.hovT);
  },
  // video
  play(on) {
    this.setState({ play: Object.assign({}, this.state.play, { on, heard: true }) });
    clearInterval(this.playT);
    if (on) { this.playT = setInterval(() => { const p = this.state.play; if (!p.on || p.s >= FILM) { clearInterval(this.playT); return; } this.setState({ play: Object.assign({}, p, { s: p.s + 1 }) }); }, 1000); this.timers.push(this.playT); }
  },
  seekTo(d) { const p = this.state.play; this.setState({ play: Object.assign({}, p, { s: clamp(p.s + d, 0, FILM) }) }); },
  toFilm() { const t = this.win().tabs.find((x) => this.at(x) === 'film'); if (t) this.pick(t.k); else this.tab('film'); this.setState({ pip: false, panel: null }); },
  filmMenu() { const p = this.state.play; return [[p.on ? 'Pause' : 'Play', '', () => this.play(!p.on)], ['Mute', ''], ['Loop', ''], ['Show controls', ''], 0, [this.state.pip ? 'Close small window' : 'Small window', '', () => this.setState({ pip: !this.state.pip })], ['Open in a new tab', ''], ['Save as', '', () => this.save('north-by-night-boat.webm', '210 MB')], ['Copy link', ''], ['Cast', '', () => this.show('cast')]]; },
  wordMenu() {
    const st = this.state, fix = st.word || st.words.includes('Febuary') ? [] : [['February', '', () => this.setState({ word: 'February' })], ['Add to your words', '', () => this.setState({ words: st.words.concat('Febuary') })], 0];
    return fix.concat([['Undo', 'Ctrl Z', () => this.setState({ word: '' })], ['Redo', 'Ctrl Shift Z'], 0, ['Cut', 'Ctrl X'], ['Copy', 'Ctrl C'], ['Paste', 'Ctrl V'], ['Paste as plain text', 'Ctrl Shift V'], ['Select all', 'Ctrl A'], 0, ['Spelling', '', () => this.visit('settings/words')], ['Writing direction', ''], ['Emoji', '']]);
  },
  // forms in settings
  form(kind, at) {
    const st = this.state, from = { address: st.addrs, card: st.cards, shortcut: st.cuts, word: [] }[kind], old = at >= 0 ? from[at] : {};
    this.setState({ form: Object.assign({ at }, old) }); this.visit('settings/' + kind);
  },
  keepForm(kind) {
    const st = this.state, f = Object.assign({}, st.form), at = f.at; delete f.at;
    const key = { address: 'addrs', card: 'cards', shortcut: 'cuts' }[kind], back = { address: 'addresses', card: 'cards', shortcut: 'shortcuts' }[kind];
    if (kind === 'card' && f.number) { f.last = f.number.replace(/\D/g, '').slice(-4); delete f.number; }
    if (!f.name) return;
    if (kind === 'word') { this.setState({ words: st.words.concat(f.name), form: {} }); this.visit('settings/words'); return; }
    const list = at >= 0 ? st[key].map((x, i) => (i === at ? f : x)) : st[key].concat(f);
    this.setState({ [key]: list, form: {} }); this.visit('settings/' + back);
  },
  listed(key) { // rows for lists that people fill themselves
    const st = this.state, drop = (k, i) => () => this.setState({ [k]: this.state[k].filter((x, n) => n !== i) });
    if (key === 'addresses') return st.addrs.map((a, i) => ({ kind: 'item', icon: 'house', t: a.name, d: [a.street, a.town, a.code, a.country].filter(Boolean).join(', '), v: 'Edit', run: () => this.form('address', i), shut: drop('addrs', i) }));
    if (key === 'cards') return st.cards.map((a, i) => ({ kind: 'item', icon: 'credit-card', t: a.name, d: ['Ends in ' + (a.last || '[LAST 4]'), a.until && 'runs out ' + a.until].filter(Boolean).join(', '), v: 'Edit', run: () => this.form('card', i), shut: drop('cards', i) }));
    if (key === 'shortcuts') return st.cuts.map((a, i) => ({ kind: 'item', icon: 'search', t: a.name, d: a.key + ', then Tab', v: 'Edit', run: () => this.form('shortcut', i), shut: drop('cuts', i) }));
    if (key === 'words') return st.words.map((a, i) => ({ kind: 'item', icon: 'languages', t: a, v: '', shut: drop('words', i) }));
    return [];
  },
  // what each new kind of page needs
  extra(id, s, w, page) {
    const st = this.state, d = this.theme() === 'dark' ? 1 : 0;
    Object.assign(page, { vh: '400px', away: '', on: false, off: true, playLabel: '', play: () => {}, time: '', done: '0%', pop: () => {}, vmenu: page.menu, tmenu: page.menu, box: '', wavy: 'none', word: '', listOn: 'false', list: () => {}, prev: () => {}, next: () => {}, count: '', out: () => {}, in: () => {}, fit: () => {}, scale: '', turn: () => {}, keep: () => {}, print: () => {}, hasList: false, thumbs: [], wide: '', edge: '', size: '', spin: 'none', month: '', tides: [], lines: [] });
    if (page.isVideo) {
      const p = st.play, wrong = !st.word && !st.words.includes('Febuary') && this.opt('spell');
      Object.assign(page, { vh: Math.round(Math.min(880, w - 64) * 0.5) + 'px', away: st.pip ? 'Playing in the small window' : st.cast ? 'Playing on ' + st.cast : '', on: p.on, off: !p.on, playLabel: p.on ? 'Pause' : 'Play', play: () => this.play(!p.on), time: clock(p.s) + ' / ' + clock(FILM), done: (p.s / FILM * 100).toFixed(1) + '%', pop: () => this.setState({ pip: !st.pip, play: Object.assign({}, p, { heard: true }) }), vmenu: (e) => this.menuAt(e, 'video'), tmenu: (e) => this.menuAt(e, 'words'), box: d ? '#242424' : '#F2F2F2', word: st.word || 'Febuary', wavy: wrong ? 'underline wavy ' + (d ? '#FF7A70' : '#C8281E') : 'none' });
    }
    if (page.isPdf) {
      const f = st.pdf, set = (o) => this.setState({ pdf: Object.assign({}, f, o) }), z = f.zoom / 100, go = (n) => () => set({ page: clamp(n, 0, 11) });
      const list = f.list && w >= 640;
      Object.assign(page, { listOn: list ? 'true' : 'false', list: () => set({ list: !f.list }), prev: go(f.page - 1), next: go(f.page + 1), count: f.page + 1 + ' of 12', out: () => set({ zoom: clamp(f.zoom - 10, 50, 200) }), in: () => set({ zoom: clamp(f.zoom + 10, 50, 200) }), fit: () => set({ zoom: 100 }), scale: f.zoom + '%', turn: () => set({ turn: (f.turn + 90) % 360 }), keep: () => this.save(s.title, '2 MB'), print: () => this.visit('print'), hasList: list, thumbs: MONTHS.map((m, i) => ({ name: m, n: String(i + 1), aria: 'Page ' + (i + 1) + ', ' + m, on: i === f.page ? 'true' : 'false', bg: i === f.page ? 'var(--fill)' : 'transparent', ink: i === f.page ? 'var(--ink)' : 'var(--dim)', run: go(i) })), wide: Math.round(Math.min(620, w - (list ? 136 : 0) - 48) * z) + 'px', edge: Math.round(44 * z) + 'px', size: (13 * z).toFixed(1) + 'px', spin: f.turn ? 'rotate(' + f.turn + 'deg)' : 'none', month: MONTHS[f.page], tides: tideRows(f.page) });
    }
    if (page.isSource) {
      const x = SITES[s.of], rows = [['<!doctype html>'], ['<html lang="en">'], ['<head>'], ['<meta charset="utf-8">', '', '', 1], ['<title>', x.title, '</title>', 1], ['<link rel="stylesheet" href="/style.css">', '', '', 1], ['</head>'], ['<body>'], ['<h1>', x.title, '</h1>', 1]].concat((x.paras || []).map((t) => ['<p>', t, '</p>', 1]), [['</body>'], ['</html>']]);
      page.lines = rows.map((r, i) => ({ n: String(i + 1), a: r[0], t: r[1] || '', b: r[2] || '', pad: r[3] ? '15px' : '0' }));
    }
    return page;
  },
  hovered(d) {
    const st = this.state, h = st.hover, none = { show: false, x: '0', y: '0', bg: '', ink: '', winter: false, film: false, text: false, shop: false, pots: [], title: '', words: '', host: '' };
    const t = h && !st.panel && !st.focus && this.opt('previews') && this.win().tabs.find((x) => x.k === h.k); if (!t) return none;
    const id = this.at(t), s = this.site(id), own = s.own || id === 'new';
    return Object.assign(none, { show: true, x: clamp(h.x, 8, st.w - 264) + 'px', y: h.y + 'px', bg: own ? 'var(--base)' : s.bg[d], ink: own ? 'var(--ink)' : s.ink[d], winter: s.kind === 'photo', film: s.kind === 'video', text: s.kind !== 'photo' && s.kind !== 'video', shop: s.kind === 'shop', pots: POTS.slice(0, 3), title: s.title, words: (s.paras || []).slice(0, 2).join(' '), host: (own ? 'Orbverse' : s.host) + (t.mute ? ', muted' : '') + (id === 'film' && st.play.on ? ', playing' : '') });
  },
  code(id) {
    const s = this.site(id), url = (s.http ? 'http://' : 'https://') + s.host + s.path, q = QRS[id]; if (!q) return { has: false, box: '0 0 1 1', d: '', url: s.own ? s.host + s.path : url };
    const n = q[0]; let p = '';
    q[1].split('.').forEach((r, y) => { const b = parseInt(r, 36).toString(2).padStart(n, '0'); for (let x = 0; x < n; x += 1) if (b[x] === '1') p += 'M' + x + ' ' + y + 'h1v1h-1z'; });
    return { has: true, box: '0 0 ' + n + ' ' + n, d: p, url };
  },
  moreVals(d, id) {
    const st = this.state, p = st.play, w = this.win(), priv = st.win === 'priv', hidden = st.full && !st.peek, app = st.app && !priv, ks = st.of ? this.moving(st.of) : [];
    return {
      tone: tones(d, this.opt('tint')), topAt: st.full ? 'absolute' : 'relative', topZ: st.full ? '5' : 'auto', topShow: hidden ? 'none' : 'flex', addrShow: app ? 'none' : 'flex', hidden, peek: () => this.setState({ peek: true }), unpeek: () => { if (st.peek && !st.panel && !st.focus) this.setState({ peek: false }); }, hint: st.hint, toggleFull: () => this.full(!st.full),
      isApp: app, appIc: icon(this.site(id).icon), appName: this.site(id).title, rowMenu: (e) => this.menuAt(e, 'row'), newWindow: () => this.newWindow(), install: () => this.install(), savePage: () => { if (SITES[id]) { this.setState({ panel: null }); this.save(SITES[id].title.toLowerCase().replace(/[^a-z0-9]+/g, '-') + '.html', '84 KB'); } },
      keptPills: st.kept.map((g) => { const x = st.groups[g.id] && w.tabs.some((t) => t.g === g.id) ? st.groups[g.id] : g, hex = HUES[x.hue][d]; return { name: x.name || 'Group', aria: 'Saved group ' + (x.name || 'Group'), color: hex, tint: hex + (d ? '1F' : '1A'), run: () => this.bring(g.id), menu: (e) => this.menuAt(e, 'k' + g.id) }; }),
      unhover: () => { clearTimeout(this.hovT); if (st.hover) this.setState({ hover: null }); }, hov: this.hovered(d),
      scoped: st.focus && !!st.scope && !this.mid(), scopeName: st.scope ? st.scope.name : '', hintText: st.scope ? 'Search ' + (st.scope.key[0] === '@' ? st.scope.name.toLowerCase() : st.scope.name) : 'Search or enter address',
      hasExt: !!this.opt('keep:ruler'), showExtPop: () => this.show('ext'), isExt: st.panel === 'ext', showExtPage: () => this.visit('extensions/ruler'),
      isWins: st.panel === 'wins', winsHead: some(ks.length, 'Move this tab to', 'tabs, move to'), winRows: [{ t: 'New window', k: '', run: () => this.moveTo(null, ks) }].concat(st.wins.map((x, i) => ({ t: this.winName(x), k: some(x.main.tabs.length, '1 tab', 'tabs'), run: () => this.moveTo(i, ks) }))),
      isName: st.panel === 'name', wname: st.wname, onWName: (e) => this.setState({ wname: e.target.value }),
      isShare: st.panel === 'share', showShare: () => this.show('share', { copied: false }), qr: st.panel === 'share' ? this.code(id) : { has: false, box: '0 0 1 1', d: '', url: '' }, copyLabel: st.copied ? 'Copied' : 'Copy link', copyLink: () => { const u = this.code(id).url; try { navigator.clipboard.writeText(u).catch(() => {}); } catch (e) { /* the canvas may not allow it */ } this.setState({ copied: true }); }, saveQr: () => { this.setState({ panel: null }); this.save('qr-code.png', '4 KB'); },
      isCast: st.panel === 'cast', showCast: () => this.show('cast'), casting: !!st.cast, castLabel: 'Casting to ' + st.cast, castWhat: ['This tab', 'Whole screen'].map((x) => this.seg(x, this.opt('castwhat') === x, () => this.write('castwhat', x))), castRows: DEVICES.map((x) => ({ ic: icon(x[0]), t: x[1], k: st.cast === x[1] ? 'Stop' : '', run: () => this.setState({ cast: st.cast === x[1] ? '' : x[1], panel: null }) })),
      hasMedia: p.heard && w.tabs.some((t) => this.at(t) === 'film'), showMedia: () => this.show('media'), isMedia: st.panel === 'media',
      film: { out: st.pip, on: p.on, off: !p.on, title: SITES.film.title, host: SITES.film.host, at: clock(p.s), all: clock(FILM), done: (p.s / FILM * 100).toFixed(1) + '%', label: p.on ? 'Pause' : 'Play', play: () => this.play(!p.on), back: () => this.seekTo(-10), skip: () => this.seekTo(10), popLabel: st.pip ? 'Close small window' : 'Small window', pop: () => this.setState({ pip: !st.pip, panel: null }), show: () => this.toFilm(), shut: () => { this.play(false); this.setState({ pip: false }); } }
    };
  }
};
