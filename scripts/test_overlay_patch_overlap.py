# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Proprietary and confidential. Use, copying or distribution requires
# written permission. See the LICENSE file.
"""No patch in patches/series may change a file that branding/overlay
replaces: the overlay is copied first, so such a hunk fails on the build
machine (run 52857166472: icons/0003 against the overlay's product icons)."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import orbverse_patchlib  # pylint: disable=wrong-import-position


class OverlayPatchOverlapTest(unittest.TestCase):
    def test_no_patch_touches_branding_overlay(self):
        overlay = set(orbverse_patchlib.overlay_files(ROOT, orbverse_patchlib.BRANDING_OVERLAY))
        clashes = []
        for patch in orbverse_patchlib.parse_series(ROOT / 'patches'):
            hit = overlay & set(orbverse_patchlib.patch_paths(patch.read_text(encoding='utf-8')))
            if hit:
                clashes.append('{}: {}'.format(patch.name, sorted(hit)))
        self.assertEqual(clashes, [])


if __name__ == '__main__':
    unittest.main()
