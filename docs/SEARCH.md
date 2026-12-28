# Search in Orbverse

Status: implemented on branch for review, **not compiled yet** (needs a CI
build). Owner decision 2026-12-28 (PLAN D8): Google is the default search
engine ("the google thing is fine"). Searches open Google's own results page,
as in Chrome. Users switch engines in Settings > Search.

Markers: [V] verified against Chromium 159.0.8154.112 / ungoogled-chromium
159.0.8154.112-1 sources; [U] not verified (no build yet, or the source
could not be read from this environment).

## 1. What the user gets

| Item | Orbverse | Upstream ungoogled-chromium |
|---|---|---|
| Default engine | Google, every country | "No Search" (typed words open `http://<words>`) |
| Engine list (Settings > Search) | Google, Bing, DuckDuckGo, Brave Search, Ecosia, Perplexity (if Chromium's data defines it [U]) | Regional list |
| Search suggestions | On ("Show search suggestions" on Settings > Search) | Off |
| AI Mode (Google `udm=50`) | Off (PLAN D11) | Off |
| Clean results (Web view) | Off by default (owner, 2026-12-28: keep Google's knowledge panels); when on, Google searches add `udm=14` | n/a |
| Choice screen | Never shown (Chromium builds) | Never shown |
| Websites' dark mode | Follow Appearance > Mode, private windows included | Normal windows follow the browser; private windows follow the device |

## 2. How it is built

| Piece | Patch |
|---|---|
| Google entry | `patches/orbverse/search/0001-google-engine.patch` |
| Same list everywhere | `search/0002-same-engines-everywhere.patch` |
| AI Mode off | `search/0003-ai-mode-off.patch` |
| Suggestions on | `search/0004-suggestions-on.patch` |
| `{orbverse:googleParams}`, Clean results pref | `search/0005-google-params-clean-results.patch` |
| Settings rows | `search/0006-settings-search-rows.patch`, `src-overlay/chrome/app/orbverse_search_strings.grdp` |
| Dark mode passthrough | `search/0007-private-window-color-scheme.patch` |
| Offline tests | `scripts/test_search_engine.py` |

### 2.1 Skip or patch?

ungoogled's `replace-google-search-engine-with-nosearch.patch` turns the
`"google"` entry (id 1) of `prepopulated_engines.json` into "No Search".
Skipping it would bring back upstream Chrome's entry, which does not work in
ungoogled: its URLs start with `{google:baseURL}`, which comes from
`google_util::kGoogleHomepageURL` in `components/google/core/common/google_util.cc`.
That file is on `domain_substitution.list`, so the base URL becomes
`https://www.9oo91e.qjz9zk/`, which ungoogled blocks [V]. The entry also
carries RLZ, field-trial, session and page-URL parameters.

So the nosearch patch stays applied and `search/0001` replaces its five lines
with a Google entry that uses literal `https://www.google.com/...` URLs.
Upside: the hunk's context is exactly the nosearch patch's output (known
lines), and a change to the nosearch patch fails `check_patches.py` and
`test_search_engine.py` (`test_applies_on_nosearch`).

### 2.2 Domain substitution

* Substitution rewrites only files on `domain_substitution.list` [V
  `build.py`]. `third_party/search_engines_data/resources/definitions/prepopulated_engines.json`
  is on neither list [V], so its google.com URLs survive. The file is
  compiled into `prepopulated_engines.cc` by `json_to_struct` at build time
  (output in `out/`, never substituted).
* No Orbverse change adds a domain to any other file.
  `scripts/test_search_engine.py` fails if: the JSON appears on a list; any
  other search patch, or the grdp, adds `google.com` / `gstatic.com` /
  `googleapis.com`; and it proves the regexes would rewrite the URL.
* The JSON is in a DEPS repository (`external/search_engines_data.git`),
  not in the github mirror. `check_patches.py` now fetches such files from
  `chromium.googlesource.com` at the DEPS revision (`--subrepo-dir` for
  offline copies).
* The same reviewed rule as Widevine (docs/WIDEVINE.md 2.3): URLs only in a
  file that no substitution list contains, no regex tricks, a test that
  fails on a rebase.

### 2.3 The Google entry

| Field | Value |
|---|---|
| name / keyword | Google / `google.com` |
| search_url | `https://www.google.com/search?q={searchTerms}&{orbverse:googleParams}ie={inputEncoding}` |
| suggest_url | `https://www.google.com/complete/search?client=chrome&q={searchTerms}` |
| image_url (+ post params) | `https://www.google.com/searchbyimage/upload` ("Search image with Google", user action only) |
| alternate_urls, search_intent_params | As Chrome, with literal URLs (`si`, `gs_ssp`, `udm`) |
| type, prefetch/preconnect flags, id | Unchanged from the nosearch entry (`SEARCH_ENGINE_GOOGLE`, `ALLOWED`, 1) |

Left out on purpose (privacy): `{google:RLZ}`, `searchFieldtrialParameter`,
`searchClient`, `sourceId` (`sourceid=chrome`), `assistedQueryStats`
(searchbox stats `gs_lcrp`), `sessionToken` (`psi`), `currentPageUrl` (the
page you are on), `pageClassification`, `suggestAPIKeyParameter`,
`suggestRid`, `contextual_search_url`, `image_translate_url`, `new_tab_url`
(Orbverse has its own new tab page, webui/0002).

Not visible from here [U]: fields after `prefetch_likely_navigations` in the
entry (for example `send_x_geo_header`, which lets Chromium send an X-Geo
location header to google.com only when the user has granted google.com
location access). They are kept as upstream.

`{orbverse:googleParams}` (search/0005) adds:

* `pf=<source>` on search prefetches (upstream adds it through
  `assistedQueryStats`, which also sends searchbox stats);
* `udm=14` while "Clean results (Web view)" is on, unless the caller already
  asks for a Google mode (`udm=` in its extra parameters, e.g. AI Mode
  `udm=50`, images `udm=2`).

### 2.4 Engine type and Google-only code

With literal URLs, `search_engine_utils::GetEngineType()` matches the entry by
domain (google_util's Google detection is stubbed out by ungoogled), so the
engine is `SEARCH_ENGINE_GOOGLE` and `DefaultSearchProviderIsGoogle()` is
true [V code path]. Google-only features that build URLs from
`{google:baseURL}` / `GoogleBaseURLValue()` (AI Mode eligibility
`/async/folae`, Lens, contextual search) still point at the substituted,
blocked host [V `aim_eligibility_service.cc` uses `GoogleBaseURLValue()`].
AI Mode is also switched off at its kill switch (`kAimEnabled`, search/0003)
so nothing tries.

## 3. Engine list and default (search/0002)

* `RegionalCapabilitiesService::GetRegionalPrepopulatedEngines()` returns
  the same list for every country and program: Google first, then the first
  non-migrating definition of each type Bing, DuckDuckGo, Brave, Ecosia,
  Perplexity, preferring definitions a regional list references (lookups by
  id resolve to those). A type the data lacks is skipped, so the list is
  never broken by a JSON rename [V types exist in `search_engine_type.h`;
  U: whether 159's JSON defines a Perplexity entry].
* Default: `GetPrepopulatedFallbackSearch()` picks Google whenever it is in
  the list [V], so Google is the default everywhere (China, Korea, Russia,
  Czechia included, where the regional default differs [V for China in the
  unit test]).
* Regional engines that are no longer listed (Yandex, Naver, Baidu, Seznam,
  ...) can still be added by hand under "Site search" / "Manage search
  engines".
* EEA: upstream shuffles the list there and shows a choice screen only in
  Google Chrome (`BUILDFLAG(CHOICE_SCREEN_IN_CHROME)`) [V]. Orbverse neither
  shuffles nor forces the screen. Legal note: the EU DMA choice-screen duty
  applies to designated gatekeepers; Orbverse is not one [U: lawyer check
  before an EU Store launch].
* No data-version bump: no Orbverse build has completed yet, so no profile
  stores the old "No Search" entry. If a test profile from an earlier
  build exists, choose Google in Settings > Search or use a new profile.

## 4. Suggestions and privacy

* `search.suggest_enabled` defaults to **true** (search/0004), undoing
  inox's default. **What you type in the address bar is sent to Google as you
  type**, to show suggestions. Turn it off in Settings > Search > "Show
  search suggestions" (also under You and Google, if that page is shown).
* On the new tab page, focusing the address bar may ask Google for
  suggestions with an empty query (Chromium's zero-suggest) [U: confirm in a
  build with `chrome://suggest-internals`]. The current page URL is never
  sent (no `{google:currentPageUrl}`).
* Search results prefetch / prerender: upstream behaviour, gated by "Preload
  pages" (docs/SPEED-PLAN.md 4.6.2). Prefetch happens for suggestions
  Google's response marks [U: the public `client=chrome` endpoint may not send
  those hints] and when the user presses or arrows to a suggestion; requests
  carry `pf=cs`.
* Searches and prefetches go to google.com with the user's Google cookies,
  as in Chrome. Third-party cookie blocking does not apply: google.com is
  first party there.

## 5. Clean results (Web view)

* Profile pref `orbverse.search.google_clean_results`, bool, default
  **true**, registered with `TemplateURLService` prefs.
* Settings > Search, below the default engine: "Clean results (Web view)",
  sub-label "Google shows only web links, without AI Overviews or extra
  panels. Uses Google's own Web view." Shown only while the default engine's
  search URL contains `{orbverse:googleParams}` (the built-in Google).
* Effect: omnibox and new tab searches with Google get `udm=14` (Google's own
  "Web" filter). Other engines never contain the placeholder. Searching
  Google by keyword (`google.com` + Tab) also gets it. Users can still pick
  "All" / "Images" on Google's page.
* Data path: `UIThreadSearchTermsData` gets the profile prefs from
  `TemplateURLServiceFactory`; `SearchTermsData::MakeSnapshot` copies the
  value. Searches built with a fresh `UIThreadSearchTermsData()` (no prefs)
  do not add `udm=14` [U: list of such callers; the omnibox uses the
  service's instance].
* No CSS or script is injected into Google pages: only a URL parameter
  Google documents.

## 6. Dark mode passthrough (search/0007)

* Chromium 159 already gives normal-window pages the browser's colour mode
  (`web_contents->GetColorMode()`, from Appearance > Mode, `ThemeService`
  `BrowserColorScheme`) as `prefers-color-scheme` [V
  `chrome_content_browser_client.cc` `GetPreferredColorScheme()`].
* Private (incognito) windows follow the device instead upstream, because
  their frame is always dark. Orbverse reads the Mode choice there too: Light
  or Dark is passed through, System keeps the device setting.
* Google (and every site) then uses its own dark theme. Nothing is injected.
* [U] that open private tabs update at once when Mode changes (upstream
  re-evaluates web preferences on colour-provider changes); worst case a
  reload.

## 7. Later / not in this lane

* New tab page search box wording: the latest design says "Search Orbverse";
  left as it is for a later UI task.
* An AI Mode engine entry (PLAN §7.2) stays a separate, off-by-default task.

## 8. Compile risks (no build yet)

* `regional_capabilities_service.cc`: `std::initializer_list` of two
  `base::span<const raw_ptr<const PrepopulatedEngine>>` in a range-for;
  `SEARCH_ENGINE_*` comes in through `prepopulated_engines.h` [V include].
* `template_url.h`: new enum value at the end; the replacement `switch` has
  a `default:` [V], and no other switch over `ReplacementType` was found in
  `template_url.cc` [V].
* `ui_thread_search_terms_data.h`: `explicit` constructor with a default
  argument; callers using `UIThreadSearchTermsData()` still compile.
* `prefs_util.cc` now includes `search_engines_pref_names.h` (the target
  already includes `default_search_manager.h` from the same component [V]).
* `search_page.ts`: `settings_toggle_button.js` import path copied from
  `personalization_options.ts` in the same directory tree [V].
* JSON: `json_to_struct` accepts every field used (`prepopulated_engines_schema.json` [V]).
