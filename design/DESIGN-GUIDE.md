# Orbverse browser: design guide

This guide stands alone. It explains the design of Orbverse, a desktop web browser, for someone (or a Claude) who wasn't there when it was made.

## Start here

1. Read this guide.
2. Look through `pictures/`. There is one PNG for each of the 72 screens, named as in the screen list below.
3. Open `Orbverse.html` in a browser to click through the design. It needs no internet connection. Add a screen's file name after a `#` to open that screen, such as `Orbverse.html#Cast`. `All screens.html` links to every one.
4. To read or change the code, use `readable-source/`. The folder `design-files/` holds the same design as separate artboards for Claude's Design canvas, the tool that it was made in. They need that tool's own script, so they stay blank if you open them alone.

**How it was checked.** The clicks were tested with scripts, and the screens were checked in pictures drawn by a script. `Orbverse.html` was tested in a simulated page and not looked at in a real browser. The pictures come from a separate renderer, so small text spacing can differ from a browser.

## What Orbverse is

Orbverse is meant to be the most minimalist browser built on Chromium. It has the whole feature set of Chromium, but almost all of it stays out of sight until it's needed. This package is a design and a clickable prototype. It isn't a browser, and nothing in it is Chromium code.

## What the owner decided

These come from the owner's own words. Don't change them without asking.

| Decision | In the owner's words, or close to them |
|---|---|
| Orbverse is the most minimalist Chromium browser, and the best one by far | "the most minimalist chromium browser", "the best one by far" |
| Icons are Lucide | "lucide icons the most minimalist" |
| Tabs always show | Picked "Always show tabs" over hiding them |
| The look follows a flat, near-black browser with thin gray outline icons | "i like this kinda", about a screenshot they sent |
| Nothing boxy | "i feel somthings are very boxxy" |
| The address bar sits below the tabs | "the address bar can come below the tabs" |
| Every Chromium page is in the Orbverse style | "i want all chromium pages in orbverse style" |
| There are no accounts and no sign-in | "we have no accounts lke sign in like that" |
| Tab groups, and all of Chromium's features | "tab grouping and also all features of chromium" |
| The current look stays, and the remaining screens follow it | Picked "Draw the rest" |
| The address bar stays as it is | "nah i think the existing is fine" |

## What the owner turned down

- **The first design, with orbs.** One small dot stood for the browser, and each tab was an orb. The answer was "i do not like it !". Don't bring orbs back.
- **Tabs hidden until you click.** They chose tabs that always show.
- **Tabs and address on one row.** The second design had this. They asked for the address below the tabs.
- **A centered address bar.** They described one where the domain moves to the center after Enter and slides left into the full link on a click. They then decided that the existing bar is fine.

## What the designer chose

These are defaults that the owner has seen but hasn't confirmed one by one. They can change.

- Dark comes first, and light matches it. There's a System setting too.
- There is no accent color. White, or black in light mode, marks the main button.
- Text is Geist, with Geist Mono for technical values.
- Window buttons are in the Windows and Linux style.
- Orbverse's own pages use `orbverse://` addresses. A typed `chrome://` address opens the same page.
- Separate local profiles, the guest window and supervised users are left out, because they were counted as accounts. The owner was told this and hasn't said either way.
- With no account, nothing syncs. Bookmarks and passwords can be imported and exported as files.
- The search choices (DuckDuckGo, Google, Kagi) and the DuckDuckGo default are placeholders.
- The wording is short and plain, with British spelling in the interface, such as "Colour".
- The websites, passwords, addresses, cards and extensions in the design are invented. Values in square brackets, like `[VERSION]`, are to be filled in.

## Layout of the window

From top to bottom:

1. **Tab row, 40 px high.** Tabs, a plus button, empty space, then the window buttons.
2. **Address row, 44 px high.** Back, forward, reload, the address bar and one menu button. Home is optional. The bar is 36 px high, fully round and as wide as the room allows. The domain is bright and the rest of the address is gray.
3. **Bookmarks bar, 34 px high.** Off by default. Saved tab groups sit first in it.
4. **The page.** It touches the edges of the window. In split view, two pages sit side by side with an 8 px gap.

Four icons can join the address row, and only while they matter: a kept extension, casting, something playing, and a download. No lines separate these rows. Space and soft fills do that.

