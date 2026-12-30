#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Incremental build cache for the build-x64 relay (docs/BUILD.md,
"Incremental builds").

A finished build leaves C:\\orbverse\\build\\src (patched source tree +
out/Default) and C:\\orbverse\\build\\orbverse-cache (this module's metadata):

  orbverse-cache/manifest.json      key, key components, ORBVERSE commit, and
                                    for every file ORBVERSE ever touched: its
                                    pristine state and the hash it had at the
                                    end of the build
  orbverse-cache/pristine/<path>    pre-ORBVERSE content of those files
                                    (after the ungoogled + windows patches,
                                    BEFORE domain substitution)
  orbverse-cache/domsubcache.tar.gz ungoogled's domain substitution cache of
                                    the full build (original content of every
                                    substituted file)

The stage action uploads both directories as artifact
`build-cache-<chromium version>-<key>`. The next run with the SAME key
(chromium version, ungoogled-chromium + ungoogled-chromium-windows content,
skip list, flags, build.py, toolchain) restores it and calls `restore`:

  1. check the key and the end-of-build hash of every recorded file
  2. snapshot (exists, sha256, mtime) of every recorded + currently touched file
  3. pristine copies for newly touched files (from the domsub cache, else the
     tree content, which then had no substitution)
  4. reset every such file to its pristine state (absent = delete)
  5. re-apply the CURRENT branding overlay, src-overlay and patches/series
     (scripts/apply_orbverse.py, same code as the full build)
  6. domain substitution of those files, exactly as the full build does it
     (same regex list, same file list, same function)
  7. files whose final content equals the snapshot get their old mtime back,
     so ninja rebuilds only what really changed

Any error raises; the stage action then deletes the tree and runs the normal
full build. Commands (all print JSON or plain log lines):

  build_cache.py key     --root DIR              key + artifact name
  build_cache.py decide                          full | try-cache, with reason
  build_cache.py restore --root DIR --build DIR  steps 1-7 above
  build_cache.py name    --root DIR --build DIR  artifact name of a finished
                                                 tree (exit 3: do not cache)
  build_cache.py restore --resume-from RUN --build DIR
        steps 1-7 on the relay state a failed run saved after a compile
        error (docs/BUILD.md "After a compile error"); its manifest (full,
        incremental or seeded lineage) is checked like a build cache's

Seeding from a failed run (docs/BUILD.md, "Seeding from a failed run"): the
relay state of a run from before this cache existed has no manifest.
scripts/build_seed.py reconstructs one offline (a seed); then

  build_cache.py seed-install --seed FILE --build DIR
        pick the seed variant whose expected final hashes match every tracked
        file of build/src, write orbverse-cache/manifest.json (generation 0,
        "seed" marker) and orbverse-cache/pristine/
  build_cache.py restore --seed --build DIR
        steps 1-7 with the key check relaxed (logged); the per-file hash
        check of step 1 stays, plus a runner image / Visual Studio check
"""

import argparse
import hashlib
import io
import json
import os
import platform
import shutil
import subprocess
import sys
import tarfile
import time
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import orbverse_patchlib as lib  # pylint: disable=wrong-import-position
sys.path.pop(0)

SCHEMA = 1
CACHE_DIR = 'orbverse-cache'  # sibling of build/src (never inside the tree)
MANIFEST = 'manifest.json'
PRISTINE = 'pristine'
DOMSUB_CACHE = 'domsubcache.tar.gz'
NAME_PREFIX = 'build-cache'
# Paths (repo-relative) build.py uses for domain substitution (non-tarball).
DOMAIN_REGEX = 'ungoogled-chromium/domain_regex.list'
DOMAIN_LIST = 'ungoogled-chromium-windows/domain_substitution.list'
FULL_BUILD_TOKENS = ('[full build]', '[full-build]', '[no cache]')
# Exit code of `name` when the finished tree must not be cached.
EXIT_NO_CACHE = 3
# Seed files (scripts/build_seed.py).
SEED_SCHEMA = 1
SEED_JSON = 'seed.json'
# seed-install: at most this many files may take their pristine copy from the
# unpacked tree instead of the seed (select_seed_variant).
SEED_MAX_FROM_TREE = 20
# Lines of build.py / orbverse_patchlib.py carrying this tag are left out of
# the cache key (key_components): CI control only, never compiled output.
KEY_IGNORE = b'# orbverse-key: ignore'


class CacheError(Exception):
    """The cache cannot be used; fall back to a full build."""


# --------------------------------------------------------------------------
# Key


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def key_ignored_path(rel):
    """True for files under a key directory that are not inputs: .git, and
    Python bytecode (__pycache__/, *.pyc, *.pyo). Bytecode appears the first
    time a step imports ungoogled-chromium/utils (build.py, the domain
    substitution of `restore`), so the same checkout hashed before and after
    that import gave two keys; .pyc files also embed the source mtime, which
    differs on every checkout. Ignored by ungoogled-chromium's .gitignore too."""
    parts = rel.split('/')
    if parts[0] == '.git' or '__pycache__' in parts:
        return True
    return parts[-1].endswith(('.pyc', '.pyo'))


def hash_tree(path):
    """sha256 over (relative path, content) of every input file under path
    (key_ignored_path excluded)."""
    path = Path(path)
    h = hashlib.sha256()
    for f in sorted(p for p in path.rglob('*') if p.is_file()):
        rel = f.relative_to(path).as_posix()
        if key_ignored_path(rel):
            continue
        h.update(rel.encode('utf-8') + b'\0')
        h.update(sha256_file(f).encode('ascii') + b'\n')
    return h.hexdigest()


def strip_key_ignored(data):
    """data without the lines tagged KEY_IGNORE (line endings kept as they are).
    Content without the tag is returned unchanged, so its hash is unchanged."""
    if KEY_IGNORE not in data:
        return data
    return b''.join(line for line in data.splitlines(keepends=True) if KEY_IGNORE not in line)


def hash_files(root, rels, key_ignore=False):
    """key_ignore: hash each file without its KEY_IGNORE lines (build scripts)."""
    h = hashlib.sha256()
    for rel in rels:
        p = Path(root) / rel
        h.update(rel.encode('utf-8') + b'\0')
        if not p.is_file():
            digest = 'absent'
        elif key_ignore:
            digest = sha256_bytes(strip_key_ignored(p.read_bytes()))
        else:
            digest = sha256_file(p)
        h.update(digest.encode('ascii') + b'\n')
    return h.hexdigest()


def _pip_version(name):
    try:
        from importlib import metadata  # pylint: disable=import-outside-toplevel
        return metadata.version(name)
    except Exception:  # pylint: disable=broad-except
        return 'absent'


def toolchain_info():
    """What outside the source tree shapes the compiled output.

    On Windows: the MSVC toolset (STL headers/libs, linker environment captured
    by `gn gen`) and the installed Windows SDKs. ninja does not track headers
    under Program Files (it drops them from /showIncludes deps), so a toolset
    change must invalidate the cache. Python major.minor and the pinned
    libclang bindings (V8 metagen) are included as well.
    """
    info = {
        'platform': sys.platform,
        'python': '{}.{}'.format(*sys.version_info[:2]),
        'pip_clang': _pip_version('clang'),
    }
    if sys.platform == 'win32':
        vswhere = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                       'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
        out = subprocess.run([str(vswhere), '-products', '*', '-prerelease', '-latest',
                              '-property', 'installationPath'],
                             check=True, stdout=subprocess.PIPE, text=True).stdout.strip()
        ver = Path(out, 'VC', 'Auxiliary', 'Build', 'Microsoft.VCToolsVersion.default.txt')
        info['vs_path'] = out
        info['vc_tools'] = ver.read_text().strip()
        kits = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                    'Windows Kits', '10', 'Include')
        info['windows_sdks'] = sorted(p.name for p in kits.iterdir()) if kits.is_dir() else []
    else:
        info['machine'] = platform.machine()
    return info


