#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of seeding the build cache from a failed run
(scripts/build_seed.py, build_cache.py seed-install / restore --seed).

A fake "old run" tree is built like the relay did before the cache existed
(upstream patch, ORBVERSE v1, domain substitution, NO orbverse-cache), a
seed is generated for it, installed and restored for commit v2; the result
must equal a full build of v2 byte for byte, with old mtimes kept for
unchanged files. Needs: python3, GNU patch, the ungoogled-chromium submodule.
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
import build_seed
import orbverse_patchlib as lib
import test_build_cache as tbc

ROOT = Path(__file__).resolve().parent.parent
SEED_FILE = ROOT / 'build-seed' / 'run-52291526052.tar.xz'
OLD = tbc.OLD
IMAGE = '20261213.394'
VS = '17.14.37930.15'
ENV_OK = {'ImageVersion': IMAGE + '.1'}

# An "ungoogled" patch section on b.cc, applied before ORBVERSE.
UPSTREAM_PATCH = textwrap.dedent('''\
    --- a/chrome/b.cc
    +++ b/chrome/b.cc
    @@ -1,2 +1,3 @@
     int b = 1;
     int b2 = 2;
    +int b_ungoogled = 3;
    ''')
# A CRLF file (e.g. a .ts file checked out with core.autocrlf=true) that only
# v2 touches.
CRLF_FILE = 'chrome/resources/page.ts'
CRLF_CONTENT = b'let a = 1;\r\nlet b = 2;\r\n'


def sections():
    import check_patches  # pylint: disable=import-outside-toplevel
    return [('ungoogled/x.patch', s) for s in check_patches.split_patch(UPSTREAM_PATCH)]


def v2_repo(base):
    v2_patches = {
        'a.patch': tbc.V1_PATCHES['a.patch'].replace('orbverse"', 'orbverse2"'),
        'ts.patch': ('--- a/{0}\n+++ b/{0}\n@@ -1,2 +1,2 @@\n let a = 1;\n-let b = 2;\n'
                     '+let b = 3;\n').format(CRLF_FILE),
    }
    v2_src = {'chrome/orbverse/keep.cc': 'keep\n', 'chrome/orbverse/new2.cc': 'new2\n'}
    return tbc.make_repo(base, v2_patches, v2_src, tbc.V1_BRAND)


def upstream_start(union, crlf_file=CRLF_CONTENT):
    start = {rel: None for rel in union}
    for rel, text in tbc.UPSTREAM.items():
        if rel in start:
            start[rel] = text.encode('utf-8') if isinstance(text, str) else text
    start[CRLF_FILE] = crlf_file
    return start


def fresh_tree(tree, patch_mode):
    """Upstream checkout + upstream patch (before ORBVERSE), whole tree."""
    if tree.exists():
        shutil.rmtree(tree)
    for rel, text in tbc.UPSTREAM.items():
        tbc.write(tree / rel, text)
    tbc.write(tree / CRLF_FILE, CRLF_CONTENT)
    for _label, sec in sections():
        build_seed.apply_patch_text(tree, sec.text, patch_mode)


# Patch mode of the fake runner: MSYS2 patch.exe (reads CRLF files as LF).
MODE = 'msys'


def emulated_apply(tree, root, _patch_bin):
    """build_cache.restore's apply step with MODE (stands in for patch.exe)."""
    build_seed.apply_orbverse_emulated(Path(tree), Path(root), MODE)
    (Path(tree) / '.orbverse_applied').write_text('1.0\n')


def old_run_tree(repo, tree, patch_mode=MODE):
    """What the relay produced before the cache existed (no orbverse-cache)."""
    fresh_tree(tree, patch_mode)
    build_seed.apply_orbverse_emulated(tree, repo, patch_mode)
    build_cache.default_substitute(repo, tree, sorted(
        p.relative_to(tree).as_posix() for p in tree.rglob('*') if p.is_file()))
    (tree / '.orbverse_applied').write_text('1.0\n')
    for path in tree.rglob('*'):
        if path.is_file():
            os.utime(path, ns=(OLD, OLD))


