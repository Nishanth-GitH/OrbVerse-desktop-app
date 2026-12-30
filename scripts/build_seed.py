#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Make a build cache seed for the relay state of an OLD failed run
(docs/BUILD.md, "Seeding from a failed run").

A run from before the build cache existed left a half-built tree in its
relay state artifact (`build-artifact`) but no orbverse-cache manifest. The
seed is that missing manifest, reconstructed offline:

  * union = every file ORBVERSE touched at the old commit or touches now
  * pristine state of each: the Chromium file at the pinned tag (github
    mirror, or --subrepo-dir for DEPS repositories), pruning applied, then the
    hunks of every non-skipped ungoogled-chromium and ungoogled-chromium-windows
    patch touching it (same order and skip list as build.py), BEFORE domain
    substitution, the definition apply_orbverse.py --pristine-dir uses
  * expected final content in the old tree: pristine, then branding overlay,
    src-overlay and patches/series of the OLD commit, then domain
    substitution with ungoogled's own code and lists; only its sha256 is kept

The exact bytes on the Windows runner depend on facts that cannot be read
from here: git's core.autocrlf for the Chromium checkout (the build log shows
the ungoogled-chromium submodule was checked out with CRLF), the line ending
mode of the MSYS patch.exe, and the checkout of this repository. So the seed
holds one VARIANT per combination of those hypotheses (identical blobs
stored once). On the runner, `build_cache.py seed-install` hashes the
unpacked tree and uses the one variant whose expected final hashes match
EVERY tracked file; if none (or two with different pristine content) match,
seeding is refused and the stage does a normal full build.

Seed file (.tar.xz): seed.json (info, old key components, variants) and
blobs/<sha256> (pristine file contents).

Needs: python3, git, GNU patch, network (raw.githubusercontent.com), the
ungoogled-chromium submodule. Usage:
  scripts/build_seed.py --old-commit 3b3cd02 --run-id 52291526052 \\
      --runner-image 20261213.394 --visual-studio 17.14.37930.15 \\
      --out build-seed/run-52291526052.tar.xz [--subrepo-dir DIR]
  scripts/build_seed.py add-old-touched --seed build-seed/run-52291526052.tar.xz
      (adds old_touched to a seed made before that field existed; git only)
