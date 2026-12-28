# Orbverse — Engineering Plan

> "Maximum capability. Minimum interface."
>
> Status: planning document, v2 (2026-12-27). v1 was written before the owner's design and decisions; v2 records them (see the decision log). The build pipeline exists (M0, in progress); the UI work (M1) is in progress.
> Repo: `nishanth-gith/OrbVerse-desktop-app` (public during development; see decision D9).
> Notation: **[V]** = verified against the real source tree or repo during planning; **[U]** = unverified, must be checked in the first milestone that touches it. **[Superseded]** = an earlier plan item replaced by a decision below; kept for history.

---

## Decision log

Decisions the owner made after v1 of this plan. Where they conflict with the body text, the decision wins. Body sections have been updated; superseded text is marked.

**2026-12-27**

| # | Decision | Affects |
|---|---|---|
| D1 | **Product name is exactly "Orbverse"** (not "OrbVerse" or "ORBVERSE") in the UI, the window title and the store listing. Lowercase `orbverse` is used in URLs and file names. `orbverse://` is an alias for `chrome://` (per the design's PagesMap; a typed `chrome://` address opens the same page). Internal exe name: unchanged from §4 (keep `chrome.exe` in v1) and still an open question. | §3.5, §4, everywhere |
| D2 | **The owner's design is authoritative** over the original master prompt: `design/` and `docs/DESIGN.md`. Geist + Geist Mono (OFL) replace Inter / JetBrains Mono. Tokens come from the design Foundations. The UI is mostly monochrome; `#0E7AFF` is used only in the logo. Corners 12 (tabs) / 18 (menus, prompts) / fully round (bars, buttons, fields); soft fills, no lines, one soft shadow. Sizes per DESIGN.md §1.3. | §5 (rewritten), §6.10, §11 R12 |
| D3 | **Logo is final and approved:** an open ring with a fused mid-grey (`#858585`) dot at the top end of the gap (about 1 o'clock), with a cut-out seam; ring in accent `#0E7AFF`. Wordmark = the logo replacing the "O", followed by "rbverse" in Geist SemiBold. Source files live in the repo branding area (`branding/icons/source/`, being added by the UI work). | §4, §13 |
| D4 | **Safari-style address bar is a core feature.** Unfocused: only the domain, centred, with a **lock** icon (the owner chose the lock over Chromium's tune icon); not secure = amber (`caution`) triangle + "Not secure". Reload sits inside the bar on the right. 2 px loading line under the address row. Click or Ctrl+L: the text glides left (~180 ms) and reveals the full URL, selected. Esc or blur returns it. Setting "Address bar: Centred \| Full address", default **Centred**. | §6.2 |
| D5 | **Smooth, subtle animation wherever it applies** (gliding, fading, sliding): 100–220 ms, ease-out, never blocks input, respects reduced motion (`prefers-reduced-motion` / Windows "Show animations" off). Built on Chromium's own animation infrastructure (`gfx::SlideAnimation`, `views::AnimationBuilder`, CSS transitions in WebUI). | §5.6 (new) |
| D6 | **Tabs on top by default.** Vertical tabs and side-panel position (left \| right) are user settings, using Chromium's native features where possible. | §6.1, §6.3 |
| D7 | **No accounts, no backend; local profiles only.** Workspaces per the design: an app-menu submenu, a create card, and an `orbverse://workspaces` page with export/import. No workspaces side panel or extra chrome. Detailed plan: `docs/WORKSPACES-PROFILES-PLAN.md` (being written). | §6.5, §6.10 |
| D8 | **Default search engine: Google** (decided 2026-12-28, owner: "the google thing is fine"). Searches open Google's own results page, as in Chrome; suggestions on. Same list in every country: Google, Bing, DuckDuckGo, Brave Search, Ecosia (+ Perplexity if Chromium's data has it); users switch in Settings > Search. AI Mode stays off (D11). "Clean results (Web view)" (Google `udm=14`) on by default. DuckDuckGo / Kagi in the designs were placeholders. Details: `docs/SEARCH.md`. [Superseded] ~~undecided~~ | §8, §13 |
| D9 | **Distribution: Microsoft Store (MSIX).** The Store signs the package, which avoids SmartScreen warnings for Store installs. An MSIX packaging step is added later. **No open-source licence, no SignPath:** the project is all rights reserved so it can be sold. Third-party licences must still be honoured with notices (Chromium BSD, ungoogled-chromium BSD, Geist OFL, Lucide ISC, and the rest of `chrome://credits`). The repo stays **public during development** to use free GitHub Actions minutes; the owner plans to make it private later. Consequence: on a private repo, Windows minutes count 2× against the free 2,000 min/month, which is far too little for a Chromium build, so later security-update builds need a temporary public period, paid minutes, or another runner. | §1, §3.6, §3.7, §11, §12 |
| D10 | **Updates:** ungoogled-chromium has no auto-updater. Store installs are updated by the Store. In-app wording: "A new version is out → Get it". | §3.7, §8, §12 |
| D11 | **Optional AI:** "AI Mode" as a search/suggestion option and an optional AI side panel. Both **off by default**. | §7.2 |
| D12 | Still open: see §13 (page dimming behind JS dialogs, internal exe name, remaining DESIGN.md §6 items). | §13 |

Resolved DESIGN.md §6 conflicts: 1 (centred bar: yes, default Centred), 2 (lock icon), 3 (design wins: monochrome, Geist, `#0E7AFF` logo only), 4 (design sizes), 5 (local profiles kept, no accounts), 6 (update wording), 7 (engine placeholder; Google decided 2026-12-28, D8), 9 (workspaces placement per design). Still open: 8, 10 (see §13).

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

Orbverse is a Windows desktop browser. It is a real Chromium fork: we take ungoogled-chromium (Chromium with Google services and phone-home removed), and add an Orbverse patch series for branding, design, and features. We never commit Chromium source to this repo. CI downloads a pinned Chromium tarball, applies the patches, and compiles on free GitHub Actions Windows runners. (Naming note, D1: the product is "Orbverse". v1 of this plan wrote "ORBVERSE"; that form survives only in superseded history and in current build output file names.)

### Hard constraints

| Constraint | Consequence |
|---|---|
| Budget ₹0 | Free GitHub-hosted runners only. No paid larger runners, no code-signing certificate, no server, no CDN. Signing comes from the Microsoft Store for MSIX installs (D9). |
| Public repo (during development, D9) | Actions minutes unlimited on standard runners. Every job is limited to 6 h. A workflow run is limited to 35 days [U: GitHub docs value; irrelevant at our scale]. The owner plans to make the repo private later; then Windows minutes count 2× against 2,000 free min/month, which cannot cover a Chromium build (see §11 R15). |
| All rights reserved (D9) | No open-source licence for Orbverse's own code. Third-party licences (Chromium BSD, ungoogled-chromium BSD, Geist OFL, Lucide ISC, all `chrome://credits` entries) must be honoured with notices in the product and the Store package. |
| Weak user PC | The user only downloads and tests the finished installer. All compile work is in CI. |
| This cloud dev session (Linux, 4 cores, 15 GB RAM, ~60 GB disk) | Cannot compile Chromium in reasonable time or disk. It writes patches, workflows, scripts, docs. It can download a Chromium tarball and partially check that patches apply (`quilt push -a` / `patch --dry-run`) — tarball is several GB; feasible but slow [U: measure]. |
| No accounts / backend (D7) | Local profiles only. No Chrome Sync. Workspaces are local, with file export/import. Possible later: encrypted export file written into a user's own OneDrive/Drive folder. |
| No Google-only services | No Sync, Gemini integration, Google Translate API, Safe Browsing API, Widevine CDM. |

### Key findings from planning research

1. **The relay build strategy is proven and we can copy it almost verbatim.** ungoogled-chromium-windows [V, cloned at commit used during planning] runs a chain of **16 sequential jobs** (`build-1` .. `build-16`) on `windows-2022`. Each job runs `build.py --ci -j 2`. `build.py` wraps ninja in a **4.5 h timeout** (`timeout=4.5*60*60`); on timeout it exits with code **124**, the stage action 7-zips the whole `build\src` tree (`-mx=3`) and uploads it as artifact `build-artifact` (retention 4 days). The next job downloads and unpacks the artifact and ninja resumes incrementally. When ninja finishes, `package.py` produces the installer and zip, uploaded as artifact `chromium`. A final `complete` job fails if `finished != true` after 16 stages.
2. **Current upstream versions at planning time** [V]: ungoogled-chromium `chromium_version.txt` = `159.0.8154.112`, `revision.txt` = `1`; `patches/series` has 109 entries. Their Windows flags use `is_official_build=true`, `symbol_level=0`, `chrome_pgo_phase=2`, `proprietary_codecs=true`, `ffmpeg_branding="Chrome"`, `enable_swiftshader=false`, `enable_rust=true`.
3. **Disk is the main blocker risk.** Standard Windows runners have 4 vCPU, 16 GB RAM, and an OS disk with limited free space (commonly cited ~14 GB guaranteed SSD, more free on C: in practice) [U: measure with `Get-PSDrive` in M0]. A Chromium tarball unpacked plus a release `out/` dir is tens of GB. ungoogled-chromium-windows works on `C:\` after pruning (they delete binaries via `pruning.list`) and with `symbol_level=0`. We must measure free space in M0 and add a disk-freeing step if needed.
4. **Artifacts are the state carrier, not cache.** The Actions cache is 10 GB per repo with eviction [U: current limit]; the build tree archive is larger and must survive between jobs, so artifacts are correct. Artifact upload of a multi-GB zip takes minutes per stage.
5. **Expected total build time: roughly 1–3 days of wall time per release** (many stages; each stage burns ~30–60 min on setup, download, unzip, zip, upload). [U: measure in M0; ungoogled-chromium-windows build history is the reference.]
6. Many requested features already exist in Chromium: tab groups, saved tab groups, side panel (bookmarks, reading list, history), vertical tab strip (a `vertical_tab_strip_region_view.cc` exists on Chromium `main` [V]), download bubble, Customize Chrome side panel, overscroll navigation. Orbverse effort should go into **theme, density, icons, branding, NTP, workspaces, and keyboard polish** — not reinventing the browser.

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
│   ├── series                  # Orbverse quilt series, applied AFTER ungoogled + windows patches
│   └── orbverse/
│       ├── branding/*.patch
│       ├── theme/*.patch
│       ├── ui/*.patch
│       ├── ntp/*.patch
│       ├── features/*.patch
│       └── defaults/*.patch
├── branding/                   # as built: overlay/ mirrors Chromium paths (see docs/BUILD.md)
│   ├── BRANDING                # replaces chrome/app/theme/chromium/BRANDING (as built: patch 0001-branding-file)
│   ├── icons/source/           # approved logo + wordmark SVG/PNG/ICO (D3)
│   ├── icons/png/{16,24,32,48,64,128,256}.png
│   ├── icons/win/orbverse.ico  # multi-size ICO
│   └── strings/                # string override notes / sed rules
├── resources/
│   ├── fonts/Geist/            # OFL licensed (D2; replaces Inter)
│   ├── fonts/GeistMono/        # OFL licensed (D2; replaces JetBrains Mono)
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
  3. Orbverse (`patches/series` of this repo)
- Domain substitution runs after patching in their flow [V: build.py applies `domain_substitution.list`]. **Orbverse patches must apply on the pre-substitution tree** and must not introduce Google domains that substitution would mangle unexpectedly. Rule: Orbverse patches never add `google.com` URLs except the explicit AI Mode / AI panel URLs, which must be checked against `domain_regex.list` [U: whether substitution rewrites strings in our added files — it only processes files listed in `domain_substitution.list`, so new files are safe; edits to listed files may be rewritten].
- One patch = one concern. Name prefix by area: `orbverse/theme/0001-color-mixer-dark.patch`.
- New files (icons, WebUI sources, fonts) are not patches. `scripts/apply_orbverse.py` copies them into the tree, then applies diffs that wire them into `BUILD.gn`/`.grd`. This keeps patches small and readable.
- Patch refresh tool: ungoogled's `devutils/update_patches.sh` / `devutils/validate_patches.py` [V: `devutils/` exists in both repos]. We run validation on Linux in this session against the source tarball.

### 2.3 Version pinning

- `orbverse_version.txt` = `<chromium_version>-orb<N>`. Chromium version comes from the pinned ungoogled submodule `chromium_version.txt`.
- Source tarball: ungoogled-chromium-windows `build.py --tarball` downloads the official Chromium release tarball (from `commondatastorage.googleapis.com/chromium-browser-official/` [U: exact URL, read `downloads.ini`]); default mode clones via their own source retrieval. Use the tarball path: no depot_tools `gclient sync`, smaller, deterministic. The `github.com/chromium/chromium` mirror is fine for reading code but cloning it is ~40+ GB of history and lacks DEPS-fetched third_party; do not use it for builds.
- Toolchain: pinned by Chromium itself (clang, rust from Google storage). ungoogled-chromium-windows downloads these via `downloads.ini`.
- All three pins (ungoogled submodule commit, Windows glue copy, Orbverse series) move together in one PR.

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

**Orbverse inserts between steps 4 and 5:** `python scripts/apply_orbverse.py --tree build/src` (copy branding, icons, fonts, WebUI; apply `patches/series`). And appends `flags.orbverse.gn` in step 7. Both are guarded by marker files so they run once (same idiom `build.py` uses with `RUST_FLAG_FILE`).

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
- `--fail-on-unused-args` means any unknown arg breaks the build: keep Orbverse args minimal.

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

Why 4.5 h ninja timeout: leaves ~1.5 h of the 6 h job for setup, unzip, zip, upload. Orbverse keeps this value; tune after M0 measurements.

ninja resume correctness: ninja uses file mtimes and `.ninja_log`/`.ninja_deps`. 7-Zip with `-mtc=on` preserves timestamps [V: flag used]. Keep identical absolute path (`C:\orbverse\build\src`) across stages, or ninja/clang deps and the toolchain paths break.

**Artifact limits** [U]: per-artifact size well above a few GB is accepted by `@actions/artifact` v2; artifact storage on public repos is free; retention we set to 1–4 days. Delete intermediate `build-artifact` at the end of a successful run.

**sccache / ccache:** not recommended initially. Reasons: cache backend needs storage (GHA cache is 10 GB per repo with eviction [U]; a full Chromium object cache is larger); official build with ThinLTO makes the final link dominate; clang-cl + sccache on Windows for Chromium is possible but fragile. Revisit later only for security-minor rebuilds, where most objects are unchanged — but there a Chromium version change alters many headers, so hit rate is low. **Decision: no compiler cache in v1.**

### 3.5 Packaging

`package.py` [V] copies `out/Default/mini_installer.exe` to `ungoogled-chromium_<ver>_installer_x64.exe` and builds a portable zip from the `out/Default` files (excludes `mini_installer.exe`, `chrome.packed.7z`, etc.). Orbverse edits:
- Output names: `ORBVERSE_<ver>_installer_x64.exe`, `ORBVERSE_<ver>_portable_x64.zip` (what the pipeline emits today, per `docs/BUILD.md`). **Per D1, rename to lowercase `orbverse_<ver>_installer_x64.exe` / `orbverse_<ver>_portable_x64.zip` / `orbverse_<ver>_SHA256SUMS.txt`** — pending pipeline change.
- Portable zip: Chromium supports `--user-data-dir`; add an `Orbverse Portable.cmd` launcher in the zip that runs the exe with `--user-data-dir="%~dp0User Data"` (exe stays `chrome.exe` in v1; see §4).
- mini_installer installs per-user to `%LOCALAPPDATA%\Orbverse\Application` once install_static modes are branded (§4; the in-progress branding patch sets `kProductPathName = L"Orbverse"`).
- Add SHA-256 sums file.
- **Later (D9): MSIX package for the Microsoft Store.** Wrap the built browser files in an MSIX (`makeappx`, with an `AppxManifest.xml`, Store identity, visual assets from the approved logo). The Store signs the package at submission, so no certificate is needed for Store installs. Open items: how Chromium's per-user install/registration (`setup.exe`, default-browser registration, ProgIDs) behaves inside MSIX containerisation [U]; Store policy for browsers built on their own engine [U: check current Microsoft Store policy text before submission].

### 3.6 Code signing

No certificate (₹0). CI binaries (installer, portable zip) are **unsigned**. Consequences:
- Windows SmartScreen shows "Windows protected your PC" on first run. User clicks "More info" → "Run anyway". Reputation builds slowly per file hash; every release resets it.
- Some antivirus may flag unsigned installers.
- **Decision (D9): distribution is through the Microsoft Store as MSIX.** The Store signs the package, so Store installs avoid the SmartScreen warning. The unsigned CI installer remains for development and testing.
- [Superseded by D9] ~~SignPath Foundation free OSS signing~~ — not used: Orbverse is not open source (all rights reserved), so it does not qualify, and the owner chose the Store route.

### 3.7 Releases

`release.yml`, triggered by `workflow_run` of a successful build on a tag `v*`, or manually: download `orbverse-x64` artifact, create GitHub Release (`gh release create`), attach installer, zip, `SHA256SUMS.txt`, release notes (Chromium version, ungoogled revision, Orbverse changes). Pre-releases for milestones before 1.0. (As built, the release step lives in `build-x64.yml` and runs for `v*` tags; see `docs/BUILD.md`.)

Public releases to users go through the Microsoft Store (D9); Store installs are updated by the Store (D10). GitHub pre-releases remain the development channel while the repo is public. Once the repo is private, GitHub Releases are no longer a public download channel.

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
| Product names | `chrome/app/theme/chromium/BRANDING` [V content: `PRODUCT_FULLNAME=Chromium` etc.] | Replace with `COMPANY_FULLNAME=The Orbverse Project`, `PRODUCT_FULLNAME=Orbverse`, `PRODUCT_SHORTNAME=Orbverse`, `PRODUCT_INSTALLER_FULLNAME=Orbverse Installer`, copyright line (D1; first committed version of the patch used "ORBVERSE"; the update to "Orbverse" is in progress) |
| UI strings ("Chromium") | `chrome/app/chromium_strings.grd` [V] (+ translated `.xtb` in `chrome/app/resources/`) | Patch English `.grd` messages to "Orbverse". Translations: either sed-replace "Chromium" in `chromium_strings_*.xtb` via script, or ship English-only text for brand string. Recommend scripted replacement, reviewed. |
| Install modes (registry keys, AppData folder, AppUserModelID, toast GUID) | `chrome/install_static/chromium_install_modes.h` [V] / `.cc`, `install_modes.h` [V] | Change `kProductPathName` to `Orbverse`, app GUID/CLSIDs to new values so Orbverse coexists with Chromium/ungoogled. **High care: wrong edits break installer/updater registration.** |
| Exe name | `chrome.exe` is hard-coded widely (installer, install_static, tests) | v1: **keep `chrome.exe`** internally; shortcut and window title say Orbverse. Renaming to `orbverse.exe` (lowercase per D1) is an XL, risky patch — defer [Decision; still listed in §13 because MSIX packaging may make the visible exe name matter more]. |
| App icons | `chrome/app/theme/chromium/` (`product_logo_*.png` [V: 256 exists], `win/chromium.ico` [V]), `chrome/app/theme/default_{100,200}_percent/chromium/` [U], Windows tiles/visual elements under `chrome/app/theme/chromium/win/` [U] | Replace files with same names (no code change). Sizes: 16, 22, 24, 32, 48, 64, 128, 256 PNG; ICO with 16/24/32/48/64/256 layers. As built: overlay files in `branding/overlay/` mirror Chromium paths; the approved logo (D3) sources are in `branding/icons/source/` and are rendered by a script in `branding/` (UI work in progress). |
| Logo and wordmark (D3) | — | **Final, approved.** Open ring in `#0E7AFF` with a fused mid-grey (`#858585`) dot at the top end of the gap (~1 o'clock) and a cut-out seam. Wordmark: the logo stands in for the "O", followed by "rbverse" in Geist SemiBold. `#0E7AFF` appears only in the logo (D2). Dark and light variants. |
| Installer icon / strings | `chrome/installer/mini_installer/` [V BUILD.gn], `chrome/installer/setup/` | uses BRANDING + icons |
| About page | `chrome://settings/help` (WebUI `chrome/browser/resources/settings/about_page/` [U]) | Show "Orbverse <orb ver>", "Based on Chromium <ver> (ungoogled-chromium <rev>)", licence notices link; no auto-updater (ungoogled has none). Update wording per D10: "A new version is out → Get it" (Store link for Store installs). [Superseded] ~~"Check GitHub for updates" link~~ — GitHub is not a user channel once the repo is private. |
| Credits / licences | `chrome://credits` | add Orbverse credits plus Geist/Geist Mono (OFL), Lucide (ISC); ungoogled already has `add-credits.patch` [V]. Required because Orbverse is all rights reserved but ships BSD/OFL/ISC components (D9). |
| User agent | `components/embedder_support/user_agent_utils.cc` [V] | **Keep the standard Chrome UA and client hints brand list unchanged** for site compatibility. Do not add "Orbverse" to UA. (Chromium's UA already reports "Chrome/<ver>"; client hints report "Chromium". That is acceptable.) |
| Internal URLs | `chrome://` scheme | `orbverse://` shown for Orbverse's own pages; typed `chrome://` opens the same page (design PagesMap, D1). Implementation detail [U]: display-only rewrite in the omnibox vs. a real scheme alias. |

Name rules (D1): **"Orbverse"** everywhere a person reads it — window title, menus, About, installer, Store listing. Lowercase **`orbverse`** in URLs (`orbverse://settings`), file names and identifiers. Never "ORBVERSE" or "OrbVerse" in the product. [Superseded] ~~Window title canonical form "ORBVERSE"~~.

---

## 5. Design system inside Chromium

> **Source of truth (D2):** the owner's design — `design/` and `docs/DESIGN.md` (§1 tokens, §2 components). Where this section and DESIGN.md disagree, DESIGN.md wins. The v1 tokens from the original master prompt are kept at the end of §5.1 as superseded history.

### 5.1 Tokens

Colour (from the design Foundations). Mostly monochrome: the main button is `ink` on `base`; there is **no UI accent**. `#0E7AFF` is used only in the logo.

| Token | Dark | Light | Use |
|---|---|---|---|
| `base` | `#191919` | `#F7F7F7` | Window frame, tab row, address row, NTP, Orbverse pages |
| `fill` | `#272727` | `#E9E9E9` | Address bar at rest, current tab, filled buttons |
| `pop` | `#242424` | `#FFFFFF` | Menus, prompts, bubbles, find bar, hover card |
| `sel` | `#323232` | `#EFEFEF` | Picked option, hovered row, address bar while typing, secondary pills, fields in prompts |
| `ink` | `#F2F2F2` | `#171717` | Active text and icons; main button background |
| `dim` | `#A0A0A0` | `#5E5E5E` | Secondary text, idle icons, focus ring |
| `off` | `#6B6B6B` | `#8A8A8A` | Switch track when off |
| `caution` | `#F5A524` | `#9A4D00` | Not secure, bad certificate, dangerous site or file |
| `live` | `#FF7A70` | `#C8281E` | Site using location, camera or microphone |
| shadow (`edge`) | `0 12px 48px rgba(0,0,0,.55)` | `0 12px 48px rgba(0,0,0,.16)` | The only shadow; floating panels |
| logo accent | `#0E7AFF` | `#0E7AFF` | Logo only (D3) |

Tab-group colours (name in the colour, on a pill of the same colour at 12 %):

| Group | Dark | Light |
|---|---|---|
| Gray | `#A8A8A8` | `#5C5C5C` |
| Blue | `#7FB0FF` | `#2457C5` |
| Red | `#FF8A80` | `#B3261E` |
| Yellow | `#E9C46A` | `#7A5A00` |
| Green | `#7FD1A0` | `#1E6B3C` |
| Pink | `#F29AC0` | `#A3275F` |
| Purple | `#BFA2FF` | `#6233C4` |
| Cyan | `#74D3DC` | `#0B6470` |
| Orange | `#F2A268` | `#9A4D00` |

Further derived values (address-bar hover mix, selection at 26 % `ink`, page-modal scrim, find highlight, window tint) are in DESIGN.md §1.1. Grey text keeps ≥ 4.5:1 contrast on every tint.

Shape (D2): corners **12** on tabs, **18** on menus and prompts, **fully round** on bars, buttons and fields. Soft fills instead of lines: no separators between rows, no outlines on tabs, fields or prompts. One soft shadow (`edge`) on floating panels. No gradients. Focus: 2 px ring in `dim`, offset 1, keyboard focus only.

Settings impact: [Superseded] ~~custom accent colour setting (`orbverse.accent_color`)~~ → replaced by the design's **window tint** (Settings → Appearance → Colour), which mixes a hue into `base`/`fill`/`pop`/`sel` (DESIGN.md §1.1, `tones()` in `design/source/src/more.js`).

<details><summary>[Superseded by D2] v1 tokens from the original master prompt</summary>

| Token | Dark (given) | Light (proposed) |
|---|---|---|
| bg / primary surface | `#1E1E1E` | `#FFFFFF` |
| secondary surface | `#252526` | `#F3F3F3` |
| border | `#3C3C3C` | `#D4D4D4` |
| text | `#D4D4D4` | `#1F1F1F` |
| secondary text | `#858585` | `#6E6E6E` |
| accent | `#0E7AFF` | `#0A66D9` |
| success / error / warning | `#4EC9B0` / `#F48771` / `#CCA700` | `#1E8A73` / `#C4314B` / `#8A6D00` |

v1 shape: radius 4 px (controls), 6 px (popups), 1 px popup borders, no shadows. All replaced by the design.

</details>

### 5.2 Color pipeline

Chromium UI colors flow: `ui/color/color_id.h` [V] + `chrome/browser/ui/color/chrome_color_id.h` [V] define IDs → mixers (`ui/color/*_mixer.cc`, `chrome/browser/ui/color/chrome_color_mixer.cc` [V], `material_*_color_mixer.cc` [U names]) → `ColorProvider` per window, keyed by `ColorProviderKey` (color mode, contrast, user color, custom theme).

Orbverse approach:
1. Add `chrome/browser/ui/color/orbverse_color_mixer.{h,cc}` registered **last** in the mixer chain (so it overrides Material You defaults). Register via the function that adds chrome mixers (`AddChromeColorMixers` [U exact name, in `chrome/browser/ui/color/chrome_color_mixers.cc`]).
2. Map tokens to existing IDs: `kColorSysSurface*`, `kColorSysPrimary`, `kColorFrameActive`, `kColorTabBackgroundActiveFrameActive`, `kColorToolbar`, `kColorOmniboxBackground`, `kColorSidePanelBackground`, etc. Full list built in M1 by grepping `chrome_color_id.h`.
3. Disable dynamic color (Material You `user_color` seed). Chromium's `kColorSys*` tokens are generated from a seed color; overriding the system tokens in the last mixer with the grey palette of §5.1 is the cleanest. [Superseded by D2] ~~make accent the seed~~ — there is no UI accent. Window tint (§5.1) is applied in the same mixer.
4. WebUI pages (NTP, settings, history, downloads, bookmarks) use CSS variables `--color-sys-*` / `--cr-*` generated from the same ColorProvider (`chrome://theme/colors.css` [U]). Overriding mixers propagates to WebUI automatically for most pages. Remaining hard-coded CSS gets small patches.
5. Theme modes: Chromium already has Light/Dark/Device (`ThemeService` browser color scheme) [V-ish: exists in Customize Chrome]. Map Orbverse "dark/light/system" to it. No new pref needed.

### 5.3 Fonts

**Decision (D2): Geist for UI text, Geist Mono for technical values** (URLs in pages, version strings, error codes). Both OFL-1.1. Type scale from DESIGN.md §1.2: window, menus, rows 13/20 weight 400; group name and prompt title 13/20 weight 500; page title 24/32 500; error title 28/34 500; error body 15/23 400; Geist Mono 13/20 (12 on error codes). British spelling in UI copy ("Colour").

- Views UI: bundle Geist as a private font loaded at startup (`AddFontMemResourceEx` / DirectWrite custom collection) and set the default `FontList` to `Geist, 13px`. Patch area: `ui/gfx/font_list.cc` default font description (`FontList::SetDefaultFontDescription`) [U]. Size M, risk M. Segoe UI stays as the fallback if Geist fails to load. Check rendering at 100 % DPI early.
- WebUI: bundle Geist / Geist Mono woff2 in Orbverse WebUI resources; `font-family: Geist, "Segoe UI", system-ui` and `"Geist Mono", Consolas, monospace`. Web content default fonts untouched.
- Licensing: OFL-1.1; add both to `chrome://credits` and the Store package notices (D9).
- [Superseded by D2] ~~v1 plan: keep Segoe UI early, Inter as an optional setting in M3/M5; JetBrains Mono for code.~~

### 5.4 Icons (Lucide → Chromium vector icons)

- Chromium views icons are `.icon` files: a text command list (`CANVAS_DIMENSIONS, 24`, `MOVE_TO`, `R_LINE_TO`, `CUBIC_TO`, `CIRCLE`, `CLOSE`, `STROKE`, `CAP_ROUND`...) compiled by `components/vector_icons/aggregate_vector_icons.py` [U path; README at `components/vector_icons/README.md` V]. Chrome icons are in `chrome/app/vector_icons/` [V BUILD.gn].
- Lucide is 24×24, stroke 2, round caps/joins, no fills. The `.icon` format supports `STROKE` and `CAP_ROUND` [U: verify `JOIN_ROUND` support; if missing, convert to filled outlines].
- `scripts/lucide_to_icon.py`: parse SVG (`path`, `circle`, `line`, `polyline`, `rect`) → absolute/relative commands; emit `.icon` with `CANVAS_DIMENSIONS, 24`, `STROKE, 1.5` (D2: icons are 16 px with stroke 1.5; 14 px inside the address bar and on close buttons; 20 for the swipe arrow; 24 on error pages; v1 proposed 1.75 [Superseded]), `CAP_ROUND`. Arcs (`A`) need conversion to cubic béziers. Fallback: render to filled outline with a stroke-to-path tool (Inkscape `--actions=object-stroke-to-path`) then convert fills.
- Replace by **overwriting the existing icon files with the same names** (e.g. `back_arrow`, `forward_arrow`, `reload`, `star`, `download`, `browser_tools`/`more_vert` [U names]) — no code change, the cleanest patch. Chromium has refresh variants (`*_chrome_refresh.icon`) [U]; overwrite those too.
- Lucide license ISC — credit it. The design's icon map (DESIGN-GUIDE "Icons" table, `design/pictures/Icons.png`) lists which Lucide icon replaces which Chromium icon (e.g. `lock` in the address bar per D4, `panel-left` for tabs on the side).

### 5.5 Density / compact metrics

- `ChromeLayoutProvider` (`chrome/browser/ui/views/chrome_layout_provider.cc` [V]) and `ui/views/layout/layout_provider.h` [V] provide insets, distances, corner radii (`ShapeContextTokens`, `Emphasis` radii).
- Tab and toolbar sizes: `GetLayoutConstant(...)` in `chrome/browser/ui/layout_constants.cc` [U path]: `TAB_HEIGHT`, `TOOLBAR_BUTTON_HEIGHT`, `LOCATION_BAR_HEIGHT`, etc.
- **Targets (D2, from DESIGN.md §1.3):**

| Part | Value |
|---|---|
| Tab row | 40 high; tabs 32 high, radius 12, max 220 wide, gap 4; below 96 wide non-current tabs shrink to icon (36) |
| Window buttons | 46 × 40 (Windows style) |
| Address row | 44 high, padding `0 8 6`; bar 36 high, fully round (radius 18), fills the width |
| Toolbar buttons | 32 × 32, radius 16 |
| Icons | 16 px, stroke 1.5 (14 in the address bar) |
| Menus | 272 wide (context menus 264), radius 18, padding 8; rows 32 high, radius 10; sets separated by an 8 px gap, never a line |
| Prompts | 320–360 wide, radius 18, padding 18; buttons 32-high pills |
| Two-line rows | 48 min height, radius 12 |
| Pages (WebUI) | 704 wide; 960 with a 170-wide section list; rows 44 |
| Switch | 36 × 22, knob 16 |
| Loading line | 2 px under the address row, `ink` |
| Side panel | 300 wide (AI panel 340) |
| Bookmarks bar | 34 high, off by default |

  Patch the constants directly (S) — Chromium removed the old "touch/compact" modes, so we cannot rely on a toggle.
- [Superseded by D2] ~~v1 targets: toolbar 36, tab 32, omnibox 28, toolbar button 28, icon 16.~~
- Validate at 1366×768, 1440×900, 1920×1080 and 125%/150% scaling.

### 5.6 Motion (D5)

Smooth, subtle animation wherever it applies: gliding, fading, sliding.

- Duration 100–220 ms, ease-out. Never blocks input: a click or key press during an animation acts immediately (animations jump to their end state or are interrupted).
- Respect reduced motion: `prefers-reduced-motion` in WebUI; in Views, `gfx::Animation::ShouldRenderRichAnimation()` / Windows "Show animations in Windows" off → no animation. The loading line also stops under reduced motion (DESIGN.md §1.3).
- Use Chromium's own infrastructure only: `gfx::SlideAnimation` / `gfx::LinearAnimation`, `views::AnimationBuilder`, layer opacity/transform animations, `gfx::Tween::EASE_OUT`; CSS transitions in WebUI. No new animation framework.
- Known uses: address-bar glide on focus (180 ms, D4); loading line (0.9 s cycle); menu and prompt fade/slide-in; tab open/close and reorder glide (native tab animations, retuned); side panel slide; hover card fade; find bar slide; swipe-arrow fade. The UI work applies the rule wherever a state change is visible.
- Design note: DESIGN.md §1.4 says "motion is nearly absent" — D5 widens that to subtle motion everywhere it helps, within the limits above.

---

## 6. Feature-by-feature implementation spec

Legend: **Native** = Chromium already does it (maybe restyle only). Effort S < 2 days patch work, M ≤ 1 week, L ≤ 3 weeks, XL > 3 weeks (one developer-equivalent; with Claude writing patches and a ~2-day build cycle, calendar time is longer). Risk = rebase/patch-rot + correctness risk.

### 6.1 Tab bar

| Item | Native? | Orbverse work | Areas | Effort | Risk |
|---|---|---|---|---|---|
| Multiple tabs, new/close | Native | restyle | `chrome/browser/ui/views/tabs/tab_strip.cc` [V], `tab.cc`, `tab_style_views.cc` [U] | S | L |
| Duplicate tab | Native (context menu "Duplicate") | none | `chrome/browser/ui/tabs/tab_menu_model.cc` [U] | — | — |
| Drag reorder, tear-off | Native | none | `tab_drag_controller.cc` [U] | — | — |
| Context menu | Native | prune items (remove "Send to devices", Google-only entries already removed by ungoogled) | `tab_menu_model.cc` | S | L |
| Overflow | Native: tabs shrink, then scroll (ungoogled has `add-flag-to-scroll-tabs.patch` [V]) | default scrolling on | flag default | S | L |
| Pinned tabs | Native | restyle | — | S | L |
| Loading indicator | Native (throbber) | recolor to `ink` via mixer (no accent, D2); plus the 2 px loading line under the address row (D4) | `tab_icon.cc` [U] | S | L |
| Favicons | Native | — | — | — | — |
| Restore on restart | Native (Settings → On startup → Continue where you left off) + Ctrl+Shift+T | make "continue where you left off" the default | `chrome/browser/prefs/session_startup_pref.cc` [U] default | S | L |
| Tab style (D2): 32 px pill tabs, radius 12, no separators, no outlines, current tab filled `fill`; close button only on current/hovered tab | Partial | custom `TabStyle` paint | `chrome/browser/ui/views/tabs/tab_style_views.cc` [U] | M | M (churn) |
| Tab position (D6): **top by default**; vertical tabs (left) as a user setting | Native vertical tab strip exists on recent Chromium (`vertical_tab_strip_region_view.cc` [V on `main`]; availability in our pinned version [U]) | expose as a setting (Settings → Appearance / Tabs) and restyle; design: `SideTabs`, icon `panel-left` | `views/tabs/vertical/` [U] | M | M |

Acceptance: 50 tabs open, reorder by drag, pin/unpin, duplicate, close via middle-click; restart restores all including pinned; overflow scrolls with wheel; loading spinner uses `ink`; vertical tabs setting switches layout and persists. Test: manual checklist + smoke test opens 10 tabs via CDP and verifies `Target.getTargets` count after restart with `--restore-last-session`.

### 6.2 Toolbar and omnibox

| Item | Native? | Work | Areas | Effort | Risk |
|---|---|---|---|---|---|
| Back/forward/reload/stop | Native | Lucide icons, sizes | `chrome/browser/ui/views/toolbar/toolbar_view.cc` [V], `back_forward_button.cc`, `reload_button.cc` [U] | S | L |
| Omnibox autocomplete, history/bookmark suggestions | Native | styling: bar 36 high fully round, `fill` at rest / `sel` while typing; popup `pop`, radius 18 | `chrome/browser/ui/views/location_bar/location_bar_view.cc`, `chrome/browser/ui/views/omnibox/omnibox_popup_view_webui*` or `omnibox_result_view.cc` [U] | M | M |
| Secure indicators (D4) | Native (tune icon) — Chromium shows "page info" tune icon; no padlock | **Decided: lock** (14 px, `dim`) for secure pages; not secure / bad certificate = `triangle-alert` + "Not secure" in `caution` (amber). Private window adds `hat-glasses` before the lock. | `components/omnibox/browser/location_bar_model_impl.cc`, `LocationIconView` [U] | S | M |
| Bookmark star | Native | icon | — | S | L |
| Downloads button | Native (download bubble / toolbar icon) | icon, accent progress ring | `chrome/browser/ui/views/download/bubble/` [V row view] | S | L |
| Profile button | Native (ungoogled has `add-flag-to-show-avatar-button.patch` [V]) | show only when >1 profile | flag default | S | L |
| Main menu | Native (app menu) | prune items (Google-only gone already); everyday items + "More" submenu per design; add "Workspaces" submenu (D7) and "Profiles" (shown only with >1 profile) | `chrome/browser/ui/toolbar/app_menu_model.cc` [U] | M | M |
| Remove clutter | — | hide: Chrome Labs, Lens, Side Search, tab search left position, "Share" | flags / prefs defaults / patches | S | L |
| **Safari-style centred address bar (D4, core feature)** | No | See below | `location_bar_view.cc`, `omnibox_view_views.cc`, `toolbar_view.cc` [U] | L | M |
| [Superseded by D4] ~~Centre omnibox visually: flex fill + max width centred~~ | — | — | — | — | — |

**Safari-style address bar spec (D4; design: DESIGN.md §2.1, `design/pictures-new/AddressBar.png`):**
- Bar keeps its full width (fills the address row). Back and Forward stay outside on the left.
- **Unfocused:** only the domain (`www.` stripped), **centred** on the whole bar, preceded by a 14 px **lock** in `dim`. Not secure: amber triangle + "Not secure". New tab, unfocused: `search` icon + "Search or enter address", centred. Live/status icons (camera, location, key, zoom, pop-up blocked) sit right of the text; the left spacer grows to keep the domain centred.
- **Reload inside the bar on the right** (26 × 26 round, 14 px icon); becomes Stop while loading. A **2 px loading line** runs under the address row.
- **Click or Ctrl+L:** the domain **glides left (~180 ms, ease-out)** while the rest of the URL fades in; the field ends left-aligned with the **full URL selected**. Background `sel`; reload and live icons hide.
- **Esc or blur:** glides back to the centred state.
- Reduced motion: no glide, instant switch (D5).
- **Setting:** Settings → Appearance → "Address bar: Centred | Full address", default **Centred**. Right-click menu on the bar has "Always show full address".
- Site prompts (permissions, page info) anchor under the centred lock; browser-icon prompts under the bar's right end.
- Implementation approach: DESIGN.md §7 ("Centred omnibox (Safari)"): custom `LocationBarView` layout, simplified-domain display, `gfx::SlideAnimation` for the glide, reload as a trailing in-bar button. Work in progress in the M1 patch series.

Acceptance: keyboard-only flow works (Ctrl+L, type, arrows, Enter); suggestions show history + bookmarks + search; unfocused bar shows centred domain with lock; Ctrl+L glides and selects the full URL; Esc returns; HTTP page shows amber "Not secure"; "Full address" setting restores a left-aligned full URL; no Google-branded items in toolbar/menu.

### 6.3 Collapsible sidebar (Ctrl+B)

Chromium has the **side panel** (`chrome/browser/ui/views/side_panel/side_panel_coordinator.cc` [V]) with entries enumerated in `chrome/browser/ui/side_panel/side_panel_entry_id.h` [V: `kReadingList`, `kBookmarks`, `kHistoryClusters`, `kCustomizeChrome`, `kExtension`, …]. It opens one panel at a time on the right (option for left in settings [U: "Show side panel on left/right" exists]). **Decision (D6): side panel position left | right is a user setting**, using Chromium's native option where it exists. Design default: right; 300 wide (AI panel 340).

| Panel | Native? | Work |
|---|---|---|
| Bookmarks | Native (`kBookmarks`, WebUI `chrome/browser/resources/side_panel/bookmarks/` [V]) | restyle |
| Reading list | Native (`kReadingList`, `chrome/browser/ui/webui/side_panel/reading_list/` [V]) | restyle |
| History | Native-ish: `kHistoryClusters` is Journeys (clustered); a plain history side panel exists in recent versions [U] | if missing: new entry hosting `chrome://history/?panel` view (M) |
| Downloads | Not native in side panel | new entry `kOrbDownloads` hosting a compact `chrome://downloads` WebUI view (M) |
| Workspaces | [Superseded by D7] ~~new side panel entry `kOrbWorkspaces`~~ | No side panel. Workspaces live in an app-menu submenu and `orbverse://workspaces` (see 6.5). |
| Extensions | Native extension side panels (`kExtension`) + extensions menu | an "Extensions" entry listing installed extensions with toggles = embed `chrome://extensions` compact (M) |
| Icon rail | New; **not in the design** | a slim vertical rail (36 px) with icons for each panel; `BrowserView` layout change (`chrome/browser/ui/views/frame/browser_view.cc` [V], `browser_view_layout.cc` [U]). L, risk H. Deprioritised: the design has no rail (minimal chrome); revisit only if the owner asks. |

**Ctrl+B conflict:** Ctrl+Shift+B is bookmark bar; **Ctrl+B is unassigned in Chromium on Windows** [V by reading accelerator table: `IDC_SHOW_BOOKMARK_BAR` uses `VKEY_B` with shift — confirm modifiers in M1]. Add `{ui::VKEY_B, ui::EF_CONTROL_DOWN, IDC_ORB_TOGGLE_SIDEBAR}` in `chrome/browser/ui/accelerator_table.cc` [V], new command id in `chrome/app/chrome_command_ids.h` [V], handler in `chrome/browser/ui/browser_command_controller.cc` [V]. Note: web pages using Ctrl+B (bold in editors like Google Docs) lose the shortcut because browser accelerators are processed first only for "reserved" commands; non-reserved accelerators go to the page first [U: verify `IsReservedCommandOrKey` behaviour]. **Recommend not reserving Ctrl+B** so rich-text editors keep bold; sidebar toggles when the page does not consume it.

Phasing: restyled native side panel + Ctrl+B toggling last-used panel + panel switcher dropdown (Chromium has a header combobox [U]) + left/right setting — part of the UI implementation (M1, §10). [Superseded] ~~M5 = icon rail~~.

Acceptance: Ctrl+B opens/closes; state persists per window; panels render in theme; width resizable (native) and remembered.

### 6.4 New tab page

Chromium's NTP is `chrome://new-tab-page` (`chrome/browser/ui/webui/new_tab_page/new_tab_page_ui.cc` [V], frontend `chrome/browser/resources/new_tab_page/` [V]). It is heavily Google-tied (doodles, OneGoogleBar, modules); ungoogled stubs much of it and adds `add-flag-for-custom-ntp.patch` [V].

**Decision: build a new, small WebUI `chrome://orbverse-ntp`** rather than patching the Google NTP. Reasons: the stock NTP is large, Google-coupled, and churns each release; a small self-owned page rebases cleanly.

- Files: `chrome/browser/ui/webui/orbverse_ntp/orbverse_ntp_ui.{h,cc}` (WebUIController + `WebUIConfig`), Mojo interface `orbverse_ntp.mojom` for: top sites (`history::TopSites`), recent pages (`HistoryService::QueryHistory`), custom shortcuts (prefs list), background image (file in profile dir), search (uses default `TemplateURLService` engine). Frontend in `webui/orbverse_ntp/` (TypeScript + Lit like other Chromium WebUI; or plain TS + HTML templates to minimize deps).
- Wire as NTP: override `chrome::kChromeUINewTabURL` mapping in `chrome/browser/search/search.cc` / `ntp` URL selection [U exact function: `GetNewTabPageURL`], register in `chrome/browser/ui/webui/chrome_web_ui_configs.cc` [U].
- Content: Orbverse wordmark (small, D3; design `NewTab`/`NewTabLight`), search box (focus on load; typing redirects to omnibox like stock NTP "fakebox" or submits to engine), up to 8 top sites tiles, user shortcuts (add/edit/remove, drag order), "Recent" list (last 5), settings gear (opens customize dialog: background image, show/hide sections, link to chrome://settings). No feeds/ads/news.
- Effort L, risk M (Mojo + WebUI plumbing; once in, low churn).

Acceptance: NTP loads < 100 ms after tab open on test machine; offline works; no network requests (verify via CDP `Network` domain: zero requests); background image persists; works in Incognito (no history/top sites shown).

### 6.5 Workspaces

> **Decision (D7):** workspaces follow the design — an app-menu submenu (`WorkspaceSwitch`), a create card (`WorkspaceNew`) and an `orbverse://workspaces` page (`Workspaces`) with export/import. No side panel, no extra chrome. Local only, no accounts. Local profiles are kept (design `ProfilePicker`, `ProfileSwitch`, `Profiles`). The detailed plan is being written in `docs/WORKSPACES-PROFILES-PLAN.md` and supersedes this section where they differ.

**Native building blocks:** Tab groups + **saved tab groups** (`chrome/browser/ui/tabs/saved_tab_groups/` [V]) persist named groups locally (sync not required). Separate **profiles** give true isolation (cookies, storage, extensions).

**Honest isolation statement:** A workspace in Orbverse v1 is a **named set of tabs** (order, pinned state). It does **not** isolate cookies/logins. For isolation, users create a separate **profile**; we expose "Open workspace in its own profile" as an option.

Design (new code, `chrome/browser/orbverse/workspaces/`):
- `WorkspaceService` (KeyedService per profile). Data: `{id, name, color, tabs:[{url,title,pinned,group_id?}], active_index, created, modified}` stored as JSON in `<profile>/OrbverseWorkspaces.json` (or prefs dict). One workspace active per window.
- Switch = save current window's tabs to workspace A, close them, open workspace B's tabs (lazy-load: create tabs discarded via `TabStripModel` + `discards` to avoid loading all) [U: API for creating discarded tabs; fallback load-on-activate].
- Create / rename / delete / switch from the app-menu Workspaces submenu and `orbverse://workspaces` (D7); Ctrl+Alt+1..9 optional. [Superseded] ~~sidebar workspaces panel~~.
- Restore: active workspace per window restored by normal session restore; others from JSON.
- Export/import: JSON file via file picker (`ui::SelectFileDialog`).
- ~~Alternative cheaper v1: map workspace = saved tab group.~~ **[Superseded]** Decided in `docs/WORKSPACES-PROFILES-PLAN.md`: an Orbverse `WorkspaceService` per profile storing tabs, pinned tabs, groups and history in `<profile>/Orbverse/workspaces.json` (saved tab groups can't hold pinned tabs or nested groups). That document takes precedence. Milestone: M2.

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

Chromium settings: `chrome://settings` (`chrome/browser/ui/webui/settings/settings_ui.cc` [V], frontend `chrome/browser/resources/settings/` [V]). Map Orbverse sections onto existing pages + a few new ones:

| Orbverse section | Source |
|---|---|
| Appearance | existing Appearance page + theme mode, window tint "Colour" (D2; replaces v1 custom accent), **"Address bar: Centred \| Full address"** (D4, default Centred), tab position top \| side (D6), side panel left \| right (D6). [Superseded] ~~custom accent, font choice, density~~ |
| General | existing "On startup", default browser, language |
| Search | existing Search engine page (default engine Google, D8; AI Mode entry off by default, D11) plus Orbverse rows "Show search suggestions" and "Clean results (Web view)" (`docs/SEARCH.md`, `patches/orbverse/search/`); prepopulated engines in `third_party/search_engines_data/resources/definitions/prepopulated_engines.json` (DEPS repo) and the per-country list in `components/regional_capabilities/` [V]; ungoogled adds engines collection flag [V] |
| Privacy & security | existing |
| Downloads | existing |
| Tabs | new small page: restore behaviour, scrolling tabs, hover cards, close-window-with-last-tab (ungoogled flags [V] surfaced as prefs) |
| Workspaces | `orbverse://workspaces` page (list, create, export/import) per design (D7) |
| Profiles | existing "You and Google" renamed "Profiles", Google sign-in removed (ungoogled); local profiles only, no accounts (D7) |
| Shortcuts | new read-only list in v1; customizable later (custom accelerators = XL) |
| Advanced | existing Advanced (system, reset) + link to `chrome://flags` |
| About Orbverse | about page (§4) |

Effort L total (many small patches on settings WebUI routes `chrome/browser/resources/settings/route.ts` [U], `settings_menu` [U]). Risk M (WebUI churn).

Themes: dark/light/system native; window tint pref (name TBD in M1) replaces [Superseded] ~~`orbverse.accent_color`~~; address-bar mode pref (Centred/Full, D4); startup/homepage/search/download location native. Settings pages follow the design layout: 704 wide, 960 with a section list (§5.5).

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

Chromium baseline performance is kept (official build, PGO). Orbverse rules: no extra processes, NTP with zero network, no background services. Measure: cold start time (process launch → first paint via `--enable-logging` timestamps or ETW), memory with 10 tabs (Task Manager), compare to ungoogled baseline of same version. Target: within ±5% of ungoogled.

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

> **Decision (D11):** two optional AI features, both **off by default**: "AI Mode" as a search engine / suggestion option (design `AiModeSuggest`) and an optional AI side panel (design `AiPanel`, 340 wide, setup state shown until enabled).

- **AI Mode search entry (and suggestion row when enabled):** add a search engine entry "Google AI Mode" with URL template `https://www.google.com/search?q={searchTerms}&udm=50` [U: param value for AI Mode at the time of implementation; verify]. Add to prepopulated list via patch in `components/search_engines/` (or simpler: add at first run via default pref list). Not default. Caution: domain substitution may rewrite `google.com` in listed files — put it in a new file or check `domain_substitution.list`.
- **AI sidebar panel:** new side panel entry `kOrbAiPanel` hosting a `WebView` (`views::WebView`) loading a user-selected site: gemini.google.com, chatgpt.com, claude.ai, perplexity.ai. Normal web content, user's own login, cookies in the normal profile. No API keys, no data sent by Orbverse. Optional "Send page URL to panel" = copy URL to clipboard only (no injection) in v1. Chromium's side panel already has a `kWebView` entry id [V], suggesting precedent for web content in panels.
- Disabled by default; toggle in Settings → Advanced → "AI panel"; nothing loads until enabled.
- Limitation: some sites block embedding (`X-Frame-Options`) — a `WebView` in a side panel is a top-level WebContents, not an iframe, so XFO does not apply [U: verify login flows like Google sign-in which may detect embedded browsers].

---

## 8. Privacy and security defaults

**What ungoogled-chromium already does** (from its patches/docs [V partial]): removes Google API keys and services (Sync, Safe Browsing remote checks, translate, spellcheck downloads, field trials, crash upload, URL tracking pings), domain substitution of Google domains in code to block accidental requests, disables intranet redirect detector, DIAL discovery repeat, FedCM default off, adds many privacy flags (referrer, client hints removal, WebRTC IP policy, clear-data-on-exit), no auto-update.

**Orbverse defaults** (via prefs defaults patches in `chrome/browser/prefs/` or `master_preferences`/`initial_preferences` file shipped next to exe [U: ungoogled supports `initial_preferences`]):
- Block third-party cookies.
- HTTPS-First mode on.
- Do Not Track off by default (fingerprinting) — open question? Keep Chromium default (off).
- Search engine default: **Google (D8, `docs/SEARCH.md`).** Typed text goes to Google for suggestions (switch in Settings > Search). [Superseded] ~~undecided~~, ~~DuckDuckGo proposal~~.
- Password manager: on, local only.
- Prefetch/preload: "standard" off (no prediction service anyway).
- WebRTC IP policy: ungoogled default.
- Extensions: allowed; installs from Chrome Web Store need helper (see §11).

**Limitations:**
- No Safe Browsing (no Google API key) → no malicious-site/download warnings from Google. Mitigation: suggest uBlock Origin; certificate errors still enforced.
- Update lag: security patches arrive only when we rebuild; with ~2-day builds and dependence on ungoogled upstream timing, Orbverse will lag Chrome by days to 1–2 weeks. ungoogled-chromium has no auto-updater. **Decision (D10):** Store installs are updated by the Microsoft Store. In-app notice wording: "A new version is out → Get it" (design `UpdateReady`), linking to the Store listing. [Superseded] ~~opt-in check against the GitHub Releases API in M5~~ — GitHub is not the user channel once the repo is private; the source of the "new version" signal for non-Store builds is open [U].
- Once the repo is private, CI minutes for security rebuilds are limited (D9, §11 R15).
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
- [ ] Installer runs (SmartScreen → More info → Run anyway for the unsigned CI build); Orbverse logo icon on desktop/start menu; window title "Orbverse".
- [ ] Portable zip runs from a folder; data stays in the folder.
- [ ] About Orbverse shows correct version.
- [ ] Every shortcut in §6.11 table.
- [ ] Tabs: new, close, duplicate, drag, pin, restore after restart.
- [ ] Address bar: centred domain + lock at rest; Ctrl+L / click glides left with full URL selected; Esc returns; HTTP page shows amber "Not secure"; "Full address" setting works.
- [ ] Animations smooth (100–220 ms) and off with Windows "Show animations" disabled.
- [ ] Sidebar: Ctrl+B, each panel; left/right setting. Vertical tabs setting.
- [ ] NTP: search, add shortcut, background image.
- [ ] Workspaces: create/switch/restart/export/import.
- [ ] Bookmarks import from Chrome/Edge.
- [ ] History search/delete; private window leaves no history.
- [ ] Download, pause/resume, cancel, retry, duplicate name.
- [ ] Touchpad swipe back/forward; pinch zoom; mouse side buttons.
- [ ] Dark/light/system; window tint (Colour).
- [ ] YouTube plays (H.264/AAC/VP9); Netflix will NOT (no Widevine) — expected.
- [ ] Install an extension (uBlock Origin) via chromium-web-store or .crx.
- [ ] Resolutions/scaling look correct (if the user's screen allows).

---

## 10. Milestones / roadmap

Milestones were renumbered on 2026-12-27 to match the work actually under way. Status below is as of that date; nothing beyond it is claimed.

| # | Name | Content | Status (2026-12-27) | Exit criteria |
|---|---|---|---|---|
| M0 | Pipeline + branding | Relay build on `windows-2022` (16 stages, `scripts/gen_workflow.py`), patch-check job, ungoogled glue vendored, Orbverse branding patches (BRANDING, strings, install modes), approved logo icons (D3), disk/timing logging. See `docs/BUILD.md`. | **In progress.** Pipeline and first branding patches are committed. The first CI run failed; a fix was made and the build is re-running. No installer produced yet. Rename to "Orbverse" (D1) and logo icons are in progress, not yet committed. | Installer + zip as artifact; installs as "Orbverse" with the approved icon; disk and stage numbers recorded in `docs/BUILD.md` |
| M1 | UI implementation of the design | Everything in §5 and the design surfaces of `docs/DESIGN.md` §7: colour mixer (dark + light, monochrome), Geist/Geist Mono, layout metrics, pill tabs, menus/prompts, Safari-style centred address bar with lock (D4), motion (D5), vertical-tabs and side-panel-position settings (D6), restyled WebUI pages, AI options off (D11). Implementation notes: `docs/M1-IMPLEMENTATION.md` (being written). | **In progress.** First patches (colour mixer, layout metrics, pill tabs, menus, centred address bar, lock icon) are being written, not yet committed or built. | Screens match the design pictures at 1200 × 760 and 1366 × 768, dark and light; smoke test green |
| M2 | Workspaces + profiles | Workspaces per design (menu submenu, create card, `orbverse://workspaces`, export/import) and local profiles (picker, switcher, page); no accounts (D7). | **Planning.** Plan being written in `docs/WORKSPACES-PROFILES-PLAN.md`. | Per that plan |
| Later | MSIX / Microsoft Store | MSIX packaging step, Store listing, licence notices in the package, Store update path (D9, D10). | Not started | Package accepted by the Store |
| Later | Other | custom NTP (§6.4) if not covered in M1; native mouse gestures; encrypted export to the user's own cloud folder; exe rename (§13); ARM64. | Not started | — |

Every milestone ends with a buildable artifact; GitHub pre-releases while the repo is public.

<details><summary>[Superseded 2026-12-27] v1 milestone table</summary>

| # | Name | Content | Exit criteria |
|---|---|---|---|
| M0 | Pipeline proof | Copy ungoogled-chromium-windows glue, build **unmodified** ungoogled-chromium x64 in our repo. Measure disk, stage count, durations. | Installer + zip in a release; numbers recorded in `docs/BUILDING.md` |
| M1 | Branding | BRANDING, icons, strings, install_static GUIDs/paths, About page, output names, smoke test job, Ctrl+B command stub | Installs side-by-side with Chrome/ungoogled as "ORBVERSE"; smoke test green |
| M2 | Design system | color mixer (dark+light), layout constants (density), Lucide icons for toolbar/tabs/menu, flat tab style | Screenshots match tokens; contrast checked |
| M3 | Chrome polish & defaults | privacy defaults, clutter removal, omnibox centring + lock icon, side panel restyle + Ctrl+B, settings reorganisation (Appearance accent, Tabs page), Private window naming | Manual checklist pass for these areas |
| M4 | NTP + workspaces v1 | `chrome://orbverse-ntp`; ~~workspaces on saved tab groups; workspaces side panel~~ [Superseded: see docs/WORKSPACES-PROFILES-PLAN.md, M2] | NTP zero network; workspaces survive restart |
| M5 | Sidebar rail + extras | icon rail; downloads/history/extensions panels; AI panel + AI Mode engine (off); update-check (opt-in); Inter UI font option | Feature acceptance criteria met |
| M6 | 1.0 | full manual test, docs, release notes, rebase onto latest stable | Stable release |
| Later | | full WorkspaceService; native mouse gestures; encrypted sync file to OneDrive/Drive folder; exe rename; ARM64; signing via SignPath | |

</details>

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
| R7 | SmartScreen / AV warnings scare users | H (CI builds) / L (Store) | M | Distribute through the Microsoft Store; the Store signs the MSIX (D9). CI builds: install guide, SHA-256 sums. [Superseded] ~~apply to SignPath Foundation~~ (not OSS, D9). |
| R8 | Chrome Web Store install blocked in ungoogled | H | M | Document chromium-web-store helper extension (github.com/NeverDecaf/chromium-web-store) and set `--extension-mime-request-handling=always-prompt-for-install` flag default (ungoogled flag [V: `add-flag-to-configure-extension-downloading.patch`]). |
| R9 | install_static/branding edits break installer | M | High | Change minimum fields; test install/uninstall/upgrade on runner in smoke job (`mini_installer.exe --system-level`? per-user default; silent `--do-not-launch-chrome` [U flags]). |
| R10 | Domain substitution mangles Orbverse strings/URLs | M | M | Keep new code in new files; check `domain_substitution.list` before editing a file. |
| R11 | Long feedback loop (~2 days per build) slows UI iteration | H | M | Batch work; mockups/screenshots reviewed before building; Linux dry-run patch apply; smoke screenshots. |
| R12 | Font bundling (Geist, D2) renders worse than Segoe UI on Windows at small sizes | M | M | Check at 100/125/150 % DPI early in M1; tune hinting/size; Segoe UI fallback if loading fails. (v1 risk was about Inter as an option [Superseded].) |
| R13 | Legal/trademark: "Chrome"/"Google" marks, codecs | L | M | No Google marks in branding; proprietary codecs are in Chromium's ffmpeg build already shipped by ungoogled; note H.264 patent situation is the same as other Chromium forks [not legal advice]. |
| R14 | Upstream Windows SDK / toolchain version jumps (e.g. SDK 10.0.28000 install step [V]) | M | M | Copy ungoogled-windows prepare step updates each rebase. |
| R15 | Repo made private (D9) → Windows minutes count 2× against 2,000 free min/month, far below one Chromium build (tens of runner-hours) | H once private | **High** (no security rebuilds) | Keep the repo public while building; for later security updates use a temporary public period, paid minutes, or another runner (self-hosted or rented). Decide before going private. |
| R16 | Microsoft Store rejects or restricts the browser package, or MSIX containerisation breaks install/default-browser registration | M | High | Check current Store policy for browsers and test an MSIX early in the packaging milestone [U]. CI installer remains as a fallback. |
| R17 | Licence notice gaps in a closed-source product (BSD, OFL, ISC components) | M | M | Keep `chrome://credits` complete; add Orbverse additions (Geist, Lucide); ship notices in the Store package (D9). |

---

## 12. Honest limitations

1. No Chrome Sync, no Google account sign-in into the browser. Local profiles only.
2. No Widevine → Netflix, Disney+, Spotify web (DRM parts), Prime Video won't play.
3. No Safe Browsing warnings.
4. No Google Translate built-in page translation.
5. No built-in auto-updater (ungoogled has none). Store installs are updated by the Microsoft Store (D10); CI builds are updated manually.
6. CI binaries are unsigned → SmartScreen warning. Store (MSIX) installs are signed by the Store (D9).
7. Security fixes arrive later than Chrome (days to ~2 weeks).
8. Chrome Web Store installs need the chromium-web-store helper or manual `.crx`.
9. Workspaces share cookies/logins unless separate profiles are used.
10. Exe remains `chrome.exe` internally in v1 (Task Manager shows file description "Orbverse" [U: version resource uses BRANDING]).
11. Windows x64 only at first.
12. Each build takes ~1.5–3 days of CI wall time; bug-fix turnaround is slow.
13. No automated Chromium unit/browser test suites in CI; testing is smoke + manual.
14. If the repo goes private, free CI minutes cannot cover a Chromium build; security rebuilds then need a public period, paid minutes or another runner (D9).
15. Features depending on Google servers (Lens, Journeys clustering, Gemini in Chrome, spell check dictionary download [U: ungoogled may allow manual dictionaries]) are absent.

---

## 13. Open questions for the user

Still open (2026-12-27):

1. ~~**Default search engine** (D8)~~ → answered 2026-12-28: Google (see Answered below).
2. **Internal exe name:** keep `chrome.exe` for v1 (users see "Orbverse" everywhere else), or rename to `orbverse.exe` (XL, risky)? MSIX packaging may make this more visible.
3. **Page dimming behind JS dialogs** (DESIGN.md §6.10): the design agent's own choice to dim the page area (not the browser chrome) behind alert/confirm/beforeunload/HTTP auth. Confirm or drop.
4. **Google-dependent surfaces in the design** (DESIGN.md §6.8): dangerous-site page (no Safe Browsing), "Translate" menu lines (no Google Translate), location prompt (no Google geolocation). Remove the Translate lines? Keep the other screens for non-Google sources?
5. **Update signal for non-Store builds** (D10): with GitHub Releases private later, what (if anything) tells a CI/portable build that a new version is out?
6. **CI after going private** (D9, R15): which option — temporary public periods, paid minutes, or another runner?

Answered (kept for history):

- ~~Default search engine~~ → Google, Chrome-like, suggestions on, same engine list everywhere (D8, `docs/SEARCH.md`, 2026-12-28).

- ~~Logo~~ → final logo approved (D3).
- ~~SignPath Foundation~~ → no; Microsoft Store signing instead (D9).
- ~~Sidebar left or right~~ → user setting, left | right (D6).
- ~~Workspaces as tab sets with optional per-profile isolation~~ → workspaces per design, local profiles kept, no accounts (D7); details in `docs/WORKSPACES-PROFILES-PLAN.md`.
- ~~Lock or tune icon~~ → lock (D4).
- ~~Centred or full address bar~~ → Centred by default, Full address as a setting (D4).
- ~~Accent and font~~ → monochrome UI, `#0E7AFF` logo only, Geist (D2).
