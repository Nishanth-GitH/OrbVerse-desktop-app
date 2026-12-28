# Protected video (Widevine) in Orbverse

Status: implemented on branch for review, **not compiled yet** (needs a CI
build). Owner decision 2026-12-28: on by default ("works instantly"); the
user can turn it off in Settings.

Markers: [V] verified against Chromium 159.0.8154.112 / ungoogled-chromium
159.0.8154.112-1 sources or a page fetched while writing this; [U] not
verified (no build yet, or the page could not be reached).

## 1. What it does

Streaming sites (Netflix, Prime Video, Disney+ Hotstar, Spotify, Apple TV+,
YouTube films, ...) encrypt their video with DRM. Chromium plays it through
the **Widevine CDM** (Content Decryption Module), a closed-source library
owned by Google. Chromium never contains the CDM; Google Chrome downloads and
updates it with the **component updater** [V
`chrome/browser/component_updater/widevine_cdm_component_installer.cc`].

ungoogled-chromium builds with `enable_widevine=true` [V `flags.gn`], so all
the code to load the CDM is there, but it never gets the CDM because:

1. `block-requests.patch` returns at the top of
   `UpdateCheckerImpl::CheckForUpdates()` for every update check, without
   calling the callback [V];
2. domain substitution rewrites `update.googleapis.com` in
   `components/component_updater/component_updater_url_constants.cc` to
   `update.9oo91eapis.qjz9zk` [V `domain_regex.list`,
   `domain_substitution.list`], and `block-trk-and-subdomains.patch` blocks
   every `*.qjz9zk` host [V].

Orbverse re-opens exactly one path: the Widevine component.

## 2. How it is built

| Piece | Where |
|---|---|
| Allowlist + update URL (one reviewed header) | `src-overlay/components/update_client/orbverse_update_allowlist.h` |
| Update gate, scheduler filter, endpoint, privacy trims | `patches/orbverse/media/0001-component-updater-widevine-only.patch` |
| Registration while the setting is on, pref | `patches/orbverse/media/0002-widevine-registration-pref.patch`, `src-overlay/chrome/browser/orbverse/media/` |
| Settings switch | `patches/orbverse/media/0003-protected-content-setting.patch`, `src-overlay/chrome/app/orbverse_media_strings.grdp` |
| GN args | `flags.orbverse.gn` (Widevine section) |
| Offline tests | `scripts/test_widevine.py` |

### 2.1 GN args

Nothing new is needed to compile the CDM support; it is already on [V]:

| Arg | Value | Set by |
|---|---|---|
| `enable_widevine` | `true` | `ungoogled-chromium/flags.gn` |
| `proprietary_codecs` | `true` | `ungoogled-chromium-windows/flags.windows.gn` |
| `ffmpeg_branding` | `"Chrome"` (H.264, AAC) | `ungoogled-chromium-windows/flags.windows.gn` |
| `enable_library_cdms` | default `true` (`toolkit_views`) | `media/media_options.gni` |
| `enable_widevine_cdm_component` | computed `true` on Windows (not an arg) | `third_party/widevine/cdm/widevine.gni` |
| `bundle_widevine_cdm` | `false` (pinned; default is false without Chrome branding) | `flags.orbverse.gn` |
| `enable_cdm_host_verification` | `false` (pinned; = VMP signing, section 5) | `flags.orbverse.gn` |

`flags.orbverse.gn` repeats none of the upstream args (`scripts/test_widevine.py`
checks this); both pinned args are `declare_args()` in 159, so
`gn gen --fail-on-unused-args` accepts them.

### 2.2 The update path, and only that path

* `update_checker.cc`: ungoogled's unconditional `return;` becomes "return
  unless every component in this check is on the Orbverse allowlist". The
  allowlist has one entry, `oimompecagnajdejgnnjijobebaeigek` (the CRX id of
  `kWidevineSha2Hash`; the test recomputes it from the hash). Any other check
  keeps ungoogled's behaviour exactly (no request). That also covers the
  extension updater, which has its own update client.
* `component_updater_service.cc`: the 5-hourly scheduled check sends only
  allowlisted ids; an on-demand update of any other component (e.g. the
  "Check for update" button on `chrome://components`) answers
  `UPDATE_DISABLED` at once. Without this, the first blocked check would
  never complete and every later check (Widevine included) would wait behind
  it forever: update tasks run one at a time [V `update_client.cc`
  `RunOrEnqueueTask`].
