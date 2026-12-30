#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of "After a compile error" (docs/BUILD.md): compile error
collection and the stage decision (scripts/build_errors.py), resuming the
saved relay state of a failed run (build_cache.py restore --resume-from,
restore_source), and the cache key ignoring CI-control lines of build.py.

Fake trees as in test_build_cache.py / test_build_seed.py. Needs: python3,
GNU patch, the ungoogled-chromium submodule. No network.
"""

import io
import json
import os
import re
import shutil
import tempfile
import unittest
import unittest.mock
from contextlib import redirect_stdout
from pathlib import Path

import build_cache
import build_errors
import orbverse_patchlib as lib
import test_build_cache as tbc
import test_build_seed as tbs

ROOT = Path(__file__).resolve().parent.parent
OLD = tbc.OLD
LATER = OLD + 7200 * 10**9  # mtime of objects ninja wrote in the failed stage

# Shape of a real stage log (run of 2026-12-29, one failure) plus a second
# failure in the old ninja format and a link error, with Actions timestamps.
LOG = '''\
2026-12-29T23:46:51.0574440Z ninja: Entering directory `out\\Default'
2026-12-29T23:57:29.4537807Z [217/21713] CXX obj/third_party/blink/renderer/core/core/html_anchor_element.obj
2026-12-29T23:57:29.4924115Z FAILED: [code=1] obj/third_party/blink/renderer/core/core/html_anchor_element.obj
2026-12-29T23:57:29.6813063Z ..\\..\\third_party\\llvm-build\\Release+Asserts\\bin\\clang-cl.exe /c ../../third_party/blink/renderer/core/html/html_anchor_element.cc -Wno-error=foo /Foobj/x.obj
2026-12-29T23:57:29.7384779Z ../../third_party/blink/renderer/core/html/html_anchor_element.cc(582,21): error: no member named 'ProtocolIsInHTTPFamily' in 'blink::KURL'
2026-12-29T23:57:29.7411450Z   582 |       completed_url.ProtocolIsInHTTPFamily()) {
2026-12-29T23:57:29.7438989Z 1 error generated.
2026-12-29T23:57:36.0182582Z [218/21713] CXX obj/third_party/blink/renderer/core/core/html_geolocation_element.obj
[219/21713] CXX obj/chrome/browser/orbverse/x.obj
FAILED: obj/chrome/browser/orbverse/x.obj
..\\..\\third_party\\llvm-build\\Release+Asserts\\bin\\clang-cl.exe /c ../../chrome/browser/orbverse/x.cc
In file included from ../../chrome/browser/orbverse/x.cc:5:
../../chrome/browser/orbverse/x.h(3,10): fatal error: 'missing.h' file not found
[220/21713] LINK chromedriver.exe
FAILED: chromedriver.exe
..\\..\\third_party\\llvm-build\\Release+Asserts\\bin\\lld-link.exe /OUT:./chromedriver.exe
lld-link: error: undefined symbol: OrbverseThing
[221/21713] CXX obj/a.obj
ninja: build stopped: cannot make progress due to previous errors.
'''


class ParseTest(unittest.TestCase):
    def test_all_failures_with_first_error_line(self):
        parsed = build_errors.parse_log(LOG.splitlines(keepends=True))
        self.assertEqual([f['target'] for f in parsed['failures']], [
            'obj/third_party/blink/renderer/core/core/html_anchor_element.obj',
            'obj/chrome/browser/orbverse/x.obj', 'chromedriver.exe'])
        self.assertEqual([f['error'] for f in parsed['failures']], [
            "../../third_party/blink/renderer/core/html/html_anchor_element.cc(582,21): error: "
            "no member named 'ProtocolIsInHTTPFamily' in 'blink::KURL'",
            "../../chrome/browser/orbverse/x.h(3,10): fatal error: 'missing.h' file not found",
            'lld-link: error: undefined symbol: OrbverseThing'])
        self.assertEqual(parsed['failures'][0]['code'], '1')
        self.assertEqual(parsed['stopped'], 'cannot make progress due to previous errors.')
        # the block ends at the next progress line
        self.assertFalse(any('html_geolocation' in l for l in parsed['failures'][0]['lines']))

    def test_duplicate_target_listed_once_and_no_error_line(self):
        log = ['FAILED: a.obj', 'cmd /c a', 'something odd happened', '[1/2] CXX b.obj',
               'FAILED: a.obj', 'cmd', 'x.cc(1): error: again', 'FAILED: c.stamp', 'python x.py']
        parsed = build_errors.parse_log(log)
        self.assertEqual([(f['target'], f['error']) for f in parsed['failures']],
                         [('a.obj', 'something odd happened'), ('c.stamp', '')])

    def test_markdown_summary(self):
        parsed = build_errors.parse_log(LOG.splitlines())
        md = build_errors.summary_markdown(parsed, run_id='777')
        self.assertIn('### Compile errors: 3 failed steps', md)
        self.assertIn("* `chromedriver.exe`: `lld-link: error: undefined symbol: OrbverseThing`",
                      md)
        self.assertIn('resume_from_run=777', md)
        self.assertEqual(build_errors.summary_markdown({'failures': [], 'stopped': None}), '')
        many = {'failures': [{'target': 't{}'.format(i), 'error': 'e`x' * 500, 'lines': []}
                             for i in range(build_errors.SUMMARY_MAX_TARGETS + 5)],
                'stopped': None}
        md = build_errors.summary_markdown(many)
        self.assertIn('... and 5 more', md)
        self.assertLess(max(len(l) for l in md.splitlines()), 2 * build_errors.LINE_MAX)


class OutcomeTest(unittest.TestCase):
    """When the relay state is saved and whether the job fails."""

    def setUp(self):
        self.errors = build_errors.parse_log(LOG.splitlines())
        self.none = {'failures': [], 'stopped': None}

    def action(self, code, parsed):
        return build_errors.stage_outcome(code, parsed)[0]

    def test_matrix(self):
        self.assertEqual(self.action(0, self.none), 'finished')
        # timeout: save and continue the relay, with or without errors so far
        self.assertEqual(self.action(124, self.none), 'save-continue')
        self.assertEqual(self.action(124, self.errors), 'save-continue')
        self.assertIn('3 failed', build_errors.stage_outcome(124, self.errors)[1])
        # ninja stopped with errors: save, then fail the job
        self.assertEqual(self.action(125, self.errors), 'save-fail')
        self.assertEqual(self.action(125, self.none), 'save-fail')
        # plain exit 1 whose log shows ninja stopping after FAILED steps
        self.assertEqual(self.action(1, self.errors), 'save-fail')
        # anything else: fail without saving 15+ GB
        self.assertEqual(self.action(1, self.none), 'fail')
        self.assertEqual(self.action(1, {'failures': self.errors['failures'], 'stopped': None}),
                         'fail')

    def test_finish_writes_files_only_with_errors(self):
        tmp = Path(tempfile.mkdtemp())
        try:
            log = tmp / 'stage-build.log'
            log.write_text(LOG, encoding='utf-8')
            res = build_errors.finish(125, log, tmp / 'out', run_id='9')
            self.assertEqual(res, {'action': 'save-fail', 'errors': 3,
                                   'reason': 'ninja stopped with 3 failed step(s)'})
            self.assertIn('resume_from_run=9', (tmp / 'out' / 'compile-errors.md').read_text())
            full = (tmp / 'out' / 'compile-errors.txt').read_text()
            self.assertIn("first error: lld-link: error: undefined symbol", full)
            res = build_errors.finish(124, tmp / 'missing.log', tmp / 'out2')
            self.assertEqual(res['action'], 'save-continue')
            self.assertFalse((tmp / 'out2').exists())
            out = io.StringIO()
            with redirect_stdout(out):
                build_errors.main(['finish', '--exit-code', '0', '--log', str(log), '--out',
                                   str(tmp / 'out3')])
            self.assertEqual(json.loads(out.getvalue())['action'], 'finished')
        finally:
            shutil.rmtree(tmp)

    def test_exit_codes_match_build_py_and_stage_action(self):
        build_py = (ROOT / 'build.py').read_text()
        js = (ROOT / '.github' / 'actions' / 'stage' / 'index.js').read_text()
        self.assertIn('_NINJA_FAILED_EXIT_CODE = {}'.format(build_errors.NINJA_FAILED_EXIT_CODE),
                      build_py)
        self.assertIn('_BUILD_TIMEOUT_EXIT_CODE = {}'.format(
            build_errors.BUILD_TIMEOUT_EXIT_CODE), build_py)
        self.assertIn('const NINJA_FAILED_EXIT_CODE = {};'.format(
            build_errors.NINJA_FAILED_EXIT_CODE), js)
        self.assertIn("ninja_commandline += ['-k', '0']", build_py)


class StageActionTest(unittest.TestCase):
    """The stage action's contract with the workflow and the scripts."""

    def setUp(self):
        self.js = (ROOT / '.github' / 'actions' / 'stage' / 'index.js').read_text()
        self.yml = (ROOT / '.github' / 'workflows' / 'build-x64.yml').read_text()

    def test_failure_saves_state_then_fails(self):
        branch = self.js.split("outcome.action === 'save-fail'", 1)[1].split('} else {', 1)[0]
        self.assertLess(branch.index('saveState(artifact'), branch.index('throw new Error'))
        # the relay contract: same artifact name, finished=false
        self.assertIn("const STATE_ARTIFACT = 'build-artifact';", self.js)
        self.assertIn("core.setOutput('finished', false)", branch)
        self.assertIn("const ERRORS_ARTIFACT = 'compile-errors';", self.js)
        self.assertIn("'scripts/build_errors.py', 'finish'", self.js)
        # a failed stage stops the relay: no stage job runs regardless of its needs
        for job in self.yml.split('\n  build-')[1:]:
            self.assertNotIn('if: always()', job.split('    steps:')[0])

    def test_resume_input_and_restore(self):
        self.assertIn('      resume_from_run:\n', self.yml)
        self.assertIn('ORBVERSE_RESUME_FROM_RUN: ${{ inputs.resume_from_run }}', self.yml)
        self.assertIn("'restore', '--resume-from'", self.js)
        self.assertIn("dec.source === 'resume'", self.js)
        self.assertIn("- 'scripts/build_errors.py'", self.yml)


