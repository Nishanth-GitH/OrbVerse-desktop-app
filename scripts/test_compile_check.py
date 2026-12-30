#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Tests for the compile check (scripts/compile_check.py, check-x64.yml,
build.py --check-only; docs/BUILD.md "Compile check job")."""

import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import build_cache  # pylint: disable=wrong-import-position
import compile_check  # pylint: disable=wrong-import-position
import gen_workflow  # pylint: disable=wrong-import-position
sys.path.pop(0)

CHECK_YML = ROOT / '.github' / 'workflows' / 'check-x64.yml'
BUILD_YML = ROOT / '.github' / 'workflows' / 'build-x64.yml'
INDEX_JS = ROOT / '.github' / 'actions' / 'stage' / 'index.js'

PATCH = '''--- a/chrome/browser/foo.cc
+++ b/chrome/browser/foo.cc
@@ -1 +1 @@
-old
+new
--- a/chrome/browser/foo.h
+++ b/chrome/browser/foo.h
@@ -1 +1 @@
-old
+new
--- a/chrome/browser/foo_mac.mm
+++ b/chrome/browser/foo_mac.mm
@@ -1 +1 @@
-old
+new
--- a/chrome/browser/gone.cc
+++ b/chrome/browser/gone.cc
@@ -1 +1 @@
-old
+new
--- a/chrome/common/foo.mojom
+++ b/chrome/common/foo.mojom
@@ -1 +1 @@
-old
+new
'''

TOOLCHAIN = '''rule cxx
  command = clang-cl ${in}
build obj/chrome/browser/browser/foo.obj: cxx ../../chrome/browser/foo.cc || obj/chrome/browser/browser.inputdeps.stamp
build obj/chrome/browser/browser_test_support/foo.obj: cxx ../../chrome/browser/foo.cc
build obj/chrome/browser/browser/other.obj: cxx ../../chrome/browser/other.cc
build obj/orbverse/new_file.obj: cxx ../../orbverse/new_file.cc
build gen/chrome/common/foo.mojom-module: mojom_parser ../../tools/parser.py | $
    ../../chrome/common/foo.mojom ../../tools/x.py || obj/x.stamp
build gen/chrome/common/foo.mojom.h gen/chrome/common/foo.mojom.cc: mojom_gen $
    gen/chrome/common/foo.mojom-module
subninja clang_x64/toolchain.ninja
'''

HOST = '''build clang_x64/obj/chrome/browser/browser/foo.obj: cxx ../../chrome/browser/foo.cc
'''


class FakeTree:
    """ORBVERSE root (patches/series, src-overlay) + Chromium tree with out/Default."""

    def __init__(self, tmp):
        self.root = Path(tmp) / 'repo'
        (self.root / 'patches' / 'orbverse').mkdir(parents=True)
        (self.root / 'patches' / 'series').write_text('orbverse/a.patch\n')
        (self.root / 'patches' / 'orbverse' / 'a.patch').write_text(PATCH)
        ov = self.root / 'src-overlay' / 'orbverse'
        ov.mkdir(parents=True)
        (ov / 'new_file.cc').write_text('x')
        (ov / 'README.md').write_text('x')
        self.tree = Path(tmp) / 'src'
        for rel in ('chrome/browser/foo.cc', 'chrome/browser/foo.h', 'chrome/browser/foo_mac.mm',
                    'chrome/common/foo.mojom', 'orbverse/new_file.cc', 'orbverse/README.md'):
            (self.tree / rel).parent.mkdir(parents=True, exist_ok=True)
            (self.tree / rel).write_text('x')
        self.out = self.tree / 'out' / 'Default'
        (self.out / 'obj' / 'chrome').mkdir(parents=True)
        (self.out / 'clang_x64').mkdir()
        (self.out / 'build.ninja').write_text('subninja toolchain.ninja\n')
        (self.out / 'toolchain.ninja').write_text(TOOLCHAIN)
        (self.out / 'clang_x64' / 'toolchain.ninja').write_text(HOST)


class SourceListTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.t = FakeTree(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def test_touched_sources_split(self):
        cpp, other = compile_check.touched_sources(self.t.root)
        self.assertEqual(cpp, ['chrome/browser/foo.cc', 'chrome/browser/foo_mac.mm',
                               'chrome/browser/gone.cc', 'orbverse/new_file.cc'])
        self.assertEqual(other, ['chrome/common/foo.mojom'])  # .h and .md skipped

    def test_files_glob(self):
        cpp, other = compile_check.touched_sources(self.t.root, 'orbverse/*, chrome/common/*')
        self.assertEqual(cpp, ['orbverse/new_file.cc'])
        self.assertEqual(other, ['chrome/common/foo.mojom'])

    def test_select_targets(self):
        sel = compile_check.select_targets(self.t.root, self.t.out)
        self.assertEqual(sel['per_source']['chrome/browser/foo.cc'],
                         ['obj/chrome/browser/browser/foo.obj',
                          'obj/chrome/browser/browser_test_support/foo.obj'])
        # Host toolchain edges and untouched sources are left out.
        self.assertNotIn('clang_x64/obj/chrome/browser/browser/foo.obj', sel['targets'])
        self.assertNotIn('obj/chrome/browser/browser/other.obj', sel['targets'])
        self.assertIn('obj/orbverse/new_file.obj', sel['targets'])
        # mojom: implicit input (continuation line) + one hop to the generator.
        self.assertIn('gen/chrome/common/foo.mojom-module', sel['targets'])
        self.assertIn('gen/chrome/common/foo.mojom.h', sel['targets'])
        self.assertEqual(sel['not_built'], ['chrome/browser/foo_mac.mm'])
        self.assertEqual(sel['missing'], ['chrome/browser/gone.cc'])
        self.assertEqual(len(sel['targets']), len(set(sel['targets'])))

    def test_write_check_ninja(self):
        report = Path(self.tmp.name) / 'report.txt'
        sel = compile_check.write_check_ninja(self.t.root, self.t.out, report, log=lambda *_: None)
        text = (self.t.out / compile_check.CHECK_NINJA).read_text()
        self.assertIn('include build.ninja\n', text)
        self.assertIn('build orbverse_check: phony $\n', text)
        for t in sel['targets']:
            self.assertIn('    ' + t, text)
        self.assertFalse(text.rstrip().endswith('$'))
        self.assertIn('chrome/browser/foo_mac.mm', report.read_text())
        # The check file itself is never scanned.
        self.assertEqual(compile_check.select_targets(self.t.root, self.t.out)['targets'],
                         sel['targets'])

    def test_no_targets_raises(self):
        with self.assertRaises(RuntimeError):
            compile_check.write_check_ninja(self.t.root, self.t.out, files_glob='nothing/*',
                                            log=lambda *_: None)

    def test_parse_build_line_escapes(self):
        outs, explicit, implicit = compile_check.parse_build_line(
            'build a$ b.obj | extra: cxx ../../x$:y.cc | dep.h || oo.stamp |@ v')
        self.assertEqual(outs, ['a$ b.obj', 'extra'])
        self.assertEqual(explicit, ['../../x$:y.cc'])
        self.assertEqual(implicit, ['dep.h'])
        self.assertEqual(compile_check.escape('x y:z$'), 'x$ y$:z$$')


class WiringTest(unittest.TestCase):
    def test_generated_file_up_to_date(self):
        self.assertEqual(CHECK_YML.read_text(), gen_workflow.CHECK, 'run scripts/gen_workflow.py')

    def test_separate_from_relay(self):
        yml = gen_workflow.CHECK
        on = yml.split('\non:\n', 1)[1].split('\n\n', 1)[0]
        self.assertIn('workflow_dispatch:', on)
        self.assertNotIn('push:', on)
        self.assertNotIn('workflow_run', on)
        self.assertIn('group: check-x64\n', yml)
        self.assertNotIn('build-x64-', yml)
        self.assertIn('timeout-minutes: 360', yml)
        self.assertIn('runs-on: windows-2022', yml)
        self.assertIn('mode: check', yml)
        self.assertRegex(yml, r'resume_from_run:\n(?:.*\n){0,2}\s+type: string\n\s+required: true')
        self.assertIn('ORBVERSE_RESUME_FROM_RUN: ${{ inputs.resume_from_run }}', yml)
        self.assertIn('ORBVERSE_CHECK_FILES_GLOB: ${{ inputs.files_glob }}', yml)
        self.assertIn('actions: read', yml)
        self.assertNotIn('actions: write', yml)
        # build-x64 carries the check mode only as a dispatch-only job behind
        # check_only, with its own concurrency group; relay jobs skip then.
        build = BUILD_YML.read_text()
        self.assertEqual(build.count('mode: check'), 1)
        self.assertIn("if: ${{ inputs.check_only }}", build)
        self.assertIn("if: ${{ !inputs.check_only && !inputs.ui_shots_from_run }}", build)
        self.assertIn("${{ inputs.check_only && '-check' || '' }}", build)

    def test_check_mode_never_touches_relay_artifacts(self):
        js = INDEX_JS.read_text()
        body = js.split('async function runCheck()', 1)[1].split('\nfunction incrementalHint', 1)[0]
        self.assertIn('restoreResume(runId, token)', body)
        self.assertIn("'--check-only'", body)
        for forbidden in ('deleteArtifact', 'saveState', 'uploadWithRetry', 'produceCache',
                          'STATE_ARTIFACT', 'FINAL_ARTIFACT'):
            self.assertNotIn(forbidden, body)
        self.assertIn("const CHECK_ARTIFACT = 'check-errors';", js)
        self.assertIn('retentionDays: 14', body)
        self.assertIn("if (core.getInput('mode') === 'check')", js)

    def test_build_py_check_lines_do_not_change_cache_key(self):
        text = (ROOT / 'build.py').read_text()
        for line in text.splitlines():
            if 'check_only' in line or 'check-only' in line or 'compile_check' in line \
                    or 'check_files_glob' in line:
                self.assertIn(build_cache.KEY_IGNORE.decode(), line)

    def test_node_syntax(self):
        try:
            subprocess.run(['node', '--check', str(INDEX_JS)], check=True, capture_output=True)
        except FileNotFoundError:
            self.skipTest('node not installed')


if __name__ == '__main__':
    unittest.main()
