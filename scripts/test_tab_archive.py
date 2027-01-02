#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline checks of the tab archive (docs/TAB-ARCHIVE.md).

  * patches/orbverse/archive/0001-0005 exist and are the last, contiguous,
    in-order block of patches/series (only orbverse/polish/ may follow);
  * they apply in order: every context line of an archive hunk that another
    Orbverse patch adds to the same file comes from a patch earlier in the
    series (scripts/check_patches.py does the real apply against the pinned
    Chromium sources);
  * IDC_ORB_TAB_ARCHIVE (55700) is defined once and no other Orbverse
    command uses that number;
  * every IDS_ the archive code and patches use is in
    orbverse_tab_archive_strings.grdp, and the user-visible words the owner
    approved are exact;
  * the prefs, their choices and default agree between C++ and Settings;
  * every file the BUILD.gn targets list exists, and the archive icon is the
    Lucide drawing listed in components/vector_icons.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import re
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OVERLAY = ROOT / 'src-overlay'
SERIES = ROOT / 'patches' / 'series'
PATCHES = ROOT / 'patches'
ARCHIVE = PATCHES / 'orbverse' / 'archive'
CORE = OVERLAY / 'chrome' / 'browser' / 'orbverse' / 'tab_archive'
VIEWS = OVERLAY / 'chrome' / 'browser' / 'ui' / 'views' / 'orbverse' / 'tab_archive'
GRDP = OVERLAY / 'chrome' / 'app' / 'orbverse_tab_archive_strings.grdp'
ICON = OVERLAY / 'components' / 'vector_icons' / 'orbverse' / 'orbverse_archive.icon'
COMMAND_BAR = (OVERLAY / 'chrome' / 'browser' / 'orbverse' / 'command_bar' /
               'command_bar_actions.cc')
DOC = ROOT / 'docs' / 'TAB-ARCHIVE.md'

EXPECTED = [
    'orbverse/archive/0001-ids-strings-icon.patch',
    'orbverse/archive/0002-build-service-window.patch',
    'orbverse/archive/0003-command-and-menu.patch',
    'orbverse/archive/0004-tab-strip-button.patch',
    'orbverse/archive/0005-performance-settings.patch',
]

# Owner-approved words (spec 2026-12-30).
APPROVED = {
    'IDS_ORB_TAB_ARCHIVE_TEACHING_TITLE': 'Idle tabs are archived',
    'IDS_ORB_TAB_ARCHIVE_TEACHING_BODY':
        "Tabs you haven't used for a while move here. Reopen them anytime.",
    'IDS_ORB_TAB_ARCHIVE_CMDBAR': 'Open tab archive',
    'IDS_ORB_TAB_ARCHIVE_REOPEN_ALL': 'Reopen all',
    'IDS_ORB_TAB_ARCHIVE_CLEAR': 'Clear archive',
    'IDS_ORB_TAB_ARCHIVE_SECTION_TODAY': 'Today',
    'IDS_ORB_TAB_ARCHIVE_SECTION_YESTERDAY': 'Yesterday',
    'IDS_ORB_TAB_ARCHIVE_SECTION_EARLIER': 'Earlier',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_LABEL': 'Archive idle tabs',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_12_HOURS': '12 hours',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_1_DAY': '1 day',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_3_DAYS': '3 days',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_1_WEEK': '1 week',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_NEVER': 'Never',
    'IDS_ORB_SETTINGS_TAB_ARCHIVE_GROUPS': 'Include tabs in groups',
}


def series_entries():
    return [l.strip() for l in SERIES.read_text().splitlines()
            if l.strip() and not l.lstrip().startswith('#')]


def sections(patch_text):
    """(path, [hunk lines]) for each file section of a unified diff."""
    out = []
    path = None
    lines = []
    for line in patch_text.splitlines():
        if line.startswith('+++ '):
            if path:
                out.append((path, lines))
            path = line[4:].split('\t')[0]
            path = path[2:] if path.startswith('b/') else path
            lines = []
        elif path is not None and line[:1] in (' ', '+', '-'):
            if line.startswith('--- '):
                continue
            lines.append(line)
    if path:
        out.append((path, lines))
    return out


def grdp_messages():
    root = ET.parse(GRDP).getroot()
    out = {}
    for message in root.iter('message'):
        out[message.get('name')] = ' '.join(''.join(message.itertext()).split())
    return out


def archive_texts():
    files = list(CORE.glob('*.cc')) + list(CORE.glob('*.h'))
    files += list(VIEWS.glob('*.cc')) + list(VIEWS.glob('*.h'))
    files += list(ARCHIVE.glob('*.patch'))
    return {p: p.read_text(encoding='utf-8') for p in files}