* `chrome_component_updater_configurator.cc` (the component updater's own
  configurator, not used by extensions):
  * `UpdateUrl()` returns `https://update.googleapis.com/service/update2/json`
    from the allowlist header; no plain-HTTP fallback;
    `--component-updater=url-source=` is no longer honoured;
  * `PingUrl()` is empty: no install / update event pings;
  * `EnabledBackgroundDownloader()` is false: downloads go through Chromium's
    network stack (Secure DNS, proxy), never BITS or Windows Delivery
    Optimization (peer to peer);
  * no Google Update state (`UpdaterState`) and no "managed device"
    attribute in requests.
* Everything else in the request is the standard update protocol (CUP-signed
  JSON): Orbverse's Chromium version, channel (empty), OS and architecture,
  UI language, the Widevine component's installed version, and the
  protocol's per-component day counters (date of last check / last active
  day, install date in days, cohort) and random per-request / per-session
  ids [U exact field list: read a request in `chrome://net-export` on the
  first build].
* Download URLs come from Google's response (`dl.google.com`,
  `*.gvt1.com` [U exact hosts]); they are compiled nowhere, so domain
  substitution does not touch them. The CRX is signature-checked against
  `kWidevineSha2Hash` before install [V `component_installer.cc`].

### 2.3 Domain substitution

Domain substitution only rewrites files listed in `domain_substitution.list`
[V `build.py`: `domain_substitution.apply_substitution(domain_regex.list,
ungoogled-chromium-windows/domain_substitution.list, ...)`]. The URL lives in
a **new** file, `components/update_client/orbverse_update_allowlist.h`, which
no upstream list can contain. No regex tricks or split strings.
`scripts/test_widevine.py` fails if:

* that file appears in either `domain_substitution.list` (after a rebase);
* the URL appears in any other `src-overlay/` file;
* the allowlist grows beyond the Widevine id or the URL changes;
* (and it proves the regexes *would* rewrite the URL, so the exemption is
  real).

The patched upstream files that are in the list
(`settings_localized_strings_provider.cc`, `generated_resources.grd`) get no
domains from Orbverse.

### 2.4 Setting and registration

* Local State pref `orbverse.media.widevine_enabled`, bool, default **true**
  (`widevine_prefs.cc`).
* Upstream's unconditional `RegisterWidevineCdmComponent(cus)` in
  `RegisterComponentsForUpdate()` is removed. `WidevineComponentManager`
  (owned by `WidevineMainExtraParts`, created in `PostBrowserStart()`,
  destroyed in `PostMainMessageLoopRun()` before Local State) follows the
  pref:
  * **on**: registers the component; when it is registered and no CDM is
    installed yet (version `0.0.0.0`), starts a foreground on-demand update
    at once (`MaybeThrottle`, at most once per 30 min), so a fresh install
    can play protected video seconds after the first start instead of
    waiting for the scheduler's first check (1 minute) [U real timing].
  * **off**: unregisters the component: no more requests; the component
    installer deletes the downloaded versions [V
    `ComponentInstaller::UninstallOnTaskRunner`]. A CDM already registered
    with `CdmRegistry` stays usable until restart (Chromium has no API to
    unload it); the switch text says so. At the next start nothing is
    registered, so the CDM is never loaded. On Windows the CDM is only ever
    registered by the component installer (no hint file, no bundled copy) [V
    `chrome/common/media/cdm_registration.cc`].
  * `--disable-component-update` disables it, as for every component.
* Settings > Privacy and security > Site settings > Protected content: new
  switch at the top, **"Play protected video (Netflix, Prime Video…)"**,
  sub-label "Downloads Widevine from Google and keeps it up to date. Turn off
  to stop contacting Google for it and remove it; video already playing keeps
  working until you restart Orbverse." Uses the standard
  `settings-toggle-button` (same look as every Orbverse switch). Chromium's
  own "Sites can play protected content" / "Don't allow" choice on the same
  page stays: it is the per-profile EME switch
  (`webkit.webprefs.encrypted_media_enabled`) and still works with the CDM
  installed. On Windows the page also shows "protected content identifiers"
  (Chromium default).