class RestoreSourceTest(unittest.TestCase):
    def test_sources(self):
        src = build_cache.restore_source
        self.assertEqual(src({}, {})[:2], ('cache', None))
        self.assertEqual(src({'ORBVERSE_SEED_FROM_RUN': '5'}, {})[:2], ('seed', '5'))
        self.assertEqual(src({'ORBVERSE_RESUME_FROM_RUN': ' 7 '}, {})[:2], ('resume', '7'))
        source, run, note = src({'ORBVERSE_RESUME_FROM_RUN': '7',
                                 'ORBVERSE_SEED_FROM_RUN': '5'}, {})
        self.assertEqual((source, run), ('resume', '7'))
        self.assertIn('seed_from_run 5 ignored', note)
        # pushes: workflow env present but empty; dispatch inputs as fallback
        self.assertEqual(src({'ORBVERSE_RESUME_FROM_RUN': '', 'ORBVERSE_SEED_FROM_RUN': ''},
                             {})[0], 'cache')
        self.assertEqual(src({}, {'inputs': {'resume_from_run': '8'}})[:2], ('resume', '8'))

    def test_force_full_build_and_tags_win(self):
        env = {'ORBVERSE_RESUME_FROM_RUN': '7', 'ORBVERSE_FORCE_FULL_BUILD': 'true'}
        self.assertEqual(build_cache.decide(env, {})[0], 'full')
        env = {'ORBVERSE_RESUME_FROM_RUN': '7', 'GITHUB_REF': 'refs/tags/v1'}
        self.assertEqual(build_cache.decide(env, {})[0], 'full')

    def test_cli_decide_reports_source(self):
        old = dict(os.environ)
        try:
            os.environ.pop('GITHUB_EVENT_PATH', None)
            os.environ['ORBVERSE_RESUME_FROM_RUN'] = '42'
            os.environ['ORBVERSE_SEED_FROM_RUN'] = '1'
            out = io.StringIO()
            with redirect_stdout(out):
                build_cache.main(['decide'])
            dec = json.loads(out.getvalue())
            self.assertEqual((dec['source'], dec['run']), ('resume', '42'))
        finally:
            os.environ.clear()
            os.environ.update(old)


