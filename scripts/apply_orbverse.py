#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Apply ORBVERSE to a prepared Chromium tree.

Runs after the ungoogled-chromium and ungoogled-chromium-windows patches and
before domain substitution. Steps:
  1. copy files from branding/overlay/ into the tree (same relative paths;
     a file is only replaced if the target already exists, so a renamed or
     removed upstream file is reported instead of silently added)
  2. apply patches/series with the same patch invocation ungoogled uses

A marker file makes the script a no-op on a second run.
"""

import argparse
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'ungoogled-chromium' / 'utils'))
import patches  # pylint: disable=wrong-import-position
sys.path.pop(0)

MARKER = '.orbverse_applied'


def copy_overlay(tree):
    overlay = ROOT / 'branding' / 'overlay'
    missing = []
    count = 0
    for src in sorted(overlay.rglob('*')):
        if not src.is_file():
            continue
        rel = src.relative_to(overlay)
        dst = tree / rel
        if not dst.exists():
            missing.append(str(rel))
            continue
        shutil.copyfile(src, dst)
        count += 1
    print('[orbverse] overlay: replaced {} files'.format(count), flush=True)
    if missing:
        raise SystemExit('[orbverse] overlay targets missing in tree: {}'.format(missing))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tree', type=Path, required=True, help='Chromium source root')
    parser.add_argument('--patch-bin', type=Path, default=None, help='patch binary to use')
    args = parser.parse_args()
    tree = args.tree.resolve()
    marker = tree / MARKER
    if marker.exists():
        print('[orbverse] already applied, skipping', flush=True)
        return
    copy_overlay(tree)
    series = patches.generate_patches_from_series(ROOT / 'patches', resolve=True)
    patches.apply_patches(series, tree, patch_bin_path=args.patch_bin)
    marker.write_text((ROOT / 'orbverse_version.txt').read_text())
    print('[orbverse] patch series applied', flush=True)


if __name__ == '__main__':
    main()
