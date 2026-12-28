// The AI tab of the results page. The answers are written by hand for this prototype; no model is connected.
// [n] in a text is a source: the nth name in "from". "**" marks the words that lead a paragraph.
const ANSWERS = [
  { of: /neap/, from: ['spring', 'berth'], pic: ['moons', 'The moon’s shape above, and the height of the tide below'],
    lead: 'A neap tide is the smallest tide of the fortnight, with lower highs and higher lows. It comes when the sun and the moon pull against each other, about a week after a spring tide. [1]',
    more: ['**Why it matters.** There is less water in the harbour at the top of the tide, so a boat that dries out has less time to get away. [2]'],
    next: ['Why do tides change every day?', 'When can I leave the harbour tomorrow?'] },
  { of: /tomorrow|can i leave|when (can|should|do) i leave/, from: ['table', 'tide', 'berth'], tide: 50,
    lead: 'High water should be at about 07:32 and 19:58 tomorrow. I worked that out from today’s times at the south quay, plus the fifty minutes that the tide loses each day. [1] [2]',
    more: ['**Work back from there.** Find the depth over the sill, add what your boat draws, and leave half a metre for the swell. [3]', '**Before you go.** The harbour office has the measured times. Mine are an estimate. [1]'],
    next: ['What is a neap tide?', 'Can you predict a tide years ahead?'] },
  { of: /every day|later each day|change (each|every)/, from: ['why', 'tide'],
    lead: 'The moon moves on a little while the earth turns once. The earth needs about fifty more minutes to catch up with it, so each day’s high water comes that much later. [1] [2]',
    more: [], next: ['What is a neap tide?', 'When can I leave the harbour tomorrow?'] },
  { of: /predict|years ahead/, from: ['machine', 'why'], pic: ['machine', 'Thomson’s tide machine added up the pulls with pulleys'],
    lead: 'Yes. The pulls of the sun and the moon repeat in known cycles, so a harbour can print its tables long in advance. In the 1870s a machine of pulleys could draw a whole year in an afternoon. [1]',
    more: ['**What it can’t know.** Wind and air pressure still move the real height a little on the day. [2]'],
    next: ['What is a neap tide?', 'Why do tides change every day?'] },
  { of: /\btides?\b|high water/, from: ['why', 'table', 'tide', 'spring', 'berth'], tide: 0,
    lead: 'Most harbours see two high tides and two low tides a day, because the moon and the sun pull on the sea while the earth turns. [1] In Northaven, high water today is at 06:42 and 19:08. [2]',
    more: ['**It moves every day.** High water comes about fifty minutes later than the day before. [3]', '**It grows and shrinks.** The highest tides come when the sun and the moon line up. A week later they are at their smallest. [4]', '**If you’re leaving by boat.** Work back from high water, above all in a harbour that dries out. [5]'],
    next: ['What is a neap tide?', 'Why do tides change every day?', 'When can I leave the harbour tomorrow?'] }
];
const atTime = (m) => String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');
const AIS = {
  answer(q) {
    const t = q.toLowerCase(), hit = ANSWERS.find((a) => a.of.test(t)); if (hit) return hit;
    const s = quick(q);
    if (s && s.sum) return { from: [], lead: s.ask.replace(/ =$/, '') + ' is ' + s.big + (s.unit ? ' ' + s.unit : '') + '.', more: [], next: [] };
    if (s && s.sky && s.place === 'Northaven') return { from: ['sky', 'boats'], lead: 'It’s 11° and cloudy in Northaven, with a light wind from the west. It should clear this evening. [1]', more: ['**On the water.** Check the wind first, then its direction against the tide. [2]'], next: ['When can I leave the harbour tomorrow?'] };
    return { blank: true, from: this.search(q).list.slice(0, 3).map((r) => r.k), q, lead: 'The answer to “' + q + '” would be written here, with a number after each fact that opens its source. This prototype has no AI behind it, and only knows a few answers about tides.', more: [], next: ['What is a neap tide?', 'Can you predict a tide years ahead?'] };
  },
  bitsOf(text, left) { // cut the text after "left" words, and split off the sources
    const out = []; let n = left;
    text.replace(/\*\*(.+?)\*\*/g, (_, t) => t.replace(/ /g, '\u0001') + '\u0002').split(' ').forEach((w) => {
      if (n <= 0) return; const c = w.match(/^\[(\d)\]$/);
      if (c) { out.push({ n: +c[1] }); return; }
      const bold = w.includes('\u0002'), t = w.replace(/\u0001/g, ' ').replace('\u0002', ''), l = out[out.length - 1]; n -= t.split(' ').length;
      if (l && l.t !== undefined && l.bold === bold) l.t += t + ' '; else out.push({ t: t + ' ', bold });
    });
    return { bits: out, left: Math.max(0, n) };
  },
  wordsIn(a) { return [a.lead].concat(a.more).join(' ').split(' ').filter((w) => !/^\[\d\]$/.test(w)).length; },
  askMore(q) { const t = q.trim().replace(/~~+/g, '~'); if (!t) return; const id = this.at(this.cur()); this.setState({ more3: '' }); this.go(id + '~~' + t); },
  tell() { // writes the newest answer word by word, also while another tab is in front
    const st = this.state; if (!st.told || st.told.done) return; const id = st.told.id;
    const all = this.wordsIn(this.answer(this.lastOf(id))), still = typeof matchMedia === 'function' && matchMedia('(prefers-reduced-motion: reduce)').matches, n = still ? all : st.told.n + 3;
    this.setState({ told: { id, n, done: n >= all } });
    if (n < all) { this.loadT = setTimeout(() => this.tell(), 60); this.timers.push(this.loadT); }
  },
  lastOf(id) { const a = this.asked(id); return a.then.length ? a.then[a.then.length - 1] : this.plainly2(a.q); },
  plainly2(q) { const fix = !this.state.asIs && SLIPS.find((s) => s[0].test(q)); return fix ? q.replace(fix[0], fix[1]) : q; },
  hush2(told) { if (typeof speechSynthesis !== 'undefined' && this.state.voice >= 0) speechSynthesis.cancel(); this.setState({ told, more3: '', cite: '', voice: -1, copied: false }); },
  halt() { clearTimeout(this.loadT); const t = this.state.told; this.setState({ loading: false, told: t ? Object.assign({}, t, { done: true, cut: true }) : null }); },
  retell() { const id = this.at(this.cur()); clearTimeout(this.loadT); this.setState({ down: '', loading: true, told: { id, n: 0 } }); this.settle(450); },
  tideLine(w, late) { // today's or tomorrow's water in Northaven, high at 06:42 and 19:08
    const top = 402 + late, turn = 746, y = (m) => 58 - 34 * Math.cos((m - top) / turn * 2 * Math.PI), x = (m) => Math.round(m / 1440 * w * 10) / 10; let d = '';
    for (let m = 0; m <= 1440; m += 20) d += (m ? ' L' : 'M') + x(m) + ' ' + Math.round(y(m) * 10) / 10;
    return { d, area: d + ' V120 H0Z', box: '0 0 ' + w + ' 120', w, name: late ? 'Tomorrow in Northaven, estimated' : 'Today in Northaven', highs: [top, top + turn].map((m) => ({ x: x(m), y: 24, t: atTime(m) })), aria: 'The height of the water over the day, with high water at ' + atTime(top) + ' and ' + atTime(top + turn) };
  },
  aiVals(id, d, w, first, o) { // o: the sizes of the results page
    const st = this.state, { q, then } = this.asked(id), told = st.told && st.told.id === id ? st.told : null, busy = first && st.loading, asks = [this.plainly2(q)].concat(then), at = asks.length - 1;
    const turns = asks.map((t, i) => {
      const a = this.answer(t), last = i === at, wait = last && busy, all = !last || !told, cut = !!(last && told && told.cut), going = last && !wait && !!told && !told.done; let left = wait ? 0 : all ? 1e6 : told.n;
      const from = a.from.map((k, j) => { const s = SITES[k], r = this.spot(k) || this.search(a.q || t).list.find((x) => x.k === k), hue = SITES[k] ? TILE[k] : r.hue || 'Gray', name = i + ':' + (j + 1); return { n: String(j + 1), name: r.name, title: s ? s.title : r.title, ic: (s ? s.icon : r.icon) ? icon(s ? s.icon : r.icon) : null, letter: (s ? s.icon : r.icon) ? '' : r.name.replace(/^The /, '')[0].toUpperCase(), tint: HUES[hue][d] + (d ? '26' : '1C'), ink: HUES[hue][d], bg: st.cite === name ? 'var(--fill)' : 'transparent', run: (e) => { const l = s ? k : 'r:' + k; if ((e && (e.ctrlKey || e.metaKey)) || this.opt('snew')) this.aside({ id: l }); else this.go(l); }, enter: () => this.setState({ cite: name }), leave: () => this.setState({ cite: '' }) }; });
      const lines = [a.lead].concat(a.more).map((t2, j) => { const r = this.bitsOf(t2, left); left = r.left; return { first: j === 0, size: j ? '16px' : o.tight ? '17px' : '19px', line: j ? '26px' : o.tight ? '27px' : '30px', bits: r.bits.map((b) => (b.n ? Object.assign({ isN: true, isT: false, isB: false, t: '' }, { n: String(b.n), title: from[b.n - 1].title + ', ' + from[b.n - 1].name, run: from[b.n - 1].run, enter: from[b.n - 1].enter, leave: from[b.n - 1].leave, bg: st.cite === i + ':' + b.n ? 'var(--ink)' : 'var(--fill)', ink: st.cite === i + ':' + b.n ? 'var(--base)' : 'var(--dim)' }) : { isN: false, isT: !b.bold, isB: b.bold, t: b.t, n: '' })) }; }).filter((l) => l.bits.length);
      const whole = !wait && !going && !cut, text = () => [a.lead].concat(a.more).join('\n\n').replace(/ ?\[\d\]/g, '').replace(/\*\*/g, '');
      return { q: cap(t), h1: i === 0, h2: i > 0, last: last ? 'true' : 'false', wait, reading: a.from.length ? 'Reading ' + a.from.length + ' sites' : 'Working it out', lead: lines.slice(0, 1), rest: lines.slice(1), size: o.tight ? '26px' : '32px', high: o.tight ? '32px' : '38px',
        hasTide: a.tide !== undefined && (whole || lines.length > 1 || cut), tide: a.tide !== undefined ? this.tideLine(o.mainN, a.tide) : { highs: [] }, hasPic: !!a.pic && (whole || lines.length > 1 || cut), pic: a.pic ? pic(a.pic[0]) : '', alt: a.pic ? a.pic[1] : '', picH: Math.round(o.mainN * .42) + 'px',
        from, side: o.wide && from.length > 0, under: !o.wide && from.length > 0 && !wait && !going, cut, acts: !wait && !going,
        copy: () => { if (typeof navigator !== 'undefined' && navigator.clipboard) navigator.clipboard.writeText(text()).catch(() => {}); this.setState({ copied: i }); }, copied: st.copied === i, toCopy: st.copied !== i, copyWord: st.copied === i ? 'Copied' : 'Copy',
        say: () => { const v = typeof speechSynthesis !== 'undefined' ? speechSynthesis : null; if (v) { v.cancel(); if (st.voice !== i && typeof SpeechSynthesisUtterance !== 'undefined') { const u = new SpeechSynthesisUtterance(text()); u.onend = () => this.setState({ voice: -1 }); v.speak(u); } } this.setState({ voice: st.voice === i ? -1 : i }); }, sayWord: st.voice === i ? 'Stop reading' : 'Read aloud', saying: st.voice === i, quiet: st.voice !== i, again: () => this.retell(), canAgain: last,
        next: last && whole ? a.next.filter((x) => !asks.includes(x)).map((x) => ({ t: x, run: () => this.askMore(x) })) : [], hasNext: last && whole && a.next.some((x) => !asks.includes(x)) };
    });
    const going = busy || (!!told && !told.done), text = first ? st.more3 : '';
    return { turns, going, idle: !going, more: text, type: (e) => this.setState({ more3: e.target.value }), send: () => this.askMore(this.state.more3), stop: () => this.halt(), sendBg: text.trim() ? 'var(--ink)' : 'var(--base)', sendInk: text.trim() ? 'var(--base)' : 'var(--dim)', ref: first ? this.askRef : () => {} };
  }
};