def key_components(root=ROOT, toolchain=None):
    """Everything that must be identical for a cached tree to be reused."""
    root = Path(root)
    return {
        'schema': SCHEMA,
        'chromium_version': (root / 'ungoogled-chromium' / 'chromium_version.txt')
                            .read_text().strip(),
        # Content, not commit ids: works the same in a copied checkout.
        'ungoogled_chromium': hash_tree(root / 'ungoogled-chromium'),
        'ungoogled_chromium_windows': hash_tree(root / 'ungoogled-chromium-windows'),
        'skip_upstream': hash_files(root, [lib.SKIP_LIST]),
        'flags': hash_files(root, ['ungoogled-chromium/flags.gn',
                                   'ungoogled-chromium-windows/flags.windows.gn',
                                   'flags.orbverse.gn']),
        # Whole files (any doubt means a full build), except lines tagged
        # KEY_IGNORE (CI control such as ninja -k and exit codes: they cannot
        # change compiled output).
        'build_scripts': hash_files(root, ['build.py', 'scripts/orbverse_patchlib.py'],
                                    key_ignore=True),
        'toolchain': toolchain if toolchain is not None else toolchain_info(),
    }


def cache_key(components):
    return sha256_bytes(json.dumps(components, sort_keys=True).encode('utf-8'))


def artifact_name(components):
    return '{}-{}-{}'.format(NAME_PREFIX, components['chromium_version'],
                             cache_key(components)[:20])


def diff_components(old, new):
    """Names of the key components that differ (for the log)."""
    return sorted(k for k in set(old) | set(new) if old.get(k) != new.get(k))


# --------------------------------------------------------------------------
# Decision


