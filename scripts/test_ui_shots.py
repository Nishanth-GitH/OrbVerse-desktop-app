#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of scripts/ui_shots.py and the ui-shots job of build-x64.yml.

The real browser and desktop only exist on the Windows runner; here a fake
desktop records the input and writes placeholder PNGs, and a fake process
stands in for chrome.exe, so the state list, the step runner, error isolation
and the outputs are exercised.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import contextlib
import io
import json
import os
import shutil
import sys
import tempfile
import unittest
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import gen_workflow  # pylint: disable=wrong-import-position
import test_smoke_test  # pylint: disable=wrong-import-position
import ui_shots  # pylint: disable=wrong-import-position
sys.path.pop(0)

BUILD = ROOT / '.github' / 'workflows' / 'build-x64.yml'

# Every state the UI review asked for (docs/TESTING.md section 4).
REQUIRED = ('new-tab', 'omnibox-focused', 'omnibox-typing', 'site-loaded', 'app-menu',
            'app-menu-more', 'find-bar', 'settings', 'settings-appearance', 'settings-privacy',
            'welcome-first-run', 'welcome-import', 'welcome-look', 'welcome-privacy',
            'welcome-default', 'welcome-done', 'command-bar', 'split-view', 'reading-mode',
            'screenshot-bar', 'tab-hover', 'link-context-menu', 'downloads-bubble')


@contextlib.contextmanager
def quiet():
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        yield


class FakeProc:
    pid = 4242


class FakeDesktop:
    """Records every call; grab writes a tiny PNG unless told to fail."""

    pywinauto = False

    def __init__(self, fail_grab=(), titles=None, tabs=None, menu=None):
        self.calls, self.fail_grab = [], set(fail_grab)
        self.titles = titles or {}
        self.tabs, self.menu = tabs or [], menu or []
        self.current = ''

    def screen_size(self):
        return (1920, 1080)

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
        return 'Example Domain - Orbverse ' + ui_shots.ARTICLE_TITLE + ui_shots.LINK_TITLE + \
            ui_shots.INDEX_TITLE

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

    def uia_rects(self, pid, control_type, name_re=None):
        return self.tabs if control_type == 'TabItem' else self.menu

    def grab(self, box, path):
        if Path(path).stem.split('-', 1)[-1] in self.fail_grab:
            raise OSError('screen grab failed')
        Path(path).write_bytes(b'\x89PNG fake')


class StatesTest(unittest.TestCase):

    def test_every_requested_state_is_there_once(self):
        names = [s['name'] for s in ui_shots.STATES]
        self.assertEqual(len(names), len(set(names)))
        for name in REQUIRED:
            self.assertIn(name, names)
        for s in ui_shots.STATES:
            self.assertRegex(s['name'], r'^[a-z0-9-]+$')
            self.assertTrue(s['title'])

    def test_steps_are_well_formed(self):
        for s in ui_shots.STATES:
            for step in s['steps']:
                self.assertIn(step[0], ui_shots.STEP_KINDS, (s['name'], step))
                self.assertEqual(len(step) - 1, ui_shots.STEP_KINDS[step[0]], (s['name'], step))
                if step[0] == 'key':
                    ui_shots.parse_chord(step[1])
                if step[0] == 'menu_item':
                    for chord in step[2].split(','):
                        ui_shots.parse_chord(chord)

    def test_states_use_the_documented_shortcuts(self):
        keys = {s['name']: [st[1] for st in s['steps'] if st[0] == 'key']
                for s in ui_shots.STATES}
        self.assertIn('ctrl+f', keys['find-bar'])
        self.assertIn('ctrl+k', keys['command-bar'])
        self.assertIn('alt+shift+n', keys['split-view'])
        self.assertIn('f9', keys['reading-mode'])
        self.assertIn('ctrl+shift+s', keys['screenshot-bar'])
        self.assertIn('alt+f', keys['app-menu'])
        by = {s['name']: s for s in ui_shots.STATES}
        self.assertIn(('type', 'hello'), by['omnibox-typing']['steps'])
        self.assertEqual(by['site-loaded']['launch'], ['https://example.com/'])
        self.assertEqual(by['settings-appearance']['launch'], ['chrome://settings/appearance'])
        self.assertTrue(by['welcome-first-run'].get('first_run'))
        self.assertEqual([s for s in ui_shots.STATES if s.get('first_run')],
                         [by['welcome-first-run']])
        self.assertEqual(len(by['tab-hover']['launch']), 2)

    def test_select_states(self):
        self.assertEqual(len(ui_shots.select_states('')), len(ui_shots.STATES))
        picked = ui_shots.select_states('find-bar, new-tab')
        self.assertEqual([s['name'] for s in picked], ['new-tab', 'find-bar'])  # STATES order
        with self.assertRaises(ValueError):
            ui_shots.select_states('nope')


