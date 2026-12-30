# Orbverse built-in ad blocker: implementation plan

> Status: planning document, v1 (2026-12-27). Nothing here is built or compiled yet.
> Base: ungoogled-chromium 159.0.8154.112-1 (Chromium 159.0.8154.112), Windows x64, built only in GitHub Actions.
> Notation, as in `docs/PLAN.md`: **[V]** = verified during planning against the Chromium 159.0.8154.112 tree (path list from the `159.0.8154.112` tag), against the cloned source of adblock-rust or brave-core, or against this repo. **[U]** = unverified; check it in the first milestone that touches it.
> Licence statements in §8 are an engineering reading of the licences. **They are not legal advice.** Have a lawyer confirm them before the Store release.
> Design: `design/pictures-new/Adblock*.png` (listed in `docs/DESIGN.md` §9).

References read for this plan:

| Source | Version |
|---|---|
| `brave/adblock-rust` | commit `e164df5` (2026-12-22), crate `adblock` 0.14.0, MPL-2.0 [V] |
| `brave/brave-core` | commit `ae3cd85` (2026-12-25), version 1.104.28, on Chromium 160.0.8195.60 [V] |
| `brave/adblock-resources` | `master` at planning time, MPL-2.0 [V] |
| Chromium | `159.0.8154.112` tag [V] |
| Perplexity Comet | public help-centre article "Adblock", the "Introducing Privacy Snapshot" post, and press coverage of the iOS 26.34 update. The perplexity.ai pages could not be fetched from this session, so the behaviour below comes from search snippets and press articles [U]. |

---

## 0. Summary