Menus and prompts are soft rounded panels that open under what was clicked. The menu holds the everyday items, and "More" inside it holds the rest. A side panel on the right holds the reading list, bookmarks and history.

## How tabs behave

- Tabs share the row, up to 220 px each. When they get narrower than 96 px, all but the current one shrink to their icon. After that the row scrolls.
- The close button shows on the current tab and on the one you point at.
- Pointing at a tab for about half a second shows a small picture of the page. A setting turns this off.
- Pinned tabs come first and show only their icon. Muted and playing tabs show a small speaker icon.
- A tab group shares a tinted pill, with its name in the group's color. A click on the name folds the group and shows how many tabs it holds. Groups can be saved to the bookmarks bar and reopened later.
- Ctrl click picks more tabs and Shift click picks a range. The right-click menu then acts on all of them.
- A tab or a group can move to a new window or to another open one. Windows can be named.
- Tabs can sit on the left side in place of the top.
- Full screen (F11) hides both rows. Pointing at the top edge brings them back.
- An installed site opens in its own window with one row, holding its name and a menu.

## How the address bar behaves

- At rest it shows a site button, the domain and the path. A click selects the whole address for editing.
- Suggestions open below it: open tabs, bookmarks, history, Orbverse pages and a web search.
- A site that isn't encrypted shows an amber "Not secure". A site that uses your location shows a red pin.
- A short word and then Tab searches one site. `@tabs`, `@bookmarks` and `@history` search your own things.

## Colour, type and size

### Colour

| Name | Dark | Light | Used for |
|---|---|---|---|
| base | #191919 | #F7F7F7 | The window, the new tab page and Orbverse’s own pages |
| fill | #272727 | #E9E9E9 | Address bar, current tab, buttons |
| pop | #242424 | #FFFFFF | Menus and prompts |
| sel | #323232 | #EFEFEF | Picked option, line you point at, address bar while you type |
| ink | #F2F2F2 | #171717 | What’s active |
| dim | #A0A0A0 | #5E5E5E | Everything else |
| off | #6B6B6B | #8A8A8A | A switch that’s off |
| caution | #F5A524 | #9A4D00 | Not secure, bad certificates, dangerous sites |
| live | #FF7A70 | #C8281E | A site is using your location, camera or microphone |

### Tab groups

| Name | Dark | Light | How |
|---|---|---|---|
| Gray | #A8A8A8 | #5C5C5C | The name in this colour, on the same colour at 12% |
| Blue | #7FB0FF | #2457C5 |  |
| Red | #FF8A80 | #B3261E |  |
| Yellow | #E9C46A | #7A5A00 |  |
| Green | #7FD1A0 | #1E6B3C |  |
| Pink | #F29AC0 | #A3275F |  |
| Purple | #BFA2FF | #6233C4 |  |
| Cyan | #74D3DC | #0B6470 |  |
| Orange | #F2A268 | #9A4D00 |  |

### Type: Geist

| Style | Size / line | Weight | Sample |
|---|---|---|---|
| Window, menus and rows | 13 / 20 | 400 | tidelines.example/harbour-time |
| Group name, prompt title | 13 / 20 | 500 | Trip |
| Page title | 24 / 32 | 500 | Import and export |
| Error title | 28 / 34 | 500 | You’re offline |
| Technical values, Geist Mono | 13 / 20 | 400 | [CHROMIUM VERSION] |

### Size

| Part | Size | Detail |
|---|---|---|
| Tab row | 40 high | Tabs 32 high, 12 corners, up to 220 wide |
| Address row | 44 high | Bar 36 high, fully round, full width |
| Buttons | 32 × 32, round | Window buttons 46 × 40 |
| Icons | 16, stroke 1.5 | 14 inside the address bar and on close buttons |
| Menus | 272 wide, 18 corners | Lines 32 high. A gap of 8 separates sets, never a line |
| Pages | 704 wide | 960 with a list of sections. Rows 44 high, 28 between sets |
| Switch | 36 × 22 |  |
| Loading | 2 high | Runs under the address row |

### What replaced the boxes

| Before | Now |
|---|---|
| Lines under and between rows | Space |
| Outlined tabs, fields and prompts | Soft fills, no outlines |
| Square corners | 12 on tabs, 18 on menus, fully round on buttons and fields |
| Cards around settings | Plain rows on the page |
| Focus | A 2 wide ring shows only when you move by keyboard |

