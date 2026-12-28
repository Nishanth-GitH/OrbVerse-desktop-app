# New tab page: prompt box

Status: **approved 2026-12-28, implemented in `patches/orbverse/ntp/0001-orbverse-new-tab-page.patch`**
(new tab page; component `src-overlay/chrome/browser/resources/new_tab_page_third_party/orbverse_search_box.ts`
and `.css`, data in `src-overlay/chrome/browser/ui/webui/new_tab_page_third_party/orbverse_ntp_handler.cc`)
and `patches/orbverse/ntp/0002-private-new-tab-page.patch` (private window page, no suggestion list).
Not compiled yet (CI). The "Possible improvements" below are still not approved and not built. Mock-ups: `design/pictures-new/NtpPrompt_idle_dark.png`,
`NtpPrompt_typing_dark.png`, `NtpPrompt_idle_light.png`.

## Design
Replaces only the new tab page's search field; everything else stays as in the
latest design (logo, shortcuts, Recently closed, Tab groups, Customise).
- Prompt box 648 px wide, 24 px corners, `fill`; placeholder "Ask anything".
- Mode chips: **AI Mode** (default) | **Search**; round send button (dim when
  empty, `ink` when there is text).
- While typing the box opens into a suggestion list: first row "Ask AI Mode: …"
  (Enter), then Google suggestions and history matches; the rest of the page
  fades.
- AI Mode = Google's AI Mode page (`udm=50`); Search = normal Google results.
  Both are Google's pages (₹0; no Orbverse AI).

## Possible improvements (decide later)
1. Keyboard: Tab toggles AI/Search, Shift+Enter new line, `/` focuses the box.
2. Smart first row: when the text is clearly an address (has a dot, no spaces,
   e.g. `youtube.com`) the first row becomes "Open youtube.com" so Enter opens
   the site instead of asking AI Mode. Google suggestions still show below.
3. Remember the last mode.
4. Site icons on history rows, "Open tab" chip for pages already open.
5. Focus lift and a short open animation (reduced motion respected).
6. Tighter logo/spacing on 1366x768.

## Implementation
- The box is a self-contained component: `OrbverseSearchBox` builds its DOM
  inside `#searchBox` and talks to the page only through
  `submit(query, mode)`, `openUrl(url)`, `queryAutocomplete(query)`,
  `stopAutocomplete()` and `setSuggestions(query, rows)` / `setSearchWith()`.
- Layout as the mock-ups: 648 wide, 24 px corners, `fill`; textarea 16/24 that
  grows to four lines; chips AI Mode (Lucide `sparkle`) | Search (Lucide
  `search`) on a darker pill, the picked one on `sel`; a 34 px round send
  button (`sel` and `off` while empty, `ink` with a `base` arrow with text,
  Lucide `arrow-up`). AI Mode is the default.
- Typing opens the list inside the box under a 1 px `sel` line: first row
  "Ask AI Mode: <text>" (or "Search Google: <text>", the default engine's
  name), with an "Enter" hint while selected; then search suggestions and
  history/bookmark pages ("History") from Chromium's `AutocompleteController`
  (providers Search, HistoryQuick, HistoryURL, Bookmark; page classification
  `NTP_REALBOX`; the suggestions setting is respected by SearchProvider).
  Up/Down/Enter/Escape; shortcuts and lists fade to 35 %. Open/close 150 ms
  ease-out, none with reduced motion; focus ring only for keyboard.
- Submit (browser side, `OrbverseNtpHandler::Search`): AI Mode navigates the
  tab to `https://www.google.com/search?q=<query>&udm=50`; Search uses the
  default engine's search URL from `TemplateURLService` (Clean results and
  other engines respected). Chromium's AI Mode feature stays off (search/0003).
- Private window: the same box without the list; AI Mode URL built in
  `incognito_tab.js` (not in `domain_substitution.list`), Search URL from
  `ntp_resource_cache.cc`.

## Planned: "+" menu in the new tab prompt box (not built yet)

Owner request 2026-12-28: a "+" button in the **new tab page prompt box only**
(not in the address bar; no extra AI Mode button). Each item hands off to a
Google page in the current tab; Orbverse never uploads anything itself.

**Mock-up:** `design/pictures-new/NtpPrompt_plus_dark.png`.

**Placement:** a 34 px round "+" button at the left of the bottom row, before
the [AI Mode | Search] chips. Click opens a menu card above/below it (pop
colour, 18 px corners, 32 px rows, Lucide icons, fade + 6 px slide 150 ms,
reduced motion respected). Esc / click outside closes it.

| Item | Lucide icon | Opens (verify before build) | Notes |
|---|---|---|---|
| Add images | image-plus | Google Lens upload page (`https://lens.google.com/`) | user picks the image on Google's page |
| Add files | paperclip | Google AI Mode (`https://www.google.com/search?udm=50`, plus typed text as `q=` if any) | upload on Google's page |
| Create images | palette | Gemini (`https://gemini.google.com/app`) | needs a Google sign-in on gemini.google.com |
| Canvas | file-pen-line | Gemini (`https://gemini.google.com/app`); Canvas is chosen inside Gemini | no direct Canvas URL known |

**Behaviour**
- Typed text in the box is passed where Google supports it (AI Mode `q=`);
  Gemini does not document a prefill parameter, so text is not passed there
  (unverified; check at build time).
- Private window: same items (they are plain links); no history involved.
- URLs are built browser-side in the NTP handler (like the AI Mode URL), and
  live in a file that is not on domain_substitution.list.
- No Orbverse server, no API keys, ₹0.

**Open questions:** none blocking; confirm the exact Lens/Gemini URLs and that
Google does not block them for Orbverse's user agent on the first build.
