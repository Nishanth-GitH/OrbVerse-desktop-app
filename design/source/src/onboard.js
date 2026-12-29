
// First-run onboarding (design only, docs/ONBOARDING-PLAN.md). Replaces the one-page chrome://welcome with six
// short steps: Hello, Bring your stuff, Make it yours, Private by default, Default browser + Pin, You're set.
// It shows only when the board's start state has `ob` (the Onboard_* screens); every other screen keeps the
// Welcome page as v1 builds it. Loads after v1.js. Template: src/onboard.html (@@onboard@@ in main.html).

const OB_STEPS = ['Hello', 'Bring your stuff', 'Make it yours', 'Private by default', 'Open links in Orbverse', 'You’re set'];
// One row per detected browser profile (welcome_import.cc): the current default browser first, then Chrome, Edge, Firefox.
const OB_BROWSERS = [
  { id: 'chrome1', name: 'Chrome', init: 'C', d: 'Profile: Person 1' },
  { id: 'chrome2', name: 'Chrome', init: 'C', d: 'Profile: Work' },
  { id: 'edge', name: 'Edge', init: 'E', d: 'Profile: Default' },
  { id: 'firefox', name: 'Firefox', init: 'F', d: 'Profile: default-release' }];
const OB_ITEMS = [['bm', 'Bookmarks', '412 bookmarks'], ['pw', 'Passwords', '38 passwords'], ['hist', 'History', '2,104 pages'], ['af', 'Autofill', '156 entries']];
const OB_ACCENT = '#0E7AFF';
const OB_DEF = { step: 0, dir: 1, from: 0, what: { bm: true, pw: true, hist: true, af: false }, imp: 'pick', k: 0, def: 0, pin: 0, browser: 'chrome1', rows: null, toast: '', already: false, defShown: false, ffOpen: true };
const OB_KIT = MORE.kit, OB_ONKEY = MORE.onKey;

