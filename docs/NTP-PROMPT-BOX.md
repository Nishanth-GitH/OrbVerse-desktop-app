# New tab page: prompt box

Status: **approved 2026-12-28, implemented in `patches/orbverse/ntp/0001-orbverse-new-tab-page.patch`**
(new tab page; component `src-overlay/chrome/browser/resources/new_tab_page_third_party/orbverse_search_box.ts`
and `.css`, data in `src-overlay/chrome/browser/ui/webui/new_tab_page_third_party/orbverse_ntp_handler.cc`)
and `patches/orbverse/ntp/0002-private-new-tab-page.patch` (private window page, no suggestion list).
Not compiled yet (CI). The "Possible improvements" below are still not approved and not built. Mock-ups: `design/pictures-new/NtpPrompt_idle_dark.png`,
`NtpPrompt_typing_dark.png`, `NtpPrompt_idle_light.png`, `NtpPrompt_plus_dark.png`.

**+ menu: approved and implemented 2026-12-28** in the same files
(`orbverse_search_box.ts` / `.css`, `orbverse_ntp.ts`, `OrbverseNtpHandler::OpenTool`,
the `OrbverseTool` enum in ntp/0001's mojom) and, for the private window, in
ntp/0002 (`incognito_tab.{html,css,js}`). Not compiled yet (CI). See
"'+' menu" below.

**Modes: approved 2026-12-30, implemented 2026-12-30** (owner: "the design is
all fine … start the implementation"). The "+" items no longer open a Google
page at once; each switches the box into a mode and Enter hands the prompt
off. Same overlay files plus `patches/orbverse/ntp/0005-prompt-box-modes.patch`
(mojom, strings, BUILD.gn). Not compiled yet (CI). See "Modes" below.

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

- Focus (owner decision 2026-12-31): a new tab (Ctrl+T, the + button, a new
  window) starts with the cursor in the **address bar**, Chromium's default.
  The box takes the cursor when clicked, or with `/` while the page has focus.
  (ntp/0003, which gave the page the cursor on a new tab, was removed.)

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

## "+" menu in the new tab prompt box (approved and implemented)

Owner request 2026-12-28: a "+" button in the **new tab page prompt box only**
(not in the address bar; no extra AI Mode button). Since 2026-12-30 each item
switches the box into a mode (see "Modes" below) instead of opening a Google
page at once; the table and "Behaviour" below describe the first version and
are kept for history.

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

**Implementation**
- New tab page: `OrbverseSearchBox` puts a `.prompt-start` group (the "+"
  button, the chips, the menu) at the left of the bottom row. "+" is 34 px
  round on `sel` with a `dim` Lucide `plus`, `aria-label` "Add",
  `aria-haspopup="menu"`, `aria-expanded`. The menu (`role="menu"`, two
  `role="group"`s 8 px apart) is a 240 px `pop` card 8 px under the box,
  18 px corners, 8 px padding, 32 px rows with 12 px highlights, Lucide
  `image-plus`, `paperclip`, `palette`, `file-pen-line` (lucide-static
  1.96 paths). Opens with a fade and 6 px slide in 150 ms ease-out,
  closes in 120 ms; no motion with reduced motion. Esc, click outside or
  Tab away close it; Up/Down (wrapping), Home/End move; Esc and picking an
  item return focus to "+"; Up/Down on "+" opens at the last/first item.
  Opening the menu closes the suggestion list.
- The page sends only `OpenTool(OrbverseTool, query)`; the enum is
  non-extensible, so mojo drops unknown values. `OrbverseNtpHandler::OpenTool`
  builds the URL from constants in `orbverse_ntp_handler.cc` (overlay, not
  on domain_substitution.list) and navigates the tab like Search: Add
  images `https://lens.google.com/`; Add files
  `https://www.google.com/search?udm=50` plus `&q=<typed text>` when
  something is typed; Create images and Canvas `https://gemini.google.com/app`
  (typed text not passed).
- Private window: the same button and menu in `incognito_tab.html`, items
  are `<a role="menuitem">` links whose `href` `incognito_tab.js` sets when
  the menu opens (same URLs; `ntp_resource_cache.cc`, which is on
  domain_substitution.list, only adds the five strings).
- Strings: `IDS_ORBVERSE_NTP_PLUS` ("Add"), `_ADD_IMAGES`, `_ADD_FILES`,
  `_CREATE_IMAGES`, `_CANVAS` in `orbverse_webui_strings.grdp`.

**Open questions:** none blocking; confirm on the first build that Google
does not block the Lens/Gemini pages for Orbverse's user agent.

## Modes (approved and implemented 2026-12-30)

Owner request 2026-12-30: "any of these when clicked should not directly
open Google; first we take the prompt and paste it in the respective Google
service". Mock-ups (approved): `design/pictures-new/NtpPrompt_mode_image_dark.png`,
`NtpPrompt_mode_file_dark.png`, `NtpPrompt_mode_create_dark.png`,
`NtpPrompt_mode_canvas_dark.png`.

**Look**
- Picking a "+" item switches the box into that mode. An accent chip
  replaces AI Mode | Search: 34 px high, 17 px corners, `#0E7AFF` at 13 %
  behind a `#9CC8FF` label in dark (deeper blue `rgb(10, 88, 202)` on 12 % in
  light, a stronger tint on pictures), the item's Lucide icon, the mode's
  name (Image, File, Create image, Canvas) and a Lucide `x`.
- Placeholders: Image "Ask about this image…", File "Ask about this file…",
  Create image "Describe the image…", Canvas "What should we write or
  build?".
- A dim 12 px hint line under the bottom row says what Enter does (copy as
  in the mock-ups).
- Image: a 64 px thumbnail with 12 px corners and a round black `x` badge,
  above the text. File: a 48 px `sel` card (Lucide `paperclip`, name, "PDF ·
  1.2 MB"); its `x` shows on hover or keyboard focus.
- The send arrow is on when there is text or a picture/file to send.
- Chip, attachment and hint come in with a 160 ms fade and 4 px lift; none
  with reduced motion. Frosted glass/picture colours unchanged.

**Keys and pointer**
- Enter sends, Shift+Enter is a new line, Esc leaves the mode, Backspace in
  an empty field leaves the mode; the `x` on the chip leaves it too. Leaving
  brings back AI Mode | Search as they were (the picked chip is kept) and
  keeps what is typed.
- No suggestion list while a mode is on (Enter hands off).
- Add images / Add files open the system file picker at once; cancelling
  keeps the mode. A picture pasted into the field, or a picture dropped on
  the box, switches to Image mode; any other dropped file switches to File
  mode (in File mode a dropped picture stays a file).
- The "+" menu keeps its single-highlight rule (the pointer moves focus).

**Hand-offs** (browser side, `OrbverseNtpHandler`, addresses only in
`orbverse_ntp_handler.cc`, which is not on `domain_substitution.list`;
`scripts/test_ntp_modes.py` checks the hosts stay `www.google.com`,
`lens.google.com`, `gemini.google.com` and never a `*.qjz9zk` substitute)

| Mode | Enter does | Verified against |
|---|---|---|
| Image | The page draws the picture again as a JPEG of at most 1000 px a side (drops its metadata), sends it with the question over mojo (`SearchImageWithLens`); the browser posts it to `https://lens.google.com/v3/upload?ep=ccm&re=df&st=<ms>&q=<question>` as `multipart/form-data` (`encoded_image`, `original_width`, `original_height`, `processed_image_dimensions`) in this tab | Chromium 159's own "Search image with Google Lens": `CoreTabHelper::PostContentToURL` (form post through `OpenURLParams::post_data`), `GoogleBaseSearchByImageURL` = `https://lens.google.com/v3/` with `kLensStandalone`, the Google engine's `image_url_post_params`, `lens_url_utils.cc` parameters, `q` = `kTextQueryParameterKey` |
| Image, no picture or refused | `https://lens.google.com/` (the person drops the picture there); when the picture was refused the hint first says "Couldn't send the image. Opening Google Lens — drop your image there." for 1.6 s | — |
| File | `https://www.google.com/search?udm=50&q=<question>` (AI Mode); the file is attached again on Google's page | the AI Mode address used since 2026-12-28 |
| Create image | `https://gemini.google.com/app?q=Create an image: <description>` | Chromium 159's own `@gemini` shortcut (`template_url_starter_pack_data.cc`: `https://gemini.google.com/app?q={searchTerms}`) |
| Canvas | `https://gemini.google.com/app?q=Use Canvas for this: <request>` | same |

**Limits** (also in the code comments)
- The Lens upload address and its `q=` text are what Chromium itself uses,
  not a documented public API; Google can change them. If Lens rejects the
  post the person sees Lens's own page and can drop the picture there. The
  browser only refuses pictures before sending (not a JPEG, empty, over
  4 MB or over 1000 px); a failure after the navigation starts cannot be
  caught because the new tab page (and its handler) is gone by then.
- Lens may ignore `q=` for an uploaded picture and show only picture
  results; the question can then be typed again in Lens.
- Files cannot be passed to Google in a link, and Orbverse uploads none
  itself: File mode reads only the file's name, type and size to show the
  card.
- Gemini cannot pick "Create image" or Canvas from the address, so the
  prompt starts with "Create an image: " or "Use Canvas for this: "
  (English; Gemini reads it in any language). Gemini needs a Google sign-in;
  signed out, Google's sign-in page comes first and the prompt may be lost.
- The live Google pages could not be opened from the build machine
  (Google hosts blocked there); check on the first real build: Lens shows
  the picture with the question, Gemini fills in the prompt.
- Private window (`incognito_tab.*`, ntp/0002): still the first version's
  plain links (not modes).

**Privacy**
- The picture leaves the computer only after Enter, only to
  `lens.google.com`, in the navigation's own request. It is kept only in the
  page's memory (a data: URL) and the request body; nothing is written to
  disk by Orbverse, nothing is sent anywhere else, no telemetry.
- File mode sends nothing; the question goes to Google in the address, like
  any AI Mode search.

**Implementation**
- `orbverse_search_box.ts`: `TOOL_MODES` (icon, name, placeholder, hint per
  mode), `enterTool_()` / `leaveTool_()`, `attach_()` (picker, paste, drop),
  `submitTool_()`; the delegate gains `searchImage(dataUrl, query)` (a
  promise of "sent"). `.prompt-tool`, `.prompt-attachments`, `.prompt-thumb`,
  `.prompt-file`, `.prompt-remove`, `.prompt-hint` in
  `orbverse_search_box.css`.
- `orbverse_ntp.ts`: `encodeForLens()` (canvas, JPEG 0.9, at most 1000 px)
  and the call to `searchImageWithLens`.
- `OrbverseNtpHandler::OpenTool` (File, Create image, Canvas, Lens home) and
  `SearchImageWithLens` (checks, multipart body with
  `net::AddMultipartValueForUpload`, `OpenURLParams::post_data`).
- ntp/0005: mojom (`SearchImageWithLens(array<uint8> image, int32 width,
  int32 height, string query) => (bool sent)`, comments of `OrbverseTool`),
  15 strings in `new_tab_page_third_party_ui.cc`,
  `//services/network/public/cpp` in BUILD.gn.
- Strings: `IDS_ORBVERSE_NTP_MODE_{IMAGE,FILE,CREATE,CANVAS,CLOSE}`,
  `_HINT_*`, `_PLACEHOLDER_*`, `_REMOVE_ATTACHMENT`, `_LENS_FALLBACK` in
  `orbverse_webui_strings.grdp`.
