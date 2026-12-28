// Orbverse's own pages. One kit draws them all: title, optional sections list, optional search, then groups of rows.
const T = (t, key, d) => ({ kind: 'toggle', t, key, d });
const P = (t, key, opts, d) => ({ kind: 'pick', t, key, opts, d });
const G = (t, v, to, d) => ({ kind: 'go', t, v, to, d });
const B = (t, b, d, act) => ({ kind: 'btn', t, b, d, act });
const I = (icon, t, d, meta, to) => ({ kind: 'item', icon, t, d, v: meta, to, x: true });
const V = (t, v) => ({ kind: 'kv', t, v });
const F = (t, key, ph) => ({ kind: 'field', t, key, ph });
const S = (h, rows, d) => ({ h, rows, d });

const SETTINGS = {
  appearance: ['Appearance', [
    S('', [P('Mode', 'theme', ['Dark', 'Light', 'System']), G('Colour', '', 'settings/colour'), P('Tabs', 'tabs', ['On top', 'On the side']), P('Address bar', 'addr', ['Centred', 'Full address']), T('Bookmarks bar', 'bar'), T('Home button', 'home'), G('New tab page', '', 'settings/newtab'), T('Page previews when you point at a tab', 'previews')]),
    S('Text', [P('Font size', 'font', ['Small', 'Medium', 'Large']), P('Page zoom', 'zoom', ['90%', '100%', '110%', '125%']), G('Fonts', 'Site default', 'settings/fonts')])]],
  search: ['Search', [S('', [P('Search engine', 'engine', ['Google', 'Bing', 'DuckDuckGo', 'Brave', 'Ecosia', 'Perplexity']), T('Suggestions as you type', 'suggest'), G('Site shortcuts', '', 'settings/shortcuts', 'Type a short word, then Tab, to search one site')])]],
  autofill: ['Passwords and autofill', [
    S('', [G('Passwords', '3 saved', 'passwords'), G('Payment methods', '', 'settings/cards'), G('Addresses', '', 'settings/addresses')]),
    S('', [T('Offer to save passwords', 'savepw'), T('Offer to save payment methods', 'savepay'), T('Offer to save addresses', 'saveaddr')])]],
  privacy: ['Privacy', [
    S('', [G('Delete browsing data', '', 'clear'), P('Cookies from other sites', 'cookies', ['Block', 'Block in private', 'Allow']), T('Ask sites not to track you', 'dnt'), G('Site settings', '', 'settings/sites')]),
    S('Security', [T('Warn about dangerous sites', 'safe', 'Needs a list of dangerous sites. Chromium’s comes from Google.'), T('Always use a secure connection', 'https'), P('Secure DNS', 'dns', ['Automatic', 'Off']), G('Certificates', '', 'certificates'), G('Security keys', '', 'settings/keys')])]],
  sites: ['Site settings', [
    S('Sites have to ask', ['Location', 'Camera', 'Microphone', 'Notifications', 'Bluetooth', 'USB devices', 'Serial ports', 'HID devices', 'MIDI devices', 'File editing', 'Clipboard', 'Window management', 'Virtual and augmented reality'].map((t) => P(t, 'p:' + t, ['Ask', 'Block']))),
    S('Sites can use', ['JavaScript', 'Images', 'Sound', 'Pop-ups', 'Motion sensors', 'Background sync', 'Automatic downloads', 'Protocol handlers', 'Payment handlers', 'Protected content', 'Insecure content'].map((t) => P(t, 'c:' + t, ['Allow', 'Block'])))]],
  performance: ['Performance', [S('', [T('Memory saver', 'memory', 'Puts tabs you aren’t using to sleep'), P('How soon', 'soon', ['Later', 'Balanced', 'Sooner']), T('Energy saver', 'energy', 'Fewer effects when the battery is low'), T('Preload pages', 'preload', 'Loads pages you’re likely to open next')])]],
  startup: ['On startup', [S('', [P('Open', 'startup', ['A new tab', 'Where you left off', 'Set pages']), B('Default browser', 'Make default', 'Links in other apps open in Orbverse')])]],
  downloads: ['Downloads', [S('', [B('Save to', 'Change', 'Downloads'), T('Ask where to save each file', 'askdl'), T('Show when a download finishes', 'showdl')])]],
  languages: ['Languages', [S('', [G('Page language', 'English', 'settings/spoken'), T('Check spelling', 'spell'), G('Your words', '', 'settings/words'), P('Translate pages', 'translate', ['Ask', 'Never'], 'Chromium’s translation comes from Google')])]],
  accessibility: ['Accessibility', [S('', [T('Show a ring around the focused item', 'ring'), T('Move through pages with a text cursor', 'caret'), T('Swipe to go back and forward', 'swipe'), T('Live captions', 'captions'), G('Caption style', '', 'settings/captions')])]],
  system: ['System', [
    S('', [T('Use graphics acceleration', 'gpu'), T('Keep running when windows are closed', 'bg'), G('Proxy', 'System')]),
    S('', [B('Reset settings', 'Reset', 'Bookmarks, history and passwords stay', 'reset')])]],
  colour: ['Colour', [
    S('', [{ kind: 'tint', t: 'Window tint' }]),
    S('', [B('Theme from a folder', 'Choose', 'A theme made for Chromium')], 'Themes from the Chrome Web Store need Google’s store.')]],
  newtab: ['New tab page', [S('', [T('Logo', 'nlogo'), T('Search bar', 'nsearch'), T('Shortcuts', 'ncuts'), P('Shortcuts show', 'nkind', ['My own', 'Most visited']), T('Recently closed', 'nclosed'), T('Tab groups', 'ngroups')]), S('', [P('Background', 'nback', ['None', 'Winter', 'Dusk', 'Pines'])], 'Add your own picture from Customise, on the page itself.')]],
  fonts: ['Fonts', [S('', [P('Standard', 'fstd', ['Times', 'Georgia', 'System']), P('Serif', 'fserif', ['Times', 'Georgia']), P('Sans serif', 'fsans', ['Arial', 'System']), P('Fixed width', 'fmono', ['Courier', 'System'])]), S('', [P('Smallest text', 'fmin', ['Any', '10', '12', '14'])], 'Sites that pick their own fonts keep them.')]],
  captions: ['Caption style', [S('', [P('Size', 'capsize', ['Small', 'Medium', 'Large']), P('Text', 'capink', ['White', 'Yellow', 'Black']), P('Background', 'capback', ['Black', 'White', 'None']), P('See-through', 'capclear', ['0%', '25%', '50%'])])]],
  spoken: ['Page language', [S('', [I('languages', 'English', 'Shown first'), I('languages', 'Norwegian', 'If a site has no English')].map((r) => Object.assign(r, { v: 'Move up' }))), S('', [B('', 'Add a language')])]],
  words: ['Your words', [S('', [B('', 'Add a word', '', 'new-word')], 'Spelling never marks these.')]],
  word: ['Word', [S('', [F('Word', 'name')]), S('', [B('', 'Save', '', 'save-word')])]],
  keys: ['Security keys', [S('', [B('PIN', 'Set', 'Some sites ask for it with your key'), B('Sign-in details on the key', 'Show'), B('Fingerprints', 'Add'), B('Reset the key', 'Reset', 'It stops working on every site you use it with')], 'Plug the key in first.')]],
  shortcuts: ['Site shortcuts', [S('', [B('', 'Add a shortcut', '', 'new-shortcut')]), S('Built in', [V('@tabs', 'Open tabs'), V('@bookmarks', 'Bookmarks'), V('@history', 'History')], 'Type the word in the address bar, then press Tab.')]],
  shortcut: ['Shortcut', [S('', [F('Name', 'name', 'Tidelines'), F('Word', 'key', 'tide'), F('Site', 'host', 'tidelines.example')]), S('', [B('', 'Save', '', 'save-shortcut')])]],
  addresses: ['Addresses', [S('', [B('', 'Add an address', '', 'new-address')], 'Kept on this device only.')]],
  address: ['Address', [S('', [F('Name', 'name', 'Home'), F('Street', 'street'), F('Town or city', 'town'), F('Postcode', 'code'), F('Country', 'country'), F('Phone', 'phone'), F('Email', 'email')]), S('', [B('', 'Save', '', 'save-address')])]],
  cards: ['Payment methods', [S('', [B('', 'Add a card', '', 'new-card')]), S('', [T('Ask for your device’s password before filling', 'lockpay'), T('Let sites check if you have a card saved', 'sitepay')], 'Kept on this device only.')]],
  card: ['Card', [S('', [F('Name', 'name', 'Everyday card'), F('Card number', 'number'), F('Runs out', 'until', 'MM/YY')]), S('', [B('', 'Save', '', 'save-card')])]],
  data: ['Import and export', [
    S('Bring in', [B('From another browser', 'Choose', 'Bookmarks, history, passwords and settings', 'welcome'), B('Bookmarks file', 'Choose file'), B('Passwords file', 'Choose file')]),
    S('Take out', [B('Bookmarks', 'Export', 'One file that any browser can open'), B('Passwords', 'Export', 'The file isn’t encrypted, so delete it when you’re done')], 'Orbverse has no account, so nothing syncs. These files move your things between devices.')]],
  about: ['About Orbverse', [S('', [V('Version', '[VERSION]'), V('Built on Chromium', '[CHROMIUM VERSION]'), B('Updates', 'Check', 'Last checked [TIME]')]), S('', [G('Open source licences', '', 'credits'), G('Terms', '', 'terms'), G('All internal pages', '', 'pages')])]]
};
const NAV = ['appearance', 'search', 'autofill', 'privacy', 'performance', 'startup', 'downloads', 'languages', 'accessibility', 'system', 'data', 'about'];

