#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Compile check: build only what ORBVERSE touches (docs/BUILD.md "Compile
check job", workflow check-x64.yml).

`build.py --ci --check-only` calls write_check_ninja() on a restored relay
tree after `ninja build.ninja` (gn regeneration). It

  1. takes every tree-relative path ORBVERSE writes
     (orbverse_patchlib.orbverse_touched_files: patches/series, src-overlay,
     branding overlay), optionally filtered by --check-files-glob;
  2. scans the generated ninja files of out/Default for the build edges of
     the DEFAULT toolchain that read those files:
       * C/C++ sources (.cc .cpp .cxx .c .mm .m): every compile edge that
         has the source as an explicit input (all targets compiling it);
       * other files (.mojom .grd .grdp .ts .html .css .json ...): every edge
         that lists the file as an explicit or implicit input, plus one more
         hop (the edges reading those outputs: e.g. mojom parser output ->
         bindings generator), capped;
  3. writes out/Default/orbverse_check.ninja: `include build.ninja` plus one
     phony target `orbverse_check` over those outputs. ninja is then run as
       ninja -k 0 -C out/Default -f orbverse_check.ninja orbverse_check
     (no cmd.exe line limit on thousands of targets; outputs come from the
     graph itself, so there is never an "unknown target" abort, unlike
     `file.cc^` for a source that the Windows build does not compile).
     Each object's order-only deps (generated headers, mojom bindings) are
     built as usual;
  4. writes a report (which source maps to which outputs, which touched
     files are not in the Windows build).

Headers are not ninja inputs (deps come from /showIncludes): a touched
header is checked only through the touched sources that include it.

