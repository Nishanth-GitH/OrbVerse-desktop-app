# New tab page: prompt box (proposal, saved for later)

Status: designed 2026-12-28, **not approved for building yet** (owner: "save it
in the plan, maybe later"). Mock-ups: `design/pictures-new/NtpPrompt_idle_dark.png`,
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

## Implementation note
The WebUI lane builds the new tab page with the search box as an isolated
component, so this box can replace it without touching the rest of the page.