Three more rules:

- When someone picks a window tint, a little of that color is mixed into `base`, `fill`, `pop` and `sel`. The amounts are in `readable-source/src/more.js`. Gray text keeps a contrast of at least 4.5 to 1 on every tint.
- A keyboard focus ring shows only for keyboard use.
- Motion is nearly absent. The loading bar takes 0.9 seconds, and stops for people who ask for less motion.

## Icons

All icons are Lucide, 16 px with a 1.5 stroke, or 14 px inside the address bar and on close buttons.

| Lucide name | Used for |
|---|---|
| arrow-left | Back |
| arrow-right | Forward |
| rotate-cw | Reload |
| x | Close, stop |
| plus | New tab |
| house | Home |
| ellipsis | Menu, more |
| minus | Minimize |
| maximize | Maximize, full screen |
| sliders-horizontal | About this site |
| triangle-alert | Not secure |
| map-pin | Using your location |
| camera | Using your camera |
| mic | Using your microphone |
| hat-glasses | Private |
| volume-x | Muted |
| app-window | Window, app |
| list-tree | Search tabs |
| columns-2 | Split view |
| panel-left | Tabs on the side |
| history | History |
| download | Downloads |
| bookmark | Bookmarks |
| star | Bookmark this page |
| book-open | Reading mode |
| key-round | Passwords |
| puzzle | Extensions |
| search | Search |
| zoom-in | Zoom |
| printer | Print |
| languages | Translate |
| copy | Copy link |
| monitor | Cast |
| trash-2 | Delete browsing data |
| activity | Task manager |
| terminal | Developer tools |
| settings | Settings |
| info | About |
| chevron-right | Opens more |
| chevron-up | Previous match |
| chevron-down | Next match |
| globe | A site with no icon |
| file | File |
| flask-conical | Flags |
| shield | Policies |
| badge-check | Certificates |
| cpu | Graphics |
| sparkles | Welcome |
| volume-2 | Playing sound |
| play | Play |
| pause | Pause |
| rotate-ccw | Back 10 seconds |
| picture-in-picture-2 | Small window |
| arrow-up-left | Back to the tab |
| music | Playing now |
| cast | Casting |
| tv | A screen |
| speaker | A speaker |
| rotate-cw-square | Turn a PDF |
| code | Source |
| credit-card | A card |
| film | Video |

## Every screen

### The window

| Screen | File name | Mode | Size |
|---|---|---|---|
| Orbverse, click through it | Main | dark | 1280 × 800 |
| New tab | NewTab | dark | 1200 × 760 |
| Tab groups, pinned and muted tabs | Groups | dark | 1200 × 760 |
| Naming a group | GroupEdit | dark | 1200 × 760 |
| Right-click a tab | TabMenu | dark | 1200 × 760 |
| Tabs on the side | SideTabs | dark | 1200 × 760 |
| Split view | Split | dark | 1200 × 760 |
| Search tabs | SearchTabs | dark | 1200 × 760 |
| Typing in the address bar | Typing | dark | 1200 × 760 |
| The menu | Menu | dark | 1200 × 760 |
| More, inside the menu | More | dark | 1200 × 760 |
| Reading list and bookmarks bar, light | SideList | light | 1200 × 760 |
| A site that isn’t secure | NotSecure | dark | 1200 × 760 |
| A site asks for something, light | Permission | light | 1200 × 760 |
| Find in page while downloading, light | Find | light | 1200 × 760 |
| Reading mode, light | Reading | light | 1200 × 760 |
| Private window | Private | dark | 1200 × 760 |
| Small window, 560 wide | Narrow | dark | 560 × 760 |
| Point at a tab | TabPreview | dark | 1200 × 760 |
| Saved groups on the bookmarks bar | SavedGroups | dark | 1200 × 760 |
| Several tabs picked at once | SeveralTabs | dark | 1200 × 760 |
| Move a tab to another window, light | MoveTab | light | 1200 × 760 |
| Name a window | NameWindow | dark | 1200 × 760 |
| Full screen | FullScreen | dark | 1200 × 760 |
| Search one site from the address bar | SiteSearch | dark | 1200 × 760 |
| Copy link or QR code | Share | dark | 1200 × 760 |
| Playing now | Playing | dark | 1200 × 760 |
| Small video window, light | SmallPlayer | light | 1200 × 760 |
| Cast to another screen | Cast | dark | 1200 × 760 |
| Fix a spelling, light | Spelling | light | 1200 × 760 |
| A site as an app | AppWindow | dark | 1200 × 760 |
| An extension on the address row | ExtensionOpen | dark | 1200 × 760 |

