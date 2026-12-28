# Orbverse packaging and distribution (Windows)

Status: 2026-12-28. Written against Chromium 159.0.8154.112 sources
(ungoogled-chromium 159.0.8154.112-1). **Not built yet**: the MSIX step and
the identity changes run for the first time in the next full CI build (see
"Unverified until CI" at the end).
Notation as in `docs/PLAN.md`: **[V]** verified against the 159 source or
tool documentation, **[U]** unverified, check on the first build / first
Store submission.

Distribution (PLAN D9, D10): the **Microsoft Store (MSIX)** is the user
channel; the Store signs the package and updates it. The unsigned installer
and portable zip stay as development and test builds.

---

## 1. Build outputs

The final build stage runs `package.py`, which writes into `build\` (the
stage action uploads `build\orbverse_*` as the artifact **`orbverse-x64`**):

| File | What it is |
|---|---|
| `orbverse_<v>_installer_x64.exe` | Chromium `mini_installer`, per-user install to `%LOCALAPPDATA%\Orbverse\Application`. Unsigned (SmartScreen warns). |
| `orbverse_<v>_portable_x64.zip` | Unzip and run `Orbverse Portable.cmd` (or `chrome.exe`). |
| `orbverse_<v>_store_x64.msix` | **Unsigned MSIX for Partner Center upload.** The Store signs it. Cannot be installed directly. |
| `orbverse_<v>_testsigned_x64.msix` | The same package signed with a throwaway self-signed certificate, for local testing only (§6). |
| `orbverse_<v>_testsigned.cer` | Public certificate for the test-signed MSIX (the private key is deleted at build time). |
| `orbverse_<v>_chromedriver_x64.zip` | `chromedriver.exe` for the benchmark workflow; not for users. |
| `orbverse_<v>_SHA256SUMS.txt` | SHA-256 of every file above. |

`<v>` is `orbverse_version.txt` (e.g. `159.0.8154.112-orb1`). Names are
lowercase per PLAN D1; `package.output_name()` builds them and
`scripts/test_packaging.py` checks the stage glob matches.

If the MSIX step fails, the build does **not** fail (a multi-day build is
not thrown away): the run shows a `MSIX packaging failed` warning and the
other files are uploaded. Set `ORBVERSE_MSIX_REQUIRED=1` in the stage step
environment to make it fatal once the step is proven. `--no-msix` skips it.

---

## 2. Install identity (own GUIDs, never collides with Chromium or Chrome)

Patch: `patches/orbverse/branding/0003-install-modes-names.patch`
(`chrome/install_static/chromium_install_modes.h`, the only brand file for a
non-Chrome-branded build [V]). The GUIDs were generated fresh (random UUID
v4) on 2026-12-28 for Orbverse. **Never change them after the first public
release**: Windows keeps shortcuts, notification settings, Active Setup
state and AppContainer profiles under these values.

| Field (`InstallConstants`) | Orbverse | Chromium value replaced | Used by (159) |
|---|---|---|---|
| `kProductPathName` | `Orbverse` | `Chromium` | install dir `%LOCALAPPDATA%\Orbverse\Application`, user data `%LOCALAPPDATA%\Orbverse\User Data`, registry `HKCU\Software\Orbverse` (`install_modes.cc` `GetUnregisteredKeyPathForProduct()` [V]) |
| `base_app_name` | `Orbverse` | `Chromium` | name registered with Default Programs |
| `base_app_id` | `Orbverse` | `Chromium` | AppUserModelID base (per-user installs add a user-specific suffix), web-app ProgID prefix, elevation service name prefix |
| `browser_prog_id_prefix` | `OrbverseHTM` (11 chars, the maximum) | `ChromiumHTM` | ProgID of HTML/URL associations |
| `pdf_prog_id_prefix` | `OrbversePDF` | `ChromiumPDF` | ProgID of the PDF association |
| `direct_launch_url_scheme` | *(empty: not registered)* | `chromium` | `shell_util.cc` `GetDirectLaunchEntries()` skips an empty scheme [V]. `chromium:` belongs to Chromium; `orbverse://` is reserved for internal pages (D1). |
| `active_setup_guid` | `{92E231FF-1DEA-4B8C-8C8F-0B572DE9A4F9}` | `{7D2B3E1D-D096-4594-9D8F-A6667F12E0AC}` | Active Setup key (system-level installs only) |
| `toast_activator_clsid` | `{9FD83E14-8E3C-4D5B-8811-09E44239134C}` | `{635EFA6F-08D6-4EC9-BD14-8A0FDE975159}` | `notification_helper.exe` COM server, shortcut property `System.AppUserModel.ToastActivatorCLSID`, MSIX `windows.toastNotificationActivation` (same value in `packaging/msix/build_msix.py`, tested) |
| `elevator_clsid` | `{469245E9-8EDA-4D41-BC73-5328DF205E0A}` | `{D133B120-6DB4-4D6B-8BFE-83BF8CA1B1B0}` | elevation service COM class (registered only by system-level installs) |
| `tracing_service_clsid` | `{735A3E39-601D-4C1A-A208-7AF6D0B8DB58}` | `{83F69367-442D-447F-8BCC-0E3F97BE9CF2}` | elevated tracing service COM class (system-level only) |
| `sandbox_sid_prefix` | `S-1-15-2-2292042227-287551425-2842847180-4196532120-905619550-2684722984-` | `S-1-15-2-3251537155-…-924012148-` | AppContainer SIDs of sandboxed processes that use AppContainers |
| `supports_system_level` | **`false`** | `true` | see below |

