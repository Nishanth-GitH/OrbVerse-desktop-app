// Screens added after the first design, for surfaces it left out. Same window, same kit, same sample sites.
// Each board is a start state for the prototype. "act" is a script the picture maker runs before taking the picture.
const at = (s, x) => ({ k: x.k, stack: [].concat(s), i: [].concat(s).length - 1, ...x });
const T = (ids, cur) => ({ tabs: ids.map((s, i) => Array.isArray(s) ? at(s[0], { k: 't' + i, ...s[1] }) : at(s, { k: 't' + i })), cur: 't' + cur });
const own = (...n) => ({ main: T(['tide', ...n.map((x) => 'o:' + x)], 1) });
const g = { g1: { name: 'Trip', hue: 'Blue' } };
const four = T(['tide', ['north', { g: 'g1' }], ['kiln', { g: 'g1' }], 'maps'], 0);
const three = T(['tide', 'north', 'maps'], 0);
const many = T([['wave', { pin: true, mute: true }], ['grid', { pin: true }], ['north', { g: 'g1' }], ['ferry', { g: 'g1' }], ['tide', { g: 'g1' }], ['rye', { g: 'g2' }], ['kiln', { g: 'g2' }], ['s:tide tables', { g: 'g3' }], ['s:rail passes', { g: 'g3' }], 'maps'], 4);
const gg = { g1: { name: 'Trip', hue: 'Blue' }, g2: { name: 'Kitchen', hue: 'Orange' }, g3: { name: 'Work', hue: 'Green', shut: true } };
const err = (f) => ({ main: T(['tide', 'e:' + f + '|ferry'], 1), groups: {} });
const selectAll = `document.querySelector('input[aria-label="Address and search"]').focus();document.querySelector('input[aria-label="Address and search"]').select();`;
const selectMoon = `(()=>{const p=[...document.querySelectorAll('p')].find(x=>x.textContent.startsWith('The reason'));const t=p.firstChild.firstChild||p.firstChild;const walk=document.createTreeWalker(p,NodeFilter.SHOW_TEXT);let n;while((n=walk.nextNode())){const i=n.data.indexOf('the moon');if(i>=0){const r=document.createRange();r.setStart(n,i);r.setEnd(n,i+8);const s=getSelection();s.removeAllRanges();s.addRange(r);break}}})()`;
const abPanel = (o = {}) => ({ at: 'barRight', w: 340, title: o.host || 'tidelines.example', text: 'Ads and trackers are blocked', headToggle: true, stats: [[(o.n || [])[0] || '14', 'Ads'], [(o.n || [])[1] || '8', 'Trackers'], [(o.n || [])[2] || '1', ((o.n || [])[2] || '1') === '1' ? 'Cookie notice' : 'Cookie notices']], sub: o.sub || '', note: o.note || '', rows: [{ ic: 'shield', t: 'Blocking', opts: ['Standard', 'Aggressive'], pick: o.mode || 'Standard' }, { ic: 'code', t: 'Block scripts', toggle: false }, 0, { ic: 'shield-check', t: 'Blocked so far', k: '7,932', go: true }, { ic: 'wrench', t: 'Something not working?', go: true }, { ic: 'settings', t: 'Ad blocker settings', go: true }] });
const saved = [{ id: 'g1', name: 'Trip', hue: 'Blue', ids: ['north', 'ferry', 'tide'] }, { id: 'g9', name: 'Recipes', hue: 'Pink', ids: ['rye'] }];
const ntp = (o = {}) => ({ main: T(['tide', 'new'], 1), groups: {}, closed: ['north', 'rye', 'maps'], kept: saved, ...o });
const hoverBar = `(async()=>{})()`;