def decide(env, event):
    """Return (mode, reason); mode is 'full' or 'try-cache'.

    env: os.environ-like; event: the parsed GITHUB_EVENT_PATH payload (or {}).
    """
    force = str(env.get('ORBVERSE_FORCE_FULL_BUILD', '')).strip().lower()
    if force in ('true', '1', 'yes'):
        return 'full', 'force_full_build input is set'
    inputs = event.get('inputs') or {}
    if str(inputs.get('force_full_build', '')).strip().lower() in ('true', '1', 'yes'):
        return 'full', 'force_full_build input is set'
    ref = env.get('GITHUB_REF', '')
    if ref.startswith('refs/tags/'):
        return 'full', 'tag build ({}): releases are always clean full builds'.format(ref)
    messages = []
    if isinstance(event.get('head_commit'), dict):
        messages.append(event['head_commit'].get('message') or '')
    for commit in event.get('commits') or []:
        if isinstance(commit, dict):
            messages.append(commit.get('message') or '')
    for msg in messages:
        low = msg.lower()
        for token in FULL_BUILD_TOKENS:
            if token in low:
                return 'full', 'commit message contains {}'.format(token)
    if str(env.get('ORBVERSE_BUILD_CACHE', '')).strip().lower() in ('off', 'false', '0'):
        return 'full', 'ORBVERSE_BUILD_CACHE is off'
    return 'try-cache', 'no full-build request'


def restore_source(env, event):
    """Where stage 1 takes its tree from when decide() says try-cache.

    Returns (source, run_id, note): source 'resume' (resume_from_run: the
    relay state a failed run saved after a compile error, docs/BUILD.md
    "After a compile error"), 'seed' (seed_from_run) or 'cache' (the build
    cache of the current key). resume_from_run wins over seed_from_run: a
    newer failed run that saved its state is further along than the old run
    the seed describes, and its manifest already carries the seed lineage."""
    inputs = event.get('inputs') or {}

    def pick(env_name, input_name):
        value = str(env.get(env_name, '') or inputs.get(input_name, '') or '').strip()
        return value or None

    resume = pick('ORBVERSE_RESUME_FROM_RUN', 'resume_from_run')
    seed = pick('ORBVERSE_SEED_FROM_RUN', 'seed_from_run')
    if resume:
        note = 'resume_from_run {}'.format(resume)
        if seed:
            note += ' (seed_from_run {} ignored: prefer the newer failed run\'s saved state)'.format(
                seed)
        return 'resume', resume, note
    if seed:
        return 'seed', seed, 'seed_from_run {}'.format(seed)
    return 'cache', None, 'build cache of the current key'


# --------------------------------------------------------------------------
# Full build side (called from build.py)


def snapshot_pristine(tree, cache_dir, root=ROOT):
    """Before apply_orbverse.py: save the pre-ORBVERSE state of every file it
    will touch. Returns {rel: 'present' | 'absent'}."""
    tree, cache_dir = Path(tree), Path(cache_dir)
    pristine_dir = cache_dir / PRISTINE
    states = {}
    for rel in lib.orbverse_touched_files(root):
        src = tree / rel
        if src.is_file():
            dst = pristine_dir / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src, dst)
            states[rel] = 'present'
        elif src.exists():
            raise CacheError('touched path is not a regular file: ' + rel)
        else:
            states[rel] = 'absent'
    return states


def _file_hash_or_none(path):
    return sha256_file(path) if path.is_file() else None


def write_manifest(tree, cache_dir, states, components, root=ROOT, generation=0,
                   base=None, extra=None):
    """After domain substitution: record the end state of every tracked file."""
    tree, cache_dir = Path(tree), Path(cache_dir)
    manifest = {
        'schema': SCHEMA,
        'key': cache_key(components),
        'components': components,
        'orbverse_commit': os.environ.get('GITHUB_SHA', 'unknown'),
        'orbverse_version': (Path(root) / 'orbverse_version.txt').read_text().strip(),
        'generation': generation,
        'base_full_build': base or os.environ.get('GITHUB_SHA', 'unknown'),
        'created': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
        'domain_substitution_list': DOMAIN_LIST,
        'files': {rel: {'pristine': st, 'final': _file_hash_or_none(tree / rel)}
                  for rel, st in sorted(states.items())},
    }
    manifest.update(extra or {})
    cache_dir.mkdir(parents=True, exist_ok=True)
    tmp = cache_dir / (MANIFEST + '.tmp')
    tmp.write_text(json.dumps(manifest, indent=1, sort_keys=True))
    tmp.replace(cache_dir / MANIFEST)
    return manifest


def load_manifest(cache_dir):
    path = Path(cache_dir) / MANIFEST
    if not path.is_file():
        raise CacheError('no manifest at {}'.format(path))
    manifest = json.loads(path.read_text())
    if manifest.get('schema') != SCHEMA:
        raise CacheError('manifest schema {} != {}'.format(manifest.get('schema'), SCHEMA))
    return manifest


def check_compatible(manifest, components):
    """Raise CacheError unless the manifest was made with exactly these inputs."""
    if manifest.get('key') != cache_key(components):
        raise CacheError('cache key differs in: {}'.format(
            ', '.join(diff_components(manifest.get('components', {}), components)) or 'key'))
    if manifest.get('key') != cache_key(manifest.get('components', {})):
        raise CacheError('manifest key does not match its own components')


# --------------------------------------------------------------------------
# Incremental side


