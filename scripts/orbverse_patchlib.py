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
  * which files ORBVERSE writes (orbverse_touched_files), including the  # orbverse-key: ignore
    string files the rebrand step rewrites (branding/rebrand.json)  # orbverse-key: ignore

Standard library only (check_patches.py runs without the ungoogled utils).
"""

from pathlib import Path

# Repo-relative locations (posix style).
SKIP_LIST = 'patches/skip-upstream.txt'
SRC_OVERLAY = 'src-overlay'
BRANDING_OVERLAY = 'branding/overlay'
# Files scripts/rebrand.py rewrites after patches/series (apply_all).  # orbverse-key: ignore
REBRAND_CONFIG = 'branding/rebrand.json'  # orbverse-key: ignore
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


_HUNK = None  # compiled lazily (keeps import cheap)


def _strip_p1(name):
    """Path as `patch -p1` sees it: drop the timestamp and the first component."""
    name = name.split('\t')[0].strip()
    if name == '/dev/null':
        return None
    if '/' not in name:
        raise PatchToolingError('cannot strip one path component (-p1) from ' + repr(name))
    return name.split('/', 1)[1]


def patch_paths(text):
    """Return every tree-relative path a unified diff reads or writes, in order.

    Hunk-aware: a removed line starting with `-- ` inside a hunk is not taken
    for a file header. Both the old and the new name of a section are
    returned (renames). Binary diffs are refused (PatchToolingError), because
    their targets could not be tracked reliably.
    """
    global _HUNK  # pylint: disable=global-statement
    if _HUNK is None:
        import re  # pylint: disable=import-outside-toplevel
        _HUNK = re.compile(r'^@@ -\d+(?:,(\d+))? \+\d+(?:,(\d+))? @@')
    lines = text.splitlines()
    out = []
    old_left = new_left = 0
    i = 0
    while i < len(lines):
        line = lines[i]
        if old_left > 0 or new_left > 0:
            if line.startswith('\\'):
                pass  # "\ No newline at end of file"
            elif line.startswith('-'):
                old_left -= 1
            elif line.startswith('+'):
                new_left -= 1
            elif line.startswith(' ') or line == '':
                old_left -= 1
                new_left -= 1
            else:
                raise PatchToolingError('malformed hunk near line {}: {!r}'.format(i + 1, line))
            i += 1
            continue
        if line.startswith('GIT binary patch') or line.startswith('Binary files '):
            raise PatchToolingError('binary diffs are not supported (line {})'.format(i + 1))
        if line.startswith('--- ') and i + 1 < len(lines) and lines[i + 1].startswith('+++ '):
            for name in (line[4:], lines[i + 1][4:]):
                rel = _strip_p1(name)
                if rel is not None and rel not in out:
                    out.append(rel)
            i += 2
            continue
        m = _HUNK.match(line)
        if m:
            old_left = int(m.group(1)) if m.group(1) is not None else 1
            new_left = int(m.group(2)) if m.group(2) is not None else 1
        i += 1
    if old_left > 0 or new_left > 0:
        raise PatchToolingError('patch ends inside a hunk')
    return out


def rebrand_files(root):  # orbverse-key: ignore
    """Tree-relative paths scripts/rebrand.py may write: the sources and the  # orbverse-key: ignore
    .xtb files of every group of branding/rebrand.json, sorted. A missing  # orbverse-key: ignore
    config means none."""  # orbverse-key: ignore
    import json  # pylint: disable=import-outside-toplevel  # orbverse-key: ignore
    path = Path(root) / REBRAND_CONFIG  # orbverse-key: ignore
    if not path.exists():  # orbverse-key: ignore
        return []  # orbverse-key: ignore
    out = set()  # orbverse-key: ignore
    for group in json.loads(path.read_text(encoding='utf-8'))['groups']:  # orbverse-key: ignore
        out.update(group['sources'])  # orbverse-key: ignore
        out.update('{}{}.xtb'.format(group['xtb_prefix'], lang) for lang in group['langs'])  # orbverse-key: ignore
    return sorted(out)  # orbverse-key: ignore
# orbverse-key: ignore
# orbverse-key: ignore
def orbverse_touched_files(root):
    """Every tree-relative path ORBVERSE writes (branding overlay, src-overlay,
    patches/series), sorted. Used by the incremental build cache."""
    # Also the files of the rebrand step (rebrand_files).  # orbverse-key: ignore
    root = Path(root)
    touched = set(overlay_files(root, BRANDING_OVERLAY))
    touched.update(rebrand_files(root))  # orbverse-key: ignore
    touched.update(overlay_files(root, SRC_OVERLAY))
    for patch in parse_series(root / 'patches'):
        touched.update(patch_paths(patch.read_text(encoding='utf-8')))
    return sorted(touched)
