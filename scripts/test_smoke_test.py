#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of scripts/smoke_test.py, the smoke-test job in
build-x64.yml and the parallel-jobs setting of the build relay.

The real browser only exists on the Windows runner; here a fake chrome.exe
(a Python script) stands in for the cli driver so the whole flow, the ad
blocker verdict and the summary are exercised.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import contextlib
import io
import json
import os
import re
import shutil
import sys
import tempfile
import textwrap
import unittest
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import gen_workflow  # pylint: disable=wrong-import-position
import smoke_test  # pylint: disable=wrong-import-position
sys.path.pop(0)

BUILD = ROOT / '.github' / 'workflows' / 'build-x64.yml'
STAGE_JS = ROOT / '.github' / 'actions' / 'stage' / 'index.js'
EASYLIST = (ROOT / 'src-overlay' / 'components' / 'orbverse_adblock' / 'resources' /
            'default_lists' / 'easylist.txt')

# Fake chrome.exe for the cli driver: --dump-dom fetches http pages and their
# <img> sources like a browser would, except the ad path when BLOCK is set
# (stands in for the ad blocker); chrome:// pages return canned DOMs.
FAKE_CHROME = textwrap.dedent('''\
    #!{python}
    import re, sys, urllib.request
    BLOCK = {block!r}
    args = sys.argv[1:]
    url = args[-1]
    shot = [a.split('=', 1)[1] for a in args if a.startswith('--screenshot=')]
    if shot:
        open(shot[0], 'wb').write(b'PNG')
        sys.exit(0)
    if url == 'about:blank':
        print('<html><head></head><body></body></html>')
    elif url.startswith('chrome://version'):
        print('<html><body>Orbverse 159.0.8154.112 (Official Build)</body></html>')
    elif url.startswith('chrome://new-tab-page-third-party'):
        print('<html><body><main id="page"><div id="searchBox" role="search">'
              '<input></div></main></body></html>')
    elif url.startswith('https://example.com'):
        print('<html><body><h1>Example Domain</h1></body></html>')
    else:
        html = urllib.request.urlopen(url).read().decode()
        base = url.split('/', 3)
        for src in re.findall(r'<img[^>]+src="([^"]+)"', html):
            if BLOCK and src.startswith('/ads/banners/'):
                continue
            urllib.request.urlopen('/'.join(base[:3]) + src).read()
        print(html.replace('<script>document.body.dataset.js="1"</script>',
                           '<body data-js="1">'))
''')


@contextlib.contextmanager
def quiet():
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        yield


