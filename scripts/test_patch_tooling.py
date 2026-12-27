#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline self-test of the patch tooling (src-overlay/ and skip-upstream.txt).

Builds a tiny fake repo + fake "upstream Chromium" in a temp dir and runs
check_patches.check() and apply_orbverse.copy_src_overlay() against it.
Needs: python3, GNU patch. No network.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import shutil
import tempfile
import textwrap
import unittest
from pathlib import Path

import check_patches
import orbverse_patchlib as lib

try:
    import apply_orbverse  # needs the ungoogled-chromium submodule
except ImportError:  # pragma: no cover
    apply_orbverse = None


class FakeFetcher:
    """Serves files from a local directory instead of the github mirror."""

    def __init__(self, upstream):
        self.upstream = upstream

    def fetch(self, path, dest, required=True):
        src = self.upstream / path
        if not src.is_file():
            if required:
                raise SystemExit('missing upstream file: ' + path)
            return False
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dest)
        return True

    def exists(self, paths):
        return {p for p in paths if (self.upstream / p).is_file()}


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(textwrap.dedent(text).lstrip('\n'), encoding='utf-8')


def diff_modify(path, before, after, context=('a', 'b')):
    """Minimal one-hunk unified diff replacing line `before` with `after` between context."""
    return ('--- a/{p}\n+++ b/{p}\n@@ -1,3 +1,3 @@\n {c0}\n-{b}\n+{a}\n {c1}\n'
            .format(p=path, c0=context[0], b=before, a=after, c1=context[1]))


def diff_create(path, lines):
    body = ''.join('+{}\n'.format(l) for l in lines)
    return '--- /dev/null\n+++ b/{}\n@@ -0,0 +1,{} @@\n{}'.format(path, len(lines), body)


class Fixture:
    """Fake repo root (with upstream dirs) and fake upstream Chromium tree."""

    def __init__(self, tmp):
        self.root = tmp / 'repo'
        self.upstream = tmp / 'chromium'
        self.work = tmp / 'work'
        # Upstream Chromium at the pinned tag.
        write(self.upstream / 'BUILD.gn', 'a\ndeps = []\nb\n')
        write(self.upstream / 'base/x.cc', 'a\nint x = 0;\nb\n')
        write(self.upstream / 'base/existing.h', 'existing\n')
        uc = self.root / 'ungoogled-chromium'
        ucw = self.root / 'ungoogled-chromium-windows'
        for d in (uc, ucw):
            write(d / 'pruning.list', 'third_party/pruned.bin\n')
            write(d / 'domain_substitution.list', '\n')
        # ungoogled: p1 changes x.cc; p2 (to be skipped) changes x.cc again;
        # p3 only applies on top of p2 (depends on it).
        write(uc / 'patches/p1.patch', diff_modify('base/x.cc', 'int x = 0;', 'int x = 1;'))
        write(uc / 'patches/p2.patch', diff_modify('base/x.cc', 'int x = 1;', 'int x = 2;'))
        write(uc / 'patches/p3.patch', diff_modify('base/x.cc', 'int x = 2;', 'int x = 3;'))
        write(uc / 'patches/series', 'p1.patch\np2.patch\np3.patch\n')
        write(ucw / 'patches/series', '# empty\n')
        write(self.root / 'patches/series', '# empty\n')

    def set_skip(self, *entries):
        write(self.root / lib.SKIP_LIST, '# test\n' + ''.join(e + '\n' for e in entries))

    def set_orb_series(self, patches):
        names = []
        for name, text in patches:
            write(self.root / 'patches' / name, text)
            names.append(name)
        write(self.root / 'patches/series', ''.join(n + '\n' for n in names))

    def add_overlay(self, rel, text):
        write(self.root / lib.SRC_OVERLAY / rel, text)

    def check(self):
        log = []
        failures = check_patches.check(self.root, self.work, FakeFetcher(self.upstream), log.append)
        return failures, '\n'.join(log)


