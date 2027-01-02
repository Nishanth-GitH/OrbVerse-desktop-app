#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of scripts/ui_shots.py, scripts/shots_to_log.py and the
ui-shots job of build-x64.yml.

The real browser and desktop only exist on the Windows runner; here a fake
desktop records the input and writes placeholder PNGs, a fake process stands
in for chrome.exe and a fake DevTools for the protocol, so the state and
page lists, the step runner, the batches, error isolation, the time budget,
the Chromium leftover scan and the outputs are exercised. The WebSocket
client is tested against a small local server.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import contextlib
import io
import json
import os
import shutil
import socket
import struct
import sys
import tempfile
import threading
import unittest
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import gen_workflow  # pylint: disable=wrong-import-position
import shots_to_log  # pylint: disable=wrong-import-position
import test_smoke_test  # pylint: disable=wrong-import-position
import ui_shots  # pylint: disable=wrong-import-position
sys.path.pop(0)

BUILD = ROOT / '.github' / 'workflows' / 'build-x64.yml'

# Native surfaces and interactive states the UI review asked for
# (docs/TESTING.md section 4).
REQUIRED_STATES = (
    'new-tab', 'new-tab-picture', 'ntp-plus-menu', 'ntp-mode-image', 'ntp-mode-file',
    'ntp-mode-create-image', 'ntp-mode-canvas', 'omnibox-focused', 'omnibox-typing',
    'site-loaded', 'app-menu', 'app-menu-more', 'app-menu-bookmarks', 'page-context-menu',
    'link-context-menu', 'image-context-menu', 'tab-context-menu', 'tab-group-editor',
    'tab-hover', 'find-bar', 'bookmark-bubble', 'zoom-bubble', 'page-info', 'downloads-bubble',
    'profile-menu', 'extensions-menu', 'media-panel', 'permission-location',
    'permission-notifications', 'popup-blocked', 'password-save', 'command-bar', 'split-view',
    'vertical-tabs', 'reading-mode', 'screenshot-bar', 'tab-search', 'reading-list',
    'print-preview', 'task-manager', 'welcome-first-run')
# User-facing chrome:// pages, error pages, interstitials and the PDF viewer.
REQUIRED_PAGES = (
    'settings', 'settings-appearance', 'settings-privacy', 'settings-search-password', 'about',
    'credits', 'version', 'history', 'downloads', 'bookmarks', 'extensions', 'passwords',
    'flags', 'management', 'sandbox', 'newtab', 'welcome-import', 'welcome-look',
    'welcome-privacy', 'welcome-default', 'welcome-done', 'adblock', 'adblock-internals',
    'workspaces', 'profiles', 'speed-report', 'dino', 'error-dns', 'error-refused',
    'interstitial-ssl', 'pdf-viewer', 'chrome-urls')
# chrome://chrome-urls of 159 on Windows (chrome/common/webui_url_constants.cc
# ChromeURLHosts with the hosts of webui_url_constants.h).
CHROME_URLS_159 = (
    'about', 'accessibility', 'actor-internals', 'app-service-internals', 'autofill-internals',
    'bluetooth-internals', 'chrome-urls', 'components', 'commerce-internals',
    'connectors-internals', 'contextual-cueing-internals', 'crashes', 'credits',
    'critical-actions-internals', 'cross-device-signin-qr-bubble', 'device-log',
    'download-internals', 'family-link-user-internals', 'flags', 'gcm-internals', 'history',
    'history-clusters-internals', 'interstitials', 'iwa-dev', 'local-state', 'management',
    'media-engagement', 'metrics-internals', 'net-export', 'net-internals', 'newtab',
    'omnibox-internals', 'on-device-internals', 'optimization-guide-internals',
    'password-manager-internals', 'password-manager', 'policy', 'predictors', 'prefs-internals',
    'profile-internals', 'quota-internals', 'webui-toolbar.top-chrome', 'signin-internals',
    'site-engagement', 'skills', 'subresource-filter-internals', 'suggest-internals',
    'ntp-tiles-internals', 'safe-browsing', 'sync-internals', 'tab-search.top-chrome',
    'tabs-from-other-devices.top-chrome', 'terms', 'translate-internals', 'updater',
    'usb-internals', 'user-actions', 'version', 'web-app-internals', 'blob-internals', 'dino',
    'gpu', 'histograms', 'indexeddb-internals', 'media-internals', 'network-errors',
    'process-internals', 'serviceworker-internals', 'tracing', 'ukm', 'webrtc-internals', 'apps',
    'bookmarks', 'downloads', 'help', 'inspect', 'new-tab-page', 'new-tab-page-third-party',
    'settings', 'system', 'whats-new', 'discards', 'app-settings', 'sandbox', 'conflicts',
    'extensions', 'extensions-internals', 'print', 'webrtc-logs', 'webnn-internals',
    'organizer-panel.top-chrome', 'webui-browser')
# Hosts not shot as a page, and why.
NOT_A_PAGE = {
    'about': 'is chrome-urls',
    'help': 'is Settings > About (page "about")',
    'cross-device-signin-qr-bubble': 'bubble content, not a page',
    'webui-toolbar.top-chrome': 'top-chrome bubble',
    'tabs-from-other-devices.top-chrome': 'top-chrome side panel',
    'organizer-panel.top-chrome': 'top-chrome side panel',
    'tab-search.top-chrome': 'state tab-search',
    'print': 'state print-preview',
    'app-settings': 'needs an installed app id',
    'new-tab-page': 'Google NTP, replaced by the Orbverse new tab page (state new-tab)',
    'new-tab-page-third-party': 'state new-tab',
}


@contextlib.contextmanager
def quiet():
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        yield


class FakeProc:
    pid = 4242

    def __init__(self, dead=False):
        self.dead = dead

    def poll(self):
        return 1 if self.dead else None


PAGE_INFO = {'url': 'chrome://settings/', 'title': 'Settings',
             'text': 'About Orbverse\nMade with Chromium inside',
             'bodyFont': '"Geist", "Segoe UI Variable Text", sans-serif',
             'fonts': {'"Geist", sans-serif': 10}, 'colours': {'rgb(23, 23, 23)': 30},
             'vars': {}}


class FakeDevTools:
    """Stands in for ui_shots.DevTools (one per profile)."""

    instances = []

    def __init__(self, profile, info=None, fail_navigate=False):
        self.profile = profile
        self.navigated, self.evaluated = [], []
        self.info = info if info is not None else dict(PAGE_INFO)
        self.fail_navigate = fail_navigate
        FakeDevTools.instances.append(self)

    def navigate(self, url):
        if self.fail_navigate:
            raise ConnectionError('no DevTools')
        self.navigated.append(url)

    def wait_ready(self, timeout=10):
        return True

    def evaluate_tab(self, expression, timeout=10):
        self.evaluated.append(expression)
        return True

    def scan(self, prefixes=(), tab=True):
        return [dict(self.info, scanned=list(prefixes), tab=tab)]