class HelperTest(unittest.TestCase):

    def test_adblock_verdict(self):
        n = 'abc123'
        ad = smoke_test.AD_PATH + '?n=' + n
        control = smoke_test.CONTROL_PATH + '?n=' + n
        self.assertEqual(smoke_test.adblock_verdict([control], n), smoke_test.PASS)
        self.assertEqual(smoke_test.adblock_verdict([control, ad], n), smoke_test.FAIL)
        self.assertEqual(smoke_test.adblock_verdict([ad], n), smoke_test.FAIL)
        self.assertIsNone(smoke_test.adblock_verdict([], n))
        # Requests of an earlier attempt (other nonce) do not count.
        old = smoke_test.AD_PATH + '?n=old'
        self.assertEqual(smoke_test.adblock_verdict([old, control], n), smoke_test.PASS)

    def test_ad_path_matches_a_bundled_easylist_rule(self):
        # The smoke test relies on this exact rule; a list update that drops
        # it must change AD_PATH too.
        rules = EASYLIST.read_text(encoding='utf-8').splitlines()
        self.assertIn('/ads/banners/*$image', rules)
        self.assertTrue(smoke_test.AD_PATH.startswith('/ads/banners/'))
        self.assertTrue(smoke_test.AD_PATH.endswith('.png'))  # served as an image
        self.assertNotIn('ads/banners', smoke_test.CONTROL_PATH)

    def test_adblock_page_uses_nonce_on_both_images(self):
        page = smoke_test.adblock_page('n0nce')
        self.assertIn(smoke_test.AD_PATH + '?n=n0nce', page)
        self.assertIn(smoke_test.CONTROL_PATH + '?n=n0nce', page)

    def test_switches(self):
        cmd = smoke_test.cli_command('chrome.exe', 'p', 'about:blank', 'dump-dom')
        self.assertIn('--user-data-dir=p', cmd)
        self.assertIn('--no-first-run', cmd)
        self.assertEqual(cmd[-1], 'about:blank')
        for bad in smoke_test.FORBIDDEN_SWITCHES:
            self.assertNotIn(bad, cmd)
            with self.assertRaises(ValueError):
                smoke_test.check_switches(['--headless', bad])
        with self.assertRaises(ValueError):
            smoke_test.cli_command('chrome.exe', 'p', 'about:blank', 'other')
        shot = smoke_test.cli_command('chrome.exe', 'p', 'u', 'screenshot', 'x.png')
        self.assertIn('--screenshot=x.png', shot)

    def test_ntp_ok(self):
        self.assertTrue(smoke_test.ntp_ok({'page': True, 'searchBox': 2}))
        self.assertFalse(smoke_test.ntp_ok({'page': True, 'searchBox': 0}))
        self.assertFalse(smoke_test.ntp_ok({}))
        self.assertTrue(smoke_test.ntp_ok('<main id="page"><div id="searchBox">'))
        self.assertFalse(smoke_test.ntp_ok('<html></html>'))

    def test_summary(self):
        results = smoke_test.to_results({
            'launch': (smoke_test.PASS, 'ok'),
            'adblock': (smoke_test.FAIL, 'a|b', 'shot.png'),
        })
        self.assertEqual([r['name'] for r in results], list(smoke_test.CHECKS))
        self.assertEqual(results[1]['status'], smoke_test.SKIP)
        text = smoke_test.summarize(results, 'cli', 'chrome.exe')
        self.assertIn('1 of 6 checks passed', text)
        self.assertIn('| adblock | FAIL | a\\|b |', text)
        self.assertIn('**Failed:** adblock', text)
        self.assertIn('never blocks', text)

    def test_run_checks_isolates_errors(self):
        def boom():
            raise RuntimeError('page crashed\nmore')
        checks = {name: (lambda: (smoke_test.PASS, 'ok')) for name in smoke_test.CHECKS}
        checks['new_tab'] = boom
        res = {}
        with quiet():
            smoke_test.run_checks(checks, res)
        self.assertEqual(res['new_tab'], (smoke_test.FAIL, 'error: page crashed'))
        self.assertEqual(res['version'][0], smoke_test.PASS)  # later checks still ran
        # A failed launch skips everything else.
        checks['launch'] = boom
        res = {}
        with quiet():
            smoke_test.run_checks(checks, res)
        self.assertEqual(list(res), ['launch'])
        statuses = [r['status'] for r in smoke_test.to_results(res)]
        self.assertEqual(statuses, [smoke_test.FAIL] + [smoke_test.SKIP] * 5)

    def test_server_records_hits(self):
        server = smoke_test.TestServer()
        try:
            body = urllib.request.urlopen(server.base + '/index.html').read().decode()
            self.assertIn(smoke_test.LOCAL_TITLE, body)
            png = urllib.request.urlopen(server.base + '/x/y.png?n=1').read()
            self.assertEqual(png[:4], b'\x89PNG')
            with self.assertRaises(urllib.error.HTTPError):
                urllib.request.urlopen(server.base + '/missing')
            self.assertEqual(server.snapshot(), ['/index.html', '/x/y.png?n=1', '/missing'])
        finally:
            server.close()

    def test_unpack(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            art = tmp / 'dl'
            art.mkdir()
            with zipfile.ZipFile(art / 'orbverse_1_portable_x64.zip', 'w') as zf:
                zf.writestr('Orbverse/chrome.exe', 'x')
                zf.writestr('Orbverse Portable.cmd', 'x')
            exe, driver = smoke_test.unpack(art, tmp / 'w')
            self.assertEqual(exe.name, 'chrome.exe')
            self.assertIsNone(driver)
            with zipfile.ZipFile(art / 'orbverse_1_chromedriver_x64.zip', 'w') as zf:
                zf.writestr('chromedriver.exe', 'x')
            _, driver = smoke_test.unpack(art, tmp / 'w2')
            self.assertEqual(driver.name, 'chromedriver.exe')
            with self.assertRaises(FileNotFoundError):
                smoke_test.unpack(tmp / 'nothing', tmp / 'w3')


@unittest.skipIf(os.name == 'nt', 'fake browser is a POSIX script')
class CliFlowTest(unittest.TestCase):
    """Whole main() with the cli driver against a fake chrome.exe."""

    def setUp(self):
        self._delay = smoke_test.ADBLOCK_RETRY_DELAY
        smoke_test.ADBLOCK_RETRY_DELAY = 0
        self._summary = os.environ.pop('GITHUB_STEP_SUMMARY', None)

    def tearDown(self):
        smoke_test.ADBLOCK_RETRY_DELAY = self._delay
        if self._summary is not None:
            os.environ['GITHUB_STEP_SUMMARY'] = self._summary

    def run_fake(self, block):
        tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, tmp, True)
        exe = tmp / 'chrome'
        exe.write_text(FAKE_CHROME.format(python=sys.executable, block=block))
        exe.chmod(0o755)
        summary = tmp / 'step_summary.md'
        os.environ['GITHUB_STEP_SUMMARY'] = str(summary)
        try:
            with quiet():
                code = smoke_test.main(['--exe', str(exe), '--out', str(tmp / 'out'),
                                        '--force-cli'])
        finally:
            os.environ.pop('GITHUB_STEP_SUMMARY', None)
        data = json.loads((tmp / 'out' / 'results.json').read_text())
        return code, data, tmp, summary.read_text()

    def test_all_pass_when_blocked(self):
        code, data, tmp, summary = self.run_fake(block=True)
        self.assertEqual(code, 0)
        status = {r['name']: r['status'] for r in data['results']}
        self.assertEqual(status, {c: 'pass' for c in smoke_test.CHECKS}, data)
        self.assertEqual(data['driver'], 'cli')
        self.assertTrue((tmp / 'out' / '5-adblock.png').exists())
        self.assertIn('6 of 6 checks passed', summary)

    def test_adblock_fails_when_not_blocked_but_exit_is_zero(self):
        code, data, _, summary = self.run_fake(block=False)
        self.assertEqual(code, 0)
        adblock = next(r for r in data['results'] if r['name'] == 'adblock')
        self.assertEqual(adblock['status'], 'fail')
        self.assertIn('attempt {}'.format(smoke_test.ADBLOCK_ATTEMPTS), adblock['detail'])
        self.assertIn('**Failed:** adblock', summary)

    def test_missing_binary_reports_and_exits_zero(self):
        with tempfile.TemporaryDirectory() as tmp:
            with quiet():
                code = smoke_test.main(['--artifact-dir', tmp, '--out', tmp + '/out'])
            self.assertEqual(code, 0)
            data = json.loads(Path(tmp, 'out', 'results.json').read_text())
            self.assertEqual(data['results'][0]['status'], 'fail')
            self.assertIn('portable', data['results'][0]['detail'])
            with quiet():
                code = smoke_test.main(['--artifact-dir', tmp, '--out', tmp + '/out2',
                                        '--strict'])
            self.assertEqual(code, 1)


