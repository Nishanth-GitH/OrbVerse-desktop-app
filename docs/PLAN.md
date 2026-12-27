# ORBVERSE — Engineering Plan

> "Maximum capability. Minimum interface."
>
> Status: planning document, v1 (2026-12-27). Nothing here is built yet.
> Repo: `nishanth-gith/OrbVerse-desktop-app` (public).
> Notation: **[V]** = verified against the real source tree or repo during planning; **[U]** = unverified, must be checked in the first milestone that touches it.

---

## Table of contents

1. Executive summary and constraints
2. Architecture
3. Build pipeline
4. Branding
5. Design system inside Chromium
6. Feature-by-feature implementation spec
7. Gestures and the AI option
8. Privacy and security defaults
9. Testing strategy
10. Milestones and roadmap
11. Risk register
12. Honest limitations
13. Open questions for the user

---

## 1. Executive summary and constraints

ORBVERSE is a Windows desktop browser. It is a real Chromium fork: we take ungoogled-chromium (Chromium with Google services and phone-home removed), and add an ORBVERSE patch series for branding, design, and features. We never commit Chromium source to this repo. CI downloads a pinned Chromium tarball, applies the patches, and compiles on free GitHub Actions Windows runners.

### Hard constraints

| Constraint | Consequence |
|---|---|
| Budget ₹0 | Free GitHub-hosted runners only. No paid larger runners, no code-signing certificate, no server, no CDN. |
| Public repo | Actions minutes unlimited on standard runners. Every job is limited to 6 h. A workflow run is limited to 35 days [U: GitHub docs value; irrelevant at our scale]. |
| Weak user PC | The user only downloads and tests the finished installer. All compile work is in CI. |
| This cloud dev session (Linux, 4 cores, 15 GB RAM, ~60 GB disk) | Cannot compile Chromium in reasonable time or disk. It writes patches, workflows, scripts, docs. It can download a Chromium tarball and partially check that patches apply (`quilt push -a` / `patch --dry-run`) — tarball is several GB; feasible but slow [U: measure]. |
| No accounts / backend | Local profiles only. No Chrome Sync. Possible later: encrypted export file written into a user's own OneDrive/Drive folder. |
| No Google-only services | No Sync, Gemini integration, Google Translate API, Safe Browsing API, Widevine CDM. |

### Key findings from planning research

