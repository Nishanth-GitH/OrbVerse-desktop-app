#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Tests of scripts/rebrand.py (the "Chromium" -> "Orbverse" string step).

The expected grit ids come from Chromium 159.0.8154.112: the message text in
the .grd and the id of its translation in the German .xtb.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import json
import tempfile
import textwrap
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

import orbverse_patchlib as lib
import rebrand

ROOT = Path(__file__).resolve().parent.parent


class GritIdTest(unittest.TestCase):

    def test_plain_message(self):
        # IDS_ERRORPAGES_SUMMARY_BLOCKED_BY_CLIENT (components_chromium_strings.grd)
        body = '\n        This page has been blocked by Chromium\n      '
        self.assertEqual(rebrand.presentable_content(body),
                         'This page has been blocked by Chromium')
        self.assertEqual(rebrand.message_id(rebrand.presentable_content(body)),
                         '4622039161600275920')

    def test_placeholders_and_entities(self):
        # IDS_VERSION_UI_LICENSE
        body = ('\n        Chromium is made possible by the <ph name="BEGIN_LINK_CHROMIUM">'
                '&lt;a target="_blank" href="$1" aria-description="$3"&gt;</ph>Chromium'
                '<ph name="END_LINK_CHROMIUM">&lt;/a&gt;</ph> open source project and other '
                '<ph name="BEGIN_LINK_OSS">&lt;a target="_blank" href="$2" '
                'aria-description="$3"&gt;</ph>open source software<ph name="END_LINK_OSS">'
                '&lt;/a&gt;</ph>.\n      ')
        self.assertEqual(rebrand.message_id(rebrand.presentable_content(body)),
                         '4365115785552740256')

    def test_meaning(self):
        # IDS_CONTENT_CONTEXT_PASTE (generated_resources.grd)
        body = '\n            &amp;Paste\n          '
        self.assertEqual(
            rebrand.message_id(rebrand.presentable_content(body),
                               "'Paste' menu command in sentence case"),
            '5233736638227740678')

    def test_triple_quotes(self):
        self.assertEqual(rebrand.presentable_content("\n  ''' a b '''\n"), 'a b')


class RebrandTextTest(unittest.TestCase):

    def check(self, before, after, count):
        self.assertEqual(rebrand.rebrand_text(before), (after, count))

    def test_product(self):
        self.check('About Chromium', 'About Orbverse', 1)
        self.check("Chromium's settings", "Orbverse's settings", 1)
        self.check('Relaunch &amp;Chromium', 'Relaunch &amp;Orbverse', 1)
        self.check('Klicke auf das Chromium-Menü', 'Klicke auf das Orbverse-Menü', 1)
        self.check('重新安装Chromium', '重新安装Orbverse', 1)

    def test_project_kept(self):
        for text in ('The Chromium Authors', 'the Chromium open source project',
                     'The Chromium Projects', 'ChromiumOS', 'Chromium OS',
                     'www.chromium.org', 'Chromium.org', 'chromium', 'src/Chromium/x',
                     'Chromium\u00a0OS'):
            self.check(text, text, 0)

    def test_placeholders_untouched(self):
        self.check('<ph name="SITE">$1<ex>The Chromium Projects</ex></ph> by Chromium',
                   '<ph name="SITE">$1<ex>The Chromium Projects</ex></ph> by Orbverse', 1)
        self.check('Chromium <ph name="X" /> Chromium', 'Orbverse <ph name="X" /> Orbverse', 2)

    def test_project_link_kept_in_any_language(self):
        grd = ('Chromium is made possible by the <ph name="BEGIN_LINK_CHROMIUM">&lt;a&gt;</ph>'
               'Chromium<ph name="END_LINK_CHROMIUM">&lt;/a&gt;</ph> open source project.')
        self.check(grd, 'Orbverse' + grd[len('Chromium'):], 1)
        xtb = ('Chromium wird durch das Open-Source-Projekt <ph name="BEGIN_LINK_CHROMIUM" />'
               'Chromium<ph name="END_LINK_CHROMIUM" /> ermöglicht.')
        self.check(xtb, 'Orbverse' + xtb[len('Chromium'):], 1)

    def test_comment_untouched(self):
        self.check('<!-- Chromium --> Chromium', '<!-- Chromium --> Orbverse', 1)


GRD = '''\
<?xml version="1.0" encoding="UTF-8"?>
<grit latest_public_release="0" current_release="1">
  <translations>
    <file path="resources/x_strings_de.xtb" lang="de" />
    <file path="resources/x_strings_iw.xtb" lang="he" />
  </translations>
  <release seq="1">
    <messages fallback_to_english="true">
      <message name="IDS_A" desc="Chromium in a description stays">
        This page has been blocked by Chromium
      </message>
      <message name="IDS_B" desc="d" translateable="false">
        Chromium
      </message>
      <message name="IDS_C" desc="d">
        Unrelated
      </message>
      <message name="IDS_D" desc="d">
        The Chromium Authors
      </message>
      <message name="IDS_E" desc="d">
        About Chromium
      </message>
    </messages>
  </release>
</grit>
'''

XTB = '''\
<?xml version="1.0" ?>
<!DOCTYPE translationbundle>
<translationbundle lang="de">
<translation id="4622039161600275920">Diese Seite wurde von Chromium blockiert</translation>
<translation id="{c}">Nichts</translation>
<translation id="{e}">Über Chromium</translation>
<translation id="{e_new}">Über Orbverse (schon da)</translation>
</translationbundle>
'''