"""

import argparse
import concurrent.futures
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import orbverse_patchlib as lib  # pylint: disable=wrong-import-position
import build_cache  # pylint: disable=wrong-import-position
sys.path.pop(0)

SEED_SCHEMA = build_cache.SEED_SCHEMA
# Hypotheses (see module doc). Order = preference in logs only.
CHECKOUT_MODES = ('crlf', 'lf')   # Chromium src checkout: autocrlf=true / false
SUBREPO_MODES = ('crlf', 'lf')    # DEPS repositories (own attributes unknown)
# patch.exe (Git for Windows' MSYS2 GNU patch): 'msys' = input files read in
# text mode (MSYS2's downstream O_TEXT change), output written in binary;
# 'dos' = text mode both ways (HAVE_SETMODE_DOS builds); 'posix' = bytes.
PATCH_MODES = ('msys', 'dos', 'posix')
ORBVERSE_MODES = ('crlf', 'lf')   # this repository on the runner (autocrlf)


class SeedError(Exception):
    """The seed cannot be built."""


def sha256(data):
    return hashlib.sha256(data).hexdigest()


# --------------------------------------------------------------------------
# Patch application


def dos_read(data):
    """Text-mode read (Cygwin/MSYS O_TEXT): CRLF -> LF."""
    return data.replace(b'\r\n', b'\n')


def dos_write(data):
    """Text-mode write: LF -> CRLF."""
    return data.replace(b'\n', b'\r\n')


def apply_patch_text(tree, text, mode, patch_bin='patch'):
    """Apply one unified diff with ungoogled's patch flags (patches.apply_patches).

    mode 'posix': GNU patch on bytes (Linux).
    mode 'msys': every file the diff names is read CRLF->LF, output is LF
    (MSYS2 patch: O_TEXT input, binary output on a binary mount).
    mode 'dos': read CRLF->LF and written back LF->CRLF (text mode both ways).
    Raises SeedError when the diff does not apply.
    """
    tree = Path(tree)
    paths = lib.patch_paths(text)
    if mode in ('dos', 'msys'):
        for rel in paths:
            path = tree / rel
            if path.is_file():
                path.write_bytes(dos_read(path.read_bytes()))
    res = subprocess.run([patch_bin, '-p1', '--ignore-whitespace', '--forward',
                          '--no-backup-if-mismatch', '-r', '-', '-d', str(tree)],
                         input=text.encode('utf-8'), capture_output=True, check=False)
    if res.returncode != 0:
        raise SeedError('patch failed ({}):\n{}{}'.format(
            ', '.join(paths), res.stdout.decode('utf-8', 'replace'),
            res.stderr.decode('utf-8', 'replace')))
    if mode == 'dos':
        for rel in paths:
            path = tree / rel
            if path.is_file():
                path.write_bytes(dos_write(path.read_bytes()))


def upstream_sections(root, union):
    """[(label, Section)] of every kept upstream patch section touching union,
    in build.py order (ungoogled-chromium, then ungoogled-chromium-windows)."""
    import check_patches  # pylint: disable=import-outside-toplevel
    union = set(union)
    skip = lib.load_skip_list(root)
    out = []
    for rel in lib.UPSTREAM_PATCH_DIRS:
        kept, _skipped = lib.upstream_series(root, rel, skip)
        for patch in kept:
            for sec in check_patches.split_patch(patch.read_text(encoding='utf-8')):
                if sec.path in union:
                    out.append(('{}/{}'.format(rel, patch.name), sec))
    return out


# --------------------------------------------------------------------------
# Trees


def write_tree(tree, contents):
    if tree.exists():
        shutil.rmtree(tree)
    tree.mkdir(parents=True)
    for rel, data in contents.items():
        if data is None:
            continue
        path = tree / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def read_tree(tree, union):
    out = {}
    for rel in union:
        path = tree / rel
        out[rel] = path.read_bytes() if path.is_file() else None
    return out


def make_pristine(start, sections, union, work, patch_mode, patch_bin='patch'):
    """start {rel: bytes|None} -> pristine {rel: bytes|None} (upstream hunks applied)."""
    tree = work / 'pristine'
    write_tree(tree, start)
    for _label, sec in sections:
        apply_patch_text(tree, sec.text, patch_mode, patch_bin)
    return read_tree(tree, union)


def apply_orbverse_emulated(tree, old_root, patch_mode, patch_bin='patch'):
    """apply_orbverse.apply_all of the OLD commit (overlay copy, src-overlay copy,
    patches/series in order, rebrand step if that commit has one), with the
    patch line ending mode emulated."""
    import apply_orbverse  # pylint: disable=import-outside-toplevel
    import rebrand  # pylint: disable=import-outside-toplevel
    apply_orbverse.copy_overlay(tree, root=old_root)
    apply_orbverse.copy_src_overlay(tree, root=old_root)
    for patch in lib.parse_series(old_root / 'patches'):
        apply_patch_text(tree, patch.read_text(encoding='utf-8'), patch_mode, patch_bin)
    if (Path(old_root) / lib.REBRAND_CONFIG).exists():
        try:
            rebrand.rebrand_tree(tree, root=old_root, log=lambda *_: None)
        except rebrand.RebrandError as exc:
            raise SeedError('rebrand: {}'.format(exc))


def final_hashes(pristine, old_root, union, work, patch_mode, patch_bin='patch'):
    tree = work / 'final'
    write_tree(tree, pristine)
    apply_orbverse_emulated(tree, old_root, patch_mode, patch_bin)
    build_cache.default_substitute(old_root, tree, union)
    return {rel: (sha256(data) if data is not None else None)
            for rel, data in read_tree(tree, union).items()}


def build_variants(starts, old_roots, sections, union, work, patch_modes=PATCH_MODES,
                   patch_bin='patch', log=print):
    """starts {start_name: {rel: bytes|None}}, old_roots {mode: Path}.

    Returns (variants, blobs): variants {name: {rel: {pristine, final}}} with
    pristine = sha256 or None (absent); blobs {sha256: bytes}.
    """
    variants, blobs = {}, {}
    for start_name, start in starts.items():
        for pmode in patch_modes:
            try:
                pristine = make_pristine(start, sections, union, work, pmode, patch_bin)
            except SeedError as exc:
                log('[seed] drop {}+patch-{}: upstream patches do not apply: {}'.format(
                    start_name, pmode, str(exc).splitlines()[0]))
                continue
            for omode, old_root in old_roots.items():
                name = '{}+patch-{}+orbverse-{}'.format(start_name, pmode, omode)
                try:
                    finals = final_hashes(pristine, old_root, union, work, pmode, patch_bin)
                except (SeedError, SystemExit) as exc:
                    log('[seed] drop {}: ORBVERSE does not apply: {}'.format(
                        name, str(exc).splitlines()[0]))
                    continue
                entry = {}
                for rel in union:
                    data = pristine[rel]
                    if data is not None:
                        blobs[sha256(data)] = data
                    entry[rel] = {'pristine': sha256(data) if data is not None else None,
                                  'final': finals[rel]}
                variants[name] = entry
                log('[seed] variant {}: ok'.format(name))
    if not variants:
        raise SeedError('no variant could be built')
    return variants, blobs


def write_seed(path, info, components, variants, blobs, old_touched=None):
    """Deterministic .tar.xz: seed.json + blobs/<sha256>.

    old_touched: files ORBVERSE touched at the old commit. seed-install lets
    only files NOT in it take their pristine copy from the unpacked tree when
    the seed's copy does not match (build_cache.select_seed_variant)."""
    meta = {'seed_schema': SEED_SCHEMA, 'info': info, 'components': components,
            'variants': variants}
    if old_touched is not None:
        meta['old_touched'] = sorted(old_touched)
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + '.tmp')
    with tarfile.open(str(tmp), 'w:xz', preset=9) as tar:
        def add(name, data):
            ti = tarfile.TarInfo(name)
            ti.size = len(data)
            ti.mtime = 0
            ti.mode = 0o644
            tar.addfile(ti, io.BytesIO(data))
        add(build_cache.SEED_JSON,
            json.dumps(meta, indent=1, sort_keys=True).encode('utf-8'))
        for digest in sorted(blobs):
            add('blobs/' + digest, blobs[digest])
    tmp.replace(path)
    return meta