Unchanged on purpose:

* `app_guid` stays empty: without Google Update integration it is not used
  for any path (`install_modes.cc` uses `Software\<kProductPathName>`) [V].
* `elevator_iid` (`{BB19A0E5-00C6-4966-94B2-5AFEC6FED93A}`, IElevator2Chromium)
  and `tracing_service_iid` (`{E0B03E2D-7682-4D83-B9FF-4574AF720500}`): these
  are **interface** IIDs declared in `chrome/elevation_service/elevation_service_idl.idl`
  and the tracing service IDL; the type library is shared by Chrome and
  Chromium already (`{0014D784-…}`). Changing them needs new IDL interfaces
  and `Elevator` class changes, and they are only registered by system-level
  installs, which Orbverse does not support. Not worth a compile risk.
* `kSafeBrowsingName` (`chromium`): Safe Browsing is compiled out by ungoogled.
* `channel_strategy`, `default_channel_name`: no update channels.

### 2.1 Per-user only (`supports_system_level = false`)

Same setting as Chrome Canary (SxS) [V `google_chrome_install_modes.h`], so the
code path is well used upstream. Effects [V 159 source]:

* `mini_installer --system-level` exits with `SXS_OPTION_NOT_SUPPORTED`
  (`setup_main.cc`). The installer is per-user only, which is what the plan
  ships anyway.
* `install_static` decides system-level as
  `supports_system_level && PathIsInProgramFiles(exe)`
  (`product_install_details.cc`). **An MSIX install lives in
  `C:\Program Files\WindowsApps\…`**, so without this change the Store build
  would think it is a system install: HKLM state, Active Setup, and
  App-Bound Encryption through an elevation service that is never installed.
* App-Bound Encryption: `GetAppBoundEncryptionSupportLevel()` returns
  `kNotSystemLevel`, so cookies and passwords use DPAPI only — the state
  `docs/SECURITY-SPEED-PLAN.md` §13.1 already describes.
* The elevation and tracing services are never registered; they are left out
  of the MSIX (`EXCLUDED_FROM_MSIX`). The installer and zip still carry the
  unused `elevation_service.exe` (upstream FILES.cfg).

### 2.2 Where else IDs come from (checked)