class HelperTest(unittest.TestCase):

    def test_parse_chord(self):
        self.assertEqual(ui_shots.parse_chord('ctrl+shift+s'), [0x11, 0x10, ord('S')])
        self.assertEqual(ui_shots.parse_chord('alt+f'), [0x12, ord('F')])
        self.assertEqual(ui_shots.parse_chord('F9'), [0x78])
        self.assertEqual(ui_shots.parse_chord('up'), [0x26])
        self.assertIn(0x26, ui_shots.EXTENDED)
        for bad in ('', 'ctrl+', 'ctrl+foo', 'a+ctrl', 'f13'):
            with self.assertRaises(ValueError, msg=bad):
                ui_shots.parse_chord(bad)

    def test_browser_command(self):
        state = {'name': 'x', 'launch': ['{local}/a.html', 'chrome://settings/']}
        cmd = ui_shots.browser_command('chrome.exe', 'P', 'dark', state, 'http://127.0.0.1:1')
        self.assertEqual(cmd[0], 'chrome.exe')
        self.assertIn('--user-data-dir=P', cmd)
        self.assertIn('--no-first-run', cmd)
        self.assertIn('--force-dark-mode', cmd)
        self.assertIn('--window-size=1920,1080', cmd)
        self.assertIn('--window-position=0,0', cmd)
        self.assertEqual(cmd[-2:], ['http://127.0.0.1:1/a.html', 'chrome://settings/'])
        self.assertNotIn('--headless', ' '.join(cmd))  # real window
        for bad in ui_shots.smoke_test.FORBIDDEN_SWITCHES:
            self.assertFalse(any(c.startswith(bad) for c in cmd))
        light = ui_shots.browser_command('c', 'P', 'light', dict(state, first_run=True), 'L')
        self.assertNotIn('--force-dark-mode', light)
        self.assertNotIn('--no-first-run', light)

    def test_preferences(self):
        dark = ui_shots.preferences('dark', 'D')
        self.assertEqual(dark['browser']['theme']['color_scheme2'], 2)
        self.assertEqual(ui_shots.preferences('light', 'D')['browser']['theme']['color_scheme'], 1)
        self.assertFalse(dark['download']['prompt_for_download'])
        self.assertEqual(dark['download']['default_directory'], 'D')

    def test_contact_sheet_and_summary(self):
        results = [
            {'name': 'new-tab', 'title': 'New <tab>', 'theme': 'dark', 'status': 'ok',
             'file': '01-new-tab.png', 'size': '1920x1080', 'notes': ['n1']},
            {'name': 'find-bar', 'title': 'Find', 'theme': 'light', 'status': 'error',
             'error': 'TimeoutError: <boom> | x'},
        ]
        sheet = ui_shots.contact_sheet(results, {'screen': '1920x1080'})
        self.assertIn('src="dark/01-new-tab.png"', sheet)
        self.assertIn('New &lt;tab&gt;', sheet)
        self.assertIn('&lt;boom&gt;', sheet)
        self.assertLess(sheet.index('<h2>dark</h2>'), sheet.index('<h2>light</h2>'))
        summary = ui_shots.summarize(results, {'screen': '1920x1080'})
        self.assertIn('1 of 2 screenshots taken', summary)
        self.assertIn('| find-bar | light | TimeoutError: <boom> \\| x |', summary)

    def test_server_pages_and_download(self):
        server = ui_shots.PageServer()
        try:
            with urllib.request.urlopen(server.base + '/article.html') as r:
                self.assertIn(ui_shots.ARTICLE_TITLE, r.read().decode())
            with urllib.request.urlopen(server.base + '/link.html') as r:
                self.assertIn('href="https://example.com/"', r.read().decode())
            with urllib.request.urlopen(server.base + '/download/orbverse-ui-test.txt') as r:
                self.assertIn('attachment', r.headers['Content-Disposition'])
            with self.assertRaises(urllib.error.HTTPError):
                urllib.request.urlopen(server.base + '/nope')
        finally:
            server.close()


