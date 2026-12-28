# Orbverse — Security, Privacy and Speed master plan

> Status: planning document v1 (2026-12-27). Research and planning only; no patch in this document exists yet.
> Base: ungoogled-chromium `159.0.8154.112-1` on Chromium `159.0.8154.112`, Windows 10/11 x64, Microsoft Store (MSIX), built on free GitHub Actions runners (relay, ~1.5–3 days per full build). No accounts, no backend, local-first, ₹0 budget.
> Companion plans: `docs/PLAN.md` (decision log D1–D12), `docs/BUILD.md`, `docs/M1-IMPLEMENTATION.md`, `docs/DESIGN.md`, `docs/WORKSPACES-PROFILES-PLAN.md`, **`docs/ADBLOCK-PLAN.md`** (being written by another agent: adblock engine, filter lists, list updates, per-site shields UI for ads/trackers) and **`docs/SPEED-PLAN.md`** (being written by another agent: build optimisation, tab sleeping, startup, preloading, benchmarks in depth). This document goes deep on security and privacy, keeps speed to a summary (§20), and analyses the speed cost of every security feature.
>
> Notation: **[V]** = verified during this planning against the real source (the pinned `ungoogled-chromium/` and `ungoogled-chromium-windows/` trees in this repo, or Chromium files fetched at tag `159.0.8154.112` from the `github.com/chromium/chromium` mirror, or the named upstream repo). **[U]** = unverified; must be checked in the first milestone that touches it. Web pages outside GitHub (Microsoft, HIBP, abuse.ch, Brave blog, etc.) could not be fetched from this session, so every claim about their current text or terms is **[U]** until a human reads the page.
> Chromium source links below use `https://github.com/chromium/chromium/blob/159.0.8154.112/<path>`; written as `cr:<path>` for short.

---

## Contents

0. Critical findings (read first)
1. Executive summary
2. Threat model (honest)
3. How we earn the right to say "secure" and "fast"
4. Architecture: how security features plug into Chromium, ungoogled and the adblock engine
5. Feature 1 — HTTPS-First by default
6. Feature 2 — Site isolation, third-party cookies, partitioning, bounce tracking, referrers, link-decoration stripping
7. Feature 3 — Fingerprinting protection
8. Feature 4 — DNS-over-HTTPS by default
9. Feature 5 — Enhanced security mode (JIT / optimiser control on unfamiliar sites)
10. Feature 6 — Strict permission defaults with auto-expiry
11. Feature 7 — Safe downloads (Mark-of-the-Web, file-type warnings, SmartScreen)
12. Feature 8 — Phishing and malware protection without Google Safe Browsing
13. Feature 9 — Password manager (DPAPI, breach check via HIBP, passkeys, generator, Windows Hello)
14. Additional recommendations (value / effort)
15. Settings information architecture (Privacy and security)
16. Default settings table: Orbverse vs Chrome vs Brave vs Edge
17. Data that Chromium normally updates through Google (component updater) — replacement plan
18. Security update pipeline and time-to-patch SLA
19. Security test plan (CI + manual)
20. Speed summary (details in `docs/SPEED-PLAN.md`) and the speed cost of security features
21. Patch breakdown, effort, ordering and milestones
22. Risk register
23. Licence and terms table for every external list, API and code source
24. Open questions for the owner
25. Sources

---

## 0. Critical findings (read first)

These came out of reading the pinned ungoogled trees and the Chromium 159 sources. Several change what Orbverse ships today, with no new feature work.