**What we build.** A native ad and tracker blocker inside Orbverse. It uses Brave's open-source engine **adblock-rust** (the same engine Comet credits on its About page), community filter lists that update themselves, and Orbverse's own UI. It is **on by default**. A shield icon with a blocked count sits in the address bar, right of the domain and before reload. One click opens a panel: the site on/off switch, counts, mode, the "Blocked so far" summary (our equivalent of Comet's Privacy Snapshot), and a "Something not working?" view.

**How.** Our own thin integration, modelled on Brave's architecture, not a port of `brave_shields`:

1. **Network blocking** in the browser process: a proxying `URLLoaderFactory` installed from `ChromeContentBrowserClient::WillCreateURLLoaderFactory()` [V], the same hook Chrome uses for extensions' webRequest. The engine runs on one dedicated sequence. Blocked image and frame requests complete with `ERR_BLOCKED_BY_CLIENT` and `should_collapse_initiator = true` [V], so Blink collapses the empty ad slot.
2. **Cosmetic filtering and scriptlets** in the renderer: a `RenderFrameObserver` asks the browser for the page's cosmetic resources over mojo before page scripts run. It injects a user-origin stylesheet and the scriptlets, and runs a content script for generic and procedural hiding.
3. **Filter lists** are downloaded straight from their public sources over HTTPS. There is no Orbverse server. A compiled engine is cached on disk. A permissively licensed snapshot ships in the package so blocking works on first run and offline.
4. **UI**: a page action in Chromium 159's page-action framework [V], a WebUI bubble panel, a Settings page, with D5 motion (100–220 ms, reduced motion respected).

**Effort.** 12 small Chromium patches plus about 70 new files, one Rust bridge crate, and adblock-rust with 9 vendored dependency crates. Roughly 9–10 developer-weeks. With about 2 days per CI build, that is 2–3 months of calendar time, in 6 phases. The first phase (network blocking, no UI) is useful on its own.

**Biggest risks.** YouTube is an arms race that no blocker wins permanently. Compiling Rust into Chromium is new for this repo. The current patch tooling cannot add new files (fix in §6.1). Scriptlet resources run code in every page, so their supply chain must be signed. The GPL licence on uBlock Origin's lists and scriptlets limits what we may bundle. CI cannot run Chromium unit tests.

---

## 1. What Comet does, and what Orbverse matches

Comet's public material says [U where noted; see the source row above]:

| Comet behaviour | Source | Orbverse |
|---|---|---|
| Built-in blocker, on by default, credits adblock-rust | Help centre "Adblock"; About page per press | Same engine, on by default |
| "Community-driven, open-source filter lists that are automatically updated" | Help centre snippet | Same lists family, auto-update (§3) |
| Setting under Privacy and security; exclude specific sites | Privacy Snapshot post, reviews | Settings → Privacy → Ad blocker; per-site switch in the panel; allowed-sites list |
| Privacy Snapshot: a home-page widget showing protection and privacy controls; one report says it shows ads and trackers blocked | Perplexity blog (31 Oct 2025), press | **"Blocked so far"** view in the shield panel, plus totals on the Settings page. The Orbverse new tab page is empty by design, so it gets no widget (§4.6). We do not reuse the name "Privacy Snapshot". |
| iOS 26.34 (Sep 2026): "new engine", blocks more ads, **hides leftover ad slots**, **gets past "disable your ad blocker" walls**, **stops cookie consent banners**; an **aggressive** mode and a **block scripts** option work best | PiunikaWeb, 9to5Mac | Collapse of blocked elements + cosmetic rules; anti-adblock defusing through uBO scriptlets and lists; cookie-notice lists on by default; Standard / Aggressive modes; per-site "Block scripts" |
| Ad blocking off in incognito (one review) | Press [U] | **We differ:** the blocker stays on in private windows. A private-browsing user expects more protection, not less. Nothing from a private window is counted or saved. |

What we do **not** copy: Perplexity's name, logo, icons, colours, wording or the "Privacy Snapshot" name. The UI follows the Orbverse design (monochrome, Geist, Lucide, soft fills, 18 px panel corners).

---

## 2. Architecture

### 2.1 How Brave does it (reference, read from brave-core `ae3cd85` [V])

| Part | Brave files | What it does |
|---|---|---|
| Rust engine | `adblock-rust` crate 0.14 (`default-features = false`, features `full-regex-handling`, `debug-info`, `css-validation`, `single-thread`) | Parses ABP/uBO syntax and matches requests. Serialises to a flatbuffer. |
| Rust↔C++ bridge | `components/brave_shields/core/common/adblock/rs/` (`adblock-cxx`, `#[cxx::bridge(namespace = adblock)]`) built with `rust_static_library` + `cxx_bindings` | `FilterSet`, `Engine::matches()`, `get_csp_directives()`, `url_cosmetic_resources()`, `hidden_class_id_selectors()`, `serialize()`/`deserialize()`, resource storage. The domain resolver calls back into Chromium's `net::registry_controlled_domains`, so the `addr`/`psl` crates are not needed. |
| Engine service | `core/browser/ad_block_service.{h,cc}`, `ad_block_engine_wrapper.{h,cc}` | Global service (not per profile). Two engines: default lists and "additional" (custom and subscription) lists. Everything runs on one `SequencedTaskRunner`; the wrapper has a `SEQUENCE_CHECKER`. |
| Lists | `ad_block_component_*`, `ad_block_subscription_*`, `ad_block_custom_filters_provider`, `ad_block_dat_cache_manager`, `ad_block_filter_list_catalog_provider` | Default lists arrive as CRX components from Brave's update server. Custom subscriptions are downloaded directly. The compiled engine ("DAT") is cached on disk. |
| Network | `browser/net/brave_proxying_url_loader_factory.cc` (installed via a `chromium_src` override of `ChromeContentBrowserClient`), `brave_ad_block_tp_network_delegate_helper.cc`, `brave_ad_block_csp_network_delegate_helper.cc` | Proxies each URLLoaderFactory. For each request, the UI thread posts to the adblock sequence, gets a result back, then blocks, redirects (`$redirect` → mock data URL), rewrites (`$removeparam`) or continues. CNAME uncloaking runs a second check on the canonical name. YouTube is forced into aggressive mode. Blocked requests set `should_collapse_initiator`. Adds CSP for `$csp` rules. |
| Cosmetic | `components/cosmetic_filters/` (renderer observer, JS handler, `content_cosmetic.ts`, `procedural_filters.ts`, mojom `CosmeticFiltersResources` with a `[Sync] UrlCosmeticResources`) | At `DidCreateScriptContext` the renderer makes a sync call for the URL's resources, injects scriptlets into the main world before page scripts, inserts hide CSS, and runs a content script that collects classes/ids and asks for generic selectors. |
| Document blocking | `content/browser/domain_block_navigation_throttle.cc` | Interstitial for `$document` rules. |
| UI | `browser/brave_shields/`, `components/brave_shields/resources/panel_new/` (React WebUI) | Shields icon with count, WebUI panel, settings. |

### 2.2 Recommendation: our own integration, reuse only what is cheap and clean

Porting `brave_shields` is not realistic. It depends on Brave's CRX component server, P3A metrics, `chromium_src` overrides, Brave prefs and Brave UI. Its licence (MPL-2.0) would also put every ported file under publication duty (§8). We write a thin integration with the same architecture:

| Piece | Decision |
|---|---|
| adblock-rust | **Use unmodified** (vendored crate 0.14.0). Features: `full-regex-handling`, `debug-info` (needed to know which list matched, for categories), `single-thread`. `css-validation` in phase A5 (adds `cssparser`, `selectors` and their deps; protects against malformed cosmetic rules). No `embedded-domain-resolver`. |
| Bridge crate | **Write our own** `orbverse_adblock_cxx` (about 400 lines), modelled on Brave's `adblock-cxx` API shape. Writing it is quicker than auditing MPL obligations on a copy. If code is copied from Brave, that file stays MPL-2.0 and must be published (§8). |
| Engine service, list manager, network proxy, renderer observer | **Write our own** C++, modelled on Brave's design (one sequence, two engines, DAT cache, proxying factory). |
| `content_cosmetic.ts`, `procedural_filters.ts` | **Reuse from brave-core as MPL-2.0 files** (they handle generic hiding, MutationObserver throttling and uBO procedural operators: `:has-text`, `:upward`, `:matches-css`, `:remove`, …). Writing our own is weeks of work and a source of bugs. We keep them as separate files with their MPL header and publish any change (§8). |
| uBO scriptlets and redirect resources | **Download at runtime**, assembled and signed by a small public companion repo (§3.4). Never bundled in the closed package. |

### 2.3 Components and where they live

All new code lives in new files under `src/orbverse/` in the Chromium tree (needs the tooling change in §6.1). Layout:

```
src/orbverse/
├── BUILD.gn                              # group("orbverse_browser"), group("orbverse_renderer")
├── third_party/rust/                     # vendored crates not in Chromium 159 (§2.4)
│   └── <crate>/<epoch>/BUILD.gn + vendor/<crate>-<ver>/...
├── components/adblock/
│   ├── rs/            Cargo.toml, BUILD.gn (rust_static_library + cxx_bindings), src/lib.rs, src/*.rs, tests/
│   ├── core/          engine.{h,cc} (C++ wrapper over rust::Box<Engine>), engine_set.{h,cc} (default + custom),
│   │                  request_type.h, domain_resolver.{h,cc}, filter_list_catalog.{h,cc}, list_catalog.json,
│   │                  list_store.{h,cc} (disk), list_updater.{h,cc} (download), dat_cache.{h,cc},
│   │                  resources_verifier.{h,cc} (Ed25519), stats_store.{h,cc}, pref_names.h, features.{h,cc}
│   ├── content/browser/  adblock_service.{h,cc}, adblock_proxying_url_loader_factory.{h,cc},
│   │                  adblock_tab_helper.{h,cc} (per-tab counts), cosmetic_resources_host.{h,cc},
│   │                  site_settings.{h,cc} (allowlist, mode, per profile), adblock_main_extra_parts.{h,cc}
│   ├── content/renderer/ cosmetic_frame_observer.{h,cc}, cosmetic_js_handler.{h,cc}
│   ├── common/        adblock.mojom (CosmeticResources, PanelPageHandler), constants
│   └── resources/     adblock_resources.grd, content_cosmetic.ts + procedural_filters.ts (MPL-2.0),
│                      default_lists/ (bundled snapshot, §3.3)
└── browser/ui/adblock/
    ├── adblock_page_action_controller.{h,cc}   # TabFeature driving the page action
    ├── adblock_panel_ui.{h,cc}                 # TopChromeWebUIConfig, chrome://adblock-panel.top-chrome
    ├── adblock_settings_handler.{h,cc}         # settings WebUI message handler
    └── resources/panel/ (Lit + cr_elements TS), resources/settings/ (settings subpage TS)
```

### 2.4 Rust in the Chromium 159 build

Chromium 159 already builds Rust (`enable_rust = true` in ungoogled's Windows flags [V, PLAN §1]). The tools exist: `build/rust/rust_static_library.gni` [V], `build/rust/cargo_crate.gni` [V], `third_party/rust/cxx/v1` [V], `tools/crates/gnrt` [V]. ungoogled-chromium-windows downloads a Rust nightly toolchain (2026-09-09) [V, `downloads.ini`], so `cargo` is on the runner too [U: confirm `cargo.exe` is in that tarball].

adblock-rust's dependencies against Chromium 159's `third_party/rust/chromium_crates_io/vendor` [V, 333 crates listed]:

| Crate (version adblock-rust locks) | In Chromium 159? | Action |
|---|---|---|
| regex 1, memchr 2, itertools 0.14, serde 1, serde_json 1, base64 0.23, smallvec 1, icu_* 2.x, utf8_iter 1, cxx 1 | Yes | Reuse |
| bitflags 2 **with feature `serde`** | Yes, but built **without** `serde` [V: `third_party/rust/bitflags/v2/BUILD.gn` has no features; the vendored Cargo.toml offers optional `serde_core`] | Patch `adblock/0001`: add `features = ["serde"]` and a dep on `serde_core` |
| thiserror **1.0** | Only v2 | Vendor thiserror 1.0.69 + thiserror-impl 1.0.69 (or carry a 2-line patch in our copy of adblock moving it to v2) |
| flatbuffers 25.12.19 | No | Vendor (Apache-2.0) |
| idna 1.1, idna_adapter 1.2 | No (their icu4x deps are present) | Vendor; point `idna_adapter` at Chromium's icu_normalizer/icu_properties 2.x [U: version compatibility with Chromium's icu 2.4] |
| percent-encoding 2.3, seahash 4.1, rustc-hash 2.1, arrayvec 0.7 | No | Vendor |
| addr, psl, psl-types | No | **Not needed** (embedded resolver off) |

How to make the BUILD.gn files: run Chromium's `gnrt` offline on a small Cargo workspace (`orbverse/third_party/rust/chromium_crates_io/{Cargo.toml,gnrt_config.toml}`), the way brave-core keeps its own crate tree. The generated `BUILD.gn` files and vendored sources are committed to our repo under the new-file overlay. A script `scripts/vendor_rust.py` (new, phase A0) re-runs it when a crate version changes. If `gnrt` cannot be run outside a full checkout, write the 9 `cargo_crate()` targets by hand; they are short.

Bridge crate (`orbverse/components/adblock/rs/BUILD.gn`):

```gn
import("//build/rust/rust_static_library.gni")
rust_static_library("rust_lib") {
  crate_root = "src/lib.rs"
  allow_unsafe = true            # cxx bridge
  edition = "2021"
  sources = [ "src/lib.rs", "src/engine.rs", "src/filter_set.rs", "src/resources.rs", "src/convert.rs" ]
  cxx_bindings = [ "src/lib.rs" ]
  deps = [ "//orbverse/third_party/rust/adblock/v0_14:lib",
           "//third_party/rust/serde_json/v1:lib" ]
  visibility = [ "//orbverse/components/adblock/*" ]
}
```

Bridge API (first version):

```rust
#[cxx::bridge(namespace = orbverse_adblock)]
mod ffi {
    struct MatchResult { matched: bool, important: bool, exception: bool,
                         redirect: String, rewritten_url: String,
                         list_index: i32 /* -1 = unknown */ }
    struct DomainPosition { start: u32, end: u32 }
    extern "Rust" {
        type FilterSet;  type Engine;  type Resources;
        fn new_filter_set() -> Box<FilterSet>;
        fn add_list(self: &mut FilterSet, text: &[u8], list_index: i32, trusted: bool) -> usize; // rules added
        fn engine_from_filter_set(set: Box<FilterSet>) -> Box<Engine>;
        fn engine_deserialize(bytes: &[u8]) -> Result<Box<Engine>>;
        fn serialize(self: &Engine) -> Vec<u8>;
        fn check(self: &Engine, url: &str, host: &str, source_host: &str, req_type: &str,
                 third_party: bool, aggressive: bool) -> MatchResult;
        fn csp(self: &Engine, url: &str, host: &str, source_host: &str, req_type: &str, third_party: bool) -> String;
        fn cosmetic_json(self: &Engine, url: &str, aggressive: bool) -> String;
        fn hidden_selectors_json(self: &Engine, classes: &[String], ids: &[String], exceptions: &[String]) -> String;
        fn resources_from_json(json: &str) -> Result<Box<Resources>>;
        fn use_resources(self: &mut Engine, res: &Resources);
        fn list_metadata_expires_hours(text: &[u8]) -> u16; // 0 = none
        fn set_domain_resolver() -> bool;
    }
    unsafe extern "C++" {
        include!("orbverse/components/adblock/core/domain_resolver.h");
        fn resolve_domain_position(host: &CxxString) -> DomainPosition; // net::registry_controlled_domains
    }
}
```

Because the bridge is plain Rust, **its tests and benchmarks run on an Ubuntu runner with `cargo test` / `cargo bench`, without building Chromium** (§7.1). This is the main reason to keep logic such as list parsing, categorisation and the correctness tests on the Rust side.

### 2.5 Network blocking

**Hook.** `ChromeContentBrowserClient::WillCreateURLLoaderFactory()` [V, `chrome_content_browser_client.cc` line ~6980 in 159] already calls several `…ProxyingURLLoaderFactory::MaybeProxyRequest(…, factory_builder)` helpers. Patch `adblock/0003` adds one line:

```cpp
orbverse_adblock::AdblockProxyingURLLoaderFactory::MaybeProxyRequest(
    browser_context, frame, render_process_id, type, request_initiator,
    navigation_response_task_runner, factory_builder);
```

It goes **before** the extensions `WebRequestAPI` proxy, so our blocker decides before extensions see the request [U: confirm `URLLoaderFactoryBuilder::Append()` order semantics in 159]. It covers document subresources, workers, service workers and navigations. WebSockets: `WillInterceptWebSocket()` / `CreateWebSocket()` [V, lines ~7166/7201] in phase A2 (uBO lists block some tracking sockets).

**Per request** (`AdblockProxyingURLLoaderFactory::InProgressRequest`, modelled on Brave's):

1. Skip at once (no engine call) when: blocking is off globally, the top-level site is on the allowlist, the scheme is not http(s)/ws(s), the request comes from the browser itself (no frame, or WebUI, or `chrome-extension://`), or it is the main-frame navigation (main-frame `$document` blocking is phase A5).
2. Build the query: URL, host, source host (top-frame origin from `IsolationInfo` / `request_initiator`), request type (from `network::ResourceRequest::destination`, mapped to ABP types: `script`, `image`, `stylesheet`, `xmlhttprequest`, `sub_frame`, `media`, `font`, `websocket`, `ping`, `other`), third-party flag (`net::registry_controlled_domains::SameDomainOrHost`), mode (Standard / Aggressive / forced Aggressive on youtube.com, as Brave does).
3. Post to the **adblock sequence** with `PostTaskAndReplyWithResult`. Result:
   * block → `OnComplete(URLLoaderCompletionStatus(net::ERR_BLOCKED_BY_CLIENT))` with `should_collapse_initiator = true` for images and sub-frames [V field in `url_loader_completion_status.mojom`]. Blink then collapses the element (`HTMLImageElement::EnsureCollapsedOrFallbackContent()` uses `ShouldCollapseInitiator()` [V]). This is how "leftover ad slots" disappear without cosmetic rules.
   * `$redirect` → answer with the resource from the signed resource set as a `data:` URL (Brave serves `adblock_stub_response`; we do the same).
   * `$removeparam` → restart with the rewritten URL (GET/HEAD/OPTIONS only).
   * `$csp` → add the CSP header in `OnReceiveResponse` (phase A2).
   * allow → continue to the target factory.
4. Count: the reply on the UI thread updates `AdblockTabHelper` (per-tab counts and list of blocked hosts) and the page action.

**CNAME uncloaking** (Brave resolves the canonical name and checks again) is phase A5. It costs a DNS round trip on unmatched third-party requests and needs care with Secure DNS.

**Requests before the engine is ready.** At start the engine loads from the DAT cache in the background (§2.7). Subresource requests that arrive before it is ready wait in a queue for up to 400 ms, then continue unblocked (a counter records how often this happens). A first-run user therefore sees blocking from the first page.

### 2.6 Cosmetic filtering, scriptlets, anti-adblock

**Renderer side** (`CosmeticFrameObserver`, a `content::RenderFrameObserver`, created in `ChromeContentRendererClient::RenderFrameCreated()` [V line ~653], patch `adblock/0004`):

1. `DidCreateScriptContext(context, world_id == main world)` for http(s) frames: make a **sync mojo call** `CosmeticResources.GetForUrl(url, aggressive) => (CosmeticPayload)` on a frame-associated interface (Brave uses `[Sync]` for the same reason: scriptlets must run before the page's own scripts). Budget: p95 under 2 ms; the browser side answers from the adblock sequence. If the browser returns "off" (allowlisted site), nothing is injected.
2. Inject **scriptlets** with `WebLocalFrame::ExecuteScript(WebScriptSource)` in the main world, wrapped in a try/catch IIFE.
3. Insert **hide CSS** (specific selectors + `display: none !important`) with `WebDocument::InsertStyleSheet(…, WebCssOrigin::kUser)` [U: exact 159 signature] so page CSS cannot override it.
4. Run `content_cosmetic.ts` in an **isolated world** (as Chrome extensions do): it collects new classes/ids with a throttled MutationObserver, asks the browser for generic selectors (`HiddenClassIdSelectors`), applies procedural filters, and reports counts of hidden elements for the panel.

**Browser side** (`CosmeticResourcesHost`, bound per frame in `chrome_browser_interface_binders.cc` [V], patch `adblock/0005`): checks the profile's site settings, then calls `cosmetic_json()` on the adblock sequence.

**Anti-adblock walls** ("disable your ad blocker" overlays) are handled by the same parts: uBO's lists carry site-specific scriptlets (`set-constant`, `abort-on-property-read`, `json-prune`, `trusted-replace-*`, `no-fetch-if`, …) and cosmetic rules that defuse detection scripts. This is why the uBO lists and the scriptlet resources (§3.4) are part of the default set, and why their update interval matters.

**Cookie notices**: EasyList Cookie and uBO "Cookie notices" lists hide banners, block consent-management scripts, or click "reject" through scriptlets where a site needs it. Hiding a banner is not consent; Orbverse already blocks third-party cookies by default (PLAN §8).

**Trusted scriptlets.** adblock-rust supports permission masks per list (`add_filter_list_with_permissions`). Only our signed resource set and the user's own custom rules may use `trusted-*` scriptlets; downloaded third-party lists get the default mask. This limits damage if a list host is compromised.

### 2.7 Threading, memory, startup, disk cache

| Topic | Design |
|---|---|
| Engine thread | One `base::SequencedTaskRunner` (`base::ThreadPool::CreateSequencedTaskRunner({MayBlock(), TaskPriority::USER_BLOCKING, TaskShutdownBehavior::SKIP_ON_SHUTDOWN})`). The engine is `!Send` (`single-thread` feature), so it is created, used and dropped only there. Rebuilds happen on a second, `BEST_EFFORT` sequence that produces serialized bytes; the adblock sequence then deserializes them and swaps engines between requests (no locks on the hot path). |
| UI thread | Never runs matching. It only posts and receives replies. |
| Two engines | `default` (all catalog lists) and `custom` (user rules + user-added list URLs), as Brave does, so editing a custom rule rebuilds only the small engine. |
| Memory | Target ≤ 60 MB resident for the default set in Standard, ≤ 90 MB with Aggressive lists [U: measure; adblock-rust's flatbuffer format was built to cut memory]. The regex manager discards unused compiled regexes (`set_regex_discard_policy`, Brave uses this). Renderers hold no engine. |
| Startup | Engine load is posted after first paint (`AfterStartupTaskUtils`) [U], deserialize target ≤ 150 ms on the CI-class 4-core machine. Never blocks the UI thread. |
| Disk | `<User Data>/OrbverseAdblock/` (global, shared by profiles, like Brave): `lists/<id>.txt` + `lists/<id>.json` (ETag, Last-Modified, fetched time, expires, sha256, rule count), `resources.json` + `.sig`, `engine-default-<v>.dat`, `engine-custom-<v>.dat` where `<v>` = hash of (adblock-rust version, list hashes, mode). A DAT that fails to load is deleted and rebuilt from the lists. |
| Rebuild cost | Building from about 200k rules: 1–3 s on a background thread [U: measure in the cargo bench]. Done only when a list actually changed. |

### 2.8 Performance targets

| Metric | Target | How measured |
|---|---|---|
| Engine `check()` per request | median ≤ 5 µs, p99 ≤ 50 µs | `cargo bench` on Ubuntu CI with adblock-rust's `data/requests.json` corpus and our default list snapshot (§7.3) |
| Added latency per subresource (thread hop + check) | median ≤ 0.3 ms, p99 ≤ 2 ms | UMA-free local histogram exported on `orbverse://adblock-internals` (phase A5); smoke test reads it |
| Sync cosmetic call at document start | p95 ≤ 2 ms | same |
| Engine load from DAT at startup | ≤ 150 ms, off the UI thread | same |
| Full rebuild | ≤ 3 s, background | cargo bench + internals page |
| Page load (top-20 test set) | **faster** than without the blocker on ad-heavy pages; no more than 2 % slower on ad-free pages | smoke test timing via CDP |

---

## 3. Filter lists

### 3.1 Default set

All lists are fetched from their public URLs (the same family of community lists Brave and Comet use). "Licence" decides whether a list may be bundled (§8).

| Group | List | URL (source) | Licence | Standard | Aggressive | Bundled snapshot |
|---|---|---|---|---|---|---|
| Ads | EasyList | `https://easylist.to/easylist/easylist.txt` | GPLv3 **or** CC BY-SA 3.0 (dual) | On | On | **Yes** (under CC BY-SA 3.0) |
| Trackers | EasyPrivacy | `https://easylist.to/easylist/easyprivacy.txt` | GPLv3 or CC BY-SA 3.0 | On | On | **Yes** |
| Ads, anti-adblock, fixes | uBlock filters (`filters.txt`, `filters-2020…2026.txt`, `filters-general.txt`, `unbreak.txt`, `quick-fixes.txt`) | `https://raw.githubusercontent.com/uBlockOrigin/uAssets/master/filters/…` | GPLv3 | On | On | No (runtime only) |
| Trackers | uBlock filters – Privacy | `…/uAssets/master/filters/privacy.txt` | GPLv3 | On | On | No |
| Harmful sites | uBlock filters – Badware risks, Resource abuse; Online Malicious URL Blocklist | `…/filters/badware.txt`, `…/resource-abuse.txt`; `https://malware-filter.gitlab.io/malware-filter/urlhaus-filter-agh-online.txt` | GPLv3; URLhaus list CC0/MIT [U] | On | On | URLhaus: yes |
| Cookie notices | EasyList Cookie; uBlock filters – Cookie notices | `https://secure.fanboy.co.nz/fanboy-cookiemonster_ubo.txt`; `…/filters/annoyances-cookies.txt` | GPLv3 or CC BY-SA 3.0; GPLv3 | On | On | EasyList Cookie: yes |
| Orbverse fixes | Orbverse unbreak list (our own) | companion repo (§3.4) | ours | On | On | Yes |
| Language | One regional list matching the UI language (catalog copied from the public list sources Brave's catalog points at, e.g. EasyList Germany, Liste FR, IndianList) | per list | per list (check each; AdGuard-sourced lists are GPLv3) | On for UI language | On | No |
| Annoyances | Fanboy Annoyance, uBlock Annoyances, Newsletter, Social widgets | `https://secure.fanboy.co.nz/fanboy-annoyance_ubo.txt`, … | GPLv3 / CC BY-SA | Off | **On** | No |
| URL tracking | AdGuard URL Tracking Protection (`$removeparam`) | `https://raw.githubusercontent.com/AdguardTeam/FiltersRegistry/master/filters/filter_17_TrackParam/filter.txt` | GPLv3 | Off | **On** | No |

The catalog (`list_catalog.json`, our own file) holds id, title, description, group, URLs, default per mode, languages, licence and homepage. It ships in the package and can be refreshed from the companion repo (signed), so we can add or retire a list without a browser release.

Not used: Peter Lowe's list (its terms restrict commercial use [U]), any list whose licence is unclear.

### 3.2 Modes

| | Standard (default) | Aggressive |
|---|---|---|
| Third-party network requests | Blocked by all enabled lists | Blocked |
| First-party network requests | Blocked only by `$important` / explicit first-party rules (adblock-rust's non-aggressive behaviour, as Brave) | **Blocked by all rules** |
| Cosmetic hiding | Specific + generic | Specific + generic, generic also on first-party ad hosts |
| Extra lists | — | Annoyances, URL tracking |
| YouTube | Always treated as Aggressive (as Brave does) | Aggressive |
| Scripts | Allowed | Allowed. "Block scripts" is a separate per-site switch in the panel (§4.3), using Chromium's own JavaScript content setting, so no new engine work. |

Mode is global (Settings) with a per-site override in the panel.

### 3.3 Update mechanism (no accounts, no backend)

* **Downloader**: `network::SimpleURLLoader` on the system network context (`SystemNetworkContextManager` [V]), `credentials_mode = kOmit`, no cookies, HTTPS only, certificate errors fail, 10 MB limit per list, 60 s timeout, max 3 parallel downloads.
* **Conditional requests**: send `If-None-Match` (stored ETag) and `If-Modified-Since`. A 304 only refreshes the fetched time.
* **Schedule**: each list's `! Expires:` header (adblock-rust reads it, `expires_hours`), clamped to 4 h … 5 days; default 1 day; uBO `quick-fixes` and `unbreak` at least every 6 h; ±15 % jitter. Checked by a timer every 30 min while Orbverse runs, and 60 s after start if any list is overdue. Battery saver: defer non-urgent lists.
* **Sanity checks before use**: HTTP 200, content type text, parses with at least 50 % of the previous rule count and at least a per-list floor (e.g. 1,000 for EasyList), no NUL bytes. Otherwise keep the previous copy and retry with back-off (15 min → 6 h).
* **Integrity**: the upstream lists are not signed, so integrity = TLS + sanity checks. Our own files (resources, catalog, unbreak list) are **signed with Ed25519** in the companion repo; the public key is compiled in; verified with BoringSSL `ED25519_verify` before use. Scriptlet resources without a valid signature are never loaded.
* **Offline / first run**: the bundled snapshot (EasyList, EasyPrivacy, EasyList Cookie, URLhaus, Orbverse unbreak) plus a prebuilt DAT made in CI from exactly those files. uBO lists and scriptlets arrive with the first update a few seconds after first start. If the network never works, blocking still runs on the snapshot.
* **Privacy**: list hosts see the user's IP and a fetch roughly once a day. No identifiers, no cookies, no user-agent extras. Settings says so in one line, and "Update lists automatically" can be turned off (then "Update now" is manual).
* **Manual**: Settings → Ad blocker → "Update now" with per-list status ("Updated 2 hours ago", "Couldn't update. Using the copy from 3 Dec.").

### 3.4 Scriptlet and redirect resources (the part that runs code in pages)

Scriptlets (`##+js(...)`) and `$redirect` resources come from uBlock Origin (GPLv3) plus Brave's adblock-resources (MPL-2.0). adblock-rust needs them as one `resources.json` (its `Resource` format). Brave delivers them through its own component server, which we must not use.

**Plan: a small public companion repo, `orbverse-adblock-resources`** (static files only, so still "no backend"):

* A scheduled GitHub Action (Linux, daily) pulls uBO at its latest release tag and `brave/adblock-resources`, assembles `resources.json` (adblock-rust's `resource-assembler` feature reads uBO's `redirect-resources.js` / `scriptlets.js` [V API]; current uBO splits scriptlets into modules, so the assembler step may need Brave's packaging script [U]), runs adblock-rust's resource validation, and signs the result with Ed25519 (key in repo secrets).
* It also hosts `list_catalog.json` and the Orbverse unbreak list, signed.
* The repo carries the GPLv3 and MPL-2.0 texts and the upstream sources (it *is* source), which satisfies those licences for what it distributes (§8).
* The browser fetches `https://raw.githubusercontent.com/<owner>/orbverse-adblock-resources/main/dist/resources.json` (+ `.sig`), with jsDelivr as a fallback mirror [U: availability of both from all regions]. *(Implemented as one file, `dist` branch: `…/orbverse-adblock-resources/dist/resources.signed`; see Implementation status.)*

This also keeps working if the main Orbverse repo turns private (D9).

### 3.5 YouTube: the honest picture

* YouTube ads are blocked mostly by scriptlets (`json-prune`, `set-constant`, `trusted-replace-xhr-response`, `trusted-replace-fetch-response`) and by uBO's quick-fixes list, which changes several times a week, sometimes daily.
* YouTube regularly tests countermeasures: anti-adblock walls, playback delays, and server-side ad insertion experiments, which no filter list can fully undo.
* What we do: force Aggressive on youtube.com; refresh uBO quick-fixes and resources at least every 6 h; "Update now" in the panel's "Something not working?" view; keep adblock-rust current with Brave's releases (they fix scriptlet-engine gaps quickly); the Orbverse unbreak list as our own fast lane.
* What we cannot promise: zero ads at every moment. When YouTube changes something, expect hours to a few days until uBO's maintainers publish a fix and our next update picks it up. Brave, Comet and uBO users see the same pattern.

### 3.6 Breakage handling

1. **Panel switch**: one click turns blocking off for the site (eTLD+1) and reloads.
2. **"Something not working?" view** (`AdblockFix.png`): Reload with Standard blocking (if Aggressive), Allow scripts (if blocked), Turn off for this site, Update lists now. Each is one click, reversible from the same view.
3. **Orbverse unbreak list** in the companion repo for widespread problems (fixed within a day, no browser release).
4. **No crash loops**: if the renderer reports that the cosmetic script threw on a site three times, that site skips the content script until the next list update.
5. No automatic breakage reporting (no backend). The view can copy a short plain-text report (URL host, mode, list versions) for the user to send by email or GitHub if they want.

---

## 4. Features and UX

Pictures: `design/pictures-new/Adblock*.png`. Wording is short, plain, British spelling, as in the rest of the design.

### 4.1 On by default

* Local-state pref `orbverse.adblock.enabled` = true; mode `Standard`; lists per §3.1.
* First run (Welcome page): one existing-style row, "Block ads and trackers", already on (phase A4, optional).

### 4.2 Address bar: shield and count (`AdblockBar.png`)

* A **page action** in Chromium 159's page-action framework [V: `chrome/browser/ui/page_action/` with `action_ids.h`, `page_action_controller.h`; `PageActionContainerView` is a child of `LocationBarView` [V]]. New `kActionOrbverseAdblock` in `chrome_action_id.h`, registered in `action_ids.h`, defined in `browser_actions.cc`, properties in `page_action_properties_provider.cc`, a new `PageActionIconType` [V files exist]. Driven by `AdblockPageActionController`, a TabFeature created in `tab_features.cc` [V].
* In the centred bar (D4) it sits with the other live icons: **right of the domain, before reload**, and the left spacer grows by its width so the domain stays centred (DESIGN.md §2.1 rule). Hidden while the bar is focused, like the other live icons.
* Look: 14 px Lucide `shield` in `dim`, followed by the count in Geist 12, `dim`, tabular figures, when > 0. No colour, no badge pill (monochrome rule). When the site is turned off: `shield-off`, no count. On pages where nothing applies (new tab, `orbverse://` pages, file URLs): hidden.
* Count = network requests blocked + elements hidden on this page load; resets on cross-document navigation. Updates are coalesced to at most 4 per second.
* Motion (D5): the icon fades in (150 ms) on the first block of a page; the number changes with a 120 ms cross-fade; switching off cross-fades shield → shield-off (160 ms). None under reduced motion.
* Accessible name: "Ad blocker, 23 blocked on this page". Tooltip: "23 blocked".

### 4.3 Shield panel (`AdblockPanel.png`, `AdblockPanelOff.png`, `AdblockPanelLight.png`)

WebUI bubble (`TopChromeWebUIConfig` + `WebUIBubbleDialogView` [V both exist], URL `chrome://adblock-panel.top-chrome`, alias `orbverse://` per D1). Kept warm with `WebUIContentsWrapper` preloading [U] so it opens without a blank frame. Anchored under the bar's right end (DESIGN.md §2.2 "browser icons"). 340 wide, `pop`, radius 18, padding 18, one soft shadow.

Contents (site on):

1. Title row: the site (`tidelines.example`), second line "Ads and trackers are blocked" in `dim`, a 36 × 22 switch on the right.
2. Three numbers in a row: **14 Ads**, **8 Trackers**, **1 Cookie notice** (24/32 weight 500 numbers, `dim` labels).
3. Rows (32 high, radius 10): "Blocking" with a segmented pick *Standard | Aggressive* (per-site override); "Block scripts" switch; "Blocked so far" with chevron; "Something not working?" with chevron; "Ad blocker settings" with chevron.

Site off: switch off, second line "Ads and trackers are allowed here", numbers replaced by one line "Turned off for this site. Your other sites are still protected.", the Blocking/Block scripts rows hidden. Turning it on or off reloads the page (as Brave and uBO do), with the reload button's normal feedback.

Category rules: Ads = matched a list in group Ads; Trackers = Trackers or URL-tracking group; Cookie notices = cookie group (network blocks + hidden elements from cookie-list selectors, counted by the content script); harmful-site blocks count as Ads in the panel and show as "Harmful" in the tracker list. Categories are approximate because one rule can sit in several lists; we pick the first list by catalog order.

Motion: panel uses the existing bubble fade (Chromium default) plus, in WebUI, 180 ms opacity + 6 px slide-in of the content; switching to a sub-view glides the views horizontally (180 ms, ease-out) with a cross-fade; numbers cross-fade on change. All transitions are `@media (prefers-reduced-motion: no-preference)` only.

### 4.4 "Blocked so far" (our Privacy Snapshot equivalent) (`AdblockSnapshot.png`)

A sub-view of the panel, opened from its row (back arrow returns):

* Title "Blocked so far", second line "Counted on this device since 3 Dec. Nothing is sent anywhere."
* Three totals (Ads, Trackers, Cookie notices) across all sites.
* "This week" totals in one line.
* "Most blocked" — top 5 blocked hosts (e.g. `ads.adnet.example 1,204`).
* "This page" — the blocked hosts on the current page with counts (scrolls inside the panel past 6 rows).
* Button "Reset counts".

Data: per-profile `StatsStore` — daily buckets for 35 days and a capped map of the top 200 blocked hosts, in profile prefs, written at most every 30 s. Not recorded in private windows or guest. "Delete browsing data" with "History" also resets it [U: wire through `BrowsingDataRemover` delegate, phase A4].

The same totals appear at the top of Settings → Ad blocker.

### 4.5 Settings → Privacy → Ad blocker (`AdblockPrivacy.png`, `AdblockSettings.png`, `AdblockRules.png`)

New settings subpage at `orbverse://settings/adblock`, linked from the Privacy page (patch `adblock/0009`; `chrome/browser/resources/settings/route.ts`, `privacy_page/privacy_page.html.ts` [V; ungoogled's `remove-uneeded-ui.patch` also edits the latter], a new `orbverse-adblock-page` element, `AdblockSettingsHandler`). Rows, in the design's settings layout (704 wide, 44 px rows, no cards):

* **Ad blocker** switch, with "Blocks ads, trackers and cookie notices on every site".
* **Blocking**: *Standard | Aggressive*, with the description of the picked mode.
* **Blocked so far**: one line of totals and "Reset".
* **Lists** section: one row per list group with a switch and its status in `dim` ("Updated 2 hours ago"); "Regional" row with the language list; "Update lists automatically" switch; "Update now" button; footnote: "Lists come from EasyList, uBlock Origin and other open projects. Orbverse downloads them from their sites about once a day."
* **Allowed sites**: list of sites where the blocker is off, each with ×; "Add a site".
* **Your rules** → subpage `orbverse://settings/adblock/rules`: your own filter rules, one per line, in Geist Mono, each removable; "Add a rule"; "Import" and "Export" (plain `.txt` in ABP syntax, so they move to and from uBO); "Add a list by address" (custom subscriptions, same updater; marked "untrusted": no trusted scriptlets).
* Footer line: "Blocking runs in private windows too. Nothing from a private window is counted."

Prefs (all new, `orbverse.adblock.*`):

| Pref | Scope | Type | Default |
|---|---|---|---|
| `enabled` | local state | bool | true |
| `mode` | local state | int (0 Standard, 1 Aggressive) | 0 |
| `lists.enabled` | local state | dict id → bool | per catalog |
| `lists.auto_update` | local state | bool | true |
| `custom_rules` | local state | string | "" |
| `custom_lists` | local state | list of URLs | [] |
| `sites` | profile | dict eTLD+1 → {off: bool, mode: int, scripts: bool} | {} |
| `stats` | profile | dict (daily buckets, top hosts, since) | {} |
| `ext_notice_shown` | profile | bool | false |

Per-site settings use our own pref dict rather than a new `ContentSettingsType`: adding a content-settings type touches the mojom enum, histograms, the settings site-details page and Incognito inheritance code in many files and would rot fast. "Block scripts" deliberately reuses the existing JavaScript content setting.

### 4.6 New tab page

The Orbverse new tab page is an empty `base` page with only the address bar (design `NewTab.png`). A counter widget would break that, so there is **no new-tab counter**. "Blocked so far" lives in the panel and in Settings instead. (Comet places its Privacy Snapshot on its home page; this is a deliberate difference.)

### 4.7 Private windows (`AdblockPrivate.png`)

* Blocking is on with the same lists and mode.
* The per-site allowlist of the parent profile applies. Changes made in a private window last only for that private session (kept in memory).
* Nothing is added to "Blocked so far". The panel shows "Counts from private windows aren't kept." under the numbers.

### 4.8 Coexistence with extensions (`AdblockOtherBlocker.png`)

ungoogled carries `extensions-manifestv2.patch` [V file exists], so users may install full uBlock Origin (MV2) as well as uBO Lite or AdGuard.

* Both block; requests pass our proxy first (§2.5), then the extension's webRequest/DNR proxy. Double blocking is harmless; our count covers only our blocks.
* On first detection of a known blocker extension (by extension id, checked via `ExtensionRegistry` [U]) the panel shows one dismissible line: "uBlock Origin is also blocking. If a page breaks, try turning one off." No automatic disabling either way.
* Cosmetic stylesheets from both may apply; that is fine.

### 4.9 Motion summary (D5)

| Where | Animation | Duration / easing |
|---|---|---|
| Shield icon appears | fade in | 150 ms ease-out |
| Count changes | cross-fade | 120 ms |
| Site on/off | shield ↔ shield-off cross-fade; panel rows collapse/expand height + fade | 160 ms / 180 ms ease-out |
| Panel open | bubble default + content 6 px slide-up and fade | 180 ms |
| Panel sub-views | horizontal glide + cross-fade | 180 ms ease-out |
| Segmented pick, switches | thumb glide, fill fade | 120–150 ms (cr_elements defaults, retuned by `webui/0001`) |
| Settings list rows added/removed | height + fade | 150 ms |

All Views animations check `gfx::Animation::ShouldRenderRichAnimation()`; all CSS uses `prefers-reduced-motion: no-preference`. Input during an animation acts at once.

---

## 5. Chromium changes in detail

### 5.1 Files to add (new-file overlay, §6.1)

Everything under `src/orbverse/` listed in §2.3, plus:

* `src/orbverse/components/adblock/resources/default_lists/{easylist,easyprivacy,easylist-cookie,urlhaus,orbverse-unbreak}.txt` and `default.dat` (made in CI from the same files by the cargo job, §7.1), with `README.orbverse` naming source URLs, dates and licences.
* `README.chromium`-style metadata for each vendored crate and for adblock-rust (so `tools/licenses` puts them into `chrome://credits` [U: the licenses script picks up new `README.chromium` files outside `third_party/` only if the path is listed; may need a `tools/licenses/licenses.py` patch]).

### 5.2 Files to modify (patches)

| # | Patch `patches/orbverse/adblock/…` | Files (all [V] exist in 159) | ungoogled also edits? | Effort | Risk |
|---|---|---|---|---|---|
| 0001 | `0001-rust-bitflags-serde.patch` | `third_party/rust/bitflags/v2/BUILD.gn` | no | S | L |
| 0002 | `0002-build-wire-orbverse.patch`: deps on `//orbverse:orbverse_browser` / `:orbverse_renderer`, pak entry | `chrome/browser/BUILD.gn`, `chrome/renderer/BUILD.gn`, `chrome/chrome_paks.gni` | yes (`chrome/browser/BUILD.gn`: 5 patches; `chrome/renderer/BUILD.gn`: disable-ai) | S | M (context churn) |
| 0003 | `0003-network-proxy-hook.patch`: one call in `WillCreateURLLoaderFactory`; WebSocket hook (A2); add `AdblockMainExtraParts` in `CreateBrowserMainParts` [U: where 159 adds extra parts] | `chrome/browser/chrome_content_browser_client.cc` | yes (6 patches; hunks must avoid their regions) | S | M |
| 0004 | `0004-renderer-cosmetic-observer.patch` | `chrome/renderer/chrome_content_renderer_client.cc` (`RenderFrameCreated`) | yes (fix-building-without-safebrowsing) | S | L |
| 0005 | `0005-interface-binders.patch`: frame binder for `CosmeticResources`, WebUI binder for the panel's `PageHandlerFactory` | `chrome/browser/chrome_browser_interface_binders.cc` | yes (disable-ai) | S | M |
| 0006 | `0006-prefs.patch`: register local-state and profile prefs | `chrome/browser/prefs/browser_prefs.cc` | yes (2 patches) | S | M |
| 0007 | `0007-page-action.patch` | `chrome/browser/ui/actions/chrome_action_id.h`, `chrome/browser/ui/page_action/action_ids.h`, `chrome/browser/ui/browser_actions.cc`, `chrome/browser/ui/page_action/page_action_properties_provider.cc`, `chrome/browser/ui/page_action/page_action_icon_type.h`, `chrome/browser/ui/tabs/tab_features.cc` (+ `.h` [U]) | `tab_features.cc` yes (2 patches) | M | M (page-action framework is under active migration) |
| 0008 | `0008-panel-webui.patch`: register `AdblockPanelUIConfig`, URL constants | `chrome/browser/ui/webui/chrome_web_ui_configs.cc`, `chrome/common/webui_url_constants.{h,cc}` | yes (disable-ai, first-run-page; fix-building-without-safebrowsing) | S | M |
| 0009 | `0009-settings-page.patch`: route, link row on Privacy, lazy-loaded subpage, handler registration | `chrome/browser/resources/settings/route.ts`, `router.ts` [U], `privacy_page/privacy_page.html.ts`, `privacy_page/privacy_page.ts`, `chrome/browser/resources/settings/BUILD.gn`, `chrome/browser/ui/webui/settings/settings_ui.cc` | yes (`privacy_page.html.ts`, `settings_ui.cc`) | M | M–H (WebUI churn) |
| 0010 | `0010-centred-bar-live-icon.patch`: count the adblock page action as a live icon for the centring spacer | `chrome/browser/ui/views/location_bar/location_bar_view.cc` | no; **applies after `omnibox/0001`** | S | M |
| 0011 | `0011-credits.patch` (only if needed): include `src/orbverse/` metadata in about:credits | `tools/licenses/licenses.py` [U] | no | S | L |
| 0012 | `0012-clear-data-stats.patch` (A4): reset "Blocked so far" with history deletion | `chrome/browser/browsing_data/chrome_browsing_data_remover_delegate.cc` [U path] | [U] | S | L |

Strings: our own `orbverse/components/adblock/resources/adblock_strings.grd` (English only in v1; the rest of Orbverse UI is English too), passed to WebUI via `loadTimeData` from C++ and to Views via `l10n_util` [U: a new grd needs registering in `tools/gritsettings/resource_ids.spec` — that is one more small patch, counted in 0002].

Mojo (`orbverse/components/adblock/common/adblock.mojom`):

```
module orbverse_adblock.mojom;
struct CosmeticPayload { bool enabled; string stylesheet; string scriptlets;
                         array<string> generic_exceptions; bool generic_hide; array<string> procedural; };
interface CosmeticResources {
  [Sync] GetForUrl(url.mojom.Url url) => (CosmeticPayload payload);
  HiddenSelectors(array<string> classes, array<string> ids, array<string> exceptions) => (array<string> selectors);
  ReportHidden(uint32 count, uint32 cookie_count);
};
struct PanelState { string host; bool site_on; bool global_on; int32 mode; bool scripts_blocked;
                    uint32 ads; uint32 trackers; uint32 cookies; array<BlockedHost> page_hosts; bool is_private;
                    string other_blocker_name; };
struct BlockedHost { string host; uint32 count; string category; };
interface PanelPageHandlerFactory { CreatePageHandler(pending_remote<PanelPage> page, pending_receiver<PanelPageHandler> handler); };
interface PanelPageHandler { GetState() => (PanelState s); SetSiteOn(bool on); SetSiteMode(int32 mode);
                             SetScriptsBlocked(bool b); GetTotals() => (Totals t); ResetTotals(); UpdateListsNow(); OpenSettings(); Close(); };
interface PanelPage { OnStateChanged(PanelState s); };
```

### 5.3 GN

```gn
# src/orbverse/BUILD.gn
group("orbverse_browser") { public_deps = [ "//orbverse/components/adblock/content/browser",
                                            "//orbverse/browser/ui/adblock" ] }
group("orbverse_renderer") { public_deps = [ "//orbverse/components/adblock/content/renderer" ] }
```

`chrome/browser/BUILD.gn` gets `"//orbverse:orbverse_browser"` in the `deps` of `static_library("browser")` [U: exact target; the `ui` target may need it too for the page action — or move the page-action controller into `chrome/browser/ui` deps via a separate group to avoid a circular dep; `gn check` is not run by our build (M1 notes), so verify include rules by hand]. `DEPS` files with `include_rules` in each new directory.

### 5.4 Interplay with ungoogled patches

* Domain substitution does not touch our new files (not in `domain_substitution.list`). Edits to listed files must not add Google domains (`check_patches.py` already warns).
* Filter lists contain Google ad domains (`doubleclick.net`, `googlesyndication.com`). They are downloaded at runtime, never substituted, and the bundled snapshot files are new files, so substitution does not mangle them [V: substitution only processes listed paths, PLAN §2.2].
* ungoogled's `block-trk-and-subdomains.patch` blocks `trk:` URLs; no conflict.
* No Safe Browsing in ungoogled: the badware/URLhaus lists give a partial, honest substitute for known-malicious hosts (§9).
* No component updater from Google: we do not use it; our updater is separate.

---

## 6. Build tooling and CI

### 6.1 Tooling change needed for new files (in `scripts/`, done by the owner of that area)

Current limits [V]: `apply_orbverse.py` only overwrites existing files from `branding/overlay/` and fails if a target is missing; `check_patches.py` fetches every touched path from upstream and treats a 404 as fatal, so a patch section with `--- /dev/null` breaks it.

Proposed change:

1. **New directory `src-overlay/`** in this repo, mirroring Chromium paths (`src-overlay/orbverse/components/adblock/...`). Rule: every file there must be **new** — the opposite of `branding/overlay/`.
2. `apply_orbverse.py`: after the branding overlay, copy `src-overlay/**` into the tree, creating directories; **fail if a target already exists** (catches upstream collisions). Then apply `patches/series`.
3. `check_patches.py`:
   * in `touched_files()`, skip sections whose old path is `/dev/null` (new files) — they need no download;
   * copy `src-overlay/**` into the temp tree before applying the series, after checking with `fetch(required=False)` that none of those paths exists upstream (or in the pruning list);
   * keep the domain-substitution warning for modified files.
4. Optional: let quilt patches create new files instead (they already can: `--- /dev/null`), but keep big trees (vendored crates, TS, lists) in `src-overlay/` so patches stay small and reviewable.
5. Workflow (`scripts/gen_workflow.py`): include `src-overlay/**` in the build-trigger paths.

### 6.2 New CI job: `adblock-rust` (Ubuntu, ~5–10 min, runs on every change to the adblock crate or lists)

* `cargo test --locked` for `src-overlay/orbverse/components/adblock/rs` against the vendored crates (`--offline` with a `.cargo/config.toml` pointing at the vendor dirs).
* The filter correctness suite (§7.2) and `cargo bench` with a regression gate (§7.3).
* Builds `default.dat` from the bundled snapshot so it always matches the adblock-rust version in the tree; fails if the committed `default.dat` hash differs (or generates it during the Windows stage 1 instead [decide in A1]).

### 6.3 Companion repo CI (`orbverse-adblock-resources`)

Daily: assemble + validate + sign `resources.json`; validate and sign `list_catalog.json` and the unbreak list; run a parse check of every catalog list with adblock-rust (catches upstream breakage early).

---

## 7. Testing

### 7.1 In CI without compiling Chromium

| Test | Where | What |
|---|---|---|
| Bridge unit tests | `adblock-rust` job | Engine build/serialize/deserialize round trip; `check()` for each request type; first-party vs third-party in both modes; `$important`, exceptions `@@`, `$redirect`, `$removeparam`, `$csp`; cosmetic JSON contents; trusted-scriptlet permission mask; list metadata (`Expires`). |
| Catalog tests | same | Every catalog entry has licence, homepage, at least one HTTPS URL; ids unique; defaults per mode valid. |
| Signature tests | same | Valid/invalid Ed25519 signatures for resources and catalog (same code path the C++ calls through BoringSSL is tested on the C++ side only in the smoke test). |
| Patch apply | existing `patch-check` job | With the §6.1 change. |

### 7.2 Filter correctness test set

`src-overlay/orbverse/components/adblock/rs/tests/data/`:

* `cases.json`: about 300 hand-written cases `{url, source_url, type, mode, expect: block|allow|redirect:<name>|rewrite:<url>}` covering ad networks, trackers, first-party analytics, CDN false positives (jsDelivr, cdnjs, Google Fonts, reCAPTCHA must be allowed), cookie-consent scripts, YouTube player requests, and payment/login hosts that must never be blocked (Stripe, PayPal, Microsoft login, bank examples).
* `cosmetic.json`: `{url, expect_selectors_contain, expect_scriptlets_contain}`.
* adblock-rust's own regression data (`data/regressions.tsv`, `ublock-matches.tsv`) run against our build of the crate.
* Pinned list snapshots for repeatable results; a second, non-blocking run against live lists to spot upstream changes.

### 7.3 Performance benchmarks

* `cargo bench` (criterion): per-request match over adblock-rust's `data/requests.json` with our default list set, both modes; cosmetic lookup per URL; engine build; serialize/deserialize; memory via adblock-rust's `bench_memory`.
* Gate: fail the job if median per-request time regresses more than 20 % from the stored baseline, or exceeds 5 µs median on the runner.
* In the browser: `orbverse://adblock-internals` (A5) shows hop latency and sync-call histograms; the smoke test reads them.

### 7.4 Smoke test on the Windows runner (extends PLAN §9.2)

Launch the built `chrome.exe` with `--orbverse-adblock-test-list=<path>` (a test-only switch that adds a small list and disables updates), serve local test pages with `python -m http.server` on two ports (first- and third-party), and check through CDP:

1. A third-party `ads.test` script fails with `net::ERR_BLOCKED_BY_CLIENT` (`Network.loadingFailed`); a first-party one loads in Standard and fails in Aggressive.
2. A blocked `<img>` and `<iframe>` collapse (computed `display` is `none` or size 0).
3. A cosmetic rule hides `#ad-box`; a generic rule hides `.ad-banner` added later by script.
4. A scriptlet (`set-constant`) sets `window.adsBlocked = true` before an inline page script reads it.
5. Allowlisting the site (via pref in a fresh profile) turns all of the above off.
6. Private window: still blocked; stats pref unchanged.
7. Engine loads from DAT on second start (internals timing < 150 ms).
8. Screenshots of the bar with shield + count and of the panel.

### 7.5 Manual checklist (added to `docs/TESTING.md`)

* [ ] Fresh install, offline: blocking works from the first page (bundled snapshot).
* [ ] Online: within a minute uBO lists and resources show "Updated just now".
* [ ] YouTube: no pre-roll or mid-roll on 5 videos; no banner ads on the home page; no anti-adblock wall; Shorts play; logged in and logged out.
* [ ] News sites with heavy ads and anti-adblock (e.g. a large US news site, a German publisher with a "please disable" wall, a UK tabloid): content readable, no leftover gaps, no wall.
* [ ] Cookie banners: 5 EU sites (news, retail, government-adjacent) show no banner and still work; logins persist.
* [ ] Breakage spot-check: banking login, Microsoft/Outlook, Google Docs/Drive, GitHub, Stripe checkout test page, a video-conference site, airline booking flow — all work in Standard.
* [ ] Panel: switch off reloads and shows ads; switch on blocks again; Aggressive per site; Block scripts; counts match the page.
* [ ] Blocked so far: totals grow; Reset works; private window adds nothing.
* [ ] Settings: lists switches, Update now, custom rule (`##.example-promo`) applies on reload, import/export round trip with uBO's "My filters".
* [ ] With uBO installed: one notice, both block, no crashes.
* [ ] Reduced motion (Windows "Animation effects" off): no fades or glides.
* [ ] Memory: Task Manager browser process growth after enabling Aggressive ≤ 90 MB.

Avoid "test your ad blocker" sites as a pass/fail measure; their tests often do not match real ad delivery (Brave has written about this).

### 7.6 Measuring "flawless"

"Flawless" cannot be proven, so we track three numbers per release on a fixed corpus (top 200 sites of the target markets plus 30 known-difficult sites), run by a Windows CI job (non-blocking) and by hand for the difficult ones:

| Metric | Definition | Target (Standard / Aggressive) |
|---|---|---|
| **Block rate** | Requests to hosts on a reference ad/tracker set (EasyList + EasyPrivacy matches evaluated by uBO-equivalent logic) that were blocked ÷ all such requests | ≥ 97 % / ≥ 99 % |
| **Visible-ad rate** | Sites in the corpus with a visible ad or leftover ad gap in a screenshot review | ≤ 3 % / ≤ 1 % |
| **Breakage rate** | Sites where a core task (play, log in, search, check out) fails with the blocker and works without | ≤ 1 % / ≤ 3 % |
| **Fix latency** | Time from an upstream list fix to Orbverse users having it | ≤ 6 h for uBO quick-fixes, ≤ 24 h others |

---

## 8. Licences (not legal advice)

Orbverse is closed source and sold via the Microsoft Store (D9). Each third-party part, and what it means:

| Component | Licence | How we use it | Obligations / conclusion |
|---|---|---|---|
| **adblock-rust** (`adblock` crate) | MPL-2.0 | Compiled into `chrome.dll`, unmodified | MPL is **file-level** copyleft: it may be combined with closed code in a "Larger Work" (§3.3). We must keep its notices, state that the MPL files are available in source form, and make that source (and any change we make to those files) available at no more than distribution cost (§3.2). **Do:** mirror the exact crate version's source in a public repo (the companion repo works) and list it with the MPL text in `chrome://credits`. Our own files stay closed. |
| Brave's `content_cosmetic.ts`, `procedural_filters.ts` | MPL-2.0 | Bundled (minified) in our resources | Same: keep the MPL header, publish these files and our changes to them. |
| brave-core C++ (`brave_shields`, `adblock-cxx`) | MPL-2.0 | **Not reused** (we write our own) | If any file is copied later, that file becomes MPL and must be published. Do not mix copied Brave code into our own files, to keep the boundary clean. |
| Vendored crates (idna, percent-encoding, flatbuffers, seahash, rustc-hash, arrayvec, thiserror v1) | MIT and/or Apache-2.0 | Compiled in | Notices in `chrome://credits`. Apache-2.0: include its NOTICE file if the crate has one. |
| **EasyList, EasyPrivacy, EasyList Cookie, Fanboy lists** | dual GPLv3 / CC BY-SA 3.0 | Bundled snapshot + runtime download | Bundling: choose **CC BY-SA 3.0** for the bundled copies. Give attribution (list name, authors, URL, licence) in credits and in Settings' footnote; any modified version of the list itself must stay CC BY-SA. The browser is a separate work and is not affected. The compiled `default.dat` is a format conversion of the lists; treat it as covered by the same licence and ship the source `.txt` next to it. |
| **uBlock Origin filter lists (uAssets)** | GPLv3 | **Runtime download only** (not bundled) | Downloading from GitHub at runtime is not distribution by us. Bundling them would likely be allowed as "aggregate" distribution (GPLv3 §5) if we ship the licence text and the list text (its own source), but the Store package then contains GPL content; **recommendation: do not bundle** in v1 to keep the closed package clean. |
| **uBO scriptlets and redirect resources** | GPLv3 | Assembled and served by the **public companion repo**, downloaded at runtime | The companion repo distributes them: it must carry the GPLv3 text and corresponding source — it does, since the files are JavaScript source and the assembly script is in the repo. The browser binary does not link them; they run inside web pages. |
| Brave adblock-resources | MPL-2.0 | Same as above | Companion repo keeps MPL notices. |
| AdGuard-sourced lists (URL tracking, several regional) | GPLv3 | Runtime only | As uBO lists. |
| URLhaus malicious URL list | CC0 / MIT [U: confirm on the project page] | Bundled + runtime | Notice in credits. |
| Peter Lowe's list | Custom terms restricting commercial use [U] | **Not used** | — |
| Trademarks | "Brave", "uBlock Origin", "EasyList", "Perplexity", "Comet" | Named only in credits/footnotes, factually | Do not use their logos or imply endorsement. Do not name our feature "Privacy Snapshot" or "Shields". |
| Store policy | Microsoft Store allows ad-blocking apps (several are listed) [U: re-check current policy text before submission] | — | Describe the feature plainly in the listing. |
| Ad blocking legality | Courts in key markets (e.g. Germany's BGH, 2018) have held ad blocking lawful [U]; anti-circumvention arguments still appear in some EU cases | — | Keep the user in control (per-site switch), no paid "acceptable ads" allowlisting. Ask a lawyer before launch in each market. |

Summary: **closed source is compatible with this design** if (1) MPL files (adblock-rust, the two TS files) are published unmodified or with our changes, (2) GPL lists and scriptlets are never inside the Store package, (3) bundled lists use the CC BY-SA option with attribution, and (4) every component is in `chrome://credits`.

---

## 9. Risks and honest limitations

| # | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| A1 | YouTube countermeasures (walls, SSAI) outpace lists | **High** | High (it is what users judge) | 6-hourly quick-fix updates, forced Aggressive, "Update now", Orbverse unbreak list, track adblock-rust releases. Be honest in copy: no promise of zero ads. |
| A2 | Rust/cxx/vendored crates fail to build in our CI (first Rust code we add; gnrt output, edition, feature mismatches) | M | High (blocks the feature) | Phase A0 builds only the crate + one test call; cargo CI catches Rust errors in minutes; keep crate set minimal (no css-validation until A5). |
| A3 | New-file tooling not in place | Certain until done | Blocker | §6.1 first, before any adblock patch. |
| A4 | Scriptlet supply chain compromise (resources are code run on every page) | L | **Critical** | Ed25519 signature on resources/catalog/unbreak list; trusted-scriptlet mask; pin uBO to release tags in the companion repo; review diffs of resources in the Action. |
| A5 | List host compromise (malicious rules) | L | M | Lists cannot run code except through signed scriptlets; sanity checks; CSS validation (A5). |
| A6 | Breakage on important sites erodes trust | M | High | Standard mode does not block first-party; one-click site off; unbreak list; breakage corpus per release. |
| A7 | Performance regressions (UI-thread hop per request; sync IPC at document start) | M | M | Targets in §2.8, benchmark gate, internals histograms; if the hop cost is too high, move matching to the IO-side `navigation_response_task_runner` path the 159 API offers [V parameter exists]. |
| A8 | Page-action framework and settings WebUI churn on each Chromium rebase | H | M | Small patches; most code in new files; patch-check job. |
| A9 | Requests before engine ready on cold start | M | L | Prebuilt DAT, 400 ms hold queue. |
| A10 | Memory growth with many lists | M | M | Default set is moderate; regex discard; measure each release. |
| A11 | Licence mistake in bundling | L | High | §8 rules; legal review before Store submission. |
| A12 | No Chromium unit tests in CI | Certain | M | Logic in Rust (cargo tests), thin C++, Windows smoke test, manual checklist. |
| A13 | Extensions' blockers interfere | L | L | Proxy order; notice; no auto-disable. |

Honest limitations:

1. Not every ad on every site will be blocked at all times; YouTube especially changes faster than any list.
2. Server-side inserted ads (same host, same stream as the content) cannot be blocked by URL rules.
3. Anti-adblock bypass depends on community lists; a new wall may show until lists catch up.
4. Categories (Ads / Trackers / Cookie notices) are approximate.
5. Counts are per page load and local only; nothing is uploaded, so there is no cross-user breakage telemetry — we learn about breakage from users or our own corpus.
6. List hosts see the user's IP about once a day per list (no cookies or IDs).
7. The badware lists are a partial substitute for Safe Browsing, not equal to it.
8. Blocking inside other extensions' pages, the PDF viewer and `orbverse://` pages is out of scope.
9. Each fix that needs a browser change waits for a full CI build (about 2 days, PLAN §1); list and resource fixes do not.

---

## 10. Phases

| Phase | Content | Patches | Exit criteria | Effort |
|---|---|---|---|---|
| **A0** Tooling | §6.1 new-file overlay; vendored crates + gnrt output; bridge crate with tests; cargo CI job; bitflags patch; build wiring that compiles an empty `orbverse_browser` group calling `set_domain_resolver()` | 0001, 0002 | CI build links with Rust bridge; cargo job green | 1–1.5 wk |
| **A1** Network blocking MVP | Engine service, sequence, DAT cache, bundled snapshot, updater + catalog, proxy hook, collapse, prefs (global on/off only) | 0003, 0006 | Smoke tests 1, 2, 5, 7 pass; ads visibly reduced | 2 wk |
| **A2** Cosmetic + scriptlets | Renderer observer, mojo, user stylesheet, isolated-world content script (Brave MPL TS), companion repo + signed resources, `$redirect`, `$removeparam`, `$csp`, WebSockets | 0004, 0005 | Smoke tests 3, 4; YouTube checklist passes on the day of test | 2 wk |
| **A3** Address bar + panel | Page action with count, centred-bar spacer, panel WebUI with sub-views and motion, per-site on/off + mode + scripts, stats store, "Blocked so far" | 0007, 0008, 0010 | Design screens matched; manual panel checklist | 1.5–2 wk |
| **A4** Settings | Settings page and rules subpage, allowed sites, lists UI, import/export, custom lists, clear-data hook, Welcome row | 0009, 0012 | Settings checklist | 1–1.5 wk |
| **A5** Hardening | Aggressive extras, CNAME uncloaking, css-validation, `$document` interstitial, `orbverse://adblock-internals`, extension notice, crash-loop guard, credits patch, corpus job | 0011 | Flawless metrics (§7.6) at target for two consecutive releases | 1.5 wk |
| Later | Element picker ("Hide something on this page"), per-list rule counts, list update over Secure DNS only | — | — | — |

Total ≈ 9–10 developer-weeks of patch work, 12 Chromium patches. Calendar time is longer because each Windows build takes about 2 days.

## 11. Open questions for the owner

1. **Private windows:** keep the blocker on in private windows (recommended, differs from one report about Comet)?
2. **Bundling:** OK to ship only the CC BY-SA lists in the package and fetch uBO's GPL lists at first start (recommended), or ask a lawyer about bundling GPL lists too?
3. **Companion repo:** OK to create a small public repo `orbverse-adblock-resources` for the signed scriptlets/catalog (needed even after the main repo goes private)?
4. **Regional list:** turn on the list for the UI language automatically (recommended), or leave all regional lists off?
5. **Name in the UI:** "Ad blocker" (recommended, plain) or a brand name?

---

## Implementation status (2026-12-28, round 2)

Written against Chromium 159.0.8154.112 sources (headers fetched and checked one by one) and adblock-rust 0.14.0. **Not compiled yet** (this machine cannot build Chromium): the first CI build is the compile check. `python3 scripts/check_patches.py` passes with all adblock patches. The Rust bridge is tested: `cd src-overlay/components/orbverse_adblock/rs && cargo test --release` (30 tests, Linux, no Chromium; clippy clean). The settings page TypeScript was type-checked with `tsc` (strict, `noUncheckedIndexedAccess`) against stubs of the cr_elements / Mojo modules.

### Where the code lives (differs from 2.3)

The plan's `src/orbverse/` became normal Chromium paths in `src-overlay/` (target visibility and DEPS rules are simpler there):

| Plan | Implemented as |
|---|---|
| `orbverse/third_party/rust/` | `src-overlay/third_party/rust/<crate>/<epoch>/{BUILD.gn,README.chromium}` + `chromium_crates_io/vendor/<crate>-v<epoch>/` (adblock 0.14.0, arrayvec, flatbuffers, idna, idna_adapter, percent-encoding, rustc-hash, seahash). adblock is unmodified; in GN it uses Chromium's thiserror v2 (checked with cargo). README.chromium makes them show in `chrome://credits`. |
| `orbverse/components/adblock/rs` | `components/orbverse_adblock/rs` (cxx bridge `src/ffi.rs` over pure-Rust `src/core.rs`; tests in `tests/`) |
| `.../core` | `components/orbverse_adblock/core` (EnginePair, catalog, list checks, Ed25519, domain resolver, pref names) |
| `.../common` | `components/orbverse_adblock/common/adblock.mojom` |
| `.../content/browser` | `chrome/browser/orbverse/adblock` |
| `.../content/renderer` | `chrome/renderer/orbverse/adblock` |
| `browser/ui/adblock` | `chrome/browser/ui/views/orbverse/adblock` |
| `resources/default_lists` | `components/orbverse_adblock/resources/default_lists` (EasyList + EasyPrivacy of 10 Nov 2026 and EasyList Cookie of 28 Dec 2026, all under CC BY-SA 3.0; Orbverse fixes), packed via `browser_resources.grd`; credits in `third_party/orbverse_filter_lists/README.chromium` |
| `browser/ui/adblock` settings | `chrome/browser/ui/webui/orbverse/adblock` (controller, Mojo handler) + `chrome/browser/resources/orbverse/adblock` (Lit page) |

### Patches (`patches/orbverse/adblock/`)

| Patch | Files | Purpose |
|---|---|---|
| 0001 | `third_party/rust/{bitflags,regex}/v*/BUILD.gn` | bitflags serde feature; regex no longer test-only |
| 0002 | `chrome/browser/BUILD.gn` (`:core`), `chrome/browser/prefs/BUILD.gn`, `chrome/renderer/BUILD.gn`, `chrome/browser/browser_resources.grd` | link the new targets, bundle the lists |
| 0003 | `chrome_content_browser_client.cc`, `chrome_browser_main.cc`, `chrome_browser_interface_binders.cc`, `prefs/browser_prefs.cc` | proxy hook (first in the chain), service lifetime (extra parts), CosmeticResources binder, prefs |
| 0004 | `chrome/renderer/chrome_content_renderer_client.cc` | CosmeticFrameObserver per frame |
| 0005 | `location_bar_view.{h,cc}`, `views/location_bar/BUILD.gn` | shield + count left of the in-bar reload (after omnibox/0001) |
| 0006 | `chrome_content_browser_client_navigation_throttles.cc` | safety-list `$document` throttle (after security/0008) |
| 0007 | `chrome_content_browser_client.cc` (`WillInterceptWebSocket`, `CreateWebSocket`) | WebSocket blocking through `AdblockWebSocketGate`; connects directly when only the blocker intercepted |
| 0008 | `webui_url_constants.{h,cc}`, `chrome_web_ui_configs.cc`, `chrome_browser_interface_binders_webui_parts_desktop.cc`, `chrome/browser/BUILD.gn`, `ui/webui/BUILD.gn`, `resources/BUILD.gn`, `chrome_paks.gni`, `resource_ids.spec` (grit 5480, size 15), `settings/privacy_page/privacy_page.html.ts` | `chrome://adblock` (+ `/rules`) and `chrome://adblock-internals`; "Ad blocker" row on the Privacy page |
| 0009 | `browsing_data/chrome_browsing_data_remover_delegate.cc` | "Delete browsing data" with History (all sites) clears Blocked so far for the range |

0007–0009 sit at the **end** of `patches/series` (after profiles/0002 and security/0013–0020, whose lines they use as context).

### Done

* **A0** vendored crates, bridge, 20 cargo tests (two engines, Standard/Aggressive first-party rule, `$important`, exceptions, user exceptions over default lists, `$redirect`, `$removeparam` result, `$csp`, cosmetic merge, generic selectors, trusted-scriptlet mask, DAT round trip keeps list index, `$document` for safety lists, junk input, bundled-snapshot block/allow set and timings: ~0.1 s build, ~11 ms DAT load, ~2.5 µs per check in release).
* **A1** AdblockService (one engine sequence, background builds, DAT cache keyed by adblock-rust version + list hashes, corrupt DAT deleted and rebuilt, 400 ms cold-start hold with pass-through counter), list updater (HTTPS, no cookies, ETag/Last-Modified, `! Expires:` clamped per list ±15 %, back-off 15 min…6 h, mirror after 2 failures, sanity checks, max 3 parallel, 10 MB cap), catalog of plan 3.1 (regional list for the UI language on), proxying URLLoaderFactory (block with `ERR_BLOCKED_BY_CLIENT` + collapse for images/frames/objects, `$redirect` served locally as a `data:` response, CORS headers), per-tab counts, prefs. `--orbverse-adblock-test-list=<file>` for the smoke test.
* **A2** CosmeticFrameObserver: sync payload at document-element creation, scriptlets in the main world (try-wrapped), specific hide rules as a user-origin sheet (one rule per selector; selectors with `{ } ;` rejected), isolated-world class/id collector polled for generic selectors, hidden counts reported. Signed resources path (format `orbverse-signed-v1\n<base64 sig>\n<json>`, Ed25519 via BoringSSL).
* **A3** Shield (monochrome shield + count, coalesced 4/s, accessible name, hidden while editing) and a **native Views panel** (not WebUI): site switch, counts, Standard | Aggressive per site, Block scripts (Chromium JavaScript setting), Blocked so far (totals, week, top hosts, this page, reset), Something not working?.
* **A4** Settings page `chrome://adblock` (shown as orbverse://adblock; Lit WebUI + Mojo, English only like the rest of v1), linked from Settings → Privacy (row "Ad blocker") and from the panel's "Ad blocker settings" (the panel's stand-in settings view is gone): global switch, Standard | Aggressive, Blocked so far + Reset, list groups (switch + "EasyList, uBlock filters. Updated 2 hours ago" / "Couldn't update. Using the copy from 3 Dec."), each group expands to per-list switches (opt-in lists such as disabled security lists only switch one by one), Regional (picker), Update lists automatically, Update now, allowed sites (= Protections `kAdsAndTrackers` off, or every protection off) with Add / remove / Import / Export (.txt, one host per line), lists by address (HTTPS, max 20, untrusted: no trusted scriptlets), Your rules subpage (`/rules`: one rule per row in Geist Mono with a plain-language description, Add a rule, Import (merges, skips duplicates and `[Adblock Plus …]` headers), Export). Import/export run in the page (file picker / blob download). A private window edits its regular profile, as Settings does. "Delete browsing data" with History clears Blocked so far (0009).
* **A5** `AdblockDocumentThrottle` + `AdblockService::CheckDocument()` for safety lists (now shows the security work's safety interstitial; API unchanged). `chrome://adblock-internals` (engine version, ready, DAT size, resources size, cold-start pass-throughs, paused sites, data folder, per-list state, Update now). "Another blocker is on" line in the panel for uBlock Origin / uBO Lite / AdGuard / AdBlock / Adblock Plus / Ghostery / Privacy Badger, with "Don't show this again" (`ext_notice_shown`). Crash-loop guard: content-script errors (reported once per document over Mojo) and renderer crashes on a page count per host; after 3, cosmetic filtering (scriptlets, CSS, content scripts) pauses there until the next list or resources update; network blocking continues. Lucide `shield` / `shield-off` icons (own `aggregate_vector_icons` target in `chrome/browser/ui/views/orbverse/adblock/icons`).
* **Network, round 2** `$removeparam` is applied: an internal 307 to the cleaned URL (GET/HEAD/OPTIONS, same scheme and host, only for `redirect: follow` fetches and navigations); following it starts the cleaned request on a clone of the next factory. `$csp` is applied to frame and top-level document responses: the header is added and re-parsed through `NetworkService::ParseHeaders()` (as the extensions webRequest proxy does), so the browser enforces it; top-level pages only get the CSP lookup (never waits for a cold engine), never blocking. WebSockets are checked (patch 0007): blocked sockets fail to connect and count on the shield.
* **Procedural cosmetic filters.** adblock-rust's `css-validation` would add `cssparser`, `selectors` and ~12 more crates (with build scripts), none vendored in Chromium 159, so it stays off. Instead the bridge (`rs/src/procedural.rs`, 8 unit tests) splits procedural selectors into adblock-rust's own operator JSON: `:has-text` (`:-abp-contains`, `:contains`), `:matches-attr`, `:matches-css(-before/-after)`, `:matches-path`, `:min-text-length`, `:upward` (`:nth-ancestor`), `:xpath`; `:-abp-has` / `:if` / `:if-not` become native `:has()`; unsupported or nested operators drop the rule. A new isolated-world script applies them and the `:remove()` / `:style()` / `:remove-attr()` / `:remove-class()` actions, re-running throttled on DOM changes. They apply in both modes (uBO only accepts them with a hostname, so they are site fixes, often anti-adblock).
* **Lists** EasyList Cookie is bundled (`bundled = true`; assembled from github.com/easylist/easylist at commit 259a2bb with the uBO template, the same content the download serves) and still downloads from `secure.fanboy.co.nz`.
* **Credits** `chrome://credits` lists adblock-rust (MPL-2.0) and the 7 vendored crates through their `README.chromium` (picked up by `tools/licenses/licenses.py`'s tree scan: every `third_party/rust/<crate>/<epoch>` dir), and EasyList, EasyPrivacy and EasyList Cookie List (CC BY-SA 3.0 text in `third_party/orbverse_filter_lists/LICENSE`). All README files were parsed with the 159 `licenses.py` (`ParseDir`): no errors. The `credits` command never fails the build on metadata errors (only `scan` does); a broken entry would only be dropped silently.
* **Centring spacer** needs no extra patch: omnibox/0001 centres the domain group on the whole bar and clamps it against the trailing decorations, and 0005 makes the shield one of them.
* Shared Protections: uses the security agent's `orbverse::protections` (`kAll` turns everything off, `kAdsAndTrackers` is the shield switch, `kSafetyLists` keeps safety lists on when ads are allowed). Catalog `security` flag marks uBO badware, resource abuse and URLhaus.

### Companion repo (`orbverse-adblock-resources`, plan 3.4 / 6.3)

[github.com/Nishanth-GitH/orbverse-adblock-resources](https://github.com/Nishanth-GitH/orbverse-adblock-resources), public (it must stay public: the browser downloads anonymously).

* `scripts/build_resources.py` builds adblock-rust's `resources.json` from uBlock Origin (GPLv3; all scriptlets from `src/js/resources/` as function-style resources with `fn/javascript` helpers, `requiresTrust` → `permission: 1`; redirect resources as adblock-rust's assembler does), Brave adblock-resources (MPL-2.0; minus `brave-*` and names uBO has) and an Orbverse fixes slot (`orbverse/`, overrides by name). Upstreams are pinned by tag and commit in `upstreams.json`. First build (uBO 1.78.2, Brave f86113b): 260 resources, 3.5 MB.
* `validate/` loads the bundle with adblock-rust 0.14.0 (same as the browser): every scriptlet resolves with its dependencies, `trusted-*` refused for untrusted lists, redirects work.
* `scripts/sign_bundle.py` writes `orbverse-signed-v1\n<base64 sig>\n<payload>` (signature over the payload bytes, as `StoreSignedResources()` checks). The private key is read only from the Actions secret `ORBVERSE_RESOURCES_SIGNING_KEY`.
* Workflow: every 6 h (moves pins to the newest stable uBO tag / Brave head and commits them, so every upstream change is a commit), on push, and manual dispatch with an optional uBO tag (quick-fix path). Builds, validates, signs, verifies, publishes to the `dist` branch only when the bundle changed, then checks the anonymous download. Without the key it builds and validates and publishes nothing.
* URL: `https://raw.githubusercontent.com/Nishanth-GitH/orbverse-adblock-resources/dist/resources.signed` (jsDelivr `cdn.jsdelivr.net/gh/Nishanth-GitH/orbverse-adblock-resources@dist/resources.signed` as a possible mirror; not wired).
* Not done there yet: signed `list_catalog.json` and Orbverse unbreak list (plan 3.4 second bullet), parse check of every catalog list (6.3), mirroring the adblock-rust crate source for MPL (8).

### Defaults (owner can change; see 11)

On by default, Standard, on in private windows (nothing counted), only CC BY-SA lists bundled, regional list on for the UI language (`IsOnByDefault()` in `filter_list_catalog.cc`; one line to turn off), name "Ad blocker". uBO's own lists are marked trusted (they need `trusted-*` scriptlets for YouTube), as uBO itself does.

### Not done / needs follow-up

1. **Signing key** (companion repo done, see "Companion repo" above): `kResourcesUrl` in `adblock_list_updater.cc` points at the published bundle, but `kResourcesPublicKey` is still all zero because the signing key does not exist yet (this session could not store an Actions secret), so scriptlets and `$redirect` resources are not downloaded yet (network + cosmetic blocking work). Owner: generate the key on your own computer, store it as the secret, commit the public key, then paste `python3 scripts/sign_bundle.py cpp-key` into `kResourcesPublicKey` (steps in the companion repo's README, "Set up or rotate the key"). The Orbverse fixes *list* still has no download URL (bundled copy only).
2. **CNAME uncloaking: done in round 3** (see "Round 3" below).
3. URLhaus stays on: the list's README (gitlab.com/malware-filter/urlhaus-filter, "License") says list CC0 + MIT, URLhaus data CC0. Its build now downloads the URLhaus export with an abuse.ch API key; abuse.ch's own terms page was not reachable from here, so re-check that commercial use is allowed before each release (security agent's note in the catalog says the same). No bundled URLhaus copy and no prebuilt `default.dat` (built on first run in ~0.1–1 s in the background).
4. Per-list rule counts in Settings beyond the internals page; MPL source mirror of adblock-rust in the companion repo (plan 8; credits link to crates.io for now). (Welcome-page row: done in round 3.)
5. Panel row icons from the design. (Shield motion: done in round 3.)
6. Debug-info engines are larger (~10 MB DAT for EasyList + EasyPrivacy); measure memory in the first build. The extra bundled EasyList Cookie (1.2 MB text, brotli) adds one resource to `browser_resources.grd` (its grit range starts at 2200 and structures at 2220; confirm in the first build that the include ids still fit).

## Round 3 (2026-12-28): CNAME uncloaking, Welcome row, shield motion

Not compiled yet (as the rounds before). All three are `src-overlay` only, no new patch. `scripts/check_patches.py` and the script tests pass.

### CNAME uncloaking (plan A5, "Not done" 2)

Some trackers hide behind a first-party subdomain (`metrics.example.com` is a CNAME of `example.tracker.net`), so `||tracker.net^` never sees them.

* `chrome/browser/orbverse/adblock/adblock_cname_resolver.{h,cc}` (new): per-profile memory (Profile user data, so a private window has its own and it ends with the private session) of the CNAME chain of first-party subdomains, LRU 512 hosts, 30 min per answer (also "no CNAME"), 5 min after a failed lookup, at most 8 lookups at once, at most 4 aliases per host.
* `AdblockProxyingURLLoaderFactory` adds the known aliases to the request (`RequestInfo::cname_aliases`) only for requests that are first-party to the page, on a subdomain other than the page's host, not an IP literal, on a site where ads are blocked. `EnginePair::Check()` checks each alias as a third-party request with the alias in the URL, but only when the visible request matched nothing (no block, no exception, no `$redirect`/`$removeparam`); only a plain block is taken from an alias (as uBO does), and the result says `cname = true`. Aliases on the host's own site are ignored (uBO's `cnameIgnore1stParty`).
* **Cost (performance neutral by design):** a request never waits for DNS. When a host's chain is unknown the request goes ahead and a lookup starts next to it: `network::SimpleHostResolver` on the profile's own `NetworkContext::ResolveHost`, with the URL's scheme/host/port (`HostResolverHost::NewSchemeHostPort`) and the frame's `NetworkAnonymizationKey` (request isolation info, else `RenderFrameHost::GetIsolationInfoForSubresources()`, else the page's site), i.e. the same key as the request's own resolution, so the resolver answers from its host cache or joins the request's in-flight DNS job: normally no extra DNS query, and Secure DNS applies as for every lookup of the profile. Frames in other storage partitions (`<webview>`, isolated apps) are skipped (their lookup could not share the job). A known chain costs one extra engine check per alias (~2.5 µs each) in the same engine task. One IPC per new first-party subdomain per 30 min.
* **Limits:** the first request to a cloaked host is not uncloaked (later ones are, also on the next pages); chains are only known when the resolver saw the CNAME records (the built-in DNS client, which Secure DNS uses; the Windows system resolver path only reports the canonical name). If the `ResolveHost` job key ever differs from the request's (a resolver change), the lookup costs one extra DNS query per new subdomain per 30 min, still never on the request's critical path.
* Kill switch: `--disable-features=OrbverseAdblockCnameUncloaking`.

### Welcome page row (plan 4.1)

`chrome://welcome` "Make it yours" gets "Block ads and trackers" with a switch (already on) and "Pages load faster. Change it any time in Settings, Privacy." It writes the global switch (local state `orbverse.adblock.enabled`, the same pref as Settings › Privacy › Ad blocker; `AdblockService` applies it at once). The section is now always shown; the Default browser row alone hides when Orbverse cannot be the default. chrome.send (`getAdblockEnabled` / `setAdblockEnabled` in `WelcomeHandler`), as the rest of that page; strings in `orbverse_default_browser_strings.grdp` next to the other Welcome strings.

### Shield motion (plan 4.9, DESIGN 9 D5)

`AdblockShieldView`: the shield fades in (150 ms, ease-out) on the first block of a page; a count change fades the new number up from 35 % (120 ms, the "tick"); site on/off cross-fades the icon (160 ms). Opacity runs on a temporary layer (`views::AnimationBuilder`), dropped again at rest (posted after the end, only if the animator is idle). Nothing animates when the tab or page changes (`Refresh(animate=false)` from `Update()`), and nothing at all when `gfx::Animation::ShouldRenderRichAnimation()` is false (Windows "Show animations" off = reduced motion). Count updates stay coalesced to 4 per second, so the tick runs at most 4 times a second.

### Compile risks (check first if the CI compile fails)

* `adblock_cname_resolver.cc`: `network::SimpleHostResolver::Create(NetworkContextFactory)` and its callback `(int, const net::ResolveErrorInfo&, const net::AddressList&, const net::HostResolverEndpointResults&)`; `network::mojom::ResolveHostParameters::source` is typemapped to `net::HostResolverSource`; `network::mojom::HostResolverHost::NewSchemeHostPort(url::SchemeHostPort)`; `net::AddressList::dns_aliases()`; `base::LRUCache` (`Get`/`Put`/`Erase`/`end`); `BASE_FEATURE(name, state)` two-argument form (as link_preview). All read at 159.0.8154.112.
* `adblock_proxying_url_loader_factory.cc`: `RenderFrameHost::GetIsolationInfoForSubresources()`, `GetStoragePartition()`, `net::NetworkAnonymizationKey::CreateSameSite(net::SchemefulSite)`, `IsolationInfo::IsEmpty()`.
* `adblock_types.h` gained `CnameAlias` / `RequestInfo::cname_aliases` / `CheckResult::cname`; `engine_pair.cc` uses `MatchResult::exception` (already in the cxx bridge).
* `adblock_shield_view.cc`: `views::AnimationBuilder().SetPreemptionStrategy(...).OnEnded(...).Once().SetDuration(...).SetOpacity(View*, float, Tween)`, `ui::LayerAnimator::is_animating()`, `LabelButton::image_container_view()` / `label()`.
* Welcome: `//components/orbverse_adblock/core` added to the welcome target (pref names only).

## Round 4 (2026-12-30): first real build — YouTube ads, shield crash

Owner report on the first Windows build: clicking the shield closed Orbverse; on youtube.com a pre-roll ad played ("Sponsored · 1 of 2"), sponsored cards showed in the sidebar and the home feed, the shield stayed at 1. Settings showed every list "Updated 20 minutes ago" (downloads and network blocking work). Diagnosed statically (no Windows build here); engine behaviour reproduced on Linux with the vendored adblock-rust 0.14, the live uBO / EasyList lists and the published `resources.signed`.

### Causes and fixes

| # | Finding | Status | Fix |
|---|---|---|---|
| 1 | Shield panel: the count columns used `views::Label(CONTEXT_DIALOG_TITLE, STYLE_EMPHASIZED)`. `ChromeTypographyProvider::StyleAllowedForContext()` allows `STYLE_EMPHASIZED` only with `CONTEXT_LABEL` / `CONTEXT_DIALOG_BODY_TEXT(_SMALL)` outside ChromeOS and `TypographyProvider::AssertContextAndStyleAreValid()` `CHECK`s it (fatal in release). | **Confirmed** (read in 159 sources) | `STYLE_PRIMARY` with the title context. No other Orbverse label uses a forbidden pair. |
| 2 | uBO's `filters.txt` pulls most of "uBlock filters" in with `!#include` (filters-general, filters-2020…2027, ubo-link-shorteners). adblock-rust ignores `!#include`; the catalog only had 2024 and 2025. | **Confirmed** | 8 catalog entries (`ubo-filters-general`, `-2020`…`-2023`, `-2026`, `-2027` (header only until 1 Jan, no floor), `ubo-link-shorteners`), on in both modes, trusted like the other uBO lists. `privacy.txt`'s include (resource-abuse) was already a list. |
| 3 | uBO lists use `!#if` / `!#else` / `!#endif` (≈700 directives: `cap_html_filtering`, `ext_ubol`, `env_firefox`, `env_safari`, `env_mobile`, …). adblock-rust 0.14 treats them as comments, so **both branches** loaded: uBO Lite (`ext_ubol`), Safari, Firefox and mobile rules plus the HTML-filtering variants next to their scriptlet fallbacks (several on YouTube). | **Confirmed** | `rs/src/preprocess.rs` (our code): evaluates the conditions for Orbverse (`env_chromium`, `cap_user_stylesheet`, `ext_ublock` true; everything else false, as uBO does for unknown tokens) before the list reaches adblock-rust. 3 unit tests + an engine test. |
| 4 | uBO's function-style scriptlets read `scriptletGlobals` (`safeSelf()`, `prevent-xhr`), which uBO declares around injected code. adblock-rust leaves it to the embedder; Orbverse never declared it, so the first scriptlet on every page threw a `ReferenceError` (later ones survived only because `safeSelf` caches before the throw). | **Confirmed** (ran the injected script in node) | `cosmetic_engines()` prefixes `const scriptletGlobals = {};` whenever there is a script (`SCRIPTLET_PRELUDE`). Test. |
| 5 | Standard mode dropped every `:has()` hide rule from the default lists. EasyList and uBO write most "Sponsored" card rules with `:has()` (YouTube feed/search/sidebar included); uBO and Brave apply them in their default modes. youtube.com was forced to Aggressive so this did not hit YouTube, but it hit every other site in Standard. | **Confirmed** (behaviour gap) | `:has()` rules apply in both modes; the mode only changes first-party network blocking (as Brave). |
| 6 | First list/resources check ran 60 s after start, then a 10 s rebuild debounce: on first run, ~70 s with only the bundled EasyList / EasyPrivacy and **no scriptlets** (resources are never bundled). | **Confirmed** (timing) | First check after 3 s when an enabled list or the resources were never downloaded (`AdblockListUpdater::HasNeverFetched()`), else 60 s as before. |
| 7 | Crash-loop guard: a content-script error (one bad procedural rule, the collector) counted like a renderer crash; after 3 on a host, **all** cosmetic filtering, scriptlets included, stopped there until the next list update (12 h+). | **Plausible** contributor | Content-script errors now only switch off the isolated-world scripts (procedural filters, generic collector) on that host (`RecordContentScriptFailure` / `IsContentScriptSuspended`); scriptlets and specific hide rules keep running. Renderer crashes still stop everything. |
| 8 | No Orbverse-owned YouTube rules: everything depended on uBO lists arriving. | Improvement | `orbverse_unbreak.txt` (bundled, our own rules, trusted): `set-constant` on `ytInitialPlayerResponse.{adPlacements,adSlots,playerAds}` and `playerResponse.adPlacements`, `json-prune-fetch-response` / `json-prune-xhr-response` for `/player` and `/get_watch`, blocks for `/api/stats/ads`, `/pagead/`, `/get_midroll_`, and hide rules for `ytd-ad-slot-renderer`, `ytd-in-feed-ad-layout-renderer`, the sidebar companion (`ytd-player-legacy-desktop-watch-ads-renderer`), banner/masthead ads and the ads engagement panel. Scriptlets still need the signed resources. Tested against adblock-rust 0.14. |

Checked and fine: `resources.signed` on the `dist` branch verifies with the compiled-in key (`IC/ODUz…hmNQ=`), parses as 260 adblock-rust resources, and with the live uBO lists yields `setConstant`, `jsonPruneFetchResponse`, `jsonPruneXhrResponse`, `trustedReplaceFetchResponse`, `trustedReplaceXhrResponse`, `trustedEditInboundObject`, `replaceNodeText`, … for `www.youtube.com/watch` (88 KB, valid JS). Resources are re-applied after every engine (de)serialization. uBO list URLs (raw.githubusercontent.com/uBlockOrigin/uAssets/master/filters/…) all answer 200. With every default list (live copies) no core YouTube request is blocked in either mode (`/s/desktop`, `/s/player`, `/youtubei/v1/{player,next,browse}`, `i.ytimg.com`, `yt3.ggpht.com`, `googlevideo` POST); new regression test with the bundled lists. GPL lists stay download-only.

### Not found statically (owner: check in the next build)

* **Page side.** If YouTube sponsored cards still show after this round, the renderer path is the suspect: `CosmeticFrameObserver::DidCreateDocumentElement()` makes a sync `GetForUrl` through the frame's `BrowserInterfaceBroker`. For a new document that broker is only bound in the browser at `DidCommitNavigation` (render_frame_host_impl.cc), and Brave fetches its cosmetic resources from `ReadyToCommitNavigation` instead. A move to a frame-associated interface (ordered with the commit IPC) is the next step if the checks below show `enabled` payloads are not arriving.
* "YouTube does not open in Standard": no list rule reproduces it (youtube.com is always checked as Aggressive whatever the mode); the both-branch `!#if` loading (3) is the most likely culprit and is fixed. Re-test after this round.

### How to check in a build

* `chrome://adblock-internals` (shown as orbverse://adblock-internals): "Resources size" must be ~3.5 MB (scriptlets loaded), "Engine ready" yes, per-list state for all `ubo-*` lists including the new ones.
* On youtube.com, DevTools console (top frame, main world): `typeof ytInitialPlayerResponse?.adPlacements` should be `"undefined"` and no `scriptletGlobals is not defined` errors.
* Settings → Privacy → Ad blocker: "Ads" group lists the new uBlock filters parts.

### Compile risks

* `adblock_list_updater.{h,cc}`: new `HasNeverFetched()` (const; uses `IsResourcesDownloadConfigured`, `kResourcesStateKey`, `FindCatalogEntry`, `AdblockService::EnabledListIds() const`).
* `adblock_service.{h,cc}`: new `RecordContentScriptFailure` / `IsContentScriptSuspended`, a second failure map, helpers in a second anonymous namespace (`kMaxCosmeticFailures` from the first).
* `cosmetic_resources_host.cc`: the reply lambda binds an extra `bool`.
* `rs/BUILD.gn`: `src/preprocess.rs` added to `sources`.

## Round 5 (2026-12-30): cosmetic resources over a frame-associated interface

Follow-up to the "page side" suspect of round 4. `CosmeticFrameObserver` asked for a document's cosmetic payload (hide rules, procedural rules, scriptlets) with a sync `GetForUrl` over the frame's `BrowserInterfaceBroker` when the document element is created. For a new document the browser binds that broker only in `RenderFrameHostImpl::DidCommitNavigation` (render_frame_host_impl.cc, 159), so the call depended on a pipe the browser had not attached yet.

* **Browser**: `CosmeticResourcesHost::BindAssociated()`, registered as a channel-associated interface of the RenderFrameHost in `ChromeContentBrowserClient::RegisterAssociatedInterfaceBindersForRenderFrameHost` (`chrome_content_browser_client_receiver_bindings.cc`, new patch `adblock/0010`, last adblock patch in `patches/series`). Self-owned associated receiver; it ends with the frame's route. The broker binder (0003) stays registered but is unused.
* **Renderer**: `mojo::AssociatedRemote` from `RenderFrame::GetRemoteAssociatedInterfaces()`. The sync call travels on the frame's channel, after the commit IPC, so it is answered for every document, before page scripts run; scriptlets still go to the main world with `WebLocalFrame::ExecuteScript()` (not subject to page CSP or Trusted Types; it is not a script element).
* **about:blank / about:srcdoc children** of an http(s) page (ads are often written into them) now get the parent document's rules (`RulesUrl()`); the browser still only answers for http(s) URLs. A frame whose parent is in another process gets nothing (as before).
* Fallback unchanged: no answer, a disabled payload or no scriptlets means nothing is injected.

APIs checked at 159.0.8154.112: `ContentBrowserClient::RegisterAssociatedInterfaceBindersForRenderFrameHost(RenderFrameHost&, blink::AssociatedInterfaceRegistry&)`, `AssociatedInterfaceRegistry::AddInterface<T>(RepeatingCallback<void(PendingAssociatedReceiver<T>)>)`, `AssociatedInterfaceProvider::GetInterface(AssociatedRemote<T>*)`, `RenderFrame::GetRemoteAssociatedInterfaces()`, `mojo::MakeSelfOwnedAssociatedReceiver`, `AssociatedRemote::is_connected()`, `WebFrame::Parent()` / `IsWebLocalFrame()` / `ToWebLocalFrame()`, `GURL::IsAboutBlank()` / `IsAboutSrcdoc()`.

Compile risks: the new includes in `chrome_content_browser_client_receiver_bindings.cc` (`// nogncheck`, same target as `chrome_content_browser_client.cc`, which already includes adblock headers); `//third_party/blink/public/common` added to the renderer target's deps; `RulesUrl() const` calls `render_frame()` (const in 159).
