# Orbverse — Speed and performance master plan

Base: ungoogled-chromium 159.0.8154.112-1 (Chromium 159.0.8154.112), Windows 10/11 x64,
Microsoft Store (MSIX) distribution, built only on free GitHub Actions `windows-2022`
runners (4 vCPU, 16 GB RAM, relay of 4.5 h ninja stages, `-j 2`), budget ₹0.

Status: **research and planning only**. Nothing here has been compiled or measured on an
Orbverse build yet. Every number below is either cited from a source (URL in §16) or
marked as an estimate.

Markers (same as the other plans):

- **[V]** verified during this research against the pinned sources: the Chromium
  159.0.8154.112 tree (GitHub mirror `chromium/chromium` at that tag), V8 at the DEPS
  revision `ac27cdef9f6b34eb0df0842974001cc4fcca4dbc`, the `ungoogled-chromium/` and
  `ungoogled-chromium-windows/` submodules and this repo.
- **[U]** unverified: an assumption, a secondary source, or something only a real build
  or a real machine can show.

Related plans (referenced, not duplicated):

- `docs/ADBLOCK-PLAN.md` (being written): the adblock engine, filter lists and its own
  performance budget. Adblock is the biggest real-world page-load win; this plan only
  sets the measurement method and the budget it must stay within (§9, §4.7).
- `docs/SECURITY-SPEED-PLAN.md` (the security plan): JIT/optimiser-off "enhanced
  security" (its §9), site isolation (§6), DoH (§8), HTTPS-First (§5). Its §20.2 lists
  the speed cost of every security feature; this plan's benchmark job (§9) measures that
  matrix. Where a security choice costs speed, the decision stays there (§4.10, §4.7).
- `docs/WORKSPACES-PROFILES-PLAN.md`: lazy tab restore on workspace switch (§6.3 there).
  Reused here, not re-planned.
- `docs/M1-IMPLEMENTATION.md`: the UI patches. Audited for performance in §4.12.
- `docs/DESIGN.md`: the Performance settings page (Memory saver, How soon, Energy saver,
  Preload pages) and the Sleeping tab visuals. §7 fits the settings into that design.

---

## Contents

1. Executive summary
2. What Orbverse gets today (baseline facts)
3. Prioritised list (impact × effort)
4. Deep sections
   - 4.1 Build and compiler
   - 4.2 Feature defaults: closing the "Finch gap"
   - 4.3 Tab sleeping (Memory saver, freezing, never-sleep rules)
   - 4.4 Energy saver and background throttling
   - 4.5 Back/forward cache
   - 4.6 Preloading (speculation rules, prerender, prefetch, preconnect, DNS)
   - 4.7 Network
   - 4.8 GPU, graphics, video, scrolling
   - 4.9 Startup
   - 4.10 Memory and process model
   - 4.11 Storage (disk cache, SQLite, history, favicons)
   - 4.12 UI responsiveness (our patches, tab strip, input, WebUI pages, omnibox)
5. GN args proposal (exact block)
6. Feature-default comparison table
7. Settings UX (Performance page)
8. Local, telemetry-free performance diagnostics
9. Benchmark plan and CI workflow outline
10. Patch breakdown (effort, risk)
11. Milestones
12. Risk register
13. Rejected items and why
14. Answer to "will this limit functionality?"
15. Open questions
16. Sources

---

## 1. Executive summary

**Honest starting point.** Orbverse runs the same Blink and V8 engine as Chrome 159. On
pure engine benchmarks (Speedometer 3.1, JetStream 3) a well-built Chromium fork scores
about the same as Chrome of the same version. No compiler flag turns that into a large
lead: Chromium's own measurements put `-O3` over `-O2` at +0.1 % Speedometer 3 and full
LTO over ThinLTO at +1.2 % [V: comments in `build/config/compiler/BUILD.gn` at 159].
Thorium's own figures against Chrome are about +8 % on one Speedometer 2.1 run, published
by Thorium itself; we found no independent controlled study [§16 S1–S3]. So Orbverse must
not claim "fastest browser" from compiler tricks.

**Where real, measurable wins come from (in order):**

1. **Built-in adblock** (ADBLOCK-PLAN). Fewer requests, less script, less memory. This
   is the only item that makes real pages load clearly faster than Chrome. Brave reports
   33–66 % less memory on ad-heavy pages (vendor study) [S12].
2. **Turning Chrome's speed features back on that ungoogled turns off.** ungoogled sets
   "Preload pages" to *disabled* [V: `0006-modify-default-prefs.patch`], which in 159
   also disables site speculation rules and navigation preconnect [V:
   `preloading_prefs.cc` `IsSomePreloadingEnabled()`, `ShouldPreconnectNavigation()`].
   ungoogled also builds with `disable_fieldtrial_testing_config=true` and no variations
   server, so the dozens of speed features Chrome ships through server-side field trials
   ("Finch") are **off** in ungoogled [V]. Orbverse can ship a curated list of them as
   compiled-in defaults (§4.2). This brings Orbverse to Chrome parity or slightly ahead,
   with zero runtime cost.
3. **Tab sleeping on by default**, with strict never-sleep rules (§4.3). Chrome ships
   Memory saver *off* by default [V: `prefs.cc` `kMemorySaverModeEnabled=false`]. Edge
   sleeps tabs by default and reports 83–85 % memory and 99 % CPU saved per sleeping tab
   (vendor figures) [S7].
4. **Keep the build as fast as Chrome's**: ThinLTO, Chrome's own PGO profiles, V8
   builtins PGO. These are already on in our build [V], but one risk must be checked in
   the first build: ungoogled-windows compiles with upstream LLVM 23.1.0, not Google's
   clang, so part of the PGO profile may not apply (§4.1.2).
5. **Startup and UI**: defer non-urgent startup work (feature list in §4.2), keep our UI
   animations on the compositor (§4.12), no extra processes (PLAN §6.12).
6. **Proof**: an automated benchmark job on the free Windows runner that compares each
   Orbverse build with the stock ungoogled-chromium release of the *same version*, plus
   Chrome and Edge for context, with honest, reproducible publishing (§9).

**What we will not do**: ship an AVX2-only default build, `-O3`, full LTO, disable CFG
or MiraclePtr, weaken site isolation, or enable experimental features that change stored
data formats. Each is explained in §13.

**Effort**: about 11 small patches + 1 settings/UI patch + CI tooling (§10). No GN arg
change in the plan forces a different compile cost; the one GN-level experiment (AVX2 /
Thorium flags) is a one-off measurement build, not shipped.

---

## 2. What Orbverse gets today (baseline facts)