export default [
  // The address bar, centred like Safari
  { file: 'AddrCentred', title: 'Address bar at rest, centred', start: { main: four, groups: g } },
  { file: 'AddrHover', title: 'Pointing at the address bar', start: { main: four, groups: g, barHover: true }, hover: 'button[aria-label^="Address:"]' },
  { file: 'AddrSliding', title: 'Address bar sliding left after a click', start: { main: four, groups: g, slide: 0.55 } },
  { file: 'AddrFocused', title: 'Address bar clicked, the whole address picked', start: { main: four, groups: g, focus: true, q: 'tidelines.example/harbour-time' }, act: selectAll },
  { file: 'AddrTyping', title: 'Typing in the centred bar', start: { main: four, groups: g, focus: true, typed: true, q: 'old' } },
  { file: 'AddrLoading', title: 'A page loading', start: { main: T(['tide', ['north', { g: 'g1' }], ['kiln', { g: 'g1' }], 'maps'], 1), groups: g, loading: true } },
  { file: 'AddrNotSecure', title: 'A site that isn’t secure, centred', start: { main: T(['tide', 'north', 'maps'], 2), groups: {} } },
  { file: 'AddrPrivate', title: 'Private window, centred', start: { win: 'priv', priv: T(['wave'], 0) } },
  { file: 'AddrNewTab', title: 'New tab before you type', start: { main: T(['tide', 'new'], 1), groups: {} } },
  { file: 'AddrLight', title: 'Centred bar, light, site using your location', theme: 'light', start: { main: four, groups: g, perms: { 'tide:Location': 'Allow' } } },
  { file: 'AddrNarrow', title: 'Centred bar in a small window', w: 560, start: { main: many, groups: gg } },
  { file: 'AddrMenu', title: 'Right-click the address bar', start: { main: four, groups: g, panel: 'ctx', of: 'addr', x: 560, y: 70 } },

  // Right-click menus in the window
  { file: 'MenuPage', title: 'Right-click the page', start: { main: four, groups: g, panel: 'ctx', of: 'page', x: 520, y: 250 } },
  { file: 'MenuLink', title: 'Right-click a link, light', theme: 'light', start: { main: T(['tide', 'w:search.example|tide tables'], 1), groups: {}, panel: 'ctx', of: 'link', x: 420, y: 230 } },
  { file: 'MenuImage', title: 'Right-click an image', start: { main: T(['kiln', 'tide'], 0), groups: {}, panel: 'ctx', of: 'image', x: 250, y: 360 } },
  { file: 'MenuText', title: 'Right-click picked text', start: { main: four, groups: g, panel: 'ctx', of: 'text', x: 470, y: 572 }, act: selectMoon },

  // A site asks for something
  { file: 'AskCamera', title: 'A site asks for the camera and microphone', start: { main: four, groups: g, pops: [{ at: 'addr', w: 340, title: 'tidelines.example', text: 'wants to use your camera and microphone.', fields: [{ label: 'Camera', v: 'Built-in camera' }, { label: 'Microphone', v: 'Headset' }], lw: 80, btns: ['Block', 'This time', 'Always'], even: true }] } },
  { file: 'CameraOn', title: 'A site using the camera', start: { main: four, groups: g, camOn: true, panel: 'site', perms: { 'tide:Camera': 'Allow', 'tide:Microphone': 'Allow' } } },
  { file: 'AskNotify', title: 'A site asks to send notifications, light', theme: 'light', start: { main: four, groups: g, pops: [{ at: 'addr', title: 'tidelines.example', text: 'wants to send you notifications.', btns: ['Block', 'Allow'], even: true }] } },
  { file: 'AskClipboard', title: 'A site asks to see what you copy', start: { main: four, groups: g, pops: [{ at: 'addr', title: 'tidelines.example', text: 'wants to see text and pictures you copy.', btns: ['Block', 'Allow'], even: true }] } },
  { file: 'PopupBlocked', title: 'A pop-up was blocked', start: { main: four, groups: g, blocked: true, pops: [{ at: 'barRight', w: 340, title: 'Pop-up blocked', text: 'tidelines.example tried to open a window.', rows: [{ ic: 'app-window', t: 'tidelines.example/print-tides', k: 'Open' }], btns: ['Always allow', '*Done'] }] } },
  { file: 'SiteSecure', title: 'About this site, encrypted', start: { main: four, groups: g, panel: 'site' } },

  // Passwords, autofill, zoom, downloads
  { file: 'SavePassword', title: 'Save a password', start: { main: four, groups: g, keyIcon: true, pops: [{ at: 'barRight', w: 340, title: 'Save password?', text: 'For tidelines.example', fields: [{ label: 'Name', v: 'harbourmaster' }, { label: 'Password', v: '••••••••••', eye: true }], btns: ['Never', '*Save'] }] } },
  { file: 'UpdatePassword', title: 'Update a password, light', theme: 'light', start: { main: four, groups: g, keyIcon: true, pops: [{ at: 'barRight', w: 340, title: 'Update password?', text: 'harbourmaster on tidelines.example', fields: [{ label: 'Password', v: '••••••••••••', eye: true }], btns: ['Not now', '*Update'] }] } },
  { file: 'Autofill', title: 'Fill a form from saved details', start: { main: T(['tide', 'maps'], 1), groups: {}, pops: [{ x: 32, y: 490, w: 320, rows: [{ ic: 'user', t: 'harbour@post.example', d: 'Home, 4 Quay Street' }, { ic: 'user', t: 'studio@kiln.example', d: 'Studio, 19 Salt Road' }, 0, { ic: 'settings', t: 'Manage addresses' }] }] } },
  { file: 'SaveCard', title: 'Save a payment card', start: { main: T(['tide', 'kiln'], 1), groups: {}, pops: [{ at: 'barRight', w: 340, title: 'Save this card?', text: 'Kept on this device only. Orbverse asks for your device’s password before filling it.', rows: [{ ic: 'credit-card', t: 'Everyday card', d: 'Ends in 4242, runs out 08/29' }], btns: ['No thanks', '*Save'] }] } },
  { file: 'Zoom', title: 'Zoom changed for one site', start: { main: four, groups: g, zoomIcon: true, zoom: 110, pops: [{ at: 'barRight', w: 300, title: '110%', text: 'Only on tidelines.example', btns: ['−', '+', 'Reset'], even: true }] } },
  { file: 'DownloadBubble', title: 'Downloads while they run', start: { main: four, groups: g, dls: [{ name: 'tide-table-2027.pdf', size: '2 MB', p: 0.62 }, { name: 'winter-64n.zip', size: '48 MB', p: 1 }], pops: [{ title: 'Downloads', w: 340, rows: [{ ic: 'file', t: 'tide-table-2027.pdf', d: '1.2 of 2 MB, 3 seconds left', p: 0.62, b: 'Pause' }, { ic: 'file', t: 'winter-64n.zip', d: '48 MB, done', b: 'Open' }, { ic: 'file', t: 'sheet-2-salt-road.tif', d: '12 MB, done', b: 'Open' }, 0, { ic: 'folder', t: 'Open the downloads folder' }, { ic: 'download', t: 'All downloads', k: 'Ctrl J' }] }] } },
  { file: 'DownloadDanger', title: 'A download that may be harmful, light', theme: 'light', start: { main: four, groups: g, dls: [{ name: 'setup.exe', size: '3 MB', p: 0.99 }], pops: [{ title: 'Downloads', w: 340, rows: [{ ic: 'triangle-alert', icTone: 'caution', t: 'setup.exe', d: 'Isn’t downloaded often. It may be harmful.', tone: 'caution', b: 'Delete', bMain: true }, { ic: 'file', t: 'tide-table-2027.pdf', d: '2 MB, done', b: 'Open' }, 0, { ic: 'download', t: 'All downloads', k: 'Ctrl J' }], note: 'To keep setup.exe anyway, open All downloads.' }] } },

  // Tabs
  { file: 'Sleeping', title: 'Sleeping tabs, and the preview of one', start: { main: T(['tide', 'north', 'kiln', 'maps', 'wave'], 0), groups: {}, sleep: ['t2', 't3', 't4'], hover: { k: 't2', x: 460, y: 42 } } },
  { file: 'FindNone', title: 'Find in page with no matches', start: { main: four, groups: g, finding: true, fq: 'ebb tide' } },
  { file: 'SwipeBack', title: 'Swipe back with two fingers', start: { main: T([['tide', {}], 'north'], 0), groups: {}, gesture: true } },

  // Prompts in the window
  { file: 'RestorePages', title: 'Orbverse closed by accident', start: { main: T(['new'], 0), groups: {}, pops: [{ title: 'Orbverse closed by accident', text: 'Your 7 tabs and 2 groups can come back.', btns: ['Not now', '*Bring back'] }] } },
  { file: 'UpdateReady', title: 'A new version is out', start: { main: four, groups: g, pops: [{ title: 'A new version is out', text: 'Orbverse [VERSION] has security fixes. It downloads from the Orbverse releases page.', btns: ['Later', '*Get it'] }] } },
  { file: 'DefaultBrowser', title: 'Make Orbverse the default browser', start: { main: T(['new'], 0), groups: {}, pops: [{ at: 'left', title: 'Open links in Orbverse?', text: 'Windows asks you to pick it in its own settings.', btns: ['Not now', '*Make default'] }] } },
  { file: 'Alert', title: 'A site shows a message', start: { main: four, groups: g, pops: [{ at: 'mid', modal: true, title: 'tidelines.example says', text: 'Your tide list is saved.', btns: ['*OK'] }] } },
  { file: 'Confirm', title: 'A site asks you to confirm, light', theme: 'light', start: { main: four, groups: g, pops: [{ at: 'mid', modal: true, title: 'tidelines.example asks', text: 'Delete the list “Spring tides”?', btns: ['Cancel', '*OK'] }] } },
  { file: 'LeaveSite', title: 'Leave a page with unsaved changes', start: { main: T(['tide', 'film'], 1), groups: {}, pops: [{ at: 'mid', modal: true, title: 'Leave this page?', text: 'What you typed may be lost.', btns: ['Stay', '*Leave'] }] } },
  { file: 'SignIn', title: 'A site asks for a name and password', start: { main: T(['tide', 'new'], 1), groups: {}, pops: [{ at: 'mid', modal: true, w: 360, title: 'ferry.example wants a password', text: 'The connection is encrypted.', fields: [{ ph: 'Name', focus: true }, { ph: 'Password' }], btns: ['Cancel', '*Sign in'] }] } },
  { file: 'Unresponsive', title: 'A page stops answering', start: { main: four, groups: g, pops: [{ at: 'mid', modal: true, title: 'This page isn’t answering', text: 'tidelines.example. Wait for it, or close it to free the tab.', btns: ['Close page', '*Wait'] }] } },

  // Error pages
  { file: 'ErrNoSite', title: 'A site that can’t be found', start: err('dns') },
  { file: 'ErrTimeout', title: 'A site taking too long', start: err('timeout') },
  { file: 'ErrBlocked', title: 'A blocked page', start: err('blocked') },
  { file: 'ErrMemory', title: 'A page out of memory', start: err('memory') },
  { file: 'ErrCertDate', title: 'A certificate that ran out, light', theme: 'light', start: err('certdate') },

  // Workspaces and profiles
  { file: 'Workspaces', title: 'Workspaces page', start: own('workspaces') },
  { file: 'WorkspaceSwitch', title: 'Switch workspace from the menu', start: { main: four, groups: g, panel: 'ws' } },
  { file: 'WorkspaceNew', title: 'Name a new workspace', start: { main: four, groups: g, pops: [{ title: 'New workspace', text: 'Starts with a new tab. Your other tabs stay in Home.', fields: [{ v: 'Harbour research', focus: true }], btns: ['Cancel', '*Create'] }] } },
  { file: 'ProfilePicker', title: 'Profile picker when Orbverse starts', start: { main: T(['new'], 0), groups: {}, full: true, pops: [{ at: 'mid', y: 190, w: 400, pad: '8px', title: 'Who’s browsing?', text: 'Each profile keeps its own history, passwords and extensions.', rows: [{ av: 'P', avS: 44, t: 'Personal', d: 'Last used today' }, { av: 'W', avS: 44, t: 'Work', d: 'Last used yesterday' }, 0, { ic: 'plus', t: 'Add profile' }, { ic: 'hat-glasses', t: 'Private window' }, 0, { t: 'Show this when Orbverse starts', toggle: true }] }] } },
  { file: 'ProfileSwitch', title: 'Switch profile from the menu', start: { main: four, groups: g, profiles: true, panel: 'prof' } },
  { file: 'Profiles', title: 'Profiles page', start: own('profiles') },

  // Optional AI, off by default
  { file: 'AiModeSuggest', title: 'AI Mode in the suggestions, when turned on', start: { main: four, groups: g, focus: true, typed: true, q: 'why do tides lag the moon', aimode: true } },
  { file: 'AiPanel', title: 'AI panel, when turned on', start: { main: four, groups: g, ai: 'panel', aiPick: 0 } },

  // The built-in ad blocker (docs/ADBLOCK-PLAN.md): shield and count in the centred bar, its panel, settings
  { file: 'AdblockBar', title: 'Ad blocker: shield and count in the centred bar', start: { main: four, groups: g, ab: { n: 23 } } },
  { file: 'AdblockPanel', title: 'Ad blocker panel, on for this site', start: { main: four, groups: g, ab: { n: 23, open: true }, pops: [abPanel()] } },
  { file: 'AdblockPanelOff', title: 'Ad blocker panel, turned off for this site', start: { main: four, groups: g, ab: { off: true, open: true }, pops: [{ at: 'barRight', w: 340, title: 'tidelines.example', text: 'Ads and trackers are allowed here', headToggle: false, sub: 'Turned off for this site. Your other sites are still protected.', rows: [0, { ic: 'shield-check', t: 'Blocked so far', k: '7,932', go: true }, { ic: 'settings', t: 'Ad blocker settings', go: true }] }] } },
  { file: 'AdblockSnapshot', title: 'Ad blocker: blocked so far, on this device', start: { main: four, groups: g, ab: { n: 23, open: true }, pops: [{ at: 'barRight', w: 340, back: true, title: 'Blocked so far', text: 'Counted on this device since 3 Dec. Nothing is sent anywhere.', stats: [['4,812', 'Ads'], ['2,906', 'Trackers'], ['214', 'Cookie notices']], sub: 'This week: 612 ads, 398 trackers, 31 cookie notices', rows: [{ h: 'Most blocked' }, { ic: 'globe', t: 'ads.adnet.example', k: '1,204' }, { ic: 'globe', t: 'pixel.trackco.example', k: '861' }, { ic: 'globe', t: 'cdn.bannerhub.example', k: '540' }, { h: 'On this page' }, { ic: 'globe', t: 'ads.adnet.example', k: '9' }, { ic: 'globe', t: 'consent.cmp.example', k: '1' }], btns: ['Reset counts'] }] } },
  { file: 'AdblockFix', title: 'Ad blocker: something not working?', start: { main: four, groups: g, ab: { n: 31, open: true }, pops: [{ at: 'barRight', w: 340, back: true, title: 'Something not working?', text: 'Try one at a time. Each one reloads the page.', rows: [{ ic: 'shield', t: 'Use Standard blocking here', d: 'Aggressive can break pages', b: 'Try' }, { ic: 'code', t: 'Let scripts run', d: 'Scripts are blocked on this site', b: 'Try' }, { ic: 'shield-off', t: 'Turn off for this site', b: 'Turn off' }, { ic: 'refresh-cw', t: 'Update lists now', d: 'Updated 3 hours ago', b: 'Update' }], note: 'The people who keep the lists fix most sites within a day.' }] } },
  { file: 'AdblockPanelLight', title: 'Ad blocker panel, light', theme: 'light', start: { main: four, groups: g, ab: { n: 23, open: true }, pops: [abPanel()] } },
  { file: 'AdblockPrivate', title: 'Ad blocker in a private window', start: { win: 'priv', priv: T(['wave'], 0), ab: { n: 12, open: true }, pops: [abPanel({ host: 'longwave.example', n: ['7', '5', '0'], sub: 'Counts from private windows aren’t kept.' })] } },
  { file: 'AdblockOtherBlocker', title: 'Ad blocker panel when another blocker extension is on', start: { main: four, groups: g, ab: { n: 23, open: true }, pops: [abPanel({ note: 'uBlock Origin is blocking too. If a page breaks, try turning one of them off.' })] } },
  { file: 'AdblockPrivacy', title: 'Settings, privacy, light, with the Ad blocker row', theme: 'light', start: own('settings/privacy') },
  { file: 'AdblockSettings', title: 'Settings, privacy, ad blocker', h: 1400, start: own('settings/adblock') },
  { file: 'AdblockRules', title: 'Settings, ad blocker, your rules', start: own('settings/adblockrules') },

  // Empty states, light theme, laptop size
  { file: 'HistoryEmpty', title: 'History with nothing in it', start: { ...own('history'), hist: [] } },
  { file: 'DownloadsEmpty', title: 'Downloads with nothing in it, light', theme: 'light', start: { ...own('downloads'), dls: [] } },
  { file: 'BookmarksEmpty', title: 'Bookmarks with nothing in it', start: { ...own('bookmarks'), marks: [] } },
  { file: 'MenuLight', title: 'The menu, light', theme: 'light', start: { main: four, groups: g, panel: 'menu' } },
  { file: 'NewTabLight', title: 'New tab, light', theme: 'light', start: { main: T(['new'], 0), groups: {}, focus: true } },
  { file: 'SettingsLight', title: 'Settings, appearance, light, with the address bar choice', theme: 'light', start: own('settings/appearance') },
  { file: 'Laptop', title: 'A 1366 × 768 laptop screen', w: 1366, h: 768, start: { main: many, groups: gg } },
  // Orbverse 1 as built in code (docs/DESIGN.md, "Prototype update 2026-12-28 (matches v1 code)")
  { file: 'V1_Main', title: 'v1: the window as built, ad blocker shield and a sleeping tab', start: { main: four, groups: g, sleep: ['t3'] } },
  { file: 'V1_NewTab', title: 'v1: new tab page with the prompt box', start: ntp({ focus: true }) },
  { file: 'V1_NewTabTyping', title: 'v1: typing in the prompt box, AI Mode', start: ntp({ focus: true, typed: true, q: 's' }) },
  { file: 'V1_NewTabSearch', title: 'v1: typing in the prompt box, Search', start: ntp({ focus: true, typed: true, q: 'tide', nmode: 'search' }) },
  { file: 'V1_NewTabLight', title: 'v1: new tab page, light', theme: 'light', start: ntp({ focus: true }) },
  { file: 'V1_NewTabPicture', title: 'v1: new tab page on the Dusk picture', start: ntp({ focus: true, set: { nback: 'Dusk' } }) },
  { file: 'V1_PrivateNewTab', title: 'v1: private window new tab page', start: { win: 'priv', priv: T(['new'], 0), focus: true } },
  { file: 'V1_AddrTyping', title: 'v1: typing in the address bar, Google suggestions', start: { main: four, groups: g, focus: true, typed: true, up: true, q: 'tide' } },
  { file: 'V1_Google', title: 'v1: a search opens Google’s own page (stand-in)', start: { main: T(['tide', 'g:why do tides lag the moon'], 1), groups: {} } },
  { file: 'V1_GoogleAI', title: 'v1: AI Mode opens Google’s AI Mode page (stand-in)', start: { main: T(['tide', 'g:why do tides lag the moon~~ai'], 1), groups: {} } },
  { file: 'V1_Menu', title: 'v1: the menu, with Exit', start: { main: four, groups: g, panel: 'menu' } },
  { file: 'V1_ShieldPanel', title: 'v1: ad blocker panel from the shield', start: { main: four, groups: g, abp: true } },
  { file: 'V1_TabMenu', title: 'v1: right-click a tab, Keep this site awake', start: { main: four, groups: g, panel: 'ctx', of: 't3', x: 700, y: 34 } },
  { file: 'V1_LinkPreview', title: 'v1: link preview after Alt+click', start: { main: four, groups: g, lp: 'ferry' } },
  { file: 'V1_LinkPreviewLight', title: 'v1: link preview, light', theme: 'light', start: { main: four, groups: g, lp: 'wave' } },
  { file: 'V1_LinkMenu', title: 'v1: right-click a link, Preview link', start: { main: four, groups: g, panel: 'ctx', of: 'link', x: 420, y: 300 } },
  { file: 'V1_Welcome', title: 'v1: chrome://welcome on first run, step 1 Hello', wait: 1100, start: { main: T(['o:welcome'], 0), groups: {} } },
  { file: 'V1_DefaultBubble', title: 'v1: Open links in Orbverse? (once per install)', start: { main: T(['tide'], 0), groups: {}, pops: [{ at: 'left', title: 'Open links in Orbverse?', text: 'Windows asks you to pick it in its own settings.', btns: ['Not now', '*Make default'] }] } },
  { file: 'V1_SettingsAppearance', title: 'v1: Settings, Appearance', h: 900, start: own('settings/appearance') },
  { file: 'V1_SettingsColour', title: 'v1: Settings, Colour, nine hues', start: own('settings/colour') },
  { file: 'V1_SettingsSearch', title: 'v1: Settings, Search, Google by default', start: own('settings/search') },
  { file: 'V1_SettingsPrivacy', title: 'v1: Settings, Privacy', h: 1540, start: own('settings/privacy') },
  { file: 'V1_SettingsPerformance', title: 'v1: Settings, Performance', h: 900, start: own('settings/performance') },
  { file: 'V1_SettingsProtected', title: 'v1: Site settings, Protected content', start: own('settings/protected') },
  { file: 'V1_SettingsStartup', title: 'v1: Settings, On startup, default browser', start: own('settings/startup') },
  { file: 'V1_SpeedReport', title: 'v1: chrome://speed-report', h: 1640, start: own('speed-report') },
  { file: 'V1_Workspaces', title: 'v1: switch workspace from the menu', start: { main: four, groups: g, panel: 'ws' } },
  { file: 'V1_Sleeping', title: 'v1: sleeping tabs at 50 %, hover card says so', start: { main: T(['tide', 'north', 'kiln', 'maps', 'wave'], 0), groups: {}, sleep: ['t2', 't3', 't4'], hover: { k: 't2', x: 460, y: 42 } } },
  // Merged after the 2026-12-28 update (docs/DESIGN.md §11, "Prototype update 2026-12-29").
  { file: 'V1_NewTabPlus', title: 'v1: the prompt box “+” menu', start: ntp({ focus: true, plus: true }) },
  { file: 'V1_NewTabPlusLight', title: 'v1: the prompt box “+” menu, light', theme: 'light', start: ntp({ focus: true, plus: true, psel: 1 }) },
  { file: 'V1_NewTabPlusPicture', title: 'v1: the “+” menu on the Dusk picture', start: ntp({ focus: true, plus: true, set: { nback: 'Dusk' } }) },
  { file: 'V1_PrivateNewTabPlus', title: 'v1: the “+” menu in a private window', start: { win: 'priv', priv: T(['new'], 0), focus: true, plus: true } },
  { file: 'V1_PlusLens', title: 'v1: Add images opens Google Lens (stand-in)', start: { main: T(['tide', 'k:lens'], 1), groups: {} } },
  { file: 'V1_PlusFiles', title: 'v1: Add files opens AI Mode with the typed text (stand-in)', start: { main: T(['tide', 'k:files|tide tables for june'], 1), groups: {} } },
  { file: 'V1_PlusGemini', title: 'v1: Create images and Canvas open Gemini (stand-in)', start: { main: T(['tide', 'k:canvas'], 1), groups: {} } },
  { file: 'V1_SiteInfo', title: 'v1: lock icon, Protections, Forget this site, Keep this site awake', start: { main: four, groups: g, panel: 'site' } },
  { file: 'V1_SiteInfoOff', title: 'v1: lock icon, protections off for this site', start: { main: four, groups: g, panel: 'site', protOff: ['tidelines.example'], forget: ['tidelines.example'], awake: ['tidelines.example'] } },
  { file: 'V1_SiteInfoLight', title: 'v1: lock icon, light', theme: 'light', start: { main: four, groups: g, panel: 'site', awake: ['tidelines.example'] } },
  { file: 'V1_PrivateSiteInfo', title: 'v1: lock icon in a private window, no Forget or Keep awake', start: { win: 'priv', priv: T(['tide'], 0), panel: 'site' } },
  { file: 'V1_SavePasswordWeak', title: 'v1: Save password?, easy to guess', start: { main: four, groups: g, keyIcon: true, pops: [{ at: 'barRight', w: 340, title: 'Save password?', text: 'For tidelines.example', fields: [{ label: 'Name', v: 'harbourmaster' }, { label: 'Password', v: '••••••', eye: true }], note: 'This password is easy to guess. Change it on this site to a stronger one.', btns: ['Never', '*Save'] }] } },
  { file: 'V1_InternalPages', title: 'v1: orbverse://pages', h: 1400, start: own('pages') },
  { file: 'V1_SettingsNewTab', title: 'v1: Settings, Appearance, New tab page', start: own('settings/newtab') },
  { file: 'V1_SettingsAddress', title: 'v1: orbverse:// in the address bar, full address', start: { ...own('settings/privacy'), set: { addr: 'Full address' } } },
  // Extras merged 2026-12-29 (docs/DESIGN.md §11, "Prototype update 2026-12-29, extras").
  ...(() => {
    const ex = T(['tide', 'kiln', 'wave', 'maps'], 0), xg = { groups: {} };
    const W = (ob) => ({ main: T(['o:welcome'], 0), groups: {}, ob });
    const rows = (st) => Object.entries(st).map(([k, v]) => ({ k, st: v }));
    return [
      { file: 'V1_CommandBar', title: 'v1: command bar, typing "clear"', start: { main: ex, ...xg, cb: { q: 'clear', sel: 0 } } },
      { file: 'V1_CommandBarEmpty', title: 'v1: command bar, empty: recent, open tabs, suggested actions', start: { main: ex, ...xg, cb: { q: '', sel: 0 }, cbRecent: ['protections', 'new_workspace'] } },
      { file: 'V1_CommandBarEmptyLight', title: 'v1: command bar, empty, light', theme: 'light', start: { main: ex, ...xg, cb: { q: '', sel: 0 }, cbRecent: ['protections', 'new_workspace'] } },
      { file: 'V1_CommandBarActions', title: 'v1: command bar, ">scr" (actions only)', start: { main: ex, ...xg, cb: { q: '>scr', sel: 1 } } },
      { file: 'V1_CommandBarNone', title: 'v1: command bar, no matches', start: { main: ex, ...xg, cb: { q: 'qqzx', sel: 0 } } },
      { file: 'V1_MoreMenu', title: 'v1: menu, More: Command bar and Screenshot rows', start: { main: ex, ...xg, panel: 'more' } },
      { file: 'V1_Split', title: 'v1: split view, one pill in the tab strip, mini toolbar on the other side', start: { main: ex, ...xg, split: 't1', splRatio: 0.5 } },
      { file: 'V1_SplitMenu', title: 'v1: split view, mini toolbar menu', start: { main: ex, ...xg, split: 't1', splRatio: 0.5, splMenu: true } },
      { file: 'V1_SplitStacked', title: 'v1: split view, stacked top and bottom, 60 / 40', start: { main: ex, ...xg, split: 't1', splRatio: 0.6, splStack: true } },
      { file: 'V1_SplitLight', title: 'v1: split view, light, pointer on the divider handle', theme: 'light', mouse: [600, 400], start: { main: ex, ...xg, split: 't1', splRatio: 0.5 } },
      { file: 'V1_Reading', title: 'v1: reading mode (F9), full tab, Geist', start: { main: ex, ...xg, rdTabs: ['t0'] } },
      { file: 'V1_ReadingFont', title: 'v1: reading mode, font menu', start: { main: ex, ...xg, rdTabs: ['t0'], rdMenu: 'font' } },
      { file: 'V1_ReadingColours', title: 'v1: reading mode, colours menu, Light picked', start: { main: ex, ...xg, rdTabs: ['t0'], rdMenu: 'col', rdCol: 'Light' } },
      { file: 'V1_ReadingSerifDark', title: 'v1: reading mode, Serif on Dark, in a light window', theme: 'light', start: { main: ex, ...xg, rdTabs: ['t0'], rdFont: 'Serif', rdCol: 'Dark' } },
      { file: 'V1_ScreenshotBar', title: 'v1: screenshot, capture bar (Ctrl+Shift+S)', start: { main: ex, ...xg, cap: { m: 'bar', mode: 'sel', box: null } } },
      { file: 'V1_ScreenshotSelect', title: 'v1: screenshot, drawing a selection', start: { main: ex, ...xg, cap: { m: 'bar', mode: 'sel', box: { x: 262, y: 154, w: 676, h: 300 } } } },
      { file: 'V1_ScreenshotCard', title: 'v1: screenshot, result card, Copy first', start: { main: ex, ...xg, cap: { m: 'card', kind: 'full', w: 1200, h: 4180 } } },
      { file: 'V1_ScreenshotCardLight', title: 'v1: screenshot, result card of a selection, light', theme: 'light', start: { main: ex, ...xg, cap: { m: 'card', kind: 'sel', w: 676, h: 300 } } },
      { file: 'V1_ScreenshotSaved', title: 'v1: screenshot, "Saved to Downloads" toast (top centre)', start: { main: ex, ...xg, xt: { kind: 'saved' } } },
      { file: 'V1_ProtectionsToast', title: 'v1: Alt+Shift+S, "Protections off" toast with Undo', start: { main: ex, ...xg, protOff: ['tidelines.example'], xt: { kind: 'prot', host: 'tidelines.example', off: true } } },
      { file: 'V1_SettingsForgotten', title: 'v1: Settings, Privacy, sites forgotten when closed', h: 1760, start: { ...own('settings/privacy'), forget: ['tidelines.example', 'oldmaps.example'], fgOpen: true } },
      { file: 'V1_PrivateNewTabSuggest', title: 'v1: private window new tab page, search suggestions only', start: { win: 'priv', priv: T(['new'], 0), focus: true, typed: true, q: 'tide' } },
      { file: 'V1_Scrollbar', title: 'v1: overlay scrollbar at rest (pointer over the page)', start: own('settings/privacy') },
      { file: 'V1_ScrollbarHover', title: 'v1: overlay scrollbar, pointer on it', mouse: [1194, 220], start: own('settings/privacy') },
      { file: 'V1_ScrollbarLight', title: 'v1: overlay scrollbar, command bar list, light', theme: 'light', mouse: [880, 300], start: { main: ex, ...xg, cb: { q: 'e', sel: 0 } } },
      { file: 'V1_Welcome_Import', title: 'v1: welcome 2, Bring your stuff: one row per profile', start: W({ step: 1 }) },
      { file: 'V1_Welcome_ImportChrome', title: 'v1: welcome 2, imported from Chrome: counts, passwords locked, Import file', start: W({ step: 1, imp: 'done', rows: rows({ bm: 'done', pw: 'pwlock', hist: 'done' }) }) },
      { file: 'V1_Welcome_ImportFirefox', title: 'v1: welcome 2, Firefox is open: Close Firefox to import, Retry', start: W({ step: 1, browser: 'firefox', imp: 'done', ffOpen: false, rows: rows({ bm: 'locked', pw: 'locked', hist: 'locked' }) }) },
      { file: 'V1_Welcome_Importing', title: 'v1: welcome 2, importing in the background', start: W({ step: 1, imp: 'run', rows: rows({ bm: 'done', pw: 'run', hist: 'wait' }) }) },
      { file: 'V1_Welcome_Toast', title: 'v1: welcome 3, "Imported from Chrome" notice after carrying on', start: W({ step: 2, imp: 'done', toast: 'Imported from Chrome' }) },
      { file: 'V1_Welcome_Default', title: 'v1: welcome 5, Default browser only (Pin row hidden)', start: W({ step: 4 }) },
      { file: 'V1_Welcome_Done', title: 'v1: welcome 6, You’re set', wait: 900, start: W({ step: 5 }) }
    ];
  })(),
  // First-run onboarding design (docs/ONBOARDING-PLAN.md). Built since; these stay the visual reference (with the Pin row).
  ...[
    ['Onboard_1_Hello', 'Onboarding 1: Hello', { step: 0 }],
    ['Onboard_2_Import', 'Onboarding 2: Bring your stuff', { step: 1 }],
    ['Onboard_2_Importing', 'Onboarding 2: importing from Chrome', { step: 1, imp: 'run', k: 1 }],
    ['Onboard_2_Imported', 'Onboarding 2: import done', { step: 1, imp: 'done', k: 3 }],
    ['Onboard_3_Look', 'Onboarding 3: Make it yours', { step: 2 }],
    ['Onboard_3_Look_Light', 'Onboarding 3: Make it yours, light with Blue', { step: 2 }, 'light', { tint: 'Blue' }],
    ['Onboard_4_Private', 'Onboarding 4: Private by default', { step: 3 }],
    ['Onboard_5_Default', 'Onboarding 5: Default browser and taskbar', { step: 4 }],
    ['Onboard_5_Default_Done', 'Onboarding 5: Orbverse is default, Pinned', { step: 4, def: 2, pin: 2 }],
    ['Onboard_6_Done', 'Onboarding 6: You’re set', { step: 5 }]
  ].map(([file, title, ob, theme, set]) => ({ file, title: 'Design reference: ' + title, ...(theme ? { theme } : {}), scale: 2, wait: 1100, start: { main: T(['o:welcome'], 0), groups: {}, ob: { pinOffer: true, ...ob }, ...(set ? { set } : {}) } }))
].map((b) => ({ ...b, file: b.file + '.dc.html', page: 'new', x: 0, y: 0, w: b.w || 1200, h: b.h || 760 }));