// Settings pages that sit under another one in the list.
const UNDER = { sites: 'privacy', keys: 'privacy', colour: 'appearance', fonts: 'appearance', newtab: 'appearance', shortcuts: 'search', shortcut: 'search', addresses: 'autofill', address: 'autofill', cards: 'autofill', card: 'autofill', spoken: 'languages', words: 'languages', word: 'languages', captions: 'accessibility' };
const EXTS = { ads: ['Ad blocker', 'Hide ads on every page', 'Downloads its filter lists'], ruler: ['Page ruler', 'Read and change the page when you click it', 'Nothing'], words: ['Word count', 'Read the page when you click it', 'Nothing'] };
const extPage = (k) => ({ title: EXTS[k][0], find: '', acts: [['All extensions', 'extensions']], sections: [
  S('', [T('On', 'x:' + k), T('Keep on the address row', 'keep:' + k), T('Allow in private windows', 'xp:' + k), P('Can read', 'xs:' + k, ['When you click it', 'This site', 'Every site'])]),
  S('What it can do', [V('Pages', EXTS[k][1]), V('Network', EXTS[k][2]), V('Files', 'Nothing')]),
  S('', [V('Version', '[VERSION]'), V('Size', '[SIZE]'), G('Errors', 'None'), G('Options', '')]),
  S('', [B('Remove from Orbverse', 'Remove', '', 'extgone')])] });
