#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of the Windows packaging (package.py, packaging/msix/).

The MSIX itself can only be built on Windows; this checks everything that
does not need the Windows SDK: version mapping, manifest rendering, assets,
identity consistency between the install-modes patch and the manifest,
output names and the portable launcher.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import re
import sys
import unittest
import uuid
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'packaging' / 'msix'))
import build_msix  # pylint: disable=wrong-import-position
sys.path.pop(0)

try:
    sys.path.insert(0, str(ROOT))
    import package  # needs the ungoogled-chromium submodule
except ImportError:  # pragma: no cover
    package = None
finally:
    sys.path.pop(0)

NS = {
    'f': 'http://schemas.microsoft.com/appx/manifest/foundation/windows10',
    'uap': 'http://schemas.microsoft.com/appx/manifest/uap/windows10',
    'uap3': 'http://schemas.microsoft.com/appx/manifest/uap/windows10/3',
    'desktop': 'http://schemas.microsoft.com/appx/manifest/desktop/windows10',
    'com': 'http://schemas.microsoft.com/appx/manifest/com/windows10',
    'rescap': ('http://schemas.microsoft.com/appx/manifest/foundation/'
               'windows10/restrictedcapabilities'),
}
INSTALL_MODES_PATCH = (ROOT / 'patches' / 'orbverse' / 'branding' /
                       '0003-install-modes-names.patch')
IDENTITY = {
    'name': 'OrbverseProject.Orbverse',
    'publisher': 'CN=00000000-0000-0000-0000-000000000000',
    'publisher_display_name': 'The Orbverse Project',
}


def _struct_to_guid(text):
    """'{0x9FD83E14, 0x8E3C, 0x4D5B, {0x88, ...}}' -> uuid.UUID"""
    nums = [int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]+)', text)]
    if len(nums) != 11:
        raise ValueError(text)
    data4 = bytes(nums[3:])
    return uuid.UUID(fields=(nums[0], nums[1], nums[2], data4[0], data4[1],
                             int.from_bytes(data4[2:], 'big')))


def _patch_ids(sign):
    """{field: uuid} for the CLSID fields on the +/- side of the patch."""
    lines = [l[1:] for l in INSTALL_MODES_PATCH.read_text().splitlines()
             if l.startswith(sign) and not l.startswith(sign * 3)]
    text = '\n'.join(lines)
    ids = {}
    for field in ('toast_activator_clsid', 'elevator_clsid', 'tracing_service_clsid'):
        m = re.search(r'\.' + field + r' = (\{.*?\}\})', text, re.S)
        if m:
            ids[field] = _struct_to_guid(m.group(1))
    m = re.search(r'L"(\{[0-9A-F-]{36}\})",\s*// Active Setup', text)
    if m:
        ids['active_setup_guid'] = uuid.UUID(m.group(1))
    return ids, text


class MsixVersionTest(unittest.TestCase):

    def test_mapping(self):
        self.assertEqual(build_msix.msix_version('159.0.8154.112-orb1'), '159.8154.11201.0')
        self.assertEqual(build_msix.msix_version('160.0.8200.5-orb12'), '160.8200.512.0')

    def test_monotonic(self):
        order = ['159.0.8154.112-orb1', '159.0.8154.112-orb2', '159.0.8154.130-orb1',
                 '160.0.8200.5-orb1']
        keys = [tuple(int(p) for p in build_msix.msix_version(v).split('.')) for v in order]
        self.assertEqual(keys, sorted(keys))

    def test_rejects(self):
        for bad in ('159.0.8154.112', '159.1.8154.112-orb1', '159.0.8154.112-orb100',
                    '159.0.70000.1-orb1', '159.0.8154.700-orb1'):
            with self.assertRaises(build_msix.MsixError, msg=bad):
                build_msix.msix_version(bad)

    def test_current_version_maps(self):
        version = (ROOT / 'orbverse_version.txt').read_text().strip()
        self.assertTrue(build_msix.msix_version(version).endswith('.0'))


