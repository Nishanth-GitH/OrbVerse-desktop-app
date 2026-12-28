const ICONS = ['waves', 'mountain-snow', 'amphora', 'grid-2x2', 'wheat', 'radio', 'ship', 'map', 'globe', 'search', 'arrow-right', 'file', 'settings', 'history', 'download', 'bookmark', 'key-round', 'puzzle', 'flask-conical', 'printer', 'info', 'list-tree', 'cpu', 'shield', 'activity', 'badge-check', 'app-window', 'trash-2', 'film', 'tv', 'speaker', 'house', 'credit-card', 'languages', 'code', 'anchor', 'moon', 'book-open', 'sailboat', 'sparkles', 'terminal', 'lock', 'camera', 'mic', 'bell', 'clipboard', 'user', 'users', 'layers', 'check', 'folder', 'triangle-alert', 'map-pin', 'monitor', 'upload', 'external-link', 'zoom-in', 'hourglass', 'wifi-off', 'ban', 'plus', 'hat-glasses', 'panel-right', 'refresh-cw', 'leaf', 'timer', 'file-warning', 'circle-alert', 'log-in', 'shield-off', 'shield-check', 'arrow-left', 'cookie', 'eye-off', 'list-filter', 'wrench', 'sparkle', 'clock', 'log-out', 'gauge', 'orbverse'];
const NEW = { icon: 'orbverse', host: '', path: '', title: 'New tab', kind: 'new', bg: ['var(--base)', 'var(--base)'], ink: ['var(--ink)', 'var(--ink)'] };
const KINDS = ['results', 'article', 'photo', 'shop', 'plain', 'note', 'search', 'missing', 'video', 'pdf', 'source', 'new'];
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const icon = (name) => { const o = {}; ICONS.forEach((n) => { o[n.replace(/-/g, '_')] = n === name; }); return o; };

class Component extends DCLogic {
  constructor(props) {
    super(props);
    Object.assign(this, MORE, TAB, RES, AIS);
    this.n = 90;
    this.state = Object.assign({
      theme: null, w: WIDTH, win: 'main',
      main: { tabs: [{ k: 't0', stack: ['tide'], i: 0 }, { k: 't1', stack: ['north'], i: 0, g: 'g1' }, { k: 't2', stack: ['kiln'], i: 0, g: 'g1' }, { k: 't3', stack: ['maps'], i: 0 }], cur: 't0' },
      priv: { tabs: [], cur: null }, groups: { g1: { name: 'Trip', hue: 'Blue' } }, closed: ['ferry', 'rye'],
      split: null, side: null, vert: null, set: {}, focus: false, typed: false, q: '', sel: 0, panel: null, of: null, x: 0, y: 0,
      loading: false, asking: false, saved: '', tq: '', pq: '', more: false, zoom: 100, sure: false,
      marks: ['tide', 'kiln', 'ferry', 'grid'], read: ['wave', 'rye'], hist: ['tide', 'north', 'ferry', 'kiln', 'grid', 'rye', 'wave', 'maps'],
      dls: [{ name: 'winter-64n.zip', size: '48 MB', p: 1 }, { name: 'sheet-2-salt-road.tif', size: '12 MB', p: 1 }],
      perms: {}, finding: false, fq: '', fi: 0,
      told: null, more3: '', cite: '', voice: -1, links: LINKS, hush: [], lift: -1, nimg: '', mark: -1, ask: -1, shot: -1, asIs: false, more2: false, down: '', barred: [], toast: '', back: {}, wrong: '', up: false,
      hover: null, many: [], kept: [], wins: [], wname: '', app: false, full: false, peek: false, hint: false, scope: null, cuts: CUTS, form: {}, copied: false, cast: '', word: '', words: ['Tidelines'],
      addrs: [{ name: 'Home', street: '4 Quay Street', town: 'Northaven', code: 'NH1 2AB', country: 'United Kingdom' }, { name: 'Studio', street: '19 Salt Road', town: 'Northaven', code: 'NH3 7CD', country: 'United Kingdom' }],
      cards: [{ name: 'Everyday card', last: '', until: '08/29' }], play: { on: false, s: 754, heard: false }, pip: false, pdf: { page: 0, zoom: 100, turn: 0, list: true }
    }, START);
    this.timers = [];
    this.pageRef = (el) => { this.pageEl = el; };
    this.stripRef = (el) => { this.strip = el; };
    this.rootRef = (el) => { this.root = el; };
    this.inputRef = (el) => { this.input = el; if (el && this.byUser) { el.focus(); el.select(); } };
    this.findRef = (el) => { this.findEl = el; if (el && this.byUser) el.focus(); };
    this.askRef = (el) => { this.askEl = el; };
    this.measure = () => { const w = this.root && this.root.clientWidth; if (w && w !== this.state.w) this.setState({ w }); };
  }
  componentDidMount() { this.measure(); if (typeof window !== 'undefined') window.addEventListener('resize', this.measure); }
  componentWillUnmount() {
    if (typeof window !== 'undefined') window.removeEventListener('resize', this.measure);
    this.timers.forEach((t) => { clearTimeout(t); clearInterval(t); });
  }
  later(f, ms) { this.timers.push(setTimeout(f, ms)); }