def read_domsub_originals(cache_tar, wanted):
    """{rel: original bytes} from ungoogled's domain substitution cache for the
    wanted paths, after checking each substituted crc32 against the index."""
    wanted = set(wanted)
    if not wanted:
        return {}, {}
    originals, index = {}, {}
    with tarfile.open(str(cache_tar), 'r:gz') as tar:
        for member in tar:
            name = member.name.replace('\\', '/')
            if name == 'cache_index.list':
                for line in tar.extractfile(member).read().decode('utf-8').splitlines():
                    rel, crc = line.rsplit('|', 1)
                    index[rel] = int(crc, 16)
            elif name.startswith('orig/') and name[5:] in wanted:
                originals[name[5:]] = tar.extractfile(member).read()
    if set(originals) - set(index):
        raise CacheError('domain substitution cache has files missing from its index')
    return originals, index


def _stat(path):
    if path.is_file():
        st = path.stat()
        return True, sha256_file(path), st.st_mtime_ns
    if path.exists():
        raise CacheError('tracked path is not a regular file: {}'.format(path))
    return False, None, None


def _remove(tree, path):
    path.unlink()
    parent = path.parent
    while parent != tree:
        try:
            parent.rmdir()  # only if empty
        except OSError:
            break
        parent = parent.parent


def default_apply(tree, root, patch_bin):
    """Re-apply ORBVERSE exactly like the full build (scripts/apply_orbverse.py)."""
    sys.path.insert(0, str(ROOT / 'scripts'))
    import apply_orbverse  # pylint: disable=import-outside-toplevel
    sys.path.pop(0)
    apply_orbverse.apply_all(Path(tree), patch_bin=patch_bin, root=Path(root))


def default_substitute(root, tree, rels):
    """Domain substitution of rels, with the same code and lists as build.py."""
    sys.path.insert(0, str(ROOT / 'ungoogled-chromium' / 'utils'))
    import domain_substitution  # pylint: disable=import-outside-toplevel
    sys.path.pop(0)
    listed = set(filter(len, (Path(root) / DOMAIN_LIST).read_text().splitlines()))
    regex_pairs = domain_substitution.DomainRegexList(Path(root) / DOMAIN_REGEX).regex_pairs
    count = 0
    for rel in rels:
        path = Path(tree) / rel
        if rel not in listed or not path.exists() or path.is_symlink():
            continue
        crc, _orig = domain_substitution._substitute_path(path, regex_pairs)  # pylint: disable=protected-access
        if crc is not None:
            count += 1
    return count


KNOWN_PRISTINE = 'build-seed/pristine'


def known_pristine(root, tree, rel, substitute_fn=None):
    """Pristine (pre-domain-substitution) content of a listed file from the
    committed copies in build-seed/pristine/, accepted only if domain
    substitution of that copy reproduces the tree's file byte for byte
    (LF and CRLF line endings are both tried). None if there is no copy or
    it does not reproduce the tree."""
    src = Path(root) / KNOWN_PRISTINE / rel
    if not src.is_file():
        return None
    target = (Path(tree) / rel).read_bytes()
    base = src.read_bytes().replace(b'\r\n', b'\n')
    substitute_fn = substitute_fn or default_substitute
    for candidate in (base, base.replace(b'\n', b'\r\n')):
        with tempfile.TemporaryDirectory() as tmp:
            dst = Path(tmp) / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(candidate)
            substitute_fn(root, tmp, [rel])
            if dst.read_bytes() == target:
                print('[orbverse-cache] pristine of {} from {} (substitution '
                      'reproduces the tree)'.format(rel, KNOWN_PRISTINE))
                return candidate
    return None