* `chrome://components` lists "Widevine Content Decryption Module" with its
  version; its "Check for update" works. Other components show but never
  update (as before).

## 3. Windows / MSIX notes

| Topic | Behaviour |
|---|---|
| Where the CDM lives | `<User Data>\WidevineCdm\<version>\_platform_specific\win_x64\widevinecdm.dll` [V `GetRelativeInstallDir`]. In the Store package `<User Data>` is virtualised to `%LOCALAPPDATA%\Packages\<PackageFamilyName>\LocalCache\Local\Orbverse\User Data` (docs/PACKAGING.md 4.3) [U path]. Deleted with the app. |
| Download | In-process network fetch (no BITS / Delivery Optimization, both of which run outside the package's virtualised view). Roughly 10–20 MB [U]. CRX cache: `<User Data>\component_crx_cache`. |
| CDM process | The CDM runs in Chromium's sandboxed CDM utility process (utility sub-type `media.mojom.CdmServiceBroker` [U]), which inherits the package identity, so it sees the same virtualised path [U: test in MSIX]. Check `chrome://sandbox` while a Netflix tab plays. |
| Store signing | The Store signs the package (`AppxSignature.p7x`), not the files inside, so VMP `.sig` files (section 5) would stay valid [U]. |
| Package size | Unchanged: the CDM is never bundled. |
| Hardware DRM (Widevine L1 via Media Foundation, `kHardwareSecureDecryption`) | Not enabled or tested; needs Google's VMP + provisioning in practice [U]. Orbverse gets software (L3) Widevine. |
| PlayReady | Not part of this work. |

## 4. What works without a licence, and what needs one

Honest summary: **downloading the CDM works for any Chromium build; whether
a given site plays, and at what quality, is decided by Google's licence
server and the site.**

| Without Widevine licence / VMP (what Orbverse ships today) | With Google licence + VMP-signed builds |
|---|---|
| CDM downloads and loads; EME works; `chrome://components` shows it. | Same. |
| Sites that accept unverified (non-VMP) clients play, usually capped at SD/720p: many smaller services, some music services, demo players such as Shaka Player / bitmovin test streams [U per site]. | Sites that require VMP accept the browser. HD up to what software Widevine (L3) allows (Netflix: typically 720p on Windows browsers without hardware DRM, 1080p only in Edge/Chrome with VMP [U]). |
| Netflix, Prime Video, Disney+ Hotstar, Hulu, Max and similar **may refuse to play or degrade** (error such as Netflix M7701-1003 / "browser not supported"), because their licence servers require a VMP-verified browser on Windows and macOS [U per site; public reports say VMP is required]. Linux clients are exempt from VMP. | Expected to play like in Vivaldi / Brave / Opera, which hold licences [U]. |
| **Legal:** Google's CDM licence text says "You may not use, modify, sell, or otherwise distribute the Software without a separate license agreement with Google" [V `third_party/widevine/LICENSE`]. Orbverse does not redistribute the binary (the user's browser downloads it from Google, as Chromium-based browsers such as ungoogled-chromium users do manually), but shipping a **commercial** browser that fetches it automatically without an agreement is a licence risk. Get the agreement before relying on it in the Store listing. | Covered by the agreement. |

## 5. Owner steps to get a Widevine licence and VMP

The public pages could not be fetched from the build environment
(`www.widevine.com`, `developers.google.com` and
`chromium.googlesource.com` were not reachable); the steps below are from
the Chromium licence file [V] and the castLabs EVS documentation [V], the
rest is [U] and must be checked.