  mode() { return this.state.theme || this.props.theme || THEME; }
  theme() {
    const t = this.mode();
    if (t !== 'system') return t;
    return typeof matchMedia === 'function' && matchMedia('(prefers-color-scheme: light)').matches ? 'light' : 'dark';
  }
  vert() { return (this.state.vert === null ? !!this.props.tabsOnSide : this.state.vert) && this.state.w >= 640; }
  opt(k) { const v = this.state.set[k]; return v === undefined ? (k === 'addr' && START.addr) || DEFAULTS[k] : v; }
  win() { return this.state[this.state.win]; }
  cur() { const w = this.win(); return w.tabs.find((t) => t.k === w.cur); }
  at(t) { return t ? t.stack[t.i] : 'new'; }
  site(id) {
    if (id === 'new') return NEW;
    if (SITES[id]) return SITES[id];
    const q = id.slice(2), base = { bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#5E5E5E', '#A0A0A0'] };
    if (id[0] === 'o') {
      const own = Object.assign({}, base, { bg: NEW.bg, ink: NEW.ink, kind: 'kit', own: true }), bits = q.split('/');
      const p = bits[0] === 'settings' ? { icon: 'settings', title: 'Settings' } : bits[0] === 'pages' ? { icon: 'list-tree', title: 'Internal pages' } : PAGES[bits[0]] || { icon: 'orbverse', title: bits[0] };
      return Object.assign(own, { icon: p.icon, title: p.title, host: 'chrome://' + bits[0], path: bits[1] ? '/' + bits[1] : '' });
    }
    if (id[0] === 'd') return Object.assign(base, { bg: NEW.bg, ink: NEW.ink, icon: 'file', host: q, path: '', title: q, kind: 'pdf', own: true });
    if (id[0] === 'v') return Object.assign(base, { bg: NEW.bg, ink: NEW.ink, icon: 'code', host: 'view-source:' + SITES[q].host, path: SITES[q].path, title: 'Source of ' + SITES[q].host, kind: 'source', own: true, of: q });
    if (id[0] === 'w') { const [host, t] = q.split('|'); return Object.assign(base, { icon: 'search', host, path: '/search?q=' + encodeURIComponent(t), title: t, kind: 'search' }); }
    if (id[0] === 'e') { const s = this.site(q.split('|')[1] || 'ferry'); return Object.assign({}, s, base, { bg: NEW.bg, ink: NEW.ink, kind: 'fault', fault: q.split('|')[0], paras: null, title: s.host }); }
    if (id[0] === 'r') return Object.assign(base, { icon: 'globe', kind: 'note' }, this.leaf(q), { icon: (this.spot(q) || {}).icon || 'globe' });
    if (id[0] === 's') { const a = this.asked(id); return Object.assign(base, { bg: NEW.bg, ink: NEW.ink, icon: 'search', host: 'orbverse://search', path: '?q=' + encodeURIComponent(a.q).replace(/%20/g, '+') + (a.kind ? '&show=' + a.kind : ''), title: a.q, kind: 'results', own: true, asks: a.q }); }
    return Object.assign(base, { icon: 'globe', host: q, path: '', title: q + ' can’t be found', kind: 'missing' });
  }
  url(s) { return (s.http ? 'http://' : '') + s.host + s.path; }

  // The tab strip: tabs share the width up to 220 each, then all but the current one drop to their icon, then the strip scrolls.
  layout() {
    const st = this.state, w = this.win(), room = Math.max(120, st.w - 8 - 36 - (st.w < 640 ? 12 : 48) - 138);
    let fixed = 0, n = 0, runs = 0, last = null;
    w.tabs.forEach((t) => {
      if (t.g !== last || !t.g) { runs += 1; if (t.g) { const g = st.groups[t.g]; fixed += g.name.length * 7.4 + 22 + (g.shut ? 20 : 0); } }
      last = t.g;
      if (t.g && st.groups[t.g].shut) return;
      if (t.pin) fixed += 36; else n += 1;
    });
    const free = room - fixed - runs * 4 - w.tabs.length * 2, each = Math.floor(free / Math.max(1, n)), full = each >= 96;
    const on = full ? Math.min(220, n > 1 ? each + 24 : each) : clamp(free - 36 * (n - 1), 104, 200);
    return { room, full, on, wide: n > 1 ? Math.min(220, Math.floor((free - on) / (n - 1))) : on };
  }

  put(win, extra) { this.setState(Object.assign({ [this.state.win]: win }, extra)); }
  calm(extra) { return Object.assign({ focus: false, typed: false, panel: null, asking: false, finding: false, fq: '', tq: '', pq: '', more: false, plainly: false, hover: null, many: [], scope: null, up: false }, extra); }
  tidy(tabs) { // pinned first, and a group's tabs stay together
    const out = [], seen = {};
    tabs.filter((t) => t.pin).concat(tabs.filter((t) => !t.pin)).forEach((t) => {
      if (!t.g) return out.push(t);
      if (seen[t.g]) return undefined;
      seen[t.g] = true;
      return tabs.filter((x) => x.g === t.g).forEach((x) => out.push(x));
    });
    return out;
  }
  settle(ms) {
    if (this.pageEl) this.pageEl.scrollTop = 0;
    clearTimeout(this.loadT);
    this.loadT = setTimeout(() => { this.setState({ loading: false }); this.tell(); }, ms || 900);
    this.timers.push(this.loadT);
  }
  go(id) {
    const w = this.win(), c = this.cur();
    const hist = this.state.win === 'priv' || !SITES[id] ? this.state.hist : [id].concat(this.state.hist.filter((h) => h !== id));
    const tabs = w.tabs.map((t) => (t.k !== c.k ? t : Object.assign({}, t, this.at(t) === 'new' ? { stack: [id], i: 0 } : { stack: t.stack.slice(0, t.i + 1).concat(id), i: t.i + 1 })));
    this.put({ cur: w.cur, tabs }, this.calm({ loading: id[0] !== 'o' || !!SITES[id], hist, mark: -1, ask: -1, shot: -1, asIs: false, more2: false }));
    this.hush2(id[0] === 's' && this.asked(id).kind === 'ai' ? { id, n: 0 } : null);
    this.settle(id[0] === 's' ? 450 : 0);
    if (id[0] === 's' && this.asked(id).then.length) this.later(() => { const p = this.pageEl, m = p && p.querySelector && p.querySelector('[data-turn="true"]'); if (m && m.scrollIntoView) m.scrollIntoView({ block: 'start' }); }, 0);
  }
  visit(name) { // an Orbverse page: reuse its tab, else this one if it's an Orbverse page or empty, else a new tab
    const id = 'o:' + name, w = this.win(), at = this.at(this.cur());
    const same = w.tabs.find((t) => this.at(t).split('/')[0] === id.split('/')[0]);
    if (same) this.put({ tabs: w.tabs.map((t) => (t.k === same.k && this.at(t) !== id ? Object.assign({}, t, { stack: t.stack.slice(0, t.i + 1).concat(id), i: t.i + 1 }) : t)), cur: same.k }, this.calm({ split: null }));
    else if (at === 'new' || (at[0] === 'o' && !SITES[at])) this.go(id);
    else { const k = 't' + (++this.n); this.put({ tabs: w.tabs.concat({ k, stack: [id], i: 0 }), cur: k }, this.calm({ split: null })); }
    if (this.pageEl) this.pageEl.scrollTop = 0;
  }
  pick(k) {
    const w = this.win(), blank = this.at(w.tabs.find((x) => x.k === k)) === 'new', sp = this.state.split;
    this.byUser = true;
    this.put({ tabs: w.tabs, cur: k }, this.calm({ loading: false, focus: blank, q: '', split: sp && sp === k ? w.cur : sp }));
    if (this.pageEl) this.pageEl.scrollTop = 0;
    this.later(() => { const el = this.strip && this.strip.querySelector && this.strip.querySelector('[data-on="true"]'); if (el) this.strip.scrollLeft = el.offsetLeft - this.strip.clientWidth / 2; }, 0);
  }
  open(g, after) {
    const w = this.win(), k = 't' + (++this.n), t = { k, stack: ['new'], i: 0 };
    if (g) t.g = g;
    this.byUser = true;
    const i = after ? w.tabs.findIndex((x) => x.k === after) + 1 : w.tabs.length;
    this.put({ tabs: this.tidy(w.tabs.slice(0, i).concat(t, w.tabs.slice(i))), cur: k }, this.calm({ focus: true, q: '', loading: false, groups: g ? Object.assign({}, this.state.groups, { [g]: Object.assign({}, this.state.groups[g], { shut: false }) }) : this.state.groups }));
  }
  keep(test) { // close every tab that fails the test
    const w = this.win(), gone = w.tabs.filter((t) => !test(t)), tabs = w.tabs.filter(test);
    const closed = this.state.win === 'priv' ? this.state.closed : gone.map((t) => this.at(t)).filter((id) => SITES[id]).concat(this.state.closed).slice(0, 8);
    if (!tabs.length) {
      if (this.state.win === 'priv') return this.priv();
      const k = 't' + (++this.n); this.byUser = true;
      return this.put({ tabs: [{ k, stack: ['new'], i: 0 }], cur: k }, this.calm({ focus: true, q: '', loading: false, closed, split: null }));
    }
    const kept = this.state.kept.map((x) => (gone.some((t) => t.g === x.id) && !tabs.some((t) => t.g === x.id) ? Object.assign({}, x, this.state.groups[x.id], { ids: gone.filter((t) => t.g === x.id).map((t) => this.at(t)) }) : x));
    const i = w.tabs.findIndex((t) => t.k === w.cur), cur = tabs.some((t) => t.k === w.cur) ? w.cur : tabs[Math.min(i, tabs.length - 1)].k;
    const sp = this.state.split;
    return this.put({ tabs, cur }, this.calm({ loading: false, closed, kept, split: sp && sp !== cur && tabs.some((t) => t.k === sp) ? sp : null }));
  }
  shut(k) { return this.keep((t) => t.k !== k); }
  change(k, f, extra) { const w = this.win(); this.put({ cur: w.cur, tabs: this.tidy(w.tabs.map((t) => (t.k === k ? Object.assign({}, t, f) : t))) }, Object.assign({ panel: null }, extra)); }
  reopen() { const id = this.state.closed[0]; if (!id) return; const w = this.win(), k = 't' + (++this.n); this.put({ tabs: w.tabs.concat({ k, stack: [id], i: 0 }), cur: k }, this.calm({ closed: this.state.closed.slice(1) })); }
  regroup(k) {
    const g = 'g' + (++this.n), used = Object.keys(this.state.groups).map((x) => this.state.groups[x].hue), hue = Object.keys(HUES).find((h) => h !== 'Gray' && !used.includes(h)) || 'Gray';
    this.byUser = true;
    this.change(k, { g, pin: false }, { groups: Object.assign({}, this.state.groups, { [g]: { name: '', hue } }), panel: 'group', of: g, focus: false });
  }
  group(id, f) { this.setState({ groups: Object.assign({}, this.state.groups, { [id]: Object.assign({}, this.state.groups[id], f) }) }); }
  splitWith(k) {
    const w = this.win(), other = k || (w.tabs.find((t) => t.k !== w.cur && this.at(t) !== 'new') || {}).k;
    if (other && other !== w.cur) this.setState(this.calm({ split: other }));
  }
  step(d) {
    const c = this.cur(); if (!c.stack[c.i + d]) return;
    const w = this.win();
    this.put({ cur: w.cur, tabs: w.tabs.map((t) => (t.k === c.k ? Object.assign({}, t, { i: t.i + d }) : t)) }, this.calm({ loading: true, mark: -1, ask: -1, shot: -1, asIs: false, more2: false }));
    this.hush2(null);
    this.settle(c.stack[c.i + d][0] === 's' ? 300 : 0);
  }
  priv() {
    const k = 't' + (++this.n);
    this.byUser = true;
    if (this.state.win === 'priv') this.setState(this.calm({ win: 'main', priv: { tabs: [], cur: null }, loading: false, split: null }));
    else this.setState(this.calm({ win: 'priv', priv: { tabs: [{ k, stack: ['new'], i: 0 }], cur: k }, focus: true, q: '', loading: false, split: null }));
  }
  edit() { const s = this.site(this.at(this.cur())); this.byUser = true; this.setState(this.calm({ focus: true, up: true, q: s.asks || this.url(s), sel: 0 })); }
  show(panel, extra) { this.byUser = true; this.setState(this.calm(Object.assign({ panel }, extra))); }
  find() { this.byUser = true; this.setState(this.calm({ finding: true, fi: 0 })); }
  star() {
    const id = this.at(this.cur()), m = this.state.marks; if (!SITES[id]) return;
    this.setState({ marks: m.includes(id) ? m.filter((x) => x !== id) : [id].concat(m) });
  }
  save(name, size) {
    this.setState({ dls: [{ name, size, p: 0 }].concat(this.state.dls.filter((d) => d.name !== name)), saved: '' });
    const t = setInterval(() => {
      const d = this.state.dls.find((x) => x.name === name);
      if (!d || d.p >= 1) { clearInterval(t); return; }
      const p = Math.min(1, d.p + 0.05);
      this.setState({ dls: this.state.dls.map((x) => (x.name === name ? Object.assign({}, x, { p }) : x)), saved: p >= 1 ? name : '' });
      if (p >= 1) { clearInterval(t); this.later(() => this.setState({ saved: '' }), 4000); }
    }, 110);
    this.timers.push(t);
  }
  perm(name) { return this.state.perms[this.at(this.cur()) + ':' + name] || 'Ask'; }
  setPerm(name, v) { this.setState({ asking: false, perms: Object.assign({}, this.state.perms, { [this.at(this.cur()) + ':' + name]: v }) }); }
  zoom(d) { this.setState({ zoom: d ? clamp(this.state.zoom + d, 50, 200) : 100 }); }

  // Settings live in state.set, apart from the few that drive the window.
  read(key) {
    if (key === 'theme') return { dark: 'Dark', light: 'Light', system: 'System' }[this.mode()];
    if (key === 'tabs') return this.vert() ? 'On the side' : 'On top';
    if (key === 'zoom') return this.state.zoom + '%';
    return this.opt(key);
  }
  write(key, v) {
    if (key === 'theme') return this.setState({ theme: v.toLowerCase() });
    if (key === 'tabs') return this.setState({ vert: v === 'On the side' });
    if (key === 'zoom') return this.setState({ zoom: parseInt(v, 10) });
    return this.setState({ set: Object.assign({}, this.state.set, { [key]: v }) });
  }
  act(name) {
    if (name === 'start') return this.keep((t) => t.k !== this.win().cur);
    if (name === 'reset' || name === 'flagreset') return this.setState({ set: {} });
    if (name === 'cleardl') return this.setState({ dls: [] });
    if (name === 'wipe') return this.setState(Object.assign({ perms: this.opt('d:perm') ? {} : this.state.perms }, this.opt('d:hist') ? { hist: [], closed: [] } : {}, this.opt('d:dls') ? { dls: [] } : {}));
    if (name === 'retry') { const c = this.cur(); this.change(c.k, { stack: c.stack.slice(0, c.i).concat(this.at(c).split('|')[1] || 'ferry') }, { loading: true }); return this.settle(); }
    if (name === 'leave') return this.cur().i > 0 ? this.step(-1) : this.shut(this.cur().k);
    if (name === 'more') return this.setState({ more: true });
    if (/^(new|save)-/.test(name)) return name[0] === 'n' ? this.form(name.slice(4), -1) : this.keepForm(name.slice(5));
    if (name === 'extgone') return this.visit('extensions');
    return name ? this.visit(name) : undefined;
  }
  row(r) {
    const k = r.kind, on = k === 'toggle' && !!this.read(r.key), base = { isToggle: false, isPick: false, isGo: false, isBtn: false, isItem: false, isKv: false, isCols: false, isField: false, isTint: false, hasMore: false, hasIcon: !!r.icon, main: k !== 'cols', t: r.t, d: r.d || '', v: r.v || '', face: 'inherit', tone: 'var(--ink)', shutLabel: 'Remove ' + r.t, goLabel: (r.t + ' ' + (r.v || '')).trim() };
    if (r.icon) base.ic = icon(r.icon);
    if (r.more) Object.assign(base, { hasMore: true, moreLabel: 'Details, ' + r.t, more: () => this.visit(r.more) });
    if (k === 'field') return Object.assign(base, { isField: true, tone: 'var(--dim)', v: this.state.form[r.key] || '', ph: r.ph || '', type: (e) => this.setState({ form: Object.assign({}, this.state.form, { [r.key]: e.target.value }) }) });
    if (k === 'tint') { const d = this.theme() === 'dark' ? 1 : 0; return Object.assign(base, { isTint: true, dots: Object.keys(HUES).map((h) => { const on = this.opt('tint') === h; return { name: h === 'Gray' ? 'Grey' : h, hex: HUES[h][d], on: on ? 'true' : 'false', ring: on ? 'var(--sel)' : 'transparent', run: () => this.write('tint', h) }; }) }); }
    if (k === 'toggle') return Object.assign(base, { isToggle: true, on: on ? 'true' : 'false', track: on ? 'var(--ink)' : 'var(--off)', knob: on ? 'var(--base)' : 'var(--pop)', knobAt: on ? 'flex-end' : 'flex-start', run: () => this.write(r.key, !on) });
    if (k === 'pick') { const v = this.read(r.key) === undefined ? r.opts[0] : this.read(r.key); return Object.assign(base, { isPick: true, opts: r.opts.map((o) => this.seg(o, o === v, () => this.write(r.key, o))) }); }
    if (k === 'go') return Object.assign(base, { isGo: true, run: () => this.act(r.to) });
    if (k === 'btn') return Object.assign(base, { isBtn: true, b: r.b, bBg: r.t ? 'var(--fill)' : 'var(--ink)', bInk: r.t ? 'var(--ink)' : 'var(--base)', run: () => this.act(r.act) });
    if (k === 'item') return Object.assign(base, { isItem: true, v: r.v === '' ? '' : r.v || 'Open', run: r.run || (() => {}), shut: r.shut || (() => {}) });
    if (k === 'kv') return Object.assign(base, { isKv: true, tone: 'var(--dim)' });
    return Object.assign(base, { isCols: true, cells: r.c.map((t, i) => ({ t, grow: i ? 1 : 3, ink: r.head ? 'var(--dim)' : i ? 'var(--dim)' : 'var(--ink)' })) });
  }
  seg(name, on, run) { return { name, on: on ? 'true' : 'false', bg: on ? 'var(--sel)' : 'transparent', ink: on ? 'var(--ink)' : 'var(--dim)', run }; }
  kit(id, w) {
    const st = this.state, bits = id.slice(2).split('/'), name = bits[0], ql = st.pq.trim().toLowerCase();
    const hit = (r) => !ql || ((r.t || '') + ' ' + (r.d || '')).toLowerCase().includes(ql);
    const own = (ids, x) => ids.filter((i) => SITES[i]).map((i) => ({ kind: 'item', icon: SITES[i].icon, t: SITES[i].title, d: SITES[i].host, run: () => this.go(i), shut: () => this.setState({ [x]: st[x].filter((m) => m !== i) }) }));
    let p, sections, nav = null;
    if (name === 'settings') {
      const at = SETTINGS[bits[1]] ? bits[1] : 'appearance', all = Object.keys(SETTINGS);
      p = { title: ql ? 'Settings' : SETTINGS[at][0], find: 'Search settings', brand: !ql && at === 'about' };
      const mine = this.listed(at);
      sections = ql ? all.map((k) => S(SETTINGS[k][0], [].concat(...SETTINGS[k][1].map((s) => s.rows)))) : (mine.length ? [S('', mine)] : []).concat(SETTINGS[at][1]);
      nav = NAV.map((k) => { const on = !ql && (k === at || UNDER[at] === k); return { name: SETTINGS[k][0], on: on ? 'true' : 'false', ink: on ? 'var(--ink)' : 'var(--dim)', weight: on ? '500' : '400', run: () => this.visit('settings/' + k) }; });
    } else if (name === 'pages') {
      p = { title: 'Internal pages', find: 'Search pages' };
      sections = [S('For everyday use', ['settings', 'history', 'downloads', 'bookmarks', 'extensions', 'passwords', 'apps', 'clear', 'print', 'welcome', 'tasks', 'certificates', 'policy', 'flags', 'version', 'gpu'].map((k) => G('chrome://' + k, '', k, (PAGES[k] || { title: 'Settings' }).title))), S('For fixing and testing', SHARED.map((s) => G('orbverse://' + s[0], '', s[0], s[1])))];
    } else if (PAGES[name]) {
      p = PAGES[name]; sections = p.sections || [];
      if (name === 'extensions' && bits[1]) { p = Object.assign({}, p, EXTS[bits[1]] ? extPage(bits[1]) : EXTKEYS); sections = p.sections; }
      if (name === 'bookmarks') sections = [S('Bookmarks bar', own(st.marks, 'marks'))].concat(st.kept.length ? [S('Saved groups', st.kept.map((g) => ({ kind: 'item', icon: 'app-window', t: g.name, d: some(g.ids.length, '1 tab', 'tabs'), run: () => this.bring(g.id), shut: () => this.hoard(g.id) })))] : []);
      if (name === 'history') sections = [S('Today', own(st.hist, 'hist'))];
      if (name === 'downloads') sections = [S('', st.dls.map((d) => ({ kind: 'item', icon: 'file', t: d.name, d: d.p < 1 ? Math.round(d.p * 100) + '% of ' + d.size : d.size, v: d.p < 1 ? 'Pause' : 'Open', run: () => { if (d.p >= 1 && /\.pdf$/.test(d.name)) this.tab('d:' + d.name); }, shut: () => this.setState({ dls: st.dls.filter((x) => x.name !== d.name) }) })))];
    } else {
      const s = SHARED.find((x) => x[0] === name);
      p = { title: name, mono: true, acts: s ? [['Copy']] : [] };
      sections = [S('', s ? [V('Shows', s[1]), V('[NAME]', '[VALUE]'), V('[NAME]', '[VALUE]')] : [V('Page', 'Not found')], s ? 'Uses the shared layout, like chrome://version and chrome://gpu.' : '')];
    }
    sections = sections.map((s) => ({ h: s.h, d: ql ? '' : s.d || '', rows: s.rows.filter((r) => r.kind === 'cols' || hit(r)).map((r, i) => Object.assign(this.row(s.cols ? Object.assign({ head: i === 0 }, r) : r), p.mono ? { face: 'Geist Mono, monospace' } : {})) })).filter((s) => s.rows.length);
    const thin = w < 760;
    return { isKit: true, brand: !!p.brand, title: p.title, find: p.find || '', fq: st.pq, onFind: (e) => this.setState({ pq: e.target.value }), acts: (p.acts || []).map((a) => ({ name: a[0], run: () => this.act(a[1]) })), sections, none: sections.length ? '' : ql ? 'Nothing matches' : 'Nothing here yet', hasNav: !!nav, nav: nav || [], navW: thin ? '100%' : '170px', navDir: thin ? 'row' : 'column', isPrint: !!p.print, maxW: nav ? '960px' : p.print ? '900px' : '704px', colW: thin ? '260px' : p.print ? '360px' : '480px' };
  }

  matches() {
    const st = this.state, q = st.q.trim(), ql = q.toLowerCase(), w = this.win();
    const all = (ids, kind) => ids.filter((id) => SITES[id] && (SITES[id].title + ' ' + SITES[id].host).toLowerCase().includes(ql)).map((id) => ({ ic: icon(SITES[id].icon), title: SITES[id].title, host: SITES[id].host, kind, run: () => this.go(id) }));
    if (st.scope) {
      const c = st.scope;
      if (c.key === '@tabs') return w.tabs.map((t) => [t, this.site(this.at(t))]).filter((x) => x[0].k !== w.cur && (x[1].title + ' ' + x[1].host).toLowerCase().includes(ql)).map((x) => ({ ic: icon(x[1].icon), title: x[1].title, host: x[1].host, kind: 'Open tab', run: () => this.pick(x[0].k) }));
      if (c.key === '@bookmarks') return all(st.marks, 'Bookmark');
      if (c.key === '@history') return all(st.hist, 'History');
      return ql ? [{ ic: icon('search'), title: q, host: '', kind: c.name, run: () => this.go('w:' + c.host + '|' + q) }] : [];
    }
    if (!st.typed || !ql) return [];
    if (ql[0] === '@') return OWNCUTS.filter((c) => c.key.startsWith(ql)).map((c) => ({ ic: icon('search'), title: c.key, host: c.name, kind: 'Tab', run: () => this.enter(c) }));
    const has = (s) => (s.title + ' ' + s.host).toLowerCase().includes(ql);
    const row = (id, kind, run) => { const s = this.site(id); return { ic: icon(s.icon), title: s.title, host: s.host + (s.own ? s.path : ''), kind, run }; };
    if (/^(orbverse|chrome):\/\//.test(ql)) {
      const name = ql.split('://')[1].replace(/\/$/, ''), all = ['settings', 'pages'].concat(Object.keys(PAGES), SHARED.map((s) => s[0]));
      const alias = { 'password-manager': 'passwords', 'certificate-manager': 'certificates', 'chrome-urls': 'pages', about: 'pages', help: 'settings/about', intro: 'welcome' };
      return [alias[name] || name || 'pages'].concat(all.filter((x) => name && x.startsWith(name) && x !== name).slice(0, 5)).map((x) => row('o:' + x, 'Orbverse', () => this.visit(x)));
    }
    const out = w.tabs.filter((t) => t.k !== w.cur && this.at(t) !== 'new' && has(this.site(this.at(t)))).map((t) => row(this.at(t), 'Open tab', () => this.pick(t.k)));
    const seen = w.tabs.map((t) => this.at(t));
    st.marks.concat(st.hist).filter((id, i, a) => a.indexOf(id) === i && !seen.includes(id) && has(SITES[id])).forEach((id) => out.push(row(id, st.marks.includes(id) ? 'Bookmark' : 'History', () => this.go(id))));
    if (ql.length > 2) ['settings', 'history', 'downloads', 'bookmarks', 'extensions', 'passwords', 'flags', 'clear', 'tasks'].filter((x) => this.site('o:' + x).title.toLowerCase().includes(ql)).forEach((x) => out.push(row('o:' + x, 'Orbverse', () => this.visit(x))));
    const bare = q.replace(/^https?:\/\//, '');
    if (/^[^\s/]+\.[a-z]{2,}(\/\S*)?$/i.test(bare)) {
      const host = bare.split('/')[0].toLowerCase(), id = Object.keys(SITES).find((k) => SITES[k].host === host);
      return [{ ic: icon('arrow-right'), title: host, host: '', kind: 'Go', run: () => this.go(id || 'x:' + host) }].concat(out.filter((r) => r.host !== host));
    }
    const search = { ic: icon('search'), title: q, host: '', kind: 'Search', run: () => { const at = this.at(this.cur()); this.seek2(q, this.mid() && at[0] === 's' ? this.asked(at).kind : ''); } };
    const strong = out[0] && (out[0].host.startsWith(ql) || out[0].title.toLowerCase().startsWith(ql));
    const cut = this.cut(ql), list = strong ? out.concat(search) : [search].concat(out);
    if (cut) list.splice(1, 0, { ic: icon('search'), title: 'Search ' + cut.name, host: cut.host, kind: 'Tab', run: () => this.enter(cut) });
    return list;
  }
  segs(text, tick) {
    const q = this.state.finding ? this.state.fq.trim().toLowerCase() : '';
    const plain = (t) => ({ t, on: 'false', bg: 'transparent', ink: 'inherit' });
    if (!q) return [plain(text)];
    const out = [], low = text.toLowerCase();
    let i = 0;
    for (;;) {
      const j = low.indexOf(q, i);
      if (j < 0) { out.push(plain(text.slice(i))); return out; }
      if (j > i) out.push(plain(text.slice(i, j)));
      const on = tick.n++ === this.state.fi;
      out.push({ t: text.slice(j, j + q.length), on: on ? 'true' : 'false', bg: on ? '#FFB224' : '#FFE9B8', ink: '#171717' });
      i = j + q.length;
    }
  }
  hop(d) {
    const n = this.hits || 0; if (!n) return;
    this.setState({ fi: (this.state.fi + d + n) % n });
    this.later(() => this.seek(), 0);
  }
  seek() {
    const p = this.pageEl, m = p && p.querySelector && p.querySelector('span[data-on="true"]');
    if (m) p.scrollTop += m.getBoundingClientRect().top - p.getBoundingClientRect().top - p.clientHeight / 2;
  }
  menuAt(e, of) {
    e.preventDefault(); e.stopPropagation && e.stopPropagation();
    const r = this.root && this.root.getBoundingClientRect ? this.root.getBoundingClientRect() : { left: 0, top: 0, height: 760 };
    const tall = of === 'page' ? 430 : of === 'words' ? 420 : of === 'video' ? 330 : of === 'row' ? 230 : of[0] === 'g' ? 230 : of[0] === 'k' ? 130 : /^c\d+$/.test(of) ? 230 : /^res:/.test(of) ? 170 : 470;
    clearTimeout(this.hovT);
    this.show('ctx', { of, many: this.state.many.includes(of) ? this.state.many : [], x: clamp(e.clientX - r.left, 8, this.state.w - 280), y: Math.max(8, Math.min(e.clientY - r.top, r.height - tall)) });
  }
  ctx() {
    const st = this.state, of = st.of || 'page', w = this.win(), done = (f) => () => { this.setState({ panel: null }); if (f) f(); };
    if (of === 'page') return [['Back', 'Alt Left', () => this.step(-1)], ['Forward', 'Alt Right', () => this.step(1)], ['Reload', 'Ctrl R', () => { this.setState({ loading: true }); this.settle(); }], 0, ['Save as', 'Ctrl S', () => this.renderVals().savePage()], ['Print', 'Ctrl P', () => this.visit('print')], ['Cast', '', () => this.show('cast')], [st.plainly ? 'Leave reading mode' : 'Reading mode', '', () => this.setState({ plainly: !st.plainly })], ['Translate to English', ''], ['Copy link or QR code', '', () => this.show('share', { copied: false })], 0, ['View source', 'Ctrl U', () => this.source()], ['Inspect', 'Ctrl Shift I']].map((r) => this.line(r, done));
    if (of === 'row') return this.rowMenu().map((r) => this.line(r, done));
    if (of === 'video') return this.filmMenu().map((r) => this.line(r, done));
    if (of === 'words') return this.wordMenu().map((r) => this.line(r, done));
    if (/^c\d+$/.test(of)) return this.cutMenu(+of.slice(1)).map((r) => this.line(r, done));
    if (/^res:/.test(of)) return this.resultMenu(of.slice(4)).map((r) => this.line(r, done));
    if (of[0] === 'k') return this.keptMenu(of.slice(1)).map((r) => this.line(r, done));
    if (st.many.includes(of)) return this.manyMenu().map((r) => this.line(r, done));
    if (of[0] === 'g') {
      const g = st.groups[of]; if (!g) return [];
      return [[g.shut ? 'Unfold' : 'Fold', '', () => this.group(of, { shut: !g.shut })], ['Name and colour', '', () => this.show('group', { of })], ['New tab in group', '', () => this.open(of)], 0, this.moveLine(of), ['Ungroup', '', () => this.ungroup(of)], ['Close group', '', () => this.keep((t) => t.g !== of)]].map((r) => this.line(r, done));
    }
    const t = w.tabs.find((x) => x.k === of); if (!t) return [];
    const i = w.tabs.indexOf(t), others = Object.keys(st.groups).filter((g) => g !== t.g && w.tabs.some((x) => x.g === g));
    return [['New tab beside this', '', () => this.open(t.g, of)], ['Reload', 'Ctrl R'], ['Duplicate', '', () => { const k = 't' + (++this.n); this.put({ cur: k, tabs: this.tidy(w.tabs.slice(0, i + 1).concat(Object.assign({}, t, { k }), w.tabs.slice(i + 1))) }); }], [t.pin ? 'Unpin' : 'Pin', '', () => this.change(of, { pin: !t.pin, g: undefined })], [t.mute ? 'Unmute site' : 'Mute site', '', () => this.change(of, { mute: !t.mute })], 0]
      .concat([[t.g ? 'Take out of group' : 'Add to a new group', '', () => (t.g ? this.change(of, { g: undefined }) : this.regroup(of))]], others.map((g) => ['Add to ' + (st.groups[g].name || 'unnamed group'), '', () => this.change(of, { g, pin: false })]),
        [[st.split ? 'Close split view' : of === w.cur ? 'Split view' : 'Split view with this', '', () => (st.split ? this.setState({ split: null }) : this.splitWith(of === w.cur ? null : of))], ['Add to reading list', '', () => { const id = this.at(t); if (SITES[id] && !st.read.includes(id)) this.setState({ read: [id].concat(st.read) }); }], this.moveLine(of), 0,
          ['Close', 'Ctrl W', () => this.shut(of)], ['Close others', '', () => this.keep((x) => x.k === of || x.pin)], ['Close to the right', '', () => this.keep((x) => w.tabs.indexOf(x) <= i)]]).map((r) => this.line(r, done));
  }
  line(r, done) { return r === 0 ? { gap: true, t: '', k: '', run: () => {} } : { gap: false, t: r[0], k: r[1], run: done(r[2]) }; }
  ungroup(g) { const w = this.win(); this.put({ cur: w.cur, tabs: w.tabs.map((t) => (t.g === g ? Object.assign({}, t, { g: undefined }) : t)) }, { panel: null }); }
  onKey(e) {
    const mod = e.ctrlKey || e.metaKey, k = e.key.toLowerCase(), st = this.state, w = this.win();
    const act = (f) => { e.preventDefault(); f(); };
    if (mod && e.shiftKey) {
      const f = { n: () => this.priv(), o: () => this.visit('bookmarks'), a: () => this.show('tabs'), t: () => this.reopen(), b: () => this.write('bar', !this.opt('bar')), delete: () => this.visit('clear'), d: () => this.starAll() }[k];
      return f && act(f);
    }
    if (mod) {
      const f = { l: () => this.edit(), t: () => this.open(), w: () => this.shut(w.cur), f: () => this.find(), h: () => this.visit('history'), j: () => this.visit('downloads'), p: () => this.visit('print'), d: () => this.star(), n: () => this.newWindow(), s: () => this.renderVals().savePage(), u: () => this.source(), ',': () => this.visit('settings'), '=': () => this.zoom(10), '+': () => this.zoom(10), '-': () => this.zoom(-10), 0: () => this.zoom(0) }[k];
      if (f) return act(f);
      if (/^[1-9]$/.test(k)) { const t = k === '9' ? w.tabs[w.tabs.length - 1] : w.tabs[+k - 1]; return t && act(() => this.pick(t.k)); }
      return;
    }
    if (k === 'f11') return act(() => this.full(!st.full));
    if (e.altKey && e.shiftKey && k === 'n') return act(() => (st.split ? this.setState({ split: null }) : this.splitWith()));
    if (e.altKey && k === 'arrowleft') return act(() => this.step(-1));
    if (e.altKey && k === 'arrowright') return act(() => this.step(1));
    if (e.shiftKey && k === 'escape') return act(() => this.visit('tasks'));
    if (k === 'escape') return act(() => this.setState(this.calm(st.panel === 'more' ? { panel: 'menu' } : st.panel || st.focus || st.finding ? {} : { shot: -1 })));
    if (st.finding && e.target === this.findEl && k === 'enter') return act(() => this.hop(e.shiftKey ? -1 : 1));
    if (this.askEl && e.target === this.askEl && k === 'enter') return act(() => { if (!e.isComposing) this.askMore(st.more3); });
    if (st.panel === 'link' && k === 'enter' && e.target && e.target.tagName === 'INPUT') return act(() => this.keepLink());
    if ((st.panel === 'group' || st.panel === 'name') && k === 'enter') return act(() => this.setState({ panel: null }));
    if (st.focus && e.target === this.input) {
      const cut = k === 'tab' && !st.scope && this.cut(st.q.trim().toLowerCase());
      if (cut) return act(() => this.enter(cut));
      if (k === 'backspace' && st.scope && !st.q) return act(() => this.setState({ scope: null }));
      const rows = this.matches(), n = rows.length; if (!n) return;
      if (k === 'arrowdown') return act(() => this.setState({ sel: (st.sel + 1) % n }));
      if (k === 'arrowup') return act(() => this.setState({ sel: (st.sel - 1 + n) % n }));
      if (k === 'enter') return act(() => rows[Math.min(st.sel, n - 1)].run());
      return;
    }
    this.steer(k, e, act);
  }

  pane(id, d, w, tick, first) {
    let s = this.site(id);
    if (this.state.plainly && first && s.paras) s = Object.assign({}, s, { kind: 'note', bg: NEW.bg });
    const page = { bg: s.bg[d], ink: s.ink[d], dim: (s.dim || s.ink)[d], rule: (s.rule || s.ink)[d], title: s.title, isKit: false, isHush: false, isFault: false, isPrint: false, hasNav: false, nav: [], acts: [], sections: [], find: '', fq: '', none: '', warn: false, more: '', code: '', text: '', maxW: '704px', navW: '170px', navDir: 'column', colW: '480px', onFind: () => {}, ref: first ? this.pageRef : () => {}, round: '0', menu: (e) => this.menuAt(e, 'page'), results: [], paras: (s.paras || []).map((t) => ({ segs: this.segs(t, tick) })) };
    KINDS.forEach((k) => { page['is' + k[0].toUpperCase() + k.slice(1)] = s.kind === k; });
    if (page.isSearch) {
      const words = s.title.toLowerCase().split(/\s+/).filter((x) => x.length > 1);
      const score = (x) => words.filter((v) => (x.title + ' ' + x.host + ' ' + (x.paras || []).join(' ')).toLowerCase().includes(v)).length;
      page.results = Object.keys(SITES).sort((a, b) => score(SITES[b]) - score(SITES[a])).slice(0, 5).map((k) => ({ title: SITES[k].title, host: SITES[k].host, run: () => this.go(k) }));
    }
    page.n = {}; page.r = page.isResults ? this.results(id, d, w, first) : { kinds: [], ai: { turns: [] }, bones: [], mine: [], days: [], hours: [], spots: [], head: [], rest: [], strip: [], asks: [], lines: [], cards: [], news: [], kn: { facts: [] }, sh: {}, top: {} };
    if (page.isNew) { page.n = this.fresh(d, w, first); page.isHush = this.state.win === 'priv'; page.isNew = !page.isHush; if (page.isHush) Object.assign(page.n, { field: page.n.on ? 'var(--sel)' : 'var(--fill)', ink: 'var(--ink)', dim: 'var(--dim)', chip: 'var(--base)', mark: '', logoDark: !!this.opt('nlogo') && !!d, logoLight: !!this.opt('nlogo') && !d }); }
    this.extra(id, s, w, page);
    if (s.kind === 'kit') Object.assign(page, this.kit(id, w));
    if (s.kind === 'fault') {
      const f = FAULTS[s.fault], more = this.state.more;
      Object.assign(page, { isFault: true, title: f.title, text: f.text, code: f.code, warn: !!f.warn, more: more ? f.more : '', acts: f.acts.filter((a) => !(more && a[1] === 'more')).concat(more ? [[f.on, 'retry']] : []).map((a) => ({ name: a[0], run: () => this.act(a[1]) })) });
    }
    return page;
  }

  renderVals() {
    const st = this.state, th = this.theme(), d = th === 'dark' ? 1 : 0, w = this.win(), L = this.layout(), vert = this.vert();
    const c = this.cur(), id = this.at(c), s = this.site(id), real = id !== 'new', priv = st.win === 'priv', web = !!SITES[id];
    const tick = { n: 0 }, other = st.split && w.tabs.find((t) => t.k === st.split);
    const wide = st.w - (vert ? 220 : 0) - (st.side ? 300 : 0), two = !!other && st.w >= 640;
    const panes = [this.pane(id, d, two ? wide / 2 : wide, tick, true)];
    if (two) { panes.push(this.pane(this.at(other), d, wide / 2, { n: 0 }, false)); panes[0].round = '0 14px 0 0'; panes[1].round = '14px 0 0 0'; }
    this.hits = tick.n;
    const found = this.matches();
    const rows = found.map((r, i) => Object.assign({}, r, { bg: i === Math.min(st.sel, found.length - 1) ? 'var(--sel)' : 'transparent', enter: () => { if (this.state.sel !== i) this.setState({ sel: i }); } }));
    const id_ = (t) => this.at(t);
    const face = (t) => {
      const x = this.site(this.at(t)), on = t.k === w.cur, full = vert ? true : !t.pin && (L.full || on), half = two && t.k === st.split, sel = st.many.includes(t.k), loud = id_(t) === 'film' && st.play.on && !t.mute;
      return { ic: icon(x.icon), title: x.title, aria: x.title + (t.pin ? ', pinned' : '') + (t.mute ? ', muted' : '') + (sel ? ', picked' : ''), loud: loud && full, enter: (e) => this.point(e, t.k), on: on || half ? 'true' : 'false', bg: on || half || sel ? 'var(--fill)' : 'transparent', wide: full, muted: !!t.mute && full, w: (t.pin ? 36 : on ? L.on : L.full ? L.wide : 36) + 'px', pad: full ? '6px' : '10px', run: (e) => this.press(e, t.k), aux: (e) => { if (e.button === 1) this.shut(t.k); }, menu: (e) => this.menuAt(e, t.k), shut: () => this.shut(t.k), shutLabel: 'Close ' + x.title };
    };
    const segs = [];
    w.tabs.forEach((t) => {
      const last = segs[segs.length - 1];
      if (t.g && last && last.g === t.g) { last.all += 1; if (!last.closed) last.tabs.push(face(t)); return; }
      const g = t.g && st.groups[t.g], hex = g ? HUES[g.hue][d] : '';
      segs.push({ g: t.g, all: 1, closed: !!(g && g.shut), named: !!g, name: g ? g.name || 'Group' : '', color: hex || 'inherit', tint: g ? hex + (d ? '1F' : '1A') : 'transparent', aria: g ? (g.name || 'Group') + (g.shut ? ', folded' : '') : '', openAttr: g && g.shut ? 'false' : 'true', run: () => { const hides = w.tabs.some((x) => x.k === w.cur && x.g === t.g) && !g.shut, next = w.tabs.find((x) => x.g !== t.g); this.setState(Object.assign({ groups: Object.assign({}, st.groups, { [t.g]: Object.assign({}, g, { shut: !g.shut }) }) }, hides && next ? { [st.win]: { tabs: w.tabs, cur: next.k } } : {})); }, menu: (e) => this.menuAt(e, t.g), tabs: g && g.shut ? [] : [face(t)], count: '' });
    });
    segs.forEach((x) => { if (x.closed) x.count = String(x.all); });
    const dl = st.dls.find((x) => x.p < 1), loc = this.perm('Location'), starred = st.marks.includes(id), of = st.groups[st.of];
    const top = st.focus && !this.mid(), mid = this.opt('addr') === 'Centred';
    const link = (i) => ({ ic: icon(SITES[i].icon), title: SITES[i].title, host: SITES[i].host, run: () => this.go(i) });
    const tq = st.tq.trim().toLowerCase(), sees = (r) => !tq || (r.title + ' ' + r.host).toLowerCase().includes(tq);
    const side = { reading: st.read, marks: st.marks, hist: st.hist }[st.side] || [];
    return Object.assign(this.moreVals(d, id), this.tabVals(), this.siftVals(), {
      theme: th, panes, pots: POTS, segs, paneGap: two ? '8px' : '0', rootRef: this.rootRef, stripRef: this.stripRef, inputRef: this.inputRef, findRef: this.findRef,
      onKey: (e) => this.onKey(e), onTop: !vert && !(st.app && !priv), onSide: vert && !(st.app && !priv), stripW: L.room + 'px',
      noBack: c.i === 0, noFwd: c.i >= c.stack.length - 1, back: () => this.step(-1), forward: () => this.step(1),
      loading: st.loading, idle: !st.loading, reloadLabel: st.loading ? 'Stop' : 'Reload',
      reload: () => { if (st.loading) this.setState({ loading: false }); else if (real) { this.setState({ loading: true }); this.settle(); } },
      fieldBg: top ? 'var(--sel)' : 'var(--fill)', focus: top, rest: !top && !mid, blank: !real, centred: !top && mid, reloadOut: !mid, fieldPad: !top && mid ? '0 5px' : '0 14px 0 6px', cText: s.asks || (real ? s.host.replace(/^www\./, '') : 'Search or enter address'), cInk: real ? 'var(--ink)' : 'var(--dim)', cLock: real && !s.own && !s.http && s.kind !== 'fault', cWarn: real && (!!s.http || (s.kind === 'fault' && s.fault === 'cert')), cPriv: priv, cFind: !real || !!s.asks, cLoc: ['Allow', 'Once'].includes(loc), cSide: (['Allow', 'Once'].includes(loc) ? 56 : 26) + 'px', siteX: mid ? 'calc(50% - 174px)' : '120px', askX: mid ? 'calc(50% - 160px)' : '0', host: s.host, path: s.path, addrLabel: real ? 'Address: ' + this.url(s) : 'Search or enter address',
      tune: !mid && real && !s.http && !s.own && !st.focus && !priv && s.kind !== 'fault', inset: real && !s.own && !st.focus && s.kind !== 'fault' ? '2px' : '10px',
      q: st.q, onType: (e) => this.setState({ q: e.target.value, typed: true, sel: 0 }), focusField: () => this.edit(), onBlur: () => this.setState({ focus: false, typed: false }), hold: (e) => e.preventDefault(),
      isPriv: priv && (top || !mid), insecure: !mid && !!s.http && !st.focus, secure: real && !s.http, usesLoc: !mid && !st.focus && ['Allow', 'Once'].includes(loc), siteName: s.host,
      suggest: top && rows.length > 0, rows,
      asking: st.asking, answers: [['Block', 'Block'], ['This time', 'Once'], ['Always', 'Allow']].map((a) => ({ name: a[0], run: () => { if (Date.now() - (this.askedAt || 0) > 500) this.setPerm('Location', a[1]); } })),
      newTab: () => this.open(), togglePriv: () => this.priv(), closeWindow: () => this.closeWin(), privLabel: priv ? 'Close private window' : 'Private window',
      hasDl: !!dl || !!st.saved, dlW: (dl ? Math.max(2, Math.round(dl.p * 16)) : 16) + 'px', dlLabel: dl ? 'Downloading ' + dl.name : 'Saved ' + st.saved,
      hasBar: !!this.opt('bar') && !st.app, hasHome: !!this.opt('home'), goHome: () => this.go('new'), toggleRead: () => this.setState({ plainly: !st.plainly, panel: null }), readLabel: st.plainly ? 'Leave reading mode' : 'Reading mode', barItems: st.marks.map(link),
      panel: !!st.panel, menuOn: st.panel === 'menu' ? 'true' : 'false', toggleMenu: () => this.show(st.panel ? null : 'menu'), toMenu: () => this.show('menu'), shutPanel: () => this.setState({ panel: null }), shutPanelCtx: (e) => { e.preventDefault(); this.setState({ panel: null }); },
      isMenu: st.panel === 'menu', isMore: st.panel === 'more', isTabs: st.panel === 'tabs', isSite: st.panel === 'site' && real, isGroup: st.panel === 'group' && !!of, isCtx: st.panel === 'ctx',
      showMore: () => this.show('more'), showHist: () => this.visit('history'), showDls: () => this.visit('downloads'), showMarks: () => this.visit('bookmarks'), showPw: () => this.visit('passwords'), showExt: () => this.visit('extensions'), showPrint: () => this.visit('print'), showSet: () => this.visit('settings'), showSites: () => this.visit('settings/sites'), showClear: () => this.visit('clear'), showTasks: () => this.visit('tasks'), showAbout: () => this.visit('settings/about'), showTabs: () => this.show('tabs'), showSite: () => this.show('site'), openFind: () => this.find(),
      showReading: () => this.setState({ side: 'reading', panel: null }), toggleSplit: () => { if (st.split) this.setState({ split: null, panel: null }); else this.splitWith(); }, splitLabel: st.split ? 'Close split view' : 'Split view', toggleVert: () => this.setState({ vert: !vert, panel: null }), vertLabel: vert ? 'Tabs on top' : 'Tabs on the side',
      zoomText: st.zoom + '%', zoomIn: () => this.zoom(10), zoomOut: () => this.zoom(-10), zoomReset: () => this.zoom(0),
      toggleStar: () => this.star(), starLabel: starred ? 'Remove bookmark' : 'Bookmark this page',
      tq: st.tq, onTabFind: (e) => this.setState({ tq: e.target.value }),
      found: [{ h: 'Open', rows: w.tabs.map((t) => { const x = this.site(this.at(t)); return { ic: icon(x.icon), title: x.title, host: x.host, run: () => this.pick(t.k) }; }).filter(sees) }, { h: 'Recently closed', rows: (priv ? [] : st.closed).map(link).filter(sees) }].filter((x) => x.rows.length),
      hasSide: !!st.side && st.w >= 760, closeSide: () => this.setState({ side: null }), sideRows: side.map(link), sideTabs: [['Reading list', 'reading'], ['Bookmarks', 'marks'], ['History', 'hist']].map((x) => this.seg(x[0], st.side === x[1], () => this.setState({ side: x[1] }))),
      popX: (st.panel === 'group' && !st.x ? 120 : clamp(st.x, 8, st.w - 272)) + 'px', popY: st.y + 'px', ctxW: '264px', ctx: st.panel === 'ctx' ? this.ctx() : [],
      gName: of ? of.name : '', onGName: (e) => this.group(st.of, { name: e.target.value }),
      gHues: of ? Object.keys(HUES).map((h) => ({ name: h, hex: HUES[h][d], on: h === of.hue ? 'true' : 'false', ring: h === of.hue ? 'var(--off)' : 'transparent', run: () => this.group(st.of, { hue: h }) })) : [],
      gActs: of ? [['New tab in group', () => this.open(st.of)], ['Move to a new window', () => this.moveTo(null, this.moving(st.of))], [st.kept.some((x) => x.id === st.of) ? 'Stop saving' : 'Save to the bookmarks bar', () => this.hoard(st.of)], ['Ungroup', () => this.ungroup(st.of)], ['Close group', () => this.keep((t) => t.g !== st.of)]].map((a) => ({ t: a[0], run: a[1] })) : [],
      permRows: ['Location', 'Camera', 'Microphone', 'Notifications'].map((name) => ({ name, opts: ['Ask', 'Allow', 'Block'].map((v) => this.seg(v, this.perm(name) === v || (v === 'Allow' && this.perm(name) === 'Once'), () => this.setPerm(name, v))) })),
      dlTide: () => this.save('tide-table-2027.pdf', '2 MB'), dlNorth: () => this.save('winter-64n.zip', '48 MB'),
      askLoc: () => { if (loc === 'Ask') { this.askedAt = Date.now(); this.setState(this.calm({ asking: true })); } }, locLabel: loc === 'Ask' ? 'Show tides near me' : loc === 'Block' ? 'Location is blocked' : 'Showing tides near you',
      finding: st.finding, fq: st.fq, onFind: (e) => { this.setState({ fq: e.target.value, fi: 0 }); this.later(() => this.seek(), 0); },
      fcount: st.fq.trim() ? (tick.n ? (st.fi + 1) + ' of ' + tick.n : 'None') : '', fprev: () => this.hop(-1), fnext: () => this.hop(1), fclose: () => this.setState({ finding: false, fq: '' })
    });
  }
}