### Orbverse pages

| Screen | File name | Mode | Size |
|---|---|---|---|
| Settings | Settings | dark | 1200 × 760 |
| Settings, privacy, light | SettingsPrivacy | light | 1200 × 760 |
| Settings, sites | SettingsSites | dark | 1200 × 1240 |
| Settings, import and export | SettingsData | dark | 1200 × 760 |
| History | History | dark | 1200 × 760 |
| Downloads, light | Downloads | light | 1200 × 760 |
| Bookmarks | Bookmarks | dark | 1200 × 760 |
| Passwords, light | Passwords | light | 1200 × 760 |
| Extensions | Extensions | dark | 1200 × 760 |
| Delete browsing data | Clear | dark | 1200 × 760 |
| Print | Print | dark | 1200 × 760 |
| First run | Welcome | dark | 1200 × 760 |
| Offline | Offline | dark | 1200 × 760 |
| Bad certificate, light | NotPrivate | light | 1200 × 760 |
| Dangerous site | Dangerous | dark | 1200 × 760 |
| A page that stopped | Stopped | dark | 1200 × 760 |
| Task manager | Tasks | dark | 1200 × 760 |
| Flags | Flags | dark | 1200 × 760 |
| Version, the shared layout | Version | dark | 1200 × 760 |
| Graphics, the shared layout, light | Graphics | light | 1200 × 760 |
| About Orbverse | About | dark | 1200 × 760 |
| All internal pages | InternalPages | dark | 1200 × 1240 |
| PDF viewer | PdfViewer | dark | 1200 × 760 |
| View source, light | ViewSource | light | 1200 × 760 |
| Settings, colour, with a green tint | SettingsColour | dark | 1200 × 760 |
| Settings, site shortcuts | SettingsShortcuts | dark | 1200 × 760 |
| Settings, addresses | SettingsAddresses | dark | 1200 × 760 |
| Edit an address, light | AddressForm | light | 1200 × 760 |
| Settings, payment methods | SettingsCards | dark | 1200 × 760 |
| Settings, fonts | SettingsFonts | dark | 1200 × 760 |
| Settings, caption style, light | SettingsCaptions | light | 1200 × 760 |
| Settings, your words | SettingsWords | dark | 1200 × 760 |
| One extension | ExtensionPage | dark | 1200 × 900 |
| Extension shortcuts | ExtensionKeys | dark | 1200 × 760 |

### Build from this

| Screen | File name | Mode | Size |
|---|---|---|---|
| Colour, type and size | Foundations | dark | 1280 × 1840 |
| Icons | Icons | dark | 1280 × 1120 |
| Right-click menus | Menus | dark | 1280 × 1460 |
| Prompts | Dialogs | dark | 1280 × 1110 |
| Where every Chromium feature went | Features | dark | 1280 × 2560 |
| Every Chromium page | PagesMap | dark | 1280 × 1120 |

## Where every Chromium feature went

The lists were made on Dec 27, 2026 from Chromium's own source files and help pages. The command list was an older revision, so check it against the Chromium version that you build on. "Drawn" means that it can be seen in this design.

### Tabs and windows

| Feature | Where it is | State |
|---|---|---|
| Pin, mute, duplicate | Right-click a tab | Drawn |
| Tab groups: name, nine colours, fold, ungroup | Right-click a tab, or the group’s name | Drawn |
| Saved tab groups | Group menu, then the bookmarks bar | Drawn |
| Split view | Menu, More. Alt Shift N | Drawn |
| Tabs on the side | Menu, More, or Settings, Appearance | Drawn |
| Search tabs, recently closed | Menu, More. Ctrl Shift A | Drawn |
| Reopen a closed tab | Ctrl Shift T | Drawn |
| Page preview when you point at a tab | Point at a tab | Drawn |
| Pick several tabs at once | Ctrl or Shift click | Drawn |
| Name a window, move a tab to another | Right-click the tab row, or a tab | Drawn |
| Private window | Menu. Ctrl Shift N | Drawn |
| Sites as apps | Menu, More. orbverse://apps | Drawn |
| Full screen | Menu. F11 | Drawn |

