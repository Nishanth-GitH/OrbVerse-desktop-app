// The new tab page: search, shortcuts, what was open before, and its own settings.
const LINKMAX = 10; // Chromium's limit for people's own shortcuts
const VISITMAX = 8; // and for the most visited sites
const TILE = { tide: 'Blue', north: 'Purple', kiln: 'Orange', ferry: 'Cyan', grid: 'Green', rye: 'Yellow', wave: 'Pink', maps: 'Red', film: 'Blue' };
const LINKS = [{ name: 'Tidelines', id: 'tide' }, { name: 'Kiln', id: 'kiln' }, { name: 'Ferry', id: 'ferry' }, { name: 'Night radio', id: 'wave' }, { name: 'Quiet grid', id: 'grid' }];
const PICTURES = ['Winter', 'Dusk', 'Pines'];
const TAB = {
  // One cursor: a new tab starts in the middle, and the address bar takes it when it's clicked.
  mid() { const st = this.state; return st.focus && !st.up && !st.app && (this.at(this.cur())[0] === 's' || (this.at(this.cur()) === 'new' && (st.win === 'priv' || !!this.opt('nsearch')))); },
  cuts() {
    const st = this.state;
    if (this.opt('nkind') !== 'Most visited') return st.links;
    return st.hist.filter((id) => SITES[id] && !st.hush.includes(id)).slice(0, VISITMAX).map((id) => ({ name: SITES[id].title, id }));
  },
  openCut(c) { this.go(c.id || 'x:' + c.host); },
  aside(c) { const w = this.win(), k = 't' + (++this.n), i = w.tabs.findIndex((t) => t.k === w.cur) + 1; this.put({ tabs: this.tidy(w.tabs.slice(0, i).concat({ k, stack: [c.id || 'x:' + c.host], i: 0 }, w.tabs.slice(i))), cur: w.cur }, { panel: null }); },
  say(toast, back) { clearTimeout(this.toastT); this.setState({ toast, back }); this.toastT = setTimeout(() => this.setState({ toast: '' }), 6000); this.timers.push(this.toastT); },
  dropCut(i) {
    const st = this.state, c = this.cuts()[i]; if (!c) return;
    const own = this.opt('nkind') !== 'Most visited', was = own ? { links: st.links } : { hush: st.hush };
    this.setState(own ? { links: st.links.filter((x, n) => n !== i), panel: null } : { hush: st.hush.concat(c.id), panel: null });
    this.say('Removed ' + c.name, was);
  },
  shift(i, to) { const l = this.state.links.slice(); if (to < 0 || to >= l.length || i === to) return; const [c] = l.splice(i, 1); l.splice(to, 0, c); this.setState({ links: l }); },
  askLink(at) { const c = this.state.links[at] || {}; this.show('link', { form: { at, name: c.name || '', host: c.id ? SITES[c.id].host : c.host || '' }, wrong: '' }); },
  keepLink() {
    const st = this.state, f = st.form, host = f.host.trim().replace(/^https?:\/\//i, '').replace(/\/.*$/, '').toLowerCase();
    if (!/^[^\s.]+(\.[^\s.]+)+$/.test(host)) { this.setState({ wrong: 'Type an address, like tidelines.example' }); return; }
    const id = Object.keys(SITES).find((k) => SITES[k].host === host), same = st.links.findIndex((c) => (c.id ? SITES[c.id].host : c.host) === host);
    if (same >= 0 && same !== f.at) { this.setState({ wrong: 'You already have this one' }); return; }
    const plain = host.split('.')[0], c = { name: f.name.trim() || plain[0].toUpperCase() + plain.slice(1) }; if (id) c.id = id; else c.host = host;
    this.setState({ links: f.at >= 0 ? st.links.map((x, i) => (i === f.at ? c : x)) : st.links.concat(c), panel: null, form: {}, wrong: '' });
  },
  cutMenu(i) {
    const c = this.cuts()[i]; if (!c) return [];
    const own = this.opt('nkind') !== 'Most visited', n = this.state.links.length;
    return [['Open in a new tab', '', () => this.aside(c)], ['Copy link', ''], 0]
      .concat(own ? [['Edit', '', () => this.askLink(i)]] : [], own && i > 0 ? [['Move left', '', () => this.shift(i, i - 1)]] : [], own && i < n - 1 ? [['Move right', '', () => this.shift(i, i + 1)]] : [], [['Remove', '', () => this.dropCut(i)]]);
  },
  readPicture(e) {
    const f = e.target.files && e.target.files[0]; if (!f || !/^image\//.test(f.type) || typeof FileReader === 'undefined') return;
    const r = new FileReader(); r.onload = () => { this.setState({ nimg: r.result }); this.write('nback', 'Yours'); }; r.readAsDataURL(f);
  },
  fresh(d, w, first) {
    const st = this.state, pic = this.opt('nback'), back = pic !== 'None' && (pic !== 'Yours' || !!st.nimg), ownPic = back && pic === 'Yours';
    const on = first && this.mid(), own = this.opt('nkind') !== 'Most visited', cuts = this.opt('ncuts') ? this.cuts() : [], add = !!this.opt('ncuts') && own && cuts.length < LINKMAX;
    const n = cuts.length + (add ? 1 : 0), tight = w < 600, cols = tight ? 4 : n > 6 ? 5 : 6, col = Math.floor(Math.min(648, w - 48) / cols), rows = this.matches();
    const closed = (this.opt('nclosed') ? st.closed : []).filter((id) => SITES[id]).slice(0, 4), kept = this.opt('ngroups') ? st.kept.slice(0, 4) : [], many = closed.length && kept.length;
    const ink = back ? '#FFFFFF' : 'var(--ink)', dim = back ? '#E3E5E8' : 'var(--dim)', shade = d || back ? 1 : 0;
    const tile = (h) => (back ? 'rgba(20,22,26,.62)' : HUES[h][d] + (d ? '29' : '1F'));
    return {
      on, off: !on, scoped: on && !!st.scope, list: on && rows.length > 0, mark: back ? 'pale' : '', hint: on && st.scope ? 'Search ' + st.scope.name : 'Search Orbverse',
      field: back ? 'rgba(20,22,26,.72)' : on ? 'var(--sel)' : 'var(--fill)', chip: back ? 'rgba(255,255,255,.16)' : 'var(--base)', ink, dim, touch: back ? 'veil' : 'hov',
      wake: () => { this.byUser = true; this.setState(this.calm({ focus: true, q: '', sel: 0 })); },
      back, winter: pic === 'Winter', dusk: pic === 'Dusk', pines: pic === 'Pines', own: ownPic ? st.nimg : '', veil: ownPic ? 'rgba(12,14,18,.55)' : pic === 'Pines' ? 'rgba(12,14,18,.32)' : 'rgba(12,14,18,.2)', gap: tight ? '30px' : '40px', edge: tight ? '32px 24px 80px' : '40px 24px 72px',
      // Each file is named for the background it sits on. Pictures are darkened, so they take the dark one.
      logoDark: !!this.opt('nlogo') && (!!d || back), logoLight: !!this.opt('nlogo') && !d && !back, plate: ownPic ? '14px 26px' : '0', plateBg: ownPic ? 'rgba(20,22,26,.72)' : 'transparent',
      hasSearch: !!this.opt('nsearch'), hasCuts: !!this.opt('ncuts') && (n > 0), canAdd: add, add: () => this.askLink(-1), cw: col + 'px', dotsAt: Math.round(col / 2 - 42) + 'px',
      cuts: cuts.map((c, i) => {
        const hue = tileHue(c), s = c.id && SITES[c.id]; // extras/0046: the tint follows the site (src/xtras.js)
        return { name: c.name, ic: s ? icon(s.icon) : null, letter: s ? '' : c.name[0].toUpperCase(), tint: tile(hue), ink: HUES[hue][shade], more: 'Change ' + c.name, held: st.panel === 'ctx' && st.of === 'c' + i ? 'true' : 'false', run: () => this.openCut(c), menu: (e) => this.menuAt(e, 'c' + i), drag: own ? 'true' : 'false', fade: st.lift === i ? '0.4' : '1', lift: () => { if (own) this.setState({ lift: i }); }, over: (e) => { if (st.lift >= 0) e.preventDefault(); }, drop: (e) => { e.preventDefault(); this.shift(this.state.lift, i); this.setState({ lift: -1 }); }, end: () => this.setState({ lift: -1 }) };
      }),
      fresh: !!this.opt('ncuts') && !cuts.length && own, bring: () => this.visit('welcome'),
      hasMore: closed.length + kept.length > 0, sheet: back ? 'rgba(20,22,26,.78)' : 'transparent', pad: back ? '18px 12px 12px' : '0', dir: tight ? 'column' : 'row', grow: tight ? 'none' : many ? '1.5 1 0' : '1 1 0',
      hasClosed: closed.length > 0, closed: closed.map((id) => ({ ic: icon(SITES[id].icon), title: SITES[id].title, host: SITES[id].host, run: () => { this.setState({ closed: this.state.closed.filter((x) => x !== id) }); this.go(id); } })),
      hasGroups: kept.length > 0, groups: kept.map((g) => { const x = Object.assign({}, g, this.win().tabs.some((t) => t.g === g.id) ? st.groups[g.id] : {}), hex = HUES[x.hue][shade]; return { name: x.name || 'Group', color: hex, tint: hex + (shade ? '1F' : '1A'), count: some(g.ids.length, '1 tab', 'tabs'), run: () => this.bring(g.id), menu: (e) => this.menuAt(e, 'k' + g.id) }; }),
      tune: () => this.show(st.panel === 'tune' ? null : 'tune'), open: st.panel === 'tune' ? 'true' : 'false', roomy: !tight, tunePad: tight ? '0 11px' : '0 16px 0 14px',
      shield: this.opt('nshield') ? 'true' : 'false', flip: () => this.write('nshield', !this.opt('nshield')), track: this.opt('nshield') ? 'var(--ink)' : 'var(--off)', knob: this.opt('nshield') ? 'var(--base)' : 'var(--pop)', knobAt: this.opt('nshield') ? 'flex-end' : 'flex-start'
    };
  },
  tabVals() {
    const st = this.state, now = this.opt('nback'), f = st.form, bg = { pick: (e) => this.readPicture(e), ownRing: now === 'Yours' ? '0 0 0 2px var(--ink)' : 'none' };
    ['None'].concat(PICTURES).forEach((k) => { const l = k.toLowerCase(), on = now === k; bg[l] = on ? 'true' : 'false'; bg[l + 'Ring'] = on ? '0 0 0 2px var(--pop), 0 0 0 4px var(--ink)' : 'none'; bg['to' + k] = () => this.write('nback', k); });
    if (now === 'Yours') bg.ownRing = '0 0 0 2px var(--pop), 0 0 0 4px var(--ink)';
    return {
      isTune: st.panel === 'tune', tuneRows: [T('Logo', 'nlogo'), T('Search bar', 'nsearch'), T('Shortcuts', 'ncuts')].concat(this.opt('ncuts') ? [P('Show', 'nkind', ['My own', 'Most visited'])] : [], [T('Recently closed', 'nclosed'), T('Tab groups', 'ngroups')]).map((r) => this.row(r)),
      bg,
      isLink: st.panel === 'link', link: { head: f.at >= 0 ? 'Edit shortcut' : 'Add a shortcut', name: f.name || '', host: f.host || '', wrong: st.wrong, onName: (e) => this.setState({ form: Object.assign({}, this.state.form, { name: e.target.value }) }), onHost: (e) => this.setState({ form: Object.assign({}, this.state.form, { host: e.target.value }), wrong: '' }), save: () => this.keepLink() },
      toast: st.toast, undo: () => this.setState(Object.assign({ toast: '' }, st.back))
    };
  }
};