All 159 consumers read the values above through `install_static`
(`install_util.cc` getters, `InstallDetails`): `chrome/installer/util/shell_util.cc`
(ProgIDs, AppUserModelID, Default Programs registration),
`chrome/installer/setup/install_worker.cc` (notification helper COM
registration, Active Setup, services), `chrome/notification_helper`,
`chrome/elevation_service`, sandbox AppContainer setup. No other file
hard-codes the Chromium values for a non-Chrome-branded build [V for the
files listed; a full-tree grep was not possible here].

### 2.3 MSIX AppUserModelID patch

`patches/orbverse/install/0001-msix-package-app-user-model-id.patch`:
`ShellUtil::GetBrowserModelId()` returns the package AppUserModelID
(`<PackageFamilyName>!Orbverse`, from `GetCurrentApplicationUserModelId()`)
when the process has package identity. Chromium otherwise sets its own
explicit AUMID on the process and every window, so Store-installed windows
would not group with the Start tile or taskbar pin and toasts would be sent
for an AUMID the package does not own. Without package identity (installer,
zip) the API returns `APPMODEL_ERROR_NO_APPLICATION` and nothing changes.
Non-default profiles still get `<package AUMID>.<profile>` (separate taskbar
groups, as in normal Chromium).

---

## 3. Portable zip

`packaging/portable/Orbverse Portable.cmd` is added to the zip root (CRLF):

```
start "" "%~dp0chrome.exe" --user-data-dir="%~dp0User Data" %*
```

* The profile stays next to the exe. Passwords and cookies stay
  DPAPI-encrypted, so a portable profile opens only for the same Windows
  user. That is intended.
* It never passes `--disable-encryption` (SECURITY-SPEED-PLAN C8),
  `--no-sandbox` or `--disable-web-security`; `package.py`
  (`check_portable_launcher`) refuses to package a launcher that does.

---

## 4. MSIX package

Files: `packaging/msix/AppxManifest.xml.in` (template),
`packaging/msix/build_msix.py` (builder, called by `package.py`),
`packaging/msix/make_assets.py` + `packaging/msix/Assets/` (committed PNGs),
`packaging/msix/identity.json` (placeholder identity).

### 4.1 How it is built (final stage, windows-2022)