### Finding your way

| Feature | Where it is | State |
|---|---|---|
| Search, suggestions, open tabs, history | Address bar | Drawn |
| Site shortcuts | Address bar with Tab. Settings, Search | Drawn |
| Bookmarks and the bookmarks bar | Menu. Ctrl Shift B | Drawn |
| Reading list | Menu, More, in the side panel | Drawn |
| History | Menu. Ctrl H | Drawn |
| Home button | Settings, Appearance | Drawn |

### The page

| Feature | Where it is | State |
|---|---|---|
| Find in page | Menu. Ctrl F | Drawn |
| Zoom | Menu | Drawn |
| Print and save as PDF | Menu. Ctrl P | Drawn |
| Reading mode | Menu, More | Drawn |
| Save page, view source | Menu, More. Right-click the page | Drawn |
| Copy link, QR code | Menu, More | Drawn |
| Picture in picture, media keys | Right-click a video, or the music icon while it plays | Drawn |
| Fonts, caption style | Settings, Appearance and Accessibility | Drawn |
| Live captions, text cursor, focus ring | Settings, Accessibility | Drawn |
| PDF viewer | Opens in the tab | Drawn |
| Spelling | Right-click a text box, Settings, Languages | Drawn |
| Translate | Menu, More | Needs Google: the translation service |
| Cast | Menu, More | Drawn. Try it in your own build |

### Your things

| Feature | Where it is | State |
|---|---|---|
| Downloads | Menu, and an icon while one runs | Drawn |
| Passwords, passkeys | Menu | Drawn |
| Addresses and payment methods | Settings, Passwords and autofill | Drawn |
| Extensions | Menu | Drawn |
| One extension: access, shortcuts, its own icon | Extensions, Details | Drawn |
| Getting extensions from the Chrome Web Store | The store’s site | Needs Google: it’s Google’s store |
| Import and export | Settings, Import and export | Drawn |
| Themes | Settings, Appearance, Colour | Drawn. Store themes need Google |

### Privacy and safety

| Feature | Where it is | State |
|---|---|---|
| Not secure warning, site permissions | Address bar | Drawn |
| Certificates | Settings, Privacy | Drawn |
| Dangerous site warnings | Full page | Needs Google: the Safe Browsing list |
| A site asking for your location | Under the address bar | Needs Google: the location service |
| Delete browsing data | Menu, More. Ctrl Shift Del | Drawn |
| Cookies, secure DNS, always secure | Settings, Privacy | Drawn |
| Workplace policies | orbverse://policy | Drawn |

### Speed and system

| Feature | Where it is | State |
|---|---|---|
| Memory saver, energy saver, preloading | Settings, Performance | Drawn |
| Task manager | Menu, More. Shift Esc | Drawn |
| Developer tools | Menu, More. F12 | Keeps its own layout |
| Flags | orbverse://flags | Drawn |
| Updates | Settings, About | Drawn |
| H.264 video and AAC sound | Plays in the page | Chrome adds these, Chromium doesn’t |

### Left out

| Feature | Where it is | State |
|---|---|---|
| Sign-in, sync, sending tabs to devices | Nowhere. Import and export instead | You asked for no accounts |
| Profiles, guest window, supervised users | Nowhere | Counted as accounts |
| Gemini, Lens, Help me write | Nowhere | Google services |
| Google’s feedback and What’s new pages | Nowhere | Google services |

## Where every Chromium page went