# --------------------------------------------------------------------------
# Network / git parts (not used by the offline tests)


def git_env(home):
    env = dict(os.environ)
    env.update({'GIT_CONFIG_NOSYSTEM': '1', 'GIT_CONFIG_GLOBAL': os.devnull, 'HOME': str(home),
                'GIT_AUTHOR_NAME': 'seed', 'GIT_AUTHOR_EMAIL': 'seed@localhost',
                'GIT_COMMITTER_NAME': 'seed', 'GIT_COMMITTER_EMAIL': 'seed@localhost',
                'GIT_AUTHOR_DATE': '2000-01-01T00:00:00Z',
                'GIT_COMMITTER_DATE': '2000-01-01T00:00:00Z'})
    return env


def git_checkout(files, work, autocrlf):
    """Bytes git writes to a working tree for these exact blobs.

    files {rel: bytes} must include the .gitattributes files that apply.
    The blobs go into the index unfiltered; a clone with
    core.autocrlf=true/false then performs git's own checkout conversion.
    """
    work = Path(work)
    if work.exists():
        shutil.rmtree(work)
    repo, out = work / 'repo', work / 'co'
    repo.mkdir(parents=True)
    env = git_env(work)
    run = lambda *a, **kw: subprocess.run(a, check=True, env=env, capture_output=True, **kw)
    run('git', 'init', '-q', str(repo))
    lines = []
    for rel, data in sorted(files.items()):
        blob = run('git', '-C', str(repo), 'hash-object', '-w', '--no-filters', '--stdin',
                   input=data).stdout.decode().strip()
        lines.append('100644 {}\t{}'.format(blob, rel))
    run('git', '-C', str(repo), 'update-index', '--add', '--index-info',
        input=('\n'.join(lines) + '\n').encode('utf-8'))
    tree = run('git', '-C', str(repo), 'write-tree').stdout.decode().strip()
    commit = run('git', '-C', str(repo), 'commit-tree', tree, '-m', 'seed',
                 ).stdout.decode().strip()
    run('git', '-C', str(repo), 'update-ref', 'refs/heads/main', commit)
    run('git', '-C', str(repo), 'symbolic-ref', 'HEAD', 'refs/heads/main')
    run('git', '-c', 'core.autocrlf={}'.format('true' if autocrlf else 'false'), 'clone', '-q',
        '-c', 'core.autocrlf={}'.format('true' if autocrlf else 'false'), str(repo), str(out))
    return {rel: (out / rel).read_bytes() for rel in files}