def restore(tree, cache_dir, components, root=ROOT, patch_bin=None, apply_fn=None,
            substitute_fn=None, log=print, now_ns=None, seed=False, env=None,
            vs_version_fn=None, resume_from=None):
    """Turn a restored cached tree into the tree a full build of the current
    commit would produce (for ORBVERSE-touched files), keeping the mtime of
    every file whose content did not change. Returns stats; raises CacheError
    (or anything else) when the cache must not be used.

    seed=True: the manifest comes from seed-install (a failed run from before
    the cache existed): the key check is replaced by check_seed_toolchain and
    a loud log of the differing key components; everything else, including
    the end-state hash of every tracked file, is checked as usual.

    resume_from (run id): the tree is the relay state a failed run saved
    (docs/BUILD.md "After a compile error"), restored exactly like a build
    cache (normal key check). A seeded lineage needs no relaxation here: the
    seeded restore wrote its manifest under the key of that run, and
    `seeded_from` travels on."""
    tree, cache_dir, root = Path(tree), Path(cache_dir), Path(root)
    apply_fn = apply_fn or default_apply
    substitute_fn = substitute_fn or default_substitute
    manifest = load_manifest(cache_dir)
    if seed:
        if not isinstance(manifest.get('seed'), dict) or manifest.get('generation') != 0:
            raise CacheError('seed mode needs a seed manifest (seed-install)')
        check_seed_toolchain(manifest['seed'], env=env, vs_version_fn=vs_version_fn, log=log)
        log('[orbverse-seed] WARNING: SEED MODE, cache key check relaxed. Seed from run {} '
            '(commit {}); key components that differ: {}'.format(
                manifest['seed'].get('run_id'), manifest.get('orbverse_commit'),
                ', '.join(diff_components(manifest.get('components', {}), components))
                or 'none'))
    else:
        if 'seed' in manifest:
            raise CacheError('seed manifest outside seed mode')
        if resume_from is not None:
            lineage = manifest.get('seeded_from')
            log('[orbverse-cache] resuming the saved state of failed run {} (commit {}, '
                'generation {}{})'.format(
                    resume_from, manifest.get('orbverse_commit'), manifest.get('generation'),
                    ', seeded from run {}'.format(lineage.get('run_id'))
                    if isinstance(lineage, dict) else ''))
        check_compatible(manifest, components)
    if manifest.get('domain_substitution_list') != DOMAIN_LIST:
        raise CacheError('cache used another domain substitution list')
    if not (tree / 'BUILD.gn').is_file() or not (tree / 'out' / 'Default' / 'args.gn').is_file():
        raise CacheError('restored tree is incomplete (BUILD.gn or out/Default/args.gn missing)')
    old = manifest['files']
    new_touched = lib.orbverse_touched_files(root)
    union = sorted(set(old) | set(new_touched))
    pristine_dir = cache_dir / PRISTINE

    # 1+2. Verify the recorded end state and snapshot everything we may change.
    before = {}
    for rel in union:
        before[rel] = _stat(tree / rel)
        if rel in old and before[rel][1] != old[rel]['final']:
            raise CacheError('cached tree does not match its manifest: ' + rel)
        if rel in old and old[rel]['pristine'] == 'present' and \
                not (pristine_dir / rel).is_file():
            raise CacheError('pristine copy missing: ' + rel)

    # 3. Pristine state of files ORBVERSE touches for the first time. Their
    # current content is upstream content after domain substitution.
    fresh = [rel for rel in new_touched if rel not in old]
    present = [rel for rel in fresh if before[rel][0]]
    domsub = cache_dir / DOMSUB_CACHE
    if present and not domsub.is_file():
        # Only listed files can have been substituted. A seeded tree has no
        # domain substitution cache; unlisted files are still fine.
        listed = set(filter(len, (root / DOMAIN_LIST).read_text().splitlines()))
        need = [rel for rel in present if rel in listed]
        known = {}
        unknown = []
        for rel in need:
            content = known_pristine(root, tree, rel)
            if content is None:
                unknown.append(rel)
            else:
                known[rel] = content
        if unknown:
            raise CacheError('domain substitution cache missing (needed for {})'.format(
                ', '.join(unknown[:5])))
        present = []
    else:
        known = {}
    originals, index = read_domsub_originals(domsub, present) if present else ({}, {})
    originals.update(known)
    for rel in known:
        index[rel] = zlib.crc32((tree / rel).read_bytes())
    states = {rel: v['pristine'] for rel, v in old.items()}
    for rel in fresh:
        if not before[rel][0]:
            states[rel] = 'absent'
            continue
        current = (tree / rel).read_bytes()
        if rel in index:
            if zlib.crc32(current) != index[rel]:
                raise CacheError('substituted file changed since the full build: ' + rel)
            if rel not in originals:
                raise CacheError('original missing from domain substitution cache: ' + rel)
            content = originals[rel]
        else:
            content = current  # domain substitution did not change it
        dst = pristine_dir / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(content)
        states[rel] = 'present'

    # 4. Reset to pristine.
    for rel in union:
        path = tree / rel
        if states[rel] == 'present':
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(pristine_dir / rel, path)
        elif path.exists():
            _remove(tree, path)
    marker = tree / '.orbverse_applied'
    if marker.exists():
        marker.unlink()

    # 5. Re-apply the current ORBVERSE changes (same code as the full build).
    apply_fn(tree, root, patch_bin)
    # 6. Domain substitution, as in the full build, for exactly these files.
    substituted = substitute_fn(root, tree, union)

    # 7. mtimes: unchanged content keeps its old mtime, changed content is
    # strictly newer than anything in the cached tree.
    now_ns = now_ns if now_ns is not None else time.time_ns()
    changed, added, removed, unchanged = [], [], [], 0
    for rel in union:
        path = tree / rel
        was, old_hash, old_mtime = before[rel]
        is_now = path.is_file()
        if was and is_now and sha256_file(path) == old_hash:
            os.utime(path, ns=(old_mtime, old_mtime))
            unchanged += 1
        elif is_now:
            stamp = max(now_ns, (old_mtime or 0) + 2 * 10**9)
            os.utime(path, ns=(stamp, stamp))
            (changed if was else added).append(rel)
        elif was:
            removed.append(rel)
    lineage = manifest.get('seed') or manifest.get('seeded_from')
    extra = {'seeded_from': lineage} if lineage else {}
    if resume_from is not None:
        extra['resumed_from'] = {'run_id': str(resume_from),
                                 'orbverse_commit': manifest.get('orbverse_commit'),
                                 'generation': manifest.get('generation')}
    new_manifest = write_manifest(
        tree, cache_dir, {rel: states[rel] for rel in union}, components, root=root,
        generation=int(manifest.get('generation', 0)) + 1,
        base=manifest.get('base_full_build'),
        extra=extra or None)
    stats = {
        'tracked': len(union), 'unchanged': unchanged, 'changed': changed,
        'added': added, 'removed': removed, 'substituted': substituted,
        'generation': new_manifest['generation'],
        'cached_commit': manifest.get('orbverse_commit'),
        'seeded_from': lineage.get('run_id') if isinstance(lineage, dict) else None,
    }
    log('[orbverse-cache] restored cache of {} (generation {}): {} tracked files, {} unchanged, '
        '{} changed, {} added, {} removed'.format(
            stats['cached_commit'], stats['generation'], stats['tracked'], unchanged,
            len(changed), len(added), len(removed)))
    for label, items in (('changed', changed), ('added', added), ('removed', removed)):
        for rel in items:
            log('[orbverse-cache]   {}: {}'.format(label, rel))
    return stats


