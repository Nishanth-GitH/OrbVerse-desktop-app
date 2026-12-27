#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Check that the ORBVERSE patch series applies, without the full Chromium tree.

The full source tarball is several GB, so this works on just the files the
ORBVERSE series touches:
  1. read the pinned Chromium version from ungoogled-chromium/chromium_version.txt
  2. download each touched file at that tag from the github.com/chromium/chromium
     mirror (raw.githubusercontent.com)
  3. apply, in order, the hunks of every ungoogled-chromium and
     ungoogled-chromium-windows patch that touch those files (same order as
     build.py), so ORBVERSE is checked against the real pre-substitution state
  4. apply patches/series with `patch --dry-run`, then for real
  5. check every branding/overlay file has an existing upstream target that is
     not pruned

Exit code 0 = everything applies. Needs: python3, GNU patch, network.
Usage: scripts/check_patches.py [--work DIR] [--keep]
"""

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UC = ROOT / 'ungoogled-chromium'
UCW = ROOT / 'ungoogled-chromium-windows'
RAW = 'https://raw.githubusercontent.com/chromium/chromium/{version}/{path}'


def parse_series(patch_dir):
    out = []
    for line in (patch_dir / 'series').read_text(encoding='utf-8').splitlines():
        line = line.strip().split(' #')[0]
        if line and not line.startswith('#'):
            out.append(patch_dir / line)
    return out


def split_patch(text):
    """Yield (path, section_text) for each file section of a unified diff."""
    lines = text.splitlines(keepends=True)
    starts = []
    for i in range(len(lines) - 1):
        if lines[i].startswith('--- ') and lines[i + 1].startswith('+++ '):
            starts.append(i)
    for n, start in enumerate(starts):
        end = starts[n + 1] if n + 1 < len(starts) else len(lines)
        new = lines[start + 1][4:].split('\t')[0].strip()
        old = lines[start][4:].split('\t')[0].strip()
        name = new if new != '/dev/null' else old
        path = re.sub(r'^[ab]/', '', name)
        # Drop trailing git noise ("diff --git" / "index" lines of next file)
        body = lines[start:end]
        while body and (body[-1].startswith('diff --git') or body[-1].startswith('index ')
                        or body[-1].startswith('new file mode') or body[-1].startswith('deleted file mode')):
            body.pop()
        yield path, ''.join(body)


def touched_files(patch_paths):
    files = []
    for p in patch_paths:
        for path, _ in split_patch(p.read_text(encoding='utf-8')):
            if path not in files:
                files.append(path)
    return files


def fetch(version, path, dest, required=True):
    url = RAW.format(version=version, path=path)
    for attempt in range(4):
        try:
            with urllib.request.urlopen(url, timeout=60) as resp:
                data = resp.read()
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
            return True
        except urllib.error.HTTPError as exc:
            if exc.code == 404:
                if required:
                    raise SystemExit('missing upstream file at {}: {}'.format(version, path))
                return False
            err = exc
        except (urllib.error.URLError, TimeoutError) as exc:
            err = exc
        time.sleep(2 ** attempt)
    raise SystemExit('download failed for {}: {}'.format(url, err))


def run_patch(tree, patch_text, dry_run=False):
    cmd = ['patch', '-p1', '--ignore-whitespace', '--forward', '--no-backup-if-mismatch',
           '-r', '-', '-d', str(tree)]
    if dry_run:
        cmd.append('--dry-run')
    return subprocess.run(cmd, input=patch_text, text=True, capture_output=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--work', type=Path, help='work dir (default: temp dir)')
    parser.add_argument('--keep', action='store_true', help='keep the work dir')
    args = parser.parse_args()

    version = (UC / 'chromium_version.txt').read_text().strip()
    orb_version = (ROOT / 'orbverse_version.txt').read_text().strip()
    if not orb_version.startswith(version + '-'):
        raise SystemExit('orbverse_version.txt {} does not match Chromium {}'.format(
            orb_version, version))
    work = args.work or Path(tempfile.mkdtemp(prefix='orbverse-patchcheck-'))
    tree = work / 'src'
    if tree.exists():
        shutil.rmtree(tree)
    tree.mkdir(parents=True)
    print('Chromium {} / ORBVERSE {} / work dir {}'.format(version, orb_version, work))

    orb_patches = parse_series(ROOT / 'patches')
    files = touched_files(orb_patches)
    print('ORBVERSE series: {} patches touching {} files'.format(len(orb_patches), len(files)))
    for f in files:
        fetch(version, f, tree / f)
        print('  fetched', f)

    failures = 0
    upstream = [('ungoogled-chromium', parse_series(UC / 'patches')),
                ('ungoogled-chromium-windows', parse_series(UCW / 'patches'))]
    for label, series in upstream:
        applied = 0
        for p in series:
            for path, section in split_patch(p.read_text(encoding='utf-8')):
                if path not in files:
                    continue
                res = run_patch(tree, section)
                if res.returncode != 0:
                    failures += 1
                    print('FAIL upstream {} {} on {}:\n{}{}'.format(label, p.name, path,
                                                                 res.stdout, res.stderr))
                else:
                    applied += 1
                    print('  upstream {}: {} -> {}'.format(label, p.name, path))
        print('{}: applied {} hunk-sections on touched files'.format(label, applied))
    if failures:
        raise SystemExit('upstream patches failed on the fetched files (fetch problem?)')

    for dry in (True, False):
        for p in orb_patches:
            res = run_patch(tree, p.read_text(encoding='utf-8'), dry_run=dry)
            status = 'ok' if res.returncode == 0 else 'FAIL'
            print('{} {} {}'.format('dry-run' if dry else 'apply  ', status,
                                   p.relative_to(ROOT / 'patches')))
            if res.returncode != 0:
                print(res.stdout, res.stderr)
                failures += 1
        if failures:
            break

    # Domain substitution touches files listed in its list; warn so the
    # author checks ORBVERSE edits there contain no domains to be rewritten.
    domsub = set((UCW / 'domain_substitution.list').read_text().split())
    for f in files:
        if f in domsub:
            print('note: {} is in domain_substitution.list (edits must not add google domains)'
                  .format(f))

    overlay = ROOT / 'branding' / 'overlay'
    pruned = set((UCW / 'pruning.list').read_text().split())
    pruned |= set((UC / 'pruning.list').read_text().split())
    for src in sorted(overlay.rglob('*')):
        if not src.is_file():
            continue
        rel = src.relative_to(overlay).as_posix()
        exists = fetch(version, rel, work / 'overlay_check' / rel, required=False)
        if not exists or rel in pruned:
            print('FAIL overlay target {} ({})'.format(rel, 'pruned' if exists else 'missing'))
            failures += 1
        else:
            print('overlay ok', rel)

    if not args.keep and not args.work:
        shutil.rmtree(work)
    if failures:
        print('RESULT: {} failure(s)'.format(failures))
        return 1
    print('RESULT: ORBVERSE patch series applies cleanly on top of ungoogled + windows patches')
    return 0


if __name__ == '__main__':
    sys.exit(main())
