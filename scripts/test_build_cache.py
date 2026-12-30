#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of the incremental build cache (scripts/build_cache.py).

Fake "Chromium" trees and fake ORBVERSE repos in a temp dir: a full build of
commit v1 is simulated exactly like build.py does it (snapshot, apply,
domain substitution with cache, manifest), then the v1 tree is restored for
commit v2 and must equal a full build of v2 byte for byte, with old mtimes
kept for unchanged files. Needs: python3, GNU patch, the ungoogled-chromium
submodule. No network.
"""

import json
import os
import shutil
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

import build_cache
import orbverse_patchlib as lib

ROOT = Path(__file__).resolve().parent.parent
try:
    import apply_orbverse  # needs the ungoogled-chromium submodule
    sys.path.insert(0, str(ROOT / 'ungoogled-chromium' / 'utils'))
    import domain_substitution
    sys.path.pop(0)
except ImportError:  # pragma: no cover
    apply_orbverse = None

TOOLCHAIN = {'platform': 'test', 'python': '3.12', 'pip_clang': '21.1.7'}
OLD = 1_600_000_000 * 10**9  # mtime of every file of the "cached" tree


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.encode('utf-8') if isinstance(text, str) else text)


# Upstream tree after the ungoogled + windows patches, before ORBVERSE.
UPSTREAM = {
    'BUILD.gn': 'group("all") {}\n',
    'out/Default/args.gn': 'is_official_build = true\n',
    'out/Default/obj/a.obj': 'object code\n',
    'chrome/a.cc': 'int a = 1;\nconst char* kUrl = "https://www.google.com/a";\nint a2 = 2;\n',
    'chrome/b.cc': 'int b = 1;\nint b2 = 2;\n',
    'chrome/c.cc': 'int c = 1;\nconst char* kC = "https://google.com/c";\nint c2 = 2;\n',
    'chrome/untouched.cc': 'const char* kU = "https://google.com/u";\n',
    'chrome/app/icon.png': b'\x89PNG upstream',
}
DOMAIN_LIST = ['chrome/a.cc', 'chrome/c.cc', 'chrome/untouched.cc', 'chrome/b.cc']


def patch_text(path, old, new, context_before, context_after):
    return textwrap.dedent('''\
        --- a/{p}
        +++ b/{p}
        @@ -1,3 +1,3 @@
         {cb}
        -{old}
        +{new}
         {ca}
        ''').format(p=path, old=old, new=new, cb=context_before, ca=context_after)


def make_repo(base, patches, src_overlay, branding, version='1.0'):
    """A fake ORBVERSE repo: patches = {name: text} in series order."""
    if base.exists():
        shutil.rmtree(base)
    write(base / 'orbverse_version.txt', version + '\n')
    write(base / 'ungoogled-chromium' / 'chromium_version.txt', '159.0.1.2\n')
    write(base / 'ungoogled-chromium' / 'flags.gn', 'a=1\n')
    write(base / 'ungoogled-chromium' / 'domain_regex.list', 'google\\.com#9oo91e.qjz9zk\n')
    write(base / 'ungoogled-chromium-windows' / 'flags.windows.gn', 'b=1\n')
    write(base / 'ungoogled-chromium-windows' / 'domain_substitution.list',
          '\n'.join(DOMAIN_LIST) + '\n')
    write(base / 'flags.orbverse.gn', 'c=1\n')
    write(base / 'build.py', '# build\n')
    write(base / 'scripts' / 'orbverse_patchlib.py', '# lib\n')
    series = []
    for name, text in patches.items():
        write(base / 'patches' / 'orbverse' / name, text)
        series.append('orbverse/' + name)
    write(base / 'patches' / 'series', '\n'.join(series) + '\n')
    for rel, text in src_overlay.items():
        write(base / 'src-overlay' / rel, text)
    for rel, data in branding.items():
        write(base / 'branding' / 'overlay' / rel, data)
    return base


def full_build(repo, tree, cache_dir):
    """What build.py does for a fresh CI tree (ORBVERSE part)."""
    if tree.exists():
        shutil.rmtree(tree)
    if cache_dir.exists():
        shutil.rmtree(cache_dir)
    for rel, text in UPSTREAM.items():
        write(tree / rel, text)
    states = build_cache.snapshot_pristine(tree, cache_dir, root=repo)
    apply_orbverse.apply_all(tree, root=repo)
    domain_substitution.apply_substitution(
        repo / build_cache.DOMAIN_REGEX, repo / build_cache.DOMAIN_LIST, tree,
        cache_dir / build_cache.DOMSUB_CACHE)
    build_cache.write_manifest(tree, cache_dir, states, components(repo), root=repo)
    for path in tree.rglob('*'):
        if path.is_file():
            os.utime(path, ns=(OLD, OLD))


def components(repo):
    return build_cache.key_components(repo, toolchain=dict(TOOLCHAIN))


def tree_contents(tree):
    return {p.relative_to(tree).as_posix(): p.read_bytes()
            for p in tree.rglob('*') if p.is_file()}


V1_PATCHES = {
    'a.patch': patch_text('chrome/a.cc', 'const char* kUrl = "https://www.google.com/a";',
                          'const char* kUrl = "https://www.google.com/orbverse";',
                          'int a = 1;', 'int a2 = 2;'),
    'b.patch': patch_text('chrome/b.cc', 'int b = 1;', 'int b = 42;', '', 'int b2 = 2;')
    .replace(' \n-int b = 1;', '-int b = 1;').replace('@@ -1,3 +1,3 @@', '@@ -1,2 +1,2 @@'),
}
V1_SRC = {'chrome/orbverse/new1.cc': 'new1\n', 'chrome/orbverse/keep.cc': 'keep\n'}
V1_BRAND = {'chrome/app/icon.png': b'\x89PNG orbverse'}


@unittest.skipIf(apply_orbverse is None, 'ungoogled-chromium submodule not checked out')
class RestoreTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='orbverse-cache-test-'))
        self.repo1 = make_repo(self.tmp / 'repo1', V1_PATCHES, V1_SRC, V1_BRAND)
        self.build = self.tmp / 'build'
        self.tree = self.build / 'src'
        self.cache = self.build / build_cache.CACHE_DIR
        full_build(self.repo1, self.tree, self.cache)

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def expected(self, repo):
        build = self.tmp / 'expected'
        full_build(repo, build / 'src', build / build_cache.CACHE_DIR)
        return tree_contents(build / 'src')

    def restore(self, repo, **kw):
        logs = []
        stats = build_cache.restore(self.tree, self.cache, components(repo), root=repo,
                                    log=logs.append, **kw)
        return stats, logs

    def test_full_build_recorded_pristine_and_substituted(self):
        manifest = build_cache.load_manifest(self.cache)
        self.assertEqual(manifest['files']['chrome/orbverse/new1.cc']['pristine'], 'absent')
        self.assertEqual(manifest['files']['chrome/a.cc']['pristine'], 'present')
        # pristine = before ORBVERSE and before domain substitution
        self.assertIn(b'google.com/a', (self.cache / 'pristine' / 'chrome/a.cc').read_bytes())
        self.assertIn(b'9oo91e.qjz9zk/orbverse', (self.tree / 'chrome/a.cc').read_bytes())

    def test_same_commit_changes_nothing(self):
        before = tree_contents(self.tree)
        stats, _ = self.restore(self.repo1)
        self.assertEqual(tree_contents(self.tree), before)
        self.assertEqual((stats['changed'], stats['added'], stats['removed']), ([], [], []))
        for path in self.tree.rglob('*'):
            if path.is_file() and path.name != '.orbverse_applied':
                self.assertEqual(path.stat().st_mtime_ns, OLD, path)

    def test_changed_patches_and_overlays_match_full_build(self):
        v2_patches = {
            # a.cc: different change
            'a.patch': V1_PATCHES['a.patch'].replace('orbverse"', 'orbverse2"'),
            # b.patch dropped: b.cc back to upstream
            # c.cc touched for the first time (has a substituted domain)
            'c.patch': patch_text('chrome/c.cc', 'int c = 1;', 'int c = 7;', '',
                                  'const char* kC = "https://google.com/c";')
            .replace(' \n-int c = 1;', '-int c = 1;').replace('@@ -1,3 +1,3 @@',
                                                               '@@ -1,2 +1,2 @@'),
        }
        v2_src = {'chrome/orbverse/keep.cc': 'keep\n', 'chrome/orbverse/new2.cc': 'new2\n'}
        repo2 = make_repo(self.tmp / 'repo2', v2_patches, v2_src, V1_BRAND)
        expected = self.expected(repo2)
        stats, logs = self.restore(repo2, now_ns=OLD + 3600 * 10**9)
        got = tree_contents(self.tree)
        self.assertEqual(sorted(got), sorted(expected))
        for rel in expected:
            self.assertEqual(got[rel], expected[rel], rel)
        self.assertEqual(sorted(stats['changed']), ['chrome/a.cc', 'chrome/b.cc', 'chrome/c.cc'])
        self.assertEqual(stats['added'], ['chrome/orbverse/new2.cc'])
        self.assertEqual(stats['removed'], ['chrome/orbverse/new1.cc'])
        self.assertTrue(any('changed: chrome/c.cc' in line for line in logs))
        # mtimes: unchanged content keeps OLD, changed content is newer
        for rel in ('chrome/untouched.cc', 'chrome/orbverse/keep.cc', 'chrome/app/icon.png',
                    'out/Default/obj/a.obj'):
            self.assertEqual((self.tree / rel).stat().st_mtime_ns, OLD, rel)
        for rel in ('chrome/a.cc', 'chrome/b.cc', 'chrome/c.cc', 'chrome/orbverse/new2.cc'):
            self.assertGreater((self.tree / rel).stat().st_mtime_ns, OLD, rel)
        # c.cc's pristine copy is the pre-substitution upstream content
        self.assertEqual((self.cache / 'pristine' / 'chrome/c.cc').read_bytes(),
                         UPSTREAM['chrome/c.cc'].encode())
        # The new manifest tracks the union, so a third build still resets b.cc.
        manifest = build_cache.load_manifest(self.cache)
        self.assertIn('chrome/b.cc', manifest['files'])
        self.assertIn('chrome/orbverse/new1.cc', manifest['files'])
        self.assertEqual(manifest['generation'], 1)

        # Generation 2: back to v1 must give the v1 full build again.
        expected1 = self.expected(self.repo1)
        self.restore(self.repo1)
        got = tree_contents(self.tree)
        self.assertEqual(got, expected1)

    def test_key_mismatch_is_refused(self):
        repo2 = make_repo(self.tmp / 'repo2', V1_PATCHES, V1_SRC, V1_BRAND)
        write(repo2 / 'flags.orbverse.gn', 'c=2\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'flags'):
            self.restore(repo2)
        other_toolchain = dict(TOOLCHAIN, vc_tools='14.44.1')
        with self.assertRaisesRegex(build_cache.CacheError, 'toolchain'):
            build_cache.restore(self.tree, self.cache,
                                build_cache.key_components(self.repo1, other_toolchain),
                                root=self.repo1, log=lambda _: None)

    def test_tree_not_matching_manifest_is_refused(self):
        write(self.tree / 'chrome/a.cc', 'tampered\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'does not match its manifest'):
            self.restore(self.repo1)

    def test_newly_touched_file_changed_since_full_build_is_refused(self):
        write(self.tree / 'chrome/untouched.cc', 'const char* kU = "x";\n')
        repo2 = make_repo(self.tmp / 'repo2', dict(V1_PATCHES, **{
            'u.patch': '--- a/chrome/untouched.cc\n+++ b/chrome/untouched.cc\n@@ -1 +1 @@\n'
                       '-const char* kU = "https://google.com/u";\n+int u;\n'}), V1_SRC,
            V1_BRAND)
        with self.assertRaisesRegex(build_cache.CacheError, 'changed since the full build'):
            self.restore(repo2)

    def test_failing_patch_raises(self):
        repo2 = make_repo(self.tmp / 'repo2', {'bad.patch': patch_text(
            'chrome/b.cc', 'nope', 'x', 'nope', 'nope')}, V1_SRC, V1_BRAND)
        with self.assertRaises(Exception):
            self.restore(repo2)

    def test_missing_manifest_is_refused(self):
        (self.cache / build_cache.MANIFEST).unlink()
        with self.assertRaisesRegex(build_cache.CacheError, 'no manifest'):
            self.restore(self.repo1)


class ManifestTest(unittest.TestCase):
    def test_key_changes_with_every_component(self):
        tmp = Path(tempfile.mkdtemp())
        try:
            repo = make_repo(tmp / 'r', {}, {}, {})
            base = build_cache.key_components(repo, dict(TOOLCHAIN))
            key = build_cache.cache_key(base)
            for rel in ('ungoogled-chromium/flags.gn', 'ungoogled-chromium-windows/x.patch',
                        'flags.orbverse.gn', 'build.py', 'patches/skip-upstream.txt',
                        'scripts/orbverse_patchlib.py'):
                path = repo / rel
                saved = path.read_bytes() if path.exists() else None
                write(path, 'changed\n')
                self.assertNotEqual(
                    build_cache.cache_key(build_cache.key_components(repo, dict(TOOLCHAIN))),
                    key, rel)
                if saved is None:
                    path.unlink()
                else:
                    path.write_bytes(saved)
            self.assertEqual(
                build_cache.cache_key(build_cache.key_components(repo, dict(TOOLCHAIN))), key)
            # ORBVERSE patches and overlays are NOT part of the key.
            write(repo / 'patches' / 'orbverse' / 'x.patch', 'x')
            write(repo / 'src-overlay' / 'a.cc', 'x')
            self.assertEqual(
                build_cache.cache_key(build_cache.key_components(repo, dict(TOOLCHAIN))), key)
            self.assertNotEqual(build_cache.cache_key(build_cache.key_components(
                repo, dict(TOOLCHAIN, windows_sdks=['10.0.1']))), key)
            name = build_cache.artifact_name(base)
            self.assertTrue(name.startswith('build-cache-159.0.1.2-'), name)
        finally:
            shutil.rmtree(tmp)

    def test_python_bytecode_is_not_part_of_the_key(self):
        # Run 52807302305: `restore` hashed ungoogled-chromium before its
        # domain substitution imported ungoogled-chromium/utils, `name` after
        # (utils/__pycache__ present): "cache key differs in: ungoogled_chromium".
        tmp = Path(tempfile.mkdtemp())
        try:
            repo = make_repo(tmp / 'r', {}, {}, {})
            write(repo / 'ungoogled-chromium' / 'utils' / 'domain_substitution.py', 'x = 1\n')
            write(repo / 'ungoogled-chromium' / '.git', 'gitdir: ../.git/modules/uc\n')
            key = build_cache.cache_key(build_cache.key_components(repo, dict(TOOLCHAIN)))
            for rel in ('ungoogled-chromium/utils/__pycache__/domain_substitution.cpython-312.pyc',
                        'ungoogled-chromium/utils/__pycache__/x.cpython-312.opt-1.pyc',
                        'ungoogled-chromium/utils/stray.pyc',
                        'ungoogled-chromium-windows/__pycache__/a.pyo',
                        'ungoogled-chromium-windows/.git/HEAD'):
                write(repo / rel, b'\x00bytecode with an mtime')
                self.assertEqual(
                    build_cache.cache_key(build_cache.key_components(repo, dict(TOOLCHAIN))),
                    key, rel)
            # real inputs, also Python sources, still change it
            write(repo / 'ungoogled-chromium' / 'utils' / 'domain_substitution.py', 'x = 2\n')
            self.assertNotEqual(
                build_cache.cache_key(build_cache.key_components(repo, dict(TOOLCHAIN))), key)
        finally:
            shutil.rmtree(tmp)

    def test_key_ignored_path(self):
        for rel in ('.git', '.git/config', 'utils/__pycache__/a.cpython-312.pyc',
                    '__pycache__/x.txt', 'a.pyc', 'b/c.pyo'):
            self.assertTrue(build_cache.key_ignored_path(rel), rel)
        for rel in ('utils/a.py', 'patches/x.patch', 'pycache.txt', 'a.pyc.txt', 'x.gitignore',
                    '.gitignore', 'a/.git_keep'):
            self.assertFalse(build_cache.key_ignored_path(rel), rel)

    def test_check_compatible(self):
        comps = {'schema': 1, 'chromium_version': '1', 'toolchain': {}}
        manifest = {'key': build_cache.cache_key(comps), 'components': comps}
        build_cache.check_compatible(manifest, comps)
        with self.assertRaisesRegex(build_cache.CacheError, 'chromium_version'):
            build_cache.check_compatible(manifest, dict(comps, chromium_version='2'))
        forged = {'key': build_cache.cache_key(dict(comps, x=1)), 'components': comps}
        with self.assertRaises(build_cache.CacheError):
            build_cache.check_compatible(forged, dict(comps, x=1))


class DecideTest(unittest.TestCase):
    def test_default_tries_cache(self):
        self.assertEqual(build_cache.decide({'GITHUB_REF': 'refs/heads/b'}, {})[0], 'try-cache')

    def test_force_input(self):
        self.assertEqual(build_cache.decide({'ORBVERSE_FORCE_FULL_BUILD': 'true'}, {})[0], 'full')
        self.assertEqual(build_cache.decide({}, {'inputs': {'force_full_build': True}})[0],
                         'full')
        self.assertEqual(build_cache.decide({'ORBVERSE_FORCE_FULL_BUILD': 'false'},
                                            {'inputs': {'force_full_build': 'false'}})[0],
                         'try-cache')

    def test_commit_message_token(self):
        event = {'head_commit': {'message': 'Bump patches [Full Build]'}}
        self.assertEqual(build_cache.decide({}, event)[0], 'full')
        event = {'head_commit': {'message': 'x'}, 'commits': [{'message': 'y [full-build]'}]}
        self.assertEqual(build_cache.decide({}, event)[0], 'full')
        event = {'head_commit': {'message': 'full build of nothing'}}
        self.assertEqual(build_cache.decide({}, event)[0], 'try-cache')

    def test_tags_always_full(self):
        mode, reason = build_cache.decide({'GITHUB_REF': 'refs/tags/v1'}, {})
        self.assertEqual(mode, 'full')
        self.assertIn('tag', reason)

    def test_kill_switch(self):
        self.assertEqual(build_cache.decide({'ORBVERSE_BUILD_CACHE': 'off'}, {})[0], 'full')


class PatchPathsTest(unittest.TestCase):
    def test_header_like_lines_inside_hunks(self):
        text = textwrap.dedent('''\
            diff --git a/x/sql.sql b/x/sql.sql
            --- a/x/sql.sql
            +++ b/x/sql.sql
            @@ -1 +1 @@
            --- a/not/a/file
            +++ b/not/a/file
            --- /dev/null
            +++ b/x/new.txt
            @@ -0,0 +1 @@
            +hi
            ''')
        self.assertEqual(lib.patch_paths(text), ['x/sql.sql', 'x/new.txt'])

    def test_counts_default_and_no_newline(self):
        text = ('--- a/q/one\n+++ b/q/one\n@@ -1 +1 @@\n-a\n\\ No newline at end of file\n'
                '+b\n--- a/q/two\t2020-01-01\n+++ b/q/two\t2020-01-01\n@@ -3,2 +3,1 @@\n'
                ' c\n-d\n')
        self.assertEqual(lib.patch_paths(text), ['q/one', 'q/two'])

    def test_rename_and_delete(self):
        text = '--- a/old/name\n+++ b/new/name\n@@ -1 +1 @@\n-a\n+b\n' \
               '--- a/gone\n+++ /dev/null\n@@ -1 +0,0 @@\n-x\n'
        self.assertEqual(lib.patch_paths(text), ['old/name', 'new/name', 'gone'])

    def test_binary_and_truncated_refused(self):
        with self.assertRaises(lib.PatchToolingError):
            lib.patch_paths('diff --git a/x b/x\nGIT binary patch\nliteral 1\n')
        with self.assertRaises(lib.PatchToolingError):
            lib.patch_paths('--- a/x/y\n+++ b/x/y\n@@ -1,3 +1,3 @@\n a\n')

    def test_real_series_matches_header_scan(self):
        import check_patches  # pylint: disable=import-outside-toplevel
        series = lib.parse_series(ROOT / 'patches')
        touched = set(lib.orbverse_touched_files(ROOT))
        self.assertTrue(set(check_patches.touched_files(series)) <= touched)


class WorkflowTest(unittest.TestCase):
    """The generated relay wires the build cache in (scripts/gen_workflow.py)."""

    def setUp(self):
        self.yml = (ROOT / '.github' / 'workflows' / 'build-x64.yml').read_text()
        self.js = (ROOT / '.github' / 'actions' / 'stage' / 'index.js').read_text()

    def test_force_input_and_permissions(self):
        self.assertIn('force_full_build:', self.yml)
        self.assertIn('actions: write', self.yml)
        self.assertEqual(self.yml.count('ORBVERSE_FORCE_FULL_BUILD: ${{ inputs.force_full_build }}'),
                         self.yml.count('uses: ./.github/actions/stage') - 1)  # minus the check_only job
        self.assertIn("- 'scripts/build_cache.py'", self.yml)

    def test_stage_action_uses_same_names_as_python(self):
        self.assertIn("'build-cache.zip'", self.js)
        self.assertIn('orbverse-cache', self.js)
        self.assertEqual(build_cache.CACHE_DIR, 'orbverse-cache')
        self.assertIn("'scripts/build_cache.py', 'decide'", self.js)
        self.assertIn("'scripts/build_cache.py', 'restore'", self.js)
        self.assertIn("'scripts/build_cache.py', 'name'", self.js)
        # relay state archive carries the cache metadata to the next stage
        self.assertIn('parts.push(CACHE_DIR)', self.js)


class TimeBudgetTest(unittest.TestCase):
    """ninja stops in time to save the relay state (docs/BUILD.md "Time budget")."""

    def setUp(self):
        self.yml = (ROOT / '.github' / 'workflows' / 'build-x64.yml').read_text()
        self.js = (ROOT / '.github' / 'actions' / 'stage' / 'index.js').read_text()

    def test_every_stage_records_job_start_first_and_has_job_limit(self):
        jobs = [j for j in self.yml.split('\n  build-')[1:]]
        self.assertGreater(len(jobs), 1)
        for job in jobs:
            self.assertIn('timeout-minutes: 360', job)
            steps = job.split('    steps:\n', 1)[1]
            first = steps.split('\n      - ')[1] if steps.lstrip().startswith('#') else steps
            self.assertIn('name: Record job start', first.split('\n      - uses:')[0])
            self.assertLess(job.index('ORBVERSE_JOB_START_MS='),
                            job.index('uses: actions/checkout'))

    def test_stage_passes_ninja_deadline(self):
        self.assertIn("'--ninja-deadline'", self.js)
        self.assertIn('const JOB_LIMIT_MIN = 360;', self.js)
        self.assertIn('ORBVERSE_JOB_START_MS', self.js)
        # the timeout exit code still leads to packing + uploading the state
        self.assertIn('retCode === BUILD_TIMEOUT_EXIT_CODE', self.js)
        self.assertIn('const BUILD_TIMEOUT_EXIT_CODE = 124;', self.js)

    def test_ninja_timeout_clamped(self):
        import importlib.util  # pylint: disable=import-outside-toplevel
        try:
            spec = importlib.util.spec_from_file_location('orbverse_build', ROOT / 'build.py')
            build = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(build)
        except ImportError as exc:
            self.skipTest('build.py not importable here: {}'.format(exc))
        hour = 3600
        self.assertEqual(build._BUILD_TIMEOUT_EXIT_CODE, 124)  # pylint: disable=protected-access
        timeout = build._ninja_timeout  # pylint: disable=protected-access
        self.assertEqual(timeout(None), 4.5 * hour)  # local / no deadline
        self.assertEqual(timeout(10 * hour, now=0), 4.5 * hour)
        self.assertEqual(timeout(3 * hour, now=0), 3 * hour)
        self.assertEqual(timeout(10 * 60, now=0), 30 * 60)
        self.assertEqual(timeout(0, now=hour), 30 * 60)


if __name__ == '__main__':
    unittest.main()
