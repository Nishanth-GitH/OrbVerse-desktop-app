// Screens the first design left out, in the same language: the centred address bar, prompts placed in the window,
// right-click menus in the window, more error pages, workspaces, local profiles, the AI panel and empty states.
// Everything here is data or small additions. It changes nothing in app.js or more.js; it wraps renderVals().

// The address bar rests centred, showing only the domain. A click slides it left into the full address.
// Settings, Appearance, "Address bar" switches back to the first design's full address.
DEFAULTS.addr = 'Centred';
DEFAULTS.pickstart = true;
DEFAULTS.wslazy = true;
DEFAULTS.wsask = false;
// The "Address bar" row (Centred or Full address) is in kit.js since the 2026-12-28 design update.

Object.assign(FAULTS, {
  dns: { title: 'This site can’t be found', text: 'ferry.example has no address right now. Check it for a typo, or try again in a moment.', code: 'DNS_PROBE_FINISHED_NXDOMAIN', acts: [['Try again', 'retry']] },
  timeout: { title: 'This site is taking too long', text: 'ferry.example didn’t answer in time. It may be busy or down.', code: 'ERR_CONNECTION_TIMED_OUT', acts: [['Try again', 'retry']] },
  reset: { title: 'The connection was cut', text: 'Something between you and ferry.example stopped the page part way.', code: 'ERR_CONNECTION_RESET', acts: [['Try again', 'retry']] },
  blocked: { title: 'This page is blocked', text: 'A rule on this computer, or an extension, stops ferry.example from opening.', code: 'ERR_BLOCKED_BY_ADMINISTRATOR', acts: [['Go back', 'leave']] },
  memory: { title: 'This page ran out of memory', text: 'Close a few tabs, then reload it. Your other tabs are fine.', code: 'Out of memory', acts: [['Reload', 'retry']] },
  certdate: { warn: true, title: 'This site’s certificate has run out', text: 'Its proof of who it is ended on [DATE]. Someone could be posing as the site, or it forgot to renew.', code: 'ERR_CERT_DATE_INVALID', acts: [['Go back', 'leave'], ['Details', 'more']], more: 'If your computer’s clock is wrong, set it right and reload.', on: 'Continue anyway' }
});

Object.assign(PAGES, {
  workspaces: { icon: 'layers', title: 'Workspaces', acts: [['New workspace'], ['Import'], ['Export']], sections: [
    S('', [I('layers', 'Home', '5 tabs, open in this window', 'Current'), I('layers', 'Work', '8 tabs, 1 group', 'Open'), I('layers', 'Trip', '3 tabs', 'Open')]),
    S('', [T('Load tabs only when you open them', 'wslazy', 'Switching stays quick with many tabs'), T('Ask before closing a workspace', 'wsask')], 'A workspace is a named set of tabs. Sign-ins and cookies are shared with the rest of this profile. For a separate set, use another profile.')] },
  profiles: { icon: 'users', title: 'Profiles', acts: [['Add profile']], sections: [
    S('', [I('user', 'Personal', 'This profile', 'Current'), I('user', 'Work', 'Its own history, passwords and extensions', 'Open')]),
    S('', [T('Show the profile picker when Orbverse starts', 'pickstart')], 'Profiles stay on this device. There’s no account and nothing syncs.')] }
});

// Right-click menus that the first design drew only as a sheet (Menus), now opening in the window.
const MENUS2 = {
  link: [['Open in a new tab'], ['Open in a new window'], ['Open in a private window'], ['Open in split view'], 0, ['Save link as'], ['Copy link'], ['Copy link text'], 0, ['Inspect', 'Ctrl Shift I']],
  image: [['Open in a new tab'], ['Save image as'], ['Copy image'], ['Copy image link'], ['Search the web for this'], 0, ['Inspect', 'Ctrl Shift I']],
  text: [['Copy', 'Ctrl C'], ['Search the web for “the moon”'], ['Copy link to this text'], ['Print', 'Ctrl P'], 0, ['Inspect', 'Ctrl Shift I']],
  addr: [['Undo', 'Ctrl Z'], ['Cut', 'Ctrl X'], ['Copy', 'Ctrl C'], ['Paste', 'Ctrl V'], ['Paste and go'], 0, ['Site shortcuts'], ['Always show full address']]
};
const AV = { Personal: 'Blue', Work: 'Green', Guest: 'Gray' };

