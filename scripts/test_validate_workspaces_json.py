#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Tests for scripts/validate_workspaces_json.py (the Python mirror of the
workspaces import validator, docs/WORKSPACES-PROFILES-PLAN.md 9.3, 16.2).

Run: python3 -m unittest discover -s scripts -p 'test_*.py'
"""

import contextlib
import io
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import validate_workspaces_json as v  # pylint: disable=wrong-import-position
sys.path.pop(0)


def export(workspaces, **extra):
    data = {'format': v.EXPORT_FORMAT, 'version': 1, 'workspaces': workspaces}
    data.update(extra)
    return json.dumps(data)


class ConsistencyTest(unittest.TestCase):

    def test_constants_match_cpp_sources(self):
        self.assertEqual([], v.check_constants())

    def test_fixtures_match_expected(self):
        self.assertEqual([], v.check_fixtures())

    def test_every_fixture_has_an_expectation(self):
        expected = json.loads((v.FIXTURES / 'expected.json').read_text())
        for path in v.FIXTURES.glob('*.json'):
            if path.name != 'expected.json':
                self.assertIn(path.name, expected)

    def test_check_fixtures_reports_a_wrong_expectation(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            shutil.copy(v.FIXTURES / 'valid_basic.json', tmp)
            (tmp / 'expected.json').write_text(json.dumps({
                'valid_basic.json': {'result': {'status': 'invalid'}},
                'missing.json': {'result': {}},
            }))
            (tmp / 'unlisted.json').write_text('{}')
            errors = v.check_fixtures(tmp)
        self.assertTrue(any('valid_basic.json: $.status' in e for e in errors),
                        errors)
        self.assertTrue(any('missing.json' in e for e in errors), errors)
        self.assertTrue(any('unlisted.json' in e for e in errors), errors)

    def test_check_constants_reports_a_changed_limit(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            for name in ('workspace.h', 'workspace_json.h',
                         'workspace_json.cc', 'workspace.cc'):
                shutil.copy(v.WORKSPACES_SRC / name, tmp)
            header = tmp / 'workspace.h'
            header.write_text(header.read_text().replace(
                'kMaxTabsPerWorkspace = 500', 'kMaxTabsPerWorkspace = 400'))
            errors = v.check_constants(tmp)
        self.assertTrue(any('kMaxTabsPerWorkspace' in e for e in errors),
                        errors)


class TextTest(unittest.TestCase):

    def test_sanitize_name_strips_controls_and_whitespace(self):
        self.assertEqual('Home', v.sanitize_name('  Ho\u0001me \n'))
        self.assertEqual('', v.sanitize_name('   '))
        self.assertEqual('a b', v.sanitize_name('\u3000a\u2028 b\u00a0'))

    def test_sanitize_name_caps_utf16_length(self):
        self.assertEqual(64, len(v.sanitize_name('a' * 200)))
        # 63 ASCII + an emoji (two UTF-16 units): the cut would split the
        # pair, so the lead surrogate is dropped too.
        name = 'a' * 63 + '\U0001F600'
        self.assertEqual('a' * 63, v.sanitize_name(name))
        # A cut that lands on a space is trimmed.
        self.assertEqual('a' * 60, v.sanitize_name('a' * 60 + '    bbbb'))

    def test_unique_name(self):
        self.assertEqual('Work', v.unique_name('Work', set()))
        self.assertEqual('Work (2)', v.unique_name('Work', {'Work'}))
        self.assertEqual('Work (3)',
                         v.unique_name('Work', {'Work', 'Work (2)'}))
        long_name = 'x' * 64
        self.assertEqual('x' * 60 + ' (2)',
                         v.unique_name(long_name, {long_name}))


class UrlTest(unittest.TestCase):

    def test_allowed(self):
        for url in ('https://example.com/', 'http://example.com:8080/a?b#c',
                    'file:///C:/notes.html', 'chrome://settings/',
                    'chrome://history', 'about:blank', 'about:blank#top',
                    'HTTPS://EXAMPLE.COM/'):
            self.assertTrue(v.is_allowed_import_url(url), url)

    def test_refused(self):
        for url in ('javascript:alert(1)', 'data:text/plain,x',
                    'blob:https://a.example/1', 'filesystem:https://a/x',
                    'view-source:https://a.example/',
                    'chrome-extension://abc/page.html', 'ftp://a.example/',
                    'about:version', 'chrome://kill', 'chrome://crash/',
                    'chrome://crash/rust', 'chrome://hang/',
                    'chrome://memory-exhaust/', 'chrome://quit/',
                    'chrome://restart', 'chrome://inducebrowsercrashforrealz/',
                    'chrome://crash/renderer/heap-overflow', 'https://',
                    'no scheme', '', 'http://exa mple.com/',
                    'http://example.com:99999/'):
            self.assertFalse(v.is_allowed_import_url(url), url)
        self.assertFalse(v.is_allowed_import_url(None))
        self.assertFalse(v.is_allowed_import_url(
            'https://example.com/' + 'a' * v.MAX_URL_CHARS))

    def test_debug_url_with_query_is_not_the_debug_url(self):
        # GURL compares the whole URL: chrome://kill/?x is a different page.
        self.assertTrue(v.is_allowed_import_url('chrome://kill/?x'))
        # Browser-process hosts are refused whatever follows.
        self.assertFalse(v.is_allowed_import_url('chrome://quit/?x'))

    def test_crash_urls_of_other_processes_are_not_renderer_debug_urls(self):
        self.assertTrue(
            v.is_allowed_import_url('chrome://crash/browser/heap-overflow'))


class ImportTest(unittest.TestCase):

    def test_ok(self):
        outcome = v.validate_import(export([
            {'name': 'A', 'tabs': [{'url': 'https://a.example/'}]}]))
        self.assertEqual(v.OK, outcome['status'])
        self.assertEqual('A', outcome['workspaces'][0]['name'])
        self.assertEqual('a.example', outcome['workspaces'][0]['tabs'][0]
                         ['title'])

    def test_too_large(self):
        data = b' ' * (v.MAX_IMPORT_FILE_SIZE + 1)
        self.assertEqual(v.TOO_LARGE, v.validate_import(data)['status'])

    def test_not_json(self):
        for data in (b'{not json', b'{"a": NaN}', b'\xff\xfe',
                     b'{"format": "orbverse.workspaces" /* c */}'):
            self.assertEqual(v.NOT_JSON, v.validate_import(data)['status'],
                             data)

    def test_version(self):
        self.assertEqual(v.NEWER_VERSION,
                         v.validate_import(export([], version=2))['status'])
        for version in (0, -1, 1.0, True, '1', 2**31):
            self.assertEqual(
                v.INVALID,
                v.validate_import(export([], version=version))['status'],
                version)

    def test_no_room(self):
        outcome = v.validate_import(export([]), room=0)
        self.assertEqual(v.NO_ROOM, outcome['status'])

    def test_tab_cap(self):
        tabs = [{'url': 'https://example.com/%d' % i} for i in range(501)]
        outcome = v.validate_import(export([{'name': 'Big', 'tabs': tabs}]))
        self.assertEqual(v.MAX_TABS_PER_WORKSPACE,
                         len(outcome['workspaces'][0]['tabs']))
        self.assertEqual(1, outcome['skipped_tabs'])

    def test_workspace_cap(self):
        workspaces = [{'name': 'W%d' % i,
                       'tabs': [{'url': 'https://example.com/'}]}
                      for i in range(105)]
        outcome = v.validate_import(export(workspaces))
        self.assertEqual(v.MAX_WORKSPACES, len(outcome['workspaces']))
        self.assertEqual(5, outcome['skipped_workspaces'])

    def test_active_tab_follows_skipped_and_pinned_tabs(self):
        outcome = v.validate_import(export([{
            'name': 'W', 'active_tab': 2,
            'tabs': [{'url': 'javascript:x'}, {'url': 'https://a.example/'},
                     {'url': 'https://b.example/'},
                     {'url': 'https://p.example/', 'pinned': True}]}]))
        workspace = outcome['workspaces'][0]
        urls = [t['url'] for t in workspace['tabs']]
        self.assertEqual(['https://p.example/', 'https://a.example/',
                          'https://b.example/'], urls)
        self.assertEqual('https://b.example/',
                         urls[workspace['active_tab']])

    def test_ids_are_case_insensitive(self):
        outcome = v.validate_import(
            export([{'id': 'A1B2C3D4-0000-4000-8000-000000000001',
                     'name': 'W', 'tabs': [{'url': 'https://a.example/'}]}]),
            existing_ids=['a1b2c3d4-0000-4000-8000-000000000001'])
        self.assertIsNone(outcome['workspaces'][0]['id'])


class CommandLineTest(unittest.TestCase):

    def run_main(self, argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = v.main(argv)
        return code, out.getvalue()

    def test_check(self):
        code, out = self.run_main(['--check'])
        self.assertEqual(0, code, out)
        self.assertIn('ok', out)

    def test_files(self):
        code, out = self.run_main([str(v.FIXTURES / 'valid_basic.json')])
        self.assertEqual(0, code)
        self.assertIn('ok, 2 workspaces, 5 tabs', out)
        code, out = self.run_main([str(v.FIXTURES / 'newer_version.json')])
        self.assertEqual(1, code)
        self.assertIn('newer_version', out)


if __name__ == '__main__':
    unittest.main()