def checkout_repo(commit, dest, autocrlf):
    """This repository at commit, checked out like the runner would (autocrlf)."""
    if dest.exists():
        shutil.rmtree(dest)
    env = git_env(dest.parent)
    flag = 'core.autocrlf={}'.format('true' if autocrlf else 'false')
    subprocess.run(['git', 'clone', '-q', '--shared', '--no-checkout', str(ROOT), str(dest)],
                   check=True, env=env)
    subprocess.run(['git', '-C', str(dest), '-c', flag, 'checkout', '-q', '--detach', commit],
                   check=True, env=env)
    # The ungoogled-chromium submodule must be the one checked out here.
    want = subprocess.run(['git', '-C', str(ROOT), 'ls-tree', commit, 'ungoogled-chromium'],
                          check=True, capture_output=True, text=True).stdout.split()[2]
    have = subprocess.run(['git', '-C', str(ROOT / 'ungoogled-chromium'), 'rev-parse', 'HEAD'],
                          check=True, capture_output=True, text=True).stdout.strip()
    if want != have:
        raise SeedError('ungoogled-chromium at {} is {}, checked out here: {}'.format(
            commit, want, have))
    sub = dest / 'ungoogled-chromium'
    if sub.exists():
        shutil.rmtree(sub)
    shutil.copytree(ROOT / 'ungoogled-chromium', sub, ignore=shutil.ignore_patterns('.git'))
    return dest


def removed_at_clone(rel, pruned):
    """build.py: clone.py deletes `out` files and ChangeLog*, then pruning.list."""
    parts = PurePosixPath(rel).parts
    if 'out' in parts and 'node_modules' not in parts:
        return True
    if PurePosixPath(rel).name.startswith('ChangeLog'):
        return True
    return rel in pruned


def fetch_starts(union, fetcher, root, work, log=print):
    """{start_name: {rel: bytes|None}}: Chromium checkout content of union
    under each CHECKOUT_MODES x SUBREPO_MODES hypothesis."""
    pruned = set((root / 'ungoogled-chromium-windows' / 'pruning.list').read_text().split())
    with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
        raw = dict(zip(union, pool.map(fetcher._get, union)))  # pylint: disable=protected-access
    for rel in union:
        if raw[rel] is not None and removed_at_clone(rel, pruned):
            log('[seed] {} exists upstream but is removed before patching'.format(rel))
            raw[rel] = None
    subrepo = {rel for rel in union if raw[rel] is not None and fetcher.deps_repo(rel)}
    src = {rel: raw[rel] for rel in union if raw[rel] is not None and rel not in subrepo}
    # .gitattributes of every ancestor directory (git reads all of them).
    dirs = {''}
    for rel in src:
        dirs.update(str(p) for p in PurePosixPath(rel).parents if str(p) != '.')
    dirs = sorted(dirs)
    names = [(d + '/' if d else '') + '.gitattributes' for d in dirs]
    with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
        attrs = {n: data for n, data in zip(names, pool.map(fetcher._get, names))
                 if data is not None}
    log('[seed] {} files exist upstream ({} in DEPS repositories), {} .gitattributes: {}'.format(
        len(src) + len(subrepo), len(subrepo), len(attrs), ', '.join(sorted(attrs))))
    checkouts = {'lf': dict(src)}
    crlf = git_checkout(dict(src, **attrs), work / 'git-src', autocrlf=True)
    checkouts['crlf'] = {rel: crlf[rel] for rel in src}
    sub_checkouts = {'lf': {rel: raw[rel] for rel in subrepo}}
    sub_checkouts['crlf'] = git_checkout({rel: raw[rel] for rel in subrepo},
                                         work / 'git-sub', autocrlf=True) if subrepo else {}
    starts = {}
    for cmode in CHECKOUT_MODES:
        for smode in (SUBREPO_MODES if subrepo else ('lf',)):
            content = {rel: None for rel in union}
            content.update(checkouts[cmode])
            content.update(sub_checkouts[smode])
            starts['checkout-{}+subrepo-{}'.format(cmode, smode)] = content
    converted = sum(1 for rel in src if checkouts['crlf'][rel] != src[rel])
    log('[seed] autocrlf changes {} of {} Chromium files'.format(converted, len(src)))
    return starts