Object.assign(MORE, {
  renderVals() { return this.extend(Component.prototype.renderVals.call(this)); },
  ctx() {
    const of = this.state.of || 'page';
    if (MENUS2[of]) return MENUS2[of].map((r) => this.line(r === 0 ? 0 : [r[0], r[1] || ''], (f) => () => { this.setState({ panel: null }); if (f) f(); }));
    return Component.prototype.ctx.call(this);
  },
  // One shape for every prompt, as on the Prompts sheet. at: 'addr' under the middle of the address bar,
  // 'barRight' under the right end of the bar, 'right' under the menu button, 'mid' in the middle of the page.
  card(c, d, geo) {
    const st = this.state, w = c.w || 320, menuish = !!c.rows && !c.btns && !c.fields;
    const pad = c.pad || (menuish ? '8px' : '18px');
    let x = c.x, y = c.y;
    if (x === undefined) x = c.at === 'addr' ? geo.mid - w / 2 : c.at === 'barRight' ? geo.barR - w : c.at === 'mid' ? (st.w - w) / 2 : c.at === 'left' ? geo.barL : st.w - w - 8;
    if (y === undefined) y = c.at === 'mid' ? 220 : 82;
    const seg = (name, on) => this.seg(name, on, () => {});
    return {
      title: c.title || '', text: c.text || '', textInk: c.tone ? 'var(--' + c.tone + ')' : 'var(--dim)', close: !!c.close,
      hasIc: !!c.ic, ic: icon(c.ic || ''), icInk: c.icTone ? 'var(--' + c.icTone + ')' : 'var(--dim)',
      x: Math.round(x) + 'px', y: y + 'px', w: w + 'px', pad, gap: pad === '8px' ? '0' : '14px', headPad: pad === '8px' ? '8px 12px' : '0',
      scrim: !!c.modal, scrimTop: (st.full ? 0 : 84) + 'px', scrimBg: d ? 'rgba(0,0,0,0.45)' : 'rgba(0,0,0,0.16)',
      hasFields: !!c.fields, fields: (c.fields || []).map((f) => ({ label: f.label || '', lw: (c.lw || 72) + 'px', v: f.v || f.ph || '', ink: f.v ? 'var(--ink)' : 'var(--dim)', face: f.mono ? 'Geist Mono, monospace' : 'inherit', eye: !!f.eye, ring: f.focus ? 'inset 0 0 0 2px var(--dim)' : 'none' })),
      hasRows: !!c.rows, rowsMargin: pad === '8px' ? '0' : '0 -12px',
      rows: (c.rows || []).map((r) => (r === 0 ? { gap: true } : r.h ? { h: r.h } : {
        t: r.t, d: r.d || '', tInk: r.tone && !r.d ? 'var(--' + r.tone + ')' : 'var(--ink)', dInk: r.tone ? 'var(--' + r.tone + ')' : 'var(--dim)',
        hasIc: !!r.ic, ic: icon(r.ic || ''), icInk: r.icTone ? 'var(--' + r.icTone + ')' : r.icInk || 'var(--dim)',
        av: r.av || '', avS: (r.avS || 28) + 'px', avBg: r.av ? HUES[AV[r.t] || 'Gray'][d] + (d ? '33' : '26') : '', avInk: r.av ? HUES[AV[r.t] || 'Gray'][d] : '',
        mh: r.d || r.av ? (r.avS > 40 ? '64px' : '48px') : '32px', pad: r.d || r.av ? '6px 12px' : '0 12px', rad: r.d || r.av ? '12px' : '10px', bg: r.on ? 'var(--sel)' : undefined,
        hasProg: r.p !== undefined, prog: Math.round((r.p || 0) * 100) + '%', k: r.k || '',
        hasOpts: !!r.opts, opts: (r.opts || []).map((o) => seg(o, o === r.pick)),
        b: r.b || '', bBg: r.bMain ? 'var(--ink)' : 'var(--sel)', bInk: r.bMain ? 'var(--base)' : 'var(--ink)',
        toggle: r.toggle !== undefined, track: r.toggle ? 'var(--ink)' : 'var(--off)', knob: r.toggle ? 'var(--base)' : 'var(--pop)', knobAt: r.toggle ? 'flex-end' : 'flex-start',
        check: !!r.check, go: !!r.go, x: !!r.x
      })),
      note: c.note || '', notePad: pad === '8px' ? '4px 12px 8px' : '0',
      hasBtns: !!c.btns, btnAt: c.even ? 'stretch' : 'flex-end', btnPad: pad === '8px' ? '8px 4px 4px' : '0',
      btns: (c.btns || []).map((b) => { const main = b[0] === '*', t = main ? b.slice(1) : b; return { t, flex: c.even ? '1' : 'none', h: c.even ? '34px' : '32px', bg: main ? 'var(--ink)' : 'var(--sel)', ink: main ? 'var(--base)' : 'var(--ink)' }; })
    };
  },
  extend(v) {
    const st = this.state, d = this.theme() === 'dark' ? 1 : 0, w = this.win(), c = this.cur(), id = this.at(c), s = this.site(id), real = id !== 'new', priv = st.win === 'priv';
    const centre = this.opt('addr') === 'Centred' && !(st.app && !priv), typing = st.focus && !this.mid(), centred = centre && !typing, slide = st.slide || 0;
    const bad = ['cert', 'certdate', 'danger'].includes(s.fault);
    const icons = [v.usesLoc, !!st.camOn, !!st.blocked, !!st.keyIcon, !!st.zoomIcon].filter(Boolean).length;
    // Where the bar sits, for prompts that open under it.
    const right = [v.hasExt, v.casting, v.hasMedia, v.hasDl].filter(Boolean).length;
    const barL = 8 + (centre ? 66 : 100) + (v.hasHome ? 34 : 0) + 8, barR = st.w - 8 - 32 - 8 - right * 40;
    const geo = { barL, barR, mid: (barL + barR) / 2 };
    Object.assign(v, {
      reloadOut: !centre, fullMode: !centred, isPriv: v.isPriv && !centred, restFull: !typing && !centred, centred,
      fieldPad: centred ? '0 5px' : '0 14px 0 6px',
      fieldBg: typing ? 'var(--sel)' : centred && st.barHover ? 'color-mix(in srgb, var(--fill) 50%, var(--sel))' : 'var(--fill)',
      barIn: () => { if (!this.state.barHover) this.setState({ barHover: true }); }, barOut: () => { if (this.state.barHover) this.setState({ barHover: false }); },
      cSide: (26 + icons * 30) + 'px', cGrow: String((1 - slide) / (1 + slide)), cPathOp: String(slide), cPath: slide && real ? s.path : '',
      cText: real ? s.host.replace(/^www\./, '') : 'Search or enter address', cInk: real ? 'var(--ink)' : 'var(--dim)',
      cLock: real && !s.http && !s.own && !bad, cWarn: real && (!!s.http || bad), cPriv: priv, cFind: !real,
      cLoc: v.usesLoc, cCam: !!st.camOn, cBlocked: !!st.blocked, cKey: !!st.keyIcon, cZoom: !!st.zoomIcon,
      siteX: (centred ? Math.round(geo.mid - 174) : 120) + 'px', askX: centred ? 'calc(50% - 160px)' : '0',
      hasWs: true, wsLabel: 'Workspaces', showWs: () => this.show('ws'), showWsBg: undefined,
      hasProf: !!st.profiles, profLabel: 'Profiles', showProf: () => this.show('prof'), showProfBg: undefined,
      gesture: !!st.gesture, gx: '20px', gop: '1',
      aiSide: st.ai === 'panel', ai: { head: 'AI panel', text: 'Pick a site to keep beside your tabs. It opens as it is, with your own sign-in.', foot: 'Orbverse sends nothing to these sites. Turn the panel off in Settings, System.', rows: [['Claude', 'claude.ai'], ['ChatGPT', 'chatgpt.com'], ['Gemini', 'gemini.google.com'], ['Perplexity', 'perplexity.ai']].map((r, i) => ({ t: r[0], d: r[1], on: i === st.aiPick, bg: i === st.aiPick ? 'var(--sel)' : undefined })) }
    });
    if (st.ai === 'panel') v.hasSide = false;
    if (v.fcount === 'None') v.fcount = 'No matches';
    // A suggestion that sends the words to an AI search, when the owner turns it on.
    if (st.aimode && v.suggest) v.rows.splice(Math.min(2, v.rows.length), 0, { ic: icon('sparkles'), title: st.q, host: '', kind: 'AI Mode', bg: 'transparent', run: () => {}, enter: () => {} });
    // Sleeping tabs fade, and their preview says so.
    const sleep = st.sleep || [], shown = w.tabs.filter((t) => !(t.g && st.groups[t.g] && st.groups[t.g].shut));
    let n = 0; v.segs.forEach((g) => g.tabs.forEach((f) => { const t = shown[n++]; f.op = t && sleep.includes(t.k) && t.k !== w.cur ? '0.5' : '1'; }));
    if (v.hov.show && st.hover && sleep.includes(st.hover.k)) v.hov.note = 'Sleeping. 140 MB freed';
    // Empty pages say what will show there.
    const empty = { History: 'Pages you open show here. Private windows leave nothing behind.', Downloads: 'Files you download show here.', Bookmarks: 'Press Ctrl D on a page to keep it here.' };
    v.panes.forEach((p) => { if (p.isKit && p.none === 'Nothing here yet' && empty[p.title]) p.none = empty[p.title]; });
    // Prompts from the start state, plus the two menu panels added here.
    const cards = (st.pops || []).slice();
    if (st.panel === 'ws') cards.push({ title: 'Workspaces', at: 'right', w: 288, rows: [{ ic: 'layers', t: 'Home', d: '5 tabs', on: true, check: true }, { ic: 'layers', t: 'Work', d: '8 tabs' }, { ic: 'layers', t: 'Trip', d: '3 tabs' }, 0, { ic: 'plus', t: 'New workspace' }, { ic: 'settings', t: 'Manage workspaces' }] });
    if (st.panel === 'prof') cards.push({ title: 'Profiles', at: 'right', w: 288, rows: [{ av: 'P', t: 'Personal', d: 'This window', on: true, check: true }, { av: 'W', t: 'Work', d: 'Opens in a new window' }, 0, { ic: 'plus', t: 'Add profile' }, { ic: 'hat-glasses', t: 'Private window' }, { ic: 'settings', t: 'Manage profiles' }] });
    v.pops = cards.map((x) => this.card(x, d, geo));
    return v;
  }
});