class FakeDesktop:
    """Records every call; grab writes a tiny PNG unless told to fail."""

    pywinauto = False

    def __init__(self, fail_grab=(), tabs=None, menu=None, buttons=None, uia=None):
        self.calls, self.fail_grab = [], set(fail_grab)
        self.tabs, self.menu, self.buttons = tabs or [], menu or [], buttons or []
        self.uia = uia or []

    def screen_size(self):
        return (1920, 1080)

    def screen_rect(self):
        return (0, 0, 1920, 1080)

    def set_taskbar_visible(self, visible):
        self.calls.append(('taskbar', visible))

    def set_apps_dark(self, dark):
        self.calls.append(('apps_dark', dark))
        return 1

    def restore_apps_theme(self, old):
        self.calls.append(('restore_theme', old))

    def find_window(self, pid, timeout=30):
        return 77

    def focus(self, hwnd):
        return True

    def title(self, hwnd):
        return ' '.join(('Example Domain - Orbverse', ui_shots.ARTICLE_TITLE,
                         ui_shots.LINK_TITLE, ui_shots.INDEX_TITLE, ui_shots.IMAGE_TITLE,
                         ui_shots.LOGIN_TITLE, ui_shots.PROMPT_TITLE, ui_shots.MEDIA_TITLE))

    def rect(self, hwnd):
        return (0, 0, 1920, 1080)

    def key(self, chord):
        ui_shots.parse_chord(chord)
        self.calls.append(('key', chord))

    def type_text(self, text):
        self.calls.append(('type', text))

    def move(self, x, y):
        self.calls.append(('move', x, y))

    def right_click(self, x, y):
        self.calls.append(('rclick', x, y))

    def left_click(self, x, y):
        self.calls.append(('click', x, y))

    def uia_rects(self, pid, control_type, name_re=None):
        return {'TabItem': self.tabs, 'MenuItem': self.menu,
                'Button': self.buttons}.get(control_type, [])

    def uia_names(self, pid, limit=4000, timeout=10):
        return list(self.uia)

    def grab(self, box, path):
        if Path(path).stem.split('-', 1)[-1] in self.fail_grab:
            raise OSError('screen grab failed')
        Path(path).write_bytes(b'\x89PNG fake')


def by_name():
    return {s['name']: s for s in ui_shots.ITEMS}


class StatesTest(unittest.TestCase):

    def test_names_unique_and_required_items_there(self):
        names = [s['name'] for s in ui_shots.ITEMS]
        self.assertEqual(len(names), len(set(names)))
        for name in REQUIRED_STATES:
            self.assertEqual(by_name()[name]['kind'], 'state', name)
        for name in REQUIRED_PAGES:
            self.assertEqual(by_name()[name]['kind'], 'page', name)
        for s in ui_shots.ITEMS:
            self.assertRegex(s['name'], r'^[a-z0-9-]+$')
            self.assertTrue(s['title'])
            self.assertTrue(set(s['themes']) <= set(ui_shots.THEMES), s['name'])

    def test_steps_are_well_formed(self):
        for s in ui_shots.STATES:
            for step in s['steps']:
                self.assertIn(step[0], ui_shots.STEP_KINDS, (s['name'], step))
                self.assertEqual(len(step) - 1, ui_shots.STEP_KINDS[step[0]], (s['name'], step))
                if step[0] == 'key':
                    ui_shots.parse_chord(step[1])
                if step[0] in ('menu_item', 'click_uia'):
                    for chord in ui_shots.chords(step[-1]):
                        ui_shots.parse_chord(chord)
            self.assertIn(s.get('capture', 'window'), ('window', 'screen'))

    def test_themes_webui_both_native_dark(self):
        b = by_name()
        for name in ('new-tab', 'new-tab-picture', 'ntp-plus-menu', 'tab-search',
                     'print-preview', 'reading-list', 'welcome-first-run'):
            self.assertEqual(b[name]['themes'], ('dark', 'light'), name)
        for name in ('app-menu', 'find-bar', 'page-info', 'task-manager', 'omnibox-typing'):
            self.assertEqual(b[name]['themes'], ('dark',), name)
        for p in ui_shots.PAGES:
            self.assertEqual(p['themes'], ('dark', 'light'), p['name'])

    def test_states_use_the_documented_shortcuts(self):
        keys = {s['name']: [st[1] for st in s['steps'] if st[0] == 'key']
                for s in ui_shots.STATES}
        self.assertIn('ctrl+f', keys['find-bar'])
        self.assertIn('ctrl+k', keys['command-bar'])
        self.assertIn('alt+shift+n', keys['split-view'])
        self.assertIn('f9', keys['reading-mode'])
        self.assertIn('ctrl+shift+s', keys['screenshot-bar'])
        self.assertIn('alt+f', keys['app-menu'])
        self.assertIn('ctrl+d', keys['bookmark-bubble'])
        self.assertIn('ctrl+equals', keys['zoom-bubble'])
        self.assertIn('ctrl+shift+a', keys['tab-search'])
        self.assertIn('ctrl+p', keys['print-preview'])
        self.assertIn('shift+esc', keys['task-manager'])
        b = by_name()
        self.assertIn(('type', 'hello'), b['omnibox-typing']['steps'])
        self.assertEqual(b['site-loaded']['launch'], ['https://example.com/'])
        self.assertTrue(b['welcome-first-run'].get('first_run'))
        self.assertEqual([s for s in ui_shots.STATES if s.get('first_run')],
                         [b['welcome-first-run']])
        self.assertEqual(len(b['tab-hover']['launch']), 2)
        self.assertEqual(b['new-tab-picture']['prefs']['orbverse']['ntp']['background'],
                         'winter')
        self.assertEqual(b['task-manager']['capture'], 'screen')
        self.assertIn(('menu_click', '(?i)tabs on the side'), b['vertical-tabs']['steps'])
        self.assertIn('--use-fake-device-for-media-stream', b['permission-camera']['args'])

    def test_ntp_plus_modes_click_each_menu_row(self):
        b = by_name()
        for i, name in enumerate(('ntp-mode-image', 'ntp-mode-file', 'ntp-mode-create-image',
                                  'ntp-mode-canvas')):
            js = [st[1] for st in b[name]['steps'] if st[0] == 'js']
            self.assertEqual(js, [ui_shots.NTP_PLUS, ui_shots.ntp_mode(i)])
            self.assertIn('items[{}].click()'.format(i), js[1])
        self.assertIn('aria-haspopup', ui_shots.NTP_PLUS)

    def test_select_items(self):
        self.assertEqual(len(ui_shots.select_items('')), len(ui_shots.ITEMS))
        picked = ui_shots.select_items('find-bar, new-tab, version')
        self.assertEqual([s['name'] for s in picked], ['new-tab', 'find-bar', 'version'])
        with self.assertRaises(ValueError):
            ui_shots.select_items('nope')