# --------------------------------------------------------------------------
# Seed (docs/BUILD.md, "Seeding from a failed run"; scripts/build_seed.py)


def visual_studio_version():
    """installationVersion of the newest Visual Studio (vswhere), or None."""
    if sys.platform != 'win32':
        return None
    vswhere = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                   'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    try:
        return subprocess.run([str(vswhere), '-products', '*', '-prerelease', '-latest',
                               '-property', 'installationVersion'], check=True,
                              stdout=subprocess.PIPE, text=True).stdout.strip() or None
    except (OSError, subprocess.CalledProcessError):
        return None


def check_seed_toolchain(info, env=None, vs_version_fn=None, log=print):
    """The old run's toolchain is not in the seed key (it was never recorded);
    instead require the same runner image, or at least the same Visual Studio
    (MSVC headers/libs are not tracked by ninja)."""
    env = os.environ if env is None else env
    want_image = str(info.get('runner_image') or '')
    have_image = str(env.get('ImageVersion') or '')
    if want_image and (have_image == want_image or have_image.startswith(want_image + '.')):
        log('[orbverse-seed] runner image {} = seed runner image {}'.format(have_image,
                                                                           want_image))
        return
    want_vs = info.get('visual_studio')
    have_vs = (vs_version_fn or visual_studio_version)()
    if want_vs and have_vs == want_vs:
        log('[orbverse-seed] WARNING: runner image {} differs from the seed\'s {}, but Visual '
            'Studio is the same ({})'.format(have_image or 'unknown', want_image, have_vs))
        return
    raise CacheError('seed toolchain mismatch: runner image {} (seed {}), Visual Studio {} '
                     '(seed {})'.format(have_image or 'unknown', want_image or 'unknown',
                                        have_vs or 'unknown', want_vs or 'unknown'))


def read_seed(path):
    """(meta, blobs) of a seed file; blobs {sha256: bytes} (content checked)."""
    blobs, meta = {}, None
    with tarfile.open(str(path), 'r:*') as tar:
        for member in tar:
            if not member.isfile():
                continue
            data = tar.extractfile(member).read()
            if member.name == SEED_JSON:
                meta = json.loads(data.decode('utf-8'))
            elif member.name.startswith('blobs/'):
                digest = member.name[len('blobs/'):]
                if sha256_bytes(data) != digest:
                    raise CacheError('seed blob {} is corrupt'.format(digest))
                blobs[digest] = data
    if not meta or meta.get('seed_schema') != SEED_SCHEMA:
        raise CacheError('not a seed file (schema {})'.format(meta and meta.get('seed_schema')))
    return meta, blobs


def domsub_safe(root, data):
    """None if adopting data (a file's content in an already substituted tree)
    as the PRE-substitution pristine copy is exact, else the reason it is not.

    restore() runs domain substitution again on whatever it builds from the
    pristine copy. ungoogled's regex list is NOT idempotent in general:
    goo\\.gl(e?) -> goo.gl\\g<1>.qjz9zk matches its own output. So instead of
    trusting idempotence, require that no pattern matches data at all: then
    substitution leaves every line of data unchanged (no pattern spans a
    line), lines ORBVERSE adds are substituted as in a full build, and the
    result equals a full build of the true pristine content."""
    if not data:
        return None
    sys.path.insert(0, str(ROOT / 'ungoogled-chromium' / 'utils'))
    import domain_substitution  # pylint: disable=import-outside-toplevel
    sys.path.pop(0)
    content = None
    for encoding in domain_substitution.TREE_ENCODINGS:
        try:
            content = data.decode(encoding)
            break
        except UnicodeDecodeError:
            continue
    if content is None:
        return 'cannot be decoded'
    for pair in domain_substitution.DomainRegexList(Path(root) / DOMAIN_REGEX).regex_pairs:
        match = pair.pattern.search(content)
        if match:
            return 'domain regex {!r} matches {!r}: substitution would change it again'.format(
                pair.pattern.pattern, match.group(0))
    return None


def _from_tree_reason(rel, entry, tree, old_touched, listed, root):
    """None if a mismatching file may take its pristine copy from the tree
    (see select_seed_variant), else why not."""
    if old_touched is None:
        return 'seed has no old_touched list'
    if rel in old_touched:
        return 'touched by ORBVERSE at the seed commit'
    path = tree / rel
    if not path.is_file():
        return 'not in the tree'
    if rel not in listed and entry.get('pristine') != entry.get('final'):
        # Untouched and unsubstituted: the seed itself must say final == pristine.
        return 'seed entry is inconsistent (final != pristine)'
    if rel in listed:
        return domsub_safe(root, path.read_bytes())
    return None