// The built-in ad blocker (docs/ADBLOCK-PLAN.md). A shield with the blocked count sits in the centred bar,
// right of the domain and before reload. Its panel, "Blocked so far" and "Something not working?" are prompt cards.
// Settings, Privacy, Ad blocker holds modes, lists, allowed sites and your own rules.
Object.assign(DEFAULTS, { ab: true, abmode: 'Standard', abauto: true, 'l:ads': true, 'l:trk': true, 'l:cookie': true, 'l:bad': true, 'l:ann': false, 'l:param': false });
SETTINGS.privacy[1][0].rows.unshift(G('Ad blocker', 'On, Standard', 'settings/adblock'));
Object.assign(SETTINGS, {
  adblock: ['Ad blocker', [
    S('', [T('Ad blocker', 'ab', 'Blocks ads, trackers and cookie notices on every site'), P('Blocking', 'abmode', ['Standard', 'Aggressive'], 'Aggressive also blocks ads that come from the site itself. A few more pages may break.')]),
    S('Blocked so far', [B('4,812 ads, 2,906 trackers, 214 cookie notices', 'Reset', 'Counted on this device since 3 Dec. Private windows aren’t counted.')]),
    S('Lists', [T('Ads', 'l:ads', 'EasyList, uBlock filters. Updated 2 hours ago'), T('Trackers', 'l:trk', 'EasyPrivacy, uBlock Privacy. Updated 2 hours ago'), T('Cookie notices', 'l:cookie', 'EasyList Cookie, uBlock Cookie notices. Updated 2 hours ago'), T('Harmful sites', 'l:bad', 'uBlock Badware risks, URLhaus. Updated 5 hours ago'), T('Annoyances', 'l:ann', 'Newsletter boxes, chat bubbles, social buttons'), T('Tracking in links', 'l:param', 'Takes tracking parts out of addresses'), G('Regional', 'None needed for English'), T('Update lists automatically', 'abauto'), B('', 'Update now')], 'Lists come from EasyList, uBlock Origin and other open projects. Orbverse fetches them from their sites about once a day.'),
    S('Allowed sites', [I('globe', 'ferry.example', 'Off since 12 Dec', ''), I('globe', 'rye.example', 'Off since 2 Dec', ''), B('', 'Add a site')]),
    S('', [G('Your rules', '3 rules', 'settings/adblockrules'), B('A list by its address', 'Add', 'Updates like the lists above')], 'Blocking runs in private windows too.')]],
  adblockrules: ['Your rules', [
    S('', [I('code', 'tidelines.example##.promo-strip', 'Hides one part of a page', ''), I('code', '||cdn.adnet.example^', 'Blocks a server everywhere', ''), I('code', '@@||maps.example^$script', 'Lets one site’s scripts through', ''), B('', 'Add a rule')]),
    S('', [B('Import', 'Choose file', 'A .txt file of rules, such as uBlock Origin’s My filters'), B('Export', 'Export', 'Saves your rules as a .txt file')], 'Rules use the same syntax as uBlock Origin and Adblock Plus.')]]
});
Object.assign(UNDER, { adblock: 'privacy', adblockrules: 'privacy' });