| # | Finding | Evidence | Consequence / action |
|---|---|---|---|
| C1 | **ungoogled-chromium removes Mark-of-the-Web.** `disable-download-quarantine.patch` deletes the quarantine call in `BaseFile::AnnotateWithSourceInformation` and in `FileSystemAccessSafeMoveHelper`. No `Zone.Identifier` stream is written, so Windows SmartScreen, Smart App Control, Office Protected View and the Defender scan via `IAttachmentExecute::Save()` never run for files downloaded with Orbverse. | [V] `ungoogled-chromium/patches/extra/ungoogled-chromium/disable-download-quarantine.patch`; Chromium's quarantine calls `IAttachmentExecute::Save()` [V] `cr:components/services/quarantine/quarantine_win.cc` | **Skip this ungoogled patch** (tooling T1, §21). Highest value / lowest effort item in the plan. |
| C2 | **ungoogled-chromium-windows silences every dangerous-download warning.** `windows-disable-download-warning-prompt.patch` changes `DownloadItemImpl::SetDangerType()` to always store `DOWNLOAD_DANGER_TYPE_NOT_DANGEROUS`, whatever the caller computed. | [V] `ungoogled-chromium-windows/patches/ungoogled-chromium/windows/windows-disable-download-warning-prompt.patch` | Skip this patch too (T1). Without it no Orbverse download warning can ever show. |
| C3 | **No file-type danger levels at all.** With `safe_browsing_mode=0` [V `ungoogled-chromium/flags.gn`], `DownloadTargetDeterminer::GetDangerLevel()` compiles out the `FileTypePolicies` lookup (`#if BUILDFLAG(SAFE_BROWSING_AVAILABLE)`), and ungoogled removes the `file_type_policies` dependency from `chrome/browser/download`. `.exe`, `.msi`, `.scr`, `.js`, `.hta` etc. download silently. ungoogled also defaults "Ask where to save" on, which counts as user approval and suppresses warnings. | [V] `cr:chrome/browser/download/download_target_determiner.cc` (lines ~1360–1390); [V] `fix-building-without-safebrowsing.patch` hunks for `chrome/browser/download/BUILD.gn` and `chrome_download_manager_delegate.cc`; [V] `docs/default_settings.md` | New patch SEC-D2 restores local, offline file-type policy (Chromium's own `download_file_types.asciipb`, 414 extensions [V]). |
| C4 | **Chromium 159 already has an "Enhanced security"-style feature, but it is a no-op in ungoogled.** Chromium's "JavaScript optimisation: blocked for unfamiliar sites" (`site_protection::SiteFamiliarityFetcher`) calls a site familiar if site-engagement ≥ 10, or first visit ≥ 24 h ago, **or the Safe Browsing high-confidence allowlist says so**. Without a Safe Browsing service the fetcher's fallback reports **every URL as allowlisted, i.e. familiar**. ungoogled already removed the "requires Safe Browsing" gate, so the setting can be turned on, but it protects nothing. | [V] `cr:chrome/browser/site_protection/site_familiarity_fetcher.cc` (`StartFetchingSafeBrowsingHighConfidenceAllowlist()` falls through to `OnGotHighConfidenceAllowlistResult(true, ...)`); [V] ungoogled `fix-building-without-safebrowsing.patch` hunk for `site_familiarity_utils.cc`; [V] `move-js-optimizer-unfamiliar-sites.patch` | One-line fix (fallback → `false`) makes Feature 5 real at low cost (SEC-E1). |
| C5 | **ungoogled turns password saving off by default** (`kCredentialsEnableService=false`) and **Chromium only offers password generation to users who sync passwords** (`PasswordFeatureManagerImpl::IsGenerationEnabled()` returns false when sync is not active). An accountless Orbverse never generates passwords. | [V] `extra/inox-patchset/0006-modify-default-prefs.patch`; [V] `cr:components/password_manager/core/browser/password_feature_manager_impl.cc` | Pref default + small patch (SEC-P1, SEC-P2). |
| C6 | **ungoogled's WebRTC default `disable_non_proxied_udp` degrades or breaks calls** (Meet, Teams, Discord, WhatsApp Web) for users without a proxy: UDP is refused, so media must go through TURN over TCP/TLS, if the service offers it. Chromium already hides local IPs with mDNS (`kWebRtcHideLocalIpsWithMdns` enabled [V]). | [V] `default-webrtc-ip-handling-policy.patch`; [V] `cr:third_party/blink/common/features.cc` | Orbverse default `default_public_interface_only` (hides local addresses and non-default interfaces, keeps UDP). Strict mode keeps ungoogled's value (§7). |
| C7 | **Component updater is dead** (`update_client/update_checker.cc` returns early in `block-requests.patch` [V]). Everything Chromium refreshes through it is frozen at build time: CRLSet (none at all), Certificate Transparency log list, Chrome Root Store updates, file-type policies, SSL error assistant data, zxcvbn data, first-party/related-website sets, extension blocklist. HSTS preload and static pins also **switch off by themselves 70 days after the build date** (`TransportSecurityState::IsBuildTimely()` [V `cr:net/http/transport_security_state.cc`]). | [V] as cited | Our release cadence becomes a security property. §17 and §18: build-age guard, data channel. |
| C8 | **`--disable-encryption` is one click away in `chrome://flags`** (ungoogled-windows). It stores cookies and passwords in plain text. A portable launcher that passes it (common in ungoogled portable builds) would put every password in clear text on a USB stick. | [V] `windows-disable-encryption.patch` | Hide the flag in Store builds; never pass it from `Orbverse Portable.cmd` (§13). |
| C9 | **Licence trap for a closed-source product.** Three ungoogled patches come from Bromite (`extra/bromite/*fingerprinting*`, `core/bromite/disable-fetching-field-trials.patch`); Bromite's patches were published under GPL-3.0 [U]. Cromite (GPL-3.0 [V LICENSE]) and Vanadium (GPL-2.0-only [V LICENSE]) code must not be copied. brave-core is MPL-2.0 (file-level copyleft) [V file headers]. | [V] as cited | Legal review item L1 (§23). Implement Orbverse's fingerprinting code clean-room; read GPL projects for ideas only. |
| C10 | **Free phishing lists are mostly not cleared for commercial use** [U, terms pages unreachable from this session]: Phishing Army is CC BY-NC [U]; OpenPhish's free feed and abuse.ch data have commercial-use conditions [U]; Google Safe Browsing's free API is non-commercial [U] (Web Risk is paid). | §23 | Feature 8 needs a terms check before launch. The design in §12 works with whatever lists pass that check, and fetches lists from the source at runtime where terms allow, instead of re-hosting them. |

---

## 1. Executive summary

**Goal.** Make Orbverse a browser that is private and safe by default, without breaking normal browsing, and prove it with public, reproducible tests rather than slogans.

**Strategy.**

1. **First, undo what ungoogled removed that hurts safety on Windows** (C1–C3, C5–C8). This is cheap, mostly patch skipping and default changes, and it is the biggest real-world gain: downloads get Windows' own SmartScreen/Defender protection back.
2. **Second, turn on what Chromium 159 already has but leaves off or broken**: HTTPS-First balanced mode (already auto-enabled [V]), origin-keyed processes, the unfamiliar-site JS-optimiser block (C4), quiet notification prompts, local disruptive-notification revocation (ungoogled removed it although it needs no Google service [V]), DoH in automatic mode with a privacy-respecting provider.
3. **Third, add the Brave-class features Chromium does not have**: one per-site "Protections" switch (shared with the adblock plan), tracking-parameter stripping, per-site per-session fingerprint randomisation ("farbling"), local phishing/malware blocking through signed lists, private breach checking of passwords through Have I Been Pwned's k-anonymity range API.
4. **Fourth, harden further where cost allows**: full JIT-less renderers (with ACG and CET, which Chromium applies automatically to JIT-less renderers [V]) for unfamiliar sites in a "Strict" level, faster security updates (fast path around upstream lag), build-age guard.

**Every protection has an escape hatch.** One master switch per site in the lock-icon bubble ("Protections for this site"), plus per-feature exceptions in Site settings. Defaults are chosen so that a typical user never needs them; when a site breaks, one click fixes it and the choice is remembered for that site only.

**Effort.** About **27 Chromium patches + 2 tooling changes + 5 new-file modules**, roughly **11–15 weeks of patch work** plus **6–8 CI build cycles** (each ~1.5–3 days, PLAN §3.9), split into 6 milestones (§21). Milestone S0 (two patch skips + one defaults patch + one-line familiarity fix + file-type warnings) gives most of the safety gain in about **1–2 weeks of work and 1–2 builds**.

**Top 10 recommendations in priority order** (detail in §21):

1. S0: skip `disable-download-quarantine` and `windows-disable-download-warning-prompt` (restore MOTW → SmartScreen/Defender).
2. S0: restore offline file-type danger levels and turn "Ask where to save" off by default.
3. S0: one defaults patch: password saving on, WebRTC `default_public_interface_only`, quiet notification UI, DoH automatic + provider, keep HTTPS-First balanced, hide `disable-encryption`.
4. S0: fix site familiarity (C4) and turn "JS optimiser blocked on unfamiliar sites" on by default (= Enhanced security "Balanced").
5. S1: "Protections for this site" bubble + one `orbverse-protections` website setting, shared with the adblock plan.
6. S1: build-age guard and the security-update fast path (§18): time-to-patch target ≤ 7 days for in-the-wild exploits.
7. S2: phishing/malware lists through the adblock engine's document-level blocking + Orbverse interstitial (after licence check).
8. S2: tracking-parameter stripping + bounce-tracking mitigation (already on in Chromium with 3PC blocked [V]).
9. S3: password generator for local profiles, HIBP breach check (on-demand by default), Windows Hello before filling, bundled zxcvbn.
10. S4: fingerprinting "Standard" farbling (canvas, WebGL readPixels, audio, hardwareConcurrency buckets, WebGL renderer spoof), then "Strict" (fonts allowlist, full JIT-less + Wasm interpreter on unfamiliar sites, origin isolation).

---

## 2. Threat model (honest)

### 2.1 What Orbverse protects against

| Threat | Main defences | Strength |
|---|---|---|
| Passive network snooping and downgrade (public Wi-Fi, ISP) | HTTPS-First + HTTPS upgrades, HSTS preload, DoH, CT enforcement | Strong for HTTPS sites; DNS hidden from ISP when DoH works; SNI still visible unless the site supports ECH (Chromium supports ECH [U: default in 159]) |
| Cross-site tracking by ad-tech | Third-party cookies blocked, storage/network partitioning, bounce-tracking mitigation, tracking-parameter stripping, adblock (ADBLOCK-PLAN), reduced referrers | Strong against cookie/storage tracking; partial against first-party and server-side tracking |
| Browser fingerprinting | Farbling (randomise per site, per session), reduced UA/client hints, WebGL renderer spoof, fonts allowlist (Strict) | **Raises the cost**; does not make users anonymous. A determined fingerprinter with many signals can still re-identify within a session |
| Drive-by renderer exploits (V8 bugs) | Site isolation + sandbox (Chromium), JS-optimiser off on unfamiliar sites (Balanced), JIT-less + ACG + CET on unfamiliar sites (Strict), V8 heap sandbox (on by default on 64-bit Chromium [U for 159 GN default]) | Reduces attack surface where users are most likely to meet an attacker (sites they never visited). Not a substitute for patching |
| Phishing and malware sites | Local blocklists (§12), optional malware-blocking DoH resolver, password manager autofill only on the real origin, HIBP breach check | Medium. Free lists lag hours to days behind new phishing domains; Google Safe Browsing (real-time, huge telemetry) is better and is not available to us |
| Malicious downloads | MOTW → SmartScreen app reputation + Smart App Control + Defender scan at download; offline file-type warnings | Medium-strong on Windows 10/11 with Defender on (that is Windows' protection, we just stop disabling it) |
| Theft of the profile folder by another Windows user or from a stolen, unencrypted disk | OS encryption of cookies/passwords via DPAPI (per Windows user) | Medium (see §13: App-Bound Encryption is not available to us) |
| Credential stuffing after a breach | HIBP Pwned Passwords check (k-anonymity), generator, reuse detection | Medium |
| Abusive permission prompts / notification spam | Quiet notification UI, one-time permissions, auto-revocation of unused and disruptive permissions | Strong |

### 2.2 What Orbverse does NOT protect against (must be stated in docs and the Store listing)

1. **Malware running as the user** (infostealers): DPAPI-protected secrets are readable by any process of the same Windows user. Chrome's App-Bound Encryption needs a system-level elevation service we cannot ship in a per-user MSIX (§13.3).
2. **A compromised or malicious OS, admin, employer device management, or kernel-level software.**
3. **Anonymity or IP hiding.** Orbverse is not Tor or a VPN. It must never be marketed as anonymous.
4. **Targeted attacks by capable adversaries** (0-days, especially during our update lag, §18).
5. **Zero-hour phishing** that is not yet on any list.
6. **Malicious or compromised extensions the user installs** (no Chrome Web Store malware blocklist reaches us, §17).
7. **Server-side and first-party tracking**, logged-in tracking by the sites themselves.
8. **Security lag**: Orbverse ships Chromium security fixes days after Chrome (§18). That is a real, disclosed weakness.

---

## 3. How we earn the right to say "secure" and "fast"

The owner wants "the most secure / fastest browser on the market". We should not claim it until independent evidence exists (also a Store-policy and consumer-law risk [U]). Plan to earn it:

| Evidence | How | Cost | When |
|---|---|---|---|
| privacytests.org-style comparison | The privacytests.org test suite is open source ([github.com/arthuredelstein/privacytests.org](https://github.com/arthuredelstein/privacytests.org), licence [U]). Run it in CI against Orbverse, Chrome and Brave on Windows runners; publish results per release. Also ask the maintainer to add Orbverse once it is public. | ₹0 | S4 |
| Fingerprinting check | EFF Cover Your Tracks, CreepJS, BrowserLeaks: manual per release, screenshots in release notes | ₹0 | S4 |
| Security posture | Public "Security" page: what we protect, update lag history (median days behind Chrome for each security release), `security.txt`, vulnerability disclosure policy, hall of fame | ₹0 | S1 |
| Speed | Speedometer 3 / JetStream 2 / MotionMark / startup / memory in CI, compared with the same-version ungoogled build and with Chrome and Brave (SPEED-PLAN) | ₹0 | per SPEED-PLAN |
| Independent audit | Paid audit (e.g. a pentest firm) once revenue allows; until then invite researchers, publish patch summaries | Paid, later | after launch |

Wording rule until then: "private by default", "blocks trackers and dangerous downloads", "built on Chromium's security model"; never "most secure", "unhackable", "anonymous".

---

## 4. Architecture: how security features plug into Chromium, ungoogled and the adblock engine

### 4.1 Layering

```
           ┌────────────────────────────────────────────────────────────┐
 UI        │ Lock-icon bubble "Protections for this site" (page info)   │
           │ Settings › Privacy and security (WebUI)  Interstitials     │
           └──────────────┬──────────────────────────────┬──────────────┘
                          │ one website setting           │
           ┌──────────────▼──────────────┐  ┌─────────────▼──────────────┐
 Policy    │ OrbProtections (new file)   │  │ Chromium content settings  │
           │ "orbverse-protections" dict │  │ JAVASCRIPT_JIT, _OPTIMIZER,│
           │ per site: master, ads, fp,  │  │ COOKIES, permissions ...   │
           │ jit, query-strip, webrtc    │  └─────────────┬──────────────┘
           └───┬───────────┬─────────────┘                │
     ┌─────────▼──┐ ┌──────▼────────┐ ┌──────────────┐ ┌──▼─────────────────┐
 Eng.│ Adblock    │ │ Threat lists  │ │ Query filter │ │ Farbling (Blink)    │
     │ engine     │ │ (via adblock  │ │ throttle     │ │ seed per site/      │
     │ ADBLOCK-   │ │ engine $doc   │ │ (new file)   │ │ session from browser│
     │ PLAN       │ │ or own set)   │ └──────────────┘ └─────────────────────┘
     └─────┬──────┘ └──────┬────────┘
           │  shared list updater + signature check (ADBLOCK-PLAN owns it)
           ▼
     static HTTPS hosts (list maintainers, or an Orbverse public "lists" repo on GitHub Pages)
```

### 4.2 Rules for all security patches

1. **New code goes in new files** under `src/chrome/browser/orbverse/security/…` and `src/third_party/blink/renderer/core/orbverse/…`, copied in by the new-file tooling (WORKSPACES-PROFILES-PLAN §14, change T0 — prerequisite). Patches only wire new files in.
2. **Feature defaults:** one-line `BASE_FEATURE(...)` default flips, grouped in one patch per area (as Vanadium does [V `patches/0251-…`]). They keep working in `chrome://flags` and via `--enable-features/--disable-features`.
3. **Pref defaults:** one new file `orbverse_pref_defaults.cc` with `OverrideProfilePrefDefaults(PrefRegistrySyncable*)` and `OverrideLocalStatePrefDefaults(PrefRegistrySimple*)` calling `SetDefaultPrefValue()`, hooked once at the end of `RegisterProfilePrefs` / `RegisterLocalState` in `cr:chrome/browser/prefs/browser_prefs.cc`. This avoids touching the many files ungoogled's `0006-modify-default-prefs.patch` already edits. ungoogled uses the same API for DoH [V `doh-changes.patch`]. Defaults only: user choices and enterprise policy still win.
4. **Skipping harmful ungoogled patches:** new tooling T1 — `patches/ungoogled-skip.list` read by `build.py` and `scripts/check_patches.py` (filter `generate_patches_from_series` output). CI fails if a listed patch no longer exists upstream (forces review on each rebase). Alternative if the owner prefers no build.py change: Orbverse "reverse" patches; rejected because they must be regenerated whenever ungoogled edits the original.
5. **Command ids:** Orbverse owns 55000–55999 (WORKSPACES-PROFILES-PLAN §8.3). Security/privacy takes **55200–55299** (e.g. `IDC_ORB_SITE_PROTECTIONS 55200`, `IDC_ORB_TOGGLE_SITE_PROTECTIONS 55201`, `IDC_ORB_CLEAR_SITE_DATA_RELOAD 55202`).
6. **Strings** in `chrome/app/orbverse_strings.grdp` (created by W01 in the workspaces plan); British spelling, short plain sentences (DESIGN §1.2).
7. **No new network endpoints without disclosure.** Every Orbverse-initiated request (list updates, HIBP) is listed on an `orbverse://privacy-requests` section of the About page and can be turned off.
8. **Domain substitution:** new URLs (e.g. `api.pwnedpasswords.com`, list hosts) live in new files, which are not in `domain_substitution.list` (PLAN §2.2 rule) [V rule].

### 4.3 One per-site switch: `orbverse-protections`

- New `ContentSettingsType::ORB_PROTECTIONS` registered as a **website setting** (dict value) in `cr:components/content_settings/core/browser/website_settings_registry.cc`, scope top-origin/site, `UNSYNCABLE`, desktop. Value: `{"all": bool, "ads": bool, "fp": "off|standard|strict", "jit": "default|trusted", "strip": bool, "webrtc": "default|strict"}`; missing key = global default.
- One type instead of Brave's many (`BRAVE_WEBCOMPAT_CANVAS`, `…_AUDIO`, `…_FONT` … [V `brave_session_cache.cc`]) keeps enum/histogram churn to one entry (`content_settings_types.mojom`, `enums.xml`).
- **Owned jointly with ADBLOCK-PLAN**: the adblock plan should read `ads`/`all` from this setting rather than define its own. If ADBLOCK-PLAN already defines a setting, merge into one before either is implemented (open item O1).
- JIT and cookies keep their native Chromium content settings (`JAVASCRIPT_JIT`, `JAVASCRIPT_OPTIMIZER`, `COOKIES`) because Chromium's process model, policies and Site settings pages already use them; the bubble writes those directly.

---

## 5. Feature 1 — HTTPS-First by default

### Goal
Every navigation tries HTTPS first; before loading a public site over plain HTTP, show a warning with "Continue to site". No breakage for routers, printers, NAS and intranet names.

### What Chromium 159 / ungoogled provide [V]
- `kHttpsUpgrades` (enabled): silent upgrade of navigations to HTTPS with fallback (`fallback-delay` 3 s) [V `cr:chrome/common/chrome_features.cc`].
- HTTPS-First Mode with two levels, prefs `prefs::kHttpsOnlyModeEnabled` (strict) and `prefs::kHttpsFirstBalancedMode` (balanced).
- `kHttpsFirstBalancedModeAutoEnable` **enabled by default**, so users who never touched the setting get **Balanced** [V `IsBalancedModeEnabled()` in `cr:chrome/browser/ssl/https_upgrades_util.cc`].
- Balanced exempts localhost, **non-unique hostnames** (private IPs, `.local`, intranet names), **single-label hosts**, captive portals and manually typed `http://` URLs; Strict warns for all of them except localhost [V `ShouldExemptNonUniqueHostnames()`, `cr:chrome/browser/ssl/https_upgrades_interceptor.cc` ~370–420].
- `kHttpsFirstModeIncognito` enabled [V]. ungoogled only removed the Safe-Browsing-pairing code paths [V].
- Typed schemeless navigations do not fall back on timeout (`kHttpsUpgradesTypedSchemelessNavigationNoTimeoutFallback`) [V].

### Orbverse default
**Balanced in normal windows, Strict-public in Private windows.** "Strict-public" = new Orbverse level: warn for every HTTP site on the public internet, but keep Balanced's exemptions for local-network names (so a router at `http://192.168.1.1` still opens).

Rationale: Balanced already "warns before any insecure public site" after an upgrade attempt fails, and its exemptions are exactly the cases where HTTPS cannot work. Plain Strict would put a warning in front of every printer and router page, which breaks the "no functionality loss" rule.

### UX
- Settings › Privacy and security › **Secure connections**: segmented pick `Off | Balanced | Strict` (DESIGN §2.4 segmented pick), sub-line explains: "Balanced warns before insecure public sites. Strict also warns on your local network."
- Interstitial: restyle `cr:components/security_interstitials/core/browser/resources/` (`https_only_mode` page) per DESIGN "error page" spec: caution triangle, title "This site isn't secure", body, `fill` pill buttons "Go back" (main) and "Continue to site". Mirrors design `NotSecure`/`ErrCertDate` style.
- Per-site escape hatch: "Continue to site" adds the host to Chromium's HTTP allowlist (`StatefulSSLHostStateDelegate`, existing; expires after Chromium's period, 15 days [U]); Site settings › "Insecure content" stays as Chromium has it.
- Address bar: unchanged D4 behaviour (amber "Not secure").

### Exact changes
| Change | Where | Status |
|---|---|---|
| Keep default Balanced | none (Chromium default) | [V] |
| Private windows Strict-public | `HttpInterstitialState`: add `enabled_strict_public`; set when profile is OTR; `ShouldExemptNonUniqueHostnames()` returns true for it; `IsInterstitialEnabled()` true for public hosts | [U exact fields], ~30 lines in `https_upgrades_util.{h,cc}` |
| 3-way setting | Chromium settings already has the "Always use secure connections" toggle with a radio for balanced/strict (`generated_https_first_mode_pref.cc` [V file exists]); restyle as segmented pick in M1 settings work | [U UI file names] |
| Strings | Orbverse wording | — |

### Patch breakdown
- **SEC-H1** `security/0001-https-first-private-strict-public.patch` — S, risk L (small, but `https_upgrades_interceptor.cc` churns each milestone).

### Interactions
- DoH (§8): no interaction. HSTS preload stops after 70 days without an update (C7) → the build-age guard (§17).
- Captive portals: Balanced exempts them [V]; Strict-public in Private windows shows the interstitial (acceptable; one click).

### Breakage and mitigations
| Risk | Mitigation |
|---|---|
| Old HTTP-only public sites (government, small business) | One-click "Continue", remembered per host |
| Hotel / airport Wi-Fi login pages | Balanced exempts captive portals [V]; Chromium's captive portal detector [U: still works in ungoogled — it probes a Google URL that domain substitution breaks; check `captive_portal_service.cc`, see O7] |

### Tests
- CI smoke (CDP): navigate `http://example.com` → expect final URL `https://`; navigate `http://http.badssl.com` (HTTP-only) → expect interstitial (`security_interstitials` DOM) in Strict, and in Balanced after the failed upgrade; `http://192.168.0.1` with no listener → no interstitial in Balanced.
- Manual: router page, typed `http://` URL, Private window behaviour.

### Metrics (local only, no telemetry)
Count of interstitials shown / proceeded in `orbverse://internals/protections` (new debug page, optional).

---

## 6. Feature 2 — Site isolation, third-party cookies, partitioning, bounce tracking, referrers, link-decoration stripping

### 6.1 Site isolation

**Provided** [V]: full site-per-process on desktop (`kSitePerProcess` desktop default), sandboxed-iframe isolation (`kIsolateSandboxedIframes` enabled), JIT/optimiser-exception origin isolation (`WillComputeSiteForNavigation` in `cr:chrome/browser/chrome_content_browser_client.cc`).

**Orbverse changes**
| Item | Default | Why / cost |
|---|---|---|
| `kOriginKeyedProcessesByDefault` (origin-agent-cluster by default) | **On from S4**, after the memory measurement (§20.2, SR17) | Isolates `a.example.com` from `b.example.com`; respects `Origin-Agent-Cluster: ?0` opt-out, so `document.domain` sites can opt out. Vanadium ships it on [V `patches/0251`]. Cost: more renderer processes for sites with many subdomains (estimate +5–15 % renderer memory on such sites [U: measure]). |
| `kStrictOriginIsolation` | Off (Strict level only, §7/§9) | Ignores opt-outs; breaks some `document.domain` sites. Cromite and Vanadium enable it [V patch names]. |
| `kWinSboxRestrictCoreSharingOnRenderer` (Win 11 24H2+) | Off; evaluate for JIT-less renderers only | Side-channel hardening; may cost CPU throughput [U: measure] |

**Patch:** part of **SEC-F0** `security/0000-feature-defaults.patch` (one-line flips) — S, L.

### 6.2 Third-party cookies and storage

**Provided** [V]: ungoogled defaults `CookieControlsMode::kBlockThirdParty` (`0006-modify-default-prefs.patch`); Chromium 159 partitions third-party storage (`kThirdPartyStoragePartitioning` enabled [V `cr:net/base/features.cc`]), supports CHIPS (partitioned cookies), Storage Access API and FedCM (ungoogled turns FedCM off by default [V `disable-fedcm-by-default.patch`]), and has per-site "allow third-party cookies" user bypass in page info [U: 159 UI name].

**Orbverse**
- Keep 3PC blocked in all windows. Settings row "Cookies from other sites: Block | Block in private | Allow" exactly as the design draws it (`SettingsPrivacy.png`).
- Per-site escape hatch: lock bubble → "Cookies from other sites: allowed on this site" (Chromium's existing user-bypass exception, `COOKIES` content setting with secondary pattern).
- **Re-enable FedCM by default** [recommendation]: FedCM is the privacy-preserving replacement for third-party-cookie sign-in ("Sign in with …" popups). Keeping it off breaks some logins when 3PCs are blocked. Owner decision O5.
- Network-state partitioning: `kSplitCacheByNetworkIsolationKey` and `kPartitionConnectionsByNetworkIsolationKey` are listed as **disabled** in 159 `net/base/features.cc` [V], although Chrome shipped HTTP-cache partitioning in M86. Either the flag now gates a newer keying scheme or partitioning is on by another path [U]. Investigate in S1; if partitioning is really off, enable both (Cromite and Vanadium do [V patch names `Enable-network-isolation-features`, `0130`, `0131`]). Cost: fewer cross-site cache hits for shared CDN files (small, [U] measure).

### 6.3 Bounce-tracking mitigation
**Provided** [V]: `kBtm` ("DIPS") enabled by default in `cr:content/public/common/content_features.cc`. Chromium deletes storage of sites that only appear as redirect "bounces" without user interaction, when third-party cookies are blocked (our default). **Orbverse:** keep; document. Add Brave-style **debouncing** (skip known redirector hops such as `l.facebook.com/l.php?u=`) later via the adblock engine's redirect rules if ADBLOCK-PLAN supports them, otherwise drop (low value once BTM is on).

### 6.4 Referrers
**Provided** [V]: Chromium default `strict-origin-when-cross-origin`, `kReducedReferrerGranularity` enabled; ungoogled adds features `MinimalReferrers`, `NoCrossOriginReferrers`, `NoReferrers` [V `docs/flags.md`].
**Orbverse:** keep Chromium default (sites do CSRF checks on referrers). Strict level: `MinimalReferrers` is too strong (breaks some payment/login flows) — **not** enabled by any level; leave as a flag.

### 6.5 Link-decoration (tracking parameter) stripping

**Not in Chromium.** Brave strips known parameters (`QueryFilterThrottle`, rules now loaded from a component-delivered `query-filter.json` [V `brave-core/components/query_filter/browser/query_filter_data.cc`]).

**Orbverse design**
- New `OrbQueryFilterThrottle` (`content::NavigationThrottle`, new files `src/chrome/browser/orbverse/security/query_filter/*`) registered in `ChromeContentBrowserClient::CreateThrottlesForNavigation` [U: 159 registration API name].
- Applies to **top-level, browser- or renderer-initiated navigations** (including redirects), not subresources; skips same-site navigations only for parameters marked `cross-site-only`.
- Rules: a small built-in list (no network needed), e.g. `fbclid`, `gclid`, `dclid`, `gbraid`, `wbraid`, `msclkid`, `mc_eid`, `igshid`, `yclid`, `twclid`, `ttclid`, `_hsenc`, `_hsmi`, `oly_enc_id`, `oly_anon_id`, `vero_id`, `__s`, `mkt_tok`, `ss_email_id`, `rb_clickid`, `s_cid` (site-scoped), `ref_src` (twitter.com/x.com only) … Parameter names are facts, not copyrightable, but **compile the list ourselves** rather than copying Brave's file (MPL, §23).
- `utm_*`: **not** stripped by default (analytics, not cross-site identifiers; stripping breaks some newsletter/affiliate flows). Option in Strict.
- Optional extension: the adblock engine's `$removeparam` filters (if ADBLOCK-PLAN's engine supports them) for user-chosen lists like "AdGuard URL Tracking" [U licence, runtime fetch].
- Escape hatch: `orbverse-protections.strip=false` per site, plus "Copy link without tracking" context-menu item (additional, S).

**Patch:** **SEC-T1** `privacy/0001-query-filter-throttle.patch` (+ `src/` files) — M, risk L.

### Tests
- Unit: rule matching (`query_filter_unittest.cc`, new).
- Smoke: navigate `https://example.com/?fbclid=abc&x=1` → final URL `https://example.com/?x=1`.
- Manual: Google/Bing/DDG result clicks, Facebook outbound links, YouTube share links (`si=` param: keep by default [U]).

---

## 7. Feature 3 — Fingerprinting protection

### 7.1 What ungoogled already ships [V `ungoogled-chromium/docs/flags.md`, patches]

| Flag / feature | Default | What it does |
|---|---|---|
| `--fingerprinting-canvas-image-data-noise` | off | Bromite-derived: at most 10 pixels slightly modified in `getImageData`/`toDataURL`/`toBlob` |
| `--fingerprinting-canvas-measuretext-noise` | off | `measureText()` scaled by ±0.0003 %, per document |
| `--fingerprinting-client-rects-noise` | off | `getClientRects()`/`getBoundingClientRect()` scaled ±0.0003 % |
| `SpoofWebGLInfo` | off | Generic values for `WEBGL_debug_renderer_info` |
| `ReducedSystemInfo` | off | Less system info in headers/JS; `hardwareConcurrency` = 2 |
| `RemoveClientHints` | off | Drops all client hints |
| `--disable-grease-tls`, `--http-accept-header` | off | Tor-like network signature tweaks |
| `--webrtc-ip-handling-policy` default `disable_non_proxied_udp` | **on** | see C6 |
| `IncreaseIncognitoStorageQuota` | off | Hides incognito via quota |
| `--force-punycode-hostnames` | off | IDN homograph defence |
| `0019-disable-battery-status-service` | on | Battery API gone [V series] |

Note the ungoogled noise is **per document, random** (not per site + session), so a site sees a different canvas hash on every page load — detectable as "noise present" and occasionally breaks canvas-diffing sites.

### 7.2 Approaches compared

| Approach | Who | Idea | Pros | Cons |
|---|---|---|---|---|
| Uniformity | Tor Browser, Mullvad Browser | Every user looks the same: fixed UA, letterboxing window sizes, bundled fonts, UTC timezone, `resistFingerprinting` | Strongest in theory | Needs a large uniform population and Gecko-level work; breaks time zones, sizes; impossible for one small Chromium fork to make users uniform with each other |
| Randomisation per site + session ("farbling") | Brave | Seed = HMAC(session key, eTLD+1); APIs return slightly perturbed values, stable within a site for the session, different across sites and sessions | Defeats cross-site linking by hash; low breakage; per-API exceptions | Statistical attacks can detect noise; values stable within a session |
| Blocking/neutering APIs | Cromite, ungoogled flags | Remove or constant-ify APIs (battery, speech voices, device memory) | Simple | Breakage, and "API missing" is itself a signal |
| Brave "Strict/Maximum" | Brave (desktop removed or de-emphasised the UI toggle [U]) | Stronger noise, block more | — | Breakage high enough that Brave stepped back [U] |

Brave's implementation details [V `brave-core/third_party/blink/renderer/core/farbling/brave_session_cache.{h,cc}`]: farbling level per site from browser (`OFF/BALANCED/MAXIMUM`), per-type content settings (`BRAVE_WEBCOMPAT_CANVAS`, `_AUDIO`, `_FONT`, …), a 128-bit `farbling_token` per site and session; audio fudge factor `0.999 + token.high/2^64/1000`; pixel perturbation seeded from session key + per-call seed; `FarbleKey` enum for window/screen/pointer integers; farbled user agent.

**Recommendation: Brave-style farbling, clean-room**, two levels, plus neutral reductions. Never claim anonymity.

### 7.3 Orbverse levels

**Standard (default, all windows)**
| Surface | Treatment | Breakage risk |
|---|---|---|
| Canvas 2D readback (`getImageData`, `toDataURL`, `toBlob`, `OffscreenCanvas.convertToBlob`) | Perturb ≤ N pixels' low bits, deterministic from (site seed, canvas content hash) so repeated reads match | L (image editors that read back pixels see ±1 LSB on a few pixels) |
| WebGL/WebGL2 `readPixels`, WebGPU readback [U] | Same perturbation | L |
| `WEBGL_debug_renderer_info` | Generic vendor/renderer by GPU class (`SpoofWebGLInfo`-style, but bucketed "Intel/AMD/NVIDIA") | L (rare sites choose shaders by GPU) |
| Web Audio (`AnalyserNode`, `AudioBuffer.getChannelData`, offline rendering) | Multiply by site-seeded factor in [0.999, 1.000) | L |
| `measureText`, `getClientRects` | Enable ungoogled's existing noise but feed it the site/session seed instead of per-document random | L |
| `navigator.hardwareConcurrency` | Bucket: real value rounded down to {2, 4, 8, 16}, capped at 16 | L; **not** ungoogled's constant 2, which makes worker pools tiny and slows heavy web apps |
| `navigator.deviceMemory` | Already bucketed by spec; cap at 8 | L |
| `enumerateDevices()` before permission | Already minimal in Chromium [U]; shuffle device order per site | L |
| User agent / UA-CH | Chromium's reduced UA string (frozen); high-entropy hints `platformVersion`, `fullVersionList`, `uaFullVersion`, `model`, `wow64`, `bitness` return reduced values (major version `.0.0.0`; `platformVersion` bucketed to "Windows 10" vs "11" only) — same idea as Vanadium's `0168-Derive-high-entropy-client-hints-with-reduced-user-a…` [V patch name] | M: Windows 11 detection pages still work if 10 vs 11 bucket kept |
| UA-CH brand | Keep "Chromium" + GREASE brand; **do not** add an "Orbverse" brand (would make Orbverse users a tiny, identifiable group and break UA sniffing) | — |
| WebRTC | `default_public_interface_only` (C6) | L |
| `Accept-Language` | `kReduceAcceptLanguage` + `kReduceAcceptLanguageHTTP` on (send only the first language; sites can request more) [V features exist, disabled by default]; Vanadium enables [V `0135`] | L–M: multilingual users may see one language first |
| Battery | already removed by ungoogled [V] | — |

**Strict (opt-in, global or per site)**
| Surface | Treatment | Risk |
|---|---|---|
| Fonts | Web-visible system fonts limited to the fonts every Windows 10/11 install ships, **including all Indic, CJK, Arabic and other script fonts that Windows provides** (Nirmala UI, Mangal, Latha, Gautami, Vrinda, Shruti, Kartika, Tunga, Raavi, Kalinga, Meiryo, Microsoft YaHei, Malgun Gothic, Segoe UI family, etc.) plus fonts the user explicitly allows; affects `local()` and family matching, not the browser UI | M–H (designers with custom fonts; must never break native-script rendering for Indian users — test every major Indic script) |
| Screen | `screen.width/height/avail*` = window outer size rounded to 100 px; `devicePixelRatio` unchanged (breaking it breaks rendering) | M |
| Canvas | stronger perturbation | M |
| Timezone | not changed (breaks calendars; Tor-style UTC is out of scope) | — |
| `ReducedSystemInfo`, `RemoveClientHints` | not used (too much breakage); Strict uses the reduced-values approach above with stricter buckets | — |
| WebRTC | `disable_non_proxied_udp` (ungoogled's value) | M–H (calls) |
| `kStrictOriginIsolation` | on | M |

**Off** per site via the bubble (`orbverse-protections.fp = off`).

### 7.4 Implementation

- **Seed source (browser):** `OrbFarblingKeyService` (new, per profile, keyed service): random 256-bit session key generated at browser start (new each session; Private windows get their own key); `SiteSeed(site) = HMAC-SHA256(session_key, eTLD+1)`. Sent to renderers through the existing renderer-preferences path (`blink::RendererPreferences` → new field `orb_farbling_seed`, `fp_level`) [U: cleanest pipe in 159; Brave uses `content_settings` agent IPC — reading Brave for design only].
- **Renderer:** `OrbFarbling` helper (new files under `third_party/blink/renderer/core/orbverse/`), a supplement on `ExecutionContext` (window + workers) with `FarbleInteger(key, real)`, `PerturbPixels(span, content_hash)`, `AudioFactor()`. Called from small hooks in: `base_rendering_context_2d.cc` (getImageData), `canvas_async_blob_creator.cc`, `html_canvas_element.cc` (`toDataURL`), `webgl_rendering_context_base.cc` (`readPixels`, `getParameter` for debug renderer info), `analyser_node.cc` / `audio_buffer.cc`, `navigator_concurrent_hardware.cc`, `text_metrics.cc`, `element.cc`/`range.cc` (rects), `navigator_ua_data.cc` (high-entropy values) [U exact files at 159; several are already touched by ungoogled's bromite patches, which we would then refactor].
- **Workers / iframes:** seed of the **top-level site** (Brave uses top frame [U]) so a tracker iframe sees the same value as the page but different on other sites.
- **Licence:** ungoogled's bromite-derived noise code may be GPL-encumbered (C9). Option A: legal opinion that the ungoogled patches are BSD-licensed. Option B (safer): skip those 2 patches via T1 and replace with Orbverse's own clean implementation in SEC-FP1. Recommended: B, at S4 time.

### 7.5 Patch breakdown
| # | Patch | Effort | Risk |
|---|---|---|---|
| SEC-FP0 | defaults: WebRTC policy, Accept-Language reduction (in SEC-F0 / SEC-D0) | S | L |
| SEC-FP1 | `privacy/0010-farbling-seed-service.patch` + `src/` browser service + renderer prefs plumbing | M | M (renderer_preferences mojom churn) |
| SEC-FP2 | `privacy/0011-farbling-canvas-webgl-audio.patch` | M | M (Blink churn) |
| SEC-FP3 | `privacy/0012-ua-client-hints-reduction.patch` + hardwareConcurrency buckets | S–M | M |
| SEC-FP4 | `privacy/0013-fonts-allowlist-strict.patch` (`font_cache_win` / `FontMatchingMetrics` path [U]) | L | H |
| SEC-FP5 | `privacy/0014-screen-strict.patch` | S | M |

### 7.6 Speed cost
Perturbation runs only on readback calls (not on drawing). One HMAC per (site, session) and a cheap PRNG per readback: < 1 ms per call; negligible except canvas apps that read back every frame (games using `getImageData` per frame) — add a per-context rate guard: after 50 readbacks/second, reuse the last perturbation mask [U measure]. hardwareConcurrency buckets keep worker pools close to real size (unlike constant 2).

### 7.7 Tests
- Unit: determinism (same seed + same canvas → same output; different site → different hash).
- CI: open a local test page that computes canvas/WebGL/audio hashes in two different origins served by a local HTTP server on the runner; assert hashes differ across origins and stay equal within one origin; assert hashes change after browser restart.
- Manual per release: CreepJS, Cover Your Tracks, BrowserLeaks canvas/WebGL/fonts; Google Docs drawing, Figma, Photopea, Canva, Discord/Meet call (WebRTC), banking sites with device-fingerprint fraud checks (expect occasional extra 2FA prompts — document).

---

## 8. Feature 4 — DNS-over-HTTPS on by default

### What Chromium / ungoogled provide [V]
- Modes `off | automatic | secure` (`prefs::kDnsOverHttpsMode`, `kDnsOverHttpsTemplates`; `SecureDnsConfig`), provider list in `cr:net/dns/public/doh_provider_entry.cc` (Cloudflare, Cloudflare Family/Security, Quad9 Secure/Insecure/CDN, NextDNS, OpenDNS, CleanBrowsing, CZ.NIC, DNS4EU, DNS.SB, IIJ, Comcast, Cox, Spectrum, Quickline …).
- ungoogled `doh-changes.patch`: default mode **off**, removes Google providers, disables `kDnsOverHttpsUpgrade` (automatic upgrade to the user's current resolver's DoH endpoint), probe host `google.com` → `example.com`.
- Chromium turns DoH off automatically on managed/enterprise machines and when parental controls are detected [U: `StubResolverConfigReader` logic in 159].

### Orbverse default
- **Mode `automatic` with an explicit provider template** — DoH to the chosen provider, **falls back to normal DNS** if DoH fails (captive portals, blocked resolvers, enterprise split DNS) [U: confirm 159 semantics that `automatic` + templates uses the templates with fallback; policy docs say so for `DnsOverHttpsMode=automatic` + `DnsOverHttpsTemplates`].
- **Default provider: Quad9 Secure (`dns.quad9.net`)** — non-profit, no IP logging per its policy [U], and it blocks known malicious domains server-side, which complements §12 (domains only, no URLs, no Orbverse server). Alternatives: Cloudflare (fastest in many regions, no malware blocking), Mullvad (no logging; add entry), AdGuard (ad blocking; add entry), "Your internet provider" (= current automatic upgrade). Owner decision O2; a first-run choice card is an option.
- Re-enable `kDnsOverHttpsUpgrade` so users who choose "Your internet provider" still get DoH where their ISP's resolver is in Chromium's upgrade table.
- `secure` mode (no fallback) available as **"Strict: never fall back"**.

### UX
Settings row "Secure DNS: Automatic | Off" (design `SettingsPrivacy.png`) becomes: "Secure DNS" → segmented `On | Strict | Off` + "Provider" picker (Quad9, Cloudflare, Mullvad, AdGuard, NextDNS, Your internet provider, Custom…). No per-site escape (DNS is global); "Strict" warns that captive portals need Off.

### Exact changes
| Change | Where | Status |
|---|---|---|
| Local-state default mode `automatic` + template | `orbverse_pref_defaults.cc` (`OverrideLocalStatePrefDefaults`); ungoogled sets the default in `default_dns_over_https_config_source.cc` with `SetDefaultPrefValue` [V] — ours must run after it | S [V API] |
| Re-enable `kDnsOverHttpsUpgrade` | SEC-F0 one-line flip in `cr:services/network/public/cpp/features.cc` (ungoogled edited this line [V]; our patch applies after) | S |
| Add Mullvad, AdGuard (+ AdGuard Family) entries | `doh_provider_entry.cc` | S [U endpoints] |
| Provider picker restyle | settings `secure_dns.ts` [U] | S |

### Breakage / risk
| Risk | Mitigation |
|---|---|
| Captive portal or hotel Wi-Fi | `automatic` falls back [U verify]; Strict documented |
| Corporate split-horizon DNS | Chromium's enterprise detection disables DoH [U]; fallback covers the rest |
| Parental-control DNS at home | Chromium detects common parental controls [U]; picker offers "Your internet provider" |
| Privacy: all DNS goes to one provider | Disclosed in settings text; provider choice |
| Quad9 false positive blocks a domain | Fallback does **not** help (the resolver answers NXDOMAIN); user switches provider; document; Quad9 has a removal process [U] |

### Speed cost
DoH adds one TLS connection at startup (reused afterwards; HTTP/2 multiplexing). Lookup latency depends on the provider's anycast distance vs the ISP resolver: typically ±5–20 ms on uncached lookups [U measure from India and EU runners]; Chromium's own cache and the async resolver keep repeat lookups free. SPEED-PLAN benchmark should include page-load with DoH on/off.

### Tests
CI: start with default prefs, load `https://example.com`, then read `chrome://net-internals/#dns` (or the `NetLog` via `--log-net-log`) and assert DoH queries to the template host; Windows runner network allows outbound HTTPS [U].

**Patch:** **SEC-N1** `security/0010-doh-defaults-providers.patch` — S, L.

---

## 9. Feature 5 — Enhanced security mode (JIT / optimiser control on unfamiliar sites)

### 9.1 What exists

**Chromium 159** [V]:
- Content settings `JAVASCRIPT_JIT` and `JAVASCRIPT_OPTIMIZER` (desktop, top-origin scope) [V `cr:components/content_settings/core/browser/content_settings_registry.cc` lines ~551–569].
- `ChromeContentBrowserClient::IsJitDisabledForSite()` → renderer started with `--js-flags=--jitless`; `AreV8OptimizationsEnabledForSite()` → optimisers (Maglev, TurboFan) off, interpreter + Sparkplug baseline only [V].
- **"Blocked for unfamiliar sites"** default for the optimiser (`JavascriptOptimizerSetting::kBlockedForUnfamiliarSites`), implemented with `ProcessSelectionDeferringCondition`s (`kProcessSelectionDeferringConditions` enabled, `kBlockV8OptimizerOnUnfamiliarSites` enabled) and `SiteFamiliarityFetcher`: familiar if site-engagement ≥ 10 (param, default 10), or a history visit older than 24 h (param), or on the Safe Browsing high-confidence allowlist; the default search engine's result pages are skipped [V `site_familiarity_utils.cc`, `site_familiarity_fetcher.cc`, `cr:components/safe_browsing/core/common/features.cc`]. Site-specific rules beat the "unfamiliar" default; enterprise policy can block/allow but cannot set "unfamiliar" [V comments].
- `site_protection::EnableV8Optimizations(web_contents)` exists for a "turn back on for this site" action [V].
- **Windows hardening for JIT-less renderers is automatic:** `RendererSandboxedProcessLauncherDelegate` sets `MITIGATION_DYNAMIC_CODE_DISABLE` (Arbitrary Code Guard) and reports CET-compatible (hardware shadow stacks) only when the renderer is JIT-less; PDF renderers are always JIT-less [V `cr:content/browser/renderer_host/renderer_sandboxed_process_launcher_delegate.cc` lines ~79–118, ~146–151, ~200–204].
- JIT/optimiser exceptions get their own origin-keyed process (`IsOriginIsolationForJsOptExceptionsEnabled`/`…ForJitlessExceptions…`) [V].

**ungoogled** [V]:
- `move-js-optimizer-unfamiliar-sites.patch`: moves the pref `safebrowsing.javascript_optimizer_blocked_for_unfamiliar_sites` to content-settings registration, **default false**.
- `fix-building-without-safebrowsing.patch`: removes the Safe Browsing requirement from `CanEnableBlockingJavascriptOptimizersForUnfamiliarSites()`.
- `add-flag-for-disabling-jit.patch`: switch `--disabling-javascript-optimization-disables-jit` makes "optimiser off" mean full `--jitless` + `--wasm_jitless`, and turns on `v8_enable_drumbrake` (the Wasm interpreter) on Windows so WebAssembly still runs without JIT.
- But C4: without Safe Browsing every site is "familiar", so the unfamiliar mode does nothing.

**Edge** (public docs, [U] — could not be fetched): "Enhanced security mode" with Balanced (applies to sites you don't visit often) and Strict (all sites); disables JIT and turns on ACG and CET for those sites; familiarity from local browsing history; users can add exceptions; enterprise policies `EnhanceSecurityMode`, `EnhanceSecurityModeBypassListDomains`, `EnhanceSecurityModeEnforceListDomains`. Microsoft's 2021 "Super Duper Secure Mode" write-up reported that a large share of V8 CVEs with in-the-wild exploits were JIT bugs [U figures].

**Vanadium** [V patch names, GPL-2.0 — ideas only]: per-site JIT site settings UI (`0222`), Wasm allowed in JIT-less mode (`0210`, same switch as ungoogled), keeps JIT site settings across upstream clean-ups (`0211`), page-info indicator (`0261`), dynamic-code restriction (`0233`, `0234`).

### 9.2 Orbverse design: three levels

| Level | Familiar sites | Unfamiliar sites | Cost |
|---|---|---|---|
| **Off** | normal | normal | — |
| **Balanced (default)** | normal | **V8 optimisers off** (Ignition + Sparkplug) | Small for typical pages; heavy JS apps on a first visit are slower until familiar |
| **Strict** | normal | **Full JIT-less** (`--jitless`, `--wasm_jitless` via DrumBrake) → Chromium automatically adds **ACG + CET** to that renderer [V] | Large JS/Wasm slowdown on unfamiliar sites |
| **Maximum** (advanced, not in main UI) | JIT-less everywhere except trusted list | same | Large everywhere |

"Familiar" (all local, no cloud):
1. Site engagement ≥ 10 (Chromium's existing service; a few minutes of real interaction or repeated visits).
2. OR first recorded visit older than 24 h (history; Private windows: nothing is familiar unless familiar in the main profile [U: OTR lookups go to the original profile per `HistoryServiceFactory` comment in `download_target_determiner.cc` [V]]).
3. OR default search engine results page (Chromium's existing skip) [V].
4. OR user's "Trust this site" (content setting exception = ALLOW).
5. OR bundled **top-sites allowlist** (optional; e.g. top 10 000 registrable domains from a permissively licensed ranking) — gives first-day familiarity for big sites. Licence check needed (Tranco [U]); without it, items 1–4 still work.
6. NOT familiar: anything on the threat lists (§12), regardless of 1–5.

### 9.3 UX
- Settings › Privacy and security › **Enhanced security**: segmented `Off | Balanced | Strict`, sub-line "Turns off risky speed-ups on sites you haven't visited before. Sites you use often run at full speed." + "Trusted sites" list (Site settings › JavaScript optimisation exceptions, existing `v8_page.ts` [V], restyled).
- Lock bubble when protections are active on this page: one row "Extra protection is on for this site" with switch "Trust this site" (calls `EnableV8Optimizations` / sets `JAVASCRIPT_JIT` ALLOW; reload prompt).
- No warning banners (Edge-style quiet operation). A small shield badge in the bubble only.

### 9.4 Exact changes
| # | Change | File(s) | Status |
|---|---|---|---|
| E1 | Familiarity fallback without Safe Browsing → `false` (and optional local allowlist lookup) | `cr:chrome/browser/site_protection/site_familiarity_fetcher.cc` (`StartFetchingSafeBrowsingHighConfidenceAllowlist`) | [V] location; S |
| E2 | Default pref `kJavascriptOptimizerBlockedForUnfamiliarSites` = true | `orbverse_pref_defaults.cc` (pref registered by ungoogled in `content_settings_pref_provider.cc` [V]) | S. Note `IsV8OptimizerBlockingDryRun()` returns false when pref is explicitly set [V]; with a default value (`HasPrefPath` false) and the migrate/ESB features off, `ComputeDefaultJavascriptOptimizerSetting()` returns **kAllowed** [V logic]. So E2 must either set the pref value at first run (not just default), or patch `ComputeDefaultJavascriptOptimizerSetting` to read the default. Recommend: patch to use `GetBoolean()` when `HasPrefPath` is false. [V reasoning] |
| E3 | Strict = JIT-less for unfamiliar sites | Extend `IsJitDisabledForSite()` to consult the same familiarity verdict carried in `ProcessSelectionUserData` (as `AreV8OptimizationsEnabledForSite` does) when level = Strict; new pref `orbverse.enhanced_security_level` | [U] plumbing details; M |
| E4 | Wasm in JIT-less | ungoogled's `--wasm_jitless` + DrumBrake already [V]; make it unconditional for Orbverse JIT-less renderers (not behind the ungoogled switch) | S |
| E5 | Threat-listed sites never familiar | hook E1 to `OrbThreatListService` | S (after §12) |
| E6 | Bubble row + "Trust this site" | page info (`page_info_bubble_view.cc` / M1 restyle) | M |
| E7 | Settings segmented control and strings | settings WebUI | S |
| E8 (eval) | `kWinSboxRestrictCoreSharingOnRenderer` for JIT-less renderers only | `renderer_sandboxed_process_launcher_delegate.cc` | [U] value/cost; S |

### 9.5 Speed cost (must be measured, SPEED-PLAN harness)
- Optimiser-off (Balanced): JS runs on Ignition + Sparkplug. Expected large drop on compute benchmarks (JetStream) and a moderate drop on Speedometer-style DOM workloads [U: measure; Chromium/Edge published no 159 numbers we could fetch]. Applies only to sites without engagement/history, i.e. first visits; disappears after familiarity.
- JIT-less (Strict): typically several times slower on JS-heavy compute and much slower Wasm (interpreter) [U]; normal content sites remain usable (Edge's experience [U]).
- Process cost: unfamiliar sites that differ from the default need separate processes (Chromium isolates exception origins) [V].
- Benchmark protocol: run Speedometer 3 / JetStream 2 on a "familiar" origin (pre-seeded engagement) and on a fresh origin, in each level; report both. **Benchmarks for marketing must state the level.** The CI benchmark origin must be made familiar (or level Off) so speed numbers reflect normal browsing (open item for SPEED-PLAN).

### 9.6 Breakage risks
| Risk | Mitigation |
|---|---|
| First visit to a heavy web app (Figma, Google Docs, games) feels slow | Balanced only disables optimisers; engagement makes it familiar within minutes; "Trust this site" one click; top-sites allowlist |
| Wasm-heavy sites in Strict | DrumBrake interpreter keeps them working, slowly; per-site trust |
| Familiarity race on first navigation (deferral delays process selection) | Chromium's deferring condition is designed for this [V]; measure navigation start delay (history query is async) [U] |
| PDF viewer | always JIT-less already [V] |

### 9.7 Tests
- CI: fresh profile; open a local page that reports `%IsBeingInterpreted`-style evidence? Not available to pages. Instead read renderer command line from `chrome://process-internals` / `--enable-logging` and assert `--jitless` / `--max-lazy`? [U]; simpler: CDP `SystemInfo.getProcessInfo` + check process command line via PowerShell `Get-CimInstance Win32_Process` for `--js-flags=--jitless` on the renderer hosting the unfamiliar origin.
- Manual: Strict on a new site → Task Manager shows separate process; `chrome://process-internals` shows the setting.

**Patches:** **SEC-E1** `security/0020-site-familiarity-no-safebrowsing.patch` (E1, E2, E5) S/L; **SEC-E2** `security/0021-enhanced-security-strict-jitless.patch` (E3, E4) M/M; **SEC-E3** `security/0022-enhanced-security-ui.patch` (E6, E7) M/M.

---

## 10. Feature 6 — Strict permission defaults with auto-expiry

### What exists [V unless marked]
- Desktop permission prompts with "Allow this time / Allow on every visit / Don't allow" (one-time permissions) [U: 159 desktop default — Chrome shipped one-time permissions on desktop in M116].
- Unused site permission auto-revocation (Safety Hub `UnusedSitePermissionsManager`) kept by ungoogled [V `revoked_permissions_service.cc` hunk keeps `unused_site_permissions_manager_`].
- **Disruptive notification revocation** (`DisruptiveNotificationPermissionsManager`, `kSafetyHubDisruptiveNotificationRevocation` enabled) — **removed by ungoogled** even though it uses only site engagement and notification counts [V `fix-building-without-safebrowsing.patch` hunk]. Abusive-notification revocation (Safe Browsing lists) is unavailable without Google.
- Quiet notification permission UI (`prefs::kEnableQuietNotificationPermissionUi`) [U pref name in 159], CPSS/AI prediction services need Google (unavailable).
- Local Network Access checks (`kLocalNetworkAccessChecks` enabled) prompt before public sites reach devices on the local network [V].
- WebUSB/Serial/HID/Bluetooth/File System Access/Local Fonts/clipboard read/window management are already ask-by-default.

### Orbverse defaults
| Permission | Default | Expiry |
|---|---|---|
| Camera, microphone, location, screen | Ask; first choice offered "Allow this time" | One-time grants end when all the site's tabs close (Chromium behaviour); persistent grants auto-revoked after Chromium's unused period (60 days [U]) |
| Notifications | Ask with **quiet UI** (bell chip in the address bar's status slot, DESIGN §2.1 "Live and status icons") | Disruptive revocation restored (high volume + low engagement → revoked, user informed) |
| Clipboard read, MIDI sysex, USB/Serial/HID/Bluetooth, window management, local fonts, file editing | Ask (Chromium) | Unused revocation (extend Safety Hub to all surfaces: `kSafetyHubUnusedPermissionRevocationForAllSurfaces` [V exists, disabled] — evaluate) |
| Motion sensors | Allow (Chromium default); Strict fingerprint level → Ask | — |
| Pop-ups, redirects | Block (Chromium) | — |
| Payment handler / `canMakePayment` | ungoogled off [V] — keep | — |
| Protocol handlers | Ask | — |
| Background sync | Allow (Chromium); revisit | — |

### UX
- Permission prompt card per DESIGN §2.2 with **equal buttons** (`AskCamera`, `AskNotify`, `AskClipboard`): "Allow this time", "Allow", "Don't allow" — no default button.
- "Permissions review" card in Settings › Privacy and security (Safety Hub's revoked-permissions list, restyled): "We removed camera access from 3 sites you haven't used in 60 days. Undo".

### Exact changes
| Change | Where | Effort |
|---|---|---|
| Quiet notification UI default on | pref default | S |
| Restore `DisruptiveNotificationPermissionsManager` construction | `cr:chrome/browser/ui/safety_hub/revoked_permissions_service.cc` (reverse ungoogled's hunk partially; keep abusive manager off) | S, risk M (ungoogled hunk context changes) |
| Evaluate all-surfaces unused revocation | SEC-F0 flip | S |
| Prompt restyle | M1 UI work (DESIGN §7 "Permission prompts" S–M) | — |

**Patches:** **SEC-PM1** `security/0030-permissions-defaults-disruptive-revocation.patch` S/M.

### Tests
Manual: grant camera "this time", close tab, reopen → prompt again; notification spam test page (local) sending many notifications with no interaction → revoked after Chromium's thresholds (may need clock skew; use `chrome://safety-hub` internals [U]).

---

## 11. Feature 7 — Safe downloads

### 11.1 Current state (bad) [V]
C1 (no MOTW), C2 (all danger types forced to NOT_DANGEROUS), C3 (no file-type policy, ask-where-to-save suppresses warnings). There is no Safe Browsing download protection (no cloud verdicts) — that is expected and stays.

### 11.2 Target
1. **MOTW restored**: every downloaded file gets `Zone.Identifier` (ZoneId=3, `HostUrl`, `ReferrerUrl` per Chromium rules) via `IAttachmentExecute::Save()`, which also lets **Microsoft Defender / registered AV scan the file at download**; infected files are removed and Chromium shows "Virus detected" (`QuarantineFileResult::VIRUS_INFECTED`) [V `quarantine_win.cc`]. At run time Windows applies **SmartScreen app reputation**, **Smart App Control** (Win 11), Office **Protected View**, and the "file came from the internet" prompt. This is real, cloud-backed protection supplied by Windows for free, with no Orbverse server.
2. **Offline file-type warnings**: Chromium's own `download_file_types.asciipb` (version 70, 414 extensions [V]) decides: `DANGEROUS` types (e.g. `.exe` without user gesture, `.scr`, `.hta`, `.jse`), `ALLOW_ON_USER_GESTURE` (warn if no gesture or first visit to referrer — uses local history [V `download_target_determiner.cc`]), `NOT_DANGEROUS`.
3. **Insecure (HTTP) downloads**: Chromium's mixed/insecure download warnings [U: confirm independent of `SetDangerType`].
4. **No cloud verdicts, no uploads** of files or hashes.

### 11.3 UX
- Download bubble row with caution colour (DESIGN `DownloadDanger.png`): "This type of file can harm your computer" with buttons "Delete" (main) and "Keep" (secondary, needs a second confirm for `DANGEROUS`).
- `chrome://downloads` row same wording.
- Settings › Downloads: "Ask where to save each file" **off** by default (PLAN §6.8 already says so; also makes warnings work). "Warn about dangerous files: On | Off" (Off = per-user escape hatch; MOTW stays on regardless).
- Per-site escape hatch: Chromium's `AutomaticDownloads` and "dangerous file" allow by enterprise policy only; for users, "Keep" is the escape hatch per file.

### 11.4 Exact changes
| # | Change | Where | Status |
|---|---|---|---|
| D1 | Skip `extra/ungoogled-chromium/disable-download-quarantine.patch` and `ungoogled-chromium/windows/windows-disable-download-warning-prompt.patch` | T1 skip list | [V] no later ungoogled patch depends on them (grep: only context mentions in `remove-unused-preferences-fields.patch` and `fix-building-without-safebrowsing.patch`, both core and applied earlier) |
| D2 | File-type policy without Safe Browsing: build `//components/safe_browsing/content/common/file_type_policies` and its resource; in `GetDangerLevel()` and `ChromeDownloadManagerDelegate::ShouldBlockFile()` use it when `!SAFE_BROWSING_AVAILABLE` (new `BUILDFLAG(ORBVERSE_FILE_TYPE_POLICIES)` or plain unconditional code) | `chrome/browser/download/download_target_determiner.cc`, `chrome_download_manager_delegate.cc`, `chrome/browser/download/BUILD.gn` (re-add dep ungoogled removed [V]), file_type_policies BUILD gating [U] | M, risk M (ungoogled edits same files) |
| D3 | Pref default "Ask where to save" off (`prefs::kPromptForDownload` false; ungoogled's `prefs-always-prompt-for-download-directory-by-defaul.patch` sets true [V series]) | `orbverse_pref_defaults.cc` | S |
| D4 | `DownloadRestrictions` policy values 1/2/4 work again (ungoogled turned them into "invalid" [V]) | `ShouldBlockFile` | S (part of D2) |
| D5 | Archive handling: keep MOTW on archives; Windows Explorer's built-in extractor propagates MOTW to extracted files [U: Win 10/11 behaviour; 7-Zip only with its option] — document; no deep archive scanning (that is SB cloud) | docs | — |
| D6 | Privacy of MOTW: `HostUrl` reveals the source URL to local tools; Private windows: verify Chromium writes a generic `about:internet` or nothing for OTR [U]; if not, patch to omit URLs for OTR downloads | `quarantine_win.cc` | S [U] |

### 11.5 Interactions
- SmartScreen only helps for executables run from Explorer; MSIX Store packaging does not change MOTW writing [U: test inside MSIX container — file writes to the user's Downloads folder are not virtualised [U]].
- Threat lists (§12) can mark a download URL's host dangerous → `DOWNLOAD_DANGER_TYPE_DANGEROUS_URL` (local verdict; reuse enum).

### 11.6 Tests
- CI (Windows runner): serve a dummy `test.exe` and `test.txt` from a local HTTP server, download via CDP `Browser.setDownloadBehavior` + click; then PowerShell `Get-Item test.exe -Stream Zone.Identifier` must exist with `ZoneId=3`; download bubble danger state via `chrome://downloads` DOM: `test.exe` without gesture → dangerous; `.txt` → safe. EICAR test file → Defender removes it → interrupt reason `FILE_VIRUS_INFECTED` (only if Defender real-time protection is on in the runner image [U]).
- Manual: run a downloaded unsigned exe → SmartScreen "Windows protected your PC" (expected, proves MOTW).

**Patches:** T1 (tooling), **SEC-D2** `security/0040-download-file-type-policies.patch` M/M, D3 in SEC-D0 defaults.

---

## 12. Feature 8 — Phishing and malware protection without Google Safe Browsing

### 12.1 Options
| Option | Coverage | Privacy | Cost | Verdict |
|---|---|---|---|---|
| Google Safe Browsing Update API v4/v5 | Best | Hash-prefix, local DB | Free API is **non-commercial only** [U]; Web Risk is paid; ungoogled strips SB | ✗ |
| Microsoft SmartScreen for URLs | Very good | Cloud | Not available to third-party browsers [U] | ✗ (only file reputation via MOTW, §11) |
| Free/open blocklists fetched locally | Medium, lag hours–days | All lookups local | ₹0; **terms vary** (§23) | ✓ main path |
| Malware-blocking DoH resolver (Quad9 default, §8) | Medium (domains) | Resolver sees domains (it already does with DoH) | ₹0 | ✓ complementary |
| Extensions (e.g. uBlock Origin "badware" list) | — | local | user choice | ✓ documented |

### 12.2 Candidate lists (all [U] — verify terms before shipping; see §23)
| List | Content | Update | Commercial use? |
|---|---|---|---|
| URLhaus (abuse.ch) | malware distribution URLs/hosts | ~5 min feed | Historically CC0 [U]; abuse.ch now requires an Auth-Key for some APIs and has commercial-use terms via Spamhaus [U] |
| ThreatFox (abuse.ch) | IOCs incl. domains | continuous | as above [U] |
| PhishTank (Cisco Talos) | verified phishing URLs | hourly | free with registration; new registrations have been limited [U] |
| OpenPhish Community feed | phishing URLs | ~12 h | community feed terms [U: possibly non-commercial] |
| Phishing Army | phishing domains | ~6 h | CC BY-NC 4.0 [U] → **blocked for commercial** |
| Phishing.Database (mitchellkrogza) | phishing domains/links | daily | MIT [U] |
| malware-filter (curbengh): phishing-filter, urlhaus-filter | adblock-syntax re-packs of the above | daily | code MIT; data inherits upstream terms [U] |
| HaGeZi Threat Intelligence Feeds | domains | daily | GPL-3.0 [U] (data licence; runtime fetch only) |

### 12.3 Delivery: through the adblock engine (recommended) vs own checker

**Recommended: via the adblock engine** (ADBLOCK-PLAN), as **document-level** rules (`||phish.example^$document`), the way Brave shows its "Shields blocked this page" interstitial for document-matched domains [U current Brave behaviour]. Reasons: one list updater, one matcher, one per-site switch, lists already published in adblock syntax (malware-filter), no extra memory for a second engine.

Requirements this places on ADBLOCK-PLAN (open item O1):
1. Engine reports **document-level match + list id** for top-level navigations, before the response is committed (navigation throttle), so Orbverse can show an interstitial instead of a blank/blocked page.
2. A list can be flagged **security list**: still active when the user turns off "Ads and trackers" for a site (`orbverse-protections.ads=false`), only disabled by `all=false` or by "Proceed" on the interstitial.
3. Subresource matches from security lists block silently (malware scripts, drive-by iframes).
4. Update cadence for security lists: every **1–6 h** (vs daily for ad lists), with `ETag`/`If-Modified-Since`, jittered.

**Fallback if the engine cannot do 1–2:** own `OrbThreatListService` (new files): compact sorted set of 64-bit hashes of canonical host/host+path expressions (Safe-Browsing-style URL canonicalisation and host suffix / path prefix expressions), memory-mapped file in the profile, lookup in a `NavigationThrottle` (~µs). Effort L.

### 12.4 Hosting and updates without a backend
- **Preferred: fetch each list directly from its publisher's URL** where the publisher allows it (like uBlock Origin). No Orbverse server, no redistribution by Orbverse.
- If a list must be transformed or terms require it, an **Orbverse public data repo** (separate public GitHub repo, GitHub Pages, ₹0 even after the main repo goes private) built by a scheduled GitHub Action every 1–6 h, **signed with Ed25519** (private key in Actions secrets; public key compiled into Orbverse). Browser verifies signature before use; rejects stale or rolled-back versions (monotonic version number).
- Requests are disclosed in Settings ("Orbverse downloads safety lists from: …") and can be turned off.

### 12.5 Interstitial and false positives
- Page per design `Dangerous.png`: caution triangle, "This site is dangerous", body "It has been reported for tricking people into installing software or giving away passwords." (malware variant: "…for spreading harmful software."), buttons "Go back" (main) and "Details" → reveals source list name, matched rule, last list update time, "Report a mistake" (opens the list maintainer's false-positive page, not an Orbverse server) and "Continue to site (unsafe)".
- Implement as a `security_interstitials::SecurityInterstitialPage` subclass in new files, reusing the Safe Browsing blocking page template style [U: 159 class names; SB blocking page code is compiled out in mode 0, so a new page class is needed].
- "Continue" stores a per-site bypass for the session (and optionally permanent via `orbverse-protections`).
- False-positive policy: never auto-block sites with site engagement ≥ X without showing "Details"; sites on the top-sites allowlist are only blocked by exact URL rules, not domain rules (reduces catastrophic false positives from a bad list update); kill switch: if a list update makes > N % of the user's top 100 history domains match, discard that update (sanity check).
- Password manager link: interstitial on a page where the user has a saved password for another origin → stronger wording.

### 12.6 Privacy
All lookups local; list downloads reveal only IP + "uses Orbverse" to the list host. No URL or hash leaves the device.

### 12.7 Tests
- Unit: rule parsing, canonicalisation, signature check, rollback rejection, sanity check.
- CI: inject a test list containing `orbverse-test-phish.invalid` (served via local HTTP + hosts mapping `--host-resolver-rules`) → interstitial shows; "Go back" works; "Continue" loads.
- Manual: known test pages (e.g. Chromium's SB test URLs won't apply; use list maintainers' test entries [U]).

**Patches:** **SEC-TL1** `security/0050-threat-list-interstitial.patch` + `src/` (interstitial, throttle glue) L/M; **SEC-TL2** list config + updater hooks (in ADBLOCK-PLAN's updater) S–M.

---

## 13. Feature 9 — Password manager

### 13.1 Storage encryption on Windows
- Chromium 159 encrypts cookies, passwords and payment data with OSCrypt Async: an AES-256-GCM key wrapped with **DPAPI** (per Windows user) [V `components/os_crypt/async/browser/dpapi_key_provider.cc` is patched by ungoogled-windows], plus **App-Bound Encryption** (ABE) on top for Chrome: the key is also wrapped by the **elevation service** (a SYSTEM Windows service installed by system-level installs), which checks the calling binary's path [V `cr:chrome/browser/os_crypt/app_bound_encryption_provider_win.cc` — `SupportLevel::kNotSystemLevel` path; `cr:chrome/elevation_service/BUILD.gn`].
- **ABE is not available to Orbverse** as distributed: the per-user installer and a per-user MSIX do not install a SYSTEM service. MSIX can declare packaged services only with a restricted capability that needs Store approval [U]. So Orbverse = DPAPI only: protects against other Windows users and offline disk theft (if the attacker lacks the user's password), **not** against malware running as the user. State honestly (§2.2). Future option O6: investigate a packaged service.
- C8: hide `disable-encryption` in Store builds (remove the `chrome://flags` entry; the switch can remain for developers) and never pass it in the portable launcher. Portable profiles then only open on the same Windows user account — document.

### 13.2 Defaults and features
| Item | Chromium / ungoogled | Orbverse |
|---|---|---|
| Offer to save passwords | ungoogled off [V] | **On** (SEC-D0 pref) |
| Auto sign-in | ungoogled off [V] | Off (keep; avoids silent credential use) |
| Password generator | Only with password sync [V `IsGenerationEnabled()`] | **Patch: enable for local profiles** (SEC-P2). Strong random 15+ chars (Chromium generator) |
| Weak / reused password check | Local, uses zxcvbn data delivered by component updater [U] | Bundle zxcvbn dictionaries (MIT) as a resource or ship the component's data in the package [U mechanism] |
| Breach (leak) check | Google API, needs key/account → dead in ungoogled | **HIBP Pwned Passwords k-anonymity** (below) |
| Passkeys / WebAuthn | Windows WebAuthn API (Windows Hello, security keys); Google Password Manager passkeys need a Google account (unavailable) | Keep Windows Hello passkeys; third-party passkey providers through Windows 11's plugin model where Chromium supports it [U] |
| Windows Hello before filling | `IsBiometricAuthenticationBeforeFillingEnabled()` exists on Windows [V] | Offer at first save ("Use Windows Hello to fill passwords?"); default **on when biometrics/PIN are available** [owner decision O4] |
| Viewing/copying/exporting saved passwords | OS re-auth (Windows Hello/PIN) [U Chromium desktop behaviour] | Keep |
| Export / import | CSV (plain text) | Keep; warn "This file is not encrypted"; later: encrypted export shared with workspaces export (additional) |
| Note / affiliation | Affiliation service uses Google (blocked by ungoogled [V `hash_affiliation_fetcher` stub]) | No cross-domain affiliation (e.g. `google.com`/`youtube.com`); document |

### 13.3 Private breach checking with HIBP
- API: `GET https://api.pwnedpasswords.com/range/{first 5 hex of SHA-1(password)}` returns suffixes + counts; no API key; header `Add-Padding: true` pads responses to hide the result size [U: terms/docs page unreachable — believed free, no rate limit for the range API, data licensed CC BY 4.0 with attribution].
- Only 20 bits of the hash leave the device (~1 million passwords share each prefix [U figure order]); HIBP/Cloudflare see IP + prefix + timing.
- Implementation: new `OrbPwnedPasswordsChecker` (`src/components/password_manager/core/browser/orbverse/…`), `network::SimpleURLLoader`, no cookies, `credentials_mode=omit`, short timeout; plugs into:
  1. **Password Checkup** (`chrome://password-manager/checkup`) as the bulk leak-check provider instead of `BulkLeakCheckService` [U: cleanest seam — a `BulkLeakCheck` interface implementation or a parallel `InsecureCredentialsManager` source]. Results mark credentials "compromised" (existing UI).
  2. Optional **check on sign-in** (`LeakDetectionCheck` seam [U]) → Chromium's "Change your password" bubble.
- Defaults: Checkup **on demand** (button) + **automatic weekly background check of saved passwords** with jitter (owner decision O3); on-sign-in check **off by default** (it reveals login timing to a third party each time).
- Attribution line in the Checkup page: "Breach data from Have I Been Pwned (CC BY 4.0)" [U licence].

### 13.4 UX
Design `Passwords.png`, `SavePassword.png`, `UpdatePassword.png`. Settings › Passwords: "Offer to save passwords", "Use Windows Hello to fill", "Check for breached passwords: Weekly | Only when I ask | Never", "Generate strong passwords" (on).

### 13.5 Patches
| # | Patch | Effort | Risk |
|---|---|---|---|
| SEC-P1 | defaults (save on) in SEC-D0 | S | L |
| SEC-P2 | `passwords/0001-generation-local-profiles.patch` (`IsGenerationEnabled()` true for local) | S | L |
| SEC-P3 | `passwords/0002-hibp-leak-check.patch` + `src/` checker | L | M |
| SEC-P4 | `passwords/0003-zxcvbn-bundled.patch` [U mechanism] | S–M | M |
| SEC-P5 | `passwords/0004-hide-disable-encryption-flag.patch` | S | L |
| SEC-P6 | `passwords/0005-windows-hello-default.patch` (first-save offer) | S | L |

### 13.6 Tests
- Unit: SHA-1 prefix/suffix matching, padding handling, network failure.
- CI: local HTTP mock for the range API (`--host-resolver-rules` mapping `api.pwnedpasswords.com` to localhost with a test certificate is complex; instead inject the endpoint via a hidden switch `--orbverse-hibp-endpoint` used only in tests).
- Manual: save `password123` → Checkup shows compromised; generation offered on a sign-up form; Windows Hello prompt before fill.

---

## 14. Additional recommendations (value / effort)

| # | Item | What / where | Value | Effort | Recommend |
|---|---|---|---|---|---|
| A1 | Build-age guard | Compare `base::GetBuildTime()` with local clock; at 45 days show the D10 "A new version is out → Get it" card; at 70 days warn "Some protections (HSTS preload, certificate pinning) have switched off" (C7) | H | S | **Yes (S1)** |
| A2 | Update fast path | §18 | H | M (CI) | **Yes** |
| A3 | Global Privacy Control | `Sec-GPC: 1` header + `navigator.globalPrivacyControl` (legal weight in some US states; sent by Brave, DuckDuckGo, Firefox private [U]); replaces the "Ask sites not to track you" (DNT) toggle in the design, default **on** | M | S | Yes (S2); owner O8 |
| A4 | Clear on exit | Settings switch "Delete cookies and site data when you close Orbverse" (Chromium's session-only cookies default) + ungoogled `ClearDataOnExit` for history (flag → setting) | M | S | Yes (S2) |
| A5 | Private windows | Rename + Strict-public HTTPS + Strict fingerprinting level by default in Private windows [owner O9]; "isolated private session per window" (each Private window its own OTR profile) | M | S (defaults) / L (per-window OTR) | Defaults yes; per-window later |
| A6 | Spectre | Site isolation (on), origin-keyed processes (SEC-F0), COOP/COEP gating of SharedArrayBuffer (Chromium), coarse timers (Chromium); `RestrictCoreSharing` for JIT-less renderers (eval) | M | S | Yes via SEC-F0/E8 |
| A7 | Sandbox hardening flags | Already on in Chromium: CFG, CET for browser and JIT-less children, ACG for network/audio/JIT-less renderers, `FORCE_MS_SIGNED_BINS` for sandboxed children, strict handle checks [V `sandbox_win.cc`, `features.cc`]. Off by default: `kNetworkServiceSandbox` (network service sandbox), `kWinSboxNetworkServiceSandboxIsLPAC`, `kNetworkServiceCodeIntegrity`, `kRendererAppContainer`, `kEnableCsrssLockdown` [V]. Evaluate enabling the network service sandbox (Chrome enables it on Windows via another path? [U]) — test VPN/AV/proxy and MSIX interplay | M–H | M (testing) | Evaluate in S4 |
| A8 | V8 heap sandbox | Default on for 64-bit desktop Chromium since ~M123 [U for 159 `v8_enable_sandbox`]; check `args.gn` output in CI and assert | H | S | Yes (assert) |
| A9 | Strict CSP for WebUI | Chromium WebUI already uses CSP + Trusted Types; Orbverse WebUI pages (workspaces, profiles) must keep `script-src 'self'`, Trusted Types, no inline | M | S | Yes (review rule) |
| A10 | Risky APIs | WebUSB/Serial/HID/Bluetooth already ask; Local Network Access on [V]; keep. Add "Advanced: don't let sites ask for devices" toggle | L | S | Optional |
| A11 | Certificate Transparency | Enforced (ungoogled [V]); log list frozen per build → stays valid while builds are < ~70 days old [U exact rule]; A1 covers | H | — | Keep |
| A12 | CRLSet / revocation | §17 | M | M | Phase 2 |
| A13 | HSTS preload freshness | Compiled in; switches off after 70 days [V]; A1 | H | — | Keep |
| A14 | Extension safety | MV2 kept by ungoogled [V `extensions-manifestv2.patch`]; no Web Store blocklist (component updater dead); Safety Hub extension review (off-store, no privacy practices) is local [V features enabled] — keep; install prompt shows permissions; Web Store installs via helper (PLAN R8) | M | S | Keep + doc |
| A15 | IDN homograph | Chromium's IDN spoof checker (on) + ungoogled `--force-punycode-hostnames` option exposed as a setting | L | S | Optional |
| A16 | ECH | Encrypted Client Hello (Chromium supports; needs DoH to fetch HTTPS RR) — confirm on in 159 [U] | M | S | Verify |
| A17 | Security page + disclosure policy | `security.txt` on the website, policy, hall of fame | M | S | Yes (S1) |
| A18 | De-AMP | Brave-style AMP→canonical redirect | L | M | No (later) |
| A19 | "Forget this site when I close it" | per-site session-only cookies + storage (Chromium content setting `COOKIES=SESSION_ONLY` per site) surfaced in bubble | M | S | Yes (S2) |

---

## 15. Settings information architecture (Privacy and security)

Design reference: `design/pictures/SettingsPrivacy.png` (704-wide page, 44 px rows, 28 px between sets, segmented picks, switches). The design's page title is "Privacy"; this plan proposes **"Privacy and security"** in the section list, with two sets as drawn plus new rows. Rows marked *new* are not in the picture.

```
Privacy and security
├── Delete browsing data                                   ›
├── Protection level                Standard | Strict       (new; drives fingerprinting + tracker strictness)
├── Cookies from other sites        Block | Block in private | Allow
├── Ask sites not to sell or share my data (GPC)     [on]   (replaces "Ask sites not to track you", A3)
├── Remove tracking from links                       [on]   (new, §6.5)
├── Delete cookies and site data when Orbverse closes [off] (new, A4)
├── Site settings                                           ›
│
├── Security (set heading)
├── Warn about dangerous sites                       [on]   "Uses safety lists from: …"  › (sources, last update)
├── Warn about dangerous downloads                   [on]   (new, §11)
├── Secure connections              Off | Balanced | Strict (was "Always use a secure connection" switch)
├── Enhanced security               Off | Balanced | Strict (new, §9)  › trusted sites
├── Secure DNS                      On | Strict | Off   + provider ›
├── Check passwords for breaches    Weekly | When I ask | Never   (or under Passwords)
├── Certificates                                            ›
├── Security keys                                           ›
└── Advanced                                                ›  (WebRTC policy, Accept-Language reduction, punycode,
                                                                 network requests Orbverse makes, build age)
```

Lock-icon bubble (page info, DESIGN §2.1/§3.1 `SiteSecure`): site name + connection line; **"Protections for this site" master switch**; rows (only when relevant): "Ads and trackers: 23 blocked" (ADBLOCK-PLAN), "Fingerprinting: Standard ▾", "Cookies from other sites: Blocked ▾", "Extra protection: On · Trust this site", "Forget this site when I close it"; then permissions (Chromium) and "Site settings ›". Turning the master switch off reloads the page and writes `orbverse-protections.all=false`.

---

## 16. Default settings table: Orbverse vs Chrome vs Brave vs Edge

Chrome = Chromium 159 defaults [V where read]; Brave and Edge from public knowledge, **all [U]** (their docs were not reachable from this session).

| Setting | Orbverse (planned) | Chrome 159 | Brave [U] | Edge [U] |
|---|---|---|---|---|
| Third-party cookies | Block (+ per-site allow) | Allow (block in Incognito) | Block | Allow (tracking prevention Balanced blocks known trackers) |
| Storage partitioning | On | On [V] | On (+ ephemeral 3P storage) | On |
| Bounce-tracking mitigation | On | On (acts when 3PC blocked) [V] | On + debouncing | On [U] |
| Tracking-param stripping | On (built-in list) | No | On | No |
| Ad/tracker blocking | On (ADBLOCK-PLAN) | No (Better Ads only) | On | Tracking prevention lists |
| HTTPS | Balanced; Strict-public in Private | Balanced auto-enabled [V] | Upgrade; strict optional | Automatic HTTPS [U] |
| DoH | Automatic + Quad9 (proposed) | Automatic (same-provider upgrade) | Automatic | Automatic |
| WebRTC IP policy | Default public interface only | Default (mDNS hides local IPs) [V] | Default/“public interface only” [U] | Default |
| Fingerprinting | Farbling Standard | None (some Incognito features [U]) | Farbling Standard | Blocks known fingerprinter scripts |
| UA-CH high entropy | Reduced values | Full on request | Reduced | Full |
| JIT on unfamiliar sites | Optimiser off (Balanced) | Allowed (block-unfamiliar off unless ESB experiment) [V] | Allowed [U] | Enhanced security mode Balanced? (consumer default [U]) |
| Site isolation | Site + origin-keyed | Site [V] | Site | Site |
| Phishing/malware | Local open lists + Quad9 | Google Safe Browsing | Google SB via Brave proxy | Microsoft SmartScreen |
| MOTW / SmartScreen on downloads | On | On | On | On |
| Dangerous file warnings | Offline file-type policy | SB + file type | SB + file type | SmartScreen + file type |
| Password saving | On (local, DPAPI) | On (DPAPI + ABE) | On | On |
| Breach check | HIBP k-anon (weekly/on demand) | Google (on) | [U] | Microsoft Password Monitor |
| Password generator | On | On (signed-in) | On | On |
| Quiet notification prompts | On | Adaptive | [U] | Quiet requests option |
| Disruptive notification revocation | On (restored) | On [V] | [U] | [U] |
| Unused permission revocation | On | On | [U] | [U] |
| Preloading | Per SPEED-PLAN (privacy-safe) | Standard (ungoogled: off [V]) | [U] | Standard |
| DNT / GPC | GPC on, DNT off | Off | GPC on | DNT off |
| Search suggestions | Owner decision (D8) | On | On | On |
| Telemetry / crash upload | None | Opt-in/out | Opt-in P3A | On |

---

## 17. Data that Chromium normally updates through Google — replacement plan

ungoogled kills the component updater (C7). Inventory and plan:

| Data | Effect when frozen | Plan |
|---|---|---|
| HSTS preload + static pins (compiled) | Off 70 days after build date [V] | Release cadence (§18) + build-age guard A1 |
| CT log list (compiled + component) | CT enforcement relies on a timely list [U exact rule, likely the same 70-day window] | Same |
| Chrome Root Store (compiled + PKI-metadata component) | Root removals/additions arrive only with releases | Same; distrust events are usually also pushed in code by Chromium |
| CRLSet (component only) | **No CRLSet at all** → revoked intermediate/leaf certs not blocked (Chromium does not do online OCSP/CRL by default) | Phase 2: CI job fetches the current CRLSet (via public tools such as `agl/crlset-tools` [U licence]) and publishes it signed in the Orbverse data repo; browser installs it into `CertificateRevocation/` through the CRLSet installer's file-loading path [U]. **Licence of Google's CRLSet data unknown [U] → legal check L4.** Alternative: rely on releases (Chromium also ships hard-coded blocklists for major incidents [U]) |
| File-type policies | 414-type list frozen per build — fine | Compiled resource per release |
| SSL error assistant (captive portal / MITM software data) | Frozen compiled default [U] | Release cadence |
| zxcvbn data | Weak-password detection missing [U] | Bundle (SEC-P4) |
| Related Website Sets, masked-domain list, privacy-sandbox attestations | Not needed (we block 3PC, no Privacy Sandbox) | None |
| Extension blocklist (Omaha) | Known-malicious extensions not disabled | Accept; document; consider a small signed Orbverse extension blocklist in the data repo later (A14) |
| Subresource-filter ruleset | Chromium's ad-tagging filter absent | Adblock engine replaces it (ADBLOCK-PLAN) |
| Origin trials keys / public key | Frozen | Fine |

---

## 18. Security update pipeline and time-to-patch SLA

### 18.1 Today's chain (all delays add up)
Chrome stable security release → ungoogled-chromium tag (typically 1–7 days later [U: measure from their release history]) → ungoogled-chromium-windows tag (+0–7 days [U]) → Orbverse rebase (minutes for security minors, PLAN §2.4 step 6) → **relay build 1.5–3 days** → smoke test → **Microsoft Store certification** (hours to ~3 business days [U]) → users' Store auto-update (usually within a day [U]).

Expected total today: **~5–15 days** behind Chrome.

### 18.2 Targets (SLA, published on the Security page)
| Class | Target from Chrome stable release to Store submission | Target to users |
|---|---|---|
| In-the-wild exploited (Chrome release notes say "exploit … exists in the wild") | ≤ 4 days | ≤ 7 days |
| Critical/High CVEs | ≤ 7 days | ≤ 10 days |
| Routine minor | ≤ 14 days | ≤ 21 days |
| Major version (every 4 weeks) | ≤ 21 days | ≤ 28 days |

### 18.3 How to hit them
1. **Watcher job** (cheap Ubuntu cron, hourly): polls the Chromium versions JSON for Windows stable (`chromiumdash` API [U URL, allowed host?]) and ungoogled/ungoogled-windows tags via GitHub API; opens an issue + starts the pipeline.
2. **Fast path around upstream lag**: for a security minor (`159.0.8154.112` → `.130`), try applying ungoogled `159.0.8154.112-1` + Windows patches + Orbverse patches to the **new Chromium tarball** directly (patch-check job, ~1 h). If clean, start the relay build at once; ungoogled's own tag later is diffed and any differences pulled in at the next release. Risk: an ungoogled change needed for the new minor is missed (rare for minors; compile/smoke test catches most).
3. **Pre-warmed relay**: security builds skip nothing but should use `-mx=1` stage compression and the measured optimum stage timeout (PLAN §3.4) to shave hours.
4. **Store**: submit as soon as the smoke test passes; keep the Store listing's "What's new" template ready; use Partner Center API automation where possible [U, needs credentials — owner].
5. **Private repo risk (PLAN R15)**: security rebuilds need free minutes → decide before going private (owner O10).
6. **Disclosure**: About page shows "Based on Chromium 159.0.8154.130 · Chrome released this version on 2027-01-05" (date from the watcher, compiled into the build as a string) and a public table of lag per release.

---

## 19. Security test plan (CI + manual)

### 19.1 CI (after the relay build, Windows runner, extends PLAN §9.2 smoke test)
| Test | Asserts |
|---|---|
| MOTW | `Zone.Identifier` stream with `ZoneId=3` on a downloaded `.exe` |
| Download danger | `.exe` w/o gesture → dangerous; `.txt` → safe |
| HTTPS | upgrade of `http://example.com`; interstitial on an HTTP-only host (network-dependent; mark flaky-tolerant) |
| DoH | net-log shows DoH to the template host |
| Familiarity | fresh origin renderer has optimiser flags off (Balanced) / `--jitless` (Strict) via process command line |
| Query stripping | `?fbclid=` removed |
| Farbling | canvas hash differs across two local origins, equal within one |
| Threat list | test entry → interstitial |
| Prefs | `chrome://prefs-internals` [U page availability] / `Preferences` JSON values match the defaults table |
| GN args | `v8_enable_sandbox` true, `safe_browsing_mode=0`, `is_official_build` (A8) |
| Flags | `chrome://flags` has no `disable-encryption` entry (Store build) |
| privacytests.org suite | run subset; publish JSON (S4) |

### 19.2 Manual (add to `docs/TESTING.md`, ~15 min per release)
Video call (Meet/Teams/Discord); bank and UPI/payment sites (Indian banks with 3-D Secure iframes); Google/Microsoft sign-in with 3PC blocked; Figma/Docs first visit (Balanced); router page over HTTP; captive portal (phone hotspot with login page if available); download + run unsigned exe (SmartScreen appears); password save/generate/Windows Hello; Checkup with a known-breached test password; CreepJS/Cover Your Tracks screenshots; Indic-script pages in Strict fingerprinting (fonts).

---

## 20. Speed summary (details in `docs/SPEED-PLAN.md`) and the speed cost of security features

### 20.1 Speed items (owned by SPEED-PLAN; one line each, no functionality loss)
1. **Adblock** (ADBLOCK-PLAN): largest real-world gain (fewer requests, less JS).
2. **Build flags**: keep `is_official_build`, ThinLTO, `chrome_pgo_phase=2` (Chromium's PGO profiles) [V `flags.windows.gn`]; default build stays baseline x86-64 (runs on every Windows 10/11 x64 CPU); an AVX2 variant only if benchmarks show a real gain and the Store can serve CPU-specific packages [U] — Thorium-style flags are SPEED-PLAN's call.
3. **Tab sleeping / Memory Saver**: never sleep tabs with audio, camera/mic, screen share, unsent form input, pinned tabs, or user "never sleep" sites.
4. **Fast startup**: ungoogled already removes Google background services.
5. **Privacy-safe preloading**: ungoogled sets preloading off [V]; SPEED-PLAN decides standard preloading/speculation rules with metered-connection pause. Security note: prefetch of cross-site pages must not send cookies (Chromium's private prefetch proxy is Google-only and absent), and preloads must respect the threat lists and HTTPS-First.
6. **Benchmarks in CI**: Speedometer 3, JetStream 2, MotionMark, startup, memory, with regression gates.

### 20.2 Speed cost of security features (for SPEED-PLAN's benchmark matrix)

| Feature | Cost | Where it shows | Mitigation / how to benchmark |
|---|---|---|---|
| Site isolation (Chromium default) | ~10 % more memory in Chromium's published measurements (Reis et al., USENIX Security 2019 [U figure]) | Many-tab memory | Accept; Memory Saver |
| Origin-keyed processes | More processes on multi-subdomain sites (+5–15 % renderer memory on those sites [U]) | Memory | Measure 10-tab set incl. Google/Microsoft properties; drop if > 10 % overall |
| Enhanced security Balanced (optimiser off on unfamiliar) | Slower JS on first visits only | JetStream/Speedometer on a fresh origin | Benchmark origin must be familiar for headline numbers; report both |
| Enhanced security Strict (JIT-less + Wasm interpreter) | Large JS/Wasm slowdown on unfamiliar sites | same | Opt-in only |
| JIT/optimiser exception isolation | Extra process per exception origin [V] | Memory | Accept |
| DoH | One extra TLS connection; ±5–20 ms on uncached lookups [U] | Page load cold | Measure page-load with DoH on/off from two regions |
| Partitioned HTTP cache (if enabled) | Fewer cross-site cache hits | Page load | Small [U]; measure |
| Farbling | µs per readback call | Canvas-readback-heavy apps | Rate guard; MotionMark unaffected (no readback) |
| Threat-list lookup (engine) | µs per navigation | none | — |
| Query stripping | µs per navigation; may skip a redirect | none | — |
| HTTPS upgrades | One failed attempt + fallback (≤ 3 s) for HTTP-only sites | rare | Chromium's upgrade cache |
| HIBP | Network only during checks | none | Background, jittered |
| 3PC blocking, adblock | Faster | — | — |

---

## 21. Patch breakdown, effort, ordering and milestones

Effort: S < 2 days, M ≤ 1 week, L ≤ 3 weeks (patch-writing time; each CI build adds 1.5–3 days of calendar time). Series location: `patches/orbverse/security/`, `privacy/`, `passwords/`, appended after M1 UI patches and workspaces/profiles (WORKSPACES-PROFILES-PLAN §15). New files in `src/` (T0).

### 21.1 Full list

| # | Patch / change | Files touched (existing) | New files | Effort | Risk | Milestone |
|---|---|---|---|---|---|---|
| T0 | new-file overlay tooling (from WORKSPACES-PROFILES-PLAN §14) | `scripts/apply_orbverse.py`, `scripts/check_patches.py` | — | S | L | S0 |
| T1 | ungoogled skip list | `build.py`, `scripts/check_patches.py`, new `patches/ungoogled-skip.list` | — | S | L | S0 |
| SEC-D0 | pref defaults: password save on, WebRTC policy, quiet notifications, ask-where-to-save off, JS-optimiser-unfamiliar on, DoH automatic + template | `chrome/browser/prefs/browser_prefs.cc` (2 hook lines) | `orbverse_pref_defaults.{h,cc}` | S | L | S0 |
| SEC-F0 | feature defaults: `kOriginKeyedProcessesByDefault`, `kReduceAcceptLanguage(HTTP)`, `kDnsOverHttpsUpgrade`, (eval) all-surfaces unused revocation | `content_features.cc`, `services/network/public/cpp/features.cc`, `components/permissions/features.cc` | — | S | L | S0/S4 |
| SEC-E1 | familiarity without SB + default-pref read | `site_familiarity_fetcher.cc`, `site_familiarity_utils.cc` | — | S | L | S0 |
| SEC-D2 | offline file-type policies | `download_target_determiner.cc`, `chrome_download_manager_delegate.cc`, `chrome/browser/download/BUILD.gn`, file_type_policies BUILD [U] | — | M | M | S0 |
| SEC-P5 | hide `disable-encryption` flag | `ungoogled_platform_flag_entries.h` (ungoogled file) | — | S | L | S0 |
| SEC-A1 | build-age guard | upgrade notification / app menu (D10 card) | `build_age_guard.{h,cc}` | S | L | S1 |
| SEC-H1 | HTTPS Strict-public in Private windows + 3-way UI | `https_upgrades_util.{h,cc}`, `https_upgrades_interceptor.cc`, settings | — | S | M | S1 |
| SEC-N1 | DoH providers + UI | `doh_provider_entry.cc`, settings `secure_dns` | — | S | L | S1 |
| SEC-PR1 | `orbverse-protections` website setting + bubble master switch (shared with ADBLOCK-PLAN) | `content_settings_types.mojom`, `website_settings_registry.cc`, `enums.xml`, page info | `orb_protections.{h,cc}` | M | M | S1 |
| SEC-PM1 | restore disruptive notification revocation | `revoked_permissions_service.cc` | — | S | M | S1 |
| SEC-T1 | query-param stripping throttle | `chrome_content_browser_client.cc` (registration) | `query_filter/*` + unittest | M | L | S2 |
| SEC-TL1 | threat-list interstitial + navigation hook | `chrome_content_browser_client.cc`, interstitial resources grd | `threat_list/*`, interstitial page | L | M | S2 |
| SEC-TL2 | security-list config/updater integration | ADBLOCK-PLAN updater | config | S–M | M | S2 |
| SEC-A3 | Global Privacy Control | `net` request headers (`ChromeContentBrowserClient` / `PrivacySandbox`-free path), Blink `navigator` IDL | small | S | M | S2 |
| SEC-A4 | clear-on-exit + forget-site UI | settings, page info | — | S | L | S2 |
| SEC-P2 | password generation for local profiles | `password_feature_manager_impl.cc` | — | S | L | S3 |
| SEC-P3 | HIBP leak check | password manager glue, checkup UI | `orbverse/pwned_passwords_checker.*` | L | M | S3 |
| SEC-P4 | bundled zxcvbn data | resources [U] | data files | S–M | M | S3 |
| SEC-P6 | Windows Hello first-save offer | password bubble controller | — | S | L | S3 |
| SEC-FP1 | farbling seed service + plumbing | renderer prefs mojom, `render_process_host`/renderer prefs [U] | `farbling/*` (browser) | M | M | S4 |
| SEC-FP2 | farbling canvas/WebGL/audio/rects (replaces ungoogled bromite noise via T1) | Blink canvas, webgl, webaudio files | `core/orbverse/farbling*` | M | M | S4 |
| SEC-FP3 | UA-CH reduction + hardwareConcurrency buckets | `navigator_ua_data.cc`, UA metadata, `navigator_concurrent_hardware.cc` [U] | — | S–M | M | S4 |
| SEC-E2 | Strict JIT-less on unfamiliar | `chrome_content_browser_client.cc`, `render_process_host_impl.cc` | — | M | M | S4 |
| SEC-E3 | Enhanced security UI (settings + bubble "Trust this site") | settings `v8_page.ts`, page info | — | M | M | S4 |
| SEC-FP4 | fonts allowlist (Strict) | Blink font matching (Windows) [U] | allowlist data | L | H | S5 |
| SEC-FP5 | screen values (Strict) | `screen.cc` [U] | — | S | M | S5 |
| SEC-A7 | network-service sandbox evaluation | feature flips | — | M (tests) | M–H | S5 |
| SEC-CRL | CRLSet via data repo (after legal) | CRLSet installer path [U] | fetcher | M | M | S5 |

**Count:** 2 tooling changes + **27 Chromium changes** (≈ 22 `.patch` files + 5 new-file modules: pref defaults, protections, query filter, threat list, HIBP checker, farbling). **Patch-writing ≈ 11–15 weeks** for one person; **6–8 CI build cycles** (one per milestone plus fix-up builds).

### 21.2 Milestones (biggest impact first)

| Milestone | Content | Impact | Builds |
|---|---|---|---|
| **S0 — Undo the damage (1–2 weeks)** | T0, T1, SEC-D0, SEC-F0 (origin keyed off until S4 measurement; Accept-Language, DoH-upgrade on), SEC-E1, SEC-D2, SEC-P5 | MOTW/SmartScreen/Defender back; dangerous file warnings; passwords saved; calls work; DoH on; Enhanced security Balanced real | 1–2 |
| **S1 — Control and honesty (2 weeks)** | SEC-A1, SEC-H1, SEC-N1, SEC-PR1, SEC-PM1, update fast path (CI), Security page, disclosure policy | One escape hatch everywhere; build-age safety; faster patches | 1 |
| **S2 — Anti-tracking and anti-phishing (3 weeks)** | SEC-T1, SEC-TL1, SEC-TL2 (after licence check L2), SEC-A3, SEC-A4 | Phishing/malware blocking, link cleaning, GPC | 1–2 |
| **S3 — Passwords (2–3 weeks)** | SEC-P2, SEC-P3, SEC-P4, SEC-P6 | Generator, breach check, Hello | 1 |
| **S4 — Anti-fingerprinting + Strict security (3–4 weeks)** | SEC-FP1–FP3, SEC-E2, SEC-E3, origin-keyed processes on after measurement, privacytests in CI | Farbling Standard; Strict level | 1–2 |
| **S5 — Hardening (later)** | SEC-FP4, SEC-FP5, SEC-A7, SEC-CRL, ABE investigation | Strict fonts/screen; sandbox; revocation | 1–2 |

Ordering with other plans: S0 can land right after M1 (independent files). S1's SEC-PR1 must be designed together with ADBLOCK-PLAN's shields UI. S2 depends on the adblock engine landing first (or the fallback checker).

---

## 22. Risk register

| # | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| SR1 | Restoring file-type warnings is more invasive than expected (ungoogled edits many download files) | M | M | Do SEC-D2 early; keep diff minimal; patch-check catches rejects |
| SR2 | Why ungoogled-windows added the "no warning" patch is unknown — maybe a crash or a warning on every file without SB | M | M | Test a matrix of file types in S0 smoke; read ungoogled-windows history/issues [U] |
| SR3 | Licence: bromite-derived ungoogled patches GPL (C9) | M | **H** (closed-source distribution) | Legal opinion L1; replace with clean code (SEC-FP2) and skip via T1; field-trial patch: replace with our own one-liner |
| SR4 | Phishing list terms forbid commercial use | **H** | M | Only ship lists cleared in §23; Quad9 DoH + MOTW still give protection; consider paid feed later |
| SR5 | List false positive blocks a major site | M | H | Sanity check, top-sites exact-rule-only, kill switch, "Continue" always available |
| SR6 | Enhanced security Balanced makes first visits to heavy apps slow → "Orbverse is slow" reviews | M | M | Top-sites allowlist; engagement threshold; clear "Trust this site"; measure |
| SR7 | Farbling breaks a bank's device check → extra OTPs | M | L–M | Per-site off; known list of finance domains defaulting to fp=off? (no: fingerprint value there is high; document instead) |
| SR8 | Fonts allowlist breaks Indic/CJK rendering | M | **H** (core market) | Strict only; include every Windows script font; test matrix |
| SR9 | DoH automatic semantics differ from assumption (no fallback with templates) | L–M | M | Verify in S0 against 159 `secure_dns_config`/resolver code; fall back to "Your internet provider" default |
| SR10 | MSIX container changes MOTW or quarantine behaviour | L–M | M | Test MSIX build early (PLAN R16) |
| SR11 | Update lag exceeds SLA (upstream stall, CI limits, Store delays) | M | **H** | Fast path, watcher, public lag table, R15 decision |
| SR12 | Build older than 70 days silently disables HSTS preload/pins | L (if releases flow) | H | A1 guard |
| SR13 | HIBP terms change or rate limits | L | M | Endpoint configurable; feature degrades gracefully |
| SR14 | Network-service sandbox breaks VPN/AV/proxy users | M | M | Evaluate only; off by default unless tests are clean |
| SR15 | `orbverse-protections` duplicates ADBLOCK-PLAN's per-site setting | M | M | O1: one owner, one type |
| SR16 | Marketing "most secure" claims without proof → Store / legal complaints | M | M | §3 wording rule |
| SR17 | Origin-keyed processes increase memory noticeably | M | L–M | Measure; keep off if > 10 % |
| SR18 | Brave/Vanadium/Cromite code copied by mistake | L | H | Review rule: no copy from GPL/MPL sources; cite design inspiration only |

---

## 23. Licence and terms table for every external list, API and code source

All external pages were unreachable from this session → every terms entry is **[U]** and must be checked by the owner (or counsel) on the date of use; record URL + date + screenshot in `docs/LICENCES-REVIEW.md` (new, later).

| # | Source | Use | Licence / terms (as understood) | Commercial OK? | Action |
|---|---|---|---|---|---|
| L0 | Chromium | base | BSD-3-Clause + third-party notices [V] | Yes | Notices (PLAN D9) |
| L0b | ungoogled-chromium, -windows | patches | BSD-3-Clause [V LICENSE] | Yes | Notices |
| L1 | Bromite-derived patches inside ungoogled (`extra/bromite/*`, `core/bromite/*`) | already compiled into Orbverse | Bromite patches GPL-3.0 [U] | **Unclear** | Legal opinion; replace (SR3) |
| L1b | Cromite | ideas only | GPL-3.0 [V LICENSE] | Not for copying | No code reuse |
| L1c | GrapheneOS Vanadium | ideas only | GPL-2.0-only with notes [V LICENSE] | Not for copying | No code reuse |
| L1d | brave-core | ideas; maybe files | MPL-2.0 [V headers] | Yes, but copied files stay MPL and their source must be published | Prefer clean implementation |
| L1e | Thorium | build-flag ideas (SPEED-PLAN) | BSD-3 [U] | Yes | — |
| L2a | URLhaus / ThreatFox (abuse.ch) | malware URLs | CC0 historically [U]; Auth-Key + commercial terms (Spamhaus) [U] | **[U] likely restricted** | Check `abuse.ch` terms |
| L2b | PhishTank | phishing URLs | Free, registration [U] | [U] | Check |
| L2c | OpenPhish Community | phishing URLs | [U] possibly non-commercial | **[U]** | Check |
| L2d | Phishing Army | phishing domains | CC BY-NC 4.0 [U] | **No** | Exclude |
| L2e | Phishing.Database | phishing domains | MIT [U] | Yes [U] | Candidate |
| L2f | malware-filter (curbengh) | adblock-syntax lists | MIT code; data per upstream [U] | Per upstream | Check each upstream |
| L2g | HaGeZi TIF | domains | GPL-3.0 [U] | Runtime fetch by user's browser; redistribution would need GPL compliance | Runtime fetch only |
| L2h | Google Safe Browsing API | — | Non-commercial only; Web Risk paid [U] | **No** | Excluded |
| L3 | HIBP Pwned Passwords range API | breach check | Free, no key; data CC BY 4.0 (attribution) [U] | Yes [U] | Attribution line |
| L3b | zxcvbn data | weak passwords | MIT [U] | Yes | Notice |
| L4 | Google CRLSet / CT log list data | revocation, CT | [U] | **[U]** | Legal check before re-hosting |
| L5 | Quad9 / Cloudflare / Mullvad / AdGuard DoH | DNS | Public resolvers; ToS [U]; Chromium already lists most [V] | User's choice [U] | Check Quad9/AdGuard ToS for being a default |
| L6 | Tranco (or other) top-sites list | familiarity allowlist | [U] | [U] | Check or skip |
| L7 | privacytests.org suite | CI tests | [U] (open source) | Internal use | Check |
| L8 | Speedometer / JetStream / MotionMark | CI benchmarks | BSD-style (WebKit) [U] | Yes | SPEED-PLAN |
| L9 | AdGuard URL Tracking filter / ClearURLs rules | optional removeparam | GPL-3.0 / LGPL-3.0 [U] | Runtime fetch only | Optional |
| L10 | crlset-tools (agl) | CI CRLSet fetch | [U] | [U] | Check |

---

## 24. Open questions for the owner

1. **O1** — One per-site setting (`orbverse-protections`) and one shields/protections bubble shared with ADBLOCK-PLAN? (Recommended: yes; the adblock plan owns the engine and list updater, this plan owns the setting.)
2. **O2** — Default DoH provider: Quad9 (malware blocking, non-profit), Cloudflare (speed), Mullvad (privacy), or ask at first run?
3. **O3** — Breach check default: weekly automatic background check of saved passwords via HIBP, or only when the user asks? On-sign-in check stays off?
4. **O4** — Windows Hello before filling passwords on by default when available?
5. **O5** — Re-enable FedCM ("Sign in with…" without third-party cookies)? Recommended yes.
6. **O6** — Investigate an MSIX packaged elevation service for App-Bound Encryption (needs Store restricted-capability approval)?
7. **O7** — Captive-portal detection probes a Google URL that domain substitution breaks; switch the probe to a neutral host (e.g. the Orbverse data repo or a public "generate_204"-style endpoint) [U]?
8. **O8** — Replace the design's "Ask sites not to track you" (DNT) with Global Privacy Control, default on?
9. **O9** — Private windows: Strict fingerprinting and Strict-public HTTPS by default?
10. **O10** — How security rebuilds continue after the repo goes private (PLAN R15)?
11. **O11** — Budget for a one-time legal review of list terms and the Bromite licence question (L1, L2, L4)?
12. **O12** — Name of the feature in the UI: "Protections" (recommended, neutral) vs a brand name ("Orb Shield")?
13. **O13** — Is it acceptable that Orbverse makes background requests to list hosts and HIBP (disclosed, can be turned off)? This is the first time the product talks to third parties on its own.

---

## 25. Sources

Verified in this session (pinned trees in the repo or fetched files):
- ungoogled-chromium (pinned submodule, Chromium 159.0.8154.112): `patches/series`; `patches/extra/ungoogled-chromium/disable-download-quarantine.patch`; `patches/core/ungoogled-chromium/move-js-optimizer-unfamiliar-sites.patch`; `patches/core/ungoogled-chromium/doh-changes.patch`; `patches/core/ungoogled-chromium/fix-building-without-safebrowsing.patch`; `patches/core/ungoogled-chromium/block-requests.patch`; `patches/extra/ungoogled-chromium/add-flag-for-disabling-jit.patch`; `patches/extra/ungoogled-chromium/default-webrtc-ip-handling-policy.patch`; `patches/extra/ungoogled-chromium/enable-certificate-transparency-and-add-flag.patch`; `patches/extra/inox-patchset/0006-modify-default-prefs.patch`; `patches/extra/bromite/*`; `docs/flags.md`; `docs/default_settings.md`; `flags.gn`. Upstream: https://github.com/ungoogled-software/ungoogled-chromium
- ungoogled-chromium-windows (vendored): `patches/ungoogled-chromium/windows/windows-disable-encryption.patch`, `windows-disable-download-warning-prompt.patch`, `flags.windows.gn`. Upstream: https://github.com/ungoogled-software/ungoogled-chromium-windows
- Chromium 159.0.8154.112 (https://github.com/chromium/chromium/tree/159.0.8154.112):
  `chrome/browser/site_protection/site_familiarity_utils.cc`, `site_familiarity_fetcher.cc`;
  `chrome/browser/chrome_content_browser_client.cc` (`IsJitDisabledForSite`, `AreV8OptimizationsEnabledForSite`, `WillComputeSiteForNavigation`, `CreateProcessSelectionDeferringConditionsForNavigation`);
  `content/browser/renderer_host/renderer_sandboxed_process_launcher_delegate.cc`;
  `components/content_settings/core/browser/content_settings_registry.cc`; `components/content_settings/core/common/features.cc`;
  `components/safe_browsing/core/common/features.cc`; `content/public/common/content_features.cc`; `chrome/common/chrome_features.cc`; `net/base/features.cc`; `services/network/public/cpp/features.cc`; `third_party/blink/common/features.cc`; `components/permissions/features.cc`;
  `chrome/browser/ssl/https_upgrades_util.cc`, `https_upgrades_interceptor.cc`;
  `net/dns/public/doh_provider_entry.cc`; `net/http/transport_security_state.cc`;
  `components/services/quarantine/quarantine_win.cc`; `chrome/browser/download/download_target_determiner.cc`; `components/safe_browsing/content/resources/download_file_types/download_file_types.asciipb`;
  `chrome/browser/os_crypt/app_bound_encryption_provider_win.cc`, `app_bound_encryption_win.cc`; `chrome/elevation_service/BUILD.gn`;
  `components/password_manager/core/browser/password_feature_manager_impl.cc`; `components/password_manager/core/common/password_manager_features.cc`;
  `sandbox/policy/features.cc`, `sandbox/policy/win/sandbox_win.cc`; `chrome/browser/preloading/preloading_prefs.h`; `third_party/blink/public/common/peerconnection/webrtc_ip_handling_policy.h`.
- brave-core (https://github.com/brave/brave-core, master at time of reading): `third_party/blink/renderer/core/farbling/brave_session_cache.{h,cc}`, `components/query_filter/browser/query_filter_data.cc`, `components/debounce/core/browser/debounce_rule.cc`.
- Cromite (https://github.com/uazo/cromite): `LICENSE`, `build/patches/` names incl. `Multiple-fingerprinting-mitigations.patch`, `Enable-network-isolation-features.patch`, `Enable-StrictOriginIsolation-and-SitePerProcess.patch`, `JIT-site-settings.patch`, `Fonts-fingerprinting-mitigation.patch`, `Add-webRTC-site-settings.patch`.
- GrapheneOS Vanadium (https://github.com/GrapheneOS/Vanadium): `LICENSE`, `patches/` names incl. `0126`, `0130`, `0131`, `0134`, `0135`, `0168`, `0210`, `0211`, `0222`, `0233`, `0238`, `0248`, `0249`, `0251`, `0261`.

Not reachable from this session (claims marked [U]; owner to verify):
- Microsoft Edge Enhanced Security Mode docs: https://learn.microsoft.com/en-us/deployedge/microsoft-edge-security-browse-safer
- Microsoft "Super Duper Secure Mode" post (2021): https://microsoftedge.github.io/edgevr/posts/Super-Duper-Secure-Mode/
- Have I Been Pwned API docs / terms: https://haveibeenpwned.com/API/v3#PwnedPasswords and https://haveibeenpwned.com/API/v3#AcceptableUse
- abuse.ch terms: https://abuse.ch/ (URLhaus/ThreatFox terms pages)
- PhishTank: https://phishtank.org/ ; OpenPhish: https://openphish.com/ ; Phishing Army: https://phishing.army/ ; Phishing.Database: https://github.com/mitchellkrogza/Phishing.Database ; malware-filter: https://gitlab.com/malware-filter
- Google Safe Browsing terms: https://developers.google.com/safe-browsing ; Web Risk: https://cloud.google.com/web-risk
- Brave privacy updates (farbling, query filter, debounce): https://brave.com/privacy-updates/
- Tor Browser fingerprinting design: https://2019.www.torproject.org/projects/torbrowser/design/ ; Mullvad Browser: https://mullvad.net/browser
- privacytests.org: https://privacytests.org/ and https://github.com/arthuredelstein/privacytests.org
- Site isolation cost: Reis, Moshchuk, Oskov, "Site Isolation: Process Separation for Web Sites within the Browser", USENIX Security 2019.
- Quad9 privacy policy: https://quad9.net/privacy/policy/

---

## Implementation status (security & privacy, phase 1 2026-12-27, phase 2 and 3 2026-12-28)

Patches: `patches/orbverse/security/0001…0012` (listed in `patches/series` under `# orbverse/security`, after `omnibox/0001`) and phase 2 `0013…0020` (a second block at the **end** of `patches/series`, so they apply on top of every other area), new files in `src-overlay/`. `python3 scripts/check_patches.py` passes (all patches dry-run + apply on the pinned 159 sources with the ungoogled hunks; 20 new `src-overlay/` files checked). **Nothing has been compiled yet**; the first CI build is the compile check (see "Compile-risk hotspots").

Depends on `patches/skip-upstream.txt` (tooling): `disable-download-quarantine` and `windows-disable-download-warning-prompt` are skipped, which restores Mark-of-the-Web (SmartScreen / Smart App Control / Defender scan via `IAttachmentExecute`) and lets download warnings show at all. 0001 is useless without the second skip.

Command ids: security owns 55300–55399; used: `IDC_ORB_TOGGLE_SITE_PROTECTIONS` 55301 (Alt+Shift+S, phase 3). Prefs: `orbverse.security.*` and `orbverse.protections.sites` (all registered in `orbverse_pref_defaults.cc`, names in `orbverse_security_prefs.h`).

### Done

| Plan item | Patch / files | Notes |
|---|---|---|
| D2/D4 offline file-type warnings, DownloadRestrictions 1/2/4 | `0001-download-file-type-policies` | Builds `file_type_policies` + `download_file_types.pb` with `safe_browsing_mode=0`; `GetDangerLevel()` uses it; danger level stored on the item again; `ShouldBlockFile()` restored. Escape hatch pref `orbverse.security.dangerous_download_warnings` (default on, no Settings UI yet). |
| D3 "Ask where to save" off | `0003` (pref default) | Also makes warnings work (a prompted path counted as approval). |
| E1/E2 Enhanced security "Balanced" | `0002-site-familiarity-without-safe-browsing` + `0003` | No SB allowlist ⇒ not familiar (was: everything familiar). `ComputeDefaultJavascriptOptimizerSetting()` honours the pref *default* (true). Familiar = engagement ≥ 10, first visit > 24 h, default search engine, user exception. |
| SEC-D0 safe defaults | `0003-safe-defaults`, `src-overlay/chrome/browser/orbverse/security/orbverse_pref_defaults.{h,cc}` | One table, defaults only (user choice and policy win): password saving on, Windows Hello before filling on (Chromium applies it only where biometrics were seen), WebRTC `default_public_interface_only`, quiet notification prompts (CPSS off: needs Google), "Ask where to save" off, JS optimiser blocked on unfamiliar sites. Logs instead of crashing if upstream renames a pref. |
| SEC-N1 DoH (defaults only) | `0004-doh-defaults` | Mode `automatic` + template `https://dns.quad9.net/dns-query` (owner O2 still open; change `kOrbverseDefaultDohTemplate`). Verified in 159 `StubResolverConfigReader`: automatic mode uses the templates and falls back to normal DNS; managed machines / parental controls still turn DoH off. `kDnsOverHttpsUpgrade` back on (used only when no template is set). |
| SEC-P5 hide `disable-encryption` | `0005-hide-disable-encryption-flag` | Hidden from chrome://flags via `ShouldSkipConditionalFeatureEntry()`; switch still works from the command line. The portable launcher must never pass it. |
| HTTPS-First defaults (§5) | none needed | Verified in 159: Balanced is auto-enabled (`kHttpsFirstBalancedModeAutoEnable`), and HTTPS-First in Incognito is on (`kHttpsFirstModeIncognito` + pref default true), which already behaves as the plan's "Strict-public" (warns on public HTTP, exempts non-unique hostnames because it is not the strict pref). ungoogled only removed the ESB pairing. SEC-H1 therefore needs no patch; only the 3-way Settings UI remains. |
| SEC-A1 build-age guard | `0006-build-age-guard`, `src-overlay/.../security/build_age_guard.{h,cc}`, strings in `src-overlay/chrome/app/orbverse_security_strings.grdp` | Chromium's own outdated-build detector is compiled out (`enable_update_notifications = is_chrome_branded`). Own bubble on the app-menu button (same API as `OutdatedUpgradeBubble`) after 45 days, at most daily (local-state `orbverse.security.build_age_warning_last_shown`); stronger text after 70 days. "Get update" opens `ms-windows-store://downloadsandupdates` (change `kBuildAgeUpdateUrl` if distribution changes). Started from `ChromeBrowserMainParts::PostBrowserStart()`. |
| SEC-PR1 per-site Protections + lock switch | `0007-protections-lock-switch`, `src-overlay/chrome/browser/orbverse/protections/`, `src-overlay/chrome/browser/ui/views/orbverse/` | See API below. Row "Protections for this site" + switch right under the site name in the page-info bubble (opened by the centred omnibox's lock); toggling writes the setting and reloads. |
| SEC-T1 tracking-parameter stripping | `0008-strip-tracking-params`, `src-overlay/.../security/query_filter/` | Orbverse's own list (fbclid, gclid, dclid, gbraid, wbraid, msclkid, mc_eid, igshid, yclid, twclid, ttclid, HubSpot, Marketo, Omeda, Vero, Rakuten, Drip, Squarespace, Openstat, Wicked; `ref_src`/`ref_url` on x.com/twitter.com); `utm_*` only with `orbverse.security.strip_utm_params`. Primary main frame, cross-site or browser-started, not POST/back-forward/reload; cancels and restarts with the cleaned URL. Pref `orbverse.security.strip_tracking_params` (default on) + Protections `kStripTrackingParams`. Unit test file included (not wired into a test target). |
| SEC-P2 generator for local profiles | `0009-password-generation-local-profiles` | `IsGenerationEnabled()` true without sync; saving must be enabled for the site. |
| SEC-PM1 disruptive notification revocation | `0010-disruptive-notification-revocation` | Restores `DisruptiveNotificationPermissionsManager` (engagement + local counts). Abusive (SB-list) manager stays off. Unused-permission revocation and one-time grants: Chromium defaults, kept. |
| SEC-P3 HIBP breach check | `0011-hibp-breach-check`, `src-overlay/.../security/passwords/pwned_passwords_leak_check_service.{h,cc}` | Implements `BulkLeakCheckServiceInterface`; `BulkLeakCheckServiceFactory` builds it. Range API, `Add-Padding: true`, no cookies, no username, per-run prefix cache, network error ⇒ `kNetworkError`. Password Checkup ("Check passwords") uses it on demand. |
| SEC-FP3 (part) fingerprinting Standard phase 1 | `0012-fingerprinting-standard-phase1` | Written from scratch, Blink feature `OrbverseFingerprintingStandard` (on): `hardwareConcurrency` rounded down to 2/4/8/16; WebGL `UNMASKED_RENDERER_WEBGL` keeps GPU family + D3D backend, hides model and PCI id (software renderers untouched). |

### Shared Protections API (for the adblock engine and every protection)

Header `chrome/browser/orbverse/protections/orbverse_protections.h`, GN target `//chrome/browser/orbverse/protections` (components-only deps, safe for any browser target). UI thread.

```cpp
namespace orbverse::protections {
enum class Feature { kAll, kAdsAndTrackers, kFingerprinting,
                     kStripTrackingParams, kSafetyLists };
inline constexpr char kSitesPref[] = "orbverse.protections.sites";
std::string GetSiteKey(const GURL& url);   // eTLD+1, or host; "" if not http(s)
bool IsEnabled(content::BrowserContext*, const GURL& top_level_url,
               Feature = Feature::kAll);
bool IsEnabled(const PrefService&, const GURL& top_level_url, Feature);
void SetEnabled(content::BrowserContext*, const GURL& top_level_url,
                bool enabled, Feature = Feature::kAll);
void ResetSite(content::BrowserContext*, const GURL& top_level_url);
std::vector<std::string> GetSitesWithExceptions(const PrefService&);
// Phase 3: flip kAll for the shown page and reload (Alt+Shift+S).
std::optional<bool> ToggleForWebContents(content::WebContents*);
}
```

* Always pass the **top-level** URL (also for subresources/iframes). Everything is ON unless the user turned it off; a feature is on only if the master switch and the feature are on.
* `kSafetyLists` (phishing/malware lists through the adblock engine, ADBLOCK-PLAN) ignores the other features' switches: only the master switch or its own key ("Open the site anyway" on the warning page) turns it off, so "Ads and trackers: off" never disables phishing protection.
* `GetSitesWithFeatureOff(prefs, feature)` (phase 2) lists the sites where a feature is off (used to send fingerprinting exceptions to renderers).
* Adblock: check `IsEnabled(context, top_url, Feature::kAdsAndTrackers)` per page; cache per site and observe `kSitesPref` with a `PrefChangeRegistrar` on `user_prefs::UserPrefs::Get(context)`. Private windows read the regular profile's choices and keep their own changes in memory only.
* Storage is a profile pref dict (`{site: {"all": false, "ads": false, ...}}`), not a new `ContentSettingsType` (plan §4.3): no enum/histogram churn and nothing in Site settings yet. The API hides this, so moving to a website setting later needs no caller change.
* The pref is registered by `orbverse::security::RegisterProfilePrefs()` (patch 0003); the adblock work must not register it again.

### Done in phase 2 (2026-12-28)

| Plan item | Patch / files | Notes |
|---|---|---|
| SEC-FP1 farbling seed | `0013-fingerprinting-farbling-seed`, `src-overlay/third_party/blink/renderer/core/orbverse/orbverse_farbling.{h,cc}`, `src-overlay/third_party/blink/public/web/web_orbverse_farbling.h`, `src-overlay/third_party/blink/renderer/core/exported/web_orbverse_farbling.cc` | Written from scratch. `RendererUpdater` (one per profile, so Private windows get their own) makes a random 128-bit session key and sends key + `orbverse.security.fingerprinting_level` + the sites where Protections or `Feature::kFingerprinting` are off (`orbverse::protections::GetSitesWithFeatureOff()`) to every renderer of the profile through a new `chrome::mojom::RendererConfiguration::SetOrbverseFarblingConfig()`; re-sent when the level or `orbverse.protections.sites` changes (existing processes pick it up live). Blink derives a per-site seed = SipHash-2-4(key, eTLD+1 of the **top-level** site): windows use `LocalDOMWindow::GetStorageKey().GetTopLevelSite()`, dedicated workers `top_level_frame_security_origin()`, other workers their own origin. Non-web schemes are never farbled. Until the first config arrives a process uses Standard with a random key (fails private). |
| SEC-FP2 readback noise | `0014-fingerprinting-farbling-readback` | Standard: 4–32 opaque pixels get one colour channel's lowest bit flipped, chosen from (seed, content hash), so repeated reads of the same drawing match; Strict: Chromium's own canvas-interventions `NoisePixels()` (±3 on every pixel) with the Orbverse seed. Hooks: `toDataURL()`/`toBlob()` (farbled copy of the snapshot), `OffscreenCanvas.convertToBlob()`, `getImageData()`, WebGL `readPixels()` (RGBA/UNSIGNED_BYTE), `AudioBuffer.getChannelData()`/`copyFromChannel()` and `AnalyserNode` float data (lowest 2 / 4 mantissa bits replaced by a keyed function of the other bits: idempotent, position-independent), `measureText()` (new `TextMetrics::OrbverseScale`, ±0.0003 % / ±0.003 %), `getClientRects()`/`getBoundingClientRect()` on elements and ranges (script-facing only). |
| SEC-FP3 client hints | `0015-client-hints-reduction` | `embedder_support::GetUserAgentMetadata()`: full versions → `<major>.0.0.0`, `platformVersion` → `10.0.0` (Windows 10) / `15.0.0` (Windows 11), model empty, wow64 false; architecture, bitness, form factors kept. Behind `OrbverseFingerprintingStandard` (global, not per site). |
| SEC-FP4 Strict fonts | `0016-fingerprinting-strict-fonts` | Strict only: CSS family matching (`CSSFontSelector`, `OffscreenFontSelector`) and `@font-face local()` see only fonts every Windows 10/11 has or installs with a display language (list in `orbverse_farbling.cc`: all Segoe/Sitka/Cascadia, Nirmala UI + every per-script Indic font, CJK incl. Meiryo/Yu/YaHei/JhengHei/Malgun, Arabic, Hebrew, Thai, Khmer, Lao, Ethiopic, Cherokee, Mongolian, Tibetan, Yi…). Generic families (the user's font settings) and web fonts are unaffected. |
| SEC-E2 Enhanced security Strict | `0017-enhanced-security-strict` | New `ContentBrowserClient::ShouldDisableJitWhereV8OptimizersAreDisabled()` (Chrome: `orbverse.security.enhanced_security_strict`, default off). Processes whose V8 optimisers are off (unfamiliar sites under Balanced, or a Site-settings block) become `--jitless` + ungoogled's `--wasm_jitless` (DrumBrake, built by ungoogled), so Chromium's sandbox adds ACG + CET. `IsSuitableHost()` compares the derived JIT policy so these processes are still reused for their sites (also fixes the same mismatch for ungoogled's `--disabling-javascript-optimization-disables-jit`). |
| SEC-TL1 warning page | `src-overlay/chrome/browser/orbverse/security/safety/` (`//chrome/browser/orbverse/security:safety_interstitial`), hook in `src-overlay/chrome/browser/orbverse/adblock/adblock_document_throttle.cc` + one BUILD dep | Committed `SecurityInterstitialPage` with Orbverse's own self-contained HTML (design error-page spec, `Dangerous.png`, dark/light): "Go back" (main), "Details" (list name, "Report a mistake to the list maintainer" → catalog homepage), "Open the site anyway (unsafe)" → `protections::SetEnabled(…, Feature::kSafetyLists, false)` + reload (in memory only in Private windows; undo in Settings or the lock menu). API for the ad blocker: `ShouldCheckSafetyLists()` (pref `orbverse.security.safety_lists_enabled` + Protections) and `ShowSafetyInterstitial()`. `kSafetyLists` now honours its own per-site key (plus the master switch), still ignoring "Ads and trackers". |
| SEC-TL2 lists | `src-overlay/components/orbverse_adblock/core/filter_list_catalog.cc` | Licence check below. URLhaus stays on; new `phishing-filter` security list appended **off** pending its sources' terms. uBO "Badware risks" (GPL-3.0, fetched at runtime, already on) also blocks phishing/scam hosts. |
| SEC-P3 breach-check switch | `0018-breach-check-setting` | `orbverse.security.breach_check_enabled` (default on); when off nothing is sent and Checkup reports that the check could not run (`kServiceError`). |
| A4 clear on exit | `0019-clear-on-exit` | `orbverse.security.clear_on_exit.{cookies,history,cache}` (default off) are added to the `ClearBrowsingDataOnExitList` policy list in `ChromeBrowsingDataLifetimeManager::ClearBrowsingDataForOnExitPolicy()`: Chromium deletes them when the profile's last window closes (keep-alive held) and retries at the next start if cut short. |
| D6 Private-window MOTW | none needed | Verified in 159 `download_item_impl.cc`: off-the-record downloads pass empty source/referrer URLs to `RenameAndAnnotate`, so `Zone.Identifier` gets `ZoneId=3` + `HostUrl=about:internet` and no referrer (with the quarantine skip, MOTW is written). |
| §15 Settings UI | `0020-privacy-settings-ui`, `src-overlay/chrome/browser/resources/settings/privacy_page/orbverse_privacy{,.html}.ts`, strings in `orbverse_security_strings.grdp` | Lit element `settings-orbverse-privacy` below "Site settings": Protections (fingerprinting Off/Standard/Strict, remove tracking from links, + utm_, sites with protections off with "Turn back on"), Security (warn about dangerous sites, Enhanced security + Strict sub-switch disabled while Balanced is off, Secure DNS On/Strict/Off + provider Quad9/Cloudflare/Mullvad/NextDNS, other templates show "Custom"), breach check, Delete when Orbverse closes (3 switches). Prefs allowlisted in `prefs_util.cc`. Uses standard rows/dropdowns, not yet the design's segmented pills. |

Ungoogled's Bromite-derived noise patches are **not skipped** (C9): skipping the two fingerprinting patches alone breaks `flag-max-connections-per-host.patch` (`bromite_flag_entries.h`); skipping all three `extra/bromite` patches applies cleanly but also drops the unrelated `--max-connections-per-host` flag, which Orbverse does not replace. Details and how to drop them in `patches/skip-upstream.txt`. Their flags stay off by default; Orbverse's farbling does not use their code.

#### Licence findings (phase 2, 2026-12-28)

| List | Source checked | Finding | Shipped as |
|---|---|---|---|
| URLhaus via malware-filter (`urlhaus-filter-agh-online.txt`) | README "License" of gitlab.com/malware-filter/urlhaus-filter (fetched) | List: CC0 + MIT; "URLhaus: CC0". abuse.ch's own pages (`abuse.ch`, `urlhaus.abuse.ch`) were **blocked by this machine's proxy**, so the CC0 claim is the redistributor's, not abuse.ch's text | On (security list, runtime fetch, not bundled). Re-check abuse.ch terms before release (L2a) |
| phishing-filter (malware-filter) | README of gitlab.com/malware-filter/phishing-filter (fetched) | List CC BY-SA 4.0; sources OpenPhish ("free of charge", terms.html not reachable), PhishTank ("free of charge", FAQ not reachable), IPThreat (CC BY-SA 4.0) | Catalog entry **off** with a TODO; turn on after reading OpenPhish/PhishTank terms |
| Phishing.Database (mitchellkrogza) | `LICENSE` on GitHub (fetched) | MIT | Not added: plain one-domain-per-line format; the bridge parses lists as adblock syntax, where a bare domain is a substring rule (false positives). Needs hosts-format support in the adblock bridge first |
| Phishing Army | not reachable | CC BY-NC 4.0 per plan [U] | Excluded |

### Done in phase 3 (2026-12-28, zero-cost items)

Patches `security/0021…0026`, a third contiguous block at the **end** of `patches/series`. `check_patches.py` passes; `python3 -m unittest discover -s scripts -p 'test_*.py'` passes (117 tests). **Not compiled yet.** Every Chromium API below was read at tag `159.0.8154.112` (raw.githubusercontent.com) unless marked [U].

| Plan item | Patch / files | Notes |
|---|---|---|
| A3 Global Privacy Control | `0021-global-privacy-control`, `orbverse_pref_defaults.cc`, `orbverse_privacy.html.ts` | [V] Chromium 159 already implements GPC: `Sec-GPC: 1` on navigations, prefetches and worker scripts (`content/browser/loader/browser_initiated_resource_request.cc`), subresources from the renderer, and `navigator.globalPrivacyControl`, all driven by `RendererPreferences::is_global_privacy_control_setting_enabled`, which `chrome/browser/renderer_preferences_util.cc` fills from the profile pref `universal_optout.enabled` only while `universal_optout::features::kUniversalOptOut` (on) and `kUniversalOptOutSettings` (off) are enabled. The patch turns `kUniversalOptOutSettings` on and makes the Blink runtime feature `GlobalPrivacyControlApi` `stable` (its generated `base::Feature` is then enabled by default, per the json5 header). Pref default true in `OverrideProfilePrefDefaults()`. Switch "Ask sites not to sell or share my data" in Settings > Privacy and security (Protections); Chromium's own switch also appears on the Third-party cookies page (`showUniversalOptOutSettings` is true while the pref is on). Pref changes reach open tabs live (`PrefWatcher` already watches the pref). Cost: one header. |
| CRLSet (§17) | **skipped**, nothing changed | [V] The browser side exists and is unchanged by ungoogled (`chrome/browser/component_updater/crl_set_component_installer.cc` → `content::GetCertVerifierServiceFactory()->UpdateCRLSet()`); a CRLSet file is unsigned inside, the component's CRX is signed by Google. [V] The only distribution channel is Google's component updater (Omaha, app id `hfnkpimlhhgieaddgfemjhofmfblmnib` = first 16 bytes of the SHA-256 in `kCrlSetPublicKeySHA256`, a–p encoded; agl/crlset-tools' `crlset fetch` also asks `clients2.google.com/service/update2/crx`). There is no component-updater-free, non-Google URL. Feeding it from the companion repo would need its workflow to call Google's update server every 6 h and to republish Google's data, whose redistribution terms were not found [U] (and `clients2.google.com` is blocked from this machine, so the fetch could not even be tested). Per the lane rule ("no Google services"), skipped. Owner option for later: allow the companion workflow (not the browser) to fetch it, after a lawyer reads Google's terms; the browser side would then be a ~100-line signed-file loader like the scriptlet resources. Revocation meanwhile: Chromium's built-in blocklist and short-lived certificates only. |
| O3 weekly breach check | `0022-weekly-breach-check` | [V] Safety Hub's `PasswordStatusCheckService` (created per profile at startup, desktop) already runs a background check through `BulkLeakCheckServiceFactory` = the HIBP service of `0011`, every `safety_check::features::kBackgroundPasswordCheckInterval` (2 days in 159, day-weighted random time). Now 7 days; the leak part is skipped while `orbverse.security.breach_check_enabled` is off (weak / reused checks are local and still run). Results show in Safety Hub / Password Checkup as before. Cost: one HTTPS request per distinct 5-hex prefix per week. |
| SEC-P4 zxcvbn | `0023-password-strength-warning`, `src-overlay/chrome/browser/orbverse/security/passwords/password_strength.{h,cc}`, `passwords/resources/` (data, MIT `LICENSE.txt`, `README.orbverse`), `scripts/make_zxcvbn_dicts.py` + test | [V] Chromium ships `third_party/zxcvbn-cpp` (MIT, `README.chromium`) and uses it for weak passwords (`password_manager::IsWeak`, score <= 2), but its word lists come from the component updater (`zxcvbn_data_component_installer.cc`), which never runs here, so zxcvbn only saw patterns. Orbverse bundles passwords (30k), surnames (10k), male/female names from rianhunter/zxcvbn-cpp `data/` at Chromium's documented revision (MIT [V]; underlying corpus / US Census terms [U]); the CC BY-SA-derived Wikipedia and Wiktionary lists are left out. 348 KB text, ~180 KB in `browser_resources.pak` (brotli). Loaded once per process on a BEST_EFFORT task (`zxcvbn::SetRankedDicts`), from Safety Hub's service and the save bubble. The Save/Update password bubble shows "This password is easy to guess. Change it on this site to a stronger one." while the typed password is weak; saving is unchanged. |
| SEC-P6 Windows Hello before revealing | none needed | [V] `PasswordsPrivateDelegateImpl::AuthenticateUser()` always asks the OS (`DeviceAuthenticatorWin`: Windows Hello, else the Windows password) on Windows before view / copy / edit / export of a saved password (only Linux skips it), and no ungoogled or Orbverse patch touches `passwords_private`, `device_reauth` or `password_manager_util_win`. Filling with Windows Hello is already on by default (`kBiometricAuthenticationBeforeFilling`, `0003`). |
| SEC-FP gaps | `0024-fingerprinting-gaps`, `orbverse_farbling.{h,cc}` | `AnalyserNode.getByteFrequencyData()/getByteTimeDomainData()`: lowest bit keyed on the other 7 (0 and 255 exact). `enumerateDevices()`: order after the system defaults ("default"/"communications" or the first device) shuffled per site (keyed Fisher–Yates); nothing changes without permission (one device per kind). WebGPU: a buffer written by `copyTextureToBuffer()` from an `rgba8unorm(-srgb)` / `bgra8unorm(-srgb)` texture gets 8–64 keyed lowest bits (opaque pixels, colour channels) on `getMappedRange()` of a READ mapping; idempotent (content hash ignores lowest bits, bits are set not flipped), so repeated maps agree. Same seed and per-site off switch as `0013`. WebGPU canvas `toDataURL()` was already covered by `0014`. |
| A19 forget site on close | `0025-forget-site-on-close`, `src-overlay/chrome/browser/orbverse/security/forget_on_close/`, `src-overlay/chrome/browser/ui/views/orbverse/orbverse_forget_site_row_view.{h,cc}` | Switch "Forget this site when I close it" in the lock-icon bubble under Protections (regular profiles only). Pref `orbverse.security.forget_on_close_sites` (list of site keys). A `WebContentsUserData` per tab (attached from the navigation-throttle registration, no throttle) counts tabs per site in a `BrowserContext` user-data map; 3 s after the last tab of a listed site closes or leaves it, `BrowsingDataRemover::RemoveWithFilter(COOKIES | DOM_STORAGE | CACHE, registrable-domain filter)`. The switch also sets the site's cookies to Chromium's session-only "Delete when Orbverse closes" (`[*.]site`), so a browser exit forgets it too; turning the switch off resets that exception only if it is still session-only. |
| Lock-switch shortcut | `0026-site-protections-shortcut`, `orbverse_protections.{h,cc}` (`ToggleForWebContents`) | `IDC_ORB_TOGGLE_SITE_PROTECTIONS` = 55301, **Alt+Shift+S** (free in 159's Windows table: Alt+Shift is used with A B C I N P R T W X Z, 1–9, PgUp/PgDn). Flips Protections for the active tab's site and reloads, like the bubble switch. Pages that handle the keys first keep them. |
| Safety lists without the ad blocker | `src-overlay/chrome/browser/orbverse/adblock/adblock_document_throttle.{h,cc}`, `adblock_list_updater.{h,cc}` | The warning-page throttle no longer requires the ad blocker to be on (globally or in Private windows); it still honours "Warn about dangerous sites" and the per-site switches. While the ad blocker is off the updater keeps refreshing the `security` catalog lists only (ads lists, custom lists and scriptlet resources wait). The engine was already loaded either way (`AdblockService::Start()` is unconditional). |

### Remaining (not implemented)

* Fingerprinting: screen values in Strict (SEC-FP5), CSS `font-family` on documents of other browsers' extensions; Strict as the default in Private windows (O9) is not set. WebGPU adapter info is Chromium's (vendor/architecture only by default [U]). Shared/service workers use their own origin's seed (a third-party worker is stable across top-level sites within one session). Overlapping partial `getImageData()` reads and `toDataURL()` of the same canvas get different noise (detectable as "noise present").
* Enhanced security: "Trust this site" row in the lock bubble (E6), top-sites familiarity allowlist (needs a licensed ranking), threat-listed sites never familiar (E5).
* Settings: design segmented pills instead of dropdowns; Chromium's own Secure DNS row (Security subpage) still shows its automatic/custom radios; Mullvad is not in Chromium's provider list (`doh_provider_entry.cc`), only in the Orbverse picker; HIBP attribution line in Password Checkup; "Warn about dangerous downloads" switch for `orbverse.security.dangerous_download_warnings`; "Ads and trackers" exceptions are listed but edited by the ad blocker's own UI.
* Safety lists: hosts-format lists; false-positive sanity checks of §12.5 (top-sites exact-rule-only, kill switch); MOTW `DANGEROUS_URL` verdict for downloads from listed hosts.
* **Windows Hello first-save offer** (SEC-P6 promo), **origin-keyed processes**, **network-service sandbox** (A7), **CRLSet** (§17, skipped: Google-only distribution, see phase 3).
* **Lock-switch details**: no per-feature rows; the Alt+Shift+S shortcut gives no on-screen confirmation besides the reload.
* Forget on close: no Settings list of forgotten sites yet (edit through the lock bubble; the session-only exceptions show in Site settings > Third-party cookies). A discarded (sleeping) tab whose WebContents is replaced counts as closed [U: in 159 discards may keep the WebContents].

### Compile-risk hotspots (first CI build)

1. `0001`: making `file_type_policies` and `download_file_types.pb` build with `safe_browsing_mode=0` (BUILD/grdp edits); `download_target_determiner.cc` now includes `file_type_policies.h` unconditionally.
2. `0007`: the page-info row (`RichControlsContainerView`, `PageInfoViewFactory::GetImageModel`, `kSecurityIcon` from `//chrome/app/vector_icons`) and the new GN deps between `page_info:impl` and `//chrome/browser/ui/views/orbverse:protections_row` (cycle-free by inspection only).
3. `0006`: `build_age_guard` is a dep of `//chrome/browser:browser` while `:core` (`chrome_browser_main.cc`) calls it without a GN dep (link-only; `gn check` is not run by `build.py`).
4. `0008`: `NavigationController::LoadURLParams` fields copied from the `NavigationHandle` (renderer-initiated restarts); `blink::mojom::Referrer` → `content::Referrer`.
5. `0011`: `crypto::hash::Hash(kSha1, …)` (SHA-1 marked deprecated in `crypto/hash.h`), `SimpleURLLoader`, `BulkLeakCheckServiceInterface` details.
6. `0012`: Blink `String::Utf8()` / `String::FromUTF8()` and `std::string` use inside `webgl_rendering_context_base.cc`.
7. New strings (`orbverse_security_strings.grdp`) have no translations; grit falls back to English.
8. `0013`: new mojom struct/method (any other `chrome::mojom::RendererConfiguration` implementation, e.g. test fakes, must add `SetOrbverseFarblingConfig`); `third_party/blink/renderer/core/orbverse/build.gni` rebased into `blink_core`; `web_orbverse_farbling.cc` added to `core/exported/build.gni` (BLINK_EXPORT). Blink `-Wunsafe-buffer-usage`: pointer-to-span conversions are wrapped in `UNSAFE_BUFFERS()`.
9. `orbverse_farbling.cc`: `BlinkSchemefulSite(scoped_refptr<const SecurityOrigin>)`, `KURL::ProtocolIsInHttpFamily()`, `PaintImage::readPixels()`, `UnacceleratedStaticBitmapImage::Create(sk_sp<SkImage>, ImageOrientation)`, `NoisePixels()`/`NoiseHash`/`NoiseToken` (canvas_interventions), `std::set`/`std::string` in Blink (allowed by the compiler; the Blink-style presubmit may complain).
10. `0014`: `v8::Isolate::TryGetCurrent()` + `CurrentExecutionContext()` in `audio_buffer.cc`; `BaseRenderingContext2D::GetTopExecutionContext()`; `UNSAFE_BUFFERS(base::span(data, n))` in `webgl_rendering_context_base.cc`.
11. `0017`: content public API addition (`content_browser_client.{h,cc}`), `OrbverseIsJitDisabledForSiteInfo()` in `render_process_host_impl.cc`.
12. Safety page: `SecurityInterstitialControllerClient` built with a null `SettingsPageHelper` and a `MetricsHelper` without history service; new target `//chrome/browser/orbverse/security:safety_interstitial` is a dep of the ad blocker (`:core`), depends on `//chrome/browser:browser_process` like the ad blocker does.
13. `0020` / `orbverse_privacy.ts`: TypeScript compiled by `build_webui` (`mirrorPref`, `PrefService.setPrefValue`, `settings-dropdown-menu .menuOptions`, `settings-toggle-button ?disabled`); unknown prefs only fail at run time (row stays empty).
14. `0021`: `runtime_enabled_features.json5` status change regenerates `features_generated.*` (any test expecting GPC off by default would fail, not the build). `components/universal_optout` is a new dep of `//chrome/browser/orbverse/security:prefs` (static_library `universal_optout`; check it doesn't pull a cycle through `//components/variations`).
15. `0022`/`0023`: `password_status_check_service.cc` includes Orbverse headers (`orbverse_security_prefs.h` header-only, `nogncheck`; `password_strength.h` with a real dep in `safety_hub/BUILD.gn`). `password_strength.cc`: `zxcvbn::RankedDicts(const std::vector<std::vector<std::string_view>>&)`, `zxcvbn::SetRankedDicts`, include path `third_party/zxcvbn-cpp/native-src/zxcvbn/frequency_lists.hpp` (its `zxcvbn_public_config` must come through the `//third_party/zxcvbn-cpp` dep), `//components/password_manager/core/browser:password_string`, `chrome/grit/browser_resources.h` (`//chrome/browser:resources`). The grit `<include>` path `orbverse/security/passwords/resources/zxcvbn_dicts.txt` is relative to `chrome/browser/`.
16. `0023` bubble: new member `orbverse_weak_password_warning_` (raw_ptr, cleared in `CloseOrReplaceWithPromo()`), `views::Label(text, CONTEXT_DIALOG_BODY_TEXT, STYLE_SECONDARY)`, `SizeToContents()` (public in `BubbleDialogDelegate`).
17. `0024`: `GPUTexture::Format()` (non-const) through `GPUTexelCopyTextureInfo::texture()`, `GPUTexelCopyBufferInfo::buffer()`; `wgpu::MapMode::Read` cast to `uint64_t` (the flag type's width) ; `UNSAFE_BUFFERS(base::span<uint8_t>(ptr, size))` in `gpu_buffer.cc`; `base::span<uint32_t>(WTF::Vector<uint32_t>&)` in `media_devices.cc`; `DOMUint8Array::AsSpan()` in `analyser_node.cc`.
18. `0025`: new `//chrome/browser/orbverse/security:forget_on_close` in `:core` (components-only deps); `content::Page::GetMainDocument()`, `BrowserContext::GetWeakPtr()/ShutdownStarted()/GetBrowsingDataRemover()`, `BrowsingDataFilterBuilder::AddRegisterableDomain()` (DCHECKs that the key is a registrable domain: GetSiteKey uses INCLUDE_PRIVATE_REGISTRIES [U: same mode as the filter's check]). The views target gains `//chrome/browser/content_settings:content_settings_factory` (header-only target; impl linked through `:browser`) and `//components/vector_icons` (`kCookieIcon`).
19. `0026`: `browser_command_controller_impl` gains a dep on `//chrome/browser/orbverse/protections`; `orbverse_protections.cc` now includes `navigation_controller.h` / `reload_type.h` / `web_contents.h` (already a `//content/public/browser` dep).
20. Safety lists: `AdblockListUpdater::QueueDueJobs(bool, bool)` signature change (both callers in the same file).

### Merge notes

* Phase 3 (`security/0021…0026`) is a separate block at the very end of `patches/series` and edits lines other areas added (security/0020 strings, adblock/0002 grd lines, adblock/0006 and security/0008 throttle registration, security/0007 page-info row, workspaces/0003 command controller and accelerators, linkpreview/0004 command ids). If another lane appends after it and touches the same files, re-run `check_patches.py`. It also edits the ad blocker's overlay files `adblock_document_throttle.{h,cc}` and `adblock_list_updater.{h,cc}` (safety lists without the ad blocker).

* `chrome/browser/BUILD.gn` (core deps: query filter; browser deps: build-age guard), `chrome/browser/prefs/BUILD.gn`, `chrome/app/generated_resources.grd`, `third_party/blink/common/features.cc` / `public/common/features.h` and `services/network/public/cpp/features.cc` are also likely edited by the adblock and speed patches: one-line hunks, re-run `check_patches.py` after merging and rebase contexts if needed.
* Phase 2 touches files other areas also patch: `chrome/browser/chrome_content_browser_client.{h,cc}`, `prefs_util.cc`, `settings_localized_strings_provider.cc`, `chrome/browser/resources/settings/{BUILD.gn,privacy_page/privacy_page*.ts}`, `chrome/browser/profiles/BUILD.gn`, `third_party/blink/renderer/core/BUILD.gn`. Its patches sit at the end of `patches/series` and were generated against the whole current series; re-run `check_patches.py` after merging other branches.
* Phase 2 edits two ad-blocker files in `src-overlay` (agreed minimal hook): `adblock_document_throttle.{h,cc}` (calls `orbverse::security::ShowSafetyInterstitial()`; the plain blocked page is gone) and `adblock/BUILD.gn` (one dep); plus the catalog (`filter_list_catalog.cc`: URLhaus licence note, `phishing-filter` appended last and off). `docs/ADBLOCK-PLAN.md` "Not done" item 5 is done by this.
* `scripts/`, `.github/`, `build.py` were not changed by this work; the tooling commit `4d0a198` (src-overlay + skip list) was cherry-picked into this branch only to validate, and must not be merged twice.