Object.assign(MORE, {
  obState() { return Object.assign({}, OB_DEF, this.state.ob); },
  obSet(o) { this.setState({ ob: Object.assign(this.obState(), o) }); },
  // Step 5 is skipped when Orbverse already is the default (the Pin row is never offered yet), but not once it
  // has been shown (Back from step 6 after "Make default" returns to it).
  obSkip5() { const o = this.obState(); return o.already && !o.defShown; },
  obGo(step) {
    const o = this.obState();
    if (step < 0) return;
    if (step > 5) return this.obFinish();
    if (step === 4 && this.obSkip5()) step = step > o.step ? 5 : 3;
    this.obSet({ step, dir: step >= o.step ? 1 : -1, defShown: o.defShown || step === 4 });
    // The new step's heading takes focus, so a screen reader reads where you are (the tab stays in the page).
    this.later(() => { const h = typeof document !== 'undefined' && document.querySelector('[data-ob-h]'); if (h && h.focus) h.focus({ preventScroll: true }); }, 0);
  },
  obFinish() { this.setState({ ob: undefined }); this.act('start'); },
  obSrc() { const o = this.obState(); return OB_BROWSERS.find((b) => b.id === o.browser) || OB_BROWSERS[0]; },
  // The import runs one item at a time (timers here). Chrome keeps its passwords locked to itself (App-Bound
  // Encryption): that row offers "Import file". Firefox, while it is open, locks its files: every row says
  // "Close Firefox to import" with Retry, and Retry runs again (Firefox counts as closed by then).
  obImport(only) {
    const o = this.obState(), src = this.obSrc(), keys = only || OB_ITEMS.map((x) => x[0]).filter((k) => o.what[k]);
    if (!keys.length) return;
    const rows = only ? o.rows.map((r) => (only.includes(r.k) ? Object.assign({}, r, { st: 'wait' }) : r)) : keys.map((k) => ({ k, st: 'wait' }));
    if (src.id === 'firefox' && o.ffOpen) return this.obSet({ imp: 'done', rows: rows.map((r) => Object.assign({}, r, { st: 'locked' })), ffOpen: false });
    this.obSet({ imp: 'run', rows });
    const outcome = (k) => (k === 'pw' && src.name === 'Chrome' ? 'pwlock' : 'done');
    const tick = () => this.later(() => {
      const cur = this.state.ob; if (!cur || cur.imp !== 'run') return;
      const list = cur.rows.slice(), i = list.findIndex((r) => r.st === 'run' || r.st === 'wait');
      if (i < 0) return;
      if (list[i].st === 'wait') { list[i] = Object.assign({}, list[i], { st: 'run' }); this.obSet({ rows: list }); return tick(); }
      list[i] = Object.assign({}, list[i], { st: outcome(list[i].k) });
      const finished = !list.some((r) => r.st === 'run' || r.st === 'wait');
      this.obSet({ rows: list, imp: finished ? 'done' : 'run' });
      if (finished && this.state.ob.step !== 1) { // carried on: a short notice wherever you are now (4 s)
        this.obSet({ toast: 'Imported from ' + src.name });
        this.later(() => { if (this.state.ob) this.obSet({ toast: '' }); }, 4000);
      }
      if (!finished) tick();
    }, 600);
    tick();
  },
  obPwFile() { // chrome://password-manager/settings?import=true in a new tab: Chromium's own CSV import
    const w = this.win(), k = 't' + (++this.n);
    this.put({ tabs: w.tabs.concat({ k, stack: ['o:passwords/settings'], i: 0 }), cur: k }, this.calm());
  },
  obDefault() { const o = this.obState(); if (o.def) return; this.obSet({ def: 1 }); this.later(() => this.obSet({ def: 2 }), 1600); },
  obPin() { const o = this.obState(); if (o.pin) return; this.obSet({ pin: 1 }); this.later(() => this.obSet({ pin: 2 }), 1200); },
  obVals() {
    const o = this.obState(), s = o.step, on = (b) => (b ? 'true' : 'false');
    const sw = (key, val, run) => ({ on: on(val), track: val ? 'var(--ink)' : 'var(--off)', knob: val ? 'var(--base)' : 'var(--pop)', knobAt: val ? 'flex-end' : 'flex-start', run });
    const picked = this.obSrc();
    const chosen = OB_ITEMS.filter((x) => o.what[x[0]]);
    const imp = o.imp, running = imp === 'run', done = imp === 'done';
    // Boards may give only imp/k (the design screens): rows are derived from them then.
    const rows = o.rows || chosen.map((x, i) => ({ k: x[0], st: done || i < o.k ? 'done' : running && i === o.k ? 'run' : 'wait' }));
    const item = (k) => OB_ITEMS.find((x) => x[0] === k);
    const prog = rows.map((r) => ({ t: item(r.k)[1], ok: r.st === 'done', spin: r.st === 'run', wait: r.st === 'wait', locked: r.st === 'locked', pwlock: r.st === 'pwlock', failed: r.st === 'failed',
      d: r.st === 'done' ? item(r.k)[2] : r.st === 'run' ? 'Importing…' : r.st === 'wait' ? 'Waiting' : r.st === 'locked' ? 'Close ' + picked.name + ' to import' : r.st === 'pwlock' ? 'Locked to ' + picked.name : 'Couldn’t import',
      retry: () => this.obImport(rows.filter((x) => x.st === 'locked').map((x) => x.k)), file: () => this.obPwFile() }));
    const pwHelp = rows.some((r) => r.st === 'pwlock') ? picked.name + ' keeps its saved passwords locked to itself. Export them there (Password Manager › Settings › Export passwords), then press Import file and choose that file.' : '';
    const tint = this.opt('tint') || 'Gray', d = this.theme() === 'dark' ? 1 : 0;
    const primary = [
      ['Get started', () => this.obGo(1)],
      done ? ['Continue', () => this.obGo(2)] : running ? ['Continue', () => this.obGo(2)] : ['Import', () => this.obImport()],
      ['Continue', () => this.obGo(3)], ['Continue', () => this.obGo(4)], ['Continue', () => this.obGo(5)],
      ['Start browsing', () => this.obFinish()]][s];
    return {
      s1: s === 0, s2: s === 1, s3: s === 2, s4: s === 3, s5: s === 4, s6: s === 5, anim: o.dir < 0 ? 'obback' : 'obfwd',
      label: 'Step ' + (s + 1) + ' of 6', dots: OB_STEPS.map((t, i) => ({ w: i === s ? '20px' : '6px', bg: i === s ? OB_ACCENT : i < s ? 'var(--dim)' : 'var(--off)', op: i === s ? '1' : i < s ? '.9' : '.55' })),
      back: () => this.obGo(s - 1), skip: () => (s === 0 ? this.obGo(5) : this.obGo(s + 1)), canSkip: s > 0 && s < 5 && !(s === 1 && done), canNav: s > 0 && s < 5, toast: o.toast,
      primary: primary[0], go: primary[1], noGo: s === 1 && imp === 'pick' && !chosen.length,
      // 2. Bring your stuff
      pick: imp === 'pick', running, done, working: running || done, from: picked.init,
      browsers: OB_BROWSERS.map((b) => { const sel = b === picked; return { name: b.name, init: b.init, d: b.d, on: on(sel), tab: sel ? '0' : '-1', bg: sel ? 'var(--fill)' : 'transparent', ring: sel ? OB_ACCENT : 'var(--off)', dot: sel ? OB_ACCENT : 'transparent', run: () => this.obSet({ browser: b.id }) }; }),
      items: OB_ITEMS.map((x) => { const v = !!o.what[x[0]]; return { t: x[1], on: on(v), box: v ? OB_ACCENT : 'transparent', edge: v ? OB_ACCENT : 'var(--off)', tick: v, run: () => this.obSet({ what: Object.assign({}, o.what, { [x[0]]: !v }) }) }; }),
      prog, pwHelp, bar: (rows.length ? Math.round(100 * (done ? 1 : (rows.filter((r) => !['wait', 'run'].includes(r.st)).length + 0.5) / rows.length)) : 0) + '%',
      impHead: done ? 'Imported from ' + picked.name : 'Importing from ' + picked.name + '…',
      impSub: done ? 'Everything is saved on this device.' : 'You can carry on. It finishes in the background.',
      // 3. Make it yours
      modes: ['System', 'Light', 'Dark'].map((m) => { const sel = this.read('theme') === m; return { name: m, on: on(sel), bg: sel ? 'var(--sel)' : 'transparent', ink: sel ? 'var(--ink)' : 'var(--dim)', run: () => this.write('theme', m) }; }),
      hues: Object.keys(HUES).map((h) => { const sel = tint === h; return { name: h === 'Gray' ? 'Grey' : h, hex: HUES[h][d], on: on(sel), ring: sel ? 'inset 0 0 0 2px var(--ink)' : 'none', run: () => this.write('tint', h) }; }),
      hueName: tint === 'Gray' ? 'Grey' : tint, modeNote: this.read('theme') === 'System' ? 'Follows Windows' : '',
      // 4. Private by default: the same prefs as Settings, Privacy
      ab: sw('ab', !!this.opt('ab'), () => this.write('ab', !this.opt('ab'))),
      dns: sw('dns', this.opt('dns') !== 'Off', () => this.write('dns', this.opt('dns') === 'Off' ? 'On' : 'Off')),
      fp: sw('fp', this.opt('fp') !== 'Off', () => this.write('fp', this.opt('fp') === 'Off' ? 'Standard' : 'Off')),
      strip: sw('strip', !!this.opt('strip'), () => this.write('strip', !this.opt('strip'))),
      gpc: sw('gpc', !!this.opt('gpc'), () => this.write('gpc', !this.opt('gpc'))),
      // 5. Default browser and taskbar
      def0: o.def === 0, def1: o.def === 1, def2: o.def === 2, mkdef: () => this.obDefault(),
      defSub: o.def === 1 ? 'Windows Settings is open. Choose Orbverse there.' : 'Links in other apps open in Orbverse',
      pin0: o.pin === 0, pin1: o.pin === 1, pin2: o.pin === 2, mkpin: () => this.obPin(),
      pinSub: o.pin === 1 ? 'Windows is asking you to confirm.' : 'Open Orbverse from the taskbar',
      // Pinning needs Orbverse's own Windows token (ONBOARDING-PLAN, Build status): until then the row is hidden.
      pinRow: !!o.pinOffer, defNote: o.pinOffer ? 'Windows asks you to confirm both. Orbverse can’t change them on its own.' : 'Windows asks you to confirm. Orbverse can’t change it on its own.'
    };
  },
  kit(id, w) {
    if (id.slice(2).split('/')[0] === 'welcome') return { isKit: false, isOnboard: true, ob: this.obVals() };
    return OB_KIT.call(this, id, w);
  },
  onKey(e) {
    const k = e.key.toLowerCase(), st = this.state;
    const here = !st.panel && !st.cb && !st.focus && this.at(this.cur()) === 'o:welcome';
    if (here && k === 'escape') { e.preventDefault(); const o = this.obState(); if (o.def === 1 || o.pin === 1) return undefined; return o.step === 5 ? this.obFinish() : this.obGo(o.step + 1); }
    if (here && e.altKey && k === 'arrowleft' && this.obState().step > 0) { e.preventDefault(); return this.obGo(this.obState().step - 1); }
    if (here && this.obState().step === 1 && this.obState().imp === 'pick' && /^arrow(up|down|left|right)$/.test(k) && !e.altKey && e.target && e.target.getAttribute && e.target.getAttribute('role') === 'radio') {
      e.preventDefault(); const i = OB_BROWSERS.indexOf(this.obSrc()), n = OB_BROWSERS.length, j = (i + (k === 'arrowdown' || k === 'arrowright' ? 1 : n - 1)) % n;
      this.obSet({ browser: OB_BROWSERS[j].id }); return this.later(() => { const r = document.querySelectorAll('[role=radio]')[j]; if (r) r.focus(); }, 0);
    }
    return OB_ONKEY.call(this, e);
  }
});