1. **The relay build strategy is proven and we can copy it almost verbatim.** ungoogled-chromium-windows [V, cloned at commit used during planning] runs a chain of **16 sequential jobs** (`build-1` .. `build-16`) on `windows-2022`. Each job runs `build.py --ci -j 2`. `build.py` wraps ninja in a **4.5 h timeout** (`timeout=4.5*60*60`); on timeout it exits with code **124**, the stage action 7-zips the whole `build\src` tree (`-mx=3`) and uploads it as artifact `build-artifact` (retention 4 days). The next job downloads and unpacks the artifact and ninja resumes incrementally. When ninja finishes, `package.py` produces the installer and zip, uploaded as artifact `chromium`. A final `complete` job fails if `finished != true` after 16 stages.
2. **Current upstream versions at planning time** [V]: ungoogled-chromium `chromium_version.txt` = `159.0.8154.112`, `revision.txt` = `1`; `patches/series` has 109 entries. Their Windows flags use `is_official_build=true`, `symbol_level=0`, `chrome_pgo_phase=2`, `proprietary_codecs=true`, `ffmpeg_branding="Chrome"`, `enable_swiftshader=false`, `enable_rust=true`.
3. **Disk is the main blocker risk.** Standard Windows runners have 4 vCPU, 16 GB RAM, and an OS disk with limited free space (commonly cited ~14 GB guaranteed SSD, more free on C: in practice) [U: measure with `Get-PSDrive` in M0]. A Chromium tarball unpacked plus a release `out/` dir is tens of GB. ungoogled-chromium-windows works on `C:\` after pruning (they delete binaries via `pruning.list`) and with `symbol_level=0`. We must measure free space in M0 and add a disk-freeing step if needed.
4. **Artifacts are the state carrier, not cache.** The Actions cache is 10 GB per repo with eviction [U: current limit]; the build tree archive is larger and must survive between jobs, so artifacts are correct. Artifact upload of a multi-GB zip takes minutes per stage.
5. **Expected total build time: roughly 1–3 days of wall time per release** (many stages; each stage burns ~30–60 min on setup, download, unzip, zip, upload). [U: measure in M0; ungoogled-chromium-windows build history is the reference.]
6. Many requested features already exist in Chromium: tab groups, saved tab groups, side panel (bookmarks, reading list, history), vertical tab strip (a `vertical_tab_strip_region_view.cc` exists on Chromium `main` [V]), download bubble, Customize Chrome side panel, overscroll navigation. ORBVERSE effort should go into **theme, density, icons, branding, NTP, workspaces, and keyboard polish** — not reinventing the browser.

---

## 2. Architecture

### 2.1 Repo layout

```
OrbVerse-desktop-app/
├── README.md
├── docs/
│   ├── PLAN.md                 # this file
│   ├── BUILDING.md             # how CI builds; how to reproduce on a big Windows box
│   ├── PATCHES.md              # patch conventions, how to rebase
│   ├── TESTING.md              # manual test checklist
│   └── DESIGN.md               # design tokens, screenshots
├── orbverse_version.txt        # e.g. 159.0.8154.112-orb1
├── ungoogled-chromium/         # git submodule (pinned commit of ungoogled-chromium)
├── ungoogled-chromium-windows/ # git submodule OR vendored copy of build.py/package.py/patches (decide in M0)
├── patches/
│   ├── series                  # ORBVERSE quilt series, applied AFTER ungoogled + windows patches
│   └── orbverse/
│       ├── branding/*.patch
│       ├── theme/*.patch
│       ├── ui/*.patch
│       ├── ntp/*.patch
│       ├── features/*.patch
│       └── defaults/*.patch
├── branding/
│   ├── BRANDING                # replaces chrome/app/theme/chromium/BRANDING
│   ├── icons/source/orbverse.svg
│   ├── icons/png/{16,24,32,48,64,128,256}.png
│   ├── icons/win/orbverse.ico  # multi-size ICO
│   └── strings/                # string override notes / sed rules
├── resources/
│   ├── fonts/Inter/            # OFL licensed
│   ├── fonts/JetBrainsMono/    # OFL licensed
│   └── vector_icons/*.icon     # converted Lucide icons
├── webui/
│   └── orbverse_ntp/           # source for custom NTP WebUI (copied into tree by a patch or script)
├── flags.orbverse.gn           # appended to ungoogled flags
├── scripts/
│   ├── apply_orbverse.py       # copy files + apply series onto prepared tree
│   ├── lucide_to_icon.py       # SVG -> Chromium .icon converter
│   ├── make_icons.py           # render PNG/ICO from SVG
│   ├── check_patches.sh        # dry-run patch apply on Linux against tarball
│   ├── free_disk.ps1           # disk cleanup on runner
│   └── smoke_test.py           # CDP/Playwright smoke test of built exe
└── .github/
    ├── actions/stage/          # adapted from ungoogled-chromium-windows
    ├── actions/prepare/
    └── workflows/
        ├── build-x64.yml       # entry (manual + tag)
        ├── reusable-build.yml  # 16-stage relay
        ├── smoke-test.yml
        ├── release.yml
        └── patch-check.yml     # fast: on every PR, check patches apply (Linux)
```

**Recommendation for M0:** fork the build glue of ungoogled-chromium-windows (`build.py`, `package.py`, `downloads.ini`, `flags.windows.gn`, `patches/`, `.github/`) as a **subtree copy** rather than submodule, because we must edit `build.py` (extra patch step, branding file copy, output names) and `package.py`. Keep `ungoogled-chromium` itself as a submodule, exactly as the Windows repo does (it pins it as a submodule [V]).

### 2.2 Patch series management

- Use the ungoogled quilt style: `patches/series` lists patch files in order; patches are unified diffs against the Chromium source root, `-p1`.
- Apply order:
  1. ungoogled-chromium core + extra (`ungoogled-chromium/patches/series`)
  2. ungoogled-chromium-windows patches (`patches/series` of the Windows repo)
  3. ORBVERSE (`patches/series` of this repo)
- Domain substitution runs after patching in their flow [V: build.py applies `domain_substitution.list`]. **ORBVERSE patches must apply on the pre-substitution tree** and must not introduce Google domains that substitution would mangle unexpectedly. Rule: ORBVERSE patches never add `google.com` URLs except the explicit AI Mode / AI panel URLs, which must be checked against `domain_regex.list` [U: whether substitution rewrites strings in our added files — it only processes files listed in `domain_substitution.list`, so new files are safe; edits to listed files may be rewritten].
- One patch = one concern. Name prefix by area: `orbverse/theme/0001-color-mixer-dark.patch`.
- New files (icons, WebUI sources, fonts) are not patches. `scripts/apply_orbverse.py` copies them into the tree, then applies diffs that wire them into `BUILD.gn`/`.grd`. This keeps patches small and readable.
- Patch refresh tool: ungoogled's `devutils/update_patches.sh` / `devutils/validate_patches.py` [V: `devutils/` exists in both repos]. We run validation on Linux in this session against the source tarball.

### 2.3 Version pinning

- `orbverse_version.txt` = `<chromium_version>-orb<N>`. Chromium version comes from the pinned ungoogled submodule `chromium_version.txt`.
- Source tarball: ungoogled-chromium-windows `build.py --tarball` downloads the official Chromium release tarball (from `commondatastorage.googleapis.com/chromium-browser-official/` [U: exact URL, read `downloads.ini`]); default mode clones via their own source retrieval. Use the tarball path: no depot_tools `gclient sync`, smaller, deterministic. The `github.com/chromium/chromium` mirror is fine for reading code but cloning it is ~40+ GB of history and lacks DEPS-fetched third_party; do not use it for builds.
- Toolchain: pinned by Chromium itself (clang, rust from Google storage). ungoogled-chromium-windows downloads these via `downloads.ini`.
- All three pins (ungoogled submodule commit, Windows glue copy, ORBVERSE series) move together in one PR.

### 2.4 Upgrade / rebase process (every Chromium stable, ~4 weeks; security minors weekly)

1. Wait for ungoogled-chromium **and** ungoogled-chromium-windows to tag the new version (they do the hard work of rebasing their own patches).
2. Bump submodule + re-sync Windows glue (diff against our copy, re-apply our edits).
3. In this Linux session: download tarball, run `scripts/check_patches.sh` (apply all three series with `--dry-run`, then real apply, `quilt refresh` our patches).
4. Fix rejects. Typical hotspots: tab strip, toolbar, color mixers, side panel, NTP — UI code churns heavily.
5. Open PR → `patch-check.yml` passes → trigger full relay build → smoke test → release.
6. Security-only minor bumps (e.g. `.112` → `.130`) usually need no patch changes: fast path.

---

## 3. Build pipeline

### 3.1 Runner specs and disk

| Item | Value | Status |
|---|---|---|
| Runner image | `windows-2022` (what ungoogled uses); `windows-2025` is an option | [V] for their choice |
| CPU / RAM (public repo standard runner) | 4 vCPU, 16 GB | [U: GitHub docs, widely reported] |
| Disk | C: system disk, limited free space; historically a separate D: temp disk existed on some images | [U: **measure in M0**] |
| Job timeout | 6 h hard | [V by doc knowledge] |
| ninja parallelism | ungoogled uses `-j 2` (RAM bound for official/LTO links) | [V] |

**Disk measurement step (first step of every stage):**
```powershell
Get-PSDrive -PSProvider FileSystem | Format-Table Name,Used,Free
```

**Freeing disk (only if needed)** in `scripts/free_disk.ps1`: remove preinstalled large toolchains we do not need, e.g. Android SDK (`C:\Android`), various .NET/Haskell/Go/Java caches, Docker images (`docker system prune -af` if Docker present). Do not remove Visual Studio, the Windows SDK, Python, 7-Zip, or Node. Each removal guarded with `if (Test-Path ...)`. Expected gain: several GB to 20+ GB [U].

**Disk budget estimate** [U, rough]:

| Content | Size |
|---|---|
| Source tarball (.tar.xz) download | ~1.5–2 GB, deleted after unpack |
| Unpacked + pruned source | ~10–15 GB (official tarball has no test data for many deps; pruning removes prebuilt binaries) |
| `out/Default` official build, `symbol_level=0` | ~10–20 GB at peak |
| Stage archive (zip of `build\src`, `-mx=3`) | several GB, needs space while zipping |

Mitigation if it does not fit: zip only `out/Default` + a manifest and re-download/re-patch the source each stage (costs time, saves space), or stream the zip to artifact upload. ungoogled's choice of zipping the whole `src` shows it fits on current images.

### 3.2 Source download and preparation (stage 1 only)

From `build.py` [V]:
1. If `--ci` and `build/src/BUILD.gn` exists, skip download (resume case).
2. Download Chromium tarball (with `--tarball`) or their source retrieval; unpack with 7-Zip.
3. Prune (`pruning.list`).
4. Apply ungoogled patches, then Windows patches.
5. Domain substitution.
6. Download/prepare Rust toolchain, write rustc version file.
7. Write `out/Default/args.gn` from `flags.gn` + `flags.windows.gn`.
8. Bootstrap GN (`tools/gn/bootstrap/bootstrap.py --skip-generate-buildfiles`), then `gn gen out\Default --fail-on-unused-args`.
9. Build bindgen (`tools/rust/build_bindgen.py`) and crubit `cc_bindings_from_rs` with cargo.
10. `ninja -C out\Default chrome chromedriver mini_installer` under a 4.5 h timeout.

**ORBVERSE inserts between steps 4 and 5:** `python scripts/apply_orbverse.py --tree build/src` (copy branding, icons, fonts, WebUI; apply `patches/series`). And appends `flags.orbverse.gn` in step 7. Both are guarded by marker files so they run once (same idiom `build.py` uses with `RUST_FLAG_FILE`).

### 3.3 GN args

Start from ungoogled `flags.gn` + `flags.windows.gn` [V values in §1]. Add `flags.orbverse.gn`:

```gn
# flags.orbverse.gn (illustrative)
is_official_build = true        # already set; needed for PGO and release perf
symbol_level = 0                # already set; keeps out/ small
chrome_pgo_phase = 2            # uses Chromium's shipped PGO profiles (ungoogled already)
enable_widevine = false         # no license; explicit
# branding is via BRANDING file swap, not is_chrome_branded (must stay false)
```

Notes:
- `is_chrome_branded` must stay **false** (it requires Google-internal resources).
- `use_thin_lto` / CFI: official builds enable ThinLTO on Windows; link of `chrome.dll` is the long, memory-heavy step. `-j 2` exists because of this.
- `--fail-on-unused-args` means any unknown arg breaks the build: keep ORBVERSE args minimal.

### 3.4 Relay / resume chaining

Copy the pattern [V]:

```yaml
# .github/workflows/reusable-build.yml (outline)
jobs:
  build-1:
    runs-on: windows-2022
    steps:
      - uses: actions/checkout@v4
        with: { submodules: recursive }
      - uses: ./.github/actions/prepare      # python, copy to C:\orbverse, npm i, Windows SDK
      - id: stage
        uses: ./.github/actions/stage
        with: { finished: false, from_artifact: false }
    outputs: { finished: ${{ steps.stage.outputs.finished }} }
  build-2:
    needs: build-1
    runs-on: windows-2022
    steps:
      - uses: actions/checkout@v4
        with: { submodules: recursive }
      - uses: ./.github/actions/prepare
      - id: stage
        uses: ./.github/actions/stage
        with: { finished: ${{ needs.build-1.outputs.finished }}, from_artifact: true }
    outputs: { finished: ${{ steps.stage.outputs.finished }} }
  # ... build-3 .. build-16 identical (generate with a script, YAML has no loops)
  complete:
    needs: build-16
    runs-on: ubuntu-latest
    steps:
      - run: test "${{ needs.build-16.outputs.finished }}" = "true"
```

Stage action logic (node, from their `index.js` [V]):
- `finished == true` → set output and exit (later stages are no-ops, ~1 min each).
- `from_artifact` → download `build-artifact`, `7z x`, delete zip.
- Run `python build.py --ci -j 2`.
- Exit 0 → upload `build\orbverse*` (installer + zip) as artifact `orbverse-x64`, set `finished=true`.
- Exit 124 → `7z a -tzip artifacts.zip build\src -mx=3 -mtc=on`, delete old artifact, upload new (5 retries, retention 4 days, `compressionLevel: 0`), set `finished=false`.
- Other exit → fail.

Why 4.5 h ninja timeout: leaves ~1.5 h of the 6 h job for setup, unzip, zip, upload. ORBVERSE keeps this value; tune after M0 measurements.

ninja resume correctness: ninja uses file mtimes and `.ninja_log`/`.ninja_deps`. 7-Zip with `-mtc=on` preserves timestamps [V: flag used]. Keep identical absolute path (`C:\orbverse\build\src`) across stages, or ninja/clang deps and the toolchain paths break.

**Artifact limits** [U]: per-artifact size well above a few GB is accepted by `@actions/artifact` v2; artifact storage on public repos is free; retention we set to 1–4 days. Delete intermediate `build-artifact` at the end of a successful run.

**sccache / ccache:** not recommended initially. Reasons: cache backend needs storage (GHA cache is 10 GB per repo with eviction [U]; a full Chromium object cache is larger); official build with ThinLTO makes the final link dominate; clang-cl + sccache on Windows for Chromium is possible but fragile. Revisit later only for security-minor rebuilds, where most objects are unchanged — but there a Chromium version change alters many headers, so hit rate is low. **Decision: no compiler cache in v1.**

### 3.5 Packaging

`package.py` [V] copies `out/Default/mini_installer.exe` to `ungoogled-chromium_<ver>_installer_x64.exe` and builds a portable zip from the `out/Default` files (excludes `mini_installer.exe`, `chrome.packed.7z`, etc.). ORBVERSE edits:
- Output names: `ORBVERSE_<ver>_installer_x64.exe`, `ORBVERSE_<ver>_portable_x64.zip`.
- Portable zip: Chromium supports `--user-data-dir`; add a `ORBVERSE Portable.cmd` launcher in the zip that runs `orbverse.exe --user-data-dir="%~dp0User Data"` [the exe rename is part of branding; see §4].
- mini_installer installs per-user to `%LOCALAPPDATA%\ORBVERSE\Application` once install_static modes are branded (§4).
- Add SHA-256 sums file.

### 3.6 Code signing

No certificate (₹0). Binaries are **unsigned**. Consequences:
- Windows SmartScreen shows "Windows protected your PC" on first run. User clicks "More info" → "Run anyway". Reputation builds slowly per file hash; every release resets it.
- Some antivirus may flag unsigned installers.
- Future free option: SignPath Foundation offers free signing for qualifying OSS projects [U: eligibility, application needed]. Listed in open questions.

### 3.7 Releases

`release.yml`, triggered by `workflow_run` of a successful build on a tag `v*`, or manually: download `orbverse-x64` artifact, create GitHub Release (`gh release create`), attach installer, zip, `SHA256SUMS.txt`, release notes (Chromium version, ungoogled revision, ORBVERSE changes). Pre-releases for milestones before 1.0.

### 3.8 Failure handling

| Failure | Handling |
|---|---|
| Download flake (tarball/toolchain) | retry loop in prepare step; whole run re-trigger is cheap at stage 1 |
| Artifact upload flake | 5 retries with 10 s delay (as upstream) |
| Real compile error | stage fails fast; fix patch; rerun from scratch (state artifact is invalid after source change) |
| Runner killed / 6 h exceeded | lost only the current stage's progress; "Re-run failed jobs" in GitHub UI resumes from the last uploaded artifact as long as it has not expired (4 days) |
| 16 stages not enough | `complete` job fails; re-run with longer chain (generate 20 stages) |
| Disk full | fail; add cleanup to `free_disk.ps1` |

### 3.9 Estimated durations [U — measure in M0]

| Phase | Estimate |
|---|---|
| Stage 1 setup (SDK install, tarball download+unpack, patch, gn, bindgen, crubit) | 1–1.5 h |
| Full compile at `-j 2` on 4 vCPU | ~30–60 h of compile time |
| Per-stage overhead (unzip + zip + upload) | 30–60 min |
| Net compile per stage | ~4.5 h |
| Stages needed | ~8–14 |
| **Wall time per release** | **~1.5–3 days** |

Implication: iteration on UI patches is slow. Batch changes; validate patch application on Linux first; compile only when a milestone is ready.

---

## 4. Branding

| Item | Chromium location | Action |
|---|---|---|
| Product names | `chrome/app/theme/chromium/BRANDING` [V content: `PRODUCT_FULLNAME=Chromium` etc.] | Replace with `COMPANY_FULLNAME=ORBVERSE Project`, `PRODUCT_FULLNAME=ORBVERSE`, `PRODUCT_SHORTNAME=ORBVERSE`, `PRODUCT_INSTALLER_FULLNAME=ORBVERSE Installer`, copyright line |
| UI strings ("Chromium") | `chrome/app/chromium_strings.grd` [V] (+ translated `.xtb` in `chrome/app/resources/`) | Patch English `.grd` messages to "ORBVERSE". Translations: either sed-replace "Chromium" in `chromium_strings_*.xtb` via script, or ship English-only text for brand string. Recommend scripted replacement, reviewed. |
| Install modes (registry keys, AppData folder, AppUserModelID, toast GUID) | `chrome/install_static/chromium_install_modes.h` [V] / `.cc`, `install_modes.h` [V] | Change `kProductPathName` to `ORBVERSE`, app GUID/CLSIDs to new values so ORBVERSE coexists with Chromium/ungoogled. **High care: wrong edits break installer/updater registration.** |
| Exe name | `chrome.exe` is hard-coded widely (installer, install_static, tests) | v1: **keep `chrome.exe`** internally; shortcut and window title say ORBVERSE. Renaming to `orbverse.exe` is an XL, risky patch — defer [Decision]. |
| App icons | `chrome/app/theme/chromium/` (`product_logo_*.png` [V: 256 exists], `win/chromium.ico` [V]), `chrome/app/theme/default_{100,200}_percent/chromium/` [U], Windows tiles/visual elements under `chrome/app/theme/chromium/win/` [U] | Replace files with same names (no code change). Sizes: 16, 22, 24, 32, 48, 64, 128, 256 PNG; ICO with 16/24/32/48/64/256 layers. Generate from one SVG with `scripts/make_icons.py` (Inkscape/rsvg + ImageMagick/Pillow in this Linux session). |
| Installer icon / strings | `chrome/installer/mini_installer/` [V BUILD.gn], `chrome/installer/setup/` | uses BRANDING + icons |
| About page | `chrome://settings/help` (WebUI `chrome/browser/resources/settings/about_page/` [U]) | Show "ORBVERSE <orb ver>", "Based on Chromium <ver> (ungoogled-chromium <rev>)", links to repo and licenses; no updater (ungoogled has none). Add "Check GitHub for updates" link. |
| Credits | `chrome://credits` | add ORBVERSE credits; ungoogled already has `add-credits.patch` [V] |
| User agent | `components/embedder_support/user_agent_utils.cc` [V] | **Keep the standard Chrome UA and client hints brand list unchanged** for site compatibility. Do not add "ORBVERSE" to UA. (Chromium's UA already reports "Chrome/<ver>"; client hints report "Chromium". That is acceptable.) |

Name rules: "ORBVERSE" in product title; "Orbverse" in sentence copy where uppercase reads loud (e.g. "About Orbverse" as the user spec says). Pick one canonical form for the window title: **ORBVERSE**.

---

## 5. Design system inside Chromium

### 5.1 Tokens

| Token | Dark (given) | Light (proposed) |
|---|---|---|
| bg / primary surface | `#1E1E1E` | `#FFFFFF` |
| secondary surface (toolbar, tabstrip, sidebar) | `#252526` | `#F3F3F3` |
| border | `#3C3C3C` | `#D4D4D4` |
| text | `#D4D4D4` | `#1F1F1F` |
| secondary text | `#858585` | `#6E6E6E` |
| accent | `#0E7AFF` | `#0A66D9` (darker for 4.5:1 on white) |
| success | `#4EC9B0` | `#1E8A73` |
| error | `#F48771` | `#C4314B` |
| warning | `#CCA700` | `#8A6D00` |
| hover overlay | text @ 8% | text @ 6% |
| selected/active tab | `#1E1E1E` on `#252526` strip | `#FFFFFF` on `#F3F3F3` strip |
| focus ring | accent, 2 px | accent, 2 px |

Light values must be checked for WCAG AA contrast during M2 (text ≥ 4.5:1, UI ≥ 3:1). Custom accent: user picks hue; derive hover/pressed by mixing, keep contrast check in code.

Shape: radius 4 px (controls), 6 px (popups/omnibox popup), tabs 6 px top corners or 4 px; no shadows except a 1 px border on popups; no gradients.

### 5.2 Color pipeline

Chromium UI colors flow: `ui/color/color_id.h` [V] + `chrome/browser/ui/color/chrome_color_id.h` [V] define IDs → mixers (`ui/color/*_mixer.cc`, `chrome/browser/ui/color/chrome_color_mixer.cc` [V], `material_*_color_mixer.cc` [U names]) → `ColorProvider` per window, keyed by `ColorProviderKey` (color mode, contrast, user color, custom theme).

ORBVERSE approach:
1. Add `chrome/browser/ui/color/orbverse_color_mixer.{h,cc}` registered **last** in the mixer chain (so it overrides Material You defaults). Register via the function that adds chrome mixers (`AddChromeColorMixers` [U exact name, in `chrome/browser/ui/color/chrome_color_mixers.cc`]).
2. Map tokens to existing IDs: `kColorSysSurface*`, `kColorSysPrimary`, `kColorFrameActive`, `kColorTabBackgroundActiveFrameActive`, `kColorToolbar`, `kColorOmniboxBackground`, `kColorSidePanelBackground`, etc. Full list built in M2 by grepping `chrome_color_id.h`.
3. Disable dynamic color (Material You `user_color` seed) or make accent the seed. Chromium's `kColorSys*` tokens are generated from a seed color; overriding the system tokens in the last mixer is the cleanest.
4. WebUI pages (NTP, settings, history, downloads, bookmarks) use CSS variables `--color-sys-*` / `--cr-*` generated from the same ColorProvider (`chrome://theme/colors.css` [U]). Overriding mixers propagates to WebUI automatically for most pages. Remaining hard-coded CSS gets small patches.
5. Theme modes: Chromium already has Light/Dark/Device (`ThemeService` browser color scheme) [V-ish: exists in Customize Chrome]. Map ORBVERSE "dark/light/system" to it. No new pref needed.

### 5.3 Fonts

- Views UI font comes from Windows system font (Segoe UI) via `gfx::PlatformFont`/`FontList` defaults [U exact file: `ui/gfx/win/` area]. Options:
  - A: bundle Inter as a private font loaded at startup (`AddFontMemResourceEx` / DirectWrite custom collection) and set default `FontList` to `Inter, 13px`. Patch area: `ui/gfx/font_list.cc` default font description (`FontList::SetDefaultFontDescription`) [U]. Size M, risk M.
  - B: keep Segoe UI (platform native, clear at 13 px on Windows). Size S.
  - **Recommendation:** ship B in early milestones, A in M3 behind a setting, after checking rendering quality at 100% DPI.
- WebUI: bundle Inter woff2 in ORBVERSE WebUI resources; `font-family: Inter, "Segoe UI", system-ui`.
- Monospace: JetBrains Mono (OFL) in WebUI where code/URLs appear; Consolas fallback. Web content default fonts untouched.
- Licensing: both OFL-1.1; add to `chrome://credits`.

### 5.4 Icons (Lucide → Chromium vector icons)

- Chromium views icons are `.icon` files: a text command list (`CANVAS_DIMENSIONS, 24`, `MOVE_TO`, `R_LINE_TO`, `CUBIC_TO`, `CIRCLE`, `CLOSE`, `STROKE`, `CAP_ROUND`...) compiled by `components/vector_icons/aggregate_vector_icons.py` [U path; README at `components/vector_icons/README.md` V]. Chrome icons are in `chrome/app/vector_icons/` [V BUILD.gn].
- Lucide is 24×24, stroke 2, round caps/joins, no fills. The `.icon` format supports `STROKE` and `CAP_ROUND` [U: verify `JOIN_ROUND` support; if missing, convert to filled outlines].
- `scripts/lucide_to_icon.py`: parse SVG (`path`, `circle`, `line`, `polyline`, `rect`) → absolute/relative commands; emit `.icon` with `CANVAS_DIMENSIONS, 24`, `STROKE, 1.75` (choose one stroke width; at 16 px rendering stroke 2 looks heavy — recommend 1.75 and test), `CAP_ROUND`. Arcs (`A`) need conversion to cubic béziers. Fallback: render to filled outline with a stroke-to-path tool (Inkscape `--actions=object-stroke-to-path`) then convert fills.
- Replace by **overwriting the existing icon files with the same names** (e.g. `back_arrow`, `forward_arrow`, `reload`, `star`, `download`, `browser_tools`/`more_vert` [U names]) — no code change, the cleanest patch. Chromium has refresh variants (`*_chrome_refresh.icon`) [U]; overwrite those too.
- Lucide license ISC — credit it.

### 5.5 Density / compact metrics

- `ChromeLayoutProvider` (`chrome/browser/ui/views/chrome_layout_provider.cc` [V]) and `ui/views/layout/layout_provider.h` [V] provide insets, distances, corner radii (`ShapeContextTokens`, `Emphasis` radii).
- Tab and toolbar sizes: `GetLayoutConstant(...)` in `chrome/browser/ui/layout_constants.cc` [U path]: `TAB_HEIGHT`, `TOOLBAR_BUTTON_HEIGHT`, `LOCATION_BAR_HEIGHT`, etc.
- ORBVERSE targets: toolbar height 36 px, tab height 32 px, omnibox height 28 px, toolbar button 28 px, icon size 16 px. Patch the constants directly (S) — Chromium removed the old "touch/compact" modes, so we cannot rely on a toggle.
- Validate at 1366×768, 1440×900, 1920×1080 and 125%/150% scaling.

---

## 6. Feature-by-feature implementation spec

Legend: **Native** = Chromium already does it (maybe restyle only). Effort S < 2 days patch work, M ≤ 1 week, L ≤ 3 weeks, XL > 3 weeks (one developer-equivalent; with Claude writing patches and a ~2-day build cycle, calendar time is longer). Risk = rebase/patch-rot + correctness risk.

### 6.1 Tab bar

| Item | Native? | ORBVERSE work | Areas | Effort | Risk |
|---|---|---|---|---|---|
| Multiple tabs, new/close | Native | restyle | `chrome/browser/ui/views/tabs/tab_strip.cc` [V], `tab.cc`, `tab_style_views.cc` [U] | S | L |
| Duplicate tab | Native (context menu "Duplicate") | none | `chrome/browser/ui/tabs/tab_menu_model.cc` [U] | — | — |
| Drag reorder, tear-off | Native | none | `tab_drag_controller.cc` [U] | — | — |
| Context menu | Native | prune items (remove "Send to devices", Google-only entries already removed by ungoogled) | `tab_menu_model.cc` | S | L |
| Overflow | Native: tabs shrink, then scroll (ungoogled has `add-flag-to-scroll-tabs.patch` [V]) | default scrolling on | flag default | S | L |
| Pinned tabs | Native | restyle | — | S | L |
| Loading indicator | Native (throbber) | recolor to accent via mixer | `tab_icon.cc` [U] | S | L |
| Favicons | Native | — | — | — | — |
| Restore on restart | Native (Settings → On startup → Continue where you left off) + Ctrl+Shift+T | make "continue where you left off" the default | `chrome/browser/prefs/session_startup_pref.cc` [U] default | S | L |
| Tab style (flat, 1 px separators, no curves) | Partial | custom `TabStyle` paint | `chrome/browser/ui/views/tabs/tab_style_views.cc` [U] | M | M (churn) |

Acceptance: 50 tabs open, reorder by drag, pin/unpin, duplicate, close via middle-click; restart restores all including pinned; overflow scrolls with wheel; loading spinner uses accent. Test: manual checklist + smoke test opens 10 tabs via CDP and verifies `Target.getTargets` count after restart with `--restore-last-session`.

### 6.2 Toolbar and omnibox

| Item | Native? | Work | Areas | Effort | Risk |
|---|---|---|---|---|---|
| Back/forward/reload/stop | Native | Lucide icons, sizes | `chrome/browser/ui/views/toolbar/toolbar_view.cc` [V], `back_forward_button.cc`, `reload_button.cc` [U] | S | L |
| Omnibox centre, autocomplete, history/bookmark suggestions | Native | styling: height, radius, background; popup flat | `chrome/browser/ui/views/location_bar/location_bar_view.cc`, `chrome/browser/ui/views/omnibox/omnibox_popup_view_webui*` or `omnibox_result_view.cc` [U] | M | M |
| Secure indicators | Native (tune icon) — Chromium shows "page info" tune icon; no padlock | optional: show lock for HTTPS, warning for HTTP | `components/omnibox/browser/location_bar_model_impl.cc` [U] | S | M |
| Bookmark star | Native | icon | — | S | L |
| Downloads button | Native (download bubble / toolbar icon) | icon, accent progress ring | `chrome/browser/ui/views/download/bubble/` [V row view] | S | L |
| Profile button | Native (ungoogled has `add-flag-to-show-avatar-button.patch` [V]) | show only when >1 profile | flag default | S | L |
| Main menu | Native (app menu) | prune items (Google-only gone already); add "Workspaces", "Sidebar" | `chrome/browser/ui/toolbar/app_menu_model.cc` [U] | M | M |
| Remove clutter | — | hide: Chrome Labs, Lens, Side Search, tab search left position, "Share" | flags / prefs defaults / patches | S | L |
| Centre omnibox visually | Partial | omnibox flex fill + max width (e.g. 760 px) centred when window wide | `toolbar_view.cc` layout | M | M |

Acceptance: keyboard-only flow works (Ctrl+L, type, arrows, Enter); suggestions show history + bookmarks + search; HTTPS lock visible; no Google-branded items in toolbar/menu.

### 6.3 Collapsible sidebar (Ctrl+B)

Chromium has the **side panel** (`chrome/browser/ui/views/side_panel/side_panel_coordinator.cc` [V]) with entries enumerated in `chrome/browser/ui/side_panel/side_panel_entry_id.h` [V: `kReadingList`, `kBookmarks`, `kHistoryClusters`, `kCustomizeChrome`, `kExtension`, …]. It opens one panel at a time on the right (option for left in settings [U: "Show side panel on left/right" exists]).

| Panel | Native? | Work |
|---|---|---|
| Bookmarks | Native (`kBookmarks`, WebUI `chrome/browser/resources/side_panel/bookmarks/` [V]) | restyle |
| Reading list | Native (`kReadingList`, `chrome/browser/ui/webui/side_panel/reading_list/` [V]) | restyle |
| History | Native-ish: `kHistoryClusters` is Journeys (clustered); a plain history side panel exists in recent versions [U] | if missing: new entry hosting `chrome://history/?panel` view (M) |
| Downloads | Not native in side panel | new entry `kOrbDownloads` hosting a compact `chrome://downloads` WebUI view (M) |
| Workspaces | New | new entry `kOrbWorkspaces`, custom WebUI (L; see 6.5) |
| Extensions | Native extension side panels (`kExtension`) + extensions menu | an "Extensions" entry listing installed extensions with toggles = embed `chrome://extensions` compact (M) |
| Icon rail | New | a slim vertical rail (36 px) with icons for each panel at the left edge; clicking toggles panel. `BrowserView` layout change (`chrome/browser/ui/views/frame/browser_view.cc` [V], `browser_view_layout.cc` [U]) | L, risk H (layout code churn) |

**Ctrl+B conflict:** Ctrl+Shift+B is bookmark bar; **Ctrl+B is unassigned in Chromium on Windows** [V by reading accelerator table: `IDC_SHOW_BOOKMARK_BAR` uses `VKEY_B` with shift — confirm modifiers in M1]. Add `{ui::VKEY_B, ui::EF_CONTROL_DOWN, IDC_ORB_TOGGLE_SIDEBAR}` in `chrome/browser/ui/accelerator_table.cc` [V], new command id in `chrome/app/chrome_command_ids.h` [V], handler in `chrome/browser/ui/browser_command_controller.cc` [V]. Note: web pages using Ctrl+B (bold in editors like Google Docs) lose the shortcut because browser accelerators are processed first only for "reserved" commands; non-reserved accelerators go to the page first [U: verify `IsReservedCommandOrKey` behaviour]. **Recommend not reserving Ctrl+B** so rich-text editors keep bold; sidebar toggles when the page does not consume it.

Phasing: M3 = restyled native side panel + Ctrl+B toggling last-used panel + panel switcher dropdown (Chromium has a header combobox [U]). M5 = icon rail.

Acceptance: Ctrl+B opens/closes; state persists per window; panels render in theme; width resizable (native) and remembered.

### 6.4 New tab page

Chromium's NTP is `chrome://new-tab-page` (`chrome/browser/ui/webui/new_tab_page/new_tab_page_ui.cc` [V], frontend `chrome/browser/resources/new_tab_page/` [V]). It is heavily Google-tied (doodles, OneGoogleBar, modules); ungoogled stubs much of it and adds `add-flag-for-custom-ntp.patch` [V].

**Decision: build a new, small WebUI `chrome://orbverse-ntp`** rather than patching the Google NTP. Reasons: the stock NTP is large, Google-coupled, and churns each release; a small self-owned page rebases cleanly.

- Files: `chrome/browser/ui/webui/orbverse_ntp/orbverse_ntp_ui.{h,cc}` (WebUIController + `WebUIConfig`), Mojo interface `orbverse_ntp.mojom` for: top sites (`history::TopSites`), recent pages (`HistoryService::QueryHistory`), custom shortcuts (prefs list), background image (file in profile dir), search (uses default `TemplateURLService` engine). Frontend in `webui/orbverse_ntp/` (TypeScript + Lit like other Chromium WebUI; or plain TS + HTML templates to minimize deps).
- Wire as NTP: override `chrome::kChromeUINewTabURL` mapping in `chrome/browser/search/search.cc` / `ntp` URL selection [U exact function: `GetNewTabPageURL`], register in `chrome/browser/ui/webui/chrome_web_ui_configs.cc` [U].
- Content: ORBVERSE wordmark (small), search box (focus on load; typing redirects to omnibox like stock NTP "fakebox" or submits to engine), up to 8 top sites tiles, user shortcuts (add/edit/remove, drag order), "Recent" list (last 5), settings gear (opens customize dialog: background image, show/hide sections, link to chrome://settings). No feeds/ads/news.
- Effort L, risk M (Mojo + WebUI plumbing; once in, low churn).

Acceptance: NTP loads < 100 ms after tab open on test machine; offline works; no network requests (verify via CDP `Network` domain: zero requests); background image persists; works in Incognito (no history/top sites shown).

### 6.5 Workspaces

**Native building blocks:** Tab groups + **saved tab groups** (`chrome/browser/ui/tabs/saved_tab_groups/` [V]) persist named groups locally (sync not required). Separate **profiles** give true isolation (cookies, storage, extensions).

**Honest isolation statement:** A workspace in ORBVERSE v1 is a **named set of tabs** (order, pinned state). It does **not** isolate cookies/logins. For isolation, users create a separate **profile**; we expose "Open workspace in its own profile" as an option.

Design (new code, `chrome/browser/orbverse/workspaces/`):
- `WorkspaceService` (KeyedService per profile). Data: `{id, name, color, tabs:[{url,title,pinned,group_id?}], active_index, created, modified}` stored as JSON in `<profile>/OrbverseWorkspaces.json` (or prefs dict). One workspace active per window.
- Switch = save current window's tabs to workspace A, close them, open workspace B's tabs (lazy-load: create tabs discarded via `TabStripModel` + `discards` to avoid loading all) [U: API for creating discarded tabs; fallback load-on-activate].
- Create / rename / delete / switch from the sidebar workspaces panel and app menu; Ctrl+Alt+1..9 optional.
- Restore: active workspace per window restored by normal session restore; others from JSON.
- Export/import: JSON file via file picker (`ui::SelectFileDialog`).
- Alternative cheaper v1: map workspace = saved tab group, "switch" = close/open group. Recommend this for M4 (M), full service in M5 (L).

Effort L–XL, risk M (owned code, low churn except TabStripModel APIs).

Acceptance: create 3 workspaces with 5 tabs each, switch between them, restart browser, all restored with order and pinned state; export → delete → import restores; documented that cookies are shared.

### 6.6 Bookmarks

Native: full CRUD, folders, drag-drop, search, import (HTML, from other browsers), export (HTML) in `chrome://bookmarks` and bookmark manager; side panel bookmarks. Work: restyle; ensure import from Chrome/Edge/Firefox works on Windows (Chromium importer exists, `chrome/browser/importer/`, `chrome/utility/importer/` [U]). Effort S. Acceptance: import 1000-bookmark HTML, search, export round-trip identical count.

### 6.7 History

Native: `chrome://history` chronological with date groups, search, delete entries, clear browsing data; Incognito never writes history. ungoogled adds a flag to disable local history expiration [V]. Work: restyle; hide "Journeys"/clusters tab (Google-model based; may already be off in ungoogled [U]). Effort S. Acceptance: visits appear grouped by day; search works; delete single and range; incognito visits absent.

### 6.8 Downloads

Native: progress, pause/resume, cancel, retry, open, show in folder, history, sizes, duplicate names get ` (1)` suffix, download bubble. ungoogled `disable-download-quarantine.patch` [V] (note: removes Mark-of-the-Web? [U] — security-relevant, review). Work: restyle bubble + `chrome://downloads`; default "Ask where to save" off; setting for location exists. Effort S. Acceptance: download a 100 MB file, pause/resume, cancel, retry, duplicate filename handled, open/reveal work.

### 6.9 Privacy

| Item | Native | Work |
|---|---|---|
| Private windows | Native Incognito (Ctrl+Shift+N) | rename UI to "Private window" via strings (S) |
| Permissions, cookies, site data | Native (`chrome://settings/content`, page info) | defaults: block third-party cookies (S) |
| HTTPS indicators | Native; HTTPS-First mode exists | enable HTTPS-First by default (S) |
| Clear data | Native; ungoogled flag to clear on exit [V] | expose in settings (M) |
| Password manager | Native local password manager; stores in profile, encrypted with DPAPI on Windows | keep; no Google Password Manager sync/checkup (S) |

### 6.10 Settings

Chromium settings: `chrome://settings` (`chrome/browser/ui/webui/settings/settings_ui.cc` [V], frontend `chrome/browser/resources/settings/` [V]). Map ORBVERSE sections onto existing pages + a few new ones:

| ORBVERSE section | Source |
|---|---|
| Appearance | existing Appearance page + theme mode, custom accent (new control writing a pref consumed by color mixer), font choice, density |
| General | existing "On startup", default browser, language |
| Search | existing Search engine page; prepopulated engines in `components/search_engines/` (`template_url_prepopulate_data.cc` [V]); ungoogled adds engines collection flag [V] |
| Privacy & security | existing |
| Downloads | existing |
| Tabs | new small page: restore behaviour, scrolling tabs, hover cards, close-window-with-last-tab (ungoogled flags [V] surfaced as prefs) |
| Workspaces | new page (list, export/import) |
| Profiles | existing "You and Google" renamed "Profiles", Google sign-in removed (ungoogled) |
| Shortcuts | new read-only list in v1; customizable later (custom accelerators = XL) |
| Advanced | existing Advanced (system, reset) + link to `chrome://flags` |
| About Orbverse | about page (§4) |

Effort L total (many small patches on settings WebUI routes `chrome/browser/resources/settings/route.ts` [U], `settings_menu` [U]). Risk M (WebUI churn).

Themes: dark/light/system native; custom accent new pref `orbverse.accent_color`; startup/homepage/search/download location native.

### 6.11 Keyboard shortcuts

From `chrome/browser/ui/accelerator_table.cc` [V partly]:

| Shortcut | Chromium default | Status |
|---|---|---|
| Ctrl+L | focus omnibox (`IDC_FOCUS_LOCATION` [V]) | native |
| Ctrl+T / Ctrl+W | new / close tab | native |
| Ctrl+Shift+T | reopen closed tab | native |
| Ctrl+Tab / Ctrl+Shift+Tab | next / previous tab | native |
| Ctrl+R | reload | native |
| Ctrl+D | bookmark page | native |
| Ctrl+H | history | native |
| Ctrl+J | downloads | native |
| Ctrl+B | (unassigned) | **add** toggle sidebar |
| Ctrl+F | find | native |
| Ctrl+Shift+N | incognito | native |
| F11 | fullscreen | native |
| Alt+Left / Alt+Right | back / forward | native |
| Esc | stop loading / close omnibox popup / exit find | native |

Acceptance: automated: smoke test sends keys via CDP `Input.dispatchKeyEvent` — note browser accelerators are handled in the browser process, not reachable via CDP page input for all commands [U]; so key tests are manual checklist items, with Ctrl+L/T/W verified by CDP target counts where possible.

### 6.12 Performance

Chromium baseline performance is kept (official build, PGO). ORBVERSE rules: no extra processes, NTP with zero network, no background services. Measure: cold start time (process launch → first paint via `--enable-logging` timestamps or ETW), memory with 10 tabs (Task Manager), compare to ungoogled baseline of same version. Target: within ±5% of ungoogled.

### 6.13 Resolutions

Test 1366×768, 1440×900, 1920×1080 at 100/125/150%. CI smoke test can set window size via `--window-size=` and screenshot each (§9).

---

## 7. Gestures and AI option

### 7.1 Gestures

| Gesture | Status | Work |
|---|---|---|
| Two-finger horizontal swipe back/forward (precision touchpad) | Native: overscroll history navigation in `content/browser/renderer_host/overscroll_controller.cc` [V]; enabled on Windows with precision touchpads [U: on by default on Windows? flag `#overscroll-history-navigation`] | ensure enabled by default; restyle the arrow affordance (S) |
| Pinch zoom (touchpad / touch) | Native | none |
| Ctrl+wheel zoom | Native | none |
| Mouse back/forward (XButton1/2) | Native (`browser_root_view` / `APPCOMMAND_BROWSER_BACKWARD`) | none |
| Right-drag mouse gestures | Not native | new, off by default (L). Implement in browser process: intercept right-button drag in `RenderWidgetHostViewAura` event path or a `ui::EventHandler` pre-target handler on the `BrowserView` widget [U best hook]; recognise strokes (L=back, R=forward, U-D=reload, D-R=close tab); draw trail overlay; suppress context menu if gesture recognized. Risk M (context-menu interaction, input latency). Alternative: recommend a gesture extension (works because extensions are supported) and skip native implementation. **Recommend: extension in v1, native later only if needed.** |

### 7.2 AI option (off by default)

- **Google AI Mode search entry:** add a search engine entry "Google AI Mode" with URL template `https://www.google.com/search?q={searchTerms}&udm=50` [U: param value for AI Mode at the time of implementation; verify]. Add to prepopulated list via patch in `components/search_engines/` (or simpler: add at first run via default pref list). Not default. Caution: domain substitution may rewrite `google.com` in listed files — put it in a new file or check `domain_substitution.list`.
- **AI sidebar panel:** new side panel entry `kOrbAiPanel` hosting a `WebView` (`views::WebView`) loading a user-selected site: gemini.google.com, chatgpt.com, claude.ai, perplexity.ai. Normal web content, user's own login, cookies in the normal profile. No API keys, no data sent by ORBVERSE. Optional "Send page URL to panel" = copy URL to clipboard only (no injection) in v1. Chromium's side panel already has a `kWebView` entry id [V], suggesting precedent for web content in panels.
- Disabled by default; toggle in Settings → Advanced → "AI panel"; nothing loads until enabled.
- Limitation: some sites block embedding (`X-Frame-Options`) — a `WebView` in a side panel is a top-level WebContents, not an iframe, so XFO does not apply [U: verify login flows like Google sign-in which may detect embedded browsers].

---

## 8. Privacy and security defaults

**What ungoogled-chromium already does** (from its patches/docs [V partial]): removes Google API keys and services (Sync, Safe Browsing remote checks, translate, spellcheck downloads, field trials, crash upload, URL tracking pings), domain substitution of Google domains in code to block accidental requests, disables intranet redirect detector, DIAL discovery repeat, FedCM default off, adds many privacy flags (referrer, client hints removal, WebRTC IP policy, clear-data-on-exit), no auto-update.

**ORBVERSE defaults** (via prefs defaults patches in `chrome/browser/prefs/` or `master_preferences`/`initial_preferences` file shipped next to exe [U: ungoogled supports `initial_preferences`]):
- Block third-party cookies.
- HTTPS-First mode on.
- Do Not Track off by default (fingerprinting) — open question? Keep Chromium default (off).
- Search engine default: DuckDuckGo [proposal; open question].
- Password manager: on, local only.
- Prefetch/preload: "standard" off (no prediction service anyway).
- WebRTC IP policy: ungoogled default.
- Extensions: allowed; installs from Chrome Web Store need helper (see §11).

**Limitations:**
- No Safe Browsing (no Google API key) → no malicious-site/download warnings from Google. Mitigation: suggest uBlock Origin; certificate errors still enforced.
- Update lag: security patches arrive only when we rebuild; with ~2-day builds and dependence on ungoogled upstream timing, ORBVERSE will lag Chrome by days to 1–2 weeks. Users must update manually (no auto-updater). Plan: a lightweight "new version available" check against GitHub Releases API (one HTTPS GET to `api.github.com`, opt-in) in M5.
- Download quarantine patch [V exists] — verify if Mark-of-the-Web is preserved; prefer keeping MOTW (drop or override this patch if it removes it) [U].

---

## 9. Testing strategy

### 9.1 In CI

| Test | Feasible? | Notes |
|---|---|---|
| Patch apply check (Linux, every PR) | Yes, cheap (~20–40 min incl. tarball download) | `patch-check.yml` on `ubuntu-latest`: download tarball, apply all series, run `gn gen` with `--check`? (gn gen on Linux needs Windows toolchain args — run `gn gen` with `target_os="win"` impossible without SDK; skip; patch apply only) |
| Lint: `.icon` syntax, JSON, Python scripts | Yes | |
| `unit_tests` / `browser_tests` | **No in v1.** Each adds many hours of compile and GBs of disk on top of `chrome`. | Maybe later: build `views_unittests` subset only for patched views code [low value/cost ratio] |
| Smoke test of built exe on Windows runner | **Yes** | separate job after relay completes: download artifact, unzip portable build, run `scripts/smoke_test.py` |

### 9.2 Smoke test (Windows runner, ~10 min)

Using Playwright for Python `chromium.launch(executable_path=...)` or raw CDP over `--remote-debugging-port=9222` (chromedriver is built too [V: ninja target includes `chromedriver`] → Selenium is an alternative).

Steps:
1. Launch `chrome.exe --user-data-dir=%TEMP%\orbtest --no-first-run --remote-debugging-port=9222`.
2. Check `/json/version` → `Browser` contains expected version.
3. Open NTP; assert title, no network requests (CDP `Network.requestWillBeSent` count = 0 apart from chrome://).
4. Load `https://example.com`; assert title "Example Domain".
5. Load `https://www.youtube.com` (proprietary codec sanity) — optional, network-dependent.
6. Screenshots (`Page.captureScreenshot` captures page only; for browser chrome use `--window-size` + Windows `PrintWindow`/PowerShell screen capture via `System.Drawing` of the whole desktop) at 1366×768, 1440×900, 1920×1080, dark and light (`--force-dark-mode` [U] or pref).
7. Open 5 tabs, close, restart with session restore, verify targets.
8. Upload screenshots as artifact for human review.

### 9.3 Manual checklist for the user (shipped as `docs/TESTING.md`)

Per release, about 20 minutes on the user's PC:
- [ ] Installer runs (SmartScreen → More info → Run anyway); ORBVERSE icon on desktop/start menu.
- [ ] Portable zip runs from a folder; data stays in the folder.
- [ ] About Orbverse shows correct version.
- [ ] Every shortcut in §6.11 table.
- [ ] Tabs: new, close, duplicate, drag, pin, restore after restart.
- [ ] Sidebar: Ctrl+B, each panel.
- [ ] NTP: search, add shortcut, background image.
- [ ] Workspaces: create/switch/restart/export/import.
- [ ] Bookmarks import from Chrome/Edge.
- [ ] History search/delete; private window leaves no history.
- [ ] Download, pause/resume, cancel, retry, duplicate name.
- [ ] Touchpad swipe back/forward; pinch zoom; mouse side buttons.
- [ ] Dark/light/system; custom accent.
- [ ] YouTube plays (H.264/AAC/VP9); Netflix will NOT (no Widevine) — expected.
- [ ] Install an extension (uBlock Origin) via chromium-web-store or .crx.
- [ ] Resolutions/scaling look correct (if the user's screen allows).

---

## 10. Milestones / roadmap

Every milestone ends with a buildable GitHub pre-release.

| # | Name | Content | Exit criteria |
|---|---|---|---|
| M0 | Pipeline proof | Copy ungoogled-chromium-windows glue, build **unmodified** ungoogled-chromium x64 in our repo. Measure disk, stage count, durations. | Installer + zip in a release; numbers recorded in `docs/BUILDING.md` |
| M1 | Branding | BRANDING, icons, strings, install_static GUIDs/paths, About page, output names, smoke test job, Ctrl+B command stub | Installs side-by-side with Chrome/ungoogled as "ORBVERSE"; smoke test green |
| M2 | Design system | color mixer (dark+light), layout constants (density), Lucide icons for toolbar/tabs/menu, flat tab style | Screenshots match tokens; contrast checked |
| M3 | Chrome polish & defaults | privacy defaults, clutter removal, omnibox centring + lock icon, side panel restyle + Ctrl+B, settings reorganisation (Appearance accent, Tabs page), Private window naming | Manual checklist pass for these areas |
| M4 | NTP + workspaces v1 | `chrome://orbverse-ntp`; workspaces on saved tab groups; workspaces side panel | NTP zero network; workspaces survive restart |
| M5 | Sidebar rail + extras | icon rail; downloads/history/extensions panels; AI panel + AI Mode engine (off); update-check (opt-in); Inter UI font option | Feature acceptance criteria met |
| M6 | 1.0 | full manual test, docs, release notes, rebase onto latest stable | Stable release |
| Later | | full WorkspaceService; native mouse gestures; encrypted sync file to OneDrive/Drive folder; exe rename; ARM64; signing via SignPath | |

Ongoing from M0: track upstream releases; security-minor rebuilds take priority over feature work.

---

## 11. Risk register

| # | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| R1 | Runner disk too small for source + out + zip | M | **Blocker** | Measure in M0; `free_disk.ps1`; `symbol_level=0`; prune; zip only `out/` if needed. ungoogled proves it fits today. |
| R2 | Build exceeds 16 stages / 6 h job limit issues | L–M | High | Increase stage count (generated YAML); tune ninja timeout; keep per-stage overhead low (`-mx=1`). |
| R3 | GitHub changes free runner policy / artifact limits | L | Blocker | Watch changelog; fallback: user's or donated machine build (documented in BUILDING.md). |
| R4 | Patch rot every 4 weeks (UI files churn) | **H** | M | Small patches, prefer file overwrite and new files over edits; owned WebUI for NTP; Linux patch-check job; rebase right after ungoogled tags. |
| R5 | Security update lag | H | High (users exposed) | Prioritise security minors; fast path (no feature changes); in-browser opt-in update notice; README states lag honestly. |
| R6 | ungoogled-chromium(-windows) lags or stalls | M | High | Pin to their releases; if they stall, we can rebase their patches ourselves (expensive). |
| R7 | SmartScreen / AV warnings scare users | H | M | Clear install guide with screenshots; SHA-256 sums; apply to SignPath Foundation. |
| R8 | Chrome Web Store install blocked in ungoogled | H | M | Document chromium-web-store helper extension (github.com/NeverDecaf/chromium-web-store) and set `--extension-mime-request-handling=always-prompt-for-install` flag default (ungoogled flag [V: `add-flag-to-configure-extension-downloading.patch`]). |
| R9 | install_static/branding edits break installer | M | High | Change minimum fields; test install/uninstall/upgrade on runner in smoke job (`mini_installer.exe --system-level`? per-user default; silent `--do-not-launch-chrome` [U flags]). |
| R10 | Domain substitution mangles ORBVERSE strings/URLs | M | M | Keep new code in new files; check `domain_substitution.list` before editing a file. |
| R11 | Long feedback loop (~2 days per build) slows UI iteration | H | M | Batch work; mockups/screenshots reviewed before building; Linux dry-run patch apply; smoke screenshots. |
| R12 | Font bundling (Inter) renders worse than Segoe UI on Windows | M | L | Optional; default Segoe UI. |
| R13 | Legal/trademark: "Chrome"/"Google" marks, codecs | L | M | No Google marks in branding; proprietary codecs are in Chromium's ffmpeg build already shipped by ungoogled; note H.264 patent situation is the same as other Chromium forks [not legal advice]. |
| R14 | Upstream Windows SDK / toolchain version jumps (e.g. SDK 10.0.28000 install step [V]) | M | M | Copy ungoogled-windows prepare step updates each rebase. |

---

## 12. Honest limitations

1. No Chrome Sync, no Google account sign-in into the browser. Local profiles only.
2. No Widevine → Netflix, Disney+, Spotify web (DRM parts), Prime Video won't play.
3. No Safe Browsing warnings.
4. No Google Translate built-in page translation.
5. No auto-update in v1; manual download from GitHub Releases.
6. Unsigned binaries → SmartScreen warning every release.
7. Security fixes arrive later than Chrome (days to ~2 weeks).
8. Chrome Web Store installs need the chromium-web-store helper or manual `.crx`.
9. Workspaces share cookies/logins unless separate profiles are used.
10. Exe remains `chrome.exe` internally in v1 (Task Manager shows file description "ORBVERSE" [U: version resource uses BRANDING]).
11. Windows x64 only at first.
12. Each build takes ~1.5–3 days of CI wall time; bug-fix turnaround is slow.
13. No automated Chromium unit/browser test suites in CI; testing is smoke + manual.
14. Features depending on Google servers (Lens, Journeys clustering, Gemini in Chrome, spell check dictionary download [U: ungoogled may allow manual dictionaries]) are absent.

---

## 13. Open questions for the user

1. Default search engine: DuckDuckGo, Brave Search, Startpage, Bing, or Google?
2. Is it OK that the program file stays `chrome.exe` internally for v1 (users see "ORBVERSE" everywhere else)?
3. Logo: do you have an ORBVERSE logo/SVG, or should we design a simple one?
4. OK to apply to SignPath Foundation for free code signing later (needs your identity/contact in their application)?
5. Sidebar on the left (rail) or right (Chromium default)?
6. Should workspaces default to "tab sets" (shared logins) with optional per-profile isolation — as proposed?
