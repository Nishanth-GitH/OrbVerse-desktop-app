// Orbverse 1 as it is built in code (docs/DESIGN.md, "Prototype update 2026-12-28 (matches v1 code)").
// Loads after extra.js and changes only what the v1 code does differently from the first design:
// the new tab prompt box, Google as the search engine, the menu, link preview, default browser,
// Settings from the security, speed and media work, the speed report, and the ad blocker on by default.

const V1 = { made: 0 };
const ENGINES = ['Google', 'Bing', 'DuckDuckGo', 'Brave', 'Ecosia', 'Perplexity'];
// Stand-ins for Google's own suggestions. The real list comes from Google as you type (Settings, Search).
const SUGG = ['spotify', 'speed test', 'staples', 'stackoverflow', 'social security', 'stoneware glaze recipes', 'spring tides 2027', 'tide times today', 'tide tables', 'tides and the moon', 'tidelines', 'weather', 'weather tomorrow', 'what time is it', 'why do tides lag the moon', 'winter solstice', 'winter 64 north', 'ferry times', 'ferry to the islands', 'kiln temperature', 'kiln wash', 'rye bread', 'rye sourdough starter', 'night radio', 'news', 'netflix', 'maps', 'harbour', 'harbour time', 'how a harbour keeps time', 'how tall is everest', 'old maps 1890', 'old survey maps', 'quiet grid', 'quad9'];
const SHIELD = { tide: 14, north: 9, kiln: 6, maps: 3, grid: 4, rye: 11, wave: 7, ferry: 5, film: 12 };

// The ad blocker is on from the first start, so the shield shows on every web page.
if (START && START.ab === undefined) START.ab = { auto: true };

Object.assign(DEFAULTS, {
  engine: 'Google', suggest: true, gclean: false, lprev: true,
  fp: 'Standard', strip: true, utm: false, safe: true, enh: true, enhs: false, dns: 'On', dnsp: 'Quad9', breach: true, 'x:cookies': false, 'x:hist': false, 'x:cache': false,
  memory: true, soon: 'Balanced', energy: true, energyWhen: 'When the battery is low', preload: true, widevine: true, 'c:Protected content': 'Allow'
});

// Settings, Search (search/0006): Google first, suggestions on, Clean results off and only with Google.
Object.defineProperty(SETTINGS, 'search', { enumerable: true, configurable: true, get() {
  const me = V1.me, google = !me || me.opt('engine') === 'Google';
  return ['Search', [S('', [P('Search engine', 'engine', ENGINES, 'Used in the address bar and on the new tab page'),
    T('Show search suggestions', 'suggest', 'What you type in the address bar is sent to your search engine (Google by default) to suggest searches. Turn off to send nothing until you press Enter.')]
    .concat(google ? [T('Clean results (Web view)', 'gclean', 'Google shows only web links, without AI Overviews or extra panels. Uses Google’s own Web view.')] : [],
      [G('Site shortcuts', '', 'settings/shortcuts', 'Type a short word, then Tab, to search one site')]))]];
} });

// Settings, Appearance: link preview (linkpreview/0005).
SETTINGS.appearance[1][0].rows.push(T('Preview links with Alt+click', 'lprev', 'Shows the page over the one you’re on. Open it in a tab, or press Esc to close it.'));

// Settings, Privacy (security phase 2, 0020; ad blocker 0008; clear on exit 0019).
SETTINGS.privacy = ['Privacy', [
  S('', [G('Ad blocker', 'On, Standard', 'settings/adblock'), G('Delete browsing data', '', 'clear'), P('Cookies from other sites', 'cookies', ['Block', 'Block in private', 'Allow']), G('Site settings', '', 'settings/sites')]),
  S('Protections', [P('Fingerprinting protection', 'fp', ['Off', 'Standard', 'Strict'], 'Makes tiny changes to what sites can measure about your device, different on every site. Strict also hides fonts that not every computer has.'),
    T('Remove tracking from links', 'strip', 'Removes identifiers such as fbclid and gclid from links you open'), T('Also remove campaign tags (utm_)', 'utm', 'Can break some newsletter and shopping links'),
    G('Sites with protections turned off', 'No sites', null, 'Change this for a site in the lock menu of the address bar')]),
  S('Security', [T('Warn about dangerous sites', 'safe', 'Uses phishing and malware lists that the ad blocker downloads. Nothing about the sites you visit is sent.'),
    T('Enhanced security', 'enh', 'Turns off risky speed-ups on sites you haven’t visited before. Sites you use often run at full speed.'),
    T('Strict: no JavaScript compiler on unfamiliar sites', 'enhs', 'Stronger protection. Sites you haven’t visited before can be much slower.'),
    P('Secure DNS', 'dns', ['On', 'Strict', 'Off'], 'Encrypts the names of sites you visit when Orbverse looks them up. Strict never falls back.'),
    P('Secure DNS provider', 'dnsp', ['Quad9', 'Cloudflare', 'Mullvad', 'NextDNS'], 'Quad9 also blocks known dangerous sites. For another provider, use Security, Use secure DNS.'),
    T('Check passwords for breaches', 'breach', 'Password Checkup looks up your saved passwords with Have I Been Pwned. Only the start of a scrambled form of each password leaves this device.'),
    G('Certificates', '', 'certificates'), G('Security keys', '', 'settings/keys')]),
  S('Delete when Orbverse closes', [T('Cookies and other site data', 'x:cookies'), T('Browsing and download history', 'x:hist'), T('Cached images and files', 'x:cache')])]];

// Site settings: Protected content has its own page with the Widevine switch (media/0003).
SETTINGS.sites[1][1].rows = SETTINGS.sites[1][1].rows.map((r) => (r.t === 'Protected content' ? G('Protected content', 'Netflix, Prime Video…', 'settings/protected') : r));
SETTINGS.protected = ['Protected content', [
  S('', [T('Play protected video (Netflix, Prime Video…)', 'widevine', 'Downloads Widevine from Google and keeps it up to date. Turn off to stop contacting Google for it and remove it; video already playing keeps working until you restart Orbverse.')]),
  S('', [P('Sites can play protected content', 'c:Protected content', ['Allow', 'Block'])], 'Chromium’s own choice for this profile. It still applies while Widevine is installed.')]];