const AB_EXTEND = MORE.extend, AB_CARD = MORE.card;
Object.assign(MORE, {
  card(c, d, geo) {
    const o = AB_CARD.call(this, c, d, geo), on = !!c.headToggle;
    return Object.assign(o, {
      back: !!c.back, headToggle: c.headToggle !== undefined, htTrack: on ? 'var(--ink)' : 'var(--off)', htKnob: on ? 'var(--base)' : 'var(--pop)', htAt: on ? 'flex-end' : 'flex-start',
      hasStats: !!c.stats, stats: (c.stats || []).map((s) => ({ n: s[0], t: s[1], ink: 'var(--ink)' })), statPad: o.pad === '8px' ? '6px 12px 10px' : '0', sub: c.sub || ''
    });
  },
  extend(v) {
    v = AB_EXTEND.call(this, v);
    const st = this.state, ab = st.ab, s = this.site(this.at(this.cur()));
    const show = !!ab && v.centred && !s.own && this.at(this.cur()) !== 'new';
    const n = ab && !ab.off && ab.n ? String(ab.n) : '';
    Object.assign(v, {
      cShield: show, cShieldOn: show && !ab.off, cShieldOff: show && !!ab.off, cShieldN: n,
      cShieldBg: ab && ab.open ? 'var(--sel)' : 'transparent',
      cShieldLabel: !ab ? '' : ab.off ? 'Ad blocker, off for this site' : 'Ad blocker, ' + (ab.n || 0) + ' blocked on this page'
    });
    // The shield is one more live icon: the left spacer grows by its width so the domain stays centred.
    if (show) v.cSide = (parseInt(v.cSide, 10) + 27 + (n ? 4 + 7 * n.length : 0) + 2) + 'px';
    // Rules are technical values, so they use Geist Mono.
    v.panes.forEach((p) => { if (p.isKit && p.title === 'Your rules') p.sections.forEach((x) => x.rows.forEach((r) => { if (r.isItem) r.face = 'Geist Mono, monospace'; })); });
    return v;
  }
});