class RunnerTest(unittest.TestCase):

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.launched, self.killed = [], []
        self._sleep = ui_shots.time.sleep
        ui_shots.time.sleep = lambda s: None
        self.addCleanup(setattr, ui_shots.time, 'sleep', self._sleep)

    def runner(self, desktop):
        def launch(cmd):
            self.launched.append(cmd)
            prefs = Path(cmd[1].split('=', 1)[1]) / 'Default' / 'Preferences'
            self.assertTrue(prefs.is_file())
            return FakeProc()
        return ui_shots.StateRunner(desktop, 'chrome.exe', self.tmp, 'http://127.0.0.1:9',
                                    launch=launch, kill=self.killed.append)

    def test_all_states_both_themes_and_failures_isolated(self):
        desk = FakeDesktop(fail_grab={'find-bar'})
        out = self.tmp / 'out'
        with quiet():
            results = ui_shots.run_all(list(ui_shots.STATES), ['dark', 'light'],
                                       self.runner(desk), out,
                                       lambda t: desk.set_apps_dark(t == 'dark'))
        self.assertEqual(len(results), 2 * len(ui_shots.STATES))
        bad = [(r['theme'], r['name']) for r in results if r['status'] != 'ok']
        self.assertEqual(bad, [('dark', 'find-bar'), ('light', 'find-bar')])
        self.assertIn('screen grab failed', results[6]['error'])
        # every browser was killed, also after the failure
        self.assertEqual(len(self.killed), len(results))
        self.assertTrue((out / 'dark' / '01-new-tab.png').is_file())
        self.assertTrue((out / 'light' / '23-downloads-bubble.png').is_file())
        self.assertIn(('apps_dark', True), desk.calls)
        self.assertIn(('apps_dark', False), desk.calls)
        dark_cmds = self.launched[:len(ui_shots.STATES)]
        self.assertTrue(all('--force-dark-mode' in c for c in dark_cmds))
        self.assertFalse(any('--force-dark-mode' in c for c in self.launched[len(dark_cmds):]))
        # no profile is left behind
        self.assertEqual([p.name for p in self.tmp.iterdir()], ['out'])

    def test_steps_drive_the_desktop(self):
        desk = FakeDesktop(tabs=[(300, 5, 500, 40), (60, 5, 280, 40)])
        by = {s['name']: s for s in ui_shots.STATES}
        r = self.runner(desk)
        r.run(by['omnibox-typing'], 'dark', self.tmp / 'a.png')
        self.assertIn(('key', 'ctrl+l'), desk.calls)
        self.assertIn(('type', 'hello'), desk.calls)
        desk.calls.clear()
        r.run(by['tab-hover'], 'dark', self.tmp / 'b.png')
        self.assertEqual(desk.calls[-1], ('move', 170, 22))  # leftmost tab's centre
        desk.calls.clear()
        r.run(by['downloads-bubble'], 'dark', self.tmp / 'c.png')
        self.assertIn(('type', 'http://127.0.0.1:9/download/orbverse-ui-test.txt'), desk.calls)
        self.assertEqual(desk.calls[-1], ('key', 'enter'))
        desk.calls.clear()
        r.run(by['link-context-menu'], 'dark', self.tmp / 'd.png')
        self.assertEqual(desk.calls[-1], ('rclick', 960, 648))

    def test_menu_item_uia_then_keyboard_fallback(self):
        by = {s['name']: s for s in ui_shots.STATES}
        desk = FakeDesktop(menu=[(100, 400, 372, 432)])
        _, notes = self.runner(desk).run(by['app-menu-more'], 'dark', self.tmp / 'a.png')
        self.assertIn(('move', 236, 416), desk.calls)
        self.assertEqual(notes, [])
        desk = FakeDesktop()
        _, notes = self.runner(desk).run(by['app-menu-more'], 'dark', self.tmp / 'b.png')
        self.assertEqual([c for c in desk.calls if c[0] == 'key'][-4:],
                         [('key', 'up'), ('key', 'up'), ('key', 'up'), ('key', 'right')])
        self.assertTrue(any('not found by UIA' in n for n in notes))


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
                     kill=lambda p: None)
            ui_shots.StateRunner.__init__ = init
            try:
                with quiet():
                    code = ui_shots.main(['--artifact-dir', str(art), '--out', tmp + '/out',
                                          '--themes', 'dark', '--only', 'new-tab,find-bar'],
                                         desktop_factory=factory)
            finally:
                ui_shots.StateRunner.__init__ = orig
                os.environ.pop('GITHUB_STEP_SUMMARY', None)
            self.assertEqual(code, 0)
            data = json.loads(Path(tmp, 'out', 'results.json').read_text())
            self.assertEqual([r['status'] for r in data['results']], ['ok', 'ok'])
            self.assertTrue(Path(tmp, 'out', 'dark', '07-find-bar.png').is_file())
            self.assertIn('2 of 2 screenshots taken', summary.read_text())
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
        self.assertIn('python scripts/ui_shots.py --artifact-dir dl --out ui-shots', self.job)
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