class TreeTest(unittest.TestCase):

    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='orbverse-rebrand-test-'))
        self.root = self.tmp / 'repo'
        self.tree = self.tmp / 'src'
        cfg = {'groups': [{'name': 'x', 'grd': 'app/x_strings.grd',
                           'sources': ['app/x_strings.grd'],
                           'xtb_prefix': 'app/resources/x_strings_', 'langs': ['de', 'iw']}]}
        (self.root / 'branding').mkdir(parents=True)
        (self.root / lib.REBRAND_CONFIG).write_text(json.dumps(cfg))
        (self.tree / 'app' / 'resources').mkdir(parents=True)
        (self.tree / 'app' / 'x_strings.grd').write_text(GRD, encoding='utf-8')
        pid = lambda text: rebrand.message_id(text)  # noqa: E731
        xtb = XTB.format(c=pid('Unrelated'), e=pid('About Chromium'),
                         e_new=pid('About Orbverse'))
        for lang in ('de', 'iw'):
            (self.tree / 'app' / 'resources' / 'x_strings_{}.xtb'.format(lang)).write_text(
                xtb, encoding='utf-8')

    def tearDown(self):
        import shutil
        shutil.rmtree(self.tmp)

    def test_tree(self):
        totals = rebrand.rebrand_tree(self.tree, root=self.root, log=lambda *_: None)
        self.assertEqual(totals['messages'], 3)  # A, B, E (D is the project)
        grd = (self.tree / 'app' / 'x_strings.grd').read_text(encoding='utf-8')
        self.assertIn('blocked by Orbverse', grd)
        self.assertIn('desc="Chromium in a description stays"', grd)
        self.assertIn('The Chromium Authors', grd)
        self.assertIn('About Orbverse', grd)
        ET.fromstring(grd.encode('utf-8'))
        xtb = (self.tree / 'app' / 'resources' / 'x_strings_de.xtb').read_text(encoding='utf-8')
        ET.fromstring(xtb.encode('utf-8'))
        new_a = rebrand.message_id('This page has been blocked by Orbverse')
        self.assertIn('<translation id="{}">Diese Seite wurde von Orbverse blockiert'
                      '</translation>'.format(new_a), xtb)
        self.assertNotIn('4622039161600275920', xtb)
        self.assertIn('Nichts', xtb)
        # E's new id already had a translation: the old one is dropped.
        self.assertNotIn('Über Chromium', xtb)
        self.assertEqual(xtb.count('Über Orbverse (schon da)'), 1)
        self.assertEqual(totals['xtb_files'], 2)
        self.assertEqual(totals['untranslated'], 0)
        # Idempotent.
        again = rebrand.rebrand_tree(self.tree, root=self.root, log=lambda *_: None)
        self.assertEqual(again['files_changed'], 0)

    def test_languages_changed_upstream(self):
        path = self.tree / 'app' / 'x_strings.grd'
        path.write_text(GRD.replace('    <file path="resources/x_strings_iw.xtb" lang="he" />\n',
                                    ''), encoding='utf-8')
        with self.assertRaisesRegex(rebrand.RebrandError, 'translations changed'):
            rebrand.rebrand_tree(self.tree, root=self.root, log=lambda *_: None)

    def test_missing_file(self):
        (self.tree / 'app' / 'resources' / 'x_strings_iw.xtb').unlink()
        with self.assertRaisesRegex(rebrand.RebrandError, 'missing'):
            rebrand.rebrand_tree(self.tree, root=self.root, log=lambda *_: None)
        # A sample run only needs the sampled languages.
        rebrand.rebrand_tree(self.tree, root=self.root, log=lambda *_: None,
                             only_langs=('de',))

    def test_crlf_kept(self):
        path = self.tree / 'app' / 'x_strings.grd'
        path.write_bytes(GRD.replace('\n', '\r\n').encode('utf-8'))
        rebrand.rebrand_tree(self.tree, root=self.root, log=lambda *_: None)
        data = path.read_bytes()
        self.assertNotIn(b'\n', data.replace(b'\r\n', b''))

    def test_touched_files_include_rebrand_targets(self):
        touched = lib.rebrand_files(self.root)
        self.assertEqual(touched, ['app/resources/x_strings_de.xtb',
                                   'app/resources/x_strings_iw.xtb', 'app/x_strings.grd'])
        self.assertEqual(rebrand.target_files(self.root), touched)


class RepoConfigTest(unittest.TestCase):

    def test_config(self):
        cfg = rebrand.load_config(ROOT)
        names = [g['name'] for g in cfg['groups']]
        self.assertEqual(len(names), len(set(names)))
        for group in cfg['groups']:
            self.assertTrue(group['xtb_prefix'].endswith('_'), group['name'])
            self.assertEqual(len(group['langs']), len(set(group['langs'])), group['name'])
            for rel in group['sources'] + [group['grd']]:
                self.assertRegex(rel, r'\.grdp?$')
        touched = set(lib.orbverse_touched_files(ROOT))
        self.assertTrue(set(lib.rebrand_files(ROOT)) <= touched)
        self.assertIn('chrome/app/resources/chromium_strings_de.xtb', touched)
        self.assertIn('components/components_chromium_strings.grd', touched)


if __name__ == '__main__':
    unittest.main()
