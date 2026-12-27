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
  2. copy files from src-overlay/ into the tree (same relative paths). These
     are NEW files: the step fails, before copying anything, if any target
     already exists (an upstream file appeared with the same name)
  3. apply patches/series with the same patch invocation ungoogled uses
     (patches may wire in or edit the src-overlay files, or create files
     with `--- /dev/null`)

Upstream patches listed in patches/skip-upstream.txt are filtered out by
build.py, not here.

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
sys.path.insert(0, str(ROOT / 'scripts'))
import orbverse_patchlib  # pylint: disable=wrong-import-position
sys.path.pop(0)

MARKER = '.orbverse_applied'


def copy_overlay(tree, root=ROOT):
    overlay = root / 'branding' / 'overlay'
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


def copy_src_overlay(tree, root=ROOT):
    """Copy src-overlay/** (new files only) into the tree; fail if any target exists."""
    base = root / orbverse_patchlib.SRC_OVERLAY
    files = orbverse_patchlib.overlay_files(root, orbverse_patchlib.SRC_OVERLAY)
    clashes = [rel for rel in files if (tree / rel).exists()]
    if clashes:
        raise SystemExit('[orbverse] src-overlay files already exist in the tree (upstream '
                         'added a file with the same path; rename ours): {}'.format(clashes))
    for rel in files:
        dst = tree / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(base / rel, dst)
    print('[orbverse] src-overlay: added {} new files'.format(len(files)), flush=True)
    return files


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
    copy_src_overlay(tree)
    series = patches.generate_patches_from_series(ROOT / 'patches', resolve=True)
    patches.apply_patches(series, tree, patch_bin_path=args.patch_bin)
    marker.write_text((ROOT / 'orbverse_version.txt').read_text())
    print('[orbverse] patch series applied', flush=True)


if __name__ == '__main__':
    main()