def old_touched_files(commit):
    """lib.orbverse_touched_files of this repository at commit (git only)."""
    with tempfile.TemporaryDirectory(prefix='orbverse-old-touched-') as tmp:
        names = subprocess.run(['git', '-C', str(ROOT), 'ls-tree', '-r', '--name-only', commit,
                                '--', 'patches', lib.BRANDING_OVERLAY, lib.SRC_OVERLAY,
                                lib.REBRAND_CONFIG],
                               check=True, capture_output=True, text=True).stdout.splitlines()
        for name in names:
            data = subprocess.run(['git', '-C', str(ROOT), 'show', '{}:{}'.format(commit, name)],
                                  check=True, capture_output=True).stdout
            path = Path(tmp, name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        return lib.orbverse_touched_files(tmp)


def add_old_touched(argv):
    """`build_seed.py add-old-touched --seed FILE`: add the old_touched list
    to a seed made before it existed (computed from info.orbverse_commit with
    git alone; variants and blobs stay byte for byte the same)."""
    parser = argparse.ArgumentParser(prog='build_seed.py add-old-touched')
    parser.add_argument('--seed', type=Path, required=True)
    args = parser.parse_args(argv)
    meta, blobs = build_cache.read_seed(args.seed)
    touched = old_touched_files(meta['info']['orbverse_commit'])
    variant_files = set().union(*[set(v) for v in meta['variants'].values()])
    if not set(touched) <= variant_files:
        raise SeedError('files touched at the old commit missing from the seed: {}'.format(
            ', '.join(sorted(set(touched) - variant_files)[:5])))
    write_seed(args.seed, meta['info'], meta['components'], meta['variants'], blobs,
               old_touched=touched)
    print('[seed] {}: old_touched = {} of {} tracked files'.format(
        args.seed, len(touched), len(variant_files)))
    return 0


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if argv[:1] == ['add-old-touched']:
        return add_old_touched(argv[1:])
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--old-commit', required=True)
    parser.add_argument('--run-id', required=True, type=int)
    parser.add_argument('--runner-image', required=True,
                        help='runner image of the old run, e.g. 20261213.394 (job log header)')
    parser.add_argument('--visual-studio', required=True,
                        help='Visual Studio version of that image (its readme)')
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--subrepo-dir', type=Path)
    parser.add_argument('--work', type=Path)
    args = parser.parse_args(argv)
    import check_patches  # pylint: disable=import-outside-toplevel

    old_commit = subprocess.run(['git', '-C', str(ROOT), 'rev-parse', args.old_commit],
                                check=True, capture_output=True, text=True).stdout.strip()
    work = args.work or Path(tempfile.mkdtemp(prefix='orbverse-seed-'))
    work.mkdir(parents=True, exist_ok=True)
    old_roots = {mode: checkout_repo(old_commit, work / 'old-{}'.format(mode), mode == 'crlf')
                 for mode in ORBVERSE_MODES}
    old = old_roots['crlf']
    # Upstream inputs must be identical: then the pristine state (before
    # ORBVERSE) of every file is the same at the old commit and now.
    same = subprocess.run(['git', '-C', str(ROOT), 'diff', '--quiet', old_commit, 'HEAD', '--',
                           'ungoogled-chromium', 'ungoogled-chromium-windows', lib.SKIP_LIST],
                          check=False)
    if same.returncode != 0:
        raise SeedError('ungoogled-chromium, ungoogled-chromium-windows or the skip list '
                        'changed since {}'.format(old_commit))
    union = sorted(set(lib.orbverse_touched_files(old)) | set(lib.orbverse_touched_files(ROOT)))
    print('[seed] union: {} files ({} at {}, {} now)'.format(
        len(union), len(lib.orbverse_touched_files(old)), old_commit[:7],
        len(lib.orbverse_touched_files(ROOT))))
    version = (ROOT / 'ungoogled-chromium' / 'chromium_version.txt').read_text().strip()
    fetcher = check_patches.RawFetcher(version, args.subrepo_dir)
    starts = fetch_starts(union, fetcher, ROOT, work)
    sections = upstream_sections(ROOT, union)
    print('[seed] {} upstream patch sections touch the union'.format(len(sections)))
    variants, blobs = build_variants(starts, old_roots, sections, union, work)
    components = build_cache.key_components(old, toolchain={
        'seed': True, 'runner_image': args.runner_image, 'visual_studio': args.visual_studio})
    info = {
        'run_id': args.run_id,
        'orbverse_commit': old_commit,
        'orbverse_version': (old / 'orbverse_version.txt').read_text().strip(),
        'chromium_version': version,
        'runner_image': args.runner_image,
        'visual_studio': args.visual_studio,
        'generated_at_commit': subprocess.run(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'],
                                              check=True, capture_output=True,
                                              text=True).stdout.strip(),
        'created': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
        'generator': 'scripts/build_seed.py',
    }
    write_seed(args.out, info, components, variants, blobs,
               old_touched=lib.orbverse_touched_files(old))
    distinct = len({json.dumps(v, sort_keys=True) for v in variants.values()})
    print('[seed] wrote {} ({:.1f} MB): {} variants ({} distinct), {} blobs'.format(
        args.out, args.out.stat().st_size / 1e6, len(variants), distinct, len(blobs)))
    if not args.work:
        shutil.rmtree(work)
    return 0


if __name__ == '__main__':
    sys.exit(main())