class PagesTest(unittest.TestCase):

    def test_page_urls(self):
        for p in ui_shots.PAGES:
            self.assertRegex(p['url'], r'^(chrome://|\{local\}/|\{refused\}$|http://[a-z.-]+'
                                       r'\.invalid/$)', p['name'])
            self.assertIn(p['group'], ('user', 'internal'))
            self.assertGreater(p['wait'], 0)
        self.assertEqual([p['name'] for p in ui_shots.PAGES if p.get('credits')], ['credits'])

    def test_every_chrome_url_of_159_is_covered(self):
        hosts = {p['url'][len('chrome://'):].split('/')[0].split('?')[0]
                 for p in ui_shots.PAGES if p['url'].startswith('chrome://')}
        missing = [h for h in CHROME_URLS_159 if h not in hosts and h not in NOT_A_PAGE]
        self.assertEqual(missing, [])
        for host in NOT_A_PAGE:
            self.assertIn(host, CHROME_URLS_159)

    def test_settings_sections(self):
        urls = {p['url'] for p in ui_shots.PAGES}
        for section in ('appearance', 'privacy', 'search', 'autofill', 'downloads', 'system',
                        'reset', 'languages', 'accessibility', 'performance', 'newtab',
                        'content/notifications'):
            self.assertIn('chrome://settings/' + section, urls)
        self.assertIn('chrome://settings/help', urls)


class PlanTest(unittest.TestCase):

    def test_order_user_pages_states_internal(self):
        jobs = ui_shots.plan_jobs(ui_shots.select_items(''), ['dark', 'light'])
        kinds = [(j[0], j[1], j[2][0]['group'] if j[0] == 'pages' else '') for j in jobs]
        first_state = next(i for i, k in enumerate(kinds) if k[0] == 'state')
        last_state = max(i for i, k in enumerate(kinds) if k[0] == 'state')
        self.assertTrue(all(k == ('pages', k[1], 'user') for k in kinds[:first_state]))
        self.assertTrue(all(k[2] == 'internal' for k in kinds[last_state + 1:]))
        self.assertTrue(all(len(j[2]) <= ui_shots.BATCH for j in jobs if j[0] == 'pages'))
        # dark states before light ones; light only for both-theme states
        states = [(j[1], j[2]['name']) for j in jobs if j[0] == 'state']
        self.assertEqual(states[0][0], 'dark')
        self.assertNotIn(('light', 'app-menu'), states)
        self.assertIn(('light', 'new-tab'), states)
        total = sum(len(ui_shots.job_items(j)) for j in jobs)
        self.assertEqual(total, sum(len(s['themes']) for s in ui_shots.ITEMS))

    def test_one_theme(self):
        jobs = ui_shots.plan_jobs(ui_shots.select_items('app-menu,version'), ['light'])
        self.assertEqual([(j[0], j[1]) for j in jobs], [('pages', 'light')])


class ScanTest(unittest.TestCase):

    def test_find_hits_terms_and_case(self):
        hits = ui_shots.find_hits([('page', 'About CHROMIUM.\nUse Google  Chrome now'),
                                   ('window-title', 'Settings - Orbverse')])
        self.assertEqual([(h['term'], h['source'], h['count']) for h in hits],
                         [('chromium', 'page', 1), ('google chrome', 'page', 1)])
        self.assertIn('About CHROMIUM.', hits[0]['examples'][0])
        self.assertEqual(ui_shots.find_hits([('page', 'Chrome Web Store, chrome://flags')]), [])
        self.assertEqual(ui_shots.find_hits([('page', '')]), [])

    def test_credits_body_exempt_from_chromium_only(self):
        chunks = [('page', 'The Chromium Authors. Google Chrome'), ('page-title', 'Chromium')]
        hits = ui_shots.find_hits(chunks, credits=True)
        self.assertEqual([(h['term'], h['source']) for h in hits],
                         [('google chrome', 'page'), ('chromium', 'page-title')])

    def test_examples_are_limited_and_unique(self):
        hits = ui_shots.find_hits([('uia', 'About Chromium\n' * 10 + 'Chromium x')],
                                  examples=2, context=10)
        self.assertEqual(hits[0]['count'], 11)
        self.assertEqual(len(hits[0]['examples']), 2)

    def test_parse_colour(self):
        self.assertEqual(ui_shots.parse_colour('rgb(26, 115, 232)'), (26, 115, 232, 1.0))
        self.assertEqual(ui_shots.parse_colour('rgba(1, 2, 3, 0.5)'), (1, 2, 3, 0.5))
        self.assertEqual(ui_shots.parse_colour('rgb(1 2 3 / 50%)'), (1, 2, 3, 0.5))
        self.assertEqual(ui_shots.parse_colour('color(srgb 1 0 0.5)'), (255, 0, 128, 1.0))
        self.assertEqual(ui_shots.parse_colour('#1A73E8'), (26, 115, 232, 1.0))
        self.assertIsNone(ui_shots.parse_colour('oklch(0.5 0.1 200)'))

    def test_google_blue_and_saturation(self):
        self.assertTrue(ui_shots.is_google_blue((26, 115, 232, 1)))
        self.assertTrue(ui_shots.is_google_blue((138, 180, 247, 1)))  # within 6
        self.assertFalse(ui_shots.is_google_blue((242, 242, 242, 1)))
        self.assertFalse(ui_shots.is_saturated((160, 160, 160, 1)))
        self.assertFalse(ui_shots.is_saturated((26, 115, 232, 0.1)))
        self.assertTrue(ui_shots.is_saturated((245, 165, 36, 1)))

    def test_style_report(self):
        orb = ui_shots.style_report(PAGE_INFO)
        self.assertTrue(orb['font_ok'])
        self.assertEqual(orb['accent'], '')
        self.assertEqual(ui_shots.style_flags(orb), [])
        info = {'bodyFont': 'Roboto, sans-serif', 'fonts': {'Roboto': 3},
                'colours': {'rgb(26, 115, 232)': 9, 'rgb(245, 165, 36)': 2,
                            'rgb(32, 33, 36)': 40}, 'vars': {'--cr-primary-color': '#1a73e8'}}
        bad = ui_shots.style_report(info)
        self.assertFalse(bad['font_ok'])
        self.assertEqual(bad['accent'], '#1a73e8')
        self.assertEqual(bad['google_blue'], ['#1a73e8'])
        flags = ui_shots.style_flags(bad)
        self.assertTrue(flags[0].startswith('font Roboto'))
        self.assertEqual(flags[1], 'Google blue #1a73e8')
        self.assertEqual(ui_shots.style_flags(None), [])

    def test_scan_result_sources(self):
        res = ui_shots.scan_result([PAGE_INFO], 'Chromium - Settings', ['About Chromium'])
        self.assertEqual(sorted((h['source'], h['term']) for h in res['hits']),
                         [('page', 'chromium'), ('uia', 'chromium'),
                          ('window-title', 'chromium')])
        self.assertIn('[uia]', res['_text'])
        self.assertIsNone(ui_shots.scan_result([], '')['style'])

    def test_scan_js_is_one_expression(self):
        js = ui_shots.SCAN_JS
        self.assertIn('shadowRoot', js)
        self.assertIn('"--cr-primary-color"', js)
        self.assertNotIn('%VARS%', js)
        self.assertTrue(js.strip().startswith('(() =>') and js.strip().endswith('})()'))