Standard library only.
"""

import fnmatch
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import orbverse_patchlib  # pylint: disable=wrong-import-position
sys.path.pop(0)

CHECK_NINJA = 'orbverse_check.ninja'
CHECK_TARGET = 'orbverse_check'
CPP_EXTS = ('.cc', '.cpp', '.cxx', '.c', '.mm', '.m')
# Files that never are inputs of a build edge worth checking.
SKIP_EXTS = ('.h', '.hh', '.hpp', '.inc', '.md', '.txt', '.png', '.ico', '.svg',
             '.icon', '.bmp', '.jpg', '.xtb', '.pak')
MAX_OUTPUTS_PER_FILE = 20   # non-C++ files (a .grd can feed many edges)
MAX_OTHER_OUTPUTS = 1500    # all non-C++ outputs, both hops
MAX_OUTPUTS = 5000          # everything

_TOKEN = re.compile(r'(?:\$.|[^ $])+')


def escape(path):
    """A path as ninja writes it in a build line."""
    return path.replace('$', '$$').replace(' ', '$ ').replace(':', '$:')


def touched_sources(root, files_glob=''):
    """(cpp, other): tree-relative ORBVERSE-touched paths. files_glob: comma
    separated fnmatch patterns (tree-relative); empty = everything."""
    patterns = [p.strip() for p in (files_glob or '').split(',') if p.strip()]
    cpp, other = [], []
    for rel in orbverse_patchlib.orbverse_touched_files(root):
        if patterns and not any(fnmatch.fnmatch(rel, p) for p in patterns):
            continue
        ext = os.path.splitext(rel)[1].lower()
        if ext in CPP_EXTS:
            cpp.append(rel)
        elif ext not in SKIP_EXTS and ext:
            other.append(rel)
    return cpp, other


def _logical_lines(fh):
    """Lines of a ninja file with `$` line continuations joined."""
    buf = ''
    for line in fh:
        line = line.rstrip('\r\n')
        stripped = len(line) - len(line.rstrip('$'))
        if stripped % 2 == 1:  # odd number of trailing $: continuation
            buf += line[:-1]
            continue
        yield buf + line
        buf = ''
    if buf:
        yield buf


def parse_build_line(line):
    """(outputs, explicit_inputs, implicit_inputs) of `build ...`, tokens as
    written (escaped); None if malformed. Order-only deps and validations
    (often hundreds of stamps) are cut off before tokenizing."""
    body = line[len('build '):]
    cut = body.find(' || ')
    if cut < 0:
        cut = body.find(' |@ ')
    if cut >= 0:
        body = body[:cut]
    tokens = _TOKEN.findall(body) if '$' in body else body.split()
    outs, i = [], 0
    while i < len(tokens):
        tok = tokens[i]
        i += 1
        if tok.endswith(':') and not tok.endswith('$:'):
            if tok[:-1]:
                outs.append(tok[:-1])
            break
        outs.append(tok)
    else:
        return None
    i += 1  # rule name
    explicit, implicit = [], []
    cur = explicit
    for tok in tokens[i:]:
        if tok == '|':
            cur = implicit
        elif tok in ('||', '|@'):
            break
        else:
            cur.append(tok)
    outs = [o for o in outs if o != '|']
    return outs, explicit, implicit


def ninja_files(out_dir):
    out_dir = Path(out_dir)
    for dirpath, _, names in os.walk(out_dir):
        for name in names:
            if name.endswith('.ninja') and name != CHECK_NINJA:
                yield Path(dirpath) / name


def secondary_toolchain_dirs(out_dir):
    """Top-level dirs of out_dir holding another toolchain (toolchain.ninja)."""
    out_dir = Path(out_dir)
    return sorted(p.name for p in out_dir.iterdir()
                  if p.is_dir() and (p / 'toolchain.ninja').is_file())


def scan(out_dir, explicit_wanted, any_wanted=()):
    """{input token: [first output of each default-toolchain edge reading it]}.
    explicit_wanted: escaped tokens matched among explicit inputs only (C++
    sources: their compile edges); any_wanted: among explicit and implicit
    inputs. One pass over every ninja file."""
    skip = tuple(d + '/' for d in secondary_toolchain_dirs(out_dir))
    explicit_wanted, any_wanted = set(explicit_wanted), set(any_wanted)
    found = {}
    if not explicit_wanted and not any_wanted:
        return found
    for path in ninja_files(out_dir):
        with open(path, encoding='utf-8', errors='replace') as fh:
            for line in _logical_lines(fh):
                if not line.startswith('build '):
                    continue
                parsed = parse_build_line(line)
                if not parsed or not parsed[0]:
                    continue
                outs, explicit, implicit = parsed
                first = outs[0]
                if skip and first.startswith(skip):
                    continue
                hits = [t for t in explicit if t in explicit_wanted or t in any_wanted]
                if any_wanted:
                    hits += [t for t in implicit if t in any_wanted]
                for tok in hits:
                    lst = found.setdefault(tok, [])
                    if first not in lst:
                        lst.append(first)
    return found


def select_targets(root, out_dir, files_glob=''):
    """dict: targets (escaped output tokens, ordered), per-source outputs,
    files not found in the Windows build, truncation notes."""
    root, out_dir = Path(root), Path(out_dir)
    cpp, other = touched_sources(root, files_glob)
    tree = out_dir.parent.parent
    src_token = {rel: escape('../../' + rel) for rel in cpp + other}
    present = {rel for rel in cpp + other if (tree / rel).is_file()}
    notes = []

    found = scan(out_dir, {src_token[r] for r in cpp if r in present},
                 {src_token[r] for r in other if r in present})
    per_source = {}
    targets = []
    for rel in cpp:
        outs = found.get(src_token[rel], [])
        per_source[rel] = outs
        targets.extend(outs)
    other_outs = []
    for rel in other:
        outs = found.get(src_token[rel], [])
        if len(outs) > MAX_OUTPUTS_PER_FILE:
            notes.append('{}: {} edges, first {} kept'.format(rel, len(outs), MAX_OUTPUTS_PER_FILE))
            outs = outs[:MAX_OUTPUTS_PER_FILE]
        per_source[rel] = outs
        other_outs.extend(outs)
    # Second hop for non-C++ files (generated intermediates -> their consumers).
    if other_outs:
        hop = scan(out_dir, (), set(other_outs))
        for tok in list(other_outs):
            other_outs.extend(hop.get(tok, [])[:MAX_OUTPUTS_PER_FILE])
    if len(other_outs) > MAX_OTHER_OUTPUTS:
        notes.append('non-C++ outputs: {}, first {} kept'.format(len(other_outs), MAX_OTHER_OUTPUTS))
        other_outs = other_outs[:MAX_OTHER_OUTPUTS]
    targets.extend(other_outs)
    seen, ordered = set(), []
    for t in targets:
        if t not in seen:
            seen.add(t)
            ordered.append(t)
    if len(ordered) > MAX_OUTPUTS:
        notes.append('targets: {}, first {} kept'.format(len(ordered), MAX_OUTPUTS))
        ordered = ordered[:MAX_OUTPUTS]
    missing = sorted(r for r in cpp + other if r not in present)
    not_built = sorted(r for r in present if not per_source.get(r))
    return {'targets': ordered, 'per_source': per_source, 'cpp': cpp, 'other': other,
            'missing': missing, 'not_built': not_built, 'notes': notes}


def report_text(sel):
    out = ['Compile check: {} targets from {} C/C++ and {} other ORBVERSE-touched files'.format(
        len(sel['targets']), len(sel['cpp']), len(sel['other']))]
    out.extend('note: ' + n for n in sel['notes'])
    out.append('')
    for rel, outs in sorted(sel['per_source'].items()):
        if outs:
            out.append(rel)
            out.extend('  -> ' + o for o in outs)
    if sel['not_built']:
        out.append('')
        out.append('In the tree but not built for Windows (no ninja edge reads them):')
        out.extend('  ' + r for r in sel['not_built'])
    if sel['missing']:
        out.append('')
        out.append('Not in the tree (deleted by a patch, or not applied):')
        out.extend('  ' + r for r in sel['missing'])
    return '\n'.join(out) + '\n'


PRODUCT_TARGETS = ('chrome', 'chromedriver', 'mini_installer')


def product_closure(out_dir, ninja=None, log=print):
    """Escaped tokens of everything the real build targets need (ninja -t
    inputs, transitive), or None if ninja cannot tell. Edges outside it (test
    targets, tools ungoogled pruned the inputs of) must not be built: one
    unbuildable input stops the whole ninja run before compiling."""
    out_dir = Path(out_dir)
    if ninja is None:
        tree = out_dir.resolve().parent.parent
        exe = tree / 'third_party' / 'ninja' / ('ninja.exe' if os.name == 'nt' else 'ninja')
        if not exe.is_file():
            log('[orbverse-check] note: ninja not found, no product filter')
            return None
        ninja = [str(exe)]
    try:
        res = subprocess.run(ninja + ['-C', str(out_dir), '-t', 'inputs'] + list(PRODUCT_TARGETS),
                             capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError) as err:
        log('[orbverse-check] note: ninja -t inputs failed ({}), no product filter'.format(err))
        return None
    closure = {escape(line.strip()) for line in res.stdout.splitlines() if line.strip()}
    closure |= {escape(t) for t in PRODUCT_TARGETS}
    return closure


def filter_to_product(sel, closure, log=print):
    """Keep only targets inside the product closure (see product_closure)."""
    if closure is None:
        return sel
    before = len(sel['targets'])
    sel['targets'] = [t for t in sel['targets'] if t in closure]
    dropped = before - len(sel['targets'])
    if dropped:
        sel['notes'].append('{} target(s) outside chrome/chromedriver/mini_installer '
                            'dropped (tests, pruned tools)'.format(dropped))
    return sel


def write_check_ninja(root, out_dir, report_path=None, files_glob='', log=print,
                      closure_fn=None):
    """Write out_dir/orbverse_check.ninja; returns the selection. Raises
    RuntimeError if nothing is left to build."""
    out_dir = Path(out_dir)
    sel = select_targets(root, out_dir, files_glob)
    closure = (closure_fn or product_closure)(out_dir, log=log)
    sel = filter_to_product(sel, closure, log=log)
    text = report_text(sel)
    if report_path:
        Path(report_path).write_text(text, encoding='utf-8')
    log(text.split('\n', 1)[0])
    for n in sel['notes']:
        log('[orbverse-check] note: ' + n)
    if not sel['targets']:
        raise RuntimeError('compile check: no targets (files_glob {!r} matched nothing '
                           'the Windows build compiles)'.format(files_glob))
    lines = ['# GENERATED by scripts/compile_check.py (docs/BUILD.md "Compile check job").',
             'include build.ninja', '',
             'build {}: phony $'.format(CHECK_TARGET)]
    lines.extend('    {} $'.format(t) for t in sel['targets'][:-1])
    lines.append('    {}'.format(sel['targets'][-1]))
    (out_dir / CHECK_NINJA).write_text('\n'.join(lines) + '\n', encoding='utf-8')
    return sel
