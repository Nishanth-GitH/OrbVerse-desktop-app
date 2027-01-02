#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Full-window screenshots of the Orbverse browser UI, plus a scan of every
page for Chromium leftovers (docs/TESTING.md section 4).

Runs on the Windows runner (job `ui-shots` in build-x64.yml) against the
`orbverse-x64` artifact. Two kinds of item:

  * STATES: native surfaces and interactive states (menus, bubbles, prompts,
    the omnibox, the new tab page and its "+" modes...). Each gets its own
    fresh temporary profile and browser process, a 1920x1080 window at 0,0,
    the real browser UI driven with the keyboard and mouse (SendInput through
    ctypes; pywinauto, when installed, for focus and for finding tabs,
    buttons and menu rows through UI Automation).
  * PAGES: every chrome:// page a normal user can reach on Windows (the
    chrome://chrome-urls list of 159, Settings and its sections, the
    Orbverse pages, error pages, interstitials, the PDF viewer). They run
    in batches: one browser per batch and theme, navigated page by page
    through the DevTools protocol (--remote-debugging-port, a small stdlib
    WebSocket client; the address bar is the fallback).

The screen area of the browser window is captured (Pillow ImageGrab, else
mss), so the toolbar, menus, bubbles and the page are in the picture.
After each page the document text (shadow DOM, aria-label, title and
placeholder included), the window title and, for native states, the UI
Automation names are scanned for "chromium" and "google chrome" (the body
of chrome://credits, the open-source licences, is exempt from "chromium").
Each page also reports its computed font family and colours, so pages that
are not Orbverse style (not Geist, Google blue #1a73e8/#8ab4f8...) stand out.

Themes: WebUI pages and the WebUI states run dark and light; native
surfaces dark only. Each item is independent: a failure is logged and the
next one runs. A time budget (--budget-min) skips what is left when the run
gets too long; user-facing pages run first, internal pages last.
Output in --out:

  <theme>/<NNN>-<name>.png   one PNG per item and theme
  text/<theme>/<name>.txt    the scanned text of each page
  index.html                 contact sheet (all PNGs, captions, errors)
  results.json, summary.md   (summary also appended to $GITHUB_STEP_SUMMARY)
  leftovers.json             Chromium leftovers and styling flags

The exit code is always 0: the screenshots are for people to look at, they
never fail a run. Test tooling only (pywinauto, Pillow, mss are pip-installed
in the job); nothing of it is shipped.

Usage (Windows):
  python scripts/ui_shots.py --artifact-dir dl --out ui-shots
  python scripts/ui_shots.py --exe path\\to\\chrome.exe --themes dark --only find-bar,app-menu
"""

import argparse
import base64
import html
import http.server
import json
import math
import os
import re
import shutil
import socket
import socketserver
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import urllib.request
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import smoke_test  # pylint: disable=wrong-import-position
sys.path.pop(0)

WIDTH, HEIGHT = 1920, 1080
THEMES = ('dark', 'light')
BOTH = THEMES
DARK = ('dark',)
EXAMPLE = 'https://example.com/'
ARTICLE_TITLE = 'Orbverse UI test article'
LINK_TITLE = 'Orbverse UI test link'
INDEX_TITLE = 'Orbverse UI test page'
IMAGE_TITLE = 'Orbverse UI test image'
LOGIN_TITLE = 'Orbverse UI test sign-in'
PROMPT_TITLE = 'Orbverse UI test prompt'
MEDIA_TITLE = 'Orbverse UI test media'
# ThemeService::BrowserColorScheme (prefs browser.theme.color_scheme2, and
# the older browser.theme.color_scheme): 0 system, 1 light, 2 dark.
COLOR_SCHEME = {'light': 1, 'dark': 2}
# Default time budget of the whole run (the job must stay under 25 min).
BUDGET_MIN = 23.0
# Pages per browser launch in a batch (a fresh browser now and then).
BATCH = 30

# --- states -------------------------------------------------------------------
#
# A state: name (file name), title (caption), launch (URLs on the command
# line; none = the new tab page), first_run (True: no --no-first-run, so the
# first-run welcome opens), themes (default dark only; WebUI states both),
# prefs (merged into the profile's Preferences), args (extra switches),
# capture ('window', default, or 'screen' for states with their own window),
# scan_targets (DevTools target URL prefixes whose text is scanned too),
# steps (run in order, then the screenshot).
# Steps:
#   ('wait', seconds)
#   ('wait_title', text, timeout)  window title contains text
#   ('key', chord)                 e.g. 'ctrl+shift+s', 'alt+f', 'f9', 'up'
#   ('type', text)
#   ('nav', url)                   Ctrl+L, type url, Enter
#   ('hover_tab', index)           mouse over tab N (UIA, else tab strip guess)
#   ('rclick_tab', index)          right click on tab N
#   ('rclick_content',)            right click in the middle of the page
#   ('click_content',)             left click in the middle of the page
#   ('menu_item', name, fallback)  open a submenu row found by UIA name; else
#                                  the fallback chords (comma separated)
#   ('menu_click', name)           activate a menu row found by UIA name
#   ('click_uia', type, name, fallback)  click a UIA element (e.g. a toolbar
#                                  Button) by name regex; else fallback chords
#                                  ('' = none)
#   ('js', expression)             run JavaScript in the tab (DevTools); the
#                                  DEEP_QUERY_JS helpers are defined
#   ('park_mouse',)                mouse to a neutral spot (no hover effects)
# '{local}' in URLs and text is the 127.0.0.1 test server, '{refused}' a
# 127.0.0.1 port nobody listens on.

WAIT_EXAMPLE = ('wait_title', 'Example Domain', 25)
WAIT_ARTICLE = ('wait_title', ARTICLE_TITLE, 15)
WAIT_INDEX = ('wait_title', INDEX_TITLE, 15)
WAIT_PROMPT = ('wait_title', PROMPT_TITLE, 15)
APP_MENU = ('key', 'alt+f')
NTP = 'chrome://new-tab-page-third-party'
# The "+" button of the new tab page prompt box (docs/NTP-PROMPT-BOX.md) and
# the rows of its menu, found through the shadow DOM.
NTP_PLUS = ("(() => { const b = __orbq('button[aria-haspopup=\"menu\"]') || "
            "__orbq('button[aria-label=\"Add\"]'); if (!b) return false; b.click(); "
            "return true; })()")


def ntp_mode(index):
    """JavaScript that picks row `index` of the open "+" menu."""
    return ("(() => { const items = __orbqa('[role=\"menuitem\"]'); "
            "if (items.length <= %d) return false; items[%d].click(); "
            "return true; })()" % (index, index))


def _state(name, title, steps, launch=(), **kw):
    state = {'name': name, 'title': title, 'launch': list(launch), 'steps': list(steps),
             'kind': 'state'}
    state.update(kw)
    state.setdefault('themes', DARK)
    return state


STATES = (
    # New tab page and the omnibox (the page is WebUI: both themes).
    _state('new-tab', 'New tab page', [('wait', 4)], themes=BOTH, scan_targets=[NTP]),
    _state('new-tab-picture', 'New tab page with a picture background (Winter)',
           [('wait', 4)], themes=BOTH, scan_targets=[NTP],
           prefs={'orbverse': {'ntp': {'background': 'winter',
                                       'local_settings_migrated': True}}}),
    _state('ntp-plus-menu', 'New tab page: "+" menu open',
           [('wait', 4), ('js', NTP_PLUS), ('wait', 1)], themes=BOTH, scan_targets=[NTP]),
    _state('ntp-mode-image', 'New tab page: "+" > image mode',
           [('wait', 4), ('js', NTP_PLUS), ('wait', 0.8), ('js', ntp_mode(0)), ('wait', 1.5)],
           themes=BOTH, scan_targets=[NTP]),
    _state('ntp-mode-file', 'New tab page: "+" > file mode',
           [('wait', 4), ('js', NTP_PLUS), ('wait', 0.8), ('js', ntp_mode(1)), ('wait', 1.5)],
           themes=BOTH, scan_targets=[NTP]),
    _state('ntp-mode-create-image', 'New tab page: "+" > create image mode',
           [('wait', 4), ('js', NTP_PLUS), ('wait', 0.8), ('js', ntp_mode(2)), ('wait', 1.5)],
           themes=BOTH, scan_targets=[NTP]),
    _state('ntp-mode-canvas', 'New tab page: "+" > canvas mode',
           [('wait', 4), ('js', NTP_PLUS), ('wait', 0.8), ('js', ntp_mode(3)), ('wait', 1.5)],
           themes=BOTH, scan_targets=[NTP]),
    _state('omnibox-focused', 'Omnibox focused, empty',
           [('wait', 3), ('key', 'ctrl+l'), ('key', 'delete'), ('wait', 1.5)]),
    _state('omnibox-typing', 'Omnibox typing "hello" (dropdown)',
           [('wait', 3), ('key', 'ctrl+l'), ('type', 'hello'), ('wait', 2)]),
    _state('omnibox-typing-url', 'Omnibox typing "chrome://set" (internal page suggestions)',
           [('wait', 3), ('key', 'ctrl+l'), ('type', 'chrome://set'), ('wait', 2)]),
    _state('omnibox-pedal', 'Omnibox typing "clear history" (action suggestion)',
           [('wait', 3), ('key', 'ctrl+l'), ('type', 'clear history'), ('wait', 2)]),
    _state('site-loaded', 'example.com: centred address bar, lock, shield',
           [WAIT_EXAMPLE, ('park_mouse',), ('wait', 1.5)], launch=[EXAMPLE]),
    # App menu and its submenus.
    _state('app-menu', 'App menu open', [WAIT_EXAMPLE, APP_MENU, ('wait', 1.2)],
           launch=[EXAMPLE]),
    _state('app-menu-more', 'App menu, More submenu',
           [WAIT_EXAMPLE, APP_MENU, ('wait', 1), ('menu_item', '^More$', 'up,up,up,right'),
            ('wait', 1.2)], launch=[EXAMPLE]),
    _state('app-menu-bookmarks', 'App menu, Bookmarks submenu',
           [WAIT_EXAMPLE, APP_MENU, ('wait', 1), ('menu_item', '^Bookmarks', 'esc'),
            ('wait', 1.2)], launch=[EXAMPLE]),
    _state('app-menu-history', 'App menu, History submenu',
           [WAIT_EXAMPLE, APP_MENU, ('wait', 1), ('menu_item', '^History', 'esc'),
            ('wait', 1.2)], launch=[EXAMPLE]),
    _state('app-menu-workspaces', 'App menu, Workspaces submenu',
           [WAIT_EXAMPLE, APP_MENU, ('wait', 1), ('menu_item', '^Workspaces', 'esc'),
            ('wait', 1.2)], launch=[EXAMPLE]),
    # Context menus.
    _state('page-context-menu', 'Right-click on a page',
           [WAIT_ARTICLE, ('rclick_content',), ('wait', 1.2)], launch=['{local}/article.html']),
    _state('link-context-menu', 'Right-click on a link',
           [('wait_title', LINK_TITLE, 15), ('rclick_content',), ('wait', 1.2)],
           launch=['{local}/link.html']),
    _state('image-context-menu', 'Right-click on an image',
           [('wait_title', IMAGE_TITLE, 15), ('rclick_content',), ('wait', 1.2)],
           launch=['{local}/image.html']),
    _state('tab-context-menu', 'Right-click on a tab',
           [WAIT_ARTICLE, ('wait', 1), ('rclick_tab', 0), ('wait', 1.2)],
           launch=['{local}/article.html']),
    _state('tab-group-editor', 'Tab group editor (new group)',
           [WAIT_ARTICLE, ('wait', 1), ('rclick_tab', 0), ('wait', 1),
            ('menu_click', '(?i)new group'), ('wait', 1.5)],
           launch=['{local}/article.html']),
    _state('tab-hover', 'Tab hover card',
           [WAIT_ARTICLE, ('wait', 2), ('hover_tab', 0), ('wait', 2.5)],
           launch=[EXAMPLE, '{local}/article.html']),
    # Bubbles and bars.
    _state('find-bar', 'Find bar (Ctrl+F) with a query',
           [WAIT_ARTICLE, ('key', 'ctrl+f'), ('wait', 0.8), ('type', 'orbverse'), ('wait', 1.2)],
           launch=['{local}/article.html']),
    _state('bookmark-bubble', 'Bookmark star bubble (Ctrl+D)',
           [WAIT_ARTICLE, ('key', 'ctrl+d'), ('wait', 1.5)], launch=['{local}/article.html']),
    _state('zoom-bubble', 'Zoom bubble (Ctrl+=)',
           [WAIT_ARTICLE, ('key', 'ctrl+equals'), ('wait', 1.2)],
           launch=['{local}/article.html']),
    _state('page-info', 'Page info bubble (site information)',
           [WAIT_EXAMPLE, ('click_uia', 'Button', '(?i)site information|site info',
                           'ctrl+l,shift+tab,enter'), ('wait', 1.5)], launch=[EXAMPLE]),
    _state('downloads-bubble', 'Downloads bubble',
           [WAIT_INDEX, ('nav', '{local}/download/orbverse-ui-test.txt'), ('wait', 3.5)],
           launch=['{local}/index.html']),
    _state('profile-menu', 'Profile menu',
           [WAIT_INDEX, ('click_uia', 'Button', '(?i)^(profile|you|guest|person)\\b|avatar', ''),
            ('wait', 1.5)], launch=['{local}/index.html']),
    _state('extensions-menu', 'Extensions menu',
           [WAIT_INDEX, ('click_uia', 'Button', '^Extensions$', ''), ('wait', 1.5)],
           launch=['{local}/index.html']),
    _state('media-panel', 'Media controls panel (audio playing)',
           [('wait_title', MEDIA_TITLE, 15), ('wait', 3),
            ('click_uia', 'Button', '(?i)control your music|media controls', ''),
            ('wait', 1.5)],
           launch=['{local}/media.html'], args=['--autoplay-policy=no-user-gesture-required']),
    _state('permission-location', 'Permission prompt: location',
           [WAIT_PROMPT, ('wait', 2)], launch=['{local}/geo.html']),
    _state('permission-notifications', 'Permission prompt: notifications',
           [WAIT_PROMPT, ('click_content',), ('wait', 2)], launch=['{local}/notify.html']),
    _state('permission-camera', 'Permission prompt: camera and microphone',
           [WAIT_PROMPT, ('wait', 2)], launch=['{local}/camera.html'],
           args=['--use-fake-device-for-media-stream']),
    _state('popup-blocked', 'Pop-up blocked (attention icon in the address bar)',
           [WAIT_PROMPT, ('wait', 2), ('park_mouse',)], launch=['{local}/popup.html']),
    _state('password-save', 'Password save prompt after a sign-in',
           [('wait_title', LOGIN_TITLE, 15), ('wait', 1), ('type', 'orbverse-test'),
            ('key', 'tab'), ('type', 'Orb-test-pass-2026'), ('key', 'enter'), ('wait', 3)],
           launch=['{local}/login.html']),
    # Orbverse features.
    _state('command-bar', 'Command bar (Ctrl+K) with text',
           [WAIT_EXAMPLE, ('key', 'ctrl+k'), ('wait', 1), ('type', 'split'), ('wait', 1.2)],
           launch=[EXAMPLE]),
    _state('split-view', 'Split view (Alt+Shift+N)',
           [WAIT_EXAMPLE, ('key', 'alt+shift+n'), ('wait', 3), ('park_mouse',)],
           launch=[EXAMPLE]),
    _state('vertical-tabs', 'Tabs on the side (More > Tabs on the side)',
           [WAIT_ARTICLE, APP_MENU, ('wait', 1), ('menu_item', '^More$', 'up,up,up,right'),
            ('wait', 1), ('menu_click', '(?i)tabs on the side'), ('wait', 2), ('park_mouse',)],
           launch=[EXAMPLE, '{local}/article.html']),
    _state('reading-mode', 'Reading mode (F9) on a text page',
           [WAIT_ARTICLE, ('key', 'f9'), ('wait', 3.5)], launch=['{local}/article.html']),
    _state('screenshot-bar', 'Screenshot bar (Ctrl+Shift+S)',
           [WAIT_EXAMPLE, ('key', 'ctrl+shift+s'), ('wait', 1.5)], launch=[EXAMPLE]),
    # WebUI bubbles and dialogs (both themes).
    _state('tab-search', 'Tab search (Ctrl+Shift+A)',
           [WAIT_ARTICLE, ('key', 'ctrl+shift+a'), ('wait', 2)],
           launch=[EXAMPLE, '{local}/article.html'], themes=BOTH,
           scan_targets=['chrome://tab-search']),
    _state('reading-list', 'Side panel: reading list (More > Reading list)',
           [WAIT_ARTICLE, APP_MENU, ('wait', 1), ('menu_item', '^More$', 'up,up,up,right'),
            ('wait', 1), ('menu_click', '(?i)^reading list'), ('wait', 2.5), ('park_mouse',)],
           launch=['{local}/article.html'], themes=BOTH, scan_targets=['chrome://read-later']),
    _state('print-preview', 'Print preview (Ctrl+P)',
           [WAIT_ARTICLE, ('key', 'ctrl+p'), ('wait', 4)], launch=['{local}/article.html'],
           themes=BOTH, scan_targets=['chrome://print']),
    _state('task-manager', 'Task manager (Shift+Esc)',
           [WAIT_ARTICLE, ('key', 'shift+esc'), ('wait', 2.5)],
           launch=['{local}/article.html'], capture='screen'),
    _state('welcome-first-run', 'First run: welcome', [('wait', 6)], first_run=True,
           themes=BOTH, scan_targets=['chrome://welcome']),
)
STEP_KINDS = {'wait': 1, 'wait_title': 2, 'key': 1, 'type': 1, 'nav': 1, 'hover_tab': 1,
              'rclick_tab': 1, 'rclick_content': 0, 'click_content': 0, 'menu_item': 2,
              'menu_click': 1, 'click_uia': 3, 'js': 1, 'park_mouse': 0}

# --- pages ----------------------------------------------------------------------
#
# A page: name, title, url, wait (seconds after the load), group ('user' runs
# before the states, 'internal' after them), credits (True: the open-source
# licences, exempt from the "chromium" scan in its body). Both themes.


def _page(name, url, title=None, wait=1.5, group='user', **kw):
    page = {'name': name, 'title': title or url, 'url': url, 'wait': wait, 'group': group,
            'kind': 'page', 'themes': BOTH}
    page.update(kw)
    return page


SETTINGS_SECTIONS = (
    # chrome/browser/resources/settings/route.ts (159) plus the Orbverse
    # routes (webui/0018 /newtab, webui/0013 /colour).
    'appearance', 'newtab', 'colour', 'fonts', 'search', 'searchEngines', 'defaultBrowser',
    'onStartup', 'privacy', 'clearBrowserData', 'cookies', 'security', 'content',
    'content/all', 'content/location', 'content/notifications', 'content/camera',
    'content/popups', 'content/pdfDocuments', 'handlers', 'safetyCheck', 'autofill',
    'payments', 'passkeys', 'performance', 'accessibility', 'captions', 'languages',
    'downloads', 'system', 'reset', 'resetProfileSettings', 'importData', 'people',
    'manageProfile')

USER_PAGES = (
    (_page('settings', 'chrome://settings/', 'Settings (top)', wait=2.5),)
    + tuple(_page('settings-' + re.sub(r'[^a-z0-9]+', '-', s.lower()).strip('-'),
                  'chrome://settings/' + s, 'Settings > ' + s) for s in SETTINGS_SECTIONS)
    + (
        _page('settings-search-password', 'chrome://settings/?search=password',
              'Settings search ("password")', wait=2.5),
        _page('about', 'chrome://settings/help', 'About Orbverse (Settings > About)'),
        _page('credits', 'chrome://credits/', 'Open-source licences (chrome://credits)',
              credits=True),
        _page('version', 'chrome://version/', 'Version'),
        _page('history', 'chrome://history/', 'History'),
        _page('history-synced', 'chrome://history/syncedTabs', 'History: other devices'),
        _page('downloads', 'chrome://downloads/', 'Downloads'),
        _page('bookmarks', 'chrome://bookmarks/', 'Bookmarks'),
        _page('extensions', 'chrome://extensions/', 'Extensions'),
        _page('extensions-shortcuts', 'chrome://extensions/shortcuts', 'Extensions: shortcuts'),
        _page('passwords', 'chrome://password-manager/passwords', 'Password manager'),
        _page('passwords-checkup', 'chrome://password-manager/checkup',
              'Password manager: checkup'),
        _page('passwords-settings', 'chrome://password-manager/settings',
              'Password manager: settings'),
        _page('flags', 'chrome://flags/', 'Flags', wait=2.5),
        _page('management', 'chrome://management/', 'Management'),
        _page('sandbox', 'chrome://sandbox/', 'Sandbox'),
        _page('newtab', 'chrome://newtab/', 'New tab (chrome://newtab)'),
        _page('apps', 'chrome://apps/', 'Apps'),
        _page('welcome', 'chrome://welcome/', 'Welcome'),
        _page('welcome-import', 'chrome://welcome/import', 'Welcome: import'),
        _page('welcome-look', 'chrome://welcome/look', 'Welcome: look'),
        _page('welcome-privacy', 'chrome://welcome/privacy', 'Welcome: privacy'),
        _page('welcome-default', 'chrome://welcome/default', 'Welcome: default browser'),
        _page('welcome-done', 'chrome://welcome/done', 'Welcome: done'),
        _page('adblock', 'chrome://adblock/', 'Orbverse: ad blocker'),
        _page('adblock-rules', 'chrome://adblock/rules', 'Orbverse: ad blocker rules'),
        _page('adblock-internals', 'chrome://adblock-internals/',
              'Orbverse: ad blocker internals'),
        _page('workspaces', 'chrome://workspaces/', 'Orbverse: workspaces'),
        _page('profiles', 'chrome://profiles/', 'Orbverse: profiles'),
        _page('speed-report', 'chrome://speed-report/', 'Orbverse: speed report'),
        _page('pages', 'chrome://pages/', 'Orbverse: internal pages list'),
        _page('chrome-urls', 'chrome://chrome-urls/', 'chrome://chrome-urls (about:about)'),
        # Not registered since polish/0001: an error page is expected.
        _page('ungoogled-first-run', 'chrome://ungoogled-first-run/',
              'Removed upstream first-run page (error page expected)'),
        _page('dino', 'chrome://dino/', 'Dino game'),
        _page('error-dns', 'http://orbverse-ui-test.invalid/',
              'Error page: name not resolved', wait=2),
        _page('error-refused', '{refused}', 'Error page: connection refused', wait=2),
        _page('interstitial-ssl', 'chrome://interstitials/ssl', 'Interstitial: bad certificate'),
        _page('interstitial-clock', 'chrome://interstitials/clock', 'Interstitial: wrong clock'),
        _page('interstitial-captive-portal', 'chrome://interstitials/captiveportal',
              'Interstitial: captive portal'),
        _page('interstitial-https-only', 'chrome://interstitials/https_only',
              'Interstitial: HTTPS-First'),
        _page('interstitial-insecure-form', 'chrome://interstitials/insecure_form',
              'Interstitial: insecure form'),
        _page('interstitial-safebrowsing', 'chrome://interstitials/safebrowsing?type=malware',
              'Interstitial: dangerous site'),
        _page('pdf-viewer', '{local}/doc.pdf', 'PDF viewer (local PDF)', wait=3,
              scan_targets=['chrome-extension://mhjfbmdgcfjbbpaeojofohoefgiehjai']),
    ))

# The rest of the chrome://chrome-urls list of 159 (chrome/common/
# webui_url_constants.cc ChromeURLHosts, Windows): internal and debugging
# pages (internal_only_uis_enabled is set in Local State so they render).
# chrome://about is chrome://chrome-urls and chrome://help is Settings >
# About, both above.
INTERNAL_HOSTS = (
    'accessibility', 'actor-internals', 'app-service-internals',
    'autofill-internals', 'blob-internals', 'bluetooth-internals', 'commerce-internals',
    'components', 'conflicts', 'connectors-internals', 'contextual-cueing-internals',
    'crashes', 'critical-actions-internals', 'device-log', 'discards', 'download-internals',
    'extensions-internals', 'family-link-user-internals', 'gcm-internals', 'gpu',
    'histograms', 'history-clusters-internals', 'indexeddb-internals', 'inspect',
    'interstitials', 'iwa-dev', 'local-state', 'media-engagement', 'media-internals',
    'metrics-internals', 'net-export', 'net-internals', 'network-errors', 'ntp-tiles-internals',
    'omnibox-internals', 'on-device-internals', 'optimization-guide-internals',
    'password-manager-internals', 'policy', 'predictors', 'prefs-internals',
    'process-internals', 'profile-internals', 'quota-internals', 'safe-browsing',
    'serviceworker-internals', 'signin-internals', 'site-engagement', 'skills',
    'subresource-filter-internals', 'suggest-internals', 'sync-internals', 'system',
    'terms', 'tracing', 'translate-internals', 'ukm', 'updater', 'usb-internals',
    'user-actions', 'web-app-internals', 'webnn-internals', 'webrtc-internals',
    'webrtc-logs', 'webui-browser', 'whats-new')
INTERNAL_PAGES = tuple(_page('internal-' + h, 'chrome://{}/'.format(h), 'chrome://' + h,
                             wait=0.6, group='internal') for h in INTERNAL_HOSTS)
PAGES = USER_PAGES + INTERNAL_PAGES
ITEMS = STATES + PAGES

# --- keys ---------------------------------------------------------------------

VK = {
    'ctrl': 0x11, 'shift': 0x10, 'alt': 0x12, 'win': 0x5B,
    'enter': 0x0D, 'esc': 0x1B, 'tab': 0x09, 'space': 0x20, 'backspace': 0x08,
    'delete': 0x2E, 'home': 0x24, 'end': 0x23, 'pageup': 0x21, 'pagedown': 0x22,
    'left': 0x25, 'up': 0x26, 'right': 0x27, 'down': 0x28,
    'equals': 0xBB, 'minus': 0xBD,  # VK_OEM_PLUS / VK_OEM_MINUS (zoom)
}
VK.update({'f{}'.format(i): 0x6F + i for i in range(1, 13)})
EXTENDED = {0x2E, 0x24, 0x23, 0x21, 0x22, 0x25, 0x26, 0x27, 0x28, 0x5B}
MODIFIERS = ('ctrl', 'shift', 'alt', 'win')


def parse_chord(chord):
    """'ctrl+shift+s' -> [0x11, 0x10, 0x53] (modifiers first, in order)."""
    parts = [p.strip().lower() for p in chord.split('+')]
    if not parts or any(not p for p in parts):
        raise ValueError('bad chord: {!r}'.format(chord))
    codes = []
    for i, part in enumerate(parts):
        if part in VK:
            code = VK[part]
        elif len(part) == 1 and (part.isalpha() or part.isdigit()):
            code = ord(part.upper())
        else:
            raise ValueError('unknown key {!r} in {!r}'.format(part, chord))
        if i < len(parts) - 1 and part not in MODIFIERS:
            raise ValueError('only the last key of {!r} may be a non-modifier'.format(chord))
        codes.append(code)
    return codes


def chords(fallback):
    """'ctrl+l,shift+tab' -> ['ctrl+l', 'shift+tab']; '' -> []."""
    return [c.strip() for c in fallback.split(',') if c.strip()]


# --- Chromium leftovers and style (unit-tested in test_ui_shots.py) -----------

# Case-insensitive terms that must not show anywhere a user can see.
LEFTOVER_TERMS = (('chromium', re.compile(r'chromium', re.I)),
                  ('google chrome', re.compile(r'google\s+chrome', re.I)))
# Google blues of Chromium's WebUI (cr_elements, Material 3 baseline): a page
# that uses them is not Orbverse style (docs/DESIGN.md 1.1: monochrome).
GOOGLE_BLUES = frozenset((
    '#1a73e8', '#8ab4f8', '#0b57d0', '#a8c7fa', '#1967d2', '#4285f4', '#174ea6', '#669df6',
    '#d3e3fd', '#c2e7ff', '#1b6ef3', '#7cacf8', '#0842a0', '#062e6f', '#185abc', '#aecbfa',
    '#e8f0fe', '#d2e3fc', '#4c8df6', '#1a5fd0', '#0b50c4'))
ORBVERSE_FONT = 'geist'
STYLE_VARS = ('--cr-primary-color', '--cr-link-color', '--cr-checked-color',
              '--cr-focus-outline-color', '--color-sys-primary', '--google-blue-600')

# Helpers for 'js' steps: deep querySelector through open shadow roots.
DEEP_QUERY_JS = r"""
window.__orbqa = window.__orbqa || function(sel, root) {
  const out = [];
  const visit = (r) => {
    out.push(...r.querySelectorAll(sel));
    for (const el of r.querySelectorAll('*')) { if (el.shadowRoot) visit(el.shadowRoot); }
  };
  visit(root || document);
  return out;
};
window.__orbq = window.__orbq || function(sel, root) { return __orbqa(sel, root)[0] || null; };
"""

# Text (incl. shadow DOM and a few attributes), fonts, colours and the style
# variables of the page, as one JSON string.
SCAN_JS = r"""
(() => {
  const SKIP = new Set(['SCRIPT', 'STYLE', 'NOSCRIPT', 'TEMPLATE']);
  const ATTRS = ['aria-label', 'aria-description', 'title', 'placeholder', 'alt'];
  const text = [], colours = {}, fonts = {}, vars = {};
  let styled = 0;
  const add = (map, key) => { if (key) map[key] = (map[key] || 0) + 1; };
  const visit = (root) => {
    const walker = document.createTreeWalker(root, NodeFilter.SHOW_ELEMENT | NodeFilter.SHOW_TEXT);
    for (let node = walker.nextNode(); node; node = walker.nextNode()) {
      if (node.nodeType === Node.TEXT_NODE) {
        if (node.parentNode && SKIP.has(node.parentNode.nodeName)) continue;
        const t = node.nodeValue.replace(/\s+/g, ' ').trim();
        if (t) text.push(t);
        continue;
      }
      if (SKIP.has(node.nodeName)) continue;
      for (const a of ATTRS) { const v = node.getAttribute(a); if (v) text.push(v); }
      if (styled < 2500) {
        styled++;
        const cs = getComputedStyle(node);
        if (cs.display !== 'none' && cs.visibility !== 'hidden') {
          add(colours, cs.color);
          if (cs.backgroundColor !== 'rgba(0, 0, 0, 0)') add(colours, cs.backgroundColor);
          if (parseFloat(cs.borderTopWidth) > 0) add(colours, cs.borderTopColor);
          if (node instanceof SVGElement && cs.fill !== 'none') add(colours, cs.fill);
          add(fonts, cs.fontFamily);
        }
      }
      if (node.shadowRoot) visit(node.shadowRoot);
    }
  };
  if (document.documentElement) {
    visit(document.documentElement);
    const rs = getComputedStyle(document.documentElement);
    for (const n of %VARS%) { const v = rs.getPropertyValue(n).trim(); if (v) vars[n] = v; }
  }
  return JSON.stringify({
    url: location.href, title: document.title, text: text.join('\n').slice(0, 600000),
    bodyFont: document.body ? getComputedStyle(document.body).fontFamily : '',
    fonts: fonts, colours: colours, vars: vars});
})()
""".replace('%VARS%', json.dumps(list(STYLE_VARS)))


def find_hits(chunks, credits=False, examples=3, context=48):
    """chunks: [(source, text)] ('page', 'title', 'uia'). Returns one entry per
    (term, source) with a count and a few snippets. On the open-source
    licences page (credits=True) the page body is exempt from 'chromium'."""
    hits = []
    for source, text in chunks:
        if not text:
            continue
        for term, rx in LEFTOVER_TERMS:
            if credits and term == 'chromium' and source == 'page':
                continue
            found = list(rx.finditer(text))
            if not found:
                continue
            snippets = []
            for m in found:
                s = text[max(0, m.start() - context):m.end() + context]
                s = ' '.join(s.split())
                if s not in snippets:
                    snippets.append(s)
                if len(snippets) >= examples:
                    break
            hits.append({'term': term, 'source': source, 'count': len(found),
                         'examples': snippets})
    return hits


_RGB = re.compile(r'rgba?\(\s*([\d.]+)[,\s]+([\d.]+)[,\s]+([\d.]+)(?:\s*[,/]\s*([\d.]+%?))?\s*\)')
_SRGB = re.compile(r'color\(srgb\s+([\d.e-]+)\s+([\d.e-]+)\s+([\d.e-]+)(?:\s*/\s*([\d.]+%?))?\s*\)')


def parse_colour(value):
    """'rgb(26, 115, 232)', 'rgba(..., 0.5)', 'color(srgb 0.1 0.4 0.9)' ->
    (r, g, b, alpha) with 0-255 channels; None if not understood."""
    value = (value or '').strip()

    def alpha(a):
        if a is None:
            return 1.0
        return float(a[:-1]) / 100 if a.endswith('%') else float(a)
    m = _RGB.fullmatch(value)
    if m:
        return (round(float(m.group(1))), round(float(m.group(2))), round(float(m.group(3))),
                alpha(m.group(4)))
    m = _SRGB.fullmatch(value)
    if m:
        return tuple(max(0, min(255, round(float(m.group(i)) * 255))) for i in (1, 2, 3)) + (
            alpha(m.group(4)),)
    if re.fullmatch(r'#[0-9a-fA-F]{6}', value):
        return (int(value[1:3], 16), int(value[3:5], 16), int(value[5:7], 16), 1.0)
    return None


def colour_hex(rgba):
    return '#{:02x}{:02x}{:02x}'.format(*rgba[:3])


def is_saturated(rgba):
    """A real hue (not a grey): channel spread of at least 40 of 255."""
    return rgba[3] > 0.2 and max(rgba[:3]) - min(rgba[:3]) >= 40


def is_google_blue(rgba):
    hexval = colour_hex(rgba)
    if hexval in GOOGLE_BLUES:
        return True
    r, g, b = rgba[:3]
    return any(abs(r - int(h[1:3], 16)) + abs(g - int(h[3:5], 16)) + abs(b - int(h[5:7], 16)) <= 6
               for h in GOOGLE_BLUES)


def style_report(info):
    """Font, main accent and Google blues of one page from SCAN_JS output."""
    fonts = info.get('fonts') or {}
    font = info.get('bodyFont') or (max(fonts, key=fonts.get) if fonts else '')
    top_font = max(fonts, key=fonts.get) if fonts else font
    accents, blues = {}, {}
    for value, count in (info.get('colours') or {}).items():
        rgba = parse_colour(value)
        if rgba is None or not is_saturated(rgba):
            continue
        hexval = colour_hex(rgba)
        accents[hexval] = accents.get(hexval, 0) + count
        if is_google_blue(rgba):
            blues[hexval] = blues.get(hexval, 0) + count
    accent = max(accents, key=accents.get) if accents else ''
    return {'font': font, 'top_font': top_font,
            'font_ok': ORBVERSE_FONT in (font + ' ' + top_font).lower(),
            'accent': accent,
            'google_blue': sorted(blues, key=blues.get, reverse=True)[:5],
            'vars': info.get('vars') or {}}


def style_flags(style):
    """Short reasons why a page does not look Orbverse ([] = fine)."""
    if not style:
        return []
    flags = []
    if not style.get('font_ok'):
        flags.append('font {}'.format((style.get('font') or '?')[:60]))
    if style.get('google_blue'):
        flags.append('Google blue {}'.format(', '.join(style['google_blue'])))
    return flags


# --- pure helpers (unit-tested in test_ui_shots.py) ----------------------------

def shot_name(index, item):
    return '{:03d}-{}.png'.format(index + 1, item['name'])


def item_index(item):
    return next(i for i, s in enumerate(ITEMS) if s['name'] == item['name'])


def expand(value, tokens):
    """Replaces '{local}' (and '{refused}') in strings. tokens: the local base
    URL, or a dict of token -> value."""
    if not isinstance(value, str):
        return value
    if isinstance(tokens, str):
        tokens = {'{local}': tokens}
    for key, val in tokens.items():
        value = value.replace(key, val)
    return value


def browser_command(exe, profile, theme, state, local, devtools=True):
    """chrome.exe command line for one state (or a batch of pages)."""
    cmd = [str(exe), '--user-data-dir=' + str(profile)]
    if not state.get('first_run'):
        cmd.append('--no-first-run')
    cmd += ['--no-default-browser-check', '--lang=en-US',
            '--window-position=0,0', '--window-size={},{}'.format(WIDTH, HEIGHT)]
    if devtools:
        # Port 0: the browser picks one and writes DevToolsActivePort.
        cmd.append('--remote-debugging-port=0')
    if theme == 'dark':
        cmd.append('--force-dark-mode')
    cmd += list(state.get('args', []))
    cmd += [expand(u, local) for u in state.get('launch', [])]
    smoke_test.check_switches(cmd[1:])
    return cmd


def merge(base, extra):
    """Deep merge of dicts (extra wins)."""
    out = dict(base)
    for key, value in (extra or {}).items():
        if isinstance(value, dict) and isinstance(out.get(key), dict):
            out[key] = merge(out[key], value)
        else:
            out[key] = value
    return out


def preferences(theme, download_dir, extra=None):
    """Default/Preferences of the fresh profile."""
    scheme = COLOR_SCHEME[theme]
    return merge({
        'browser': {'theme': {'color_scheme': scheme, 'color_scheme2': scheme},
                    'check_default_browser': False},
        'download': {'default_directory': str(download_dir), 'prompt_for_download': False,
                     'directory_upgrade': True},
        'profile': {'exit_type': 'Normal', 'exited_cleanly': True},
    }, extra)


def local_state():
    """Local State of the fresh profile: internal pages render
    (components/webui/chrome_urls/pref_names.h kInternalOnlyUisEnabled)."""
    return {'internal_only_uis_enabled': True}


def select_items(only):
    """Items (states and pages) by comma separated names; all if empty."""
    if not only:
        return list(ITEMS)
    wanted = [w.strip() for w in only.split(',') if w.strip()]
    names = {s['name'] for s in ITEMS}
    unknown = [w for w in wanted if w not in names]
    if unknown:
        raise ValueError('unknown state(s): {}'.format(', '.join(unknown)))
    return [s for s in ITEMS if s['name'] in wanted]


select_states = select_items  # older name


def plan_jobs(items, themes, batch=BATCH):
    """Run order: user pages (per theme, in batches), states (dark first),
    internal pages. Each job: ('pages', theme, [pages]) or ('state', theme,
    state). Themes an item does not have are left out."""
    jobs = []

    def pages(group):
        for theme in themes:
            chosen = [p for p in items if p['kind'] == 'page' and p['group'] == group
                      and theme in p['themes']]
            for i in range(0, len(chosen), batch):
                jobs.append(('pages', theme, chosen[i:i + batch]))
    pages('user')
    for theme in themes:
        for s in items:
            if s['kind'] == 'state' and theme in s['themes']:
                jobs.append(('state', theme, s))
    pages('internal')
    return jobs


def job_items(job):
    return job[2] if job[0] == 'pages' else [job[2]]


def leftovers(results):
    """Leftover hits merged over themes: [{name, source, term, count, themes,
    examples}] and styling flags: [{name, theme, flags, font, accent}]."""
    merged, styles = {}, []
    for r in results:
        scan = r.get('scan') or {}
        for hit in scan.get('hits', []):
            key = (r['name'], hit['source'], hit['term'])
            entry = merged.setdefault(key, {'name': r['name'], 'source': hit['source'],
                                            'term': hit['term'], 'count': 0, 'themes': [],
                                            'examples': hit['examples']})
            entry['count'] = max(entry['count'], hit['count'])
            if r['theme'] not in entry['themes']:
                entry['themes'].append(r['theme'])
        flags = style_flags(scan.get('style'))
        if flags:
            styles.append({'name': r['name'], 'theme': r['theme'], 'flags': flags,
                           'font': scan['style'].get('font', ''),
                           'accent': scan['style'].get('accent', '')})
    return list(merged.values()), styles


def _cell(text, limit=200):
    return str(text).replace('|', '\\|').replace('\n', ' ')[:limit]


def contact_sheet(results, meta):
    """index.html: every screenshot, grouped by theme, with status and errors."""
    esc = html.escape
    parts = ['<!doctype html><meta charset="utf-8"><title>Orbverse UI screenshots</title>',
             '<style>body{font:14px system-ui,sans-serif;margin:24px;background:#f3f3f5;'
             'color:#1b1b1f}h2{margin-top:32px}.g{display:grid;grid-template-columns:'
             'repeat(auto-fill,minmax(480px,1fr));gap:16px}figure{margin:0;background:#fff;'
             'border-radius:8px;padding:8px;box-shadow:0 1px 3px #0002}img{width:100%;'
             'display:block;border-radius:4px}figcaption{padding:6px 2px 0}.e{color:#b3261e;'
             'white-space:pre-wrap;font-size:12px}.m{color:#666;font-size:12px}'
             '.w{color:#9a4d00;font-size:12px}</style>',
             '<h1>Orbverse UI screenshots</h1>',
             '<p class="m">{}</p>'.format(esc(' | '.join(
                 '{}: {}'.format(k, v) for k, v in meta.items())))]
    for theme in dict.fromkeys(r['theme'] for r in results):
        parts.append('<h2>{}</h2><div class="g">'.format(esc(theme)))
        for r in (r for r in results if r['theme'] == theme):
            img = ''
            if r.get('file'):
                src = esc('{}/{}'.format(theme, r['file']), quote=True)
                img = '<a href="{0}"><img loading="lazy" src="{0}" alt="{1}"></a>'.format(
                    src, esc(r['title'], quote=True))
            err = '<div class="e">{}</div>'.format(esc(r['error'])) if r.get('error') else ''
            notes = '<div class="m">{}</div>'.format(esc('; '.join(r['notes']))) \
                if r.get('notes') else ''
            scan = r.get('scan') or {}
            warn = ['{} "{}" x{} ({})'.format(h['source'], h['term'], h['count'],
                                             ' / '.join(h['examples'][:1]))
                    for h in scan.get('hits', [])] + style_flags(scan.get('style'))
            warn = '<div class="w">{}</div>'.format(esc('; '.join(warn))) if warn else ''
            parts.append('<figure>{}<figcaption><b>{}</b> {} <span class="m">{} {}</span>'
                         '{}{}{}</figcaption></figure>'.format(
                             img, esc(r['name']), esc(r['title']), esc(r['status']),
                             esc(r.get('size', '')), warn, notes, err))
        parts.append('</div>')
    return '\n'.join(parts) + '\n'


def summarize(results, meta):
    ok = sum(r['status'] == 'ok' for r in results)
    skipped = sum(r['status'] == 'skipped' for r in results)
    lines = ['## Orbverse UI screenshots', '',
             '{} of {} screenshots taken (artifact `orbverse-ui-shots`, open index.html). '
             'Informational only: never fails the run.'.format(ok, len(results)), '']
    if skipped:
        lines += ['{} skipped by the time budget.'.format(skipped), '']
    lines += ['- {}: {}'.format(k, v) for k, v in meta.items()]
    failed = [r for r in results if r['status'] not in ('ok', 'skipped')]
    if failed:
        lines += ['', '| State | Theme | Problem |', '|---|---|---|']
        for r in failed:
            lines.append('| {} | {} | {} |'.format(r['name'], r['theme'],
                                                    _cell(r.get('error', ''))))
    hits, styles = leftovers(results)
    scanned = sum(1 for r in results if r.get('scan'))
    lines += ['', '### Chromium leftovers', '',
              '"chromium" and "google chrome" (any case) in page text, window titles and '
              'UI Automation names; the body of chrome://credits is exempt from "chromium". '
              '{} screenshots scanned.'.format(scanned), '']
    if hits:
        lines += ['| Page | Where | Term | Count | Themes | Example |',
                  '|---|---|---|---|---|---|']
        for h in hits:
            lines.append('| {} | {} | {} | {} | {} | {} |'.format(
                h['name'], h['source'], h['term'], h['count'], ', '.join(h['themes']),
                _cell(h['examples'][0] if h['examples'] else '', 160)))
    else:
        lines.append('None found.')
    lines += ['', '### Styling flags', '',
              'Pages whose font is not Geist or that use Google blue '
              '(docs/DESIGN.md 1.1-1.2).', '']
    if styles:
        lines += ['| Page | Theme | Flags | Accent |', '|---|---|---|---|']
        for s in styles:
            lines.append('| {} | {} | {} | {} |'.format(
                s['name'], s['theme'], _cell('; '.join(s['flags'])), s['accent']))
    else:
        lines.append('None.')
    return '\n'.join(lines) + '\n'


def article_page():
    para = ('Orbverse is a private browser. This page is a long article so that reading '
            'mode has text to work with, and so that the find bar has several matches for '
            'the word orbverse on the page. ')
    body = ''.join('<h2>Section {0}</h2><p>{1}</p><p>{1}</p>'.format(i, para * 3)
                   for i in range(1, 7))
    return ('<!doctype html><html lang="en"><meta charset="utf-8"><title>{t}</title>'
            '<body style="max-width:760px;margin:40px auto;font:18px Georgia,serif">'
            '<article><h1>{t}</h1><p><i>By the Orbverse test suite</i></p>{b}</article>'
            '</body></html>').format(t=ARTICLE_TITLE, b=body)


def link_page():
    # The whole viewport is one link: a right click anywhere in the page hits it.
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<body style="margin:0"><a href="https://example.com/" style="display:flex;'
            'align-items:center;justify-content:center;height:100vh;font:32px system-ui">'
            'A link to example.com</a></body>').format(t=LINK_TITLE)


def image_page():
    # The whole viewport is one image.
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<body style="margin:0"><img src="/image.png" alt="Test image" '
            'style="display:block;width:100vw;height:100vh;object-fit:cover"></body>'
            ).format(t=IMAGE_TITLE)


def index_page():
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<h1>{t}</h1>').format(t=INDEX_TITLE)


def prompt_page(script, text):
    """A page that asks for a permission or opens a pop-up."""
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<body style="margin:0;font:24px system-ui"><div id="hit" style="display:flex;'
            'align-items:center;justify-content:center;height:100vh">{x}</div>'
            '<script>{s}</script></body>').format(t=PROMPT_TITLE, x=html.escape(text), s=script)


def login_page():
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<body style="font:18px system-ui;margin:80px">'
            '<form action="/saved.html" method="get">'
            '<p><label>Username <input name="username" autocomplete="username" autofocus>'
            '</label></p><p><label>Password <input type="password" name="password" '
            'autocomplete="current-password"></label></p>'
            '<p><button type="submit">Sign in</button></p></form></body>').format(t=LOGIN_TITLE)


def media_page():
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<body style="font:18px system-ui;margin:80px"><h1>{t}</h1>'
            '<audio src="/tone.wav" autoplay loop controls></audio>'
            '<script>navigator.mediaSession && (navigator.mediaSession.metadata = '
            'new MediaMetadata({{title: "Orbverse test tone", artist: "Orbverse"}}));'
            '</script></body>').format(t=MEDIA_TITLE)


def png_bytes(width=320, height=180):
    """A small gradient PNG (stdlib only)."""
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            rows += bytes((40 + 180 * x // width, 60 + 120 * y // height, 140))

    def chunk(kind, data):
        return (struct.pack('>I', len(data)) + kind + data +
                struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff))
    return (b'\x89PNG\r\n\x1a\n' +
            chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b''))


def wav_bytes(seconds=30, rate=8000, freq=440):
    """A quiet sine tone, 16-bit mono PCM (long enough for the media panel)."""
    frames = b''.join(struct.pack('<h', int(1200 * math.sin(2 * math.pi * freq * i / rate)))
                      for i in range(seconds * rate))
    header = (b'RIFF' + struct.pack('<I', 36 + len(frames)) + b'WAVEfmt ' +
              struct.pack('<IHHIIHH', 16, 1, 1, rate, rate * 2, 2, 16) +
              b'data' + struct.pack('<I', len(frames)))
    return header + frames


def pdf_bytes():
    """A one-page PDF with a title and a line of text (valid xref)."""
    stream = (b'BT /F1 28 Tf 72 720 Td (Orbverse UI test PDF) Tj ET\n'
              b'BT /F1 14 Tf 72 690 Td (A local document for the PDF viewer screenshot.) Tj ET')
    objs = [b'<< /Type /Catalog /Pages 2 0 R >>',
            b'<< /Type /Pages /Kids [3 0 R] /Count 1 >>',
            b'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 4 0 R '
            b'/Resources << /Font << /F1 5 0 R >> >> >>',
            b'<< /Length ' + str(len(stream)).encode() + b' >>\nstream\n' + stream +
            b'\nendstream',
            b'<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>']
    out = bytearray(b'%PDF-1.4\n')
    offsets = []
    for i, obj in enumerate(objs, 1):
        offsets.append(len(out))
        out += b'%d 0 obj\n' % i + obj + b'\nendobj\n'
    xref = len(out)
    out += b'xref\n0 %d\n0000000000 65535 f \n' % (len(objs) + 1)
    for off in offsets:
        out += b'%010d 00000 n \n' % off
    out += b'trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n' % (
        len(objs) + 1, xref)
    return bytes(out)


def free_port():
    """A 127.0.0.1 port nobody listens on (for a 'connection refused' page)."""
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


# --- local server -------------------------------------------------------------

class PageServer:
    """127.0.0.1 server: test pages, media, a PDF and one download."""

    def __init__(self):
        geo = ('navigator.geolocation.getCurrentPosition(() => {}, () => {});')
        notify = ('document.body.addEventListener("click", () => '
                  'Notification.requestPermission());')
        camera = ('navigator.mediaDevices.getUserMedia({video: true, audio: true})'
                  '.catch(() => {});')
        popup = ('window.open("/index.html", "_blank", "width=400,height=300");')
        pages = {'/article.html': article_page(), '/link.html': link_page(),
                 '/index.html': index_page(), '/image.html': image_page(),
                 '/geo.html': prompt_page(geo, 'This page asks for your location.'),
                 '/notify.html': prompt_page(notify, 'Click to allow notifications.'),
                 '/camera.html': prompt_page(camera, 'This page asks for the camera.'),
                 '/popup.html': prompt_page(popup, 'This page tried to open a pop-up.'),
                 '/login.html': login_page(), '/saved.html': index_page(),
                 '/media.html': media_page()}
        files = {'/image.png': (png_bytes(), 'image/png'),
                 '/tone.wav': (wav_bytes(), 'audio/wav'),
                 '/doc.pdf': (pdf_bytes(), 'application/pdf')}

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):  # noqa: N802
                path = self.path.split('?', 1)[0]
                headers = {}
                if path in pages:
                    body, ctype = pages[path].encode('utf-8'), 'text/html; charset=utf-8'
                elif path in files:
                    body, ctype = files[path]
                elif path.startswith('/download/'):
                    body, ctype = b'Orbverse UI test download\r\n' * 2000, 'text/plain'
                    headers['Content-Disposition'] = 'attachment; filename="{}"'.format(
                        path.rsplit('/', 1)[1])
                else:
                    self.send_error(404)
                    return
                self.send_response(200)
                self.send_header('Content-Type', ctype)
                self.send_header('Content-Length', str(len(body)))
                self.send_header('Cache-Control', 'no-store')
                for k, v in headers.items():
                    self.send_header(k, v)
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *args):
                pass

        self._server = socketserver.ThreadingTCPServer(('127.0.0.1', 0), Handler)
        self._server.daemon_threads = True
        self.base = 'http://127.0.0.1:{}'.format(self._server.server_address[1])
        self.refused = 'http://127.0.0.1:{}/'.format(free_port())
        threading.Thread(target=self._server.serve_forever, daemon=True).start()

    def tokens(self):
        return {'{local}': self.base, '{refused}': self.refused}

    def close(self):
        self._server.shutdown()
        self._server.server_close()


# --- DevTools protocol (stdlib WebSocket client) -------------------------------

def ws_frame(payload, opcode=1, mask=None):
    """One client frame (FIN set, masked as RFC 6455 requires)."""
    if isinstance(payload, str):
        payload = payload.encode('utf-8')
    mask = mask if mask is not None else os.urandom(4)
    head = bytearray([0x80 | opcode])
    n = len(payload)
    if n < 126:
        head.append(0x80 | n)
    elif n < 65536:
        head.append(0x80 | 126)
        head += struct.pack('>H', n)
    else:
        head.append(0x80 | 127)
        head += struct.pack('>Q', n)
    head += mask
    return bytes(head) + bytes(b ^ mask[i % 4] for i, b in enumerate(payload))


def ws_parse(buf):
    """Parses complete frames from buf: ([(fin, opcode, payload)], rest)."""
    frames, pos = [], 0
    while True:
        if len(buf) - pos < 2:
            break
        b0, b1 = buf[pos], buf[pos + 1]
        n, hdr = b1 & 0x7f, 2
        if n == 126:
            if len(buf) - pos < 4:
                break
            n, hdr = struct.unpack('>H', buf[pos + 2:pos + 4])[0], 4
        elif n == 127:
            if len(buf) - pos < 10:
                break
            n, hdr = struct.unpack('>Q', buf[pos + 2:pos + 10])[0], 10
        mask = None
        if b1 & 0x80:
            mask = buf[pos + hdr:pos + hdr + 4]
            hdr += 4
        if len(buf) - pos < hdr + n:
            break
        data = bytes(buf[pos + hdr:pos + hdr + n])
        if mask:
            data = bytes(b ^ mask[i % 4] for i, b in enumerate(data))
        frames.append((bool(b0 & 0x80), b0 & 0x0f, data))
        pos += hdr + n
    return frames, bytes(buf[pos:])


class Cdp:
    """A DevTools WebSocket connection: call(method, params) -> result."""

    def __init__(self, ws_url, timeout=10):
        m = re.match(r'ws://([^/:]+):(\d+)(/.*)', ws_url)
        if not m:
            raise ValueError('bad DevTools URL ' + ws_url)
        self.sock = socket.create_connection((m.group(1), int(m.group(2))), timeout=timeout)
        key = base64.b64encode(os.urandom(16)).decode()
        self.sock.sendall(('GET {} HTTP/1.1\r\nHost: {}:{}\r\nUpgrade: websocket\r\n'
                           'Connection: Upgrade\r\nSec-WebSocket-Key: {}\r\n'
                           'Sec-WebSocket-Version: 13\r\n\r\n').format(
                               m.group(3), m.group(1), m.group(2), key).encode())
        resp = b''
        while b'\r\n\r\n' not in resp:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise ConnectionError('DevTools closed during the handshake')
            resp += chunk
        head, self.buf = resp.split(b'\r\n\r\n', 1)
        if b' 101 ' not in head.split(b'\r\n', 1)[0]:
            raise ConnectionError('DevTools handshake: ' + head.split(b'\r\n', 1)[0].decode())
        self.next_id = 0
        self.pending = []
        self.parts = b''

    def _messages(self):
        while True:
            frames, self.buf = ws_parse(self.buf)
            for fin, opcode, data in frames:
                if opcode == 9:  # ping
                    self.sock.sendall(ws_frame(data, opcode=10))
                elif opcode == 8:
                    raise ConnectionError('DevTools closed the connection')
                elif opcode in (0, 1, 2):
                    self.parts += data
                    if fin:
                        msg, self.parts = self.parts, b''
                        yield json.loads(msg.decode('utf-8'))
            chunk = self.sock.recv(1 << 16)
            if not chunk:
                raise ConnectionError('DevTools connection lost')
            self.buf += chunk

    def call(self, method, params=None, timeout=10):
        self.next_id += 1
        mid = self.next_id
        self.sock.settimeout(timeout)
        self.sock.sendall(ws_frame(json.dumps({'id': mid, 'method': method,
                                               'params': params or {}})))
        for msg in self._messages():
            if msg.get('id') == mid:
                if 'error' in msg:
                    raise RuntimeError('{}: {}'.format(method, msg['error'].get('message')))
                return msg.get('result', {})
        raise ConnectionError('no reply')  # pragma: no cover

    def evaluate(self, expression, timeout=10):
        res = self.call('Runtime.evaluate', {'expression': expression, 'returnByValue': True,
                                             'timeout': int(timeout * 1000)}, timeout + 2)
        if res.get('exceptionDetails'):
            raise RuntimeError('JS: {}'.format(res['exceptionDetails'].get('text', '')))
        return res.get('result', {}).get('value')

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


# A new document (no mark from DevTools.navigate) that finished loading.
READY_JS = "typeof window.__orbOld === 'undefined' && document.readyState === 'complete'"

# Targets that are never the tab itself (bubbles, extensions, DevTools).
NOT_TAB = ('devtools://', 'chrome-extension://', 'chrome-untrusted://', 'chrome://print')


def pick_tab(targets):
    """The browser tab among DevTools /json/list targets (not a .top-chrome
    bubble, extension or DevTools window); None if there is none."""
    for t in targets:
        url = t.get('url', '')
        if t.get('type') == 'page' and not url.startswith(NOT_TAB) and \
                '.top-chrome' not in url and t.get('webSocketDebuggerUrl'):
            return t
    return None


class DevTools:
    """DevTools of one browser profile (port from DevToolsActivePort)."""

    def __init__(self, profile, connect=Cdp, http_get=None):
        self.profile, self.connect = Path(profile), connect
        self.http_get = http_get or self._http_get
        self._port = None

    @staticmethod
    def _http_get(url, timeout=5):
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with opener.open(url, timeout=timeout) as r:
            return r.read().decode('utf-8')

    def port(self, timeout=15):
        if self._port:
            return self._port
        end = time.time() + timeout
        f = self.profile / 'DevToolsActivePort'
        while time.time() < end:
            try:
                line = f.read_text(encoding='utf-8').splitlines()[0].strip()
                if line.isdigit():
                    self._port = int(line)
                    return self._port
            except (OSError, IndexError):
                pass
            time.sleep(0.3)
        raise TimeoutError('no DevToolsActivePort')

    def targets(self):
        return json.loads(self.http_get('http://127.0.0.1:{}/json/list'.format(self.port())))

    def _with(self, target, fn):
        if target is None:
            raise RuntimeError('no DevTools target')
        conn = self.connect(target['webSocketDebuggerUrl'])
        try:
            return fn(conn)
        finally:
            conn.close()

    def navigate(self, url):
        """Marks the current document (wait_ready waits for one without the
        mark), then navigates the tab."""
        def go(conn):
            try:
                conn.evaluate('window.__orbOld = 1', 3)
            except Exception:  # pylint: disable=broad-except
                pass
            conn.call('Page.navigate', {'url': url})
        self._with(pick_tab(self.targets()), go)

    def evaluate_tab(self, expression, timeout=10):
        return self._with(pick_tab(self.targets()),
                          lambda c: c.evaluate(expression, timeout))

    def wait_ready(self, timeout=10):
        end = time.time() + timeout
        while time.time() < end:
            try:
                if self.evaluate_tab(READY_JS, 3) is True:
                    return True
            except Exception:  # pylint: disable=broad-except
                pass
            time.sleep(0.3)
        return False

    def scan(self, prefixes=(), tab=True):
        """SCAN_JS results of the tab and of every target whose URL starts with
        one of prefixes. Returns [info dicts]."""
        targets = self.targets()
        chosen = [pick_tab(targets)] if tab else []
        for t in targets:
            if t.get('webSocketDebuggerUrl') and any(
                    t.get('url', '').startswith(p) for p in prefixes) and t not in chosen:
                chosen.append(t)
        out = []
        for t in chosen:
            if t is None:
                continue
            value = self._with(t, lambda c: c.evaluate(SCAN_JS, 15))
            if value:
                out.append(json.loads(value))
        return out


def scan_result(infos, window_title='', uia=(), credits=False):
    """Leftover hits and style of one screenshot."""
    chunks = [('page', info.get('text', '')) for info in infos]
    chunks += [('page-title', info.get('title', '')) for info in infos]
    chunks.append(('window-title', window_title))
    if uia:
        chunks.append(('uia', '\n'.join(uia)))
    style = style_report(infos[0]) if infos else None
    return {'hits': find_hits(chunks, credits=credits), 'style': style,
            'window_title': window_title,
            '_text': '\n\n'.join('[{}]\n{}'.format(src, txt) for src, txt in chunks if txt)}


# --- Windows desktop ------------------------------------------------------------

class WindowsDesktop:
    """Input, windows and screen capture through ctypes (pywinauto optional)."""

    def __init__(self):
        import ctypes  # pylint: disable=import-outside-toplevel
        from ctypes import wintypes  # pylint: disable=import-outside-toplevel
        self.ct, self.wt = ctypes, wintypes
        self.user32 = ctypes.windll.user32
        try:
            ctypes.windll.shcore.SetProcessDpiAwareness(2)  # per-monitor: real pixels
        except Exception:  # pylint: disable=broad-except
            self.user32.SetProcessDPIAware()
        try:
            self.dwmapi = ctypes.windll.dwmapi
        except Exception:  # pylint: disable=broad-except
            self.dwmapi = None
        ulong_ptr = ctypes.c_size_t

        class KEYBDINPUT(ctypes.Structure):
            _fields_ = [('wVk', wintypes.WORD), ('wScan', wintypes.WORD),
                        ('dwFlags', wintypes.DWORD), ('time', wintypes.DWORD),
                        ('dwExtraInfo', ulong_ptr)]

        class MOUSEINPUT(ctypes.Structure):
            _fields_ = [('dx', wintypes.LONG), ('dy', wintypes.LONG),
                        ('mouseData', wintypes.DWORD), ('dwFlags', wintypes.DWORD),
                        ('time', wintypes.DWORD), ('dwExtraInfo', ulong_ptr)]

        class _U(ctypes.Union):
            _fields_ = [('ki', KEYBDINPUT), ('mi', MOUSEINPUT)]

        class INPUT(ctypes.Structure):
            _fields_ = [('type', wintypes.DWORD), ('u', _U)]

        self.KEYBDINPUT, self.INPUT = KEYBDINPUT, INPUT
        try:
            import pywinauto  # noqa: F401  pylint: disable=import-outside-toplevel,unused-import
            self.pywinauto = True
        except Exception:  # pylint: disable=broad-except
            self.pywinauto = False

    # screen
    def screen_size(self):
        return self.user32.GetSystemMetrics(0), self.user32.GetSystemMetrics(1)

    def screen_rect(self):
        w, h = self.screen_size()
        return (0, 0, w, h)

    def set_taskbar_visible(self, visible):
        hwnd = self.user32.FindWindowW('Shell_TrayWnd', None)
        if hwnd:
            self.user32.ShowWindow(hwnd, 5 if visible else 0)

    def set_apps_dark(self, dark):
        """Windows app colour mode (what --force-dark-mode-less Chromium follows)."""
        import winreg  # pylint: disable=import-outside-toplevel
        key = winreg.CreateKey(winreg.HKEY_CURRENT_USER,
                               r'Software\Microsoft\Windows\CurrentVersion\Themes\Personalize')
        try:
            old = winreg.QueryValueEx(key, 'AppsUseLightTheme')[0]
        except OSError:
            old = None
        winreg.SetValueEx(key, 'AppsUseLightTheme', 0, winreg.REG_DWORD, 0 if dark else 1)
        winreg.CloseKey(key)
        return old

    def restore_apps_theme(self, old):
        if old is None:
            return
        import winreg  # pylint: disable=import-outside-toplevel
        key = winreg.CreateKey(winreg.HKEY_CURRENT_USER,
                               r'Software\Microsoft\Windows\CurrentVersion\Themes\Personalize')
        winreg.SetValueEx(key, 'AppsUseLightTheme', 0, winreg.REG_DWORD, old)
        winreg.CloseKey(key)

    # windows
    def find_window(self, pid, timeout=30):
        """Largest visible Chrome_WidgetWin_1 top-level window of pid."""
        ct, wt = self.ct, self.wt
        end = time.time() + timeout
        proto = ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
        while time.time() < end:
            found = []

            def cb(hwnd, _):
                if not self.user32.IsWindowVisible(hwnd):
                    return True
                owner = wt.DWORD()
                self.user32.GetWindowThreadProcessId(hwnd, ct.byref(owner))
                if owner.value != pid:
                    return True
                cls = ct.create_unicode_buffer(64)
                self.user32.GetClassNameW(hwnd, cls, 64)
                if cls.value != 'Chrome_WidgetWin_1':
                    return True
                l, t, r, b = self.rect(hwnd)
                if (r - l) > 400 and (b - t) > 300:
                    found.append(((r - l) * (b - t), hwnd))
                return True
            self.user32.EnumWindows(proto(cb), 0)
            if found:
                return max(found)[1]
            time.sleep(0.5)
        raise TimeoutError('no browser window within {} s'.format(timeout))

    def title(self, hwnd):
        buf = self.ct.create_unicode_buffer(512)
        self.user32.GetWindowTextW(hwnd, buf, 512)
        return buf.value

    def rect(self, hwnd):
        r = self.wt.RECT()
        if self.dwmapi is not None:
            # DWMWA_EXTENDED_FRAME_BOUNDS: the visible frame, no invisible borders
            if self.dwmapi.DwmGetWindowAttribute(hwnd, 9, self.ct.byref(r),
                                                 self.ct.sizeof(r)) == 0:
                return r.left, r.top, r.right, r.bottom
        self.user32.GetWindowRect(hwnd, self.ct.byref(r))
        return r.left, r.top, r.right, r.bottom

    def focus(self, hwnd):
        if self.pywinauto:
            try:
                from pywinauto import Application  # pylint: disable=import-outside-toplevel
                Application(backend='win32').connect(handle=hwnd).window(handle=hwnd).set_focus()
            except Exception:  # pylint: disable=broad-except
                pass
        if self.user32.GetForegroundWindow() != hwnd:
            # Alt tap lifts the foreground lock for this process.
            self.user32.keybd_event(0x12, 0, 0, 0)
            self.user32.keybd_event(0x12, 0, 2, 0)
            self.user32.ShowWindow(hwnd, 9)
            self.user32.SetForegroundWindow(hwnd)
            self.user32.BringWindowToTop(hwnd)
        time.sleep(0.3)
        return self.user32.GetForegroundWindow() == hwnd

    # input
    def _send(self, inputs):
        arr = (self.INPUT * len(inputs))(*inputs)
        self.user32.SendInput(len(inputs), arr, self.ct.sizeof(self.INPUT))

    def _key(self, vk=0, scan=0, flags=0):
        inp = self.INPUT(type=1)
        inp.u.ki = self.KEYBDINPUT(wVk=vk, wScan=scan, dwFlags=flags, time=0, dwExtraInfo=0)
        return inp

    def key(self, chord):
        codes = parse_chord(chord)
        down = [self._key(vk=c, flags=1 if c in EXTENDED else 0) for c in codes]
        up = [self._key(vk=c, flags=(1 if c in EXTENDED else 0) | 2) for c in reversed(codes)]
        self._send(down)
        time.sleep(0.05)
        self._send(up)
        time.sleep(0.15)

    def type_text(self, text):
        for ch in text:  # KEYEVENTF_UNICODE: independent of the keyboard layout
            self._send([self._key(scan=ord(ch), flags=4), self._key(scan=ord(ch), flags=4 | 2)])
            time.sleep(0.04)

    def move(self, x, y):
        self.user32.SetCursorPos(int(x), int(y))

    def right_click(self, x, y):
        self.move(x, y)
        time.sleep(0.2)
        self.user32.mouse_event(0x0008, 0, 0, 0, 0)  # RIGHTDOWN
        self.user32.mouse_event(0x0010, 0, 0, 0, 0)  # RIGHTUP

    def left_click(self, x, y):
        self.move(x, y)
        time.sleep(0.2)
        self.user32.mouse_event(0x0002, 0, 0, 0, 0)  # LEFTDOWN
        self.user32.mouse_event(0x0004, 0, 0, 0, 0)  # LEFTUP

    def uia_rects(self, pid, control_type, name_re=None):
        """Screen rects of UIA elements of pid (all its windows, menus too)."""
        if not self.pywinauto:
            return []
        from pywinauto import Desktop  # pylint: disable=import-outside-toplevel
        rx = re.compile(name_re) if name_re else None
        rects = []
        for win in Desktop(backend='uia').windows(process=pid):
            for el in win.descendants(control_type=control_type):
                name = el.element_info.name or ''
                if rx and not rx.search(name):
                    continue
                r = el.rectangle()
                if r.width() > 0 and r.height() > 0:
                    rects.append((r.left, r.top, r.right, r.bottom))
        return rects

    def uia_names(self, pid, limit=4000, timeout=10):
        """Names of the UIA elements of pid's windows (menus, bubbles, the
        toolbar...) for the leftover scan."""
        if not self.pywinauto:
            return []
        from pywinauto import Desktop  # pylint: disable=import-outside-toplevel
        end = time.time() + timeout
        names = []
        for win in Desktop(backend='uia').windows(process=pid):
            names.append(win.window_text())
            for el in win.descendants():
                if len(names) >= limit or time.time() > end:
                    return names
                name = el.element_info.name or ''
                if name:
                    names.append(name)
        return names

    def grab(self, box, path):
        try:
            from PIL import ImageGrab  # pylint: disable=import-outside-toplevel
            ImageGrab.grab(bbox=box, all_screens=True).save(str(path))
            return
        except ImportError:
            pass
        import mss  # pylint: disable=import-outside-toplevel
        import mss.tools  # pylint: disable=import-outside-toplevel
        with mss.mss() as sct:
            l, t, r, b = box
            img = sct.grab({'left': l, 'top': t, 'width': r - l, 'height': b - t})
            mss.tools.to_png(img.rgb, img.size, output=str(path))


# --- running states and pages -----------------------------------------------------

class Session:
    """One running browser: process, profile, window, DevTools."""

    def __init__(self, proc, profile, hwnd, devtools):
        self.proc, self.profile, self.hwnd, self.devtools = proc, profile, hwnd, devtools

    def alive(self):
        poll = getattr(self.proc, 'poll', None)
        return poll is None or poll() is None


class StateRunner:
    """Launches the browser for a state or a batch of pages, drives it,
    captures and scans."""

    def __init__(self, desktop, exe, work, local, launch=subprocess.Popen, kill=None,
                 devtools_factory=None):
        self.d, self.exe, self.work = desktop, exe, Path(work)
        self.tokens = {'{local}': local} if isinstance(local, str) else dict(local)
        self.local = self.tokens['{local}']
        self.launch, self.kill = launch, kill or smoke_test.kill_tree
        self.devtools_factory = devtools_factory or DevTools

    # profile and process
    def _profile(self, theme, prefs=None):
        profile = Path(tempfile.mkdtemp(prefix='p-', dir=str(self.work)))
        downloads = profile / 'downloads'
        downloads.mkdir()
        (profile / 'Default').mkdir()
        (profile / 'Default' / 'Preferences').write_text(
            json.dumps(preferences(theme, downloads, prefs)), encoding='utf-8')
        (profile / 'Local State').write_text(json.dumps(local_state()), encoding='utf-8')
        return profile

    def open(self, state, theme, notes):
        profile = self._profile(theme, state.get('prefs'))
        proc = self.launch(browser_command(self.exe, profile, theme, state, self.tokens))
        try:
            hwnd = self.d.find_window(proc.pid)
            if not self.d.focus(hwnd):
                notes.append('window not in the foreground after focus')
        except Exception:
            self.close(Session(proc, profile, None, None))
            raise
        session = Session(proc, profile, hwnd, self.devtools_factory(profile))
        self.step(('park_mouse',), session, notes)  # no hover from the last state
        return session

    def close(self, session):
        try:
            self.kill(session.proc)
        finally:
            shutil.rmtree(session.profile, ignore_errors=True)

    def capture(self, session, path, capture='window'):
        if capture == 'screen' and hasattr(self.d, 'screen_rect'):
            box = self.d.screen_rect()
        else:
            box = self.d.rect(session.hwnd)
        self.d.grab(box, path)
        return box

    def uia_names(self, session, notes):
        if not hasattr(self.d, 'uia_names'):
            return []
        try:
            return self.d.uia_names(session.proc.pid)
        except Exception as e:  # pylint: disable=broad-except
            notes.append('UIA names: {}'.format(e))
            return []

    # one state
    def run(self, state, theme, path):
        """Returns (box, notes, scan)."""
        notes = []
        session = self.open(state, theme, notes)
        try:
            time.sleep(1.0)
            for step in state['steps']:
                self.step(step, session, notes)
            box = self.capture(session, path, state.get('capture', 'window'))
            infos = []
            if state.get('scan_targets'):
                try:
                    infos = session.devtools.scan(state['scan_targets'], tab=False)
                except Exception as e:  # pylint: disable=broad-except
                    notes.append('DevTools scan: {}'.format(e))
            scan = scan_result(infos, self.d.title(session.hwnd), self.uia_names(session, notes))
            return box, notes, scan
        finally:
            self.close(session)

    # a batch of pages in one browser
    def run_pages(self, pages, theme, paths, on_result, max_failed_launches=3):
        """Shoots pages[i] into paths[i]; calls on_result(page, box, notes,
        scan, error) for each. The browser is relaunched if it dies."""
        i, failed_launches = 0, 0
        base = {'name': 'pages', 'launch': ['about:blank']}
        while i < len(pages):
            notes = []
            try:
                session = self.open(base, theme, notes)
            except Exception as e:  # pylint: disable=broad-except
                failed_launches += 1
                on_result(pages[i], None, notes, None, 'launch: {}: {}'.format(
                    type(e).__name__, e))
                i += 1
                if failed_launches >= max_failed_launches:
                    for page in pages[i:]:
                        on_result(page, None, [], None, 'browser does not start')
                    return
                continue
            failed_launches = 0
            try:
                time.sleep(1.5)
                while i < len(pages):
                    page = pages[i]
                    if not session.alive():
                        break
                    try:
                        box, pnotes, scan = self.shoot_page(session, page, paths[i])
                        on_result(page, box, notes + pnotes, scan, None)
                    except Exception as e:  # pylint: disable=broad-except
                        traceback.print_exc()
                        on_result(page, None, notes, None,
                                  '{}: {}'.format(type(e).__name__, e)[:500])
                    notes = []
                    i += 1
            finally:
                self.close(session)

    def shoot_page(self, session, page, path):
        notes = []
        url = expand(page['url'], self.tokens)
        dt = session.devtools
        try:
            dt.navigate(url)
        except Exception as e:  # pylint: disable=broad-except
            notes.append('DevTools navigate: {}; address bar instead'.format(e))
            self.step(('nav', url), session, notes)
        if not dt.wait_ready(12):
            notes.append('page not complete after 12 s')
        time.sleep(page.get('wait', 1.5))
        self.step(('park_mouse',), session, notes)
        time.sleep(0.3)
        box = self.capture(session, path)
        infos = []
        try:
            infos = dt.scan(page.get('scan_targets', ()))
        except Exception as e:  # pylint: disable=broad-except
            notes.append('DevTools scan: {}'.format(e))
        scan = scan_result(infos, self.d.title(session.hwnd), credits=page.get('credits', False))
        return box, notes, scan

    # steps
    def _uia(self, session, control_type, name_re, notes):
        try:
            return self.d.uia_rects(session.proc.pid, control_type, name_re)
        except Exception as e:  # pylint: disable=broad-except
            notes.append('UIA {}: {}'.format(control_type, e))
            return []

    def _tab_point(self, session, index, notes):
        rects = self._uia(session, 'TabItem', None, notes)
        l, t, _, _ = self.d.rect(session.hwnd)
        if len(rects) > index:
            x0, y0, x1, y1 = sorted(rects)[index]
            return (x0 + x1) // 2, (y0 + y1) // 2
        notes.append('tab position guessed (no UIA tab items)')
        return l + 150 + 230 * index, t + 22

    def step(self, step, session, notes):
        kind, args = step[0], [expand(a, self.tokens) for a in step[1:]]
        hwnd = session.hwnd
        if kind == 'wait':
            time.sleep(args[0])
        elif kind == 'wait_title':
            text, timeout = args
            end = time.time() + timeout
            while text not in self.d.title(hwnd) and time.time() < end:
                time.sleep(0.4)
            if text not in self.d.title(hwnd):
                notes.append('title {!r} has no {!r}'.format(self.d.title(hwnd), text))
            time.sleep(0.8)
        elif kind == 'key':
            self.d.key(args[0])
        elif kind == 'type':
            self.d.type_text(args[0])
        elif kind == 'nav':
            self.d.key('ctrl+l')
            time.sleep(0.4)
            self.d.type_text(args[0])
            time.sleep(0.3)
            self.d.key('enter')
        elif kind == 'park_mouse':
            l, t, r, b = self.d.rect(hwnd)
            self.d.move(r - 40, b - 40)
        elif kind == 'hover_tab':
            x, y = self._tab_point(session, args[0], notes)
            self.d.move(x - 30, y)
            time.sleep(0.3)
            self.d.move(x, y)
        elif kind == 'rclick_tab':
            x, y = self._tab_point(session, args[0], notes)
            self.d.right_click(x, y)
        elif kind in ('rclick_content', 'click_content'):
            l, t, r, b = self.d.rect(hwnd)
            x, y = (l + r) // 2, t + (b - t) * 3 // 5
            if kind == 'rclick_content':
                self.d.right_click(x, y)
            else:
                self.d.left_click(x, y)
        elif kind == 'menu_item':
            name_re, fallback = args
            rects = self._uia(session, 'MenuItem', name_re, notes)
            if rects:
                x0, y0, x1, y1 = rects[0]
                self.d.move((x0 + x1) // 2, (y0 + y1) // 2)
                time.sleep(0.3)
                self.d.key('right')
            else:
                notes.append('menu row {} not found by UIA; keys {}'.format(name_re, fallback))
                for chord in chords(fallback):
                    self.d.key(chord)
        elif kind == 'menu_click':
            rects = self._uia(session, 'MenuItem', args[0], notes)
            if rects:
                x0, y0, x1, y1 = rects[0]
                self.d.move((x0 + x1) // 2, (y0 + y1) // 2)
                time.sleep(0.3)
                self.d.key('enter')
            else:
                notes.append('menu row {} not found by UIA'.format(args[0]))
        elif kind == 'click_uia':
            control_type, name_re, fallback = args
            rects = self._uia(session, control_type, name_re, notes)
            if rects:
                x0, y0, x1, y1 = rects[0]
                self.d.left_click((x0 + x1) // 2, (y0 + y1) // 2)
            else:
                notes.append('{} {} not found by UIA{}'.format(
                    control_type, name_re, '; keys ' + fallback if fallback else ''))
                for chord in chords(fallback):
                    self.d.key(chord)
        elif kind == 'js':
            try:
                value = session.devtools.evaluate_tab(DEEP_QUERY_JS + '\n' + args[0])
                if value is False:
                    notes.append('js step found nothing: {}'.format(args[0][:80]))
            except Exception as e:  # pylint: disable=broad-except
                notes.append('js step: {}'.format(e))
        else:
            raise ValueError('unknown step ' + kind)


def write_text(out, theme, name, scan_infos_text):
    folder = out / 'text' / theme
    folder.mkdir(parents=True, exist_ok=True)
    (folder / (name + '.txt')).write_text(scan_infos_text[:400000], encoding='utf-8')


def run_all(jobs, runner, out, before_theme=None, log=print, budget=None, clock=time.time):
    """Runs every job; a failure is recorded and the next one runs. Once the
    budget (seconds) is used up, the remaining items are 'skipped'.
    jobs: from plan_jobs."""
    results = []
    started = clock()
    current_theme = None

    def record(item, theme, box=None, notes=None, scan=None, error=None, seconds=0.0,
               path=None):
        entry = {'name': item['name'], 'title': item['title'], 'theme': theme,
                 'kind': item.get('kind', 'state')}
        if error is None and path is not None and path.is_file():
            entry.update(status='ok', file=path.name,
                         size='{}x{}'.format(box[2] - box[0], box[3] - box[1]),
                         notes=notes or [])
        elif error is None:
            entry.update(status='error', error='no PNG written', notes=notes or [])
        else:
            entry.update(status='error', error=error, notes=notes or [])
        if scan:
            text = scan.pop('_text', '')
            if text:
                try:
                    write_text(out, theme, item['name'], text)
                except OSError:
                    pass
            entry['scan'] = scan
            for h in scan.get('hits', []):
                log('[ui-shots] LEFTOVER {} {}: {} "{}" x{}: {}'.format(
                    theme, item['name'], h['source'], h['term'], h['count'],
                    h['examples'][0] if h['examples'] else ''))
        entry['seconds'] = round(seconds, 1)
        log('[ui-shots] {} {}: {}{}'.format(theme, item['name'], entry['status'],
                                            ' ({})'.format(entry['error'])
                                            if entry.get('error') else ''))
        results.append(entry)

    for job in jobs:
        kind, theme = job[0], job[1]
        if budget is not None and clock() - started > budget:
            for item in job_items(job):
                results.append({'name': item['name'], 'title': item['title'], 'theme': theme,
                                'kind': item.get('kind', 'state'), 'status': 'skipped',
                                'error': 'time budget used up', 'seconds': 0})
            continue
        (out / theme).mkdir(parents=True, exist_ok=True)
        if theme != current_theme:
            current_theme = theme
            if before_theme:
                try:
                    before_theme(theme)
                except Exception as e:  # pylint: disable=broad-except
                    log('[ui-shots] theme setup {} failed: {}'.format(theme, e))
        if kind == 'state':
            state = job[2]
            path = out / theme / shot_name(item_index(state), state)
            t0 = clock()
            try:
                box, notes, scan = runner.run(state, theme, path)
                record(state, theme, box, notes, scan, seconds=clock() - t0, path=path)
            except Exception as e:  # pylint: disable=broad-except
                traceback.print_exc()
                record(state, theme, error='{}: {}'.format(type(e).__name__, e)[:500],
                       seconds=clock() - t0)
            continue
        pages = job[2]
        paths = [out / theme / shot_name(item_index(p), p) for p in pages]
        by_name = {p['name']: path for p, path in zip(pages, paths)}
        t0 = [clock()]

        def on_result(page, box, notes, scan, error, theme=theme, by_name=by_name, t0=t0):
            record(page, theme, box, notes, scan, error, seconds=clock() - t0[0],
                   path=by_name[page['name']])
            t0[0] = clock()
        try:
            runner.run_pages(pages, theme, paths, on_result)
        except Exception as e:  # pylint: disable=broad-except
            traceback.print_exc()
            done = {(r['name'], r['theme']) for r in results}
            for page in pages:
                if (page['name'], theme) not in done:
                    record(page, theme, error='{}: {}'.format(type(e).__name__, e)[:500])
    return results


def write_outputs(out, results, meta):
    hits, styles = leftovers(results)
    (out / 'results.json').write_text(json.dumps({'meta': meta, 'results': results}, indent=2),
                                      encoding='utf-8')
    (out / 'leftovers.json').write_text(json.dumps({'leftovers': hits, 'styling': styles},
                                                   indent=2), encoding='utf-8')
    (out / 'index.html').write_text(contact_sheet(results, meta), encoding='utf-8')
    summary = summarize(results, meta)
    (out / 'summary.md').write_text(summary, encoding='utf-8')
    print(summary)
    step_summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if step_summary:
        with open(step_summary, 'a', encoding='utf-8') as f:
            f.write(summary)


def main(argv=None, desktop_factory=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--artifact-dir', help='downloaded orbverse-x64 artifact folder')
    parser.add_argument('--exe', help='chrome.exe (instead of --artifact-dir)')
    parser.add_argument('--out', default='ui-shots')
    parser.add_argument('--themes', default=','.join(THEMES), help='dark,light')
    parser.add_argument('--only', default='', help='comma separated state/page names')
    parser.add_argument('--budget-min', type=float, default=BUDGET_MIN,
                        help='skip what is left after this many minutes (0: no limit)')
    args = parser.parse_args(argv)

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='orbshots-'))
    meta = {'exe': args.exe or '', 'window': '{}x{}'.format(WIDTH, HEIGHT)}
    results = []
    server = desktop = None
    old_theme = None
    try:
        themes = [t.strip() for t in args.themes.split(',') if t.strip()]
        bad = [t for t in themes if t not in THEMES]
        if bad:
            raise ValueError('unknown theme(s): ' + ', '.join(bad))
        items = select_items(args.only)
        exe = args.exe
        if not exe:
            exe, _ = smoke_test.unpack(args.artifact_dir, work)
        meta['exe'] = str(exe)
        if desktop_factory is None and os.name != 'nt':
            raise RuntimeError('ui_shots.py needs Windows (real window capture)')
        desktop = (desktop_factory or WindowsDesktop)()
        size = desktop.screen_size()
        meta['screen'] = '{}x{}'.format(*size)
        meta['pywinauto'] = getattr(desktop, 'pywinauto', False)
        if size[0] < WIDTH or size[1] < HEIGHT:
            meta['warning'] = 'screen smaller than {}x{}: shots are clipped'.format(WIDTH, HEIGHT)
        desktop.set_taskbar_visible(False)
        server = PageServer()
        runner = StateRunner(desktop, exe, work, server.tokens())

        def before_theme(theme):
            nonlocal old_theme
            prev = desktop.set_apps_dark(theme == 'dark')
            if old_theme is None:
                old_theme = prev
            time.sleep(1)
        jobs = plan_jobs(items, themes)
        meta['planned'] = sum(len(job_items(j)) for j in jobs)
        results = run_all(jobs, runner, out, before_theme,
                          budget=args.budget_min * 60 if args.budget_min > 0 else None)
    except Exception as e:  # pylint: disable=broad-except
        traceback.print_exc()
        meta['setup_error'] = '{}: {}'.format(type(e).__name__, e)[:500]
    finally:
        if server:
            server.close()
        if desktop:
            for undo in (lambda: desktop.set_taskbar_visible(True),
                         lambda: desktop.restore_apps_theme(old_theme)):
                try:
                    undo()
                except Exception:  # pylint: disable=broad-except
                    pass
        shutil.rmtree(work, ignore_errors=True)
    write_outputs(out, results, meta)
    return 0


if __name__ == '__main__':
    sys.exit(main())