def full_build_contents(repo, tree, patch_mode=MODE):
    """A full build of repo, as build.py does it."""
    fresh_tree(tree, patch_mode)
    build_seed.apply_orbverse_emulated(tree, repo, patch_mode)
    build_cache.default_substitute(repo, tree, sorted(
        p.relative_to(tree).as_posix() for p in tree.rglob('*') if p.is_file()))
    (tree / '.orbverse_applied').write_text('1.0\n')
    return tbc.tree_contents(tree)


@unittest.skipIf(tbc.apply_orbverse is None, 'ungoogled-chromium submodule not checked out')
class SeedTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='orbverse-seed-test-'))
        self.repo1 = tbc.make_repo(self.tmp / 'repo1', tbc.V1_PATCHES, tbc.V1_SRC, tbc.V1_BRAND)
        self.repo2 = v2_repo(self.tmp / 'repo2')
        self.build = self.tmp / 'build'
        self.tree = self.build / 'src'
        self.cache = self.build / build_cache.CACHE_DIR
        self.union = sorted(set(lib.orbverse_touched_files(self.repo1)) |
                            set(lib.orbverse_touched_files(self.repo2)))
        self.seed = self.tmp / 'seed.tar.xz'
        self.logs = []

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def make_seed(self, patch_modes=(MODE,), starts=None, old_touched=True):
        starts = starts or {'checkout-lf': upstream_start(self.union)}
        work = self.tmp / 'seedwork'
        work.mkdir(exist_ok=True)
        variants, blobs = build_seed.build_variants(
            starts, {'lf': self.repo1}, sections(), self.union, work,
            patch_modes=patch_modes, log=self.logs.append)
        info = {'run_id': 1, 'orbverse_commit': 'v1sha', 'orbverse_version': '1.0',
                'runner_image': IMAGE, 'visual_studio': VS}
        comps = build_cache.key_components(self.repo1, toolchain={'seed': True})
        return build_seed.write_seed(
            self.seed, info, comps, variants, blobs,
            old_touched=lib.orbverse_touched_files(self.repo1) if old_touched else None)

    def install(self, **kw):
        return build_cache.install_seed(self.seed, self.tree, self.cache, log=self.logs.append,
                                        root=self.repo2, **kw)

    def restore(self, repo, **kw):
        return build_cache.restore(self.tree, self.cache, tbc.components(repo), root=repo,
                                   log=self.logs.append, seed=True, env=ENV_OK,
                                   apply_fn=emulated_apply, **kw)

    def test_seed_restore_matches_full_build(self):
        old_run_tree(self.repo1, self.tree)
        self.make_seed()
        manifest = self.install()
        self.assertEqual(manifest['generation'], 0)
        self.assertEqual(manifest['seed']['variant'], 'checkout-lf+patch-msys+orbverse-lf')
        self.assertEqual(manifest['files']['chrome/orbverse/new1.cc']['pristine'], 'absent')
        self.assertEqual(manifest['files'][CRLF_FILE]['pristine'], 'present')
        # pristine copies: after the upstream patch, before ORBVERSE/domsub
        pristine = (self.cache / 'pristine' / 'chrome/b.cc').read_bytes()
        self.assertIn(b'b_ungoogled', pristine)
        self.assertIn(b'int b = 1;', pristine)

        stats = self.restore(self.repo2, now_ns=OLD + 3600 * 10**9)
        expected = full_build_contents(self.repo2, self.tmp / 'expected' / 'src')
        got = tbc.tree_contents(self.tree)
        self.assertEqual(sorted(got), sorted(expected))
        for rel in expected:
            self.assertEqual(got[rel], expected[rel], rel)
        self.assertEqual(sorted(stats['changed']), ['chrome/a.cc', 'chrome/b.cc', CRLF_FILE])
        self.assertEqual(stats['added'], ['chrome/orbverse/new2.cc'])
        self.assertEqual(stats['removed'], ['chrome/orbverse/new1.cc'])
        for rel in ('chrome/untouched.cc', 'chrome/orbverse/keep.cc', 'chrome/app/icon.png',
                    'out/Default/obj/a.obj', 'chrome/c.cc'):
            self.assertEqual((self.tree / rel).stat().st_mtime_ns, OLD, rel)
        self.assertTrue(any('SEED MODE' in line for line in self.logs))
        new = build_cache.load_manifest(self.cache)
        self.assertEqual(new['generation'], 1)
        self.assertEqual(new['seeded_from']['run_id'], 1)
        self.assertNotIn('seed', new)
        # The finished tree is cached under the CURRENT key like any other.
        build_cache.check_compatible(new, tbc.components(self.repo2))
        # ... and the next run restores it normally (generation 2).
        stats = build_cache.restore(self.tree, self.cache, tbc.components(self.repo1),
                                    root=self.repo1, log=self.logs.append,
                                    apply_fn=emulated_apply)
        self.assertEqual(stats['generation'], 2)
        self.assertEqual(build_cache.load_manifest(self.cache)['seeded_from']['run_id'], 1)

    def test_tampered_tree_is_refused(self):
        old_run_tree(self.repo1, self.tree)
        self.make_seed()
        tbc.write(self.tree / 'chrome/a.cc', 'tampered\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'matches no seed variant'):
            self.install()
        self.assertFalse((self.cache / build_cache.MANIFEST).exists())
        self.assertTrue(any('no match' in line and 'chrome/a.cc' in line for line in self.logs))

    def test_tree_of_other_commit_is_refused(self):
        old_run_tree(self.repo2, self.tree)  # built from v2, seed describes v1
        self.make_seed()
        with self.assertRaises(build_cache.CacheError):
            self.install()

    def test_variant_selected_by_line_endings(self):
        # Old tree built with MSYS-style patching of a CRLF checkout.
        old_run_tree(self.repo1, self.tree, patch_mode='msys')
        crlf_start = upstream_start(self.union)
        crlf_start['chrome/b.cc'] = crlf_start['chrome/b.cc'].replace(b'\n', b'\r\n')
        crlf_tree_b = (self.tree / 'chrome/b.cc').read_bytes()
        self.assertNotIn(b'\r\n', crlf_tree_b)  # msys output is LF
        self.make_seed(patch_modes=('posix', 'msys', 'dos'),
                       starts={'checkout-lf': upstream_start(self.union),
                               'checkout-crlf': crlf_start})
        self.assertTrue(any('drop checkout-crlf+patch-posix' in l for l in self.logs))
        manifest = self.install()
        self.assertIn('patch-', manifest['seed']['variant'])
        self.assertNotIn('patch-dos', manifest['seed']['variant'])

    def test_ambiguous_variants_are_refused(self):
        old_run_tree(self.repo1, self.tree)
        meta = self.make_seed()
        name, entries = next(iter(meta['variants'].items()))
        other = json.loads(json.dumps(entries))
        other['chrome/b.cc']['pristine'] = build_seed.sha256(b'other')
        meta2, blobs2 = build_cache.read_seed(self.seed)
        blobs2[build_seed.sha256(b'other')] = b'other'
        build_seed.write_seed(self.seed, meta2['info'], meta2['components'],
                              {name: entries, 'twin': other}, blobs2)
        with self.assertRaisesRegex(build_cache.CacheError, 'disagree'):
            self.install()

    def test_seed_mode_checks(self):
        old_run_tree(self.repo1, self.tree)
        self.make_seed()
        self.install()
        # A seed manifest is never used outside seed mode ...
        with self.assertRaisesRegex(build_cache.CacheError, 'outside seed mode'):
            build_cache.restore(self.tree, self.cache, tbc.components(self.repo2),
                                root=self.repo2, log=self.logs.append,
                                apply_fn=emulated_apply)
        # ... nor on another toolchain.
        with self.assertRaisesRegex(build_cache.CacheError, 'toolchain mismatch'):
            build_cache.restore(self.tree, self.cache, tbc.components(self.repo2),
                                root=self.repo2, log=self.logs.append, seed=True,
                                env={'ImageVersion': '20270101.1.1'},
                                vs_version_fn=lambda: '17.15.0.0')

    def test_seed_mode_needs_seed_manifest(self):
        tbc.full_build(self.repo1, self.tree, self.cache)
        with self.assertRaisesRegex(build_cache.CacheError, 'seed manifest'):
            self.restore(self.repo1)

    def test_newly_touched_files_without_domsub_cache(self):
        old_run_tree(self.repo1, self.tree)
        self.make_seed()
        self.install()
        # c.cc is in the domain substitution list: its original is unknown.
        repo3 = tbc.make_repo(self.tmp / 'repo3', dict(tbc.V1_PATCHES, **{
            'c.patch': '--- a/chrome/c.cc\n+++ b/chrome/c.cc\n@@ -1 +1 @@\n-int c = 1;\n'
                       '+int c = 5;\n'}), tbc.V1_SRC, tbc.V1_BRAND)
        with self.assertRaisesRegex(build_cache.CacheError, 'domain substitution cache missing'):
            self.restore(repo3)

    def test_newly_touched_unlisted_file_without_domsub_cache(self):
        old_run_tree(self.repo1, self.tree)
        tbc.write(self.tree / 'chrome/d.cc', 'int d = 1;\n')
        os.utime(self.tree / 'chrome/d.cc', ns=(OLD, OLD))
        self.make_seed()
        self.install()
        repo3 = tbc.make_repo(self.tmp / 'repo3', dict(tbc.V1_PATCHES, **{
            'd.patch': '--- a/chrome/d.cc\n+++ b/chrome/d.cc\n@@ -1 +1 @@\n-int d = 1;\n'
                       '+int d = 5;\n'}), tbc.V1_SRC, tbc.V1_BRAND)
        stats = self.restore(repo3)
        self.assertEqual((self.tree / 'chrome/d.cc').read_text(), 'int d = 5;\n')
        self.assertEqual((self.cache / 'pristine' / 'chrome/d.cc').read_text(), 'int d = 1;\n')
        self.assertIn('chrome/d.cc', stats['changed'])

    # --- pristine content from the tree (files untouched at the seed commit)

    def test_untouched_file_mismatch_takes_tree_pristine(self):
        # CRLF_FILE: only v2 touches it; the old run's checkout had other
        # content than the seed's offline fetch (like a DEPS repository file).
        old_run_tree(self.repo1, self.tree)
        tree_content = b'let a = 1;\r\nlet b = 2;\r\nlet extra = 0;\r\n'
        tbc.write(self.tree / CRLF_FILE, tree_content)
        os.utime(self.tree / CRLF_FILE, ns=(OLD, OLD))
        self.make_seed()
        manifest = self.install()
        self.assertEqual(manifest['pristine_from_tree'], [CRLF_FILE])
        self.assertEqual(manifest['seed']['pristine_from_tree'], [CRLF_FILE])
        self.assertTrue(manifest['files'][CRLF_FILE]['pristine_from_tree'])
        self.assertEqual(manifest['files'][CRLF_FILE]['final'], build_seed.sha256(tree_content))
        self.assertEqual((self.cache / 'pristine' / CRLF_FILE).read_bytes(), tree_content)
        self.assertTrue(any('PRISTINE FROM TREE' in l and CRLF_FILE in l for l in self.logs))
        stats = self.restore(self.repo2, now_ns=OLD + 3600 * 10**9)
        self.assertIn(CRLF_FILE, stats['changed'])
        # v2's patch applied to the tree's content (msys patch: LF output).
        self.assertEqual((self.tree / CRLF_FILE).read_bytes(),
                         b'let a = 1;\nlet b = 3;\nlet extra = 0;\n')
        self.assertEqual(build_cache.load_manifest(self.cache)['seeded_from']
                         ['pristine_from_tree'], [CRLF_FILE])

    def test_touched_file_mismatch_is_refused(self):
        old_run_tree(self.repo1, self.tree)
        tbc.write(self.tree / CRLF_FILE, b'other\r\n')       # adoptable alone
        tbc.write(self.tree / 'chrome/b.cc', 'int b = 43;\n')  # touched by v1
        self.make_seed()
        with self.assertRaisesRegex(build_cache.CacheError, 'matches no seed variant'):
            self.install()
        self.assertTrue(any('not adoptable' in l and 'chrome/b.cc' in l and
                            'touched by ORBVERSE at the seed commit' in l for l in self.logs))
        self.assertFalse((self.cache / build_cache.MANIFEST).exists())

    def test_seed_without_old_touched_is_strict(self):
        old_run_tree(self.repo1, self.tree)
        tbc.write(self.tree / CRLF_FILE, b'other\r\n')
        self.make_seed(old_touched=False)
        with self.assertRaisesRegex(build_cache.CacheError, 'matches no seed variant'):
            self.install()
        self.assertTrue(any('seed has no old_touched list' in l for l in self.logs))

    def test_too_many_mismatches_are_refused(self):
        old_run_tree(self.repo1, self.tree)
        tbc.write(self.tree / CRLF_FILE, b'other\r\n')
        # Only v2 adds it: the seed expects it absent from the old tree.
        tbc.write(self.tree / 'chrome/orbverse/new2.cc', 'stray\n')
        self.make_seed()
        with self.assertRaisesRegex(build_cache.CacheError, 'matches no seed variant'):
            self.install(max_from_tree=1)
        self.assertTrue(any('more than 1 differ' in l for l in self.logs))
        manifest = self.install()  # default cap
        self.assertEqual(manifest['pristine_from_tree'],
                         sorted([CRLF_FILE, 'chrome/orbverse/new2.cc']))

    def test_missing_untouched_file_is_refused(self):
        old_run_tree(self.repo1, self.tree)
        (self.tree / CRLF_FILE).unlink()
        self.make_seed()
        with self.assertRaisesRegex(build_cache.CacheError, 'matches no seed variant'):
            self.install()
        self.assertTrue(any('not in the tree' in l for l in self.logs))

    def domsub_case(self, tree_text):
        # chrome/c.cc: in the domain substitution list, untouched at v1, in
        # the seed (as if the current commit touched it).
        self.union = sorted(set(self.union) | {'chrome/c.cc'})
        old_run_tree(self.repo1, self.tree)
        tbc.write(self.tree / 'chrome/c.cc', tree_text)
        self.make_seed()

    def test_domsub_listed_file_without_regex_match_is_adopted(self):
        text = 'int c = 7;\nconst char* kC = "https://9oo91e.qjz9zk/c";\n'
        self.domsub_case(text)
        manifest = self.install()
        self.assertEqual(manifest['pristine_from_tree'], ['chrome/c.cc'])
        self.assertEqual((self.cache / 'pristine' / 'chrome/c.cc').read_text(), text)

    def test_domsub_listed_file_with_regex_match_is_refused(self):
        self.domsub_case('int c = 7;\nconst char* kC = "https://google.com/c";\n')
        with self.assertRaisesRegex(build_cache.CacheError, 'matches no seed variant'):
            self.install()
        self.assertTrue(any('chrome/c.cc (domain regex' in l for l in self.logs))

    def test_tie_prefers_msys(self):
        old_run_tree(self.repo1, self.tree)
        meta = self.make_seed()
        name, entries = next(iter(meta['variants'].items()))
        meta2, blobs2 = build_cache.read_seed(self.seed)
        build_seed.write_seed(self.seed, meta2['info'], meta2['components'],
                              {'a+patch-posix+b': entries, 'z+patch-msys+b': entries}, blobs2,
                              old_touched=meta2['old_touched'])
        self.assertEqual(self.install()['seed']['variant'], 'z+patch-msys+b')


class DomsubSafeTest(unittest.TestCase):
    """build_cache.domsub_safe with ungoogled's real domain_regex.list."""

    @unittest.skipIf(tbc.apply_orbverse is None, 'ungoogled-chromium submodule not checked out')
    def test_real_regex_list(self):
        safe = lambda data: build_cache.domsub_safe(ROOT, data)
        self.assertIsNone(safe(b''))
        self.assertIsNone(safe(b'"https://www.9oo91e.qjz9zk/search?q={searchTerms}"\n'))
        self.assertIsNone(safe(b'{"name": "DuckDuckGo", "url": "https://duckduckgo.com/"}\n'))
        self.assertIsNotNone(safe(b'"https://www.google.com/"'))
        # goo.gl -> goo.gl.qjz9zk matches its own output: not idempotent.
        self.assertIn('matches', safe(b'https://goo.gl.qjz9zk/x'))
        self.assertIsNotNone(safe(b'https://goo.gle.qjz9zk/x'))


class ToolchainCheckTest(unittest.TestCase):
    INFO = {'runner_image': IMAGE, 'visual_studio': VS}

    def test_same_image(self):
        build_cache.check_seed_toolchain(self.INFO, env=ENV_OK, vs_version_fn=lambda: None,
                                         log=lambda _: None)
        build_cache.check_seed_toolchain(self.INFO, env={'ImageVersion': IMAGE},
                                         vs_version_fn=lambda: None, log=lambda _: None)

    def test_other_image_same_visual_studio(self):
        logs = []
        build_cache.check_seed_toolchain(self.INFO, env={'ImageVersion': '20261220.5.1'},
                                         vs_version_fn=lambda: VS, log=logs.append)
        self.assertTrue(any('WARNING' in l for l in logs))

    def test_other_toolchain(self):
        for env, vs in (({'ImageVersion': '20261220.5.1'}, '17.14.1.1'), ({}, None),
                        ({'ImageVersion': IMAGE + '4.1'}, None)):
            with self.assertRaises(build_cache.CacheError):
                build_cache.check_seed_toolchain(self.INFO, env=env, vs_version_fn=lambda v=vs: v,
                                                 log=lambda _: None)


class PatchModeTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.patch = '--- a/f.ts\n+++ b/f.ts\n@@ -1,2 +1,2 @@\n one\n-two\n+TWO\n'

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def run_mode(self, mode, content):
        (self.tmp / 'f.ts').write_bytes(content)
        build_seed.apply_patch_text(self.tmp, self.patch, mode)
        return (self.tmp / 'f.ts').read_bytes()

    def test_modes(self):
        crlf = b'one\r\ntwo\r\n'
        with self.assertRaises(build_seed.SeedError):
            self.run_mode('posix', crlf)
        self.assertEqual(self.run_mode('msys', crlf), b'one\nTWO\n')
        self.assertEqual(self.run_mode('dos', crlf), b'one\r\nTWO\r\n')
        self.assertEqual(self.run_mode('posix', b'one\ntwo\n'), b'one\nTWO\n')
        self.assertEqual(self.run_mode('dos', b'one\ntwo\n'), b'one\r\nTWO\r\n')


class CommittedSeedTest(unittest.TestCase):
    @unittest.skipUnless(SEED_FILE.exists(), 'no committed seed')
    def test_committed_seed_loads(self):
        meta, blobs = build_cache.read_seed(SEED_FILE)
        self.assertEqual(meta['info']['run_id'], 52291526052)
        self.assertTrue(meta['info']['orbverse_commit'].startswith('3b3cd02'))
        self.assertGreaterEqual(len(meta['variants']), 1)
        for entries in meta['variants'].values():
            for rel, entry in entries.items():
                if entry['pristine'] is not None:
                    self.assertIn(entry['pristine'], blobs, rel)
        self.assertLess(SEED_FILE.stat().st_size, 8 * 10**6)
        # seed-install may adopt tree content only for files NOT in this list.
        old_touched = set(meta['old_touched'])
        self.assertGreater(len(old_touched), 100)
        self.assertNotIn('third_party/search_engines_data/resources/definitions/'
                         'prepopulated_engines.json', old_touched)
        for entries in meta['variants'].values():
            self.assertLessEqual(old_touched, set(entries))


class SeedWorkflowTest(unittest.TestCase):
    def setUp(self):
        self.yml = (ROOT / '.github' / 'workflows' / 'build-x64.yml').read_text()
        self.js = (ROOT / '.github' / 'actions' / 'stage' / 'index.js').read_text()

    def test_inputs_and_env(self):
        self.assertIn('seed_from_run:', self.yml)
        self.assertIn('      seed:', self.yml)
        stages = self.yml.count('uses: ./.github/actions/stage') - 1  # minus the check_only job
        self.assertEqual(self.yml.count('ORBVERSE_SEED_FROM_RUN: ${{ inputs.seed_from_run }}'),
                         stages)
        self.assertEqual(self.yml.count('ORBVERSE_SEED: ${{ inputs.seed }}'), stages)
        # A seed file alone must not start a build.
        self.assertNotIn("- 'build-seed/", self.yml)

    def test_stage_action_calls_seed_commands(self):
        self.assertIn("'scripts/build_cache.py', 'seed-install'", self.js)
        self.assertIn("'restore', '--seed'", self.js)
        # build_cache.py decide reads ORBVERSE_SEED_FROM_RUN (restore_source)
        self.assertIn("dec.source === 'seed'", self.js)
        self.assertIn('ORBVERSE_SEED_FROM_RUN', (ROOT / 'scripts' / 'build_cache.py').read_text())
        self.assertEqual(build_cache.restore_source({'ORBVERSE_SEED_FROM_RUN': '52291526052'},
                                                    {})[:2], ('seed', '52291526052'))


if __name__ == '__main__':
    unittest.main()