class SeriesTest(unittest.TestCase):

    def test_patches_exist(self):
        for entry in EXPECTED:
            self.assertTrue((PATCHES / entry).is_file(), entry)
        self.assertEqual(
            sorted(p.name for p in ARCHIVE.glob('*.patch')),
            sorted(Path(e).name for e in EXPECTED))

    def test_last_contiguous_block_in_order(self):
        entries = series_entries()
        # Only the later orbverse/polish block may follow the archive block.
        while entries and entries[-1].startswith('orbverse/polish/'):
            entries = entries[:-1]
        self.assertEqual(entries[-len(EXPECTED):], EXPECTED)
        self.assertEqual(
            [e for e in entries if e.startswith('orbverse/archive/')], EXPECTED)

    def test_context_from_earlier_patches(self):
        entries = series_entries()
        # line text -> patches that add it, per file.
        added = {}
        for index, entry in enumerate(entries):
            path = PATCHES / entry
            if not path.is_file():
                continue
            for file_path, lines in sections(
                    path.read_text(encoding='utf-8', errors='replace')):
                for line in lines:
                    if line.startswith('+') and line[1:].strip():
                        added.setdefault((file_path, line[1:]), set()).add(
                            index)
        for entry in EXPECTED:
            own = entries.index(entry)
            for file_path, lines in sections(
                    (PATCHES / entry).read_text(encoding='utf-8')):
                for line in lines:
                    if line[:1] not in (' ', '-') or not line[1:].strip():
                        continue
                    # Lines the patch adds itself elsewhere ("  }") say
                    # nothing about order.
                    by = added.get((file_path, line[1:]), set()) - {own}
                    if by and len(line[1:].strip()) > 3:
                        self.assertTrue(
                            min(by) < own,
                            '%s: context %r of %s is added by a later patch'
                            % (entry, line[1:], file_path))

    def test_hunks_only_touch_expected_files(self):
        allowed_new_upstream = {
            'chrome/browser/ui/views/frame/horizontal_tab_strip_region_view.h',
            'chrome/browser/ui/views/frame/BUILD.gn',
            'chrome/browser/ui/views/tabs/vertical/vertical_tab_strip_top_container.h',
            'chrome/browser/ui/views/tabs/vertical/vertical_tab_strip_top_container.cc',
            'chrome/browser/ui/views/tabs/vertical/BUILD.gn',
        }
        other = set()
        for entry in series_entries():
            if entry.startswith('orbverse/archive/'):
                continue
            path = PATCHES / entry
            if path.is_file():
                other.update(f for f, _ in sections(
                    path.read_text(encoding='utf-8', errors='replace')))
        for entry in EXPECTED:
            for file_path, _ in sections(
                    (PATCHES / entry).read_text(encoding='utf-8')):
                self.assertTrue(
                    file_path in other or file_path in allowed_new_upstream,
                    '%s touches unexpected %s' % (entry, file_path))
                self.assertFalse(file_path.startswith('chrome/browser/orbverse'),
                                 'own code belongs in src-overlay')


class CommandTest(unittest.TestCase):

    def test_command_id_unique(self):
        defines = []
        for path in PATCHES.rglob('*.patch'):
            for m in re.finditer(r'^\+#define (IDC_[A-Z0-9_]+)\s+(\d+)',
                                 path.read_text(errors='replace'), re.M):
                defines.append((m.group(1), int(m.group(2)), path.name))
        ours = [d for d in defines if d[0] == 'IDC_ORB_TAB_ARCHIVE']
        self.assertEqual(len(ours), 1)
        self.assertEqual(ours[0][1], 55700)
        clashes = [d for d in defines
                   if 55700 <= d[1] <= 55719 and d[0] != 'IDC_ORB_TAB_ARCHIVE']
        self.assertEqual(clashes, [])

    def test_command_wired(self):
        text = (ARCHIVE / '0003-command-and-menu.patch').read_text()
        self.assertIn('IsTabArchiveCommand(id)', text)
        self.assertIn('UpdateCommandEnabled(\n+      IDC_ORB_TAB_ARCHIVE', text)
        self.assertIn('IDS_ORB_TAB_ARCHIVE_MENU', text)
        self.assertIn('kOrbverseArchiveIcon', text)
        self.assertIn('IDC_ORB_TAB_ARCHIVE', COMMAND_BAR.read_text())