| Area | Current state in our build | Evidence |
|---|---|---|
| Official build | `is_official_build=true`, `is_debug=false`, `symbol_level=0`, `blink_symbol_level=0`, `v8_symbol_level=0`, `dcheck_always_on=false`, `is_component_build=false` | [V] `ungoogled-chromium-windows/flags.windows.gn` |
| PGO | `chrome_pgo_phase=2` (Windows flags override ungoogled's `0`); profiles downloaded by `ungoogled-chromium/utils/clone.py` (`tools/update_pgo_profiles.py --target=win64`) | [V] `build.py` line ~210 passes `-p win64`; `clone.py` lines 174–188 |
| V8 builtins PGO | `v8_enable_builtins_optimization` defaults to `build_with_chromium && chrome_pgo_phase == 2` → on; profile `tools/builtins-pgo/profiles/x64-rl.profile` (the `-rl` suffix because the host is Windows) downloaded by `v8/tools/builtins-pgo/download_profiles.py` | [V] `v8/gni/v8.gni` line 345, `v8/BUILD.gn` lines 835–877; `-rl` file presence in the download [U] |
| ThinLTO | `use_thin_lto` defaults true for official clang Windows builds; `thin_lto_enable_optimizations` true; LTO optimisation (`/opt:lldlto=2`) only on `chrome.exe`/`chrome.dll` and two other targets via `thinlto_optimize_max`; import limit 30; `-fwhole-program-vtables` | [V] `compiler.gni` lines 90–93, `BUILD.gn` lines 769–880, 1285–1340; `chrome/BUILD.gn` lines 166, 430, 1410, 2143 |
| Optimisation level | Windows `/O2` + `/clang:-O2` (deliberately -O2, not -O3) | [V] `BUILD.gn` `config("optimize")` |
| ISA baseline | `-msse3` on x86/x64 (no AVX); hot code uses runtime CPU dispatch | [V] `build/config/win/BUILD.gn`; Chrome requires SSE3 [S4] |
| CFG | `win_enable_cfg_guards = !is_debug && !is_asan` → on; `/guard:cf` | [V] `build/config/win/control_flow_guard.gni` |
| Clang CFI | Off on Windows (only Linux x64 / ChromeOS) | [V] `sanitizers.gni` line 58 |
| PartitionAlloc | PA-Everywhere (`use_partition_alloc_as_malloc`), BackupRefPtr (MiraclePtr) on | [V] `partition_alloc.gni`; `PartitionAllocBackupRefPtr` ENABLED |
| Compiler | Upstream LLVM **23.1.0** release (not Google's pinned clang); `clang_version="23"` | [V] `ungoogled-chromium-windows/downloads.ini` |
| Import reorder | `reorder_imports` step removed by ungoogled-windows patch | [V] `windows-disable-reorder-fix-linking.patch` |
| Field trials | `disable_fieldtrial_testing_config=true`; variations seed fetch disabled | [V] `flags.gn`, `disable-fetching-field-trials.patch` |
| Preload pages | **Disabled** by ungoogled (`kDefault = kDisabled`) | [V] `0006-modify-default-prefs.patch` |
| Memory saver | Off (Chromium default) | [V] `components/performance_manager/user_tuning/prefs.cc` |
| Energy saver | On below battery threshold (`kEnabledBelowThreshold`) | [V] same file |
| BFCache | On | [V] `content_features.cc` `kBackForwardCache` |
| Skia Graphite | On by default on Windows except Intel GPUs (`kSkiaGraphiteWinIntel` disabled) | [V] `gpu/config/gpu_finch_features.cc` |
| SwiftShader | `enable_swiftshader=false` (no software WebGL fallback from SwiftShader) | [V] `flags.windows.gn`; fallback behaviour on blocklisted GPUs [U] |
| Ninja | `-j 4` since 2026-12 (was `-j 2`; links stay at 1 via ThinLTO's computed `concurrent_links`, docs/BUILD.md "Parallel jobs") | [V] `.github/actions/stage/index.js` |
| chromedriver | Built (`ninja chrome chromedriver mini_installer`) but **not packaged** | [V] `build.py`; `package.py` has no chromedriver |

---

## 3. Prioritised list (impact × effort)

Impact = expected user-visible gain. Effort: S (≤1 day of patch work), M (2–5 days),
L (more). Risk = compatibility/functionality risk.

### Top 10 (do these)

| # | Item | Expected gain | Effort | Risk | Section |
|---|---|---|---|---|---|
| 1 | Built-in adblock (owned by ADBLOCK-PLAN) | Biggest real-page win: fewer requests/bytes/scripts; vendor data 33–66 % less memory on ad-heavy pages | L | M | ADBLOCK-PLAN; §4.7, §9 |
| 2 | Re-enable "Preload pages = Standard" (undo ungoogled default), pause on metered networks | Restores site speculation-rules prerender/prefetch, omnibox prerender, navigation preconnect. Case studies: LCP −17.9 % (Monrif), −43 % (Ray-Ban) on sites that use it | S | L–M (privacy trade-off, coordinated) | §4.6 |
| 3 | Curated compiled-in feature defaults ("Finch gap") | Chrome parity on startup/loading/memory features Chrome already runs in the field; individual items each ~0.5–5 % on their metric; together noticeable on startup and loading | M (one patch, many lines) | M (each feature measured) | §4.2 |
| 4 | Memory saver ON by default, "Balanced", with Orbverse never-sleep rules and per-site "Keep awake" | Background tab memory freed (Edge: 83–85 % per sleeping tab) → less paging on 8 GB PCs, faster foreground | S–M | L (protections already exist in 159) | §4.3 |
| 5 | Verify PGO + V8 builtins PGO really apply with LLVM 23.1 (build-log check, fix if not) | Protects the ~10 % page-load win Chrome attributes to PGO [S6]; failure would silently cost it | S | L | §4.1.2 |
| 6 | Benchmark CI job + regression gate vs same-version ungoogled | Prevents regressions; makes every claim provable | M | none (CI only) | §9 |
| 7 | Compositor-driven UI animations (load line, omnibox glide) + snap on typing | Removes per-frame relayout/repaint of the toolbar during page loads; no typing lag after Ctrl+L | S–M | L | §4.12 |
| 8 | Memory-pressure freezing on Windows (`InfiniteTabsFreezingOnMemoryPressure`) | Avoids swap storms on low-RAM PCs; Windows-specific logic already in 159 | S (in #3 list) | L–M | §4.3 |
| 9 | Startup deferrals (history backend, spellcheck, session storage scavenging, keyed services) | Faster first paint of the window; tens of ms on SSD, more on HDD [U: measure] | S (in #3 list) | M | §4.9 |
| 10 | Local "Speed report" page + documented diagnostics | Users and we can see startup time, memory, sleeping tabs, without telemetry | M | none | §8 |

### Further items (lower impact or later)

| Item | Gain | Effort | Risk | Section |
|---|---|---|---|---|
| BFCache: allow `Cache-Control: no-store` pages when cookies unchanged | More instant back/forward | S (in #3) | L–M (privacy: coordinate) | §4.5 |
| HTTP/3 and DNS improvements from Chrome trials (optimistic DNS, intermediate DNS results, QUIC send buffer) | Faster connection setup, esp. high-latency links | S (in #3) | M | §4.7 |
| GPU persistent cache / code cache on persistent cache backend | Faster repeat loads and WebUI | S (in #3) | M (cache format change) | §4.8, §4.11 |
| History DB WAL mode | Less UI jank on history writes | S (in #3) | L–M | §4.11 |
| One-off measurement builds: AVX2, Thorium-style LTO codegen flags | Data to decide; expected 0–3 % on C++-bound work, ~0 on JIT JS | M (CI time only) | none (not shipped) | §4.1.5 |
| Opt-in "Quick start" (keep browser warm after login, like Edge Startup boost) | Edge reports 29–41 % faster launch with it | M | M (RAM use, user trust) — off by default | §4.9 |
| x86-64-v2 baseline | ~0–1 % [U] | S (GN) + full rebuild | M (drops some old Windows 10 PCs) | §4.1.4 |

---

## 4. Deep sections

### 4.1 Build and compiler

#### 4.1.1 ThinLTO

- **Chromium/ungoogled today [V]:** official Windows builds already use ThinLTO
  (`-flto=thin -fsplit-lto-unit`, `/opt:lldltojobs=all`, `-import-instr-limit=30`,
  `-inlinehint-threshold=360`, `-fwhole-program-vtables`). Link-time optimisation level 2
  is applied only to `chrome.exe`, `chrome.dll` and two other big targets
  (`thinlto_optimize_max`); every other target links at `lto=0` to save time.
- **Gain:** already captured. Chromium's comment: full LTO would add +1.1 % (Speedometer
  2.1) / +1.2 % (Speedometer 3.0) at ~+1.5 h build time on Google's 100-core builders
  [V: `BUILD.gn` lines ~757–766]. On a 4-vCPU runner the extra time would be many hours
  and the memory need far over 16 GB → **rejected** (§13).
- **ThinLTO cache:** `thin_lto_enable_cache=true` by default writes `out/Default/thinlto-cache`
  (policy: ≤10 % disk, ≤40 GB). For our relay this is **useful**: if the 4.5 h timeout kills
  the `chrome.dll` link, the next stage reuses the already-optimised modules from the cache
  (it is inside `build\src` and travels in the 7-Zip archive). Keep it on (Thorium turns it
  off because it builds on one machine). Watch the archive size in `[orbverse-disk]` logs.
- **Memory:** Chromium budgets 45 GB per ThinLTO link on Windows when scheduling links
  [V: `build/toolchain/concurrent_links.gni`]; a user report shows a 16 GB machine at
  15.7 GB stalled on `LINK chrome.dll` [S10]. ungoogled-windows evidently completes on the
  same runners, so it works, but the final link is the riskiest step: it uses the pagefile
  heavily. Plan: (a) record peak commit and link duration in M0; (b) if the link alone
  approaches the 4.5 h stage limit, add a pagefile-size step in `.github/actions/prepare`
  (a change for the build-pipeline owner, not made here) and make sure the link starts at
  the beginning of a stage, not near its end.

#### 4.1.2 PGO (profile-guided optimisation)

- **Chromium/ungoogled today [V]:** `chrome_pgo_phase=2` for official Windows builds;
  `clone.py` downloads Chrome's official win64 profile (`chrome/build/pgo_profiles/*.profdata`)
  and V8's builtins profiles exactly as Chrome's own tarball recipe does. `enable_call_graph_profile_sort`
  turns on automatically with phase 2.
- **Gain (published):** "up to 10 % faster page loads" when Chrome switched Windows/Mac to
  clang PGO in M85 [S6]; 2016 MSVC PGO: up to 15 %, startup −16.8 % [S6].
- **The risk we found [V]:** ungoogled-windows uses the **upstream LLVM 23.1.0 release**
  (`downloads.ini` notes it must be ≥23 to read profile format version 14). Google's
  profile was produced by Google's own clang revision. When the compiler revision or the
  source differs, clang drops profile data for functions whose control-flow hash changed
  (it warns with `-Wbackend-plugin` / "profile data may be out of date"). ungoogled's and
  our patches change few functions, so most of the profile should apply, but the compiler
  difference is the unknown. **Action (S, M0):** in the first full build, count those
  warnings in the ninja log (`ninja ... 2>&1 | Select-String "profile"`) and save the
  count as a CI artifact. If a large share of functions lose profile data, options are:
  (1) switch to Google's clang (`tools/clang/scripts/update.py` package for the pinned
  `CLANG_REVISION`; licence BSD-like Apache-2.0 with LLVM exception, free download from
  Google Storage) — this is what ungoogled-windows' own notes suggest; (2) accept it.
- **V8 builtins PGO [V]:** on automatically. The Windows host needs the `x64-rl.profile`
  variant; check that `v8/tools/builtins-pgo/profiles/x64-rl.profile` exists after stage 1
  [U] and fail stage 1 if not (otherwise builtins silently lose PGO).
- **Our own PGO profile (phase 1 → 2):** rejected for v1. An instrumented build is a
  second full compile (1.5–3 days) plus a training run on the runner, and Google's profile
  is trained on far more representative workloads. Revisit only if (1) above fails.

#### 4.1.3 CFG, CFI, CET, init-stack-vars

- **CFG** (`/guard:cf`) is on [V]. It adds a check to every indirect call. Cost is small
  (low single-digit % at most on call-heavy code [U]) and it is a Windows exploit
  mitigation that Chrome ships. **Keep** (security plan owns it).
- **Clang CFI** is not used on Windows [V]; nothing to change.
- **CET shadow stack** (`/CETCOMPAT`) is a hardware feature with near-zero cost on CPUs
  that support it. Keep [U: confirm flag present in 159 `chrome.exe` link].
- **`init_stack_vars` / zero-init of locals** is on in official builds [V: `BUILD.gn`
  lines 144–153]; a small cost that prevents a class of bugs. Keep.

#### 4.1.4 `-O` level, `-march`/`-mtune`, x86-64 levels

- **-O3 vs -O2:** Chromium measured -O3 for all targets as −0.2 % (Speedometer 2.1) /
  +0.1 % (Speedometer 3.0) with +0.8 % binary size [V: comment above `config("optimize")`].
  Windows deliberately uses `/O2` + `/clang:-O2` because clang-cl `/O2` means `-O3`. **No
  change.**
- **Baseline ISA:** Chromium compiles x64 Windows with `-msse3` [V]. Google's published
  Chrome requirement is "SSE3 capable" [S4]. Chromium's policy is one binary per ISA with
  runtime dispatch to faster paths [V: `docs/supported_platforms.md`]: Skia, libyuv, dav1d,
  zlib/crc32 and V8's JIT already pick AVX2 at run time when the CPU has it.
- **x86-64-v2 (SSE4.2 + POPCNT + SSSE3 + CX16):** Windows 11 24H2 itself needs SSE4.2 and
  POPCNT [S5], so every 24H2 PC qualifies, but Windows 10 22H2 PCs with pre-2008 CPUs
  would not start. Expected gain ~0–1 % [U] because hot paths already dispatch at run
  time. **Not in v1** (owner's rule: run on all x64 Windows). Revisit when Chromium raises
  its own baseline or Windows 10 support ends.
- **`-mtune`:** tuning for one CPU family (e.g. `znver3`, `haswell`) can be negative on
  the other vendor. Chrome uses generic tuning. **No change.**

#### 4.1.5 Optional AVX2 build and Microsoft Store multi-package feasibility

- **What Thorium does [V: cloned `Alex313031/thorium`]:** its normal Windows release uses
  `thorium_x86_profile = "avx"` (requires AVX), with separate SSE3/SSE4/AVX2 (`avx2_fma`:
  AVX2+FMA+F16C, Haswell tuning)/AVX-512 variants. Its build patch also adds, for x86
  ThinLTO links: `-opt:lldltocgo=3` (codegen O3 in the LTO backend),
  `-mllvm:-import-hot-multiplier=15`, `-mllvm:-adce-remove-loops=true`,
  `-mllvm:-phi-node-folding-threshold=4`, `-mllvm:-spec-exec-max-speculation-cost=15`,
  `-mllvm:-x86-align-branch-boundary=32`, `-mllvm:-x86-align-branch=jcc+jmp+indirect`
  [V: `other/thorium-build-config-and-simd.patch`]. Win args also set `use_lld`,
  `win_enable_cfg_guards=true`, `use_thin_lto=true`, `thin_lto_enable_optimizations=true`,
  `chrome_pgo_phase=2`, `v8_enable_builtins_optimization=true`, `thin_lto_enable_cache=false`
  [V: `win_args.gn`]. Thorium's own docs now warn that its AVX2 profile name is broader than
  the real requirement and that a binary for an unsupported profile "can fail before the
  browser starts".
- **Measured gains:** Thorium's site: Speedometer 2.1 106 vs Chrome 98.19 (~+8 %),
  vs Chromium 71.9 (that Chromium was a non-PGO build, which explains most of the "38 %"
  headline) [S1]. A user in Thorium's own discussions measured a *slightly lower* score
  with the AVX2 build on a capable CPU, but lower power [S2]. No independent controlled
  study found [S1–S3].
- **Why the gain is small for JS benchmarks:** Speedometer/JetStream time is dominated by
  V8 JIT-generated code. V8 detects CPU features at run time and emits AVX/AVX2 code when
  available, regardless of how `chrome.dll` was compiled. Compile-time `-mavx2` only
  speeds up C++ code that is not already runtime-dispatched (parts of Blink style/layout,
  some Skia paths without SkOpts). Expected 0–3 % [U].
- **Store feasibility [S9]:** an MSIX bundle may hold only one package per processor
  architecture, and the Store rejects two packages with the same identity, version and
  architecture. There is no CPU-feature targeting. So an AVX2 variant would need either
  (a) a second Store product ("Orbverse AVX2", confusing, double listing work), or
  (b) one package containing two `chrome.dll` builds and a patch in the DLL loader
  (`chrome/app/main_dll_loader_win.cc` [U: file name]) that picks `chrome_avx2.dll` after a
  CPUID check. (b) doubles package size (~+150–250 MB [U]), doubles compile time (two full
  relays, 3–6 days per release), and child processes must load the same DLL as the
  browser. **Decision: rejected for v1.**
- **Do instead (one-off, M4):** one `workflow_dispatch` experiment build with
  (1) the AVX2 flags and (2) Thorium's LTO flags, benchmarked on the runner (Azure CPUs
  have AVX2) against the normal build with the §9 method. Ship nothing unless the gain is
  ≥3 % on Speedometer 3.1 with non-overlapping confidence intervals *and* the "all x64"
  rule is kept (only possible via option (b)). The `-x86-align-branch` flags mitigate the
  Intel Skylake JCC erratum microcode slowdown; they are the only Thorium flags that could
  be worth shipping in the *generic* build if they measure positive, because they do not
  change the ISA requirement [U].

#### 4.1.6 V8 build flags

- [V] `v8_enable_builtins_optimization` (auto on), `v8_enable_maglev` (auto on for x64),
  Sparkplug on, pointer compression + sandbox on, `v8_enable_wasm_simd256_revec=true` on
  x64 (Thorium sets the same values explicitly). Turbolev (the "4th tier") is a runtime
  flag, default off in this V8 (`DEFINE_BOOL(turbolev, false, ...)` [V]), being trialled by
  Chrome (`V8Turbolev` study [V: fieldtrial config]).
- **No V8 GN changes.** V8 runtime flags are handled as feature defaults in §4.2 (only
  after A/B measurement). **Never** disable the V8 sandbox or pointer compression for
  speed (security, and pointer compression *saves* memory).

#### 4.1.7 PartitionAlloc

- [V] PA-Everywhere and BackupRefPtr are on. BRP costs a little CPU and memory but is the
  main use-after-free mitigation (MiraclePtr). **Keep.** Memory-side tuning is via the
  `PartitionAllocMemoryReclaimer` feature parameters (Chrome trial: 8 s interval,
  "only-when-unprovisioning") — candidate in §4.2, measured, low priority.

#### 4.1.8 Windows linker options

- `/OPT:REF`, `/OPT:ICF` on [V]. Import reordering (`reorder_imports`) is removed by
  ungoogled-windows to fix linking [V]; its purpose is load order, not speed; leave it.
- Orbverse has **no order file** on Windows (Chromium relies on PGO + call-graph sort,
  which phase 2 enables [V]). Nothing to add.

#### 4.1.9 What is affordable on 4.5 h relay stages

| Change | Compile-time effect | Verdict |
|---|---|---|
| Feature defaults patch (§4.2) | 1 file in `chrome/browser` → negligible, but any patch change invalidates the relay archive → full rebuild anyway | OK, batch with other patches |
| GN arg pinning (§5) | No codegen change if values equal defaults | OK |
| AVX2 / Thorium LTO flags | Full rebuild + longer LTO link (`lldltocgo=3`) | One-off experiment only |
| Full LTO, own PGO training | +1 full build or +many hours, memory > 16 GB | Rejected |

Every source change already forces a full 1.5–3-day rebuild in our relay (the archive is
tied to the tree), so the plan batches all speed patches into the milestone builds of §11.

---

### 4.2 Feature defaults: closing the "Finch gap"

#### 4.2.1 The problem [V]

Chrome turns many speed features on through server-side field trials before it flips the
code default to "enabled", often for several milestones. Chromium's
`testing/variations/fieldtrial_testing_config.json` mirrors the studies Chrome runs. In a
non-Chrome-branded build that file is applied by default
(`ShouldUseFieldTrialTestingConfig()` in `variations_field_trial_creator.cc` [V]), but
ungoogled sets `disable_fieldtrial_testing_config=true` and removes seed fetching [V].
Result: ungoogled, and Orbverse today, run the *code* defaults, which lag Chrome. Brave
solves this with its own variations server; Orbverse has no server (₹0) and must compile
the choices in.

Enabling the whole testing config is **wrong** for us: it includes Google services
(Glic, Lens, Compose, NTP realbox, surveys/HATS), storage migrations and experiments that
are not launched. We pick only speed features, each reviewed.

#### 4.2.2 Mechanism (one patch, low rebase cost) [V]

`ChromeFeatureListCreator::SetUpFieldTrials()`
(`chrome/browser/metrics/chrome_feature_list_creator.cc`) passes
`content::GetSwitchDependentFeatureOverrides(...)` as `extra_overrides` to
`VariationsService::SetUpFieldTrials()`, which calls
`feature_list->RegisterExtraFeatureOverrides(extra_overrides)` **after**
`InitFromCommandLine()` [V: `variations_field_trial_creator.cc` ~line 314, comment: "the
explicit cmdline --disable-features and --enable-features should take precedence over
these extra overrides"].

Patch `speed/0001-feature-defaults.patch`:

```cpp
// chrome_feature_list_creator.cc (sketch)
namespace {
// Orbverse speed defaults (docs/SPEED-PLAN.md §4.2). Users can still flip any of
// these in orbverse://flags or with --enable-features/--disable-features.
void AddOrbverseFeatureOverrides(
    std::vector<base::FeatureList::FeatureOverrideInfo>& o) {
  auto on = [&](const base::Feature& f) {
    o.emplace_back(std::cref(f), base::FeatureList::OVERRIDE_ENABLE_FEATURE);
  };
  auto off = [&](const base::Feature& f) {
    o.emplace_back(std::cref(f), base::FeatureList::OVERRIDE_DISABLE_FEATURE);
  };
  on(features::kAsyncThreadPoolInit);   // base/task/task_features.h
  ...
}
}  // namespace
...
  auto overrides = content::GetSwitchDependentFeatureOverrides(
      *base::CommandLine::ForCurrentProcess());
  AddOrbverseFeatureOverrides(overrides);
  variations_service->SetUpFieldTrials(variation_ids, overrides, ...);
```

Properties:

- One file, one hunk at a stable function plus a list → rebase cost S per Chromium
  milestone (a renamed/removed feature is a compile error, which is what we want: it
  forces review).
- chrome://flags entries and command-line switches still win (flags are converted to
  switches before this point [U: confirm for `about_flags` multi-value entries]).
- Child processes receive the final feature state automatically (FeatureList is
  serialised onto the child command line) [U: standard behaviour, confirm with
  `chrome://version` in a renderer-dependent feature].
- **Feature parameters** cannot be set this way. The few features that need
  non-default params get a separate 1-line edit of the `BASE_FEATURE_PARAM` default in
  `speed/0002-feature-param-defaults.patch` (e.g. `ProcessHtmlDataImmediately` needs
  `first/main/rest=true`; its defaults are all `false` [V]).
- `orbverse://flags` shows them as "Default", which is honest (they are our default).
- Each feature gets a one-line comment with the Chrome study name and the date seen,
  so the list can be pruned when upstream flips the default.

Maintenance per milestone (S): re-run the extraction script (§9.6) on the new
`fieldtrial_testing_config.json`, drop features that became `ENABLED_BY_DEFAULT`, review
new Windows studies.

#### 4.2.3 Candidate list (from Chrome's Windows studies in 159) [V default states]

Default state and file were checked in the 159 tree; "Chrome study" is the name in
`fieldtrial_testing_config.json` (Windows platform). **Tier A** = ship after a smoke
test; **Tier B** = ship only after a positive A/B benchmark (§9); **Excluded** = do not
enable.

**Startup**

| Feature | 159 default | File | Chrome study | Tier | Why / risk |
|---|---|---|---|---|---|
| `AsyncThreadPoolInit` | off | `base/task/task_features.cc` | AsyncThreadPoolInit | A | Thread pool starts without blocking the main thread |
| `DeferSessionStorageScavengingOnStartup` | off | `content/public/common/content_features.cc` | WebUIReloadButtonStudy (bundle) | A | Cleanup work after startup |
| `DeferSpellcheckInitialization` | off | `chrome/common/chrome_features.cc` | (bundle) | A | Spellcheck dictionary load later; first misspelling underline may appear a moment later |
| `DeferHistoryBackendInit` | off | `components/history/core/browser/features.cc` | (bundle) | B | History DB opens later; omnibox history suggestions right after launch may be slower; measure |
| `LazyKeyedServiceInstantiation` | off | `chrome/common/chrome_features.cc` | (bundle) | B | Profile services created on first use; broad change, test extensions/sync-less paths |
| `PrioritizeCompositorTaskRunnerOnStartup`, `PrioritizeResizeTaskRunnerOnStartup` | off | `content/common/features.cc` | (bundle) | A | Window paints before background work |
| `SendGPUChannelEarly` | off | `gpu/config/gpu_finch_features.cc` | (bundle) | A | GPU channel ready sooner for first frame |
| `SQLitePersistentCookieStoreEarlyInit` | off | `net/base/features.cc` | SQLitePersistentCookieStoreEarlyInit | A | Cookie DB loads in parallel with startup |
| `FontDataManagerPrewarming` | off | `content/common/features.cc` | FontDataManagerPrewarming | B | Prewarms font data; measure RAM |
| `StreamlineRendererInit` | off | `third_party/blink/common/features.cc` | StreamlineRendererInit | A | Cheaper renderer start |
| `PreferWarmRendererProcess` | off | `content/common/features.cc` | PreferWarmRendererProcess | A | Reuse a warm renderer for navigation |
| `WebUIBundledCodeCache` | off | `content/public/common/content_features.cc` | (bundle) | A | Settings/History/NTP pages start with cached compiled JS |
| `NoPreReadMainDllStartup` | off | `chrome/browser/browser_features.cc` | NoPreReadMainDllStartup | B | Stops pre-reading `chrome.dll` at launch: helps SSD, may hurt HDD cold start → measure both |

**Excluded from the bundle:** `WebUIReloadButton`, `WebUIBackForwardButton`,
`WebUIHomeButton`, `WebUISplitTabsButton`, `InitialWebUI*`, `TopChromeWebUISharedRenderer`
(they replace Views toolbar buttons with WebUI; our `omnibox/0001` patch moves the Views
reload button into the address bar, so these would conflict), `OmniboxAimPopupDeferCreation`
(Google AI mode).

**Loading**

| Feature | 159 default | File | Chrome study | Tier | Why / risk |
|---|---|---|---|---|---|
| `ProcessHtmlDataImmediately` (+params first/main/rest=true) | off | blink `features.cc` | ProcessHtmlDataImmediately | A | Parser starts on the first HTML bytes |
| `PrioritizeMainFrameNavigationNetworkResponse` | off | `content_features.cc` | same | A | Main-frame response handled first |
| `BindURLLoaderFactoryToHighPriorityTaskRunner` | off | `services/network/public/cpp/features.cc` | same | A | |
| `PreconnectManagerDirectFastPath` | off | `content_features.cc` | same | A | |
| `EarlyCookieLoadOnPreconnect` | off | `net/base/features.cc` | same | A | |
| `SpeculativeImageDecodes` + `PreventDuplicateImageDecodes` | off | blink / `cc/base/features.cc` | SpeculativeImageDecodes | B | Decode images earlier; measure memory |
| `LCPPDeferUnusedPreload` (param `load_timing=post_task`) | off | blink | LCPPDeferUnusedPreload | B | Uses local LCP predictor data (on device) |
| `Path2DPaintCache` | off | blink | Path2DPaintCache | A | Canvas paths |
| `KeepHostResolverJobAliveForCache` | off | `net/base/features.cc` | same | A | |
| `DecodeScriptsInBlink`, `HttpCacheNoVarySearch`, `LCPPLazyLoadImagePreload`, `ScriptStreamingForNonHTTP` | **already on** | — | — | — | No action |

**Memory and CPU**

| Feature | 159 default | File | Chrome study | Tier | Why / risk |
|---|---|---|---|---|---|
| `InfiniteTabsFreezingOnMemoryPressure` + disable `DiscardOnCommitLimit` | off / off | `components/performance_manager/features.cc` | InfiniteTabsFreezingOnMemoryPressureV2 | A | Freezes background tabs when Windows available memory < 10 % (8 % on ≤8 GB Win11 25H2+), unfreezes at 15 % (12 %) — logic is Windows-specific [V] |
| `TransientKeepAlivePolicy` | off | same | TransientKeepAlivePolicy | B | Keeps up to 10 empty renderers ~23 s for reuse: faster navigations, some RAM |
| `ThrottleRepeatedNoDamageFrames` | off | `cc/base/features.cc` | ThrottleConsecutiveNoDamageMainFrames | A | Fewer wasted frames when nothing changes (param defaults equal the study) |
| `SingleVideoFrameRateThrottling` | off | `components/viz/common/features.cc` | same | B | Power; check video smoothness |
| `WebGLDiscardBackBuffer`, `WebGLDeleteBuffersInBackground`, `OffscreenCanvasPropagateVisibility` | off | blink / gpu | WebGLMemoryExperiments | B | GPU memory in background; test WebGL apps |
| `LRUCacheMemoryConsumer`, `MemoryConsumerForNGShapeCache` | off / [U] | `base/memory_coordinator/...` | same | B | Caches shrink under pressure |
| `ThreadPoolForegroundBlockingTimeouts` | off | `base/task/task_features.cc` | Enabled_Moderate (params) | B | |
| `BatterySaverModeAlignWakeUps` + `LowerHighResolutionTimerThreshold` | off | content / blink | BatterySaverModeAlignWakeUps | A | Only active in Energy saver |

**Network** (see §4.7)

| Feature | 159 default | Chrome study | Tier |
|---|---|---|---|
| `OptimisticDnsForTcp`, `EnableIntermediateDnsResults`, `AdjustIPv6FallbackTime`, `IPv6FallbackBasedOnRTT` | off | OptimisticDnsForTcp | B |
| `OptimisticDnsForQuic`, `AdjustQuicSlowTimerDelay`, `QuicSlowTimerBasedOnRTT` | off | OptimisticDnsForQuic | B |
| `AsyncDnsQuicJob` | off | AsyncDnsQuicJob | B |
| `QuicSocketSendBufferSize` (param 1 MiB) | off | QuicSocketSendBufferSize | B |

**Storage and caches** (see §4.11)

| Feature | 159 default | Chrome study | Tier | Risk |
|---|---|---|---|---|
| `HistoryDatabaseWriteAheadLogging` | off | same | B | Changes the History DB journal mode (WAL file next to DB); reversible but test profile downgrade |
| `UsePersistentCacheForCodeCache` (+`PersistentCacheCollectionWalMode`) | off | UsePersistentCacheForCodeCache | B | New on-disk code-cache backend |
| `GpuPersistentCache`, `GpuPersistentCacheAsyncInitialize` | off | same | B | New shader cache backend |

**V8 runtime flags** (via the gin `V8Flag_*` features) — Tier B, each separately:
`V8Flag_turbolev` (new top tier: biggest potential JS gain, biggest risk),
`V8Flag_sparkplug_plus`, `V8Flag_homomorphic_ic`, `V8Flag_memory_reducer_limit_based`,
`V8SideStepTransitions`, `V8PreconfigureOldGen`. Adopt only with a clear Speedometer/
JetStream win and no crash in the smoke test.

**Excluded (never enable):** anything Glic/Lens/Compose/NTP/realbox/HATS/IPH/surveys;
`DiskCacheBackendExperiment` (`backend=sql`: migrates the HTTP cache format);
`DomStorageSqliteNewDatabases`, `IdbSqliteOnDiskRollout` (storage format migrations:
follow upstream's own launch); `IsolatedProcess` (security plan decides);
PartitionAlloc security trials (already on); `PreconnectToSearch` (opens a connection to
the search engine at startup: a privacy choice, not ours to make silently).

#### 4.2.4 A practical way to see what Chrome has fully launched [U]

The fieldtrial file lists studies but not their rollout percentage. On the CI runner
(Chrome stable is preinstalled on GitHub's Windows images [U]), a job can start Chrome of
the same major version with fresh profiles, let it fetch its seed, open
`chrome://version/?show-variations-cmd` and record the `--enable-features` list. A
feature that appears in, say, 5 out of 5 fresh profiles is very likely at 100 % in
stable. This reads only feature *names* (no Orbverse or user data leaves the runner).
Use it to move Tier B items to Tier A. If the page format makes this unreliable, fall
back to the manual review.

---

### 4.3 Tab sleeping (Memory saver, freezing, never-sleep rules)

#### 4.3.1 What 159 already does [V]

- Memory saver pref off by default; aggressiveness `kMedium` default; modes map to time
  in background before a proactive discard: Conservative 6 h, Medium 4 h, Aggressive 2 h;
  revisit limits 5/15/15 (`memory_saver_mode_policy.cc`
  `GetTimeBeforeDiscardForCurrentMode()`).
- `DiscardEligibilityPolicy::CanDiscard...()` already protects, for proactive discards:
  visible and active tabs, recently audible tabs, picture-in-picture, PDF, web apps,
  pages with notification permission, capturing camera/mic/window/display, mirroring,
  Bluetooth/USB connections, pinned tabs, DevTools open, background activity, **form
  interaction and user edits** (`HadFormInteraction()`, `HadUserEdits()`), extension
  protection, and sites on the user's exception list (`kTabDiscardingExceptions`). Urgent
  discards (real memory pressure) can still discard protected tabs as a last resort.
- `kUrgentPageDiscarding` on; freezing of CPU-heavy background pages
  (`kCPUMeasurementInFreezingPolicy`) on; `kDiscardFrozenBrowsingInstancesWithGrowingPMF`
  on; Windows memory-pressure freezing exists but is off (enabled in §4.2).
- Discarded tabs keep their navigation entries including `PageState`, so on reload
  scroll position and many form fields come back (pages built entirely by script may
  not) — same mechanism the workspaces plan relies on (WORKSPACES §6.3).

#### 4.3.2 Orbverse defaults

| Setting | Chrome | Orbverse | Change |
|---|---|---|---|
| Memory saver | off | **on** | `prefs.cc`: `kMemorySaverModeState` default `kEnabled` (and the legacy bool) — `speed/0003` |
| "How soon" | Medium (4 h) | **Balanced** | Map design labels to times — `speed/0004` |
| Later | — | 4 h (= Chromium Medium) | |
| Balanced (default) | — | 1 h | |
| Sooner | — | 15 min (Edge's new default from Edge 152 [S7]) | |
| Memory-pressure freezing | off | on (§4.2) | |

Why 1 h: a reload costs CPU and network when the user comes back; Edge's own move to
15 min came with measured savings on high-memory devices [S7], but Orbverse targets
people who keep many work tabs. 1 h is a middle value to validate with the memory
benchmark (§9.3) and later with user feedback. [U: tune after M3 data.]

Implementation of the mapping: change the three `base::Hours(...)` values in
`GetTimeBeforeDiscardForCurrentMode()` to 4 h / 1 h / 15 min and keep the enum (no pref
migration). Settings strings change only (§7).

#### 4.3.3 Never-sleep rules (Orbverse additions)

Already protected in 159: audio, camera/mic/screen capture, unsent forms/edits, pinned
tabs, PiP, notifications-enabled sites, USB/Bluetooth, DevTools [V]. Orbverse adds:

1. **"Keep this site awake"** in the tab context menu and in page info (site info
   bubble). It writes the site to the existing `kTabDiscardingExceptions` list (the same
   list Chrome's Settings "Always keep these sites active" edits) [V pref; UI placement U].
   Effort M (`speed/0006`), files: `tab_menu_model.cc`, page info view, prefs helper.
2. **Recently playing audio**: Chromium protects for `kTabAudioProtectionTime` after audio
   stops [V]; keep the upstream value.
3. **Workspaces**: inactive workspaces' tabs are not in a window at all (WORKSPACES §6),
   so they are already "asleep" at zero cost. Memory saver applies only to tabs in open
   windows.
4. **The current tab of every window** is never discarded (visible/active protection [V]).

#### 4.3.4 Visuals and feedback (from DESIGN.md)

- Sleeping tabs drawn at 50 % opacity in `tab.cc`; hover card line "Sleeping. 140 MB
  freed" (DESIGN `Sleeping` screen). The memory figure comes from the tab's last resource
  estimate (Chromium already shows memory usage in hover cards; reuse its data source
  [U: class name `TabResourceUsageTabHelper`]).
- Opening a sleeping tab reloads it immediately; no extra prompt.
- Out-of-memory page uses the design's `ErrMemory` screen (UI plan).

#### 4.3.5 Measure

- Memory benchmark (§9.3): 30 real pages from a replay archive, measure total private
  working set after 0, 60 min (simulated with a test hook / `chrome://discards` "Discard"
  urgent) — Orbverse vs ungoogled.
- `chrome://discards` shows per-tab state and the "can discard" reasons — part of the
  manual checklist.

---

### 4.4 Energy saver and background throttling

- **159 defaults [V]:** Energy saver `kEnabledBelowThreshold` (Chrome: activates at 20 %
  battery [S8]); intensive wake-up throttling of hidden pages on
  (`kIntensiveWakeUpThrottling` ENABLED): after 5 min hidden, JS timers wake at most once
  a minute [S11]. Chrome reported "up to 5× less CPU" for timer-heavy background tabs and
  up to 1.25 h more battery (internal test) [S11].
- **Orbverse:** keep upstream throttling (already at Chrome level). Add
  `BatterySaverModeAlignWakeUps` (Tier A, only affects Energy saver mode). Keep the design
  wording "Fewer effects when the battery is low" for Energy saver (default: on below
  20 %).
- **Do not** add more aggressive throttling of foreground or audible tabs: it breaks web
  apps (chat, music, calls) — that would be a functionality loss.
- Energy saver also disables preloading (`IsSomePreloadingEnabled()` checks battery
  saver [V]) — correct, keep.

---

### 4.5 Back/forward cache (BFCache)

- **159 [V]:** `kBackForwardCache` on, `kBackForwardCacheEntryTimeout` on;
  `kBackForwardCacheMemoryControls` is Android-only. Default cache size and time-to-live
  are set in `back_forward_cache_impl.cc` [U: 6 entries, 600 s on desktop].
- **Gain:** web.dev: 1 in 10 desktop navigations are back/forward; a BFCache hit restores
  the page instantly [S13]. CrUX example: 6.77 % of all page loads were served from
  BFCache in one 2024 period [S13].
- **Orbverse:**
  1. `BackForwardCacheCCNSIgnoreUnchangedCookies` (Tier B; coordinate with the security
     plan): lets pages with `Cache-Control: no-store` enter BFCache when no cookie changed.
     Privacy consideration: a page marked no-store could be shown from memory after
     logout in another tab — that is why Chromium requires "cookies unchanged".
  2. Do **not** raise the cache size/TTL blindly: each cached page keeps a renderer alive.
     If measured useful, raise TTL only when Memory saver says memory is not under
     pressure (L effort, later).
  3. The adblock engine must not break BFCache eligibility (e.g. no `unload` handlers in
     injected scripts): requirement for ADBLOCK-PLAN.
- **Measure:** `chrome://` has a BFCache "not restored reasons" in DevTools
  (Application → Back/forward cache) — manual; CI: navigate A→B→back on 10 replayed sites
  and record `performance.getEntriesByType('navigation')[0].type` / `pageshow.persisted`.

---

### 4.6 Preloading (speculation rules, prerender, prefetch, preconnect, DNS)

#### 4.6.1 What ungoogled turned off [V]

`chrome/browser/preloading/preloading_prefs.h` is patched by ungoogled from
`kDefault = kWifiOnlyDeprecated` (= Standard) to `kDefault = kDisabled`. In 159
`IsSomePreloadingEnabled()` returns `kPreloadingDisabled` when the state is
`kNoPreloading`, and that function gates:

- site-authored **speculation rules** prefetch and prerender [U: content-side check is
  via the embedder's preloading eligibility; behaviour to confirm in a build],
- **omnibox prerender/preconnect** from the local `AutocompleteActionPredictor`
  (learned from the user's own typing, stored locally),
- **bookmark-bar and new-tab prefetch triggers**,
- **navigation preconnect** (`ChromeContentBrowserClient::ShouldPreconnectNavigation()` [V]).

So ungoogled is slower than Chrome on every site that uses speculation rules (WordPress
core and many frameworks now ship them; Chrome even has an `AutoSpeculationRules`
experiment for frameworks [V]).

#### 4.6.2 Orbverse default: Standard preloading, privacy-safe

| Trigger | Data used | Orbverse |
|---|---|---|
| Site speculation rules, same-site prerender/prefetch | Site's own rules | On |
| Site speculation rules, cross-site prefetch | Chromium only does it without cookies unless a private prefetch proxy is used (Google's proxy = Extended mode) | On as Chromium Standard (no proxy, no cookies) [U: confirm 159 rule] |
| Omnibox prerender | Local predictor database | On |
| Search prefetch / prerender (default search engine) | With Google as the default (docs/SEARCH.md): upstream behaviour, gated by "Preload pages" like the rest. Prefetches only what Google's suggestion response marks (if the public `client=chrome` endpoint sends such hints [U]) and the suggestion the user presses or arrows to; the query was already sent for suggestions. Requests carry `pf=cs` (no searchbox stats) | On (upstream rules, not widened) |
| Extended preloading | Sends to Google's prefetch proxy | **Not offered** (remove the option from the Performance page) |
| DNS prefetch / preconnect on hover and navigation | Local | On |

Patches:

- `speed/0005-preload-standard-default.patch`: `kDefault = kStandard` in
  `preloading_prefs.h` (applies on top of ungoogled's hunk; a context change on rebase
  is caught by `check_patches.py`).
- `speed/0007-preload-pause-metered.patch`: in `IsSomePreloadingEnabled()`, return
  `kDataSaverEnabled` when `net::NetworkChangeNotifier::GetConnectionCost()` reports
  metered (Windows "metered connection" setting) [U: API name in 159, it exists as
  `NetworkChangeNotifier::ConnectionCost` on Windows]. Settings sub-label: "Paused on
  metered connections".
- Coordinate with the security plan: preloading does fetch pages the user has not
  clicked, which reveals interest to *that* site (never to a third party). Our setting
  copy says so (§7).

#### 4.6.3 Gain

Vendor case studies (sites that adopted speculation rules): LCP −17.9 % (Monrif), −43 %
(Ray-Ban) [S14]. These are site-specific; for Orbverse the gain is "same as Chrome on
those sites" instead of "none". Measure with the loading benchmark (§9.3) on replayed
pages that include speculation rules.

---

### 4.7 Network

- **Adblock:** ADBLOCK-PLAN owns the engine. Speed requirements from this plan:
  (1) matching cost per request < 0.1 ms median on the runner CPU [U: target to agree];
  (2) engine memory reported in the Speed report (§8); (3) the loading benchmark must
  show adblock on ≤ adblock off on a no-ad page (no regression on clean pages) and a
  clear win on ad-heavy pages; (4) cosmetic filtering must not add layout thrash
  (batched style injection).
- **HTTP/3 / QUIC:** on by default (`kTryQuicByDefault` ENABLED [V]; QUIC used after
  Alt-Svc or HTTPS DNS records). ungoogled does not disable QUIC [V: no patch]. Keep.
  Do not enable the `ConfigureQuicHints` study: its hints are `google.com` [V].
- **HTTPS DNS records (SVCB/HTTPS)** `UseDnsHttpsSvcb` on [V] (lets the first connection
  use HTTP/3 and ECH).
- **zstd / brotli / compression dictionaries:** brotli on; `CompressionDictionaryTransport`
  on [V]; zstd content-encoding on in current Chromium [U: feature name in 159]. Keep.
- **Early Hints (103):** on in Chromium [U: 159 flag]. Keep.
- **DNS improvements:** optimistic DNS and intermediate results (Tier B, §4.2).
- **DoH latency:** DoH adds a TLS connection to the resolver; Chromium reuses it. Owner:
  security plan. Speed requirement: default provider must have a PoP near the user
  (for India: Cloudflare and Quad9 both have Indian PoPs [U]); measure first-load DNS
  time with `chrome://net-export` on the runner and on a home connection.
- **Connection pooling:** keep Chromium defaults (6 per host for HTTP/1.1). ungoogled's
  `max-connections-per-host` flag (up to 15 [V]) stays a user flag; raising it by default
  can trigger server rate limits → no.
- **Certificate verification:** Chromium uses its own verifier and root store (Chrome Root
  Store) on Windows [U for 159], with caching; no change. Do not disable revocation
  features for speed.
- **Partitioned caches (HTTP cache split by top-level site):** a privacy feature with a
  small cache-hit cost. Security plan decides; no speed change here.

---

### 4.8 GPU, graphics, video, scrolling

- **GPU rasterization / zero-copy / OOP-R:** Chromium defaults on Windows are GPU raster
  on supported GPUs [U]. No change; blocklisted GPUs fall back correctly.
- **Skia Graphite:** on by default on Windows except Intel GPUs [V]. Keep Chrome's choice;
  do **not** force `SkiaGraphiteWinIntel` (driver bugs are the reason it is held back).
- **No SwiftShader [V]:** `enable_swiftshader=false` in ungoogled-windows. On PCs with a
  blocklisted GPU, WebGL may be unavailable instead of slow-but-working [U: Chromium may
  use WARP on Windows]. That is a *functionality* question; listed in §15.
- **Video decode acceleration:** D3D11 video decoder on, `D3D11VideoDecoderUseSharedHandle`
  on [V]; proprietary codecs on [V]. Keep. HEVC platform decode where Windows provides it
  [U: `enable_platform_hevc` default on Windows].
- **Smooth scrolling:** Chromium default on. Keep (users can turn it off in flags).
- **Frame throttling:** `ThrottleRepeatedNoDamageFrames` (Tier A) saves wasted frames.
- **Measure:** MotionMark only on real hardware (runner has no GPU: results would measure
  the software path). Record `chrome://gpu` feature status in the smoke test.

---

### 4.9 Startup

#### 4.9.1 What ungoogled already removes [V]

No component updater pings, no GCM, no domain reliability, no variations fetch, no
network time tracker, no RLZ, no crash reporter, no MEI preload, no Safe Browsing
downloads, no translate pings, no autofill server, background mode off by default — all
patches in `ungoogled-chromium/patches/series`. This already makes cold start lighter
than Chrome's (fewer services, no startup network traffic) [U: quantify in §9].

#### 4.9.2 Orbverse changes

1. **Deferred startup features** (§4.2 "Startup" table).
2. **Session restore**: "Continue where you left off" is the Orbverse default (PLAN §6.1).
   Chromium already restores background tabs lazily via `TabLoader` (loads a few at a
   time, stops under memory pressure) [U: 159 class]; inactive workspaces are not loaded
   at all (WORKSPACES §6.3). Keep the upstream loader; do not load all restored tabs
   eagerly.
3. **NTP**: local, zero network (PLAN §6.12, DESIGN NewTab). Make it a static WebUI page
   with no Mojo calls on first paint [U: depends on NTP patch].
4. **`chrome.dll` pre-read**: Chromium pre-reads the DLL on launch to speed cold start on
   HDD. Chrome is testing *not* doing it (`NoPreReadMainDllStartup`). Tier B: measure
   cold start on an SSD laptop and an HDD laptop (manual), decide.
5. **Windows Prefetch/SuperFetch (SysMain)**: the OS prefetcher already learns
   `chrome.exe` launch I/O; nothing to do. Do not ship our own "warm-up service".
6. **Opt-in "Quick start" (later, off by default):** keep a minimal browser process after
   the last window closes and start it at login, like Edge Startup boost (Edge: 29–41 %
   faster launch in its own experiment [S15]). Chromium's background mode is the base
   (ungoogled sets it off by default [V]). Cost: RAM all the time, and users dislike
   hidden processes. Only as an explicit toggle in Settings → System.
7. **MSIX effects [U]:** MSIX apps run with package identity; files live in
   `WindowsApps`. Measure cold start of the MSIX install vs the CI installer once
   packaging exists (R in §12).
8. **Defender:** first launch after install/update is slower while Defender scans new
   binaries; Store-signed packages may help reputation, not scanning. Measure, do not
   promise.

#### 4.9.3 Measure

- Warm start in CI: launch `chrome.exe --user-data-dir=<tmp> --no-first-run about:blank`
  10×, read `chrome://histograms/Startup.FirstWebContents.NonEmptyPaint3` (recorded
  locally even with metrics reporting off [U: confirm histogram name in 159]) via
  chromedriver, or use `--trace-startup` and parse the trace.
- Cold start: only meaningful on real hardware after reboot (manual protocol in §9.5);
  on the runner, use `RAMMap -Et` (free Sysinternals) to empty the standby list before
  each run [U: permitted on runner].
- Deep dive: UIforETW / Windows Performance Recorder traces (free) for regressions.

---

### 4.10 Memory and process model

- **Site isolation:** strict site-per-process on desktop is a core security boundary.
  It costs memory (more renderer processes). **Not weakened for speed.** The security
  plan owns any change; this plan only measures its memory share.
- **Renderer process limit:** Chromium computes a limit from RAM; keep.
- **Spare renderer:** `MultipleSpareRPHs` already on [V]; `PreferWarmRendererProcess`,
  `TransientKeepAlivePolicy` in §4.2 trade a little RAM for faster navigations — Tier B,
  and disabled automatically under memory pressure (`KillSpareRenderOnMemoryPressure`
  is part of Chrome's study [V]).
- **JIT-off "enhanced security" (security plan):** disabling V8's optimising JITs on
  unfamiliar sites costs a lot of JS speed on those sites (tens of percent on JS-heavy
  pages [U: measure with JetStream with the switch on]). The speed plan's requirement:
  the familiar-site heuristic must keep the user's frequent sites at full speed, and the
  Speed report must show "JavaScript optimiser: off for this site" so users understand.
- **PartitionAlloc:** keep (§4.1.7).
- **Discarding / freezing:** §4.3.
- **Heap compaction:** V8 and Oilpan already compact; `V8Flag_memory_reducer_limit_based`
  is a Tier B candidate.

---

### 4.11 Storage (disk cache, SQLite, history, favicons)

- **HTTP disk cache size:** Chromium picks the size from free disk space (no fixed pref
  by default) [U]. Keep. Expose "Clear cached images and files" as today.
- **SQLite WAL for History** (Tier B): fewer UI-thread stalls on history writes; Chrome
  study `HistoryDatabaseWriteAheadLogging` [V]. Test: profile copied back to an older
  Orbverse build still opens (WAL is a SQLite feature; older builds can read it after a
  checkpoint) [U].
- **Vacuum:** Chromium's `sql::Database` handles page recycling; History expiry keeps the
  DB bounded (ungoogled adds a flag to *disable* expiry; default unchanged [V]). No
  periodic VACUUM job (it blocks I/O and gains little).
- **Favicons DB:** upstream behaviour; no change.
- **Code cache / GPU shader cache on the new persistent-cache backend** (Tier B): faster
  repeat visits [U: size of gain], new on-disk format → only after upstream ships it on by
  default or a clean A/B shows ≥3 % repeat-view gain.
- **Storage migrations** (DOM storage / IndexedDB to SQLite): follow upstream; do not
  force early (data risk).

---

### 4.12 UI responsiveness

#### 4.12.1 Audit of our M1 patches [V: read `patches/orbverse/*`]

| Patch | Per-frame work | Verdict | Fix |
|---|---|---|---|
| `omnibox/0001` glide (180 ms) | `AnimationProgressed` → `InvalidateLayout()` + `SchedulePaint()` on `LocationBarView` each frame; labels re-positioned with `SetX`/`SetBounds`; textfield faded through a layer opacity | Works, but every frame relayouts and repaints the whole location bar (text shaping cached, so cheap-ish) | Move the domain label + lock icon into one layer and animate `layer()->SetTransform()` (translate) with `views::AnimationBuilder`; layout once at start and end. Opacity is already a layer property (good). Effort S–M, in `omnibox/0001` rework. |
| `omnibox/0001` typing during glide | When the user presses Ctrl+L and types at once, the textfield is still at `opacity = 1 − t` until the glide ends | Possible visible input lag up to 180 ms (D5 says input must act immediately) [U: runtime check] | On first key / `user_input_in_progress()` → `orbverse_center_animation_.Reset(0.0)` (snap) |
| `omnibox/0001` load line (200/220 ms, during every page load) | `OnPaint` fill rect, `SchedulePaint()` on every animation frame and every `LoadProgressChanged`; view has **no layer**, so it repaints into the toolbar's layer | Repaints part of the toolbar during page loads (the busiest time for the UI thread) | `SetPaintToLayer()` once; paint a full-width line once; animate `scaleX` transform and opacity on the layer (compositor-only). The design's indeterminate line ("scaleX over 0.9 s") is exactly a layer transform. Effort S. |
| `ui/0002` pill tabs | Only changes `GetPath()`; same paint cost as Chromium's detached hover path | OK | — |
| `ui/0001`, `ui/0003`, `theme/0001` | Metrics and colours only | OK (colour mixer runs at theme change, not per frame) | — |
| `webui/0001` | CSS variables; transitions 120–150 ms on `background-color`/`opacity` | `background-color` transitions repaint but are tiny; OK | Prefer `opacity` where possible |

Rules for all future UI patches (add to M1/M2 docs):

1. Animate **layer transform and opacity only** (`views::AnimationBuilder`,
   `ui::LayerAnimator`), never bounds or per-frame layout.
2. Never paint per frame from a non-layer view during page load.
3. Any key or click during an animation snaps it to the end state (D5).
4. Respect `gfx::Animation::ShouldRenderRichAnimation()` (already done).
5. Budget: 60 fps on a 4-core laptop iGPU, 120 fps on 120 Hz screens: ≤ 4 ms UI-thread
   work per frame for any Orbverse animation. Check with `chrome://tracing`
   (local) category `views,cc,viz` on the glide.

#### 4.12.2 Tab strip with 100+ tabs

- Chromium's tab strip lays out only what is visible; scrolling tab strip available
  (ungoogled flag, and native in recent Chromium [U]). Pill paths are computed per paint
  of visible tabs only.
- Hover card thumbnails (DESIGN: 140 px preview) use Chromium's thumbnail capture
  (captured when a tab is hidden). Keep upstream throttling; do not capture on hover.
- Test: open 150 tabs (lazy) in CI, measure `Browser.Tabs.TabSwitchLatency` style
  histograms locally [U: name] and drag-reorder responsiveness manually.

#### 4.12.3 Input latency

- Keep Chromium's input prioritisation; `RestrictPendingInputEventType` (Chrome study)
  is a candidate Tier B.
- Measure with Speedometer (includes input-like interactions) and manual typing tests in
  the omnibox with 100 history entries.

#### 4.12.4 WebUI pages (Settings, History, NTP)

- `WebUIInProcessResourceLoading` already on [V]; add `WebUIBundledCodeCache` (Tier A).
- `optimize_webui` is on for non-debug builds [U: default], so WebUI JS is bundled and
  minified. Keep.
- Geist via `local()` only (M1): no network, no layout shift if missing.
- Target: Settings first contentful paint < 150 ms warm on the runner [U: set after M0
  baseline].

#### 4.12.5 Omnibox latency

- ungoogled has search suggestions off by default [V: default settings doc], so omnibox
  results come only from local providers (history, bookmarks, shortcuts) — fast.
- The in-memory history index builds at startup; `DeferHistoryBackendInit` (Tier B) may
  delay the first suggestions → measure "first omnibox result after launch".

---

## 5. GN args proposal (exact block)

`flags.orbverse.gn` (appended last by `build.py`; `gn gen --fail-on-unused-args`).
Rule from the file header: only args that exist and are **not already set upstream**.
None of these changes codegen versus today: they **pin** current defaults, so that if an
upstream (ungoogled or Chromium) change ever flips one, the build either keeps our
value or fails loudly.

```gn
# --- Speed (docs/SPEED-PLAN.md §5). Pins current defaults; no codegen change. ---
# ThinLTO with link-time optimisation on chrome.exe/chrome.dll (official default).
use_thin_lto = true
thin_lto_enable_optimizations = true
# Keep the ThinLTO cache: a killed chrome.dll link resumes faster in the next
# relay stage (the cache is inside out/Default and travels in the archive).
thin_lto_enable_cache = true
# V8 builtins PGO (default follows chrome_pgo_phase == 2; pinned explicitly).
v8_enable_builtins_optimization = true
# Windows Control Flow Guard stays on (security plan owns any change).
win_enable_cfg_guards = true
```

Notes:

- `chrome_pgo_phase=2`, `is_official_build=true`, `symbol_level=0` are already set
  upstream [V] and must **not** be repeated (duplicate assignment).
- Before adding the block, run `gn args out\Default --list=<arg> --short` in stage 1 for
  each pinned arg to confirm it is declared in 159 (CI log), because a mistyped or
  undeclared arg fails `gn gen` [U for `v8_enable_builtins_optimization` visibility from
  the root args: it is declared in `v8/gni/v8.gni`, which is imported by V8 targets].

**Experiment-only block** (separate `workflow_dispatch` input, never shipped without
§4.1.5 evidence; needs a small patch to `build/config/compiler/BUILD.gn` because these
are linker flags, not args):

```gn
# EXPERIMENT A (generic ISA): Thorium-style LTO backend flags on x64 ThinLTO links:
#   /opt:lldltocgo=3, -mllvm:-import-hot-multiplier=15,
#   -mllvm:-x86-align-branch-boundary=32, -mllvm:-x86-align-branch=jcc+jmp+indirect
# EXPERIMENT B (AVX2): cflags -mavx2 -mfma -mf16c, rustflags
#   -Ctarget-feature=+avx2,+fma,+f16c  (requires Haswell/Excavator or newer)
```

---

## 6. Feature-default comparison table

"Chromium default" = code default in 159. Chrome = Google Chrome stable behaviour as
publicly documented. Brave/Edge/Thorium values are from public sources or marked [U].

| Feature | Orbverse (planned) | Chrome | Brave | Edge | Thorium |
|---|---|---|---|---|---|
| Built-in adblock | On (ADBLOCK-PLAN) | No | On (Shields, Rust engine) | No (tracking prevention only) | No |
| Tab sleeping | **On, Balanced (1 h)**, never-sleep rules + per-site | Memory saver off by default [V code]; user can enable | Chromium Memory saver, default off [U] | Sleeping tabs on, 15 min default from Edge 152 [S7] | Chromium default (off) [U] |
| Memory-pressure freezing | On | Field trial [V] | [U] | Own implementation [U] | Off [U] |
| Energy saver | On below 20 % | On below 20 % [S8] | Chromium default [U] | Efficiency mode (own) [S15] | Chromium default [U] |
| Preload pages | **Standard**, paused on metered, no Extended | Standard (Extended optional, uses Google proxy) | [U: reported off] | Standard-like [U] | Chromium default [U] |
| BFCache | On (+no-store w/ unchanged cookies, Tier B) | On (+trials) | On [U] | On [U] | On |
| HTTP/3 | On | On | On [U] | On | On |
| Field-trial speed features | Compiled-in curated list | Server field trials | Own variations server (Griffin) [U] | Own experimentation service [U] | Disabled (`disable_fieldtrial_testing_config=true` [V]) |
| PGO | Chrome's profile, upstream LLVM 23 (verify) | Own profile, own clang | Chrome's profile [U] | Own [U] | Chrome's profile [V] |
| ThinLTO | On (lto O2 on main targets) | Same | Same [U] | [U] | On + extra codegen flags [V] |
| ISA baseline | SSE3 (all x64 PCs) | SSE3 | SSE3 [U] | [U] | AVX for main Windows build; SSE3/SSE4/AVX2/AVX-512 variants [V] |
| CFG | On | On | On [U] | On [U] | On [V] |
| Startup boost (keep warm) | Opt-in later, off | No | No [U] | On for many users [U]; 29–41 % faster launch [S15] | No |

---

## 7. Settings UX (Performance page)

Design source: `design/source/src/kit.js` Performance page:
`Memory saver` (toggle, "Puts tabs you aren't using to sleep"), `How soon`
(Later / Balanced / Sooner), `Energy saver` (toggle, "Fewer effects when the battery is
low"), `Preload pages` (toggle, "Loads pages you're likely to open next") [V].
Layout rules from DESIGN.md: 704 px page, 44 px rows, no lines, sets separated by 28 px,
British spelling, short sentences.

Proposed page (additions marked *new*):

| Row | Control | Sub-label | Notes |
|---|---|---|---|
| Memory saver | switch, on | Puts tabs you aren't using to sleep | `kMemorySaverModeState` |
| How soon | pills: Later · Balanced · Sooner | *new:* "After 4 hours / 1 hour / 15 minutes" shown under the picked pill | maps to aggressiveness enum |
| *new* Keep these sites awake | row → list page | "Sleeping never applies to these sites" | edits `kTabDiscardingExceptions`; same list as page-info "Keep this site awake" |
| *new* Show memory in tab previews | switch, on | "See how much memory a tab uses" | Chromium hover-card memory pref [U] |
| Energy saver | switch, on | Fewer effects when the battery is low | Chromium "below 20 %" mode; *new* radio under it: "When the battery is low" / "When unplugged" (Chromium already supports both [V enum]) |
| Preload pages | switch, on | Loads pages you're likely to open next | *new* second line, dim: "Sites can tell what you might open. Paused on metered connections." |
| *new* Speed report | row → `orbverse://performance-report` | "Startup time, memory and sleeping tabs on this PC" | §8 |

- No "Extended preloading" radio (it relies on Google's proxy).
- Per-site entry points: tab context menu "Keep this site awake"; page info bubble row
  "Sleeping: Allowed / Never" (switch). Both write the same list.
- Strings live in the Orbverse strings patch (UI plan); `IDS_ORB_PERF_*`.
- A design pass should add one picture for the list page and the Speed report
  (`SettingsPerformanceSites`, `SpeedReport`) — owner's design approval needed.

---

## 8. Local, telemetry-free performance diagnostics

Principle: everything stays on the PC. Nothing is uploaded. No Orbverse server.

What exists in 159 and stays available (reachable through `orbverse://` aliases and the
DESIGN internal-pages list):

- Task manager (Shift+Esc): per-tab/extension CPU, memory, network.
- `chrome://discards`: tab states, why a tab can/cannot sleep, manual "sleep now".
- `chrome://process-internals`, `chrome://memory-internals`, `chrome://histograms`
  (local counters, including startup timings), `chrome://gpu`, `chrome://net-export`
  (writes a local file), `chrome://traces` / `chrome://tracing` (local trace recording).
  Note: the Perfetto web UI (`ui.perfetto.dev`) is a Google site; we do not link it.

New: **Speed report** page (`speed/0010`, M, later milestone), a small WebUI that shows,
from local data only:

| Section | Source |
|---|---|
| Last startup: time to first window paint, time to first page paint | local histograms (`Startup.*`) [U: names] |
| Memory now: browser, tabs, extensions, GPU; sleeping tabs and memory freed today | performance manager graph / resource usage helpers |
| Sleeping: count, list with "Keep awake" buttons | discards data |
| Blocked by adblock: requests and estimated data saved this week | ADBLOCK-PLAN counters (local) |
| Settings that affect speed: Memory saver, Energy saver, Preload, JS optimiser exceptions | prefs |
| "Copy report" button: plain text to clipboard for support emails | — |

No new files are allowed by the current tooling (M1 notes); this page therefore waits for
the `apply_orbverse.py`/`check_patches.py` new-file support, or reuses an existing WebUI
host (e.g. extend `chrome://discards`). Decision in §15.

---

## 9. Benchmark plan and CI workflow outline

### 9.1 Goals

1. Catch regressions before a release.
2. Prove (or disprove) every speed change.
3. Publish honest, reproducible numbers.

### 9.2 Where it runs

A **separate workflow** (`bench-x64.yml`, to be added by the pipeline owner; not edited
here) on `windows-2022`, triggered by `workflow_run` after `build-x64` completes, or
manually. It downloads the `orbverse-x64` artifact (portable zip). Needs `chromedriver.exe`
in the artifact → small `package.py` change (`speed/` tooling item T1).

Baselines installed on the runner:

| Browser | How | Role |
|---|---|---|
| ungoogled-chromium 159.0.8154.112-1 Windows | its GitHub release zip | **Primary baseline**: same engine, same compiler; isolates Orbverse's changes |
| Previous Orbverse build | previous release artifact / GitHub release | Regression gate |
| Google Chrome stable | preinstalled on GitHub Windows images [U: confirm in image README] | Context only (version differs) |
| Microsoft Edge | preinstalled [U] | Context only |
| Brave | GitHub release installer (`brave/brave-browser`) | Context only |

### 9.3 Benchmarks

| Benchmark | What | Runner-valid? | Iterations |
|---|---|---|---|
| Speedometer 3.1 | UI/JS responsiveness | Yes (CPU-bound, software raster OK) | 5 runs × 10 iterations, interleaved ABAB |
| JetStream 3.0 (released 31 Mar 2026 [S16]) | JS + Wasm throughput | Yes | 3 runs |
| MotionMark 1.3 | Graphics | **No** (no GPU on runner) — manual on real PCs only | — |
| Loading (own) | 30 real sites replayed with Web Page Replay (catapult `wpr`, Go, free) — FCP/LCP via `PerformanceObserver`, total bytes, request count | Yes (deterministic replay, no internet noise) | 3 cold-cache + 3 warm-cache passes per site |
| Startup (warm) | 10 launches, first paint histogram / trace | Yes | 10 |
| Memory | open 10 and 30 replayed sites, wait 60 s, sum private working set of all browser processes (`Get-Counter '\Process(chrome*)\Working Set - Private'`); then trigger discards and re-measure | Yes | 3 |
| Tabs stress | 150 lazily restored tabs: session restore time, memory | Yes | 1–3 |
| Power | Not measurable on a VM; manual on a laptop with `powercfg /srumutil` or vendor tools | No | — |

Runner tools: Speedometer and JetStream sources from their GitHub repos
(`WebKit/Speedometer`, `WebKit/JetStream`) at release tags, served locally with
`python -m http.server` so the internet is not in the loop. Drive browsers with
chromedriver/Selenium or Chromium's `crossbench` (supports Speedometer/JetStream/
MotionMark and multiple browsers) [U: crossbench Windows support and PyPI availability].

### 9.4 Noise control and statistics

- Record CPU model (`Get-CimInstance Win32_Processor`), core count, RAM, OS build in
  every result; compare only runs from the same job (same VM).
- Interleave browsers (A B A B …), never "all A then all B".
- Close other processes; set power plan to High performance (`powercfg /s SCHEME_MIN`).
- Same flags for all Chromium browsers: `--no-first-run --no-default-browser-check
  --user-data-dir=<fresh>`; adblock **on** and **off** variants for Orbverse.
- Report median and 95 % bootstrap confidence interval; claim a difference only if the
  intervals do not overlap.
- Enhanced security "Balanced" turns the JS optimiser off on unfamiliar sites
  (SECURITY-SPEED-PLAN §9). The locally served benchmark origin must therefore be made
  "familiar" (or added as trusted) for headline numbers, and a second run on a fresh
  origin reports the first-visit cost. Both numbers are published.
- Security cost matrix: run the SECURITY-SPEED-PLAN §20.2 items (DoH on/off, origin-keyed
  processes on/off, Strict mode) as extra variants on release tags, not on every build.

### 9.5 Regression gates

| Metric | Fail the release if | Warn if |
|---|---|---|
| Speedometer 3.1 (vs previous Orbverse) | median < 97 % and CIs do not overlap | < 99 % |
| JetStream 3 | < 97 % | < 99 % |
| Warm startup | > 110 % | > 105 % |
| Memory, 10 sites | > 107 % | > 103 % |
| Loading LCP (replay, median of sites) | > 105 % | > 102 % |
| vs same-version ungoogled | Orbverse slower than ungoogled on Speedometer/JetStream beyond CI | any |

Manual protocol (real hardware, before each public "fast" statement): one 4-core laptop
(SSD, 8 GB, iGPU) and one desktop, Windows 11 24H2, after reboot, plugged in, 3 runs of
Speedometer 3.1, JetStream 3, MotionMark 1.3, cold start (reboot between), battery
rundown (optional).

### 9.6 Workflow outline (for the pipeline owner)

```yaml
# .github/workflows/bench-x64.yml (OUTLINE ONLY - not created by this plan)
name: bench-x64
on:
  workflow_run: { workflows: [build-x64], types: [completed] }
  workflow_dispatch:
jobs:
  bench:
    if: ${{ github.event_name == 'workflow_dispatch' || github.event.workflow_run.conclusion == 'success' }}
    runs-on: windows-2022
    timeout-minutes: 300
    steps:
      - uses: actions/checkout@v7
      - name: Download Orbverse artifact (orbverse-x64) from the triggering run
      - name: Download baselines (ungoogled 159 zip, previous Orbverse, Brave)
      - name: Fetch Speedometer 3.1 / JetStream 3 / WPR archive (pinned commits + SHA-256)
      - name: Environment record (CPU, RAM, OS, browser versions) -> results/env.json
      - name: Run suites (scripts/bench/run.py --interleave --iterations ...)
      - name: Feature extraction for next milestone (scripts/bench/finch_gap.py)  # §4.2.4
      - name: Compare + gate (scripts/bench/compare.py --baseline previous --gate)
      - uses: actions/upload-artifact@v4  # results/*.json, report.md, traces
```

Scripts (new, under `scripts/bench/`, later milestone): `run.py`, `compare.py`,
`finch_gap.py` (reads `fieldtrial_testing_config.json` + feature definitions, prints
Windows perf studies whose features are still default-off — the extraction used for
§4.2.3).

### 9.7 Publishing honestly ("earning fast claims")

- Publish method, hardware, versions, raw JSON and the scripts with every number.
- Allowed claims (when measured): "Same engine speed as Chrome 159 on Speedometer 3.1
  (±x %)", "Loads ad-heavy pages x % faster with built-in blocking (method link)",
  "Uses x % less memory with 30 tabs (Memory saver on)".
- Not allowed: "fastest browser on the market", "x % faster than Chrome" from a single
  run or a non-identical setup, numbers from CI VMs presented as user-PC numbers.
- Microsoft Store listings must describe the product accurately, and Indian advertising
  rules (ASCI code) expect superlative claims to be substantiated [U: check current text
  before the listing]. Keep the claims factual and linked.

---

## 10. Patch breakdown (effort, risk)

Naming follows `patches/series` (one concern per patch). All apply after ungoogled +
ungoogled-windows. [V] = target function/file exists in 159 as described.

| ID | Patch | Files | Effort | Risk | Milestone |
|---|---|---|---|---|---|
| speed/0001 | Feature defaults list | `chrome/browser/metrics/chrome_feature_list_creator.cc` [V] | M (list + review), rebase S | M (each feature) | S1 |
| speed/0002 | Feature param defaults (`ProcessHtmlDataImmediately` …) | `third_party/blink/common/features.cc` [V] | S | L | S1 |
| speed/0003 | Memory saver on by default | `components/performance_manager/user_tuning/prefs.cc` [V] | S | L | S1 |
| speed/0004 | "How soon" mapping 4 h / 1 h / 15 min | `chrome/browser/performance_manager/policies/memory_saver_mode_policy.cc` [V] | S | L | S1 |
| speed/0005 | Preload default Standard | `chrome/browser/preloading/preloading_prefs.h` [V] (on top of ungoogled hunk) | S | L–M (privacy, coordinated) | S1 |
| speed/0006 | "Keep this site awake" (tab menu + page info) | `tab_menu_model.cc`, page info view, strings [U paths] | M | L | S2 |
| speed/0007 | Pause preloading on metered networks | `chrome/browser/preloading/preloading_prefs.cc` [V] | S | L | S1 |
| speed/0008 | Performance settings page changes (labels, list row, Energy saver mode radio, remove Extended) | settings WebUI `performance_page/*` [U paths], strings | M | L | S2 |
| speed/0009 | Sleeping tab visuals (opacity, hover line) | `tab.cc`, `tab_hover_card_bubble_view.cc` (DESIGN §7 already lists it) | S | L | S2 (UI plan may own) |
| speed/0010 | Speed report page | new WebUI or extend `chrome://discards` | L | L | S4 |
| ui rework | Load line on a layer (scaleX), glide via layer transform, snap on typing | `omnibox/0001` (rework of existing patch) | S–M | L | S2 |
| T1 | Package `chromedriver.exe` for benchmarking (separate zip) | `package.py` (build glue) | S | none | S3 |
| T2 | `scripts/bench/*`, `bench-x64.yml` | new scripts + workflow | M | none | S3 |
| GN | Pinning block in `flags.orbverse.gn` | — | S | L | S1 |

Total: **10 Chromium patches** (+1 rework of an existing patch), 2 tooling items, 1 GN
block. About 12–18 working days of patch work plus CI time.

---

## 11. Milestones

| Milestone | Content | Exit criterion |
|---|---|---|
| **S0 — Baseline (with M0/M1 build)** | No code. Record: PGO warning count, link time and peak memory, disk use; run the benchmarks manually once on the runner for Orbverse M1 vs ungoogled 159 | Baseline numbers stored as an artifact; PGO status known |
| **S1 — Defaults** | GN pinning; speed/0001 (Tier A only), 0002, 0003, 0004, 0005, 0007 | Builds; smoke test passes; Speedometer/JetStream within ±2 % of ungoogled; warm startup ≤ ungoogled; memory with 30 tabs after 1 h simulated lower than ungoogled |
| **S2 — UX** | speed/0006, 0008, 0009; omnibox animation rework | Manual checklist: no typing lag after Ctrl+L, load line smooth at 60/120 fps, per-site keep-awake works, settings match design |
| **S3 — Proof** | T1, T2: benchmark workflow + gates; Tier B A/B runs (one feature group per run, via `--enable-features` on the same binary — no rebuild needed) | Gates active on release tags; Tier B features promoted or dropped with data |
| **S4 — Diagnostics and experiments** | speed/0010 Speed report; one-off AVX2 + Thorium-flag experiment builds; Quick start design (opt-in) | Report page shipped; experiment results documented; ship/no-ship decision recorded |
| **Per Chromium milestone (~4 weeks)** | Re-run `finch_gap.py`; prune features that became default; review new studies | Feature list updated in the rebase PR |

Note: Tier B testing does **not** need rebuilds: the same Orbverse binary can be started
with `--enable-features=X` / `--disable-features=X` in the benchmark job. Only promotion
into speed/0001 needs a build, batched with the next milestone build.

---

## 12. Risk register

| ID | Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|---|
| SP1 | PGO profile only partly applies with upstream LLVM 23.1 → silently slower than Chrome | M | H | S0 log check; switch to Google's clang package if large; benchmark vs same-version ungoogled (same toolchain) and vs Chrome |
| SP2 | `chrome.dll` ThinLTO link exceeds memory/time on 16 GB runner | M | H (no build) | Measure in M0; pagefile step; keep ThinLTO cache so a killed link resumes; never add full LTO or `lldltocgo=3` to the shipped build |
| SP3 | A Tier A feature causes a crash or site breakage | M | M | Smoke test + manual checklist per build; users can disable it in `orbverse://flags`; remove in next build |
| SP4 | Memory saver discards something the user cared about | M | M | Upstream protections (forms, audio, capture, pinned) + "Keep this site awake" + 1 h default + instant reload with restored form state |
| SP5 | Preloading criticised as privacy-unfriendly | M | M | Standard only, no Google proxy, metered pause, honest sub-label, one-click off; security plan sign-off |
| SP6 | Storage-format features (WAL, persistent caches) corrupt or block profile downgrade | L | H | Tier B only; downgrade test; prefer waiting for upstream default |
| SP7 | CI benchmark noise produces false regressions/claims | H | M | Interleaving, CIs, same-VM comparisons, warn vs fail thresholds, manual confirmation on real hardware before public claims |
| SP8 | Feature renamed/removed upstream breaks the defaults patch on rebase | H (per milestone) | L | Compile error points at it; `finch_gap.py` diff; 15-minute fix |
| SP9 | Speed claims violate Store/advertising rules | L | M | §9.7 rules; method published |
| SP10 | MSIX packaging slows startup or breaks process launch | U | M | Measure MSIX vs installer cold/warm start when packaging lands (PLAN R16) |
| SP11 | Our UI patches regress frame rate on low-end iGPUs | L | M | §4.12 rules; trace check in S2 |
| SP12 | Adblock adds CPU per request and slows clean pages | M | M | Budget and benchmark in §4.7/§9; ADBLOCK-PLAN owns fixes |

---

## 13. Rejected items and why

| Item | Why rejected |
|---|---|
| Default AVX2 (or AVX) build | Breaks the "all x64 PCs" rule; JIT code already uses AVX2 at run time; measured gains small or negative in Thorium's own community tests [S2]; Store cannot target CPU features [S9] |
| Shipping a second AVX2 package | Double compile time (3–6 days/release), double package or a second listing, DLL loader patch; gain unproven. One-off experiment instead |
| `-O3` everywhere | Chromium data: ±0.1–0.2 % Speedometer, +0.8 % size [V] |
| Full LTO | +1.2 % Speedometer 3 at hours of extra link and far more than 16 GB RAM [V] |
| Own PGO training | Second full compile + training on a VM; Google's profile is better trained |
| `-mtune` to one CPU family | Can slow the other vendor; no published gain |
| Disabling CFG / BRP (MiraclePtr) / V8 sandbox / site isolation for speed | Security regressions; owned by the security plan; gains small |
| Enabling the whole fieldtrial testing config | Includes Google services, surveys, unlaunched experiments and data migrations |
| WebUI toolbar buttons from Chrome's startup bundle | Conflict with Orbverse's Views reload button in the address bar |
| Raising max connections per host by default | Server rate limiting; no clear gain with HTTP/2/3 |
| Aggressive foreground/audible throttling | Breaks web apps (functionality loss) |
| Our own "warm-up" service at login (default on) | Uses RAM always; only as an opt-in "Quick start" later |
| Periodic SQLite VACUUM | I/O stalls, little gain |
| Extended preloading | Depends on Google's prefetch proxy |
| `ConfigureQuicHints`, `PreconnectToSearch` studies | Google-specific hosts / startup connection to the search engine |
| Benchmarking MotionMark/power in CI | Runner has no GPU or battery; results would mislead |

---

## 14. Answer to "will this limit functionality?"

No item in this plan removes a web feature or changes what sites can do:

- **Build/compiler items** (§4.1, §5) keep the same features and run on every x64
  Windows PC, because the AVX2-only build is rejected.
- **Feature defaults** (§4.2) are Chrome's own improvements. Each can be turned off in
  `orbverse://flags`, and anything that breaks a site is removed in the next build.
- **Tab sleeping** frees memory only from tabs you are not using, never from tabs that
  play sound, use the camera/mic/screen, have unsent form text, are pinned, or are on
  your "Keep awake" list. A sleeping tab reloads when you click it.
- **Energy saver** only acts on battery below 20 % (or when you choose), and can be
  turned off.
- **Preloading** only fetches pages you are likely to open. It pauses on metered
  connections and can be turned off.

---

## 15. Open questions

1. **Tab sleeping default:** confirm "Balanced = 1 hour" (Edge now uses 15 minutes,
   Chrome's Medium is 4 hours).
2. **Preload pages on by default** (Standard, no Google proxy): accepted? Needs the
   security/privacy plan's agreement.
3. **Toolchain:** if the S0 check shows PGO poorly applied, may we switch from upstream
   LLVM 23.1 to Google's clang package (free download, Apache-2.0 with LLVM exception)?
4. **Speed report page:** wait for new-file support in the patch tooling, or extend an
   existing page (`chrome://discards`)?
5. **Quick start (keep warm at login):** do you want it at all, as an opt-in toggle?
6. **WebGL without SwiftShader** on blocklisted GPUs (ungoogled-windows sets
   `enable_swiftshader=false`): is a missing WebGL fallback acceptable, or should the
   security/compat plan re-enable SwiftShader/WARP? (Functionality, not speed.)
7. **Public numbers:** where should benchmark results be published once the repo is
   private (a public results page, the Store listing text, both)?
8. **Real-hardware testing:** which physical PCs can the owner use for the manual
   protocol (§9.5)?

---

## 16. Sources

Verified source code (pinned versions):

- Chromium 159.0.8154.112 on the GitHub mirror, e.g.
  `https://raw.githubusercontent.com/chromium/chromium/159.0.8154.112/build/config/compiler/BUILD.gn`,
  `.../build/config/compiler/compiler.gni`, `.../build/config/compiler/pgo/pgo.gni`,
  `.../build/config/compiler/pgo/BUILD.gn`, `.../build/config/win/BUILD.gn`,
  `.../build/config/win/control_flow_guard.gni`, `.../build/config/sanitizers/sanitizers.gni`,
  `.../build/toolchain/concurrent_links.gni`,
  `.../base/allocator/partition_allocator/partition_alloc.gni`,
  `.../testing/variations/fieldtrial_testing_config.json`,
  `.../components/variations/service/BUILD.gn`,
  `.../components/variations/service/variations_field_trial_creator.cc`,
  `.../chrome/browser/metrics/chrome_feature_list_creator.cc`,
  `.../chrome/browser/preloading/preloading_prefs.{h,cc}`,
  `.../chrome/browser/chrome_content_browser_client.cc`,
  `.../components/performance_manager/features.cc`,
  `.../components/performance_manager/user_tuning/prefs.cc`,
  `.../chrome/browser/performance_manager/policies/discard_eligibility_policy.cc`,
  `.../chrome/browser/performance_manager/policies/memory_saver_mode_policy.cc`,
  `.../content/public/common/content_features.cc`, `.../content/common/features.cc`,
  `.../third_party/blink/common/features.cc`, `.../net/base/features.cc`,
  `.../gpu/config/gpu_finch_features.cc`, `.../docs/supported_platforms.md`,
  `.../docs/speed/README.md`, `.../DEPS`.
- V8 at `ac27cdef9f6b34eb0df0842974001cc4fcca4dbc`: `https://raw.githubusercontent.com/v8/v8/ac27cdef9f6b34eb0df0842974001cc4fcca4dbc/BUILD.gn`,
  `.../gni/v8.gni`, `.../src/flags/flag-definitions.h`,
  `.../tools/builtins-pgo/download_profiles.py`.
- This repo: `ungoogled-chromium/flags.gn`, `ungoogled-chromium/patches/**`,
  `ungoogled-chromium/utils/clone.py`, `ungoogled-chromium/docs/default_settings.md`,
  `ungoogled-chromium-windows/flags.windows.gn`, `.../downloads.ini`, `.../patches/**`,
  `build.py`, `.github/actions/stage/index.js`, `patches/orbverse/**`, `docs/*.md`,
  `design/source/src/kit.js`.
- Thorium: `https://github.com/Alex313031/thorium` (`win_args.gn`,
  `other/thorium-build-config-and-simd.patch`, `docs/ABOUT_GN_ARGS.md`,
  `docs/ABOUT_RELEASES.md`, `other/AVX2/README.md`).

Web sources (secondary; vendor figures are self-reported):

- [S1] Thorium performance page: https://thorium.rocks/performance ; It's FOSS coverage:
  https://itsfoss.com/news/thorium/ ; Gigazine: https://gigazine.net/gsc_news/en/20240526-thorium-chromium
- [S2] Thorium-Win discussion (AVX2 build slightly lower score, lower power):
  https://www.github.com/Alex313031/Thorium-Win/discussions/185 ; Thorium issue 640:
  https://www.github.com/Alex313031/thorium/issues/640
- [S3] User benchmarks: https://giannirosato.com/blog/post/browser-benchmarks/ ; Vivaldi
  forum thread: https://forum.vivaldi.net/topic/91644/port-performance-enhancements-compiler-optimizations-from-thorium-browser?page=2
- [S4] Chrome system requirements (SSE3): https://support.google.com/chrome/a/answer/7100626
- [S5] Windows 11 24H2 SSE4.2/POPCNT requirement:
  https://www.tomshardware.com/software/windows/microsoft-updates-windows-11-24h2-requirements-cpu-must-support-sse42-or-the-os-will-not-boot
- [S6] Chrome PGO (M85, up to 10 % faster page loads): https://blog.chromium.org/2020/08/chrome-just-got-faster-with-profile.html ;
  2016 MSVC PGO: https://blog.chromium.org/2016/10/making-chrome-on-windows-faster-with-pgo.html
- [S7] Edge sleeping tabs: https://blogs.windows.com/msedgedev/2026/12/16/edge-makes-the-most-of-your-memory-with-improved-sleeping-tabs/ ;
  https://blogs.windows.com/msedgedev/2022/04/07/sleeping-tabs-edge-100-improvements/ ;
  https://blogs.windows.com/msedgedev/2022/12/06/sleeping-tabs-edge-105-sleep-before-discarding/
- [S8] Chrome Memory and Energy Saver: https://blog.google/products/chrome/new-chrome-features-to-save-battery-and-make-browsing-smoother/
- [S9] MSIX bundling rules: https://learn.microsoft.com/en-us/windows/msix/package/bundling-overview
- [S10] Link OOM on 16 GB: https://groups.google.com/a/chromium.org/g/chromium-dev/c/brc6YocMegw
- [S11] Tab throttling: https://blog.chromium.org/2020/11/tab-throttling-and-more-performance.html ;
  https://developer.chrome.com/blog/background_tabs ;
  https://groups.google.com/a/chromium.org/g/blink-dev/c/5SZB2CFFGqE
- [S12] Brave memory study: https://brave.com/blog/memory-savings-in-brave/ ; adblock
  memory: https://brave.com/privacy-updates/36-adblock-memory-reduction ;
  ctrl.blog: https://www.ctrl.blog/entry/brave-ab-performance/
- [S13] BFCache: https://web.dev/bfcache ; CrUX navigation types:
  https://developer.chrome.com/blog/crux-navigation-types
- [S14] Speculation rules case studies: https://web.dev/case-studies/monrif-cwv ;
  https://web.dev/case-studies/rayban-speculation-rules
- [S15] Edge startup boost: https://techcommunity.microsoft.com/t5/articles/start-microsoft-edge-quickly-with-startup-boost/m-p/2185598 ;
  efficiency mode: https://microsoft.com/en-us/edge/learning-center/helpful-guide-to-microsoft-edge-efficiency-mode
- [S16] JetStream 3: https://browserbench.org/announcements/jetstream3 ;
  https://blog.chromium.org/2026/03/jetstream-3-a-modern-benchmark.html ;
  Chrome Speedometer 3.1 / JetStream 3 records:
  https://blog.google/chromium/a-double-victory-for-web-speed-chrome-breaks-records-again-on-speedometer-31-and-jetstream-3/
- [S17] GitHub-hosted runner specs (4 vCPU, 16 GB, 14 GB SSD for public repos):
  https://docs.github.com/en/actions/reference/runners/github-hosted-runners
- [S18] Chrome on Windows 10 (enterprise ESU to Oct 2028; Chrome 160 last for builds
  before 1809): https://www.ghacks.net/2026/12/08/chrome-160-will-be-the-last-version-for-windows-10-builds-older-than-1809/

Network note for this research: only GitHub hosts were reachable from the research
environment; the web sources above were read through search results, not fetched in
full, so their figures are quoted as reported [U unless also checked in source code].

---

## Implementation status (speed work, 2026-12-27; round 2 2026-12-28)

Nothing below is compiled yet; every patch applies with
`python3 scripts/check_patches.py` on top of ungoogled + ungoogled-windows at
159.0.8154.112. Feature names, namespaces, headers, preprocessor guards, pref
names and function signatures were checked against the 159 sources.

### Patches (`patches/orbverse/speed/`, appended to `patches/series`)

Numbering is sequential; the plan IDs from section 10 are in brackets.

| Patch | Plan ID | What | Files |
|---|---|---|---|
| `0001-feature-defaults.patch` | speed/0001 | Tier A compiled-in feature defaults via the existing extra-overrides vector in `ChromeFeatureListCreator::SetUpFieldTrials()` (`--enable/--disable-features` and chrome://flags still win) | `chrome/browser/metrics/chrome_feature_list_creator.cc` |
| `0002-feature-param-defaults.patch` | speed/0002 | `ProcessHtmlDataImmediately` params `first`/`main`/`rest` = true (study value; `child` stays false) | `third_party/blink/common/features.cc` |
| `0003-memory-saver-default-on.patch` | speed/0003 | Memory saver on (`kMemorySaverModeState` = `kEnabled`, legacy bool = true) | `components/performance_manager/user_tuning/prefs.cc` |
| `0004-memory-saver-times.patch` | speed/0004 | Later 4 h / Balanced 1 h (default, = `kMedium`) / Sooner 15 min; enum and pref unchanged | `chrome/browser/performance_manager/policies/memory_saver_mode_policy.cc` |
| `0005-preload-standard-default.patch` | speed/0005 | `NetworkPredictionOptions::kDefault = kStandard` (on top of ungoogled's `kDisabled` hunk) | `chrome/browser/preloading/preloading_prefs.h` |
| `0006-preload-pause-metered.patch` | speed/0007 | `IsSomePreloadingEnabled()` returns `kDataSaverEnabled` when `net::NetworkChangeNotifier::GetConnectionCost()` is `CONNECTION_COST_METERED` (Windows cost API in the browser process; unknown = not paused); `//net` added to the `prefs` source_set deps | `chrome/browser/preloading/preloading_prefs.cc`, `chrome/browser/preloading/BUILD.gn` |
| `0007-performance-settings-copy.patch` | part of speed/0008 | Settings copy: Later / Balanced (recommended) / Sooner with real times; Preload sub-label "Sites can tell what you might open. Paused on metered connections."; Extended preloading radio hidden | `chrome/app/settings_strings.grdp`, `chrome/app/settings_chromium_strings.grdp`, `chrome/browser/resources/settings/performance_page/speed_page.html.ts` |
| `0008-keep-site-awake.patch` | speed/0006 | Tab context menu "Keep this site awake" / "Let this site sleep" (after "Mute site"): toggles the host on Chromium's tab discarding exception list (`performance_tuning.tab_discarding.exceptions_with_time`, the Settings list); regular profiles, http/https only. New `tabs::CommandOrbverseKeepSiteAwake` (appended last, value 32) handled in all three exhaustive switches (all in `tab_strip_model.cc`); `generated_resources.grd` includes `orbverse_speed_strings.grdp` | `components/tabs/public/tab_context_menu_command.h`, `chrome/browser/ui/tabs/{tab_strip_model.cc,tab_menu_model.cc,BUILD.gn}`, `chrome/app/generated_resources.grd`; new `src-overlay/chrome/browser/orbverse/speed/keep_awake.{h,cc}` + `BUILD.gn`, `src-overlay/chrome/app/orbverse_speed_strings.grdp` |
| `0009-performance-settings-layout.patch` | speed/0008 (layout) | Order: Memory saver + "How soon" pills (Later / Balanced / Sooner, 28 px, picked time under the label, arrow keys, disabled when enforced; the upstream radio group stays hidden in the DOM), general section ("Keep these sites awake", tab preview memory), Energy saver ("When the battery is low (20 % or lower)" / "When unplugged"), Preload pages, new "Speed report" row. Wording "Memory saver", "Energy saver", "Sleeping never applies to these sites" | `chrome/browser/resources/settings/performance_page/{memory_page.ts,memory_page.html.ts,memory_page.css,performance_page_index.html.ts,speed_page.ts,speed_page.html.ts}`, `chrome/app/settings_{,chromium_}strings.grdp`, `settings_localized_strings_provider.cc` |
| `0010-sleeping-tab-visuals.patch` | speed/0009 | Discarded background tabs faded: favicon at 50 % (`TabIcon`, shared by `Tab` and the collection `TabView`), title at half alpha; not while loading again. Hover card line "Sleeping. 140 MB freed" with a Lucide moon (same data and condition as upstream's "Inactive tab" line) | `chrome/browser/ui/views/tabs/{tab.cc,common/tab_view.cc,tab/tab_icon.{h,cc},hovercard/fade_footer_view.cc}`, `chrome/app/vector_icons/BUILD.gn`; new `src-overlay/chrome/app/vector_icons/orbverse_moon.icon` |
| `0011-speed-report-page.patch` | speed/0010 | `chrome://speed-report` (orbverse:// alias later): startup (local `Startup.BrowserWindow.FirstPaint`, `Startup.FirstWebContents.NonEmptyPaint3`), page loads since start (mean `PageLoad.PaintTiming.NavigationToFirstContentfulPaint` / `...LargestContentfulPaint2`), awake tab memory (`TabResourceUsageTabHelper`, refreshed via `TabResourceUsageCollector`), sleeping tabs + memory freed (`memory_saver::GetDiscardedMemorySavings`) with Keep awake / Let sleep, ad blocker counts (`orbverse_adblock::AdblockStats`). Own profile's tabs only. chrome.send, no mojom; "Copy report" = clipboard text; no telemetry. Grit ids 5480 (+10) | `chrome/common/webui_url_constants.{h,cc}`, `chrome/browser/ui/webui/{chrome_web_ui_configs.cc,BUILD.gn}`, `chrome/browser/resources/BUILD.gn`, `chrome/chrome_paks.gni`, `tools/gritsettings/resource_ids.spec`; new `src-overlay/chrome/browser/ui/webui/orbverse/speed_report/*`, `src-overlay/chrome/browser/resources/orbverse/speed_report/*` |
| `omnibox/0001` (reworked in place) | "ui rework" | Glide: layout once at the target state, animate only layer transforms/opacity with `views::AnimationBuilder`, temporary layers dropped at rest; snap on the first keypress during a glide; load line paints once into its own layer, progress = scaleX transform, fade = layer opacity. Behaviour otherwise identical | `location_bar_view.{h,cc}`, `toolbar_view.cc` (others unchanged) |

GN: the section 5 pinning block is in `flags.orbverse.gn` (all five args are
`declare_args()` in 159 and not set upstream).

Round 2 patches are appended at the end of `patches/series` (block
`# orbverse/speed round 2`), after workspaces/profiles, because speed/0011
registers its page next to theirs and speed/0008 includes its grdp after
theirs.

Benchmark workflow (tooling T2, done): `.github/workflows/bench-x64.yml`,
generated by `scripts/gen_workflow.py` (`build-x64.yml` output unchanged),
scripts in `scripts/bench/` (`run.py`, `compare.py`, `finch_gap.py` moved
from `docs/proposals/`, new `pgo_check.ps1`), checked by
`scripts/test_bench_workflow.py`. Triggers: `workflow_dispatch` and
`workflow_run` on `build-x64` completion (bench job only when it
succeeded); never on pushes, not part of the relay. Speedometer pinned to
`1386415b...` (release/3.1), JetStream to `06785cf8...` (JetStream3.0),
ungoogled baseline tag `159.0.8154.112-1.1` (exists). The PGO check
correction (proposal 2 below) is the manual `pgo-check` job, and it also
does the V8 builtins profile check (proposal 3) on that tree. See
docs/BUILD.md "Benchmarks".

### Shipped defaults and how to change them

| Default | Value | Change in |
|---|---|---|
| Tier A features | AsyncThreadPoolInit, DeferSessionStorageScavengingOnStartup, PrioritizeCompositorTaskRunnerOnStartup, PrioritizeResizeTaskRunnerOnStartup, SendGPUChannelEarly, WebUIBundledCodeCache, SQLitePersistentCookieStoreEarlyInit, StreamlineRendererInit, PreferWarmRendererProcess, ProcessHtmlDataImmediately, PrioritizeMainFrameNavigationNetworkResponse, BindURLLoaderFactoryToHighPriorityTaskRunner, PreconnectManagerDirectFastPath, EarlyCookieLoadOnPreconnect, Path2DPaintCache, KeepHostResolverJobAliveForCache, InfiniteTabsFreezingOnMemoryPressure (+ DiscardOnCommitLimit off), ThrottleRepeatedNoDamageFrames, BatterySaverModeAlignWakeUps, LowerHighResolutionTimerThreshold | `AddOrbverseSpeedFeatureOverrides()` in speed/0001 (one line each); per user: `--disable-features=` |
| Dropped from Tier A | `DeferSpellcheckInitialization`: macOS-only in 159 (`#if BUILDFLAG(IS_MAC)`), would not compile on Windows | — |
| Memory saver | on, Balanced = 1 h | speed/0003, speed/0004 |
| Preload pages | Standard, paused on metered, no Extended | speed/0005, 0006, 0007 |
| Memory-pressure freezing | on (Windows thresholds from the feature params) | speed/0001 |

No Google service features, no storage-format features, nothing from section
4.2.3 "Excluded"; no security setting was weakened (CFG pinned on, site
isolation untouched).

### Remaining (not done here)

- ~~speed/0006 page-info part~~: done in round 3 (speed/0012, "Keep this
  site awake" switch in the lock-icon bubble).
- **speed/0010 extras** still open after round 3: startup history across
  sessions (needs an `orbverse.speed.*` local-state pref registered in
  `browser_prefs.cc` and a record at startup, not only when the page is
  open), "Memory freed today" (only "now" is shown). Done in round 3:
  "Settings that affect speed", browser/GPU/helper process memory. A design
  picture for the page and for the "Keep these sites awake" list
  (`SpeedReport`, `SettingsPerformanceSites`) is still to be drawn.
- **Hover card for urgent discards**: "Sleeping." only shows for tabs memory
  saver put to sleep (upstream condition); tabs discarded under real memory
  pressure are faded but have no hover line.
- No command IDs (55400–55499) were needed; the range stays reserved.
- **Tier B** features: A/B on the same binary with `--enable-features` via the
  benchmark workflow before promotion (section 11).

### Proposals for the pipeline owner (not edited here)

1. **Benchmark workflow**: done in round 2 (see above). Still open: the
   security patches' "familiar origin" mechanism for headline runs (TODO in
   the workflow header), and the stage action must build `chromedriver`
   (build.py already passes it to ninja; `package.py` zips it as
   `orbverse_<v>_chromedriver_x64.zip`).
2. **PGO check (section 4.1.2) — correction [V]** (round 2: implemented as
   the manual `pgo-check` job of bench-x64 with `scripts/bench/pgo_check.ps1`,
   which uses a response file instead of `cmd /c` because compile lines can
   pass 8191 characters; doing it inside stage 1 is still possible and would
   not need a retained relay artifact): the plan's "count profile
   warnings in the ninja log" cannot work as written, because
   `build/config/compiler/pgo/BUILD.gn` (159, lines 164–172) passes
   `-Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date
   -Wno-backend-plugin`. Proposed stage-1 diagnostic instead (after `gn gen`,
   in `build.py` or the stage action):
   ```powershell
   # Recompile a sample of hot TUs with the profile warnings re-enabled.
   $tus = 'obj/v8/v8_base_without_compiler/objects.obj',
          'obj/third_party/blink/renderer/core/core/document.obj'
   foreach ($t in $tus) {
     $cmd = (ninja -C out\Default -t commands -s $t | Select-Object -Last 1) `
       -replace '-Wno-profile-instr-out-of-date','-Wprofile-instr-out-of-date' `
       -replace '-Wno-backend-plugin','-Wbackend-plugin'
     cmd /c "cd out\Default && $cmd -o NUL 2>&1" | Select-String 'profile' |
       Tee-Object -Append pgo-warnings.txt
   }
   ```
   Upload `pgo-warnings.txt`; a high count of "out of date"/"no profile data"
   on hot TUs means the LLVM 23.1 vs Google-clang question (section 15 Q3)
   must be answered.
3. **V8 builtins profile check**: fail stage 1 if
   `build\src\v8\tools\builtins-pgo\profiles\x64-rl.profile` is missing after
   `clone.py` (otherwise builtins silently lose PGO):
   `if (-not (Test-Path build\src\v8\tools\builtins-pgo\profiles\x64-rl.profile)) { throw 'V8 builtins PGO profile missing' }`
4. **ThinLTO cache size**: the pinned `thin_lto_enable_cache = true` writes
   `out\Default\thinlto-cache` (policy up to 10 % disk / 40 GB). Log its size
   in the `[orbverse-disk]` lines; if it threatens the archive/disk budget,
   delete `out\Default\thinlto-cache` once the `chrome.dll` link has
   completed (it is only useful while that link is unfinished).
5. **Pagefile** for the `chrome.dll` link (section 4.1.1 / SP2): only if M0
   shows the link stalling.

### Compile-risk hotspots (check first if the CI compile fails)

- speed/0001 includes `content/common/features.h` (content-internal) from
  `chrome/browser` for three features. Compiles and links in the monolithic
  build (`gn check` is not run), but is a layering exception; if it ever
  breaks, drop those three lines.
- speed/0001 relies on `base::FeatureList::FeatureOverrideInfo` being
  `std::pair<const std::reference_wrapper<const Feature>, OverrideState>`
  and `VariationsService::SetUpFieldTrials(const std::vector<...>&, ...)`
  (both [V] at 159).
- omnibox/0001: `views::AnimationBuilder` / `AnimationSequenceBlock`
  (`SetTransform(ui::Layer*, gfx::Transform, Tween)`, `SetOpacity`, `At()`),
  `ui::LayerAnimator::StopAnimating()` / `StopAnimatingProperty(TRANSFORM)`,
  `View::GetMirrored()`; the glide's finish step is posted (it destroys
  layers whose animator reports the end). Behaviour to watch: hit-testing
  of the centred lock (no transform at rest, so unchanged), RTL scale origin
  of the load line.
- speed/0004 changes times that upstream unit tests assert (not built here).
- speed/0007 changes English strings only; other locales fall back until
  translated.
- speed/0008: the new enum value must stay last in
  `tab_context_menu_command.h`; a rebase that adds upstream values will put
  ours in the middle only if the hunk is applied by fuzz — check. If 160
  adds another exhaustive switch over `TabContextMenuCommand`, it fails
  with `-Wswitch` until handled. `TabStripModel::profile()` used from the
  const `IsContextMenuCommandEnabled()` (it is a const accessor in 159).
- speed/0009: Lit/TS in `memory_page.ts` (`PrefService.setPrefValue`,
  `chrome.settingsPrivate.Enforcement`, `mirrorPref`); `cr-link-row` newly
  imported in `speed_page.ts`. Upstream settings tests that click the radio
  buttons still find them (hidden, not removed) but tests that check
  visibility of `#radioGroup` would fail (tests are not built here).
- speed/0010: `gfx::Canvas::SaveLayerAlpha()` around the favicon paint (no
  effect on layer-painted throbbers, which only show while loading, when we
  do not fade); `SkColorSetA` on `TabStyle::TabColors::foreground_color`.
  `kOrbverseMoonIcon` comes from `chrome_vector_icons` (flat file name, no
  sub-folder).
- speed/0011: new targets `//chrome/browser/ui/webui/orbverse/speed_report`
  (deps on header-only `//chrome/browser/ui/performance_controls`,
  `//chrome/browser/ui/tabs:tab_strip`, `//chrome/browser/orbverse/adblock`)
  and `//chrome/browser/resources/orbverse/speed_report:resources`;
  `base::StatisticsRecorder::FindHistogram()` / `SnapshotSamples()`;
  `ForEachCurrentBrowserWindowInterfaceOrderedByActivation()`. The page uses
  chrome.send (`sendWithPromise`); build_webui's `enable_no_chrome_send`
  lint only runs in the `:lint` group, which the relay (`ninja chrome
  chromedriver`) does not build. Grit: 5 resources in a 10-id range.
  (Round 3: the page is on Mojo now and ESLint runs; see "Round 3".)

### Merge notes

- `patches/series`: this branch appends a `# orbverse/speed` block at the
  end; keep it after the UI/omnibox patches (speed/0001 has no dependency on
  them; omnibox/0001 was edited in place).
- Possible overlaps with other agents: `third_party/blink/common/features.cc`
  (security fingerprinting patches may edit it; our hunk is the
  `ProcessHtmlDataImmediately` params only), `chrome/app/settings_*strings.grdp`
  (security/branding may edit nearby messages), `flags.orbverse.gn` (others
  may append; blocks are independent). The security plan's SEC-F0 flips
  defaults inside the feature definition files instead of the override list:
  both mechanisms coexist; do not list the same feature in both.
- `docs/SPEED-PLAN.md`: only this section was appended (and updated in
  round 2).
- Round 2 touches files other areas also patch: `generated_resources.grd`
  (grdp `<part>` after workspaces'), `webui_url_constants.{h,cc}`,
  `chrome_web_ui_configs.cc`, `chrome/browser/ui/webui/BUILD.gn`,
  `chrome/browser/resources/BUILD.gn`, `chrome_paks.gni`,
  `resource_ids.spec` (our entry right after profiles', ids 5480–5489;
  5470–5479 and 5490–5499 are still free), `chrome/app/settings_*strings.grdp`
  (speed/0007 and ui/0006 also edit them), `chrome/app/vector_icons/BUILD.gn`.
  Speed hunks anchor away from the Orbverse lines where possible (next to
  `settings`), except resource_ids.spec and the grd. If another branch
  appends patches after ours, re-run `scripts/check_patches.py`.
- `scripts/gen_workflow.py` now writes two files; a branch that edits the
  generator must keep `BENCH` and regenerate both.

### Round 3 (2026-12-28): page-info switch, Speed report on Mojo, extras

Not compiled yet. `scripts/check_patches.py` and the script tests pass.
Patches appended at the end of `patches/series` (block
`# orbverse/speed round 3`).

| Patch / file | What |
|---|---|
| `0012-page-info-keep-awake.patch` | `page_info_main_view.cc` + `page_info/BUILD.gn`: "Keep this site awake" row (Lucide moon, second line "Its tabs never sleep" / "Its tabs can sleep when you don't use them", switch) under security's Protections and Forget rows. New `src-overlay/chrome/browser/ui/views/orbverse/speed/keep_awake_row_view.*` (target `:keep_awake_row`, same deps shape as security's `protections_row`). Regular profiles and http(s) pages only; no reload. |
| `0013-speed-report-mojo.patch` | Registers `orbverse::speed_report::mojom::PageHandlerFactory` for `SpeedReportUI` in `chrome_browser_interface_binders_webui_parts_desktop.cc` and links `speed_report` + `:mojo_bindings` in `chrome/browser/BUILD.gn` (both next to adblock/0008's lines). |
| overlay `speed_report/` (C++) | New `speed_report.mojom` (`GetReport() => (Report)`, `RefreshMemory()`, `SetKeepAwake(host, keep) => ()`); `SpeedReportUI` is a `MojoWebUIController` with chrome.send off; `SpeedReportPageHandler` replaces the `WebUIMessageHandler`. Extras: browser / GPU / helper process private memory from the performance manager graph (`ProcessNode::GetPrivateFootprint()`), kept fresh by a `ProcessMetricsDecorator` interest token held only while the page is open, refreshed with `RequestImmediateMetrics()` on Refresh; "Settings that affect speed" (memory saver Off / Later / Balanced / Sooner, energy saver Off / battery low / unplugged / always, preload Off / Standard / Extended, sites kept awake, "managed" note). |
| overlay `speed_report/` (TS) | `browser_proxy.ts` uses the generated `speed_report.mojom-webui.js`; the template has no helper functions or local constants, only ternaries with `html` or `''` and `map()` returning `html` directly; listener names `on…Click_`. `enable_type_aware_eslint_checks` is back to its default (on). |

**Bug fixed on the way:** the round 2 handler read memory saver state with
`GetCurrentMemorySaverModeState(profile->GetPrefs())`, but memory saver and
battery saver prefs are **local state** (`performance_manager::user_tuning::
prefs::RegisterLocalStatePrefs`); reading an unregistered pref from the
profile `PrefService` hits a `NOTREACHED` (crash) when the page opened. It
now uses `g_browser_process->local_state()`.

**ESLint check done here:** Chromium 159's own rules
(`ui/webui/resources/tools/eslint/*.ts`, fetched at the tag, imports
re-pointed to npm packages) with the pinned toolchain from
`third_party/node/package.json` (eslint 10.2.0, typescript-eslint 8.58.2,
eslint-plugin-lit 2.2.1, typescript 6.0.2, lit 3.3.0), the same config
blocks as `eslint_ts()` (default, web-component-missing-deps,
no-chrome-send, no-explicit-any) and a tsconfig with strict options,
`noUncheckedIndexedAccess` and `noPropertyAccessFromIndexSignature`:
0 problems and 0 tsc errors for `browser_proxy.ts`, `speed_report_app.ts`,
`speed_report_app.html.ts`. Stand-ins used: the real
`cr_lit_element.ts` / `load_time_data.ts`; small typed stubs for
`cr-button` and Mojo bindings; a hand-written `speed_report.mojom-webui.ts`
with the generator's names (`PageHandlerRemote`, `PageHandlerFactory
.getRemote()`, enums with `MIN_VALUE` / `MAX_VALUE`). The rules were
proven live (a local `const` in the template and a `cr.js` import are
reported). Stylelint (pinned 17.15 config) passes for the CSS.

**Compile risks (round 3):**

- `speed_report.mojom`: the generated TS method `setKeepAwake()` returns
  `Promise<void>` for an empty response (as for other recent WebUIs); if the
  159 generator returns `Promise<{}>` instead, the `await` still compiles.
  Enum names inside the TS enums are `kOff` etc. (several enums share
  `kOff`; allowed, they are scoped).
- `speed_report_handler.cc`: `performance_manager::PerformanceManager::
  IsAvailable()/GetGraph()` on the UI thread, `Graph::GetAllProcessNodes()`
  (`NodeSetView<const ProcessNode*>`), `ProcessNode::GetProcessType()`,
  `GetPrivateFootprint()` (`base::ByteSize`), `ProcessMetricsDecorator::
  RegisterInterestForProcessMetrics(Graph*)`, `GetFromGraph()`,
  `RequestImmediateMetrics()` (has a TODO upstream to remove it; if it is
  gone in a later version, drop that call: the token alone refreshes on its
  timer). `prefetch::GetPreloadPagesState(const PrefService&)` from
  `//chrome/browser/preloading:prefs` (new dep). `pm_prefs::
  GetCurrentMemorySaverMode()` / `GetCurrentBatterySaverModeState()`.
- `keep_awake_row_view.cc`: `PageInfoViewFactory::GetImageModel(
  kOrbverseMoonIcon)` (icon from speed/0010), `RichControlsContainerView`
  API as security's `ProtectionsRowView`.
- 0012 anchors on security/0025's Forget row lines in
  `page_info_main_view.cc`; 0013 on adblock/0008's binder and BUILD.gn
  lines. Re-run `check_patches.py` after rebasing either.

**Merge notes (round 3):** files also touched by other lanes:
`chrome_browser_interface_binders_webui_parts_desktop.cc` and
`chrome/browser/BUILD.gn` (any lane moving a page to Mojo adds lines in the
same block; ours go right after adblock's), `page_info_main_view.cc`
(security rows), `orbverse_default_browser_strings.grdp` and the Welcome
page overlay files (ad blocker Welcome row; a lane that moves the Welcome
page to Mojo must carry `getAdblockEnabled` / `setAdblockEnabled` over).
