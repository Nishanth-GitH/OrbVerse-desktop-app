# Orbverse status (2026-12-28, ~04:00 UTC)

- CI: full build run 52206542223 (head 49fe393) compiling stage 1. It does
  not yet contain the rounds below; the next build-relevant push (without
  [skip ci]) starts a build with everything.
- Merged since 49fe393 (pushed with [skip ci] so the running build continues):
  UI round 3, security phase 2, ad blocker round 2 (settings page, lists,
  WebSocket/removeparam/csp, procedural filters), speed round 2 (keep awake,
  Speed report, benchmark workflow), workspaces/profiles round 2, MSIX
  packaging + unique install IDs, scriptlet companion repo wiring, and a
  pre-compile review (docs/COMPILE-REVIEW.md).
- Menu: Exit added (Lucide log-out); Translate left out by owner decision.
- Scriptlet signing key created; bundle signed and published (dist/resources.signed).
- Widevine: component download on by default (Settings > Site settings > Protected content); licence + VMP signing pending (docs/WIDEVINE.md).
- Default browser: one-time offer, MSIX detection fix, chrome://welcome first-run page.
- Accounts / sync: SKIPPED for v1 (owner decision 2026-12-28); plan kept in docs/ACCOUNTS-SYNC-PLAN.md for later.
- Search (on branch, not compiled yet): Google is the default engine in every
  country, suggestions on, engine list Google / Bing / DuckDuckGo / Brave /
  Ecosia (+ Perplexity if defined), AI Mode off, "Clean results (Web view)"
  (Google udm=14) on by default, private windows follow Appearance > Mode
  for prefers-color-scheme (docs/SEARCH.md, patches/orbverse/search/).
  check_patches.py now fetches DEPS-repo files (prepopulated_engines.json)
  from chromium.googlesource.com; the CI patch-check job must reach it.
- Budget rule: ₹0 — no paid services (castLabs etc. excluded).
- New tab page (logo, prompt box with AI Mode/Search, shortcuts, recently closed, tab groups, Customise), private NTP, Settings pickers + Colour page: merged, not compiled.
- Incremental builds (build cache, 90-day artifacts) merged: next full build saves a cache; later builds re-apply only changed patches. Force full with "[full build]" in a commit message or the force_full_build input.
- WebUI round 5 + workspaces round 3 (on branch, not compiled): orbverse://
  display alias (typing orbverse://settings works, the address bar shows
  orbverse:// for internal pages) and orbverse://pages; Settings "New tab
  page" subpage (NTP switches are now profile prefs, migrated from
  localStorage), Appearance rows in the design's order, "Search settings"
  field; type-aware ESLint back on for workspaces, profiles, ad blocker and
  Welcome (Welcome moved to Mojo); big workspaces open in batches in a new
  window; profile button follows profiles added/removed in open windows.
- Run 52291526052 (old code): stages 1-4 passed, stage 5 failed at 40.2k/59.1k steps on one typo in security/0012 (String::FromUTF8 -> FromUtf8); fixed 2026-12-29, new full build of all current code started.
- Extras Lane B (on branch, not compiled): split view restyle and actions
  (55620-55639), Geist bundled for WebUI pages, Reading mode without Google
  hosts (Geist default font, F9, no address-bar chip) and restyled
  (patches/orbverse/extras/0020-0024, docs/FEATURES-EXTRAS-PLAN.md 2.6/3.7).
- Widevine licence / VMP signing: request sent by the owner on 2026-12-30 via the widevine.com contact form (as independent developer, reply to hello@orbverse.in). Business registration (Udyam) deferred. Until then protected video uses the component-updater CDM without VMP: strict services (e.g. Netflix) may refuse or play at low quality.
- FIRST COMPLETE BUILD 2026-12-30: run 52807302305 (artifact orbverse-x64: installer, portable zip, chromedriver, SHA256SUMS; MSIX built, check it is in the artifact). Seeded/resumed lineage, not a clean build (a clean full build is required before a Store release). Build cache not saved (key mismatch: ungoogled_chromium) - to fix.
- Owner steps pending:
  Microsoft Partner Center identity values (docs/PACKAGING.md), lawyer
  review of licences before sale.