class ManifestTest(unittest.TestCase):

    def setUp(self):
        self.text = build_msix.render_manifest(IDENTITY, '159.8154.11201.0')
        self.root = ET.fromstring(self.text.encode('utf-8'))

    def test_identity(self):
        ident = self.root.find('f:Identity', NS)
        self.assertEqual(ident.get('Name'), IDENTITY['name'])
        self.assertEqual(ident.get('Publisher'), IDENTITY['publisher'])
        self.assertEqual(ident.get('Version'), '159.8154.11201.0')
        self.assertEqual(ident.get('ProcessorArchitecture'), 'x64')
        self.assertEqual(self.root.find('f:Properties/f:DisplayName', NS).text, 'Orbverse')

    def test_escaping(self):
        identity = dict(IDENTITY, publisher='CN=A "B" & C, O=D',
                        publisher_display_name='A & B')
        root = ET.fromstring(build_msix.render_manifest(identity, '1.2.3.0').encode())
        self.assertEqual(root.find('f:Identity', NS).get('Publisher'), 'CN=A "B" & C, O=D')
        self.assertEqual(root.find('f:Properties/f:PublisherDisplayName', NS).text, 'A & B')

    def test_no_markers_left(self):
        self.assertNotRegex(self.text, r'@[A-Z_]+@')
        with self.assertRaises(build_msix.MsixError):
            build_msix.render_manifest(IDENTITY, '1.2.3.0', template='<a>@NOPE@</a>')

    def test_application(self):
        app = self.root.find('f:Applications/f:Application', NS)
        self.assertEqual(app.get('EntryPoint'), 'Windows.FullTrustApplication')
        self.assertEqual(app.get('Executable'), build_msix.APP_DIR + '\\chrome.exe')
        alias = app.find('.//desktop:ExecutionAlias', NS)
        self.assertEqual(alias.get('Alias'), 'orbverse.exe')
        self.assertIsNone(app.find(".//*[@Category='windows.startupTask']"))

    def test_associations(self):
        app = self.root.find('f:Applications/f:Application', NS)
        protocols = {p.get('Name'): p.get('Parameters')
                     for p in app.findall('.//uap3:Protocol', NS)}
        self.assertEqual(set(protocols), {'http', 'https'})
        types = {t.text for t in app.findall('.//uap:FileType', NS)}
        self.assertEqual(types, {'.htm', '.html', '.pdf'})
        params = list(protocols.values()) + [
            f.get('Parameters') for f in app.findall('.//uap3:FileTypeAssociation', NS)]
        for p in params:
            # Never let a URL or file name be parsed as Chromium switches.
            self.assertEqual(p, '--single-argument %1')

    def test_capabilities(self):
        caps = self.root.find('f:Capabilities', NS)
        self.assertIsNotNone(caps.find("rescap:Capability[@Name='runFullTrust']", NS))
        # DeviceCapability elements must come after all Capability elements.
        tags = [c.tag.split('}')[1] for c in caps]
        self.assertEqual(tags, sorted(tags, key=lambda t: t == 'DeviceCapability'))

    def test_toast_activator(self):
        server = self.root.find('.//com:ExeServer', NS)
        self.assertEqual(server.get('Executable'),
                         build_msix.APP_DIR + '\\notification_helper.exe')
        cls = server.find('com:Class', NS).get('Id')
        act = self.root.find('.//desktop:ToastNotificationActivation', NS)
        self.assertEqual(act.get('ToastActivatorCLSID'), cls)
        self.assertEqual(cls, build_msix.TOAST_ACTIVATOR_CLSID)

    def test_assets_exist(self):
        refs = set(re.findall(r'Assets\\([A-Za-z0-9]+)\.png', self.text))
        self.assertTrue(refs)
        for name in refs:
            self.assertTrue((build_msix.ASSETS / (name + '.png')).exists(), name)
            for scale in (100, 125, 150, 200, 400):
                self.assertTrue(
                    (build_msix.ASSETS / '{}.scale-{}.png'.format(name, scale)).exists(),
                    '{} scale {}'.format(name, scale))
        for size in (16, 24, 32, 48, 256):
            self.assertTrue((build_msix.ASSETS /
                             'Square44x44Logo.targetsize-{}_altform-unplated.png'.format(
                                 size)).exists())