def simulate_failed_stage(tree):
    """ninja ran in the failed stage: new objects, nothing in the sources."""
    tbc.write(tree / 'out/Default/obj/new.obj', 'compiled in the failed stage\n')
    os.utime(tree / 'out/Default/obj/new.obj', ns=(LATER, LATER))


@unittest.skipIf(tbc.apply_orbverse is None, 'ungoogled-chromium submodule not checked out')
class ResumeFullLineageTest(unittest.TestCase):
    """State saved by a failed stage of a full (or incremental) build."""

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='orbverse-resume-test-'))
        self.repo1 = tbc.make_repo(self.tmp / 'repo1', tbc.V1_PATCHES, tbc.V1_SRC,
                                   tbc.V1_BRAND)
        self.build = self.tmp / 'build'
        self.tree = self.build / 'src'
        self.cache = self.build / build_cache.CACHE_DIR
        tbc.full_build(self.repo1, self.tree, self.cache)
        simulate_failed_stage(self.tree)
        self.logs = []

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def resume(self, repo, run='42', **kw):
        return build_cache.restore(self.tree, self.cache, tbc.components(repo), root=repo,
                                   log=self.logs.append, resume_from=run, **kw)

    def test_resume_with_fix_matches_full_build(self):
        # The fix: a changed patch (a.cc), b.patch dropped.
        repo2 = tbc.make_repo(self.tmp / 'repo2', {
            'a.patch': tbc.V1_PATCHES['a.patch'].replace('orbverse"', 'orbverse-fixed"')},
            tbc.V1_SRC, tbc.V1_BRAND)
        exp = self.tmp / 'expected'
        tbc.full_build(repo2, exp / 'src', exp / build_cache.CACHE_DIR)
        expected = tbc.tree_contents(exp / 'src')
        expected['out/Default/obj/new.obj'] = b'compiled in the failed stage\n'
        stats = self.resume(repo2, now_ns=LATER + 3600 * 10**9)
        self.assertEqual(tbc.tree_contents(self.tree), expected)
        self.assertEqual(sorted(stats['changed']), ['chrome/a.cc', 'chrome/b.cc'])
        # what ninja built in the failed stage is kept as it is
        self.assertEqual((self.tree / 'out/Default/obj/new.obj').stat().st_mtime_ns, LATER)
        for rel in ('chrome/untouched.cc', 'chrome/orbverse/keep.cc', 'out/Default/obj/a.obj'):
            self.assertEqual((self.tree / rel).stat().st_mtime_ns, OLD, rel)
        # a changed file must be newer than the objects of the failed stage
        self.assertGreater((self.tree / 'chrome/a.cc').stat().st_mtime_ns, LATER)
        manifest = build_cache.load_manifest(self.cache)
        self.assertEqual(manifest['generation'], 1)
        self.assertEqual(manifest['resumed_from']['run_id'], '42')
        self.assertNotIn('seeded_from', manifest)
        self.assertTrue(any('resuming the saved state of failed run 42' in l for l in self.logs))
        build_cache.check_compatible(manifest, tbc.components(repo2))

    def test_fallback_cases_raise(self):
        # key changed since the failed run (e.g. flags): full build
        repo2 = tbc.make_repo(self.tmp / 'repo2', tbc.V1_PATCHES, tbc.V1_SRC, tbc.V1_BRAND)
        tbc.write(repo2 / 'flags.orbverse.gn', 'c=2\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'flags'):
            self.resume(repo2)
        # tracked file differs from the manifest
        tbc.write(self.tree / 'chrome/a.cc', 'tampered\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'does not match its manifest'):
            self.resume(self.repo1)
        # no manifest in the saved state
        (self.cache / build_cache.MANIFEST).unlink()
        with self.assertRaisesRegex(build_cache.CacheError, 'no manifest'):
            self.resume(self.repo1)

    def test_failing_patch_raises(self):
        repo2 = tbc.make_repo(self.tmp / 'repo2', {'bad.patch': tbc.patch_text(
            'chrome/b.cc', 'nope', 'x', 'nope', 'nope')}, tbc.V1_SRC, tbc.V1_BRAND)
        with self.assertRaises(Exception):
            self.resume(repo2)

    def test_cli_resume(self):
        repo = self.repo1
        out = io.StringIO()
        old_tc = build_cache.toolchain_info
        build_cache.toolchain_info = lambda: dict(tbc.TOOLCHAIN)
        try:
            with redirect_stdout(out):
                build_cache.main(['restore', '--root', str(repo), '--build', str(self.build),
                                  '--resume-from', '42'])
        finally:
            build_cache.toolchain_info = old_tc
        self.assertIn('resuming the saved state of failed run 42', out.getvalue())
        self.assertEqual(build_cache.load_manifest(self.cache)['resumed_from']['run_id'], '42')
        with self.assertRaises(SystemExit):
            with redirect_stdout(io.StringIO()), \
                    unittest.mock.patch('sys.stderr', io.StringIO()):
                build_cache.main(['restore', '--build', str(self.build), '--seed',
                                  '--resume-from', '42'])


@unittest.skipIf(tbc.apply_orbverse is None, 'ungoogled-chromium submodule not checked out')
class ResumeSeededLineageTest(unittest.TestCase):
    """A seeded run (seed_from_run) failed on a compile error and saved its
    state; resume_from_run continues it with the fix."""

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='orbverse-resume-seed-test-'))
        self.repo1 = tbc.make_repo(self.tmp / 'repo1', tbc.V1_PATCHES, tbc.V1_SRC,
                                   tbc.V1_BRAND)
        self.repo2 = tbs.v2_repo(self.tmp / 'repo2')
        self.build = self.tmp / 'build'
        self.tree = self.build / 'src'
        self.cache = self.build / build_cache.CACHE_DIR
        self.union = sorted(set(lib.orbverse_touched_files(self.repo1)) |
                            set(lib.orbverse_touched_files(self.repo2)))
        self.seed = self.tmp / 'seed.tar.xz'
        self.logs = []
        # The seeded run: old tree + seed, restored for v2 (generation 1).
        tbs.old_run_tree(self.repo1, self.tree)
        tbs.SeedTest.make_seed(self)
        build_cache.install_seed(self.seed, self.tree, self.cache, log=self.logs.append,
                                 root=self.repo2)
        build_cache.restore(self.tree, self.cache, tbc.components(self.repo2), root=self.repo2,
                            log=self.logs.append, seed=True, env=tbs.ENV_OK,
                            apply_fn=tbs.emulated_apply, now_ns=OLD + 60 * 10**9)
        simulate_failed_stage(self.tree)
        # The fix on top of v2.
        patches = {
            'a.patch': tbc.V1_PATCHES['a.patch'].replace('orbverse"', 'orbverse3"'),
            'ts.patch': ('--- a/{0}\n+++ b/{0}\n@@ -1,2 +1,2 @@\n let a = 1;\n-let b = 2;\n'
                         '+let b = 3;\n').format(tbs.CRLF_FILE),
        }
        self.repo3 = tbc.make_repo(self.tmp / 'repo3', patches,
                                   {'chrome/orbverse/keep.cc': 'keep\n',
                                    'chrome/orbverse/new2.cc': 'new2 fixed\n'}, tbc.V1_BRAND)

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def test_resume_keeps_seed_lineage_without_relaxation(self):
        stats = build_cache.restore(self.tree, self.cache, tbc.components(self.repo3),
                                    root=self.repo3, log=self.logs.append, resume_from='99',
                                    apply_fn=tbs.emulated_apply, now_ns=LATER + 3600 * 10**9)
        expected = tbs.full_build_contents(self.repo3, self.tmp / 'expected' / 'src')
        expected['out/Default/obj/new.obj'] = b'compiled in the failed stage\n'
        got = tbc.tree_contents(self.tree)
        self.assertEqual(sorted(got), sorted(expected))
        for rel in expected:
            self.assertEqual(got[rel], expected[rel], rel)
        self.assertEqual(sorted(stats['changed']), ['chrome/a.cc', 'chrome/orbverse/new2.cc'])
        self.assertEqual(stats['seeded_from'], 1)
        manifest = build_cache.load_manifest(self.cache)
        self.assertEqual(manifest['generation'], 2)
        self.assertEqual(manifest['seeded_from']['run_id'], 1)
        self.assertEqual(manifest['resumed_from']['run_id'], '99')
        self.assertTrue(any('seeded from run 1' in l for l in self.logs))
        # the seed relaxation is not applied again: no SEED MODE line for this restore
        self.assertEqual(sum('SEED MODE' in l for l in self.logs), 1)
        self.assertEqual((self.tree / 'out/Default/obj/new.obj').stat().st_mtime_ns, LATER)

    def name(self, repo):
        """`build_cache.py name` (produceCache) -> (exit code, stdout, stderr)."""
        out, err = io.StringIO(), io.StringIO()
        with unittest.mock.patch.object(build_cache, 'toolchain_info',
                                        lambda: dict(tbc.TOOLCHAIN)), \
                redirect_stdout(out), unittest.mock.patch('sys.stderr', err):
            code = build_cache.main(['name', '--root', str(repo), '--build', str(self.build)])
        return code, out.getvalue(), err.getvalue()

    def test_finished_resumed_seeded_build_is_cached_under_current_key(self):
        # Run 52807302305: resume of a seeded lineage, finished, but
        # produceCache refused: "cache key differs in: ungoogled_chromium".
        build_cache.restore(self.tree, self.cache, tbc.components(self.repo3),
                            root=self.repo3, log=self.logs.append, resume_from='99',
                            apply_fn=tbs.emulated_apply, now_ns=LATER + 3600 * 10**9)
        # build.py and the domain substitution import ungoogled-chromium/utils
        # after the key was computed: bytecode appears in the key directory.
        tbc.write(self.repo3 / 'ungoogled-chromium' / 'utils' / '__pycache__' /
                  'domain_substitution.cpython-312.pyc', b'\xcb\r\r\nmtime')
        code, out, err = self.name(self.repo3)
        self.assertEqual(code, 0, err)
        self.assertEqual(out.strip(), build_cache.artifact_name(tbc.components(self.repo3)))
        manifest = build_cache.load_manifest(self.cache)
        self.assertEqual(manifest['key'], build_cache.cache_key(tbc.components(self.repo3)))
        self.assertEqual(manifest['seeded_from']['run_id'], 1)
        # The check itself is not relaxed: a real input change during the
        # relay still refuses the cache, and says which component and values.
        tbc.write(self.repo3 / 'ungoogled-chromium' / 'patches' / 'new.patch', 'x\n')
        code, out, err = self.name(self.repo3)
        self.assertEqual(code, build_cache.EXIT_NO_CACHE)
        self.assertEqual(out, '')
        self.assertIn('cache key differs in: ungoogled_chromium', err)
        self.assertIn('ungoogled_chromium: manifest "', err)

    def test_key_change_after_seeded_run_falls_back(self):
        tbc.write(self.repo3 / 'flags.orbverse.gn', 'c=9\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'cache key differs in: flags'):
            build_cache.restore(self.tree, self.cache, tbc.components(self.repo3),
                                root=self.repo3, log=self.logs.append, resume_from='99',
                                apply_fn=tbs.emulated_apply)

    def test_seed_manifest_is_not_resumable(self):
        # A state that still carries a generation-0 seed manifest (never
        # restored) must not be taken as a cache without seed mode.
        tbs.old_run_tree(self.repo1, self.tree)
        build_cache.install_seed(self.seed, self.tree, self.cache, log=self.logs.append,
                                 root=self.repo2)
        with self.assertRaisesRegex(build_cache.CacheError, 'seed manifest outside seed mode'):
            build_cache.restore(self.tree, self.cache, tbc.components(self.repo3),
                                root=self.repo3, log=self.logs.append, resume_from='99',
                                apply_fn=tbs.emulated_apply)


class KeyIgnoreTest(unittest.TestCase):
    """CI-control lines of build.py (tagged) do not change the cache key."""

    def test_strip(self):
        tag = build_cache.KEY_IGNORE
        data = b'a\r\nb  ' + tag + b'\r\nc\n'
        self.assertEqual(build_cache.strip_key_ignored(data), b'a\r\nc\n')
        self.assertEqual(build_cache.strip_key_ignored(b'x\ny'), b'x\ny')

    def test_key_components(self):
        tmp = Path(tempfile.mkdtemp())
        try:
            repo = tbc.make_repo(tmp / 'repo', {}, {}, {})
            before = tbc.components(repo)
            tbc.write(repo / 'build.py', '# build\nx = 1  # orbverse-key: ignore\n')
            self.assertEqual(tbc.components(repo), before)
            tbc.write(repo / 'build.py', '# build\nx = 1\n')
            self.assertNotEqual(tbc.components(repo)['build_scripts'], before['build_scripts'])
            # other key files are hashed whole, tag or not
            tbc.write(repo / 'build.py', '# build\n')
            tbc.write(repo / 'flags.orbverse.gn', 'c=1\nd=2  # orbverse-key: ignore\n')
            self.assertNotEqual(tbc.components(repo)['flags'], before['flags'])
        finally:
            shutil.rmtree(tmp)

    def test_real_build_py_without_tagged_lines_is_valid(self):
        data = (ROOT / 'build.py').read_bytes()
        stripped = build_cache.strip_key_ignored(data)
        self.assertNotEqual(stripped, data)
        compile(stripped, 'build.py (key view)', 'exec')
        # Only CI control may be tagged: never GN args, patches or toolchain.
        for line in data.decode('utf-8').splitlines():
            if build_cache.KEY_IGNORE.decode() in line:
                self.assertIsNone(re.search(r'gn_args|args\.gn|apply_|flags|patch|vcvars', line),
                                  line)


if __name__ == '__main__':
    unittest.main()
