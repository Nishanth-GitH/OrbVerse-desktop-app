# Orbverse branding: what says Orbverse, and what still says Chromium

Owner rule: every surface a user can see is Orbverse style, and no Chromium
branding is visible. This page lists how the product name, logos and legal
lines are replaced, where each change lives, and the few places that keep
"Chromium" or "Chrome" on purpose. Earlier notes: docs/M1-IMPLEMENTATION.md
"Branding sweep" (the string step and the logos).

The automatic check is the `ui-shots` job (docs/TESTING.md section 4): after
every build it reads the text of every chrome:// page, every window title and
the UI Automation names of menus and bubbles, and lists each "chromium" or
"google chrome" it finds under "Chromium leftovers" in the run summary, plus
pages whose font is not Geist or that use Google blue.

## How it is done

| Layer | Where | What |
|---|---|---|
| Product name, install identity | `patches/orbverse/branding/0001-0003` | BRANDING file (exe version info, installer names), `IDS_PRODUCT_NAME`, install directory, AppUserModelID, ProgIDs `OrbverseHTM`/`OrbversePDF` and their descriptions, GUIDs/CLSIDs |
| "Chromium" in messages | `scripts/rebrand.py`, `branding/rebrand.json` | Every whole-word "Chromium" in the listed `.grd`/`.grdp` message text becomes "Orbverse", translations renamed to the new grit ids (all 81 languages) |
| "Chrome" in messages | `branding/rebrand.json` `"chrome"` lists | "Chrome" and "Google Chrome" become "Orbverse" in the listed messages only (see below) |
| Copyright, company, About | `patches/orbverse/branding2/0001-0003` | See "Legal lines" |
| ungoogled-chromium wording | `patches/orbverse/polish/0001` | Version line "(Official Build)" (ungoogled adds ", ungoogled-chromium"), flags read "Orbverse flag.", no chrome://ungoogled-first-run, "Private" also in mnemonic and omnibox action strings |
| Logos | `branding/overlay/`, `branding/render_logo_icons.py` | Product PNGs and SVGs, app/document/PDF ICOs, Start tiles, wordmarks, product vector icons, installer icons |

## Legal lines

Chromium's BSD licence asks that the copyright notice, the conditions and
the disclaimer be reproduced "in the documentation and/or other materials
provided with the distribution". That is chrome://credits (the open-source
licences, generated from every project's licence file) and the licence files
in the source. It does not ask for a credit on the About page. So:

* **Settings > About**: no "Orbverse is made possible by the Chromium open
  source project and other open source software" line. Instead a row
  **"Open-source licences"** under the version opens chrome://credits in a
  new tab (`branding2/0002`, string `IDS_ORB_ABOUT_OPEN_SOURCE_LICENCES` in
  `src-overlay/chrome/app/orbverse_branding_strings.grdp`). Below: "Orbverse"
  and "© <year> The ORBVERSE Project".
* **chrome://credits** is titled "Open-source licences" and drawn in the
  Orbverse style (`branding2/0003`: `base` page, `fill` cards, no Google
  blue, Geist Mono licence text, "show licence"). Its content is unchanged:
  every notice, including "Copyright The Chromium Authors", stays here.