def result(name, theme, hits=(), style=None, status='ok'):
    return {'name': name, 'title': name, 'theme': theme, 'status': status,
            'file': '001-{}.png'.format(name), 'size': '1920x1080',
            'scan': {'hits': list(hits), 'style': style}}


class OutputTest(unittest.TestCase):
    HIT = {'term': 'chromium', 'source': 'page', 'count': 2, 'examples': ['About Chromium']}
    BLUE = {'font': 'Roboto', 'top_font': 'Roboto', 'font_ok': False, 'accent': '#1a73e8',
            'google_blue': ['#1a73e8'], 'vars': {}}

    def test_leftovers_merge_themes(self):
        results = [result('flags', 'dark', [self.HIT]), result('flags', 'light', [self.HIT]),
                   result('version', 'dark', style=self.BLUE)]
        hits, styles = ui_shots.leftovers(results)
        self.assertEqual(len(hits), 1)
        self.assertEqual(hits[0]['themes'], ['dark', 'light'])
        self.assertEqual(styles[0]['name'], 'version')

    def test_contact_sheet_and_summary(self):
        results = [
            {'name': 'new-tab', 'title': 'New <tab>', 'theme': 'dark', 'status': 'ok',
             'file': '001-new-tab.png', 'size': '1920x1080', 'notes': ['n1'],
             'scan': {'hits': [self.HIT], 'style': self.BLUE}},
            {'name': 'find-bar', 'title': 'Find', 'theme': 'light', 'status': 'error',
             'error': 'TimeoutError: <boom> | x'},
            {'name': 'gpu', 'title': 'gpu', 'theme': 'light', 'status': 'skipped',
             'error': 'time budget used up'},
        ]
        sheet = ui_shots.contact_sheet(results, {'screen': '1920x1080'})
        self.assertIn('src="dark/001-new-tab.png"', sheet)
        self.assertIn('New &lt;tab&gt;', sheet)
        self.assertIn('&lt;boom&gt;', sheet)
        self.assertIn('page &quot;chromium&quot; x2', sheet)
        self.assertLess(sheet.index('<h2>dark</h2>'), sheet.index('<h2>light</h2>'))
        summary = ui_shots.summarize(results, {'screen': '1920x1080'})
        self.assertIn('1 of 3 screenshots taken', summary)
        self.assertIn('1 skipped by the time budget', summary)
        self.assertIn('| find-bar | light | TimeoutError: <boom> \\| x |', summary)
        self.assertNotIn('| gpu |', summary)
        self.assertIn('### Chromium leftovers', summary)
        self.assertIn('| new-tab | page | chromium | 2 | dark | About Chromium |', summary)
        self.assertIn('| new-tab | dark | font Roboto; Google blue #1a73e8 | #1a73e8 |', summary)
        clean = ui_shots.summarize([result('x', 'dark')], {})
        self.assertIn('None found.', clean)

    def test_shots_to_log_leftover_lines(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            results = [result('flags', 'dark', [self.HIT], style=self.BLUE)]
            with quiet():
                ui_shots.write_outputs(out, results, {})
            lines = shots_to_log.leftover_lines(out / 'leftovers.json')
            self.assertEqual(lines[0],
                             'ORBSHOT-TEXT leftover flags page "chromium" x2 [dark]: '
                             'About Chromium')
            self.assertTrue(lines[1].startswith('ORBSHOT-TEXT styling flags [dark]: font'))
            self.assertEqual(shots_to_log.leftover_lines(out / 'nope.json'), [])
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf):
                shots_to_log.main(['x', str(out)])
            self.assertIn('ORBSHOT-TEXT leftovers.json', buf.getvalue())
            self.assertIn('ORBSHOT-TEXT leftover flags', buf.getvalue())

    def test_shots_to_log_image_lines_decode(self):
        jpeg = bytes(range(256)) * 9
        lines = shots_to_log.image_lines('dark/001-new-tab.png', jpeg)
        self.assertTrue(lines[0].startswith('ORBSHOT-INFO dark/001-new-tab.png bytes=2304 '))
        self.assertEqual(lines[1], 'ORBSHOT-BEGIN dark/001-new-tab.png')
        self.assertEqual(lines[-1], 'ORBSHOT-END dark/001-new-tab.png')
        body = lines[2:-1]
        self.assertTrue(all(len(b) == shots_to_log.LINE_WIDTH for b in body[:-1]))
        self.assertTrue(all(b.isascii() for b in lines))
        # As GitHub's raw log download stores it: timestamps on every line
        # and a byte order mark where a stored log block starts.
        log = ['\ufeff2027-01-02T03:31:40.9734258Z ' + line if i == 3 else
               '2027-01-02T03:31:40.9734258Z ' + line for i, line in enumerate(lines)]
        self.assertEqual(shots_to_log.decode_log('\n'.join(log)),
                         [('dark/001-new-tab.png', jpeg, '')])
        # A lost character is reported, not written as a broken picture.
        broken = list(lines)
        broken[3] = broken[3][:-4]
        [(name, data, problem)] = shots_to_log.decode_log('\n'.join(broken))
        self.assertIsNone(data)
        self.assertTrue(problem)
        # Old logs (no INFO line) still decode.
        self.assertEqual(shots_to_log.decode_log('\n'.join(lines[1:])),
                         [('dark/001-new-tab.png', jpeg, '')])