class IdentityTest(unittest.TestCase):

    def test_defaults_are_placeholders(self):
        identity = build_msix.load_identity({})
        self.assertTrue(identity['placeholder'])
        self.assertEqual(identity['name'], IDENTITY['name'])

    def test_env_override(self):
        identity = build_msix.load_identity({
            'ORBVERSE_MSIX_IDENTITY_NAME': '12345Example.Orbverse',
            'ORBVERSE_MSIX_PUBLISHER': 'CN=11111111-2222-3333-4444-555555555555',
            'ORBVERSE_MSIX_PUBLISHER_DISPLAY_NAME': ' ',
        })
        self.assertFalse(identity['placeholder'])
        self.assertEqual(identity['publisher_display_name'], IDENTITY['publisher_display_name'])

    def test_validation(self):
        with self.assertRaises(build_msix.MsixError):
            build_msix.load_identity({'ORBVERSE_MSIX_IDENTITY_NAME': 'bad name!'})
        with self.assertRaises(build_msix.MsixError):
            build_msix.load_identity({'ORBVERSE_MSIX_PUBLISHER': 'Example Ltd'})


class InstallModesPatchTest(unittest.TestCase):

    def test_ids_are_new_and_unique(self):
        new, new_text = _patch_ids('+')
        old, _ = _patch_ids('-')
        self.assertEqual(set(new), {'toast_activator_clsid', 'elevator_clsid',
                                    'tracing_service_clsid', 'active_setup_guid'})
        self.assertEqual(len(set(new.values())), len(new))
        self.assertFalse(set(new.values()) & set(old.values()))
        for value in new.values():
            self.assertEqual(value.version, 4)
        self.assertIn('.supports_system_level =\n            false', new_text)
        self.assertIn('.direct_launch_url_scheme = ""', new_text)

    def test_guid_comments_match_structs(self):
        _, text = _patch_ids('+')
        for comment, struct in re.findall(
                r'// \{([0-9A-F-]{36})\}\n\s*\.\w+_clsid = (\{.*?\}\})', text, re.S):
            self.assertEqual(_struct_to_guid(struct), uuid.UUID(comment))

    def test_manifest_toast_clsid_matches_patch(self):
        new, _ = _patch_ids('+')
        self.assertEqual(new['toast_activator_clsid'],
                         uuid.UUID(build_msix.TOAST_ACTIVATOR_CLSID))

    def test_prog_id_prefixes_fit(self):
        _, text = _patch_ids('+')
        for prefix in re.findall(r'_prog_id_prefix = L"([^"]*)"', text):
            self.assertLessEqual(len(prefix), 11, prefix)


@unittest.skipIf(package is None, 'needs the ungoogled-chromium submodule')
class PackageTest(unittest.TestCase):

    def test_output_names(self):
        self.assertEqual(package.output_name('159.0.8154.112-orb1', 'installer', 'x64', '.exe'),
                         'orbverse_159.0.8154.112-orb1_installer_x64.exe')
        self.assertEqual(package.output_name('1-orb1', 'SHA256SUMS', ext='.txt'),
                         'orbverse_1-orb1_SHA256SUMS.txt')

    def test_stage_glob_matches_prefix(self):
        index = (ROOT / '.github' / 'actions' / 'stage' / 'index.js').read_text()
        self.assertIn('\\\\build\\\\{}_*'.format(package.OUTPUT_PREFIX), index)

    def test_portable_launcher(self):
        text = package.PORTABLE_LAUNCHER.read_text()
        package.check_portable_launcher(text)
        self.assertIn('--user-data-dir="%~dp0User Data"', text)
        with self.assertRaises(RuntimeError):
            package.check_portable_launcher('start "" chrome.exe --disable-encryption\n')


if __name__ == '__main__':
    unittest.main()
