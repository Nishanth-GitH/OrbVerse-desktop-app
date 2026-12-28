#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of Orbverse's Widevine support (docs/WIDEVINE.md).

Guards the one hole Orbverse opens in ungoogled-chromium's component-updater
block: the allowlist (only the Widevine CDM), the update URL (must survive
domain substitution, so its file must never be in domain_substitution.list),
the patch series wiring and the GN args (flags.orbverse.gn must not repeat
an arg set upstream: the last value would silently win).
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OVERLAY = ROOT / 'src-overlay'
ALLOWLIST_REL = 'components/update_client/orbverse_update_allowlist.h'
ALLOWLIST = OVERLAY / ALLOWLIST_REL
UPDATE_URL = 'https://update.googleapis.com/service/update2/json'

# kWidevineSha2Hash from chrome/browser/component_updater/
# widevine_cdm_component_installer.cc at Chromium 159.0.8154.112.
WIDEVINE_SHA256 = bytes([
    0xe8, 0xce, 0xcf, 0x42, 0x06, 0xd0, 0x93, 0x49, 0x6d, 0xd9, 0x89,
    0xe1, 0x41, 0x04, 0x86, 0x4a, 0x8f, 0xbd, 0x86, 0x12, 0xb9, 0x58,
    0x9b, 0xfb, 0x4f, 0xbb, 0x1b, 0xa9, 0xd3, 0x85, 0x37, 0xef])

FLAG_FILES = [
    ROOT / 'ungoogled-chromium' / 'flags.gn',
    ROOT / 'ungoogled-chromium-windows' / 'flags.windows.gn',
    ROOT / 'flags.orbverse.gn',
]


def crx_id_from_hash(digest):
    """CRX id: first 16 bytes of the SHA-256, nibbles 0-f mapped to a-p."""
    return ''.join(chr(ord('a') + int(c, 16)) for c in digest[:16].hex())


def gn_args(path):
    args = {}
    for line in path.read_text(encoding='utf-8').splitlines():
        line = line.split('#', 1)[0].strip()
        if not line:
            continue
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.+)$', line)
        if m:
            args.setdefault(m.group(1), []).append(m.group(2).strip())
    return args


class AllowlistTest(unittest.TestCase):

    def setUp(self):
        self.text = ALLOWLIST.read_text(encoding='utf-8')

    def test_widevine_id_matches_installer_hash(self):
        self.assertEqual(crx_id_from_hash(WIDEVINE_SHA256),
                         'oimompecagnajdejgnnjijobebaeigek')
        self.assertIn('"oimompecagnajdejgnnjijobebaeigek"', self.text)

    def test_allowlist_has_only_widevine(self):
        # Widening the allowlist is a privacy decision: update this test,
        # docs/WIDEVINE.md and the Store privacy text together.
        m = re.search(
            r'kOrbverseAllowedUpdateApps\s*=\s*\{(?P<body>[^}]*)\}', self.text)
        self.assertIsNotNone(m)
        entries = [e.strip() for e in m.group('body').split(',') if e.strip()]
        self.assertEqual(entries, ['kOrbverseWidevineCdmAppId'])
        self.assertIn('std::array<std::string_view, 1>', self.text)

    def test_update_url_is_https_google_endpoint(self):
        self.assertIn('"{}"'.format(UPDATE_URL), self.text)
        self.assertNotIn('http://update.', self.text)

    def test_allowlist_not_domain_substituted(self):
        for lst in (ROOT / 'ungoogled-chromium' / 'domain_substitution.list',
                    ROOT / 'ungoogled-chromium-windows' /
                    'domain_substitution.list'):
            if not lst.exists():
                continue
            listed = set(lst.read_text(encoding='utf-8').split())
            self.assertNotIn(ALLOWLIST_REL, listed, lst)

    def test_domain_regex_would_rewrite_url(self):
        # Proves why the file must stay unlisted: the regexes do match.
        regex_list = ROOT / 'ungoogled-chromium' / 'domain_regex.list'
        if not regex_list.exists():
            self.skipTest('ungoogled-chromium submodule not checked out')
        rewritten = UPDATE_URL
        for line in regex_list.read_text(encoding='utf-8').splitlines():
            if not line.strip():
                continue
            pattern, repl = line.split('#', 1)
            rewritten = re.sub(pattern, repl, rewritten)
        self.assertNotEqual(rewritten, UPDATE_URL)
        self.assertIn('qjz9zk', rewritten)

    def test_url_only_in_allowlist(self):
        hits = [p.relative_to(OVERLAY).as_posix()
                for p in OVERLAY.rglob('*') if p.is_file()
                and 'update.googleapis.com' in p.read_text(
                    encoding='utf-8', errors='ignore')]
        self.assertEqual(hits, [ALLOWLIST_REL])


class SeriesTest(unittest.TestCase):

    def test_media_patches_after_their_dependencies(self):
        series = [l.strip() for l in
                  (ROOT / 'patches' / 'series').read_text(
                      encoding='utf-8').splitlines()
                  if l.strip() and not l.startswith('#')]
        media = sorted(p.relative_to(ROOT / 'patches').as_posix()
                       for p in (ROOT / 'patches' / 'orbverse' / 'media')
                       .glob('*.patch'))
        self.assertEqual(len(media), 3)
        # Contiguous and in order, after the adblock and security/0020 lines
        # they share context with (later lanes may follow them).
        start = series.index(media[0])
        self.assertEqual(series[start:start + len(media)], media)
        for dep in ('orbverse/adblock/0009-clear-data-stats.patch',
                    'orbverse/security/0020-privacy-settings-ui.patch'):
            self.assertLess(series.index(dep), start)

    def test_gate_replaces_ungoogled_return(self):
        patch = (ROOT / 'patches' / 'orbverse' / 'media' /
                 '0001-component-updater-widevine-only.patch').read_text(
                     encoding='utf-8')
        self.assertIn('-  return;\n', patch)
        self.assertIn('IsOrbverseUpdateAllowed', patch)
        self.assertIn('kOrbverseComponentUpdateUrl', patch)


class FlagsTest(unittest.TestCase):

    def test_orbverse_does_not_repeat_upstream_args(self):
        # Upstream files may override each other (both set
        # chrome_pgo_phase); flags.orbverse.gn must not repeat any of them.
        upstream = {}
        for path in FLAG_FILES[:-1]:
            if not path.exists():
                self.skipTest('upstream flag files not checked out')
            upstream.update(gn_args(path))
        for name, values in gn_args(FLAG_FILES[-1]).items():
            self.assertEqual(len(values), 1,
                             '{} twice in flags.orbverse.gn'.format(name))
            self.assertNotIn(name, upstream,
                             '{} already set upstream'.format(name))

    def test_widevine_and_codecs(self):
        merged = {}
        for path in FLAG_FILES:
            if not path.exists():
                self.skipTest('upstream flag files not checked out')
            for name, values in gn_args(path).items():
                merged[name] = values[-1]
        self.assertEqual(merged.get('enable_widevine'), 'true')
        self.assertEqual(merged.get('proprietary_codecs'), 'true')
        self.assertEqual(merged.get('ffmpeg_branding'), '"Chrome"')
        self.assertEqual(merged.get('bundle_widevine_cdm'), 'false')
        self.assertEqual(merged.get('enable_cdm_host_verification'), 'false')
        self.assertNotEqual(merged.get('is_chrome_branded'), 'true')


if __name__ == '__main__':
    unittest.main()