class HelperTest(unittest.TestCase):

    def test_parse_chord(self):
        self.assertEqual(ui_shots.parse_chord('ctrl+shift+s'), [0x11, 0x10, ord('S')])
        self.assertEqual(ui_shots.parse_chord('alt+f'), [0x12, ord('F')])
        self.assertEqual(ui_shots.parse_chord('F9'), [0x78])
        self.assertEqual(ui_shots.parse_chord('up'), [0x26])
        self.assertEqual(ui_shots.parse_chord('ctrl+equals'), [0x11, 0xBB])
        self.assertIn(0x26, ui_shots.EXTENDED)
        for bad in ('', 'ctrl+', 'ctrl+foo', 'a+ctrl', 'f13'):
            with self.assertRaises(ValueError, msg=bad):
                ui_shots.parse_chord(bad)
        self.assertEqual(ui_shots.chords(''), [])
        self.assertEqual(ui_shots.chords('ctrl+l, shift+tab'), ['ctrl+l', 'shift+tab'])

    def test_expand(self):
        tokens = {'{local}': 'http://127.0.0.1:1', '{refused}': 'http://127.0.0.1:2/'}
        self.assertEqual(ui_shots.expand('{local}/a', tokens), 'http://127.0.0.1:1/a')
        self.assertEqual(ui_shots.expand('{refused}', tokens), 'http://127.0.0.1:2/')
        self.assertEqual(ui_shots.expand('{local}/a', 'L'), 'L/a')
        self.assertEqual(ui_shots.expand(3, tokens), 3)

    def test_browser_command(self):
        state = {'name': 'x', 'launch': ['{local}/a.html', 'chrome://settings/'],
                 'args': ['--autoplay-policy=no-user-gesture-required']}
        cmd = ui_shots.browser_command('chrome.exe', 'P', 'dark', state, 'http://127.0.0.1:1')
        self.assertEqual(cmd[0], 'chrome.exe')
        self.assertIn('--user-data-dir=P', cmd)
        self.assertIn('--no-first-run', cmd)
        self.assertIn('--force-dark-mode', cmd)
        self.assertIn('--window-size=1920,1080', cmd)
        self.assertIn('--window-position=0,0', cmd)
        self.assertIn('--remote-debugging-port=0', cmd)
        self.assertIn('--autoplay-policy=no-user-gesture-required', cmd)
        self.assertEqual(cmd[-2:], ['http://127.0.0.1:1/a.html', 'chrome://settings/'])
        self.assertNotIn('--headless', ' '.join(cmd))  # real window
        self.assertNotIn('--enable-automation', cmd)  # no automation infobar
        for bad in ui_shots.smoke_test.FORBIDDEN_SWITCHES:
            self.assertFalse(any(c.startswith(bad) for c in cmd))
        light = ui_shots.browser_command('c', 'P', 'light', dict(state, first_run=True), 'L',
                                         devtools=False)
        self.assertNotIn('--force-dark-mode', light)
        self.assertNotIn('--no-first-run', light)
        self.assertNotIn('--remote-debugging-port=0', light)

    def test_preferences_and_local_state(self):
        dark = ui_shots.preferences('dark', 'D')
        self.assertEqual(dark['browser']['theme']['color_scheme2'], 2)
        self.assertEqual(ui_shots.preferences('light', 'D')['browser']['theme']['color_scheme'], 1)
        self.assertFalse(dark['download']['prompt_for_download'])
        self.assertEqual(dark['download']['default_directory'], 'D')
        merged = ui_shots.preferences('dark', 'D', {'browser': {'x': 1},
                                                    'orbverse': {'ntp': {'background': 'w'}}})
        self.assertEqual(merged['browser']['theme']['color_scheme'], 2)
        self.assertEqual(merged['browser']['x'], 1)
        self.assertEqual(merged['orbverse']['ntp']['background'], 'w')
        self.assertTrue(ui_shots.local_state()['internal_only_uis_enabled'])

    def test_generated_files(self):
        png = ui_shots.png_bytes(8, 4)
        self.assertTrue(png.startswith(b'\x89PNG\r\n\x1a\n'))
        wav = ui_shots.wav_bytes(seconds=1, rate=100)
        self.assertEqual(wav[:4], b'RIFF')
        self.assertEqual(struct.unpack('<I', wav[4:8])[0], len(wav) - 8)
        pdf = ui_shots.pdf_bytes()
        self.assertTrue(pdf.startswith(b'%PDF-1.4'))
        xref = int(pdf.rsplit(b'startxref\n', 1)[1].split(b'\n')[0])
        self.assertTrue(pdf[xref:].startswith(b'xref'))
        offsets = [int(line[:10]) for line in pdf[xref:].split(b'\n')[3:8]]
        for i, off in enumerate(offsets, 1):
            self.assertTrue(pdf[off:].startswith(b'%d 0 obj' % i))

    def test_server_pages_and_download(self):
        server = ui_shots.PageServer()
        try:
            def get(path):
                with urllib.request.urlopen(server.base + path) as r:
                    return r.read(), r.headers
            self.assertIn(ui_shots.ARTICLE_TITLE, get('/article.html')[0].decode())
            self.assertIn('href="https://example.com/"', get('/link.html')[0].decode())
            self.assertIn('attachment', get('/download/orbverse-ui-test.txt')[1][
                'Content-Disposition'])
            self.assertIn('getCurrentPosition', get('/geo.html')[0].decode())
            self.assertIn('requestPermission', get('/notify.html')[0].decode())
            self.assertIn('window.open', get('/popup.html')[0].decode())
            self.assertIn('type="password"', get('/login.html')[0].decode())
            self.assertIn(ui_shots.INDEX_TITLE, get('/saved.html?username=a')[0].decode())
            self.assertEqual(get('/doc.pdf')[1]['Content-Type'], 'application/pdf')
            self.assertEqual(get('/image.png')[0][:4], b'\x89PNG')
            self.assertEqual(get('/tone.wav')[0][:4], b'RIFF')
            with self.assertRaises(urllib.error.HTTPError):
                urllib.request.urlopen(server.base + '/nope')
            self.assertEqual(set(server.tokens()), {'{local}', '{refused}'})
            with self.assertRaises(OSError):
                urllib.request.urlopen(server.refused, timeout=3)
        finally:
            server.close()