const EXTKEYS = { title: 'Keyboard shortcuts', find: '', acts: [['All extensions', 'extensions']], sections: [S('', [B('Ad blocker, turn on or off', 'Not set'), B('Page ruler, start', 'Alt Shift R'), B('Word count, show', 'Not set')], 'Click one, then press the keys you want.')] };
const PAGES = {
  bookmarks: { icon: 'bookmark', title: 'Bookmarks', find: 'Search bookmarks', acts: [['New folder'], ['Import and export', 'settings/data']] },
  history: { icon: 'history', title: 'History', find: 'Search history', acts: [['Delete browsing data', 'clear']] },
  downloads: { icon: 'download', title: 'Downloads', find: 'Search downloads', acts: [['Open folder'], ['Clear list', 'cleardl']] },
  passwords: { icon: 'key-round', title: 'Passwords', find: 'Search passwords', acts: [['Add'], ['Check for weak ones']], sections: [
    S('', [I('waves', 'tidelines.example', 'harbourmaster', '••••••••'), I('amphora', 'kiln.example', 'studio', '••••••••'), I('ship', 'ferry.example', 'foot-passenger', '••••••••')]),
    S('', [T('Offer to save passwords', 'savepw'), T('Sign in automatically', 'autosign'), T('Ask for your device’s password before filling', 'lockpw'), G('Passkeys', 'None'), G('Import and export', '', 'settings/data')], 'Kept on this device only.')] },
  extensions: { icon: 'puzzle', title: 'Extensions', find: 'Search extensions', acts: [['Keyboard shortcuts', 'extensions/keys']], sections: [
    S('', [Object.assign(T('Ad blocker', 'x:ads', 'Runs on every site'), { more: 'extensions/ads' }), Object.assign(T('Page ruler', 'x:ruler', 'Runs when you click it'), { more: 'extensions/ruler' }), Object.assign(T('Word count', 'x:words', 'Runs when you click it'), { more: 'extensions/words' })], 'Examples. Open one for its permissions, site access and errors.'),
    S('Developer', [T('Developer mode', 'dev'), B('Folder on this computer', 'Load'), B('Pack an extension', 'Pack'), B('Update all', 'Update')])] },
  flags: { icon: 'flask-conical', title: 'Flags', find: 'Search flags', acts: [['Reset all', 'flagreset']], sections: [
    S('', [['Smooth scrolling', '#smooth-scrolling'], ['Parallel downloading', '#enable-parallel-downloading'], ['Experimental QUIC protocol', '#enable-quic'], ['GPU rasterization', '#enable-gpu-rasterization'], ['Override software rendering list', '#ignore-gpu-blocklist'], ['Experimental web platform features', '#enable-experimental-web-platform-features']].map((f) => P(f[0], 'f:' + f[1], ['Default', 'On', 'Off'], f[1])), 'Unfinished features. They can lose data or make Orbverse less safe.')] },
  clear: { icon: 'trash-2', title: 'Delete browsing data', sections: [
    S('', [P('From', 'span', ['Last hour', 'Today', 'Last week', 'All time'])]),
    S('', [T('History', 'd:hist'), T('Cookies and site data', 'd:cookies', 'Signs you out of most sites'), T('Cached files', 'd:cache'), T('Download list', 'd:dls', 'The files stay'), T('Saved passwords', 'd:pw'), T('Autofill', 'd:auto'), T('Site permissions', 'd:perm')]),
    S('', [B('', 'Delete', '', 'wipe')])] },
  print: { icon: 'printer', title: 'Print', print: true, sections: [S('', [P('Printer', 'printer', ['PDF', 'Other']), P('Pages', 'pages', ['All', 'Some']), P('Copies', 'copies', ['1', '2', '3']), P('Layout', 'layout', ['Tall', 'Wide']), P('Paper', 'paper', ['A4', 'Letter']), P('Margins', 'margins', ['Default', 'None']), T('Colour', 'colour'), T('Headers and footers', 'headers'), T('Backgrounds', 'backs')]), S('', [B('', 'Save')])] },
  welcome: { icon: 'orbverse', brand: true, title: 'Welcome to Orbverse', sections: [
    S('Bring your things', [B('Chrome', 'Import'), B('Edge', 'Import'), B('Firefox', 'Import'), B('A bookmarks file', 'Choose file')], 'Bookmarks, history and passwords. They stay on this device, and there’s no account to make.'),
    S('Make it yours', [P('Mode', 'theme', ['Dark', 'Light', 'System']), P('Search engine', 'engine', ['Google', 'Bing', 'DuckDuckGo', 'Brave', 'Ecosia', 'Perplexity']), B('Default browser', 'Make default')]),
    S('', [B('', 'Start browsing', '', 'start')])] },
  tasks: { icon: 'activity', title: 'Task manager', sections: [{ h: '', cols: true, rows: [['Task', 'Memory', 'CPU', 'Network'], ['Browser', '142 MB', '1.2', '0'], ['Graphics', '96 MB', '0.8', '0'], ['Tab: How a harbour keeps time', '61 MB', '0.0', '0'], ['Tab: The night programme', '88 MB', '2.4', '32 KB/s'], ['Extension: Ad blocker', '34 MB', '0.1', '0']].map((c) => ({ kind: 'cols', c })) }] },
  certificates: { icon: 'badge-check', title: 'Certificates', sections: [S('', [G('Your certificates', 'None'), G('Trusted by this computer', ''), G('Trusted by Orbverse', '', null, 'Chromium’s own root list'), T('Use certificates from this computer', 'oscerts'), B('Add a certificate', 'Choose file')])] },
  apps: { icon: 'app-window', title: 'Apps', acts: [], sections: [S('', [I('radio', 'Longwave', 'Opens in its own window', 'Installed')], 'Sites you installed as apps.')] },
  policy: { icon: 'shield', title: 'Policies', acts: [['Reload'], ['Export']], sections: [S('', [V('Managed by', 'Nobody'), V('Policies set', 'None')], 'A workplace can set rules for Orbverse. They show here.')] },
  version: { icon: 'info', title: 'Version', mono: true, acts: [['Copy']], sections: [S('', [V('Orbverse', '[VERSION]'), V('Chromium', '[CHROMIUM VERSION]'), V('Revision', '[COMMIT]'), V('System', '[OS]'), V('JavaScript', 'V8 [V8 VERSION]'), V('User agent', '[USER AGENT]'), V('Command line', '[COMMAND LINE]'), V('Program', '[PATH]'), V('Profile', '[PATH]')])] },
  gpu: { icon: 'cpu', title: 'Graphics', mono: true, acts: [['Copy'], ['Save report']], sections: [
    S('Features', [V('Canvas', 'Hardware accelerated'), V('Compositing', 'Hardware accelerated'), V('Rasterization', 'Hardware accelerated'), V('Video decode', 'Hardware accelerated'), V('WebGL', 'Hardware accelerated'), V('WebGPU', 'Hardware accelerated')]),
    S('Driver', [V('Card', '[GPU]'), V('Driver version', '[VERSION]')]), S('Log', [V('00:00.000', '[LOG MESSAGE]')])] }
};
// Pages with the shared layout: name, what it's for.
const SHARED = [
  ['components', 'Parts that update on their own'], ['credits', 'Open source licences'], ['terms', 'Terms of use'], ['system', 'Details of this computer'], ['management', 'Whether a workplace manages Orbverse'], ['support-tool', 'Collects a report for support'], ['crashes', 'Past crashes'], ['view-cert', 'One certificate in detail'], ['app-settings', 'Settings for one app'], ['inspect', 'Pages, workers and devices to inspect'], ['discards', 'Which tabs are asleep'], ['sandbox', 'What each process is kept away from'], ['conflicts', 'Programs that load into Orbverse, on Windows'], ['linux-proxy-config', 'Proxy help, on Linux'], ['dino', 'The offline game'],
  ['updater', 'Update history'], ['browser-switch', 'Workplace rules for opening another browser'], ['internals', 'Session details'], ['accessibility', 'What screen readers see'], ['app-service-internals', 'Installed apps'], ['autofill-internals', 'Autofill log'], ['autofill-ml-internals', 'Autofill guesses'], ['blob-internals', 'Stored blobs'], ['bluetooth-internals', 'Bluetooth devices'], ['color-pipeline-internals', 'Theme colours'], ['connectors-internals', 'Workplace checks'], ['debug-webuis-disabled', 'Says that testing pages are off'], ['device-log', 'Device events'], ['download-internals', 'Background downloads'], ['extensions-internals', 'Extension details'], ['gcm-internals', 'Push messages, through Google'], ['histograms', 'Internal counters'], ['history-clusters-internals', 'History grouping'], ['indexeddb-internals', 'Site databases'], ['infobar-internals', 'Message bars'], ['interstitials', 'Warning page samples'], ['local-state', 'Saved state'], ['location-internals', 'Location service'], ['media-engagement', 'Which sites may autoplay'], ['media-internals', 'Audio and video'], ['media-router-internals', 'Casting'], ['memory-internals', 'Memory'], ['metrics-internals', 'Usage counters'], ['net-export', 'Records a network log'], ['net-internals', 'DNS and sockets'], ['network-errors', 'Error page samples'], ['ntp-tiles-internals', 'New tab shortcuts'], ['omnibox', 'How address suggestions rank'], ['password-manager-internals', 'Password log'], ['predictors', 'Page predictions'], ['prefs-internals', 'All preferences'], ['profile-internals', 'Profile details'], ['process-internals', 'Processes and isolation'], ['quota-internals', 'Site storage limits'], ['segmentation-internals', 'Feature targeting'], ['sensor-info', 'Sensors'], ['serviceworker-internals', 'Service workers'], ['site-engagement', 'How much you use each site'], ['subresource-filter-internals', 'Ad filter rules'], ['suggest-internals', 'Search suggestions'], ['tab-strip-internals', 'Tab state'], ['traces', 'Records a performance trace'], ['tracing', 'The older trace viewer'], ['translate-internals', 'Translation, through Google'], ['on-device-translation-internals', 'Translation packs'], ['ukm', 'Counters by address'], ['usb-internals', 'USB devices'], ['user-actions', 'Recent actions'], ['user-education-internals', 'Tips'], ['web-app-internals', 'Web app details'], ['webnn-internals', 'Machine learning graphs'], ['webrtc-internals', 'Calls'], ['webrtc-logs', 'Call logs'], ['webui-gallery', 'Interface parts'], ['webxr-internals', 'Virtual reality']
];
const FAULTS = {
  offline: { title: 'You’re offline', text: 'Check the cable or Wi-Fi. The page loads by itself once you’re back.', code: 'ERR_INTERNET_DISCONNECTED', acts: [['Try again', 'retry']] },
  cert: { warn: true, title: 'This connection isn’t private', text: 'Someone could be posing as this site to take passwords, messages or card details.', code: 'ERR_CERT_AUTHORITY_INVALID', acts: [['Go back', 'leave'], ['Details', 'more']], more: 'The site’s certificate isn’t trusted by this computer. It may be set up wrong, or someone may be reading your connection.', on: 'Continue anyway' },
  danger: { warn: true, title: 'This site is dangerous', text: 'It has been reported for tricking people into installing software or giving away passwords.', code: '', acts: [['Go back', 'leave'], ['Details', 'more']], more: 'If you’re sure the report is wrong, you can still open the site.', on: 'Continue anyway' },
  crash: { title: 'This page stopped', text: 'It ran out of memory or hit a bug. Your other tabs are fine.', code: 'STATUS_ACCESS_VIOLATION', acts: [['Reload', 'retry']] }
};
const HUES = { Gray: ['#5C5C5C', '#A8A8A8'], Blue: ['#2457C5', '#7FB0FF'], Red: ['#B3261E', '#FF8A80'], Yellow: ['#7A5A00', '#E9C46A'], Green: ['#1E6B3C', '#7FD1A0'], Pink: ['#A3275F', '#F29AC0'], Purple: ['#6233C4', '#BFA2FF'], Cyan: ['#0B6470', '#74D3DC'], Orange: ['#9A4D00', '#F2A268'] };
const DEFAULTS = { addr: 'Full address', stime: 'Any time', splace: 'Everywhere', ssafe: 'Moderate', snew: false, nlogo: true, nsearch: true, ncuts: true, nkind: 'My own', nclosed: true, ngroups: true, nback: 'None', nshield: true, tint: 'Gray', castwhat: 'This tab', lockpay: true, fstd: 'Times', fserif: 'Times', fsans: 'Arial', fmono: 'Courier', fmin: 'Any', capsize: 'Medium', capink: 'White', capback: 'Black', capclear: '25%', 'xs:ruler': 'When you click it', 'xs:words': 'When you click it', 'xs:ads': 'Every site', tabs: 'On top', font: 'Medium', zoom: '100%', engine: 'Google', suggest: true, savepw: true, savepay: false, saveaddr: true, cookies: 'Block', dnt: true, safe: true, https: true, dns: 'Automatic', memory: true, soon: 'Balanced', energy: true, preload: false, startup: 'A new tab', askdl: false, showdl: true, spell: true, translate: 'Ask', ring: false, swipe: true, gpu: true, previews: true, 'x:ads': true, 'x:words': true, 'd:hist': true, 'd:cookies': true, 'd:cache': true, span: 'Last hour', printer: 'PDF', pages: 'All', copies: '1', layout: 'Tall', paper: 'A4', margins: 'Default', colour: true, autosign: true, lockpw: true, oscerts: true, 'c:Pop-ups': 'Block', 'c:Insecure content': 'Block' };