def select_seed_variant(meta, tree, log=print, root=ROOT, max_from_tree=SEED_MAX_FROM_TREE,
                        actual=None):
    """(name, entries, from_tree) of the variant that describes tree.

    A variant matches exactly when its final hashes match every tracked file.
    Without an exact match, a variant still qualifies when every mismatching
    file was NOT touched by ORBVERSE at the seed commit (seed `old_touched`),
    is present in the tree, and at most max_from_tree files mismatch: the
    tree's content of such a file is upstream content after the ungoogled
    patches (and after domain substitution, which _from_tree_reason checks is
    harmless), i.e. its true pristine state, while the seed's copy came from
    an offline fetch that can differ from the runner's checkout (DEPS
    repositories). from_tree {rel: tree sha256} lists those files.

    Exact matches win; otherwise the fewest mismatches; ties are refused if
    their (effective) pristine content differs, else the patch-msys variant
    is preferred. Raises CacheError if nothing qualifies."""
    tree, root = Path(tree), Path(root)
    variants = meta.get('variants') or {}
    if not variants:
        raise CacheError('seed has no variants')
    old_touched = set(meta['old_touched']) if 'old_touched' in meta else None
    listed = set(filter(len, (root / DOMAIN_LIST).read_text().splitlines()))
    rels = sorted(set().union(*[set(v) for v in variants.values()]))
    if actual is None:
        actual = {rel: _stat(tree / rel)[1] for rel in rels}
    candidates, report = [], []
    for name in sorted(variants):
        entries = variants[name]
        bad = [rel for rel in rels if rel not in entries or entries[rel]['final'] != actual[rel]]
        if not bad:
            candidates.append((0, name, {}))
            continue
        line = '{}: {} of {} differ (e.g. {})'.format(name, len(bad), len(rels),
                                                       ', '.join(bad[:3]))
        if len(bad) > max_from_tree:
            report.append(line + '; more than {} differ'.format(max_from_tree))
            continue
        refused = []
        for rel in bad:
            why = (_from_tree_reason(rel, entries[rel], tree, old_touched, listed, root)
                   if rel in entries else 'not in this variant')
            if why:
                refused.append('{} ({})'.format(rel, why))
        if refused:
            report.append(line + '; not adoptable: ' + ', '.join(refused[:3]))
            continue
        candidates.append((len(bad), name, {rel: actual[rel] for rel in bad}))
    for line in report:
        log('[orbverse-seed]   no match: ' + line)
    if not candidates:
        raise CacheError('the unpacked tree matches no seed variant: it is not the tree the '
                         'seed describes')
    best = min(c[0] for c in candidates)
    group = [c for c in candidates if c[0] == best]

    def effective(cand):
        _count, name, from_tree = cand
        return json.dumps({r: (('tree', from_tree[r]) if r in from_tree else e['pristine'])
                           for r, e in variants[name].items()}, sort_keys=True)

    if len({effective(c) for c in group}) > 1:
        raise CacheError('seed variants {} all match but disagree on pristine content'.format(
            ', '.join(c[1] for c in group)))
    group.sort(key=lambda c: ('+patch-msys+' not in c[1], c[1]))
    _count, name, from_tree = group[0]
    others = [c[1] for c in group[1:]]
    log('[orbverse-seed] tree matches seed variant {} ({} tracked files{}{})'.format(
        name, len(rels),
        '; {} with pristine content from the tree'.format(len(from_tree)) if from_tree else '',
        '; also ' + ', '.join(others) if others else ''))
    for rel in sorted(from_tree):
        log('[orbverse-seed] WARNING: PRISTINE FROM TREE: {} differs from the seed (seed final '
            '{}, tree {}); not touched by ORBVERSE at the seed commit, so the tree\'s content '
            'is taken as its pristine state'.format(rel, variants[name][rel]['final'],
                                                    from_tree[rel]))
    return name, variants[name], from_tree