1. **Contact Widevine.** `third_party/widevine/LICENSE`: "If you are
   interested in licensing the Software, please contact www.widevine.com"
   [V]. `third_party/widevine/README.chromium`: "If you are interested in
   integrating Widevine CDM into your product, please visit
   https://www.widevine.com." [V]. The site has a contact / partner form
   (<https://www.widevine.com/contact>) [U]. Describe Orbverse as a
   Chromium-based desktop browser for Windows (Microsoft Store), say you use
   the component-updated CDM (no bundling) and ask for (a) a CDM licence for
   a third-party browser and (b) VMP (Verified Media Path) host signing.
   Expect an NDA, a licence agreement and a review; Google decides case by
   case [U].
2. **Alternative: castLabs.** castLabs is a Widevine partner. Its free EVS
   service signs only apps built on castLabs' "Electron for Content
   Security" [V], so it is **not** usable for Orbverse as is. But "As part of
   the Widevine 3PL program Castlabs also offers commercial VMP
   certification of custom Chromium/Electron adaptations", which "involves
   an audit of the application and the relevant code to make sure it adheres
   to the requirements of VMP"; contact `3pl@castlabs.com` [V
   <https://github.com/castlabs/electron-releases/wiki/EVS>]. Paid [U price].
3. **What VMP signing needs in CI** (after an agreement):
   * Chromium's build has the hooks: `enable_cdm_host_verification` (GN arg)
     turns on `enable_widevine_cdm_host_verification`, which runs
     `widevine_sign_file()` → `//third_party/widevine/scripts/signature_generator.py`
     to write `.sig` files next to the signed binaries [V
     `third_party/widevine/cdm/widevine.gni`]. That script is **not** in
     public Chromium (`README.chromium` points at a
     `chrome-internal.googlesource.com` repo; fetching it at 159 returns
     404) [V], and it needs Google's private signing certificate. So
     `enable_cdm_host_verification=true` cannot build until Google (or
     castLabs) provides the tooling + certificate; with
     `is_official_build=true` a missing certificate fails the build
     (`ignore_missing_widevine_signing_cert` defaults to
     `!is_official_build`) [V].
   * On Windows, `chrome.exe` and `chrome.dll` need `.sig` files [U exact
     list; on macOS the framework is signed, V `chrome/BUILD.gn`]. They must
     be shipped in the portable zip, installer and MSIX (add to
     `FILES.cfg` / packaging) [U].
   * Store the certificate / castLabs credentials as GitHub Actions secrets;
     sign in the final relay stage before `package.py`; never commit them.
   * VMP signatures are tied to the exact binary: every release must be
     re-signed (the relay already rebuilds per release).
4. **Then:** set `enable_cdm_host_verification = true` in `flags.orbverse.gn`,
   add the signing step, test Netflix / Prime Video / Hotstar HD, and only
   then advertise them in the Store listing.

## 6. Privacy note (Store listing, privacy policy)

Text to add to the privacy policy and the Store description (docs/PACKAGING.md
section 5 step 5 lists what contacts servers):

> **Protected video (Widevine).** So that streaming services such as Netflix
> and Prime Video can play, Orbverse downloads Google's Widevine module from
> Google's update servers (update.googleapis.com) when you first start it and
> checks for updates about every 5 hours. The request contains Orbverse's
> version, your operating system and architecture, your language and the
> installed Widevine version, plus day counters the update protocol uses. It
> contains no account and no browsing history. Google sees your IP address, as with any connection.
> You can turn this off in Settings > Privacy and security > Site settings >
> Protected content > "Play protected video"; Orbverse then stops contacting
> Google for it and removes the module. Websites that use protected video
> also talk to their own licence servers while you watch.

Also update the PLAN / SECURITY-SPEED-PLAN statements that Orbverse has "no
Widevine" and that "the component updater is dead": it is dead for every
component except Widevine.

## 7. Test plan (first CI build)

1. `gn gen` passes (`--fail-on-unused-args`), build links.
2. Fresh profile: within a minute `chrome://components` shows Widevine with a
   version; `<User Data>\WidevineCdm\` exists. Net-export: only
   `update.googleapis.com` + the download host; no other component checks.
3. <https://bitmovin.com/demos/drm> or the Shaka Player demo (Widevine
   stream) plays [U URLs].
4. Netflix / Prime Video / Hotstar / Spotify: record result and resolution
   (`Ctrl+Shift+Alt+D` on Netflix) — expected to fail or be SD-capped
   without VMP (section 4).
5. Switch off: Widevine disappears from `chrome://components` after a
   reload, folder deleted (or after restart if in use), no further requests;
   after restart EME `requestMediaKeySystemAccess('com.widevine.alpha')`
   rejects. Switch on: downloads again at once.
6. MSIX install: repeat 2–5; `chrome://sandbox` shows the CDM process
   sandboxed.