* **Copyright and company** (`branding2/0001`): `IDS_ABOUT_VERSION_COPYRIGHT`
  is "© <year> The ORBVERSE Project" (About, chrome://version);
  `IDS_ABOUT_VERSION_COMPANY_NAME` is "The ORBVERSE Project" (chrome://version
  and the installer's Publisher in Windows "Installed apps", through the
  installer string `IDS_ABOUT_VERSION_COMPANY_NAME_BASE`); the BRANDING
  `COPYRIGHT` (LegalCopyright in the file properties of chrome.exe,
  chrome.dll, setup.exe, the installer and the other binaries) is "Copyright
  <year> The ORBVERSE Project. All rights reserved."
* `LICENSE`, `NOTICE` and the third-party licence files are unchanged.

## Rebranded surfaces (Windows)

* Window titles, task manager title, app menu ("About Orbverse", "Exit"),
  dialogs, infobars ("Orbverse is being controlled by automated test
  software", flags-from-file warning), notifications, sad tab and the
  "killed by memory" tab message, crash/restore bubble, error pages ("This
  page has been blocked by Orbverse"), interstitials, page info, password
  manager, autofill and payments, management page, search engine choice,
  privacy sandbox, extensions strings: `rebrand.json` "Chromium" groups.
* Installer: every installer string comes from `chromium_strings.grd`
  (`create_installer_string_rc.py`): shortcut and Start menu names, app
  description, uninstall entry name, firewall rule ("Orbverse (mDNS-In)"),
  elevation and tracing service names; Publisher from `branding2/0001`.
  Icons of `mini_installer.exe` and `setup.exe`: the Orbverse mark (overlay).
* Windows integration: AppUserModelID "Orbverse", "Open with"/Default apps
  names from the ProgID descriptions "Orbverse HTML Document" / "Orbverse PDF
  Document" and `IDS_PRODUCT_NAME`, jump list, toasts, Start tiles
  (`branding/0003`, overlay). MSIX manifest: `packaging/msix` (Orbverse
  only).
* File properties: ProductName and FileDescription "Orbverse"
  (PRODUCT_FULLNAME), CompanyName "The Orbverse Project", LegalCopyright as
  above.
* "Chrome" in Chromium's own text (`rebrand.json` `"chrome"`):
  * task manager rows "Orbverse File Utilities", "Orbverse Document
    Analysis";
  * infobars and bubbles: automation, flags from a file, external
    extension/app/theme installs, "Stay in Orbverse" (intent picker),
    near-out-of-memory, tab capture notifications ("is sharing an Orbverse
    tab"), WebAuthn ("Your Orbverse profile"), the DevTools connection
    prompt, update toast, isolated web app installer, quiet permission
    prompts, safety hub notification;
  * Settings: zoom levels "(Orbverse error pages)", search no-results help,
    site search and extension engines explanations, autoplay and PDF
    settings, protected content sub-label, side panel "Orbverse Panels",
    colours, reset dialogs, system feature notifications, address removal
    dialogs, anti-abuse texts, Live Caption languages;
  * extensions zero-state texts, customise side panel and tutorial, new tab
    defaults ("Default Orbverse"), "Deleted Orbverse data";
  * heavy-ad error page ("so Orbverse removed it");
  * every address bar action suggestion (`omnibox_pedal_ui_strings.grdp`,
    whole file): "Delete browsing data … in Orbverse settings", "Update
    Orbverse", "Play Orbverse Dino game", "Set Orbverse as default
    browser"…
* Logos: see `branding/README.md`.

`rebrand.py` fails the build if a listed message name no longer exists
(renamed upstream), so the lists cannot go stale silently.

## What still says Chromium or Chrome, and why

* **chrome://credits body**: the licence notices ("The Chromium Authors",
  "Chromium", ungoogled-chromium...). Required by the licences; exempt in the
  leftover scan.
* **User agent and client hints**: `navigator.userAgent` has "Chrome/159",
  `Sec-CH-UA` / `navigator.userAgentData.brands` list "Chromium" (Chromium
  branding adds no product brand). Kept for web compatibility; sites
  detect features and block unknown browsers by these. Not changed.
* **PDF plugin names**: `navigator.plugins` returns the fixed list "PDF
  Viewer", "Chrome PDF Viewer", "Chromium PDF Viewer"… (HTML spec, web
  compatibility); the internal "Chromium PDF Plugin" name is not shown.
* **File names**: `chrome.exe`, `chrome.dll`, `chrome_elf.dll`,
  `chrome_proxy.exe`, `chrome_pwa_launcher.exe` and the version resources'
  InternalName/OriginalFilename (`chrome_exe`, `chrome.exe`). Renaming the
  binaries touches the installer, the MSIX package, shortcuts, the
  elevation/notification helpers and the update path; not done. Visible in
  Task Manager's Details tab and the install folder.
* **Google product and service names**: "Chrome Web Store" (extensions page,
  `IDS_OPEN_WEB_STORE_BUTTON_TEXT`), "Chrome Apps", "Chrome Root Store"
  (certificate manager), "Chrome Enterprise", "Chrome Remote Desktop": names
  of things Orbverse does not own; `rebrand.py` `CHROME_KEEP`.
* **Google-only features that ungoogled-chromium/Orbverse turn off**: sync and
  sign-in texts ("sign in to Chrome"), Gemini/glic, actor, skills,
  contextual tasks ("Search in Chrome"), Safe Browsing enhanced protection,
  mobile promos, Chrome for Testing, Family Link, Chrome app deprecation:
  not in the `"chrome"` lists; they never show in Orbverse.
* **Internal pages**: hard-coded English in some internal pages (net-export
  help, field-trial notices, chrome://gpu URLs, histogram names, the PDF
  viewer extension's name in extensions-internals). Developer surfaces; the
  ui-shots scan lists what it finds there. chrome://flags names and
  descriptions say "Orbverse" where they said "Chromium" or
  "ungoogled-chromium" (polish/0001, replaced when the page lists them).
* **ChromiumOS / Chromium OS** strings: never shown on Windows.
* **DevTools**: excluded from the owner rule.
* **Orbverse's own strings**: "A theme made for Chromium"
  (`IDS_ORBVERSE_SETTINGS_THEME_FOLDER_SUB`, `orbverse_webui_strings.grdp`,
  NTP/Settings lane) still names Chromium (it means a Chromium theme
  package); to be reworded in that lane ("A theme package (.crx)").
* **Private window icon** (`chrome/app/theme/chromium/win/incognito.ico`):
  the hat-and-glasses icon, not a Chromium logo; kept until the design has a
  private-window icon.