def install_seed(seed_path, tree, cache_dir, log=print, root=ROOT,
                 max_from_tree=SEED_MAX_FROM_TREE):
    """Verify the tree against the seed and write the generation-0 manifest
    and pristine copies, as if the old run had recorded them."""
    tree, cache_dir = Path(tree), Path(cache_dir)
    if not (tree / 'BUILD.gn').is_file():
        raise CacheError('no tree at {}'.format(tree))
    meta, blobs = read_seed(seed_path)
    name, entries, from_tree = select_seed_variant(meta, tree, log=log, root=root,
                                                   max_from_tree=max_from_tree)
    if cache_dir.exists():
        shutil.rmtree(cache_dir)
    pristine_dir = cache_dir / PRISTINE
    files = {}
    for rel, entry in sorted(entries.items()):
        if rel in from_tree:
            data = (tree / rel).read_bytes()
            if sha256_bytes(data) != from_tree[rel]:
                raise CacheError('tree file changed during seed-install: ' + rel)
            dst = pristine_dir / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(data)
            files[rel] = {'pristine': 'present', 'final': from_tree[rel],
                          'pristine_from_tree': True}
            continue
        if entry['pristine'] is None:
            files[rel] = {'pristine': 'absent', 'final': entry['final']}
            continue
        if entry['pristine'] not in blobs:
            raise CacheError('seed blob missing for ' + rel)
        dst = pristine_dir / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(blobs[entry['pristine']])
        files[rel] = {'pristine': 'present', 'final': entry['final']}
    info = dict(meta.get('info') or {}, variant=name,
                seed_file=Path(seed_path).name, seed_sha256=sha256_file(seed_path))
    if from_tree:
        # Travels on as `seeded_from` in every later manifest.
        info['pristine_from_tree'] = sorted(from_tree)
    components = meta.get('components') or {}
    manifest = {
        'schema': SCHEMA,
        'key': cache_key(components),
        'components': components,
        'orbverse_commit': info.get('orbverse_commit', 'unknown'),
        'orbverse_version': info.get('orbverse_version', 'unknown'),
        'generation': 0,
        'base_full_build': 'seed:run-{}@{}'.format(info.get('run_id'),
                                                   info.get('orbverse_commit')),
        'created': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
        'domain_substitution_list': DOMAIN_LIST,
        'files': files,
        'seed': info,
        'pristine_from_tree': sorted(from_tree),
    }
    cache_dir.mkdir(parents=True, exist_ok=True)
    (cache_dir / MANIFEST).write_text(json.dumps(manifest, indent=1, sort_keys=True))
    log('[orbverse-seed] installed seed manifest: run {}, commit {}, variant {}, {} files{}'.format(
        info.get('run_id'), info.get('orbverse_commit'), name, len(files),
        ' ({} pristine from tree: {})'.format(len(from_tree), ', '.join(sorted(from_tree)))
        if from_tree else ''))
    return manifest


# --------------------------------------------------------------------------
# CLI


def _load_event():
    path = os.environ.get('GITHUB_EVENT_PATH')
    if path and Path(path).is_file():
        try:
            return json.loads(Path(path).read_text(encoding='utf-8'))
        except ValueError:
            return {}
    return {}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest='cmd', required=True)
    p_key = sub.add_parser('key')
    p_key.add_argument('--root', type=Path, default=ROOT)
    sub.add_parser('decide')
    for name in ('restore', 'name', 'seed-install'):
        p = sub.add_parser(name)
        p.add_argument('--root', type=Path, default=ROOT)
        p.add_argument('--build', type=Path, required=True, help='C:\\orbverse\\build')
        if name == 'restore':
            p.add_argument('--patch-bin', type=Path, default=None)
            p.add_argument('--seed', action='store_true',
                           help='manifest from seed-install: relaxed key check')
            p.add_argument('--resume-from', default=None, metavar='RUN_ID',
                           help='tree is the saved state of failed run RUN_ID')
        if name == 'seed-install':
            p.add_argument('--seed', type=Path, required=True, help='seed file (.tar.xz)')
    args = parser.parse_args(argv)

    if args.cmd == 'seed-install':
        try:
            install_seed(args.seed, args.build / 'src', args.build / CACHE_DIR)
        except CacheError as exc:
            print('[orbverse-seed] seed not usable: {}'.format(exc), file=sys.stderr)
            return 1
        return 0

    if args.cmd == 'decide':
        event = _load_event()
        mode, reason = decide(os.environ, event)
        source, run_id, note = restore_source(os.environ, event)
        print(json.dumps({'mode': mode, 'reason': reason, 'source': source, 'run': run_id,
                          'note': note}))
        return 0
    components = key_components(args.root)
    if args.cmd == 'key':
        print(json.dumps({'key': cache_key(components), 'name': artifact_name(components),
                          'components': components}))
        return 0
    cache_dir = args.build / CACHE_DIR
    tree = args.build / 'src'
    if args.cmd == 'name':
        manifest = None
        try:
            manifest = load_manifest(cache_dir)
            check_compatible(manifest, components)
        except CacheError as exc:
            print('[orbverse-cache] not caching this tree: {}'.format(exc), file=sys.stderr)
            if manifest is not None:
                recorded = manifest.get('components', {})
                for comp in diff_components(recorded, components):
                    print('[orbverse-cache]   {}: manifest {} / now {}'.format(
                        comp, json.dumps(recorded.get(comp)), json.dumps(components.get(comp))),
                        file=sys.stderr)
            return EXIT_NO_CACHE
        print(artifact_name(components))
        return 0
    patch_bin = args.patch_bin or (tree / 'third_party' / 'git' / 'usr' / 'bin' / 'patch.exe')
    if args.seed and args.resume_from:
        parser.error('--seed and --resume-from exclude each other')
    restore(tree, cache_dir, components, root=args.root,
            patch_bin=patch_bin if patch_bin.exists() else None, seed=args.seed,
            resume_from=args.resume_from)
    return 0


if __name__ == '__main__':
    sys.exit(main())