1. Stage the same file set as the portable zip (FILES.cfg, without
   `mini_installer.exe`, `setup.exe`, `chrome.packed.7z`, and without the two
   service exes) under `Orbverse\` in a work dir (hard links, no extra disk).
2. Copy `Assets\`, render `AppxManifest.xml` (identity, version, toast CLSID).
3. `makepri createconfig` + `makepri new` on a copy of manifest + assets only
   → `resources.pri`, so Windows picks the right scale. If makepri fails,
   the unqualified `Assets\*.png` (200 % size) are used; still valid.
4. `makeappx pack /o /d <staging> /p orbverse_<v>_store_x64.msix` (newest
   SDK under `C:\Program Files (x86)\Windows Kits\10\bin\10.*\x64\`; the
   prepare step also installs SDK 10.0.28000 with signing tools).
5. Test variant (skip with `ORBVERSE_MSIX_TESTSIGN=0`): PowerShell
   `New-SelfSignedCertificate` with `Subject` = the manifest Publisher
   (code-signing EKU, 30 days), `signtool sign /fd SHA256`, export the `.cer`,
   delete the private key.

Package layout:

```
AppxManifest.xml
resources.pri
Assets\Square44x44Logo.scale-200.png ...
Orbverse\chrome.exe, chrome.dll, notification_helper.exe, locales\, ...
```

### 4.2 Manifest values

| Item | Value | Notes |
|---|---|---|
| `Identity Name` / `Publisher` | placeholders `OrbverseProject.Orbverse` / `CN=00000000-0000-0000-0000-000000000000` | Replace with Partner Center values (§5 step 3). |
| `Identity Version` | `major.build.(patch*100+orb).0`, e.g. `159.0.8154.112-orb1` → `159.8154.11201.0` | MSIX parts are 16-bit; the Store requires the 4th part = 0 [V]. Monotonic while the Orbverse revision < 100 and the Chromium patch < 655. Every Store update needs a higher version: bump `orbverse_version.txt`. |
| `DisplayName` / `PublisherDisplayName` | `Orbverse` / `The Orbverse Project` (override from Partner Center) | Must match the reserved name / publisher display name. |
| Application | `Orbverse\chrome.exe`, `Windows.FullTrustApplication` | Desktop (Win32) app. |
| Execution alias | `orbverse.exe` | `orbverse` in Run, a terminal, scripts. Points to `chrome.exe`. |
| Protocols | `http`, `https`, `Parameters="--single-argument %1"` | Default-browser registration for MSIX. `--single-argument` is Chromium's own guard: the rest of the command line is one URL, never switches. |
| File types | `.htm`, `.html` (`orbversehtml`), `.pdf` (`orbversepdf`) | Same guard. More types (`.xhtml`, `.svg`, `.webp`) can be added later. |
| Toast activation | `com:ExeServer Orbverse\notification_helper.exe`, class + `ToastActivatorCLSID` = toast CLSID of §2 | Replaces the installer's COM registration. |
| Startup task | none | Orbverse does not start with Windows. A future opt-in "Quick start" (SPEED-PLAN 4.9.2) would add one with `Enabled="false"`. |
| Capabilities | `internetClient`, `rescap:runFullTrust`, devices `microphone`, `webcam`, `location` | Devices so Orbverse shows in Windows privacy settings [U: exact effect on full-trust apps]. |
| Min / tested OS | 10.0.17763.0 / 10.0.26100.0 | |
| Language | `en-GB` | Store listing languages follow this. |

### 4.3 Chromium inside MSIX: gotchas and how they are handled

| Topic | Behaviour in MSIX | Handling |
|---|---|---|
| System-level detection | WindowsApps is under Program Files → would be "system install" [V] | `supports_system_level = false` (§2.1). |
| `setup.exe` / `mini_installer` | Not run. No registry ProgIDs, no shortcuts, no COM registration by Chromium. | Everything a user needs is declared in the manifest (tile, alias, associations, toast COM server). Both exes are left out of the package. |
| Default browser | Windows lists Orbverse in Default apps from the manifest associations. Chromium's own check compares the current default ProgID with `OrbverseHTM…`; MSIX associations use `AppX…` ProgIDs, so Chromium may report "not default" even when it is, and "Make default" may only open the generic Settings page [U]. | Patch `defaultbrowser/0004`: with package identity, a default `AppX…` ProgID whose `HKCR\<ProgID>\Application\AppUserModelID` is the package AUMID counts as Orbverse, and "Make default" opens `ms-settings:defaultapps?registeredAUMID=<AUMID>` (Windows 11) or the Default apps "Web browser" entry (Windows 10) without Chromium's own ProgID registration (docs/M1-IMPLEMENTATION.md "Default browser"). [U: confirm on the first MSIX test.] |
| AppUserModelID | Package AUMID vs Chromium's explicit AUMID | Patch `install/0001` (§2.3). |
| Notifications | Native toasts need the package AUMID (patched) and a manifest COM activator (declared) [U: test click-to-activate with the browser closed]. | |
| Profile location | Writes to `%LOCALAPPDATA%` are redirected to `%LOCALAPPDATA%\Packages\<PackageFamilyName>\LocalCache\Local\Orbverse\User Data` (MSIX AppData virtualisation) [U: confirm path]. **Uninstalling the Store app deletes the profile.** | State in the Store description / FAQ. Users can export bookmarks and workspaces. Opting out (`unvirtualizedResources`) needs another restricted capability; not used. |
| Registry writes | `HKCU` writes go to a private per-package hive. | Harmless: nothing outside Orbverse reads Orbverse keys. |
| Sandbox | Full-trust packaged processes keep Chromium's sandbox (child processes inherit package identity). Electron apps in the Store run the same sandbox [U for Orbverse]. | Test: `chrome://sandbox`. |
| Crashpad | Handler starts as usual; reports stay local under User Data (ungoogled uploads nothing). | None. |
| Updater | ungoogled has none; the Store updates the package (D10). The build-age guard links to `ms-windows-store://downloadsandupdates` (SECURITY-SPEED-PLAN SEC-A1). | None. |
| Web-app and profile shortcuts | Chromium writes shortcuts to `chrome_proxy.exe` / `chrome.exe` by full path; the WindowsApps path contains the version and **changes on every Store update**, breaking those shortcuts [U]. | Follow-up patch: point shortcuts at the `orbverse.exe` execution alias (`%LOCALAPPDATA%\Microsoft\WindowsApps\orbverse.exe`). Until then document it. |
| Mark-of-the-Web | Downloads go to the real Downloads folder (not virtualised); MOTW should be written as outside MSIX [U] (SECURITY-SPEED-PLAN SR10). | Test a download, check `Zone.Identifier`. |
| App-Bound Encryption | Not available (no SYSTEM service in a per-user MSIX). | DPAPI only, documented in SECURITY-SPEED-PLAN §13.1. |
| Startup | Packaged start may differ (SPEED-PLAN 4.9.2 item 7). | Measure MSIX vs installer cold start. |
| Elevation / tracing services | Not usable. | Excluded from the package. |
| `--disable-encryption` flag | Hidden from `chrome://flags` by `security/0005`. | Never passed anywhere. |

