# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Shared helpers for the ORBVERSE patch tooling.

Used by build.py, scripts/apply_orbverse.py and scripts/check_patches.py so all
three agree on:
  * which upstream (ungoogled-chromium / ungoogled-chromium-windows) patches
    are applied: their `series`, minus the entries in patches/skip-upstream.txt
  * which files ORBVERSE adds to the Chromium tree: everything under
    src-overlay/ (new files only, mirroring Chromium source paths)

Standard library only (check_patches.py runs without the ungoogled utils).
"""

from pathlib import Path

# Repo-relative locations (posix style).
SKIP_LIST = 'patches/skip-upstream.txt'
SRC_OVERLAY = 'src-overlay'
BRANDING_OVERLAY = 'branding/overlay'
UPSTREAM_PATCH_DIRS = ('ungoogled-chromium/patches', 'ungoogled-chromium-windows/patches')


class PatchToolingError(Exception):
    """Configuration error in the series / skip list / overlay folders."""


def parse_series(patch_dir):
    """Return absolute patch paths of a quilt `series`, like ungoogled's parse_series."""
    patch_dir = Path(patch_dir)
    out = []
    for line in (patch_dir / 'series').read_text(encoding='utf-8').splitlines():
        if not line or line.startswith('#'):
            continue
        line = line.strip().split(' #')[0].strip()
        if line:
            out.append((patch_dir / line).resolve())
    return out


def load_skip_list(root):
    """Return the repo-relative upstream patch paths listed in patches/skip-upstream.txt.

    Format: one path per line, relative to the repo root (for example
    `ungoogled-chromium/patches/extra/foo.patch`); `#` starts a comment.
    Every entry must live under one of UPSTREAM_PATCH_DIRS. A missing file
    means an empty list.
    """
    path = Path(root) / SKIP_LIST
    if not path.exists():
        return []
    entries = []
    for num, raw in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        line = raw.split('#', 1)[0].strip()
        if not line:
            continue
        line = line.replace('\\', '/')
        if not any(line.startswith(d + '/') for d in UPSTREAM_PATCH_DIRS):
            raise PatchToolingError('{}:{}: {} is not under {}'.format(
                SKIP_LIST, num, line, ' or '.join(UPSTREAM_PATCH_DIRS)))
        if line in entries:
            raise PatchToolingError('{}:{}: duplicate entry {}'.format(SKIP_LIST, num, line))
        entries.append(line)
    return entries


def upstream_series(root, patch_dir_rel, skip=None):
    """Return (kept, skipped) absolute patch paths of one upstream series.

    Raises PatchToolingError if a skip-list entry for this directory is not in
    its series any more (forces a review of the skip list on every rebase).
    """
    root = Path(root).resolve()
    if skip is None:
        skip = load_skip_list(root)
    series = parse_series(root / patch_dir_rel)
    rel = {p: p.relative_to(root).as_posix() for p in series}
    wanted = [s for s in skip if s.startswith(patch_dir_rel + '/')]
    missing = sorted(set(wanted) - set(rel.values()))
    if missing:
        raise PatchToolingError(
            '{} lists patches that are not in {}/series (renamed or dropped upstream? '
            'review and update the skip list): {}'.format(SKIP_LIST, patch_dir_rel, missing))
    kept = [p for p in series if rel[p] not in wanted]
    skipped = [p for p in series if rel[p] in wanted]
    return kept, skipped


def overlay_files(root, overlay_rel):
    """Return sorted Chromium-relative posix paths of all files under an overlay dir."""
    base = Path(root) / overlay_rel
    if not base.is_dir():
        return []
    return sorted(p.relative_to(base).as_posix() for p in base.rglob('*') if p.is_file())
