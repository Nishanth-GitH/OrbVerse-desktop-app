#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Check that the ORBVERSE patch series applies, without the full Chromium tree.

The full source tarball is several GB, so this works on just the files the
ORBVERSE series touches:
  1. read the pinned Chromium version from ungoogled-chromium/chromium_version.txt
  2. load patches/skip-upstream.txt; fail if an entry is no longer in its
     upstream series
  3. check every NEW file (src-overlay/** and files ORBVERSE patches create
     with `--- /dev/null`) does not exist at the pinned tag (404 from the
     github.com/chromium/chromium mirror), is not pruned and is not created by
     an upstream patch
  4. download every other file the ORBVERSE series touches at that tag, plus
     every file a skipped upstream patch touches (raw.githubusercontent.com;
     a file inside a DEPS repository that the mirror does not contain, e.g.
     third_party/search_engines_data/resources/, comes from
     chromium.googlesource.com at the revision pinned in DEPS, or from
     --subrepo-dir)
  5. apply, in order, the hunks of every non-skipped ungoogled-chromium and
     ungoogled-chromium-windows patch that touch those files (same order and
     skip list as build.py), so ORBVERSE is checked against the real
     pre-substitution state and later upstream patches are proven not to
     depend on a skipped one
  6. copy src-overlay/** into the tree (as apply_orbverse.py does)
  7. apply patches/series one patch at a time (`patch --dry-run`, then real)
  8. run the rebrand step (scripts/rebrand.py, branding/rebrand.json) on the
     patched tree: its .grd/.grdp sources plus the .xtb files of a few sample
     languages (REBRAND_SAMPLE_LANGS) are fetched like patched files; fails
     if a listed file is missing, a .grd's languages changed, or no
     rebranded message of a group matches a translation (id mismatch)
  9. check every branding/overlay file has an existing upstream target that is
     not pruned

Exit code 0 = everything applies. Needs: python3, GNU patch, network.
Usage: scripts/check_patches.py [--work DIR] [--keep] [--subrepo-dir DIR]
"""

import argparse
import base64
import collections
import concurrent.futures
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import orbverse_patchlib as lib  # pylint: disable=wrong-import-position
import rebrand  # pylint: disable=wrong-import-position
sys.path.pop(0)

ROOT = Path(__file__).resolve().parent.parent
# .xtb files of these languages are fetched and rebranded (the others are
# the same code on more data; fetching all would download ~140 MB).
REBRAND_SAMPLE_LANGS = ('de', 'ja', 'iw', 'en-GB', 'zh-CN')
RAW = 'https://raw.githubusercontent.com/chromium/chromium/{version}/{path}'
# Files of DEPS repositories (not in the github mirror): gitiles, base64 text.
GITILES = 'https://chromium.googlesource.com{repo}/+/{rev}/{path}?format=TEXT'
# `'src/<dir>': Var('chromium_git') + '/<repo>.git' + '@' + '<sha>',` in DEPS.
DEPS_ENTRY = re.compile(
    r"'src/([^']+)':\s*Var\('chromium_git'\)\s*\+\s*'([^']+)'\s*\+\s*'@'"
    r"\s*\+\s*'([0-9a-f]{40})'")


def parse_deps_repos(deps_text):
    """Map checkout dir (relative to src) -> (repo path, pinned revision)."""
    return {m.group(1): (m.group(2), m.group(3)) for m in DEPS_ENTRY.finditer(deps_text)}

# One file section of a unified diff. created: old side is /dev/null.
Section = collections.namedtuple('Section', 'path text created deleted')


def parse_series(patch_dir):
    return lib.parse_series(patch_dir)


def split_patch(text):
    """Yield a Section for each file section of a unified diff."""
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
        yield Section(path, ''.join(body), old == '/dev/null', new == '/dev/null')


def touched_files(patch_paths):
    files = []
    for p in patch_paths:
        for sec in split_patch(p.read_text(encoding='utf-8')):
            if sec.path not in files:
                files.append(sec.path)
    return files


def created_files(patch_paths):
    """Paths created (`--- /dev/null`) by any of the patches."""
    out = []
    for p in patch_paths:
        for sec in split_patch(p.read_text(encoding='utf-8')):
            if sec.created and sec.path not in out:
                out.append(sec.path)
    return out


class RawFetcher:
    """Downloads files of the pinned Chromium tag from the github mirror."""

    def __init__(self, version, subrepo_dir=None):
        self.version = version
        self.subrepo_dir = Path(subrepo_dir) if subrepo_dir else None
        self._deps = None

    def deps_repo(self, path):
        """(dir, repo, rev) of the DEPS repository containing path, or None."""
        if self._deps is None:
            data = self._get_url(RAW.format(version=self.version, path='DEPS'))
            self._deps = parse_deps_repos(data.decode('utf-8')) if data else {}
        best = None
        for d, (repo, rev) in self._deps.items():
            if path.startswith(d + '/') and (best is None or len(d) > len(best[0])):
                best = (d, repo, rev)
        return best

    def _get_subrepo(self, path):
        found = self.deps_repo(path)
        if not found:
            return None
        d, repo, rev = found
        rel = path[len(d) + 1:]
        if self.subrepo_dir:
            local = self.subrepo_dir / path
            return local.read_bytes() if local.is_file() else None
        data = self._get_url(GITILES.format(repo=repo, rev=rev, path=rel))
        return base64.b64decode(data) if data is not None else None

    def _get(self, path, method='GET'):
        data = self._get_url(RAW.format(version=self.version, path=path), method)
        if data is None:
            # Not in the mirror: maybe a DEPS repository (gitiles has no HEAD).
            data = self._get_subrepo(path)
        return data

    def _get_url(self, url, method='GET'):
        err = None
        # raw.githubusercontent.com sometimes answers 429/503 ("Backend.max_conn
        # reached") when many files are checked in parallel; back off longer
        # (with jitter) instead of failing the CI patch-check job.
        for attempt in range(8):
            try:
                req = urllib.request.Request(url, method=method)
                with urllib.request.urlopen(req, timeout=60) as resp:
                    return resp.read()
            except urllib.error.HTTPError as exc:
                if exc.code == 404:
                    return None
                err = exc
            except (urllib.error.URLError, TimeoutError) as exc:
                err = exc
            time.sleep(min(60, 2 ** attempt) + random.uniform(0, 1))
        raise SystemExit('download failed for {}: {}'.format(url, err))

    def fetch(self, path, dest, required=True):
        data = self._get(path)
        if data is None:
            if required:
                raise SystemExit('missing upstream file at {}: {}'.format(self.version, path))
            return False
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        return True

    def exists(self, paths):
        """Return the subset of paths that exist upstream (parallel HEAD requests)."""
        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            found = list(pool.map(lambda p: self._get(p, 'HEAD') is not None, paths))
        return {p for p, ok in zip(paths, found) if ok}


def run_patch(tree, patch_text, dry_run=False):
    cmd = ['patch', '-p1', '--ignore-whitespace', '--forward', '--no-backup-if-mismatch',
           '-r', '-', '-d', str(tree)]
    if dry_run:
        cmd.append('--dry-run')
    return subprocess.run(cmd, input=patch_text, text=True, capture_output=True)


def check(root, work, fetcher, log=print):
    """Run all checks; return the number of failures."""
    root = Path(root).resolve()
    uc, ucw = root / 'ungoogled-chromium', root / 'ungoogled-chromium-windows'
    tree = work / 'src'
    if tree.exists():
        shutil.rmtree(tree)
    tree.mkdir(parents=True)
    failures = 0

    # --- skip list -------------------------------------------------------
    try:
        skip = lib.load_skip_list(root)
        upstream = []
        skipped_patches = []
        for label, rel in zip(('ungoogled-chromium', 'ungoogled-chromium-windows'),
                              lib.UPSTREAM_PATCH_DIRS):
            kept, skipped = lib.upstream_series(root, rel, skip)
            upstream.append((label, kept))
            skipped_patches += skipped
    except lib.PatchToolingError as exc:
        log('FAIL skip list: {}'.format(exc))
        return 1
    for p in skipped_patches:
        log('skip-upstream: {}'.format(p.relative_to(root).as_posix()))
    skip_files = touched_files(skipped_patches)

    # --- new files -------------------------------------------------------
    orb_patches = parse_series(root / 'patches')
    overlay_new = lib.overlay_files(root, lib.SRC_OVERLAY)
    patch_new = created_files(orb_patches)
    branding = lib.overlay_files(root, lib.BRANDING_OVERLAY)
    for rel in sorted(set(overlay_new) & set(patch_new)):
        log('FAIL {} is both in {}/ and created by a patch (pick one)'.format(rel, lib.SRC_OVERLAY))
        failures += 1
    for rel in sorted(set(overlay_new) & set(branding)):
        log('FAIL {} is both in {}/ and {}/'.format(rel, lib.SRC_OVERLAY, lib.BRANDING_OVERLAY))
        failures += 1
    new_files = list(dict.fromkeys(overlay_new + patch_new))
    pruned = set((ucw / 'pruning.list').read_text().split())
    pruned |= set((uc / 'pruning.list').read_text().split())
    upstream_created = set(created_files([p for _, s in upstream for p in s]))
    exists = fetcher.exists(new_files) if new_files else set()
    for rel in new_files:
        if rel in exists:
            log('FAIL new file {} already exists upstream at the pinned tag'.format(rel))
        elif rel in pruned:
            log('FAIL new file {} is in pruning.list'.format(rel))
        elif rel in upstream_created:
            log('FAIL new file {} is also created by an upstream patch'.format(rel))
        else:
            continue
        failures += 1
    log('new files: {} in {}/, {} created by patches'.format(
        len(overlay_new), lib.SRC_OVERLAY, len(patch_new)))

    # --- fetch -----------------------------------------------------------
    files = touched_files(orb_patches)
    rebrand_groups = []
    if (root / lib.REBRAND_CONFIG).exists():
        rebrand_groups = rebrand.load_config(root)['groups']
    for group in rebrand_groups:
        for rel in [group['grd']] + group['sources'] + [
                '{}{}.xtb'.format(group['xtb_prefix'], lang) for lang in group['langs']
                if lang in REBRAND_SAMPLE_LANGS]:
            if rel not in files:
                files.append(rel)
    to_fetch = [f for f in files if f not in new_files]
    log('ORBVERSE series: {} patches touching {} files ({} new)'.format(
        len(orb_patches), len(files), len(files) - len(to_fetch)))
    for f in to_fetch:
        fetcher.fetch(f, tree / f)
        log('  fetched {}'.format(f))
    for f in skip_files:
        if f not in to_fetch:
            # A file a skipped patch creates does not exist upstream: fine.
            fetcher.fetch(f, tree / f, required=False)
            log('  fetched {} (touched by a skipped patch)'.format(f))
    checked = set(to_fetch) | set(skip_files)

    # --- upstream hunks --------------------------------------------------
    after_skip = collections.defaultdict(list)
    upstream_failures = 0
    for label, series in upstream:
        applied = 0
        for p in series:
            for sec in split_patch(p.read_text(encoding='utf-8')):
                if sec.path not in checked:
                    continue
                res = run_patch(tree, sec.text)
                if res.returncode != 0:
                    upstream_failures += 1
                    why = (' (it may depend on a skipped patch, see patches/skip-upstream.txt)'
                           if sec.path in skip_files else '')
                    log('FAIL upstream {} {} on {}{}:\n{}{}'.format(
                        label, p.name, sec.path, why, res.stdout, res.stderr))
                else:
                    applied += 1
                    if sec.path in skip_files:
                        after_skip[sec.path].append(p.name)
                    log('  upstream {}: {} -> {}'.format(label, p.name, sec.path))
        log('{}: applied {} hunk-sections on checked files'.format(label, applied))
    for f in skip_files:
        log('skip check: {}: other upstream patches applied without the skipped one: {}'.format(
            f, ', '.join(after_skip[f]) or 'none touch it'))
    if upstream_failures:
        log('upstream patches failed on the fetched files (fetch problem or skip-list dependency)')
        return failures + upstream_failures

    # --- src-overlay + ORBVERSE series -----------------------------------
    for rel in overlay_new:
        dst = tree / rel
        if dst.exists():
            log('FAIL src-overlay target {} already exists in the patched tree'.format(rel))
            failures += 1
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / lib.SRC_OVERLAY / rel, dst)
    if overlay_new:
        log('src-overlay: copied {} new files'.format(len(overlay_new)))

    for p in orb_patches:
        text = p.read_text(encoding='utf-8')
        res = run_patch(tree, text, dry_run=True)
        if res.returncode == 0:
            res = run_patch(tree, text)
        name = p.relative_to(root / 'patches').as_posix()
        if res.returncode != 0:
            log('FAIL {}\n{}{}'.format(name, res.stdout, res.stderr))
            failures += 1
            break
        log('apply ok {}'.format(name))

    # --- rebrand step ------------------------------------------------------
    if rebrand_groups and not failures:
        try:
            totals = rebrand.rebrand_tree(tree, root=root, only_langs=REBRAND_SAMPLE_LANGS,
                                          log=lambda line: log('  ' + line.strip()))
        except rebrand.RebrandError as exc:
            log('FAIL rebrand: {}'.format(exc))
            failures += 1
        else:
            for name, group in totals['groups'].items():
                if group['ids'] and group['untranslated'] == group['ids']:
                    log('FAIL rebrand {}: none of {} rebranded messages has a translation in '
                        'the sample languages (grit id computation out of date?)'.format(
                            name, group['ids']))
                    failures += 1
            log('rebrand ok: {} messages, {} replacements; {} translations renamed in {} '
                'sample xtb files'.format(totals['messages'], totals['replacements'],
                                          totals['translations'], totals['xtb_files']))

    # Domain substitution touches files listed in its list; warn so the
    # author checks ORBVERSE edits there contain no domains to be rewritten.
    domsub = set((ucw / 'domain_substitution.list').read_text().split())
    for f in files:
        if f in domsub:
            log('note: {} is in domain_substitution.list (edits must not add google domains)'
                .format(f))

    # branding/overlay replaces existing files only.
    for rel in branding:
        exists = fetcher.fetch(rel, work / 'overlay_check' / rel, required=False)
        if not exists or rel in pruned:
            log('FAIL overlay target {} ({})'.format(rel, 'pruned' if exists else 'missing'))
            failures += 1
        else:
            log('overlay ok {}'.format(rel))
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--work', type=Path, help='work dir (default: temp dir)')
    parser.add_argument('--keep', action='store_true', help='keep the work dir')
    parser.add_argument('--subrepo-dir', type=Path,
                        help='local copies of DEPS-repository files (paths relative to '
                             'the Chromium src root), used instead of '
                             'chromium.googlesource.com, e.g. when that host is blocked')
    args = parser.parse_args()

    version = (ROOT / 'ungoogled-chromium' / 'chromium_version.txt').read_text().strip()
    orb_version = (ROOT / 'orbverse_version.txt').read_text().strip()
    if not orb_version.startswith(version + '-'):
        raise SystemExit('orbverse_version.txt {} does not match Chromium {}'.format(
            orb_version, version))
    work = args.work or Path(tempfile.mkdtemp(prefix='orbverse-patchcheck-'))
    print('Chromium {} / ORBVERSE {} / work dir {}'.format(version, orb_version, work))
    failures = check(ROOT, work, RawFetcher(version, args.subrepo_dir))
    if not args.keep and not args.work:
        shutil.rmtree(work)
    if failures:
        print('RESULT: {} failure(s)'.format(failures))
        return 1
    print('RESULT: ORBVERSE patch series applies cleanly on top of ungoogled + windows patches')
    return 0


if __name__ == '__main__':
    sys.exit(main())