| How | Pages |
|---|---|
| Designed in full | settings, history, downloads, bookmarks, extensions, password-manager, print, intro, flags, certificate-manager, apps, policy, version, gpu, help, chrome-urls, newtab, new-tab-page |
| Part of the window | tab-search, read-later, bookmarks-side-panel, history-side-panel, read-anything-side-panel, omnibox-popup, reload-button, tab-strip, tab-modal-confirm-dialog, extensions-zero-state, search-engine-choice, customize-chrome-side-panel |
| Shared layout, 75 pages | components, credits, terms, system, management, support-tool, crashes, view-cert, app-settings, inspect, discards, sandbox, conflicts, linux-proxy-config, dino, updater, browser-switch, internals, accessibility, app-service-internals, autofill-internals, autofill-ml-internals, blob-internals, bluetooth-internals, color-pipeline-internals, connectors-internals, debug-webuis-disabled, device-log, download-internals, extensions-internals, gcm-internals, histograms, history-clusters-internals, indexeddb-internals, infobar-internals, interstitials, local-state, location-internals, media-engagement, media-internals, media-router-internals, memory-internals, metrics-internals, net-export, net-internals, network-errors, ntp-tiles-internals, omnibox, password-manager-internals, predictors, prefs-internals, profile-internals, process-internals, quota-internals, segmentation-internals, sensor-info, serviceworker-internals, site-engagement, subresource-filter-internals, suggest-internals, tab-strip-internals, traces, tracing, translate-internals, on-device-translation-internals, ukm, usb-internals, user-actions, user-education-internals, web-app-internals, webnn-internals, webrtc-internals, webrtc-logs, webui-gallery, webxr-internals |
| Left out: accounts | chrome-signin, signin-dice-web-intercept, signin-email-confirmation, signin-error, signin-internals, sync-confirmation, sync-internals, history-sync-optin, batch-upload, signout-confirmation, identity-internals, profile-picker, profile-customization, managed-user-profile-notice, managed-user-passphrase, reset-password, family-link-user-internals |
| Left out: Google services | glic, glic-fre, lens, lens-overlay, compose, contextual-tasks, actor-internals, actor-overlay, legion-internals, on-device-internals, feedback, cast-feedback, access-code-cast, whats-new, data-sharing, data-sharing-internals, saved-tab-groups-unsupported, nearby, nearby-internals, drive-internals, privacy-sandbox-dialog, privacy-sandbox-internals, topics-internals, new-tab-page-third-party, ntp-microsoft-auth, newtab-footer |
| Nothing to see | crash, kill, quit, restart, uithreadhang, delayeduithreadhang, webuijserror, webui-test, webui-browser, watermark, app-icon, extension-icon, favicon, image, theme |
| Other systems | About 60 pages that only ChromeOS and Android have |

### Names

| Type this | To get |
|---|---|
| orbverse://settings | The page |
| chrome://settings | The same page, so old links and guides still work |
| orbverse://pages | The full list, with a search |

## What isn't drawn

- Developer tools keep Chromium's own layout.
- Mac window buttons.
- The options page of an extension, since each extension brings its own.
- The computer's own windows, such as the file picker and proxy settings.
- 75 testing pages share one layout. `Version` and `Graphics` are the worked examples.
- In the prototype, some menu lines do nothing yet, such as Translate, Inspect and Reload on a tab.

## What needs a replacement or a decision before building

| Feature | Why |
|---|---|
| Translation | Chromium uses Google's service |
| Location | Chromium uses Google's service |
| Warnings about dangerous sites | The list comes from Google |
| Extension and theme store | The Chrome Web Store is Google's |
| H.264 video and AAC sound | Chrome adds these, and plain Chromium doesn't |
| Casting | Not confirmed to work in a plain Chromium build. Test it early |

Open questions for the owner: whether to have separate profiles without accounts, which search engine comes first, and whether a Mac version is planned.

## The code

- `readable-source/src/main.html` is the template of the window and every Orbverse page. `{{ name }}` marks a value, `<sc-if>` a condition and `<sc-for>` a list. `[[icon size]]` becomes a Lucide icon when it's built.
- `src/app.js` holds the state and behavior. `src/more.js` holds windows, saved groups, video, PDF, casting and forms.
- `src/kit.js` describes every Orbverse page as data: settings, history, flags, error pages and the rest.
- `src/data.js` holds the invented sample sites, and `src/style.css` the color tokens.
- `boards.mjs` lists every screen with its starting state. `build.mjs` makes the files in `design-files/`. `standalone.mjs` makes `Orbverse.html`.
- To rebuild, install `lucide-static`, `htmlparser2`, `react@18`, `react-dom@18`, `@fontsource/geist`, `@fontsource/geist-mono` and `@fontsource/newsreader`. Then run `node build.mjs`, and `node standalone.mjs node_modules Orbverse.html`.

For the real browser, treat this as the picture to match. Chromium draws its window with its own Views code and its pages with WebUI, so the prototype's code doesn't carry over directly. The tokens, sizes, icon names, wording and page data do.

Lucide (ISC), Geist and Newsreader (SIL Open Font License) and React (MIT) are open source. Keep their licence notices when you ship them.