class StringsTest(unittest.TestCase):

    def test_every_id_defined(self):
        messages = grdp_messages()
        for path, text in archive_texts().items():
            for name in set(re.findall(r'\b(IDS_ORB_(?:SETTINGS_)?TAB_ARCHIVE_'
                                       r'[A-Z0-9_]+)', text)):
                self.assertIn(name, messages, '%s uses %s' % (path.name, name))
        self.assertIn('IDS_ORB_TAB_ARCHIVE_CMDBAR', COMMAND_BAR.read_text())

    def test_approved_words(self):
        messages = grdp_messages()
        for name, words in APPROVED.items():
            self.assertEqual(messages.get(name), words, name)

    def test_grdp_included(self):
        text = (ARCHIVE / '0001-ids-strings-icon.patch').read_text()
        self.assertIn('<part file="orbverse_tab_archive_strings.grdp" />', text)
        self.assertIn('+chrome/app/orbverse_tab_archive_strings.grdp', text)

    def test_settings_strings_registered(self):
        text = (ARCHIVE / '0005-performance-settings.patch').read_text()
        used = set(re.findall(r'\$i18n\{(orbTabArchive[A-Za-z0-9]*)\}', text))
        used |= set(re.findall(r"getString\('(orbTabArchive[A-Za-z0-9]*)'\)",
                               text))
        registered = set(re.findall(r'\{"(orbTabArchive[A-Za-z0-9]*)",', text))
        self.assertTrue(used)
        self.assertEqual(used - registered, set())


class PrefsTest(unittest.TestCase):

    def test_names_agree(self):
        header = (CORE / 'tab_archive_prefs.h').read_text()
        names = dict(re.findall(r'inline constexpr char (k\w+)\[\] =\s*"([^"]+)"',
                                header))
        settings = (ARCHIVE / '0005-performance-settings.patch').read_text()
        self.assertIn("'%s'" % names['kIdleHours'], settings)
        self.assertIn('pref-key="%s"' % names['kIncludeGroups'], settings)
        self.assertIn('prefs::kIdleHours] =\n+      settings_api::PrefType::kNumber',
                      settings)
        for name in names.values():
            self.assertTrue(name.startswith('orbverse.tab_archive.'), name)

    def test_choices_agree(self):
        cc = (CORE / 'tab_archive_prefs.cc').read_text()
        cpp = sorted(int(v) for v in re.findall(r'case (\d+):', cc))
        settings = (ARCHIVE / '0005-performance-settings.patch').read_text()
        ts = sorted(int(v) for v in re.findall(r'\{value: (\d+), label', settings))
        self.assertEqual(cpp, [0, 12, 24, 72, 168])
        self.assertEqual(ts, cpp)
        header = (CORE / 'tab_archive_prefs.h').read_text()
        self.assertIn('kDefaultIdleHours = 24', header)
        self.assertIn('ORB_TAB_ARCHIVE_DEFAULT_HOURS = 24', settings)

    def test_not_synced(self):
        cc = (CORE / 'tab_archive_prefs.cc').read_text()
        self.assertNotIn('SYNCABLE', cc.replace('without SYNCABLE_PREF', ''))


class BuildTest(unittest.TestCase):

    def test_sources_exist(self):
        for build in (CORE / 'BUILD.gn', VIEWS / 'BUILD.gn'):
            text = build.read_text()
            for name in re.findall(r'"([\w./]+\.(?:cc|h))"', text):
                self.assertTrue((build.parent / name).is_file(),
                                '%s lists missing %s' % (build, name))

    def test_icon(self):
        text = ICON.read_text()
        self.assertIn('Lucide "archive"', text)
        self.assertIn('CANVAS_DIMENSIONS, 24', text)
        self.assertIn('ROUND_RECT, 2, 3, 20, 5, 1', text)
        patch = (ARCHIVE / '0001-ids-strings-icon.patch').read_text()
        self.assertIn('"orbverse/orbverse_archive.icon"', patch)

    def test_views_have_metadata(self):
        for path in VIEWS.glob('*.h'):
            text = path.read_text()
            for cls in re.findall(r'class (\w+) : public views::(?:View|Button)\b',
                                  text):
                self.assertIn('METADATA_HEADER(%s' % cls, text)
                cc = path.with_suffix('.cc').read_text()
                self.assertIn('BEGIN_METADATA(%s)' % cls, cc)

    def test_doc(self):
        text = DOC.read_text()
        for word in ('Idle tabs are archived', 'IDC_ORB_TAB_ARCHIVE',
                     'orbverse.tab_archive.idle_hours', 'tab_archive.json'):
            self.assertIn(word, text)


if __name__ == '__main__':
    unittest.main()