---

## 5. Microsoft Store submission checklist (owner)

Partner Center: <https://partner.microsoft.com/dashboard>. Steps are as of
the Partner Center documentation known in 2026 [U: re-check wording, fees and
policy numbers before submitting].

1. **Developer account.** Apps and games program, individual or company
   account (company accounts need business verification and a fee; the
   individual account was made free in 2024 [U: current terms]). Since
   Orbverse is to be sold (D9), fill in the payout and tax profiles.
2. **Reserve the name** "Orbverse" (Apps and games → New product → MSIX or
   PWA app).
3. **Copy the identity** from Product management → Product identity into
   GitHub → Settings → Secrets and variables → Actions → **Variables** (they
   are not secret):
   * `ORBVERSE_MSIX_IDENTITY_NAME` = `Package/Identity/Name`
   * `ORBVERSE_MSIX_PUBLISHER` = `Package/Identity/Publisher` (`CN=…`)
   * `ORBVERSE_MSIX_PUBLISHER_DISPLAY_NAME` = `Package/Properties/PublisherDisplayName`

   The next build bakes them into the MSIX (the build log warns while the
   placeholders are used; the Store rejects placeholder packages).
4. **Pricing and availability:** markets, price or free, optional free trial,
   visibility (start with "Private audience" or hidden for a test flight).
5. **Properties:** category (e.g. Productivity or Utilities & tools),
   **privacy policy URL — required** (Orbverse accesses the internet and
   declares microphone, camera and location). Host the policy at a URL that
   stays public after the repo goes private. Say what is true: no accounts,
   no telemetry, data stays on the device, which features contact servers
   (DoH resolver, filter-list updates, HIBP k-anonymity check, sites the user
   visits). Support contact (email or URL). Product declarations: no
   accessibility claim unless tested.
6. **Age ratings:** fill the IARC questionnaire. Answer "yes" to unrestricted
   internet access / user-generated content via the web; browsers usually
   receive a higher rating than their own content suggests [U].
7. **Packages:** upload `orbverse_<v>_store_x64.msix` (unsigned is correct;
   the Store signs). Device family: Windows 10/11 desktop.