def job_block(text, name):
    m = re.search(r'^  {}:\n(.*?)(?=^  [a-z0-9-]+:\n|\Z)'.format(re.escape(name)),
                  text, re.S | re.M)
    return m.group(1) if m else None


class WorkflowTest(unittest.TestCase):

    def setUp(self):
        self.build = BUILD.read_text()

    def test_smoke_job_never_blocks_release(self):
        smoke = job_block(self.build, 'smoke')
        self.assertIsNotNone(smoke, 'smoke job missing: run scripts/gen_workflow.py')
        self.assertIn('    needs: complete\n', smoke)
        self.assertIn('    continue-on-error: true\n', smoke)
        self.assertIn('python scripts/smoke_test.py --artifact-dir dl --out smoke', smoke)
        self.assertIn('name: orbverse-smoke', smoke)
        self.assertIn('if: always()', smoke)
        self.assertNotIn('--strict', smoke)
        release = job_block(self.build, 'release')
        self.assertIn('    needs: complete\n', release)
        self.assertNotIn('smoke', release)
        # The smoke job only reads the artifact: no write permissions.
        self.assertNotIn('permissions', smoke)

    def test_stage_passes_ninja_jobs_variable(self):
        self.assertEqual(self.build.count(
            'ORBVERSE_NINJA_JOBS: ${{ vars.ORBVERSE_NINJA_JOBS }}'), 17)  # 16 stages + check_only job
        self.assertIn('ORBVERSE_NINJA_JOBS', gen_workflow.STAGE)

    def test_stage_action_defaults_to_four_jobs(self):
        js = STAGE_JS.read_text()
        self.assertIn('const DEFAULT_NINJA_JOBS = 4;', js)
        self.assertIn("['build.py', '--ci', '-j', String(jobs),", js)
        self.assertNotIn("'-j', '2'", js)

    def test_concurrent_links_not_set_with_thin_lto(self):
        # build/toolchain/concurrent_links.gni (159):
        #   assert(!use_thin_lto, "can't explicitly set concurrent_links with thinlto")
        # With ThinLTO it computes 1 link at a time on a 16 GB runner itself.
        flags = (ROOT / 'flags.orbverse.gn').read_text()
        self.assertIn('use_thin_lto = true', flags)
        self.assertIsNone(re.search(r'^\s*concurrent_links\s*=', flags, re.M))


if __name__ == '__main__':
    unittest.main()