class WebSocketTest(unittest.TestCase):

    def test_frame_round_trip(self):
        for size in (5, 300, 70000):
            data = bytes(range(256)) * (size // 256) + b'x' * (size % 256)
            frame = ui_shots.ws_frame(data, mask=b'\x01\x02\x03\x04')
            frames, rest = ui_shots.ws_parse(frame + b'\x81')
            self.assertEqual(frames, [(True, 1, data)])
            self.assertEqual(rest, b'\x81')
            # incomplete frames wait for more data
            self.assertEqual(ui_shots.ws_parse(frame[:-1]), ([], frame[:-1]))

    def test_cdp_against_a_local_server(self):
        srv = socket.socket()
        srv.bind(('127.0.0.1', 0))
        srv.listen(1)
        port = srv.getsockname()[1]
        seen = []

        def serve():
            conn, _ = srv.accept()
            req = b''
            while b'\r\n\r\n' not in req:
                req += conn.recv(4096)
            seen.append(req.decode())
            conn.sendall(b'HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n'
                         b'Connection: Upgrade\r\n\r\n')
            buf = b''
            for _ in range(2):
                frames = []
                while not frames:
                    buf += conn.recv(65536)
                    frames, buf = ui_shots.ws_parse(buf)
                    frames = [f for f in frames if f[1] == 1]  # pongs are skipped
                msg = json.loads(frames[0][2])
                seen.append(msg)
                reply = json.dumps({'id': msg['id'], 'result': {
                    'result': {'value': 'complete'}}}).encode()
                # a ping, an event, then the reply in two fragments
                event = json.dumps({'method': 'Page.loadEventFired'}).encode()
                conn.sendall(bytes([0x89, 0]) + bytes([0x81, len(event)]) + event +
                             bytes([0x01, 10]) + reply[:10] +
                             bytes([0x80, len(reply) - 10]) + reply[10:])
            conn.close()

        t = threading.Thread(target=serve, daemon=True)
        t.start()
        cdp = ui_shots.Cdp('ws://127.0.0.1:{}/devtools/page/AB'.format(port), timeout=5)
        self.assertEqual(cdp.call('Page.navigate', {'url': 'chrome://version/'}),
                         {'result': {'value': 'complete'}})
        self.assertEqual(cdp.evaluate('document.readyState'), 'complete')
        cdp.close()
        t.join(5)
        srv.close()
        self.assertIn('GET /devtools/page/AB HTTP/1.1', seen[0])
        self.assertIn('Sec-WebSocket-Version: 13', seen[0])
        self.assertEqual(seen[1]['method'], 'Page.navigate')
        self.assertEqual(seen[2]['params']['returnByValue'], True)

    def test_pick_tab(self):
        targets = [{'type': 'page', 'url': 'chrome://tab-search.top-chrome/',
                    'webSocketDebuggerUrl': 'ws://a'},
                   {'type': 'page', 'url': 'devtools://devtools/x', 'webSocketDebuggerUrl': 'b'},
                   {'type': 'iframe', 'url': 'chrome-extension://x/', 'webSocketDebuggerUrl': 'c'},
                   {'type': 'page', 'url': 'chrome://settings/', 'webSocketDebuggerUrl': 'ws://d'}]
        self.assertEqual(ui_shots.pick_tab(targets)['webSocketDebuggerUrl'], 'ws://d')
        self.assertIsNone(ui_shots.pick_tab(targets[:3]))

    def test_devtools_port_targets_and_scan(self):
        with tempfile.TemporaryDirectory() as tmp:
            Path(tmp, 'DevToolsActivePort').write_text('9333\n/devtools/browser/x\n')
            targets = [{'type': 'page', 'url': 'chrome://print/', 'webSocketDebuggerUrl': 'p'},
                       {'type': 'page', 'url': 'chrome://version/', 'webSocketDebuggerUrl': 't'}]
            urls, conns = [], []

            class Conn:
                def __init__(self, ws):
                    conns.append(ws)

                def evaluate(self, expr, timeout=10):
                    return json.dumps({'text': 'from ' + conns[-1]})

                def call(self, method, params=None, timeout=10):
                    conns.append((method, params))
                    return {}

                def close(self):
                    pass

            def http_get(url):
                urls.append(url)
                return json.dumps(targets)
            dt = ui_shots.DevTools(tmp, connect=Conn, http_get=http_get)
            self.assertEqual(dt.port(), 9333)
            infos = dt.scan(['chrome://print'])
            self.assertEqual([i['text'] for i in infos], ['from t', 'from p'])
            self.assertEqual(urls[0], 'http://127.0.0.1:9333/json/list')
            self.assertEqual(dt.scan(['chrome://print'], tab=False), [{'text': 'from p'}])
            dt.navigate('chrome://flags/')
            self.assertEqual(conns[-1], ('Page.navigate', {'url': 'chrome://flags/'}))
            self.assertIn('__orbOld', ui_shots.READY_JS)
        with tempfile.TemporaryDirectory() as tmp:
            sleep = ui_shots.time.sleep
            ui_shots.time.sleep = lambda s: None
            try:
                with self.assertRaises(TimeoutError):
                    ui_shots.DevTools(tmp).port(timeout=0.01)
            finally:
                ui_shots.time.sleep = sleep


class RunnerTest(unittest.TestCase):

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.launched, self.killed = [], []
        self.dead_after = None
        self._sleep = ui_shots.time.sleep
        ui_shots.time.sleep = lambda s: None
        self.addCleanup(setattr, ui_shots.time, 'sleep', self._sleep)
        FakeDevTools.instances = []

    def runner(self, desktop, devtools=FakeDevTools, fail_launch=0):
        state = {'fail': fail_launch}

        def launch(cmd):
            self.launched.append(cmd)
            profile = Path(cmd[1].split('=', 1)[1])
            self.assertTrue((profile / 'Default' / 'Preferences').is_file())
            self.assertTrue(json.loads((profile / 'Local State').read_text())[
                'internal_only_uis_enabled'])
            if state['fail']:
                state['fail'] -= 1
                raise OSError('cannot start')
            return FakeProc()
        tokens = {'{local}': 'http://127.0.0.1:9', '{refused}': 'http://127.0.0.1:8/'}
        return ui_shots.StateRunner(desktop, 'chrome.exe', self.tmp, tokens, launch=launch,
                                    kill=self.killed.append, devtools_factory=devtools)

    def test_all_items_both_themes_and_failures_isolated(self):
        desk = FakeDesktop(fail_grab={'find-bar', 'version'})
        out = self.tmp / 'out'
        jobs = ui_shots.plan_jobs(ui_shots.select_items(''), ['dark', 'light'])
        with quiet():
            results = ui_shots.run_all(jobs, self.runner(desk), out,
                                       lambda t: desk.set_apps_dark(t == 'dark'))
        self.assertEqual(len(results), sum(len(s['themes']) for s in ui_shots.ITEMS))
        bad = sorted((r['theme'], r['name']) for r in results if r['status'] != 'ok')
        self.assertEqual(bad, [('dark', 'find-bar'), ('dark', 'version'), ('light', 'version')])
        self.assertIn('screen grab failed',
                      next(r for r in results if r['name'] == 'find-bar')['error'])
        # one browser per state, one per page batch; every one killed
        n_states = sum(len(s['themes']) for s in ui_shots.STATES)
        n_batches = sum(1 for j in jobs if j[0] == 'pages')
        self.assertEqual(len(self.launched), n_states + n_batches)
        self.assertEqual(len(self.killed), len(self.launched))
        b = by_name()
        self.assertTrue((out / 'dark' / ui_shots.shot_name(0, b['new-tab'])).is_file())
        self.assertTrue((out / 'light' / ui_shots.shot_name(
            ui_shots.item_index(b['credits']), b['credits'])).is_file())
        self.assertTrue((out / 'text' / 'dark' / 'settings.txt').is_file())
        self.assertIn(('apps_dark', True), desk.calls)
        self.assertIn(('apps_dark', False), desk.calls)
        # pages were navigated through DevTools, {refused} expanded
        navigated = [u for d in FakeDevTools.instances for u in d.navigated]
        self.assertIn('chrome://settings/', navigated)
        self.assertIn('http://127.0.0.1:8/', navigated)
        self.assertIn('http://127.0.0.1:9/doc.pdf', navigated)
        # every page result carries a scan with the fake page's leftover
        page = next(r for r in results if r['name'] == 'settings')
        self.assertEqual(page['scan']['hits'][0]['term'], 'chromium')
        self.assertNotIn('_text', page['scan'])
        credits = next(r for r in results if r['name'] == 'credits')
        self.assertEqual(credits['scan']['hits'], [])  # body exempt
        # no profile is left behind
        self.assertEqual([p.name for p in self.tmp.iterdir()], ['out'])

    def test_budget_skips_the_rest(self):
        now = [0]
        runner = self.runner(FakeDesktop())
        run = runner.run

        def slow_run(*args):
            now[0] += 100  # each state takes 100 s
            return run(*args)
        runner.run = slow_run
        jobs = ui_shots.plan_jobs(ui_shots.select_items('new-tab,app-menu,internal-gpu'),
                                  ['dark'])
        with quiet():
            results = ui_shots.run_all(jobs, runner, self.tmp / 'o', budget=150,
                                       clock=lambda: now[0])
        self.assertEqual([r['status'] for r in results], ['ok', 'ok', 'skipped'])
        self.assertEqual(results[-1]['name'], 'internal-gpu')

    def test_batch_relaunches_after_a_dead_browser_and_launch_failure(self):
        pages = [by_name()[n] for n in ('version', 'flags', 'history', 'downloads')]
        paths = [self.tmp / (p['name'] + '.png') for p in pages]
        seen = []
        runner = self.runner(FakeDesktop(), fail_launch=1)
        orig = runner.shoot_page

        def shoot(session, page, path):
            box = orig(session, page, path)
            if page['name'] == 'flags':
                session.proc.dead = True
            return box
        runner.shoot_page = shoot
        runner.run_pages(pages, 'dark', paths,
                         lambda page, box, notes, scan, error: seen.append((page['name'], error)))
        self.assertEqual(seen[0][0], 'version')
        self.assertIn('launch: OSError', seen[0][1])
        self.assertEqual(seen[1:], [('flags', None), ('history', None), ('downloads', None)])
        self.assertEqual(len(self.launched), 3)  # failed, first session, relaunch

    def test_batch_gives_up_after_repeated_launch_failures(self):
        pages = [by_name()[n] for n in ('version', 'flags', 'history', 'downloads', 'dino')]
        seen = []
        self.runner(FakeDesktop(), fail_launch=9).run_pages(
            pages, 'dark', [self.tmp / 'x.png'] * 5,
            lambda page, box, notes, scan, error: seen.append(error))
        self.assertEqual(len(seen), 5)
        self.assertEqual(seen[3:], ['browser does not start'] * 2)

    def test_address_bar_fallback_when_devtools_fails(self):
        desk = FakeDesktop()
        runner = self.runner(desk, devtools=lambda p: FakeDevTools(p, fail_navigate=True))
        seen = []
        runner.run_pages([by_name()['version']], 'dark', [self.tmp / 'v.png'],
                         lambda page, box, notes, scan, error: seen.append(notes))
        self.assertIn(('type', 'chrome://version/'), desk.calls)
        self.assertTrue(any('address bar instead' in n for n in seen[0]))

    def test_steps_drive_the_desktop(self):
        desk = FakeDesktop(tabs=[(300, 5, 500, 40), (60, 5, 280, 40)],
                           uia=['About Chromium', 'New tab'])
        b = by_name()
        r = self.runner(desk)
        r.run(b['omnibox-typing'], 'dark', self.tmp / 'a.png')
        self.assertIn(('key', 'ctrl+l'), desk.calls)
        self.assertIn(('type', 'hello'), desk.calls)
        desk.calls.clear()
        r.run(b['tab-hover'], 'dark', self.tmp / 'b.png')
        self.assertEqual(desk.calls[-1], ('move', 170, 22))  # leftmost tab's centre
        desk.calls.clear()
        r.run(b['tab-context-menu'], 'dark', self.tmp / 'b2.png')
        self.assertIn(('rclick', 170, 22), desk.calls)
        desk.calls.clear()
        r.run(b['downloads-bubble'], 'dark', self.tmp / 'c.png')
        self.assertIn(('type', 'http://127.0.0.1:9/download/orbverse-ui-test.txt'), desk.calls)
        self.assertEqual(desk.calls[-1], ('key', 'enter'))
        desk.calls.clear()
        _, _, scan = r.run(b['link-context-menu'], 'dark', self.tmp / 'd.png')
        self.assertEqual(desk.calls[-1], ('rclick', 960, 648))
        self.assertEqual([(h['source'], h['term']) for h in scan['hits']], [('uia', 'chromium')])
        desk.calls.clear()
        r.run(b['permission-notifications'], 'dark', self.tmp / 'e.png')
        self.assertIn(('click', 960, 648), desk.calls)

    def test_js_steps_and_scan_targets(self):
        r = self.runner(FakeDesktop())
        _, notes, scan = r.run(by_name()['ntp-mode-canvas'], 'light', self.tmp / 'a.png')
        dt = FakeDevTools.instances[-1]
        self.assertEqual(len(dt.evaluated), 2)
        self.assertTrue(dt.evaluated[0].startswith(ui_shots.DEEP_QUERY_JS))
        self.assertTrue(dt.evaluated[1].endswith(ui_shots.ntp_mode(3)))
        self.assertEqual(notes, [])
        self.assertTrue(scan['style']['font_ok'])
        self.assertNotIn('--force-dark-mode', self.launched[0])

    def test_click_uia_and_screen_capture(self):
        desk = FakeDesktop(buttons=[(100, 10, 120, 30)])
        r = self.runner(desk)
        r.run(by_name()['page-info'], 'dark', self.tmp / 'a.png')
        self.assertIn(('click', 110, 20), desk.calls)
        desk = FakeDesktop()
        _, notes, _ = self.runner(desk).run(by_name()['page-info'], 'dark', self.tmp / 'b.png')
        self.assertEqual([c for c in desk.calls if c[0] == 'key'][-3:],
                         [('key', 'ctrl+l'), ('key', 'shift+tab'), ('key', 'enter')])
        self.assertTrue(any('not found by UIA' in n for n in notes))
        box, _, _ = self.runner(FakeDesktop()).run(by_name()['task-manager'], 'dark',
                                                   self.tmp / 'c.png')
        self.assertEqual(box, (0, 0, 1920, 1080))

    def test_menu_item_uia_then_keyboard_fallback(self):
        b = by_name()
        desk = FakeDesktop(menu=[(100, 400, 372, 432)])
        _, notes, _ = self.runner(desk).run(b['app-menu-more'], 'dark', self.tmp / 'a.png')
        self.assertIn(('move', 236, 416), desk.calls)
        self.assertEqual(notes, [])
        desk = FakeDesktop()
        _, notes, _ = self.runner(desk).run(b['app-menu-more'], 'dark', self.tmp / 'b.png')
        self.assertEqual([c for c in desk.calls if c[0] == 'key'][-4:],
                         [('key', 'up'), ('key', 'up'), ('key', 'up'), ('key', 'right')])
        self.assertTrue(any('not found by UIA' in n for n in notes))
        desk = FakeDesktop(menu=[(100, 400, 372, 432)])
        self.runner(desk).run(b['tab-group-editor'], 'dark', self.tmp / 'c.png')
        self.assertEqual(desk.calls[-2:], [('move', 236, 416), ('key', 'enter')])


class MainTest(unittest.TestCase):

    def setUp(self):
        self._summary = os.environ.pop('GITHUB_STEP_SUMMARY', None)
        self._sleep = ui_shots.time.sleep
        ui_shots.time.sleep = lambda s: None

    def tearDown(self):
        ui_shots.time.sleep = self._sleep
        if self._summary is not None:
            os.environ['GITHUB_STEP_SUMMARY'] = self._summary

    def test_missing_artifact_exits_zero_with_outputs(self):
        with tempfile.TemporaryDirectory() as tmp:
            with quiet():
                code = ui_shots.main(['--artifact-dir', tmp, '--out', tmp + '/out'],
                                     desktop_factory=FakeDesktop)
            self.assertEqual(code, 0)
            data = json.loads(Path(tmp, 'out', 'results.json').read_text())
            self.assertIn('portable', data['meta']['setup_error'])
            self.assertTrue(Path(tmp, 'out', 'index.html').is_file())
            self.assertTrue(Path(tmp, 'out', 'leftovers.json').is_file())

    def test_unknown_theme_or_state_exits_zero(self):
        with tempfile.TemporaryDirectory() as tmp:
            for extra in (['--themes', 'blue'], ['--only', 'nope']):
                with quiet():
                    code = ui_shots.main(['--exe', 'x', '--out', tmp + '/o'] + extra,
                                         desktop_factory=FakeDesktop)
                self.assertEqual(code, 0)
                self.assertIn('unknown', json.loads(
                    Path(tmp, 'o', 'results.json').read_text())['meta']['setup_error'])

    def test_whole_run_with_fake_desktop_and_browser(self):
        desks = []

        def factory():
            desks.append(FakeDesktop())
            return desks[-1]

        with tempfile.TemporaryDirectory() as tmp:
            art = Path(tmp, 'dl')
            art.mkdir()
            with zipfile.ZipFile(art / 'orbverse_1_portable_x64.zip', 'w') as zf:
                zf.writestr('Orbverse/chrome.exe', 'x')
            summary = Path(tmp, 'summary.md')
            os.environ['GITHUB_STEP_SUMMARY'] = str(summary)
            orig = ui_shots.StateRunner.__init__

            def init(self, desktop, exe, work, local, **kw):
                orig(self, desktop, exe, work, local, launch=lambda cmd: FakeProc(),
                     kill=lambda p: None, devtools_factory=FakeDevTools)
            ui_shots.StateRunner.__init__ = init
            try:
                with quiet():
                    code = ui_shots.main(['--artifact-dir', str(art), '--out', tmp + '/out',
                                          '--themes', 'dark', '--only',
                                          'new-tab,find-bar,version'],
                                         desktop_factory=factory)
            finally:
                ui_shots.StateRunner.__init__ = orig
                os.environ.pop('GITHUB_STEP_SUMMARY', None)
            self.assertEqual(code, 0)
            data = json.loads(Path(tmp, 'out', 'results.json').read_text())
            self.assertEqual([(r['name'], r['status']) for r in data['results']],
                             [('version', 'ok'), ('new-tab', 'ok'), ('find-bar', 'ok')])
            self.assertEqual(data['meta']['planned'], 3)
            b = by_name()
            self.assertTrue(Path(tmp, 'out', 'dark', ui_shots.shot_name(
                ui_shots.item_index(b['find-bar']), b['find-bar'])).is_file())
            text = summary.read_text()
            self.assertIn('3 of 3 screenshots taken', text)
            self.assertIn('### Chromium leftovers', text)
            # taskbar hidden for the run and shown again; theme restored
            self.assertEqual(desks[0].calls[0], ('taskbar', False))
            self.assertIn(('taskbar', True), desks[0].calls)
            self.assertIn(('restore_theme', 1), desks[0].calls)


class WorkflowTest(unittest.TestCase):

    def setUp(self):
        self.build = BUILD.read_text()
        self.job = test_smoke_test.job_block(self.build, 'ui-shots')
        self.assertIsNotNone(self.job, 'ui-shots job missing: run scripts/gen_workflow.py')

    def test_job_never_blocks_release(self):
        self.assertIn('    needs: complete\n', self.job)
        self.assertIn('    continue-on-error: true\n', self.job)
        self.assertIn('runs-on: windows-2022', self.job)
        self.assertIn('python scripts/ui_shots.py --artifact-dir dl --out ui-shots '
                      '--budget-min 23', self.job)
        self.assertIn('name: orbverse-ui-shots', self.job)
        self.assertIn('retention-days: 14', self.job)
        self.assertIn('if: always()', self.job)
        self.assertNotIn('permissions', self.job)
        release = test_smoke_test.job_block(self.build, 'release')
        self.assertNotIn('ui-shots', release)
        self.assertIn('    needs: complete\n', release)

    def test_dispatch_only_mode(self):
        self.assertIn('      ui_shots_from_run:\n', self.build)
        self.assertIn("if: ${{ !cancelled() && (needs.complete.result == 'success' || "
                      "inputs.ui_shots_from_run) }}", self.job)
        self.assertIn('run-id: ${{ inputs.ui_shots_from_run }}', self.job)
        self.assertIn('github-token: ${{ github.token }}', self.job)
        # relay and the patch check skip in this mode; own concurrency group
        patch = test_smoke_test.job_block(self.build, 'patch-check')
        self.assertIn('!inputs.ui_shots_from_run', patch)
        self.assertIn("${{ inputs.ui_shots_from_run && '-ui' || '' }}", self.build)
        self.assertIn('    needs: patch-check\n', test_smoke_test.job_block(self.build, 'build-1'))
        # the generator is the source
        self.assertIn('ui_shots_from_run', gen_workflow.HEADER)
        self.assertIn('ui-shots:', gen_workflow.FOOTER)


if __name__ == '__main__':
    unittest.main()