8. **Restricted capability `runFullTrust`:** in Submission options give the
   justification, e.g.:
   > Orbverse is a desktop web browser built on Chromium (a Win32
   > application). It must run as a full-trust desktop app: its
   > multi-process architecture (browser, renderer, GPU and utility processes
   > with Chromium's sandbox), downloads, file pickers and default-browser
   > integration use Win32 APIs. It installs no services or drivers and never
   > elevates.
9. **Store listing (en-GB):** description, short description, "What's new",
   up to 20 features, up to 7 search terms, copyright ("© 2026 The Orbverse
   Project"), **additional licence terms** (EULA, since Orbverse is all rights
   reserved) and the third-party notice line ("Includes Chromium,
   ungoogled-chromium (BSD), Geist (OFL), Lucide (ISC); full notices at
   chrome://credits"). Screenshots: at least 1, best 4+, PNG 1366×768 or
   larger, dark and light. Optional listing art: 1:1 300×300 logo, 2:3
   720×1080 poster, 16:9 1920×1080 hero (render from
   `branding/icons/source/`). Do not claim "most secure / fastest" without
   evidence (SECURITY-SPEED-PLAN §3).
10. **Notes for certification:** "No account or sign-in needed. Open any
    website. Default-browser registration: Settings → Apps → Default apps →
    Orbverse."
11. **Store policy check [U]:** read the current Microsoft Store Policies for
    browsers (third-party engines are allowed today: Firefox, Brave, Opera
    are in the Store) and for apps that update themselves (Orbverse does not;
    the Store updates it).
12. Submit. Certification usually takes hours to a few business days [U].
    Every later update: bump `orbverse_version.txt`, build, upload the new
    `_store_` MSIX in a new submission.

---

## 6. Testing the MSIX locally

**Test-signed package (simplest).** From the `orbverse-x64` artifact:

1. Trust the certificate once (admin PowerShell; it is per-build and its
   private key no longer exists, so trusting it cannot be abused later):
   ```
   Import-Certificate -FilePath .\orbverse_<v>_testsigned.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople
   ```
2. Install: double-click `orbverse_<v>_testsigned_x64.msix`, or
   `Add-AppxPackage .\orbverse_<v>_testsigned_x64.msix`.
3. Uninstall: Start → Orbverse → Uninstall, or
   `Get-AppxPackage *Orbverse* | Remove-AppxPackage`. Remove the certificate
   afterwards from `Cert:\LocalMachine\TrustedPeople`.

The test package carries the placeholder identity unless the repository
variables are set; it installs side by side with the CI installer (different
identity, different AUMID).

**Unpacked registration (no certificate; Developer Mode on):**
```
makeappx unpack /p orbverse_<v>_store_x64.msix /d C:\orbverse-msix
Add-AppxPackage -Register C:\orbverse-msix\AppxManifest.xml
```

**Check after install:**

* Start menu tile and taskbar icon (all DPI scales), window groups with the
  pinned icon (AUMID patch); `orbverse` from Win+R starts it.
* Settings → Apps → Default apps → Orbverse: set http/https/.htm/.html/.pdf;
  links from other apps open in Orbverse; what Orbverse's own Settings page
  says about the default browser (§4.3).
* A site notification shows; clicking it after closing Orbverse reopens it.
* `chrome://version`: command line, profile path (virtualised path, §4.3).
* `chrome://sandbox`: renderers sandboxed.
* A download gets `Zone.Identifier` (`Get-Content file -Stream Zone.Identifier`).
* Install a web app, update the package (install a newer build), check the
  web-app shortcut still works (§4.3).
* Microsoft's **Windows App Certification Kit** (in the SDK,
  `appcertui.exe`) on the installed package before the first submission.

---

## 7. Unverified until CI / first install

* `makeappx` accepts the manifest and the full Chromium file set; `makepri`
  runs with the generated config (fallback exists); the self-signed signing
  step works on the runner (non-fatal if not).
* `install/0001` compiles (`<appmodel.h>`, `GetCurrentApplicationUserModelId`
  in `chrome/installer/util`), and the identity patch builds and installs
  (`supports_system_level = false` path; new CLSIDs).
* MSIX runtime behaviour listed as [U] in §4.3 (default-browser state,
  toasts, profile path, MOTW, shortcuts after update, sandbox, start time).
* Store acceptance of the manifest (capabilities, `en-GB` resources,
  version scheme) and of the `runFullTrust` justification.