// Settings, Performance (speed round 2: 0004, 0007, 0009, 0011).
const SOON = { Later: 'After 4 hours', Balanced: 'After 1 hour (recommended)', Sooner: 'After 15 minutes' };
SETTINGS.performance = ['Performance', [
  S('', [T('Memory saver', 'memory', 'Puts tabs you aren’t using to sleep, so the tab you’re on has more memory'), Object.assign(P('How soon', 'soon', ['Later', 'Balanced', 'Sooner']), { dyn() { return SOON[this.opt('soon')] || ''; } }),
    G('Keep these sites awake', '2 sites', 'settings/awake', 'Sleeping never applies to these sites')]),
  S('', [T('Energy saver', 'energy', 'Fewer effects and less background work, to save battery'), Object.assign(P('Turn on', 'energyWhen', ['When the battery is low', 'When unplugged']), { dyn() { return this.opt('energyWhen') === 'When unplugged' ? '' : '20 % or lower'; } })]),
  S('', [T('Preload pages', 'preload', 'Sites can tell what you might open. Paused on metered connections.'), G('Speed report', '', 'speed-report', 'Startup time, memory and sleeping tabs on this PC')])]];
SETTINGS.awake = ['Keep these sites awake', [S('', [I('radio', 'longwave.example', 'Added from the tab menu', ''), I('map', 'oldmaps.example', 'Added from the speed report', ''), B('', 'Add a site')], 'Sleeping never applies to these sites. Right-click a tab, then Keep this site awake, to add one.')]];

// Languages: no translation in Orbverse 1 (it needs Google's service).
SETTINGS.languages[1][0].rows = SETTINGS.languages[1][0].rows.filter((r) => r.key !== 'translate');
Object.assign(UNDER, { protected: 'privacy', awake: 'performance' });

// The welcome page as built (defaultbrowser/0005): one "Default browser" row, then Start browsing.
Object.defineProperty(PAGES.welcome, 'sections', { configurable: true, get() {
  const row = V1.made === 0 ? B('Default browser', 'Make default', 'Links in other apps open in Orbverse', 'mkdefault')
    : V1.made === 1 ? B('Default browser', 'Make default', 'Windows Settings is open. Choose Orbverse there.', 'mkdefault')
      : G('Default browser', 'Orbverse is default', null);
  return [S('Make it yours', [row]), S('', [B('', 'Start browsing', '', 'start')])];
} });

// chrome://speed-report (speed/0011). The numbers are examples.
PAGES['speed-report'] = { icon: 'gauge', title: 'Speed report', acts: [['Copy report', 'noop'], ['Refresh', 'noop']], sections: [
  S('Startup', [V('Window shown', '0.41 s'), V('First page shown', '0.68 s')]),
  S('Page loads', [V('First content, average', '0.36 s'), V('Main content, average', '0.94 s')], '23 pages since start'),
  S('Tab memory', [V('4 awake tabs', '318 MB')]),
  S('Sleeping tabs', [I('map', 'Survey sheets, 1890', 'oldmaps.example', 'Keep awake'), I('ship', 'Before you cross', 'ferry.example', 'Keep awake')], '210 MB freed'),
  S('Kept awake', [I('radio', 'The night programme', 'longwave.example', 'Let sleep')]),
  S('Blocked by the ad blocker', [V('This week', '612 ads, 398 trackers, 31 cookie notices'), V('Ads, all time', '4,812'), V('Trackers, all time', '2,906'), V('Cookie notices, all time', '214')]),
  S('', [G('Performance settings', '', 'settings/performance')], 'Measured on this PC. Nothing is sent anywhere.')] };

// Right-click a link: "Preview link" sits under "Open in split view" while previews are on (linkpreview/0004).
const LINKMENU = (me) => [['Open in a new tab', '', () => me.aside({ id: me.lt || 'north' })], ['Open in a new window'], ['Open in a private window'], ['Open in split view']]
  .concat(me.opt('lprev') ? [['Preview link', '', () => me.peek(me.lt || 'ferry')]] : [], [0, ['Save link as'], ['Copy link'], ['Copy link text'], 0, ['Inspect', 'Ctrl Shift I']]);

const V1_EXTEND = MORE.extend, V1_CARD = MORE.card, V1_CTX = MORE.ctx, V1_EXTRA = MORE.extra;
const V1_FRESH = TAB.fresh;
const GO_ROWS = { 'Manage workspaces': 'workspaces', 'Manage profiles': 'profiles', 'Ad blocker settings': 'settings/adblock', 'Manage addresses': 'settings/addresses', 'All downloads': 'downloads' };

