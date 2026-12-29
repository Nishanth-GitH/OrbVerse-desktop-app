
// First-run onboarding (design only, docs/ONBOARDING-PLAN.md). Replaces the one-page chrome://welcome with six
// short steps: Hello, Bring your stuff, Make it yours, Private by default, Default browser + Pin, You're set.
// It shows only when the board's start state has `ob` (the Onboard_* screens); every other screen keeps the
// Welcome page as v1 builds it. Loads after v1.js. Template: src/onboard.html (@@onboard@@ in main.html).

const OB_STEPS = ['Hello', 'Bring your stuff', 'Make it yours', 'Private by default', 'Open links in Orbverse', 'You’re set'];
const OB_BROWSERS = [
  { name: 'Chrome', init: 'C', d: 'Profile: Person 1' },
  { name: 'Edge', init: 'E', d: 'Profile: Default' },
  { name: 'Firefox', init: 'F', d: 'Profile: default-release' }];
const OB_ITEMS = [['bm', 'Bookmarks', '412 bookmarks'], ['pw', 'Passwords', '38 passwords'], ['hist', 'History', '2,104 pages'], ['af', 'Autofill', '156 entries']];
const OB_ACCENT = '#0E7AFF';
const OB_DEF = { step: 0, dir: 1, from: 0, what: { bm: true, pw: true, hist: true, af: false }, imp: 'pick', k: 0, def: 0, pin: 0 };
const OB_KIT = MORE.kit, OB_ONKEY = MORE.onKey;

Object.assign(MORE, {
  obState() { return Object.assign({}, OB_DEF, this.state.ob); },
  obSet(o) { this.setState({ ob: Object.assign(this.obState(), o) }); },
  obGo(step) {
    const o = this.obState();
    if (step < 0) return;
    if (step > 5) return this.obFinish();
    this.obSet({ step, dir: step >= o.step ? 1 : -1 });
    // The new step's heading takes focus, so a screen reader reads where you are (the tab stays in the page).
    this.later(() => { const h = typeof document !== 'undefined' && document.querySelector('[data-ob-h]'); if (h && h.focus) h.focus({ preventScroll: true }); }, 0);
  },
  obFinish() { this.setState({ ob: undefined }); this.act('start'); },
  obImport() { // the importer runs one item at a time; the steps advance on a timer here
    const o = this.obState(), keys = OB_ITEMS.map((x) => x[0]).filter((k) => o.what[k]);
    if (!keys.length) return;
    this.obSet({ imp: 'run', k: 0 });
    const tick = (i) => this.later(() => {
      if (!this.state.ob || this.state.ob.imp !== 'run') return;
      if (i + 1 >= keys.length) return this.obSet({ imp: 'done', k: keys.length });
      this.obSet({ k: i + 1 }); tick(i + 1);
    }, 700);
    tick(0);
  },
  obDefault() { const o = this.obState(); if (o.def) return; this.obSet({ def: 1 }); this.later(() => this.obSet({ def: 2 }), 1600); },
  obPin() { const o = this.obState(); if (o.pin) return; this.obSet({ pin: 1 }); this.later(() => this.obSet({ pin: 2 }), 1200); },
  obVals() {
    const o = this.obState(), s = o.step, on = (b) => (b ? 'true' : 'false');
    const sw = (key, val, run) => ({ on: on(val), track: val ? 'var(--ink)' : 'var(--off)', knob: val ? 'var(--base)' : 'var(--pop)', knobAt: val ? 'flex-end' : 'flex-start', run });
    const picked = OB_BROWSERS.find((b) => b.name === (o.browser || 'Chrome'));
    const chosen = OB_ITEMS.filter((x) => o.what[x[0]]);
    const imp = o.imp, running = imp === 'run', done = imp === 'done';
    const prog = chosen.map((x, i) => ({ t: x[1], d: x[2], ok: done || i < o.k, spin: running && i === o.k, wait: running && i > o.k }));
    const tint = this.opt('tint') || 'Gray', d = this.theme() === 'dark' ? 1 : 0;
    const primary = [
      ['Get started', () => this.obGo(1)],
      done ? ['Continue', () => this.obGo(2)] : running ? ['Continue', () => this.obGo(2)] : ['Import', () => this.obImport()],
      ['Continue', () => this.obGo(3)], ['Continue', () => this.obGo(4)], ['Continue', () => this.obGo(5)],
      ['Start browsing', () => this.obFinish()]][s];
    return {
      s1: s === 0, s2: s === 1, s3: s === 2, s4: s === 3, s5: s === 4, s6: s === 5, anim: o.dir < 0 ? 'obback' : 'obfwd',
      label: 'Step ' + (s + 1) + ' of 6', dots: OB_STEPS.map((t, i) => ({ w: i === s ? '20px' : '6px', bg: i === s ? OB_ACCENT : i < s ? 'var(--dim)' : 'var(--off)', op: i === s ? '1' : i < s ? '.9' : '.55' })),
      back: () => this.obGo(s - 1), skip: () => (s === 0 ? this.obFinish() : this.obGo(s + 1)), canSkip: s > 0 && s < 5 && !done, canNav: s > 0 && s < 5,
      primary: primary[0], go: primary[1], noGo: s === 1 && imp === 'pick' && !chosen.length,
      // 2. Bring your stuff
      pick: imp === 'pick', running, done, working: running || done, from: picked.init,
      browsers: OB_BROWSERS.map((b) => { const sel = b === picked; return { name: b.name, init: b.init, d: b.d, on: on(sel), bg: sel ? 'var(--fill)' : 'transparent', ring: sel ? OB_ACCENT : 'var(--off)', dot: sel ? OB_ACCENT : 'transparent', run: () => this.obSet({ browser: b.name }) }; }),
      items: OB_ITEMS.map((x) => { const v = !!o.what[x[0]]; return { t: x[1], on: on(v), box: v ? OB_ACCENT : 'transparent', edge: v ? OB_ACCENT : 'var(--off)', tick: v, run: () => this.obSet({ what: Object.assign({}, o.what, { [x[0]]: !v }) }) }; }),
      prog, bar: (chosen.length ? Math.round(100 * (done ? 1 : (o.k + 0.5) / chosen.length)) : 0) + '%',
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
      pinSub: o.pin === 1 ? 'Windows is asking you to confirm.' : 'Open Orbverse from the taskbar'
    };
  },
  kit(id, w) {
    if (this.state.ob && id.slice(2).split('/')[0] === 'welcome') return { isKit: false, isOnboard: true, ob: this.obVals() };
    return OB_KIT.call(this, id, w);
  },
  onKey(e) {
    const k = e.key.toLowerCase(), st = this.state;
    const here = st.ob && !st.panel && !st.focus && this.at(this.cur()) === 'o:welcome';
    if (here && k === 'escape') { e.preventDefault(); const o = this.obState(); return o.step === 5 ? this.obFinish() : o.step === 0 ? this.obGo(1) : this.obGo(o.step + 1); }
    if (here && e.altKey && k === 'arrowleft' && this.obState().step > 0) { e.preventDefault(); return this.obGo(this.obState().step - 1); }
    return OB_ONKEY.call(this, e);
  }
});