class PatchToolingTest(unittest.TestCase):

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='orbverse-tooling-test-'))
        self.fx = Fixture(self.tmp)

    def tearDown(self):
        shutil.rmtree(self.tmp)

    # --- skip list -------------------------------------------------------
    def test_skip_list_parsing(self):
        self.fx.set_skip('ungoogled-chromium/patches/p3.patch  # why')
        self.assertEqual(lib.load_skip_list(self.fx.root), ['ungoogled-chromium/patches/p3.patch'])
        kept, skipped = lib.upstream_series(self.fx.root, 'ungoogled-chromium/patches')
        self.assertEqual([p.name for p in kept], ['p1.patch', 'p2.patch'])
        self.assertEqual([p.name for p in skipped], ['p3.patch'])

    def test_skip_list_rejects_unknown_and_foreign_entries(self):
        self.fx.set_skip('ungoogled-chromium/patches/gone.patch')
        with self.assertRaises(lib.PatchToolingError):
            lib.upstream_series(self.fx.root, 'ungoogled-chromium/patches')
        failures, log = self.fx.check()
        self.assertTrue(failures)
        self.assertIn('not in ungoogled-chromium/patches/series', log)
        self.fx.set_skip('patches/orbverse/x.patch')
        with self.assertRaises(lib.PatchToolingError):
            lib.load_skip_list(self.fx.root)

    def test_skipping_a_patch_others_depend_on_is_reported(self):
        self.fx.set_skip('ungoogled-chromium/patches/p2.patch')
        failures, log = self.fx.check()
        self.assertTrue(failures)
        self.assertIn('FAIL upstream ungoogled-chromium p3.patch on base/x.cc', log)
        self.assertIn('depend on a skipped patch', log)

    def test_skipping_an_independent_patch_passes(self):
        self.fx.set_skip('ungoogled-chromium/patches/p3.patch')
        failures, log = self.fx.check()
        self.assertEqual(failures, 0, log)
        self.assertIn('skip check: base/x.cc: other upstream patches applied without the '
                      'skipped one: p1.patch, p2.patch', log)

    # --- new files -------------------------------------------------------
    def test_new_files_overlay_created_and_wiring(self):
        self.fx.add_overlay('chrome/browser/orbverse/adblock/foo.cc', 'a\nint foo = 0;\nb\n')
        self.fx.set_orb_series([
            # GN wiring patch against an existing upstream file.
            ('orbverse/a/0001-wire.patch',
             diff_modify('BUILD.gn', 'deps = []', 'deps = [ "//chrome/browser/orbverse" ]')),
            # Patch creating a new file.
            ('orbverse/a/0002-create.patch',
             diff_create('chrome/browser/orbverse/BUILD.gn', ['source_set("orbverse") {', '}'])),
            # Patch editing a src-overlay file.
            ('orbverse/a/0003-edit-new.patch',
             diff_modify('chrome/browser/orbverse/adblock/foo.cc', 'int foo = 0;', 'int foo = 1;')),
        ])
        failures, log = self.fx.check()
        self.assertEqual(failures, 0, log)
        tree = self.fx.work / 'src'
        self.assertIn('int foo = 1;', (tree / 'chrome/browser/orbverse/adblock/foo.cc').read_text())
        self.assertTrue((tree / 'chrome/browser/orbverse/BUILD.gn').is_file())
        self.assertIn('//chrome/browser/orbverse', (tree / 'BUILD.gn').read_text())

    def test_overlay_file_that_exists_upstream_fails(self):
        self.fx.add_overlay('base/existing.h', 'ours\n')
        failures, log = self.fx.check()
        self.assertTrue(failures)
        self.assertIn('FAIL new file base/existing.h already exists upstream', log)

    def test_created_file_that_exists_upstream_fails(self):
        self.fx.set_orb_series([('orbverse/a/0001.patch', diff_create('base/existing.h', ['x']))])
        failures, log = self.fx.check()
        self.assertTrue(failures)
        self.assertIn('FAIL new file base/existing.h already exists upstream', log)

    def test_pruned_new_file_fails(self):
        self.fx.add_overlay('third_party/pruned.bin', 'x\n')
        failures, log = self.fx.check()
        self.assertTrue(failures)
        self.assertIn('is in pruning.list', log)

    @unittest.skipIf(apply_orbverse is None, 'ungoogled-chromium submodule not checked out')
    def test_apply_orbverse_copy_src_overlay(self):
        self.fx.add_overlay('chrome/browser/orbverse/new.cc', 'new\n')
        tree = self.tmp / 'tree'
        (tree / 'base').mkdir(parents=True)
        copied = apply_orbverse.copy_src_overlay(tree, root=self.fx.root)
        self.assertEqual(copied, ['chrome/browser/orbverse/new.cc'])
        self.assertEqual((tree / 'chrome/browser/orbverse/new.cc').read_text(), 'new\n')
        # Second copy: target exists now, so it must fail and copy nothing.
        self.fx.add_overlay('chrome/browser/orbverse/other.cc', 'other\n')
        with self.assertRaises(SystemExit):
            apply_orbverse.copy_src_overlay(tree, root=self.fx.root)
        self.assertFalse((tree / 'chrome/browser/orbverse/other.cc').exists())

    def test_real_repo_config_is_valid(self):
        root = Path(__file__).resolve().parent.parent
        skip = lib.load_skip_list(root)
        skipped = []
        for rel in lib.UPSTREAM_PATCH_DIRS:
            skipped += lib.upstream_series(root, rel, skip)[1]
        self.assertEqual(len(skipped), len(skip))


if __name__ == '__main__':
    unittest.main()