Object.assign(MORE, {
  ntp() { return this.mid() && this.at(this.cur()) === 'new'; },
  submit(q, mode) { const t = q.trim(); if (t) this.go('g:' + t + (mode === 'ai' ? '~~ai' : '')); },
  peek(id) { this.setState({ lp: id, panel: null }); },
  promote() { // "Open in tab": the previewed page moves into a tab right after this one
    const id = this.state.lp, w = this.win(), k = 't' + (++this.n), i = w.tabs.findIndex((t) => t.k === w.cur) + 1;
    this.put({ tabs: this.tidy(w.tabs.slice(0, i).concat({ k, stack: [id], i: 0 }, w.tabs.slice(i))), cur: k }, { lp: null, panel: null });
  },
  linkRun(id) { return (e) => { if (e && e.preventDefault) e.preventDefault(); if (e && e.altKey && this.opt('lprev')) this.peek(id); else this.go(id); }; },
  linkMenu(id) { return (e) => { this.lt = id; this.menuAt(e, 'link'); }; },
  site(id) {
    if (id && id[0] === 'g' && id[1] === ':') { // Google's own results page; AI Mode is udm=50, Clean results udm=14
      const [q, kind] = id.slice(2).split('~~'), ai = kind === 'ai';
      return { bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#5E5E5E', '#A0A0A0'], icon: 'search', host: 'www.google.com', path: '/search?q=' + encodeURIComponent(q).replace(/%20/g, '+') + (ai ? '&udm=50' : this.opt('gclean') ? '&udm=14' : ''), title: q + (ai ? ' - AI Mode' : ' - Google Search'), kind: 'search', gq: q, gai: ai };
    }
    return Component.prototype.site.call(this, id);
  },
  matches() {
    const st = this.state, q = st.q.trim(), ql = q.toLowerCase();
    if (this.ntp()) { // the prompt box's list: Ask AI Mode (or Search Google), Google's suggestions, then history
      if (!st.typed || !q || st.win === 'priv') return [];
      const ai = (st.nmode || 'ai') === 'ai', engine = this.opt('engine');
      const first = { ic: icon(ai ? 'sparkle' : 'search'), lead: ai ? 'Ask AI Mode: ' : 'Search ' + engine + ': ', strong: q, hint: '', ntp: true, run: () => this.submit(q, ai ? 'ai' : 'search') };
      const sugg = this.opt('suggest') ? SUGG.filter((s) => s.startsWith(ql) && s !== ql).slice(0, 5).map((s) => ({ ic: icon('search'), lead: '', strong: s, hint: '', ntp: true, run: () => this.submit(s, ai ? 'ai' : 'search') })) : [];
      const seen = st.hist.filter((id) => SITES[id] && (SITES[id].host.startsWith(ql) || SITES[id].title.toLowerCase().split(/\W+/).some((x) => x.startsWith(ql)))).slice(0, 1)
        .map((id) => ({ ic: icon('clock'), lead: '', strong: SITES[id].host + ' — ' + SITES[id].title, hint: 'History', ntp: true, run: () => this.go(id) }));
      return [first].concat(sugg.slice(0, 3), seen, sugg.slice(3)).slice(0, 6).map((r) => Object.assign(r, { title: r.lead + r.strong, host: '', kind: r.hint }));
    }
    const rows = Component.prototype.matches.call(this);
    // Address bar: the search row goes to Google, and Google's suggestions follow it.
    const i = rows.findIndex((r) => r.kind === 'Search');
    if (i >= 0 && !st.scope) {
      const engine = this.opt('engine');
      rows[i] = Object.assign({}, rows[i], { kind: engine + ' Search', run: () => this.submit(q, 'search') });
      const more = this.opt('suggest') ? SUGG.filter((s) => s.startsWith(ql) && s !== ql).slice(0, 3).map((s) => ({ ic: icon('search'), title: s, host: '', kind: '', run: () => this.submit(s, 'search') })) : [];
      rows.splice(i + 1, 0, ...more);
    }
    return rows.map((r) => Object.assign({ lead: '', strong: r.title, tail: '' }, r));
  },
  onKey(e) {
    const st = this.state, k = e.key.toLowerCase();
    if (st.lp && k === 'escape') { e.preventDefault(); return this.setState({ lp: null }); }
    if (st.abp && k === 'escape') { e.preventDefault(); return this.setState({ abp: false }); }
    if (st.focus && e.target === this.input && this.ntp() && k === 'enter' && !this.matches().length) { e.preventDefault(); return this.submit(st.q, st.nmode || 'ai'); }
    return Component.prototype.onKey.call(this, e);
  },
  act(name) {
    if (name === 'noop') return undefined;
    if (name === 'mkdefault') { V1.made = 1; this.setState({}); this.later(() => { V1.made = 2; this.setState({}); }, 1600); return undefined; }
    return Component.prototype.act.call(this, name);
  },
  row(r) { const o = Component.prototype.row.call(this, r); if (r.dyn) o.d = r.dyn.call(this); return o; },
  extra(id, s, w, page) {
    page = V1_EXTRA.call(this, id, s, w, page);
    const d = this.theme() === 'dark' ? 1 : 0;
    if (s.gq !== undefined) { // a stand-in for Google's page: the prototype doesn't draw it
      page.title = s.gq;
      page.gnote = (s.gai ? 'Orbverse opens Google’s AI Mode page here (google.com, udm=50).' : 'Orbverse opens Google’s own results page here' + (this.opt('gclean') ? ', in its Web view (udm=14).' : '.')) + ' This prototype doesn’t draw Google’s pages, so the links below are stand-ins. Alt+click one to preview it.';
      page.gbox = d ? '#1F1F1F' : '#F2F2F2';
    }
    if (page.isSearch) {
      const words = page.title.toLowerCase().split(/\s+/).filter((x) => x.length > 1);
      const score = (x) => words.filter((v) => (x.title + ' ' + x.host + ' ' + (x.paras || []).join(' ')).toLowerCase().includes(v)).length;
      page.results = Object.keys(SITES).sort((a, b) => score(SITES[b]) - score(SITES[a])).slice(0, 5).map((k) => ({ title: SITES[k].title, host: SITES[k].host, run: this.linkRun(k), menu: this.linkMenu(k) }));
    }
    page.lnk = !!page.isArticle;
    page.links = page.isArticle ? ['ferry', 'wave', 'rye'].map((k) => ({ t: SITES[k].title, run: this.linkRun(k), menu: this.linkMenu(k) })) : [];
    if (page.isHush) Object.assign(page.n, { field: 'var(--fill)', chips: 'var(--base)' });
    return page;
  },
  ctx() {
    const st = this.state, of = st.of || 'page', done = (f) => () => { this.setState({ panel: null }); if (f) f(); };
    if (of === 'link') return LINKMENU(this).map((r) => this.line(r, done));
    const rows = V1_CTX.call(this);
    if (of === 'page') return rows.filter((r) => !/^Translate/.test(r.t));
    const t = this.win().tabs.find((x) => x.k === of);
    if (t && !st.many.includes(of)) { // speed/0008: after Mute site
      const i = rows.findIndex((r) => /mute site/i.test(r.t)), host = this.site(this.at(t)).host, awake = (st.awake || []).includes(host);
      if (i >= 0) rows.splice(i + 1, 0, this.line([awake ? 'Let this site sleep' : 'Keep this site awake', '', () => this.setState({ awake: awake ? st.awake.filter((x) => x !== host) : (st.awake || []).concat(host), sleep: awake ? ((st.sleep || []).includes(of) || of === this.win().cur ? st.sleep || [] : (st.sleep || []).concat(of)) : (st.sleep || []).filter((x) => x !== of) })], done));
    }
    return rows;
  },
  card(c, d, geo) {
    const o = V1_CARD.call(this, c, d, geo), drop = () => this.setState({ pops: (this.state.pops || []).filter((x) => x !== c), abp: c.abp ? false : this.state.abp, panel: c.panelCard ? null : this.state.panel });
    (c.rows || []).forEach((r, i) => { const to = r && (r.to || GO_ROWS[r.t]); if (to && o.rows[i]) o.rows[i].run = () => { this.setState({ pops: [], abp: false, panel: null }); this.visit(to); }; });
    o.btns.forEach((b) => { b.run = drop; });
    o.shut = drop;
    return o;
  },
  extend(v) {
    const st = this.state, id = this.at(this.cur());
    let out;
    if (st.ab && st.ab.auto) { // a count for each sample site
      const keep = this.state;
      this.state = Object.assign({}, keep, { ab: this.opt('ab') ? { n: SHIELD[id] || 7, open: !!keep.abp, off: this.protOff() } : null });
      try { out = V1_EXTEND.call(this, v); } finally { this.state = keep; }
    } else out = V1_EXTEND.call(this, v);
    v = out;
    V1.me = this;
    const d = this.theme() === 'dark' ? 1 : 0, vert = this.vert(), s = this.site(id);
    v.cShieldRun = () => this.setState({ abp: !this.state.abp, panel: null });
    if (st.abp && st.ab && st.ab.auto && !st.panel && v.cShield) {
      const n = SHIELD[id] || 7;
      v.pops = v.pops.concat(this.card({ abp: true, at: 'barRight', w: 340, title: s.host, text: 'Ads and trackers are blocked', headToggle: true, stats: [[String(Math.ceil(n * 0.6)), 'Ads'], [String(Math.floor(n * 0.4)), 'Trackers'], ['0', 'Cookie notices']], rows: [{ ic: 'shield', t: 'Blocking', opts: ['Standard', 'Aggressive'], pick: 'Standard' }, { ic: 'code', t: 'Block scripts', toggle: false }, 0, { ic: 'shield-check', t: 'Blocked so far', k: '7,932', go: true, to: 'speed-report' }, { ic: 'wrench', t: 'Something not working?', go: true }, { ic: 'settings', t: 'Ad blocker settings', go: true, to: 'settings/adblock' }] }, d, { barL: 0, barR: st.w - 8 - 32 - 8, mid: st.w / 2 }));
    }
    // The NTP prompt box rows: the selected first row shows the Enter hint.
    v.rows.forEach((r, i) => { r.tail = r.ntp ? (i === 0 ? (i === Math.min(st.sel, v.rows.length - 1) ? 'Enter' : '') : r.hint) : ''; });
    // Exit is in the menu (ui/0005).
    v.quitApp = () => { this.setState({ panel: null }); this.say('Exit closes every Orbverse window'); };
    // Link preview card, centred over the page, about 80 % of it.
    if (st.lp) {
      const p = this.site(st.lp), left = vert ? 220 : 0, room = st.w - left - (st.side ? 300 : 0), cw = Math.max(360, Math.min(1200, Math.round(room * 0.8))), top = st.full ? 0 : 84;
      v.lp = { show: true, aria: 'Preview of ' + p.host, host: p.host, title: p.title, bg: p.bg[d], ink: p.ink[d], face: p.kind === 'article' ? 'Newsreader, Georgia, serif' : 'Geist, Arial, sans-serif', paras: (p.paras || ['A page from ' + p.host + '.']).slice(0, 4),
        x: Math.round(left + (room - cw) / 2) + 'px', w: cw + 'px', y: 'calc(' + top + 'px + (100% - ' + top + 'px) * 0.08)', h: 'calc((100% - ' + top + 'px) * 0.84)', open: () => this.promote(), shut: () => this.setState({ lp: null }) };
    } else v.lp = { show: false, paras: [] };
    v.future = !!(v.panes[0] && v.panes[0].isResults);
    return v;
  }
});

TAB.fresh = function (d, w, first) {
  const n = V1_FRESH.call(this, d, w, first), st = this.state, ai = (st.nmode || 'ai') === 'ai', has = !!st.q.trim() && n.on;
  const rows = n.list ? this.matches() : [], push = n.list ? 15 + 36 * rows.length : 0;
  const mode = (m) => () => { this.setState({ nmode: m }); if (!this.mid()) n.wake(); };
  return Object.assign(n, {
    field: n.back ? 'rgba(20,22,26,.72)' : 'var(--fill)', chips: n.back ? 'rgba(0,0,0,.28)' : 'var(--base)',
    aiOn: ai ? 'true' : 'false', srOn: ai ? 'false' : 'true', aiBg: ai ? (n.back ? 'rgba(255,255,255,.16)' : 'var(--sel)') : 'transparent', srBg: ai ? 'transparent' : (n.back ? 'rgba(255,255,255,.16)' : 'var(--sel)'),
    aiInk: ai ? n.ink : n.dim, srInk: ai ? n.dim : n.ink, setAi: mode('ai'), setSr: mode('search'),
    sendBg: has ? 'var(--ink)' : (n.back ? 'rgba(255,255,255,.12)' : 'var(--sel)'), sendInk: has ? 'var(--base)' : 'var(--off)',
    send: () => { if (st.q.trim()) this.submit(st.q, st.nmode || 'ai'); else n.wake(); },
    boxDown: (e) => { if (e.target && e.target.tagName === 'INPUT') return; e.preventDefault(); if (!n.on) n.wake(); },
    push: push + 'px', pull: -push + 'px', fade: n.list ? '0.35' : '1'
  });
};

const MORE_ONKEY_V1 = MORE.onKey;
// ---- Motion (docs/M1-IMPLEMENTATION.md animation tables, SPEED-PLAN round 2, link preview, workspaces). ----
// CSS does most of it (style.css). This part does what CSS can't: the address bar glide, the load line's
// fade-out, a closing tab, menus fading out before they go, the workspace switch and the segmented pick slide.
// Everything checks prefers-reduced-motion and then jumps straight to the end.
const RM = () => typeof matchMedia === 'function' && matchMedia('(prefers-reduced-motion: reduce)').matches;
const EASE = (x) => { // cubic-bezier(.4, 0, .2, 1), Chromium's FAST_OUT_SLOW_IN
  const bx = (t) => 3 * (1 - t) * (1 - t) * t * 0.4 + 3 * (1 - t) * t * t * 0.2 + t * t * t, by = (t) => 3 * (1 - t) * t * t + t * t * t;
  let lo = 0, hi = 1; for (let i = 0; i < 24; i++) { const m = (lo + hi) / 2; if (bx(m) < x) lo = m; else hi = m; } return by((lo + hi) / 2);
};
const SAFE = new Set(['focus', 'typed', 'panel', 'asking', 'finding', 'fq', 'tq', 'pq', 'more', 'plainly', 'hover', 'many', 'scope', 'up', 'pops', 'abp', 'of', 'x', 'y', 'shot', 'sel', 'plus', 'psel']);
const mkTabs = (ids) => ({ tabs: ids.map((id, i) => ({ k: 'w' + id + i, stack: [id], i: 0 })), cur: 'w' + ids[0] + '0' });
const WSDEF = { Work: mkTabs(['grid', 'ferry', 'maps']), Trip: mkTabs(['north', 'kiln', 'tide']) };
const V1_CARD2 = MORE.card, V1_EXTEND2 = MORE.extend;

Object.assign(MORE, {
  raw(o, f) { return Component.prototype.setState.call(this, o, f); },
  tween(from, to, ms, step, done) {
    const t0 = Date.now(), raf = typeof requestAnimationFrame === 'function' ? requestAnimationFrame : (f) => setTimeout(f, 16);
    const tick = () => { const k = Math.min(1, (Date.now() - t0) / ms); step(from + (to - from) * EASE(k)); if (k < 1) raf(tick); else if (done) done(); };
    raf(tick);
  },
  // Menus, prompts and the prompt box's list fade out (120 / 150 ms) before they close.
  setState(o, f) {
    const st = this.state;
    if (o && typeof o === 'object' && !RM() && !this.leaveT && this.host) {
      const keys = Object.keys(o);
      const panelClose = ('panel' in o && o.panel === null && !!st.panel) || ('plus' in o && !o.plus && !!st.plus) || ('abp' in o && !o.abp && !!st.abp) || (Array.isArray(o.pops) && o.pops.length < (st.pops || []).length);
      const listClose = 'focus' in o && o.focus === false && st.focus && this.ntp() && this.matches().length > 0;
      if (keys.length && keys.every((k) => SAFE.has(k)) && (panelClose || listClose)) {
        const prev = {}; keys.forEach((k) => { prev[k] = st[k]; });
        this.raw({ leaving: panelClose ? 'panel' : 'list' });
        this.leaveT = setTimeout(() => { this.leaveT = null; const up = { leaving: '' }; keys.forEach((k) => { if (this.state[k] === prev[k]) up[k] = o[k]; }); this.raw(up, f); }, panelClose ? 120 : 150);
        this.timers.push(this.leaveT);
        return undefined;
      }
    }
    return this.raw(o, f);
  },
  // A click on the centred bar: the lock and domain glide left while the rest of the address fades in (180 ms).
  edit() {
    const st = this.state, at = this.at(this.cur()), base = () => Component.prototype.edit.call(this);
    const centred = this.opt('addr') === 'Centred' && !(st.focus && !this.mid()) && at !== 'new' && !(st.app && st.win !== 'priv');
    if (RM() || !centred || this.gliding) return base();
    this.gliding = true;
    return this.tween(0, 1, 180, (v) => this.raw({ slide: v, panel: null }), () => { this.gliding = false; this.raw({ slide: 0 }); base(); });
  },
  glideBack() { if (RM() || this.opt('addr') !== 'Centred') return; this.raw({ slide: 1 }); this.tween(1, 0, 180, (v) => this.raw({ slide: v })); },
  // A closing tab glides shut, then goes.
  shut(k) {
    const w = this.win(), base = () => Component.prototype.shut.call(this, k);
    if (RM() || this.closingTab || w.tabs.length < 2 || !w.tabs.some((t) => t.k === k)) return base();
    this.closingTab = k; this.raw({ hover: null });
    const tm = setTimeout(() => { this.closingTab = null; base(); }, 180); this.timers.push(tm);
    return undefined;
  },
  // Switching workspace: the tab strip fades out and back with an 8 px glide, the page dips to 85 %.
  switchWs(name) {
    const st = this.state, now = st.wsAt || 'Home';
    if (name === now) return this.raw({ panel: null });
    const saved = Object.assign({}, st.wsSaved || {}, { [now]: st.main }), next = saved[name] || WSDEF[name] || mkTabs(['tide']);
    const swap = () => this.raw({ main: next, wsAt: name, wsSaved: saved, split: null, sleep: [] });
    if (RM()) return this.raw({ panel: null }, swap);
    this.raw({ panel: null, dip: 'on' });
    this.timers.push(setTimeout(swap, 100), setTimeout(() => this.raw({ dip: '' }), 320));
    return undefined;
  },
  card(c, d, geo) {
    if (c.title === 'Workspaces' && c.rows) {
      const now = this.state.wsAt || 'Home', saved = this.state.wsSaved || {};
      c = Object.assign({}, c, { rows: c.rows.map((r) => (r && ['Home', 'Work', 'Trip'].includes(r.t) ? Object.assign({}, r, { on: r.t === now, check: r.t === now, d: ((r.t === now ? this.state.main : saved[r.t] || WSDEF[r.t]) || { tabs: [] }).tabs.length + ' tabs' }) : r)) });
    }
    const o = V1_CARD2.call(this, c, d, geo);
    (c.rows || []).forEach((r, i) => { if (r && ['Home', 'Work', 'Trip'].includes(r.t) && c.title === 'Workspaces') o.rows[i].run = () => this.switchWs(r.t); });
    return o;
  },
  componentDidMount() {
    Component.prototype.componentDidMount.call(this);
    if (typeof document === 'undefined' || V1.seg) return;
    V1.seg = true;
    // Segmented picks and the prompt box chips: the picked fill slides to the new choice (150 ms).
    document.addEventListener('click', (e) => {
      if (RM() || !e.target.closest) return;
      const b = e.target.closest('button[aria-pressed], button[role=radio]'), g = b && b.parentElement;
      if (!g) return;
      const on = (x) => x.getAttribute('aria-pressed') === 'true' || x.getAttribute('aria-checked') === 'true';
      const old = Array.prototype.find.call(g.children, (x) => x !== b && on(x));
      if (!old) return;
      const gr = g.getBoundingClientRect(), a = old.getBoundingClientRect();
      setTimeout(() => {
        if (!b.isConnected || !on(b)) return;
        const z = b.getBoundingClientRect(), bg = b.style.background, dot = document.createElement('span');
        dot.className = 'segglide';
        Object.assign(dot.style, { position: 'absolute', zIndex: '-1', left: (a.left - gr.left) + 'px', top: (a.top - gr.top) + 'px', width: a.width + 'px', height: a.height + 'px', borderRadius: getComputedStyle(b).borderRadius, background: bg });
        const pos = g.style.position, zi = g.style.zIndex;
        g.style.position = pos || 'relative'; g.style.zIndex = '0'; b.style.background = 'transparent'; g.insertBefore(dot, g.firstChild);
        requestAnimationFrame(() => { dot.style.left = (z.left - gr.left) + 'px'; dot.style.width = z.width + 'px'; });
        setTimeout(() => { if (dot.parentNode) dot.parentNode.removeChild(dot); b.style.background = bg; g.style.position = pos; g.style.zIndex = zi; }, 170);
      }, 0);
    }, true);
  },
  extend(v) {
    v = V1_EXTEND2.call(this, v);
    const st = this.state, w = this.win();
    // The 2 px load line: grows while loading, then fades out in 220 ms.
    if (st.loading) { this.wasLoading = true; v.lineOn = true; v.lineCls = 'bar'; }
    else if (this.wasLoading && !RM()) { this.wasLoading = false; this.lineUntil = Date.now() + 240; v.lineOn = true; v.lineCls = 'bar-done'; const tm = setTimeout(() => this.raw({}), 260); this.timers.push(tm); }
    else if ((this.lineUntil || 0) > Date.now()) { v.lineOn = true; v.lineCls = 'bar-done'; }
    else { this.wasLoading = false; v.lineOn = false; v.lineCls = ''; }
    // A closing tab narrows to nothing.
    if (this.closingTab) {
      const shown = w.tabs.filter((t) => !(t.g && st.groups[t.g] && st.groups[t.g].shut)); let n = 0;
      v.segs.forEach((g) => g.tabs.forEach((f) => { const t = shown[n++]; if (t && t.k === this.closingTab) { f.w = '0px'; f.op = '0'; } }));
    }
    // Blur and Esc glide the address back to the centre; a navigation snaps.
    const blur = v.onBlur;
    v.onBlur = () => { const was = this.state.focus && !this.mid(); blur(); if (was && this.state.focus === false) this.glideBack(); };
    v.leaving = st.leaving || ''; v.dip = st.dip || '';
    return v;
  },
  onKey(e) {
    const st = this.state, bar = e.key === 'Escape' && st.focus && !this.mid() && !st.panel && !st.lp;
    const r = MORE_ONKEY_V1.call(this, e);
    if (bar && !this.state.focus) this.glideBack();
    return r;
  }
});

// ---- Merged after the 2026-12-28 update (docs/DESIGN.md §11, "Prototype update 2026-12-29"). ----
// The new tab "+" menu (NTP-PROMPT-BOX.md), the lock-icon bubble rows (security/0025, 0026, speed/0012),
// GPC and the weekly breach check (security/0021, 0022), orbverse:// and orbverse://pages (webui/0016, 0017),
// Settings round 5 (webui/0018, 0019), the Welcome ad blocker row and shield motion (adblock round 3) and the
// speed report extras (speed round 3).
ICONS.push('image-plus', 'paperclip', 'palette', 'file-pen-line');

// "+" menu items. Each hands off to a Google page in this tab; Orbverse uploads nothing itself.
const PLUS = [
  [{ t: 'Add images', ic: 'image-plus', to: 'lens' }, { t: 'Add files', ic: 'paperclip', to: 'files' }],
  [{ t: 'Create images', ic: 'palette', to: 'gemini' }, { t: 'Canvas', ic: 'file-pen-line', to: 'canvas' }]
];
const PLUS_ALL = [].concat(...PLUS);
const NOTE_END = ' This prototype doesn’t draw Google’s pages.';
const TOOLS = {
  lens: (q) => ({ icon: 'search', host: 'lens.google.com', path: '/', title: 'Google Lens', note: 'Orbverse opens Google Lens here (lens.google.com). You pick the picture on Google’s page; Orbverse uploads nothing itself.' + NOTE_END }),
  files: (q) => ({ icon: 'search', host: 'www.google.com', path: '/search?udm=50' + (q ? '&q=' + encodeURIComponent(q).replace(/%20/g, '+') : ''), title: q ? q + ' - AI Mode' : 'AI Mode', note: 'Orbverse opens Google’s AI Mode here (google.com, udm=50)' + (q ? ', with what you typed' : '') + '. You add the file on Google’s page; Orbverse uploads nothing itself.' + NOTE_END }),
  gemini: () => ({ icon: 'sparkles', host: 'gemini.google.com', path: '/app', title: 'Gemini', note: 'Orbverse opens Gemini here (gemini.google.com). Creating images needs a Google sign-in on Gemini. What you typed isn’t passed on.' + NOTE_END }),
  canvas: () => ({ icon: 'sparkles', host: 'gemini.google.com', path: '/app', title: 'Gemini', note: 'Orbverse opens Gemini here (gemini.google.com). Choose Canvas inside Gemini; it has no address of its own. What you typed isn’t passed on.' + NOTE_END })
};

// orbverse://pages (webui/0017): the design's everyday list with real addresses; rows show orbverse://.
const EVERYDAY = [['settings', 'Settings'], ['history', 'History'], ['downloads', 'Downloads'], ['bookmarks', 'Bookmarks'], ['extensions', 'Extensions'], ['password-manager', 'Passwords', 'passwords'], ['apps', 'Apps'],
  ['settings/clearBrowserData', 'Delete browsing data', 'clear'], ['print', 'Print'], ['welcome', 'Welcome to Orbverse'], ['workspaces', 'Workspaces'], ['profiles', 'Profiles'], ['adblock', 'Ad blocker', 'settings/adblock'],
  ['certificate-manager', 'Certificates', 'certificates'], ['policy', 'Policies'], ['flags', 'Flags'], ['version', 'Version'], ['gpu', 'Graphics']];
SHARED.push(['speed-report', 'Speed report'], ['adblock-internals', 'Ad blocker details']);
const alias = (h) => h.replace(/^chrome:\/\//, 'orbverse://');

// Settings, Privacy: "Ask sites not to sell or share my data" (security/0021) after the campaign tags row,
// the breach check runs weekly (0022), and the sites list counts the sites with protections off.
Object.assign(DEFAULTS, { gpc: true });
(() => {
  const prot = SETTINGS.privacy[1][1].rows, i = prot.findIndex((r) => r.key === 'utm');
  prot.splice(i + 1, 0, T('Ask sites not to sell or share my data', 'gpc', 'Sends the Global Privacy Control signal with every visit. In some places, sites are required by law to honour it.'));
  const off = prot.find((r) => /^Sites with protections/.test(r.t));
  off.dynv = function () { const n = (this.state.protOff || []).length; return n ? some(n, '1 site', 'sites') : 'No sites'; };
  const sec = SETTINGS.privacy[1][2].rows, b = sec.find((r) => r.key === 'breach');
  b.d = 'Once a week, and when you run Password Checkup, your saved passwords are looked up with Have I Been Pwned. Only the start of a scrambled form of each password leaves this device.';
  const ab = SETTINGS.privacy[1][0].rows.find((r) => r.t === 'Ad blocker');
  ab.dynv = function () { return this.opt('ab') ? 'On, ' + this.opt('abmode') : 'Off'; };
})();

// Settings, Appearance (webui/0018): the "Text" set reads Font size, fonts, Page zoom.
(() => { const t = SETTINGS.appearance[1].find((s) => s.h === 'Text'); if (t) t.rows = ['font', undefined, 'zoom'].map((k) => t.rows.find((r) => (k ? r.key === k : r.kind === 'go'))).filter(Boolean); })();
// Settings, New tab page (webui/0018): "Shortcuts show" hides while Shortcuts is off.
const NTP_SET = SETTINGS.newtab;
Object.defineProperty(SETTINGS, 'newtab', { enumerable: true, configurable: true, get() {
  const me = V1.me, cuts = !me || !!me.opt('ncuts');
  return [NTP_SET[0], [S('', NTP_SET[1][0].rows.filter((r) => cuts || r.key !== 'nkind')), NTP_SET[1][1]]];
} });

// chrome://welcome: "Block ads and trackers" under "Make it yours" (adblock round 3), same switch as Settings, Privacy, Ad blocker.
Object.defineProperty(PAGES.welcome, 'sections', { configurable: true, get() {
  const row = V1.made === 0 ? B('Default browser', 'Make default', 'Links in other apps open in Orbverse', 'mkdefault')
    : V1.made === 1 ? B('Default browser', 'Make default', 'Windows Settings is open. Choose Orbverse there.', 'mkdefault')
      : G('Default browser', 'Orbverse is default', null);
  return [S('Make it yours', [row, T('Block ads and trackers', 'ab', 'Pages load faster. Change it any time in Settings, Privacy.')]), S('', [B('', 'Start browsing', '', 'start')])];
} });

// chrome://speed-report extras (speed round 3): browser process memory and "Settings that affect speed".
const SPEED_SECTIONS = PAGES['speed-report'].sections;
Object.defineProperty(PAGES['speed-report'], 'sections', { configurable: true, get() {
  const me = V1.me, o = (k) => (me ? me.opt(k) : DEFAULTS[k]), keep = SPEED_SECTIONS.slice();
  const saver = o('memory') ? ({ Later: 'Later, after 4 hours', Balanced: 'Balanced, after 1 hour', Sooner: 'Sooner, after 15 minutes' })[o('soon')] : 'Off';
  const energy = o('energy') ? o('energyWhen') : 'Off', awake = 2 + ((me && me.state.awake) || []).filter((h) => !['longwave.example', 'oldmaps.example'].includes(h)).length;
  const at = keep.findIndex((s) => s.h === 'Tab memory') + 1;
  keep.splice(at, 0, S('Browser processes', [V('Browser', '186 MB'), V('Graphics', '142 MB'), V('Network, audio and other helpers', '97 MB')]));
  keep.splice(keep.length - 1, 0, S('Settings that affect speed', [V('Memory saver', saver), V('Energy saver', energy), V('Preload pages', o('preload') ? 'Standard' : 'Off'), V('Sites kept awake', String(awake))]));
  return keep;
} });

const V1B_EXTEND = MORE.extend, V1B_EXTRA = MORE.extra, V1B_KIT = MORE.kit, V1B_ONKEY = MORE.onKey, V1B_RV = MORE.renderVals, V1B_ROW = MORE.row, V1B_SITE = MORE.site;
const V1B_FRESH = TAB.fresh, V1B_MOUNT = MORE.componentDidMount;

Object.assign(MORE, {
  renderVals() { V1.me = this; return V1B_RV.call(this); },
  calm(extra) { return Object.assign({ plus: false, psel: -1 }, Component.prototype.calm.call(this, extra)); },
  row(r) { const o = V1B_ROW.call(this, r); if (r.dynv) o.v = r.dynv.call(this); return o; },
  url(s) { return s.own && /^chrome:\/\//.test(s.host) ? alias(s.host) + s.path : Component.prototype.url.call(this, s); },
  site(id) {
    if (id && id[0] === 'k' && id[1] === ':') { // a "+" menu hand-off: a stand-in for Google's page
      const [kind, q] = id.slice(2).split('|'), t = TOOLS[kind](q || '');
      return Object.assign({ bg: ['#FFFFFF', '#141414'], ink: ['#1A1A1A', '#E4E4E4'], dim: ['#5E5E5E', '#A0A0A0'], kind: 'search', tool: true }, t);
    }
    return V1B_SITE.call(this, id);
  },
  extra(id, s, w, page) {
    page = V1B_EXTRA.call(this, id, s, w, page);
    if (s.tool) Object.assign(page, { title: s.title.replace(/ - AI Mode$/, ''), gnote: s.note, gbox: this.theme() === 'dark' ? '#1F1F1F' : '#F2F2F2', results: [] });
    return page;
  },
  kit(id, w) {
    const out = (V1B_KIT || Component.prototype.kit).call(this, id, w);
    if (id.slice(2).split('/')[0] !== 'pages') return out;
    const ql = this.state.pq.trim().toLowerCase(), hit = (r) => !ql || (r.t + ' ' + (r.d || '')).toLowerCase().includes(ql);
    const sections = [S('For everyday use', EVERYDAY.map((e) => G('orbverse://' + e[0], '', e[2] || e[0], e[1]))), S('For fixing and testing', SHARED.map((x) => G('orbverse://' + x[0], '', x[0], x[1])))]
      .map((x) => ({ h: x.h, d: '', rows: x.rows.filter(hit).map((r) => this.row(r)) })).filter((x) => x.rows.length);
    return Object.assign(out, { sections, none: sections.length ? '' : 'Nothing matches' });
  },
  // Protections for this site (lock icon), kept per site like the code's orbverse.protections.sites.
  hostNow() { const s = this.site(this.at(this.cur())); return s.own || this.at(this.cur()) === 'new' || s.kind === 'fault' ? '' : s.host; },
  protOff() { const h = this.hostNow(); return !!h && (this.state.protOff || []).includes(h); },
  toggleProt() { // flips Protections for this site and reloads, like the switch and Alt+Shift+S (security/0026)
    const h = this.hostNow(); if (!h) return;
    const off = this.state.protOff || [], now = off.includes(h);
    this.setState({ protOff: now ? off.filter((x) => x !== h) : off.concat(h), loading: true }); this.settle();
  },
  plusOpen(at) { this.raw({ plus: true, psel: at === undefined ? -1 : at, typed: false }); if (at !== undefined) this.plusFocus(at); },
  plusClose(back) {
    const was = typeof document !== 'undefined' && document.activeElement, inMenu = was && was.closest && was.closest('[data-plus]');
    this.setState({ plus: false, psel: -1 });
    if (back && inMenu) { const b = document.querySelector('[data-plus=btn]'); if (b) b.focus(); }
  },
  plusFocus(i) { // keyboard: real focus moves to the item unless the cursor is in the text box
    if (typeof document === 'undefined') return;
    setTimeout(() => { const a = document.activeElement; if (a && a.tagName === 'INPUT') return; const el = document.querySelector('[data-plus-item="' + i + '"]'); if (el) el.focus(); }, 0);
  },
  plusPick(i) {
    const it = PLUS_ALL[i], q = this.state.q.trim(), was = document.activeElement, inMenu = was && was.closest && was.closest('[data-plus]');
    this.raw({ plus: false, psel: -1 });
    if (inMenu) { const b = document.querySelector('[data-plus=btn]'); if (b) b.focus(); }
    this.go('k:' + it.to + (it.to === 'files' && q ? '|' + q : ''));
  },
  onKey(e) {
    const st = this.state, k = e.key, act = (f) => { e.preventDefault(); f(); };
    if (st.plus) {
      const n = PLUS_ALL.length, to = (i) => { this.raw({ psel: i }); this.plusFocus(i); };
      if (k === 'Escape') { e.preventDefault(); if (e.stopPropagation) e.stopPropagation(); return this.plusClose(true); }
      if (k === 'ArrowDown') return act(() => to(st.psel < 0 ? 0 : (st.psel + 1) % n));
      if (k === 'ArrowUp') return act(() => to(st.psel < 0 ? n - 1 : (st.psel - 1 + n) % n));
      if (k === 'Home') return act(() => to(0));
      if (k === 'End') return act(() => to(n - 1));
      if ((k === 'Enter' || k === ' ') && st.psel >= 0) return act(() => this.plusPick(st.psel));
      if (k === 'Tab') this.plusClose(false);
    } else if (e.target && e.target.getAttribute && e.target.getAttribute('data-plus') === 'btn' && (k === 'ArrowDown' || k === 'ArrowUp')) {
      return act(() => this.plusOpen(k === 'ArrowDown' ? 0 : PLUS_ALL.length - 1));
    }
    if (e.altKey && e.shiftKey && !e.ctrlKey && k.toLowerCase() === 's' && this.hostNow() && st.win !== 'priv') return act(() => this.toggleProt());
    return V1B_ONKEY.call(this, e);
  },
  componentDidMount() {
    V1B_MOUNT.call(this);
    if (typeof document === 'undefined' || V1.plusDoc) return;
    V1.plusDoc = true; // a click outside the "+" menu closes it
    document.addEventListener('mousedown', (e) => { const me = V1.me; if (me && me.host && me.state.plus && !(e.target.closest && e.target.closest('[data-plus]'))) me.plusClose(false); }, true);
  },
  extend(v) {
    v = V1B_EXTEND.call(this, v);
    const st = this.state, d = this.theme() === 'dark' ? 1 : 0, c = this.cur(), id = this.at(c), s = this.site(id), priv = st.win === 'priv';
    // orbverse:// in the address bar only (webui/0016); the pages, hover cards and page info keep chrome://.
    if (s.own && /^chrome:\/\//.test(s.host)) {
      const a = alias(s.host);
      if (v.cText === s.host) v.cText = a;
      Object.assign(v, { host: a, addrLabel: 'Address: ' + a + s.path });
    }
    // The "+" box text: typing closes the menu.
    const type = v.onType; v.onType = (e) => { if (this.state.plus) this.raw({ plus: false, psel: -1 }); type(e); };
    // Lock-icon bubble rows (http(s) pages): Protections, Forget this site (not in private windows), Keep this site awake.
    const h = this.hostNow();
    if (v.isSite && h) {
      const sw = (t, on, dOn, dOff, ic, run, tip) => ({ t, d: on ? dOn : dOff, ic: icon(ic), on: on ? 'true' : 'false', track: on ? 'var(--ink)' : 'var(--off)', knob: on ? 'var(--base)' : 'var(--pop)', knobAt: on ? 'flex-end' : 'flex-start', run, tip: tip || '' });
      const prot = !(st.protOff || []).includes(h), forget = (st.forget || []).includes(h), awake = (st.awake || []).includes(h);
      v.siteRows = [sw('Protections for this site', prot, 'Blocks trackers, fingerprinting and tracking in links', 'Off for this site, including dangerous-site warnings', prot ? 'shield' : 'shield-off', () => this.toggleProt(), 'Alt+Shift+S')]
        .concat(priv ? [] : [
          sw('Forget this site when I close it', forget, 'Cookies and site data are deleted when its last tab closes', 'Keeps you signed in and remembers settings', 'cookie', () => this.setState({ forget: forget ? st.forget.filter((x) => x !== h) : (st.forget || []).concat(h) })),
          sw('Keep this site awake', awake, 'Its tabs never sleep', 'Its tabs can sleep when you don’t use them', 'moon', () => this.setState({ awake: awake ? st.awake.filter((x) => x !== h) : (st.awake || []).concat(h), sleep: (st.sleep || []).filter((k) => this.site(this.at(this.win().tabs.find((t) => t.k === k))).host !== h) }))]);
      v.siteRule = true;
    } else { v.siteRows = []; v.siteRule = false; }
    // Shield motion (adblock round 3): on a page load the shield fades in at the first block (150 ms),
    // then each new count fades up from 35 % (120 ms), at most 4 times a second. Tab switches don't animate.
    const key = c ? c.k + '|' + id : '';
    if (st.loading && !this.abWasLoading && v.cShield && !RM()) {
      this.abFx = { key, t0: Date.now() };
      [150, 400, 650, 760].forEach((ms) => this.timers.push(setTimeout(() => this.raw({}), ms)));
    }
    this.abWasLoading = !!st.loading;
    v.cShieldCls = ''; v.cShieldTick = '';
    if (this.abFx && this.abFx.key === key && v.cShield && v.cShieldN) {
      const t = Date.now() - this.abFx.t0, n = +v.cShieldN;
      if (t < 150) { v.cShieldCls = 'abwait'; }
      else if (t < 760) {
        const step = t < 400 ? 1 : t < 650 ? 2 : 3, shown = step === 1 ? Math.ceil(n * 0.35) : step === 2 ? Math.ceil(n * 0.7) : n;
        Object.assign(v, { cShieldCls: 'abin', cShieldTick: step === 1 ? '' : step % 2 ? 'tick1' : 'tick2', cShieldN: String(shown), cShieldLabel: 'Ad blocker, ' + shown + ' blocked on this page' });
      } else this.abFx.done = true;
    }
    return v;
  }
});

TAB.fresh = function (d, w, first) {
  const n = V1B_FRESH.call(this, d, w, first), st = this.state, open = !!st.plus;
  return Object.assign(n, {
    plusOpen: open, plusExp: open ? 'true' : 'false',
    plusBg: n.back ? 'rgba(255,255,255,.12)' : 'var(--sel)', plusInk: open ? n.ink : n.dim,
    plusDown: (e) => { if (typeof document !== 'undefined' && document.activeElement && document.activeElement.tagName === 'INPUT') e.preventDefault(); }, // keeps the cursor in the box
    plusRun: (e) => { // the box's own mousedown keeps focus where it was, so a click with no cursor in the box focuses "+"
      const a = typeof document !== 'undefined' && document.activeElement;
      if (e && e.currentTarget && e.currentTarget.focus && !(a && a.tagName === 'INPUT')) e.currentTarget.focus();
      if (this.state.plus) this.plusClose(false); else this.plusOpen();
    },
    plusGroups: PLUS.map((g) => ({ items: g.map((it) => { const i = PLUS_ALL.indexOf(it), on = st.psel === i; return { i: String(i), t: it.t, ic: icon(it.ic), bg: on ? 'var(--sel)' : 'transparent', run: () => this.plusPick(i), enter: () => { if (this.state.psel !== i) this.raw({ psel: i }); } }; }) }))
  });
};
