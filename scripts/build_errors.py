#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Compile errors of a relay stage and what the stage does next (docs/BUILD.md
"After a compile error").

build.py runs ninja with `-k 0` in CI, so one stage collects every compile
error it can reach. The stage action (.github/actions/stage/index.js) writes
the output of build.py to a log file and then calls

  build_errors.py finish --exit-code N --log FILE --out DIR

which writes DIR/compile-errors.md (every FAILED: target + its first error
line; job summary and artifact `compile-errors`), DIR/compile-errors.txt
(the same plus the full output of each failed step, capped) and prints one
JSON line: {"action": ..., "reason": ..., "errors": count}.

Actions (stage_outcome):
  finished       build.py succeeded (packages are uploaded)
  save-continue  ninja hit its deadline (exit 124): save the relay state,
                 the next stage continues (errors so far are reported)
  save-fail      ninja stopped with errors (exit 125, or a build.py without
                 that exit code whose log shows ninja stopping after FAILED:
                 steps): save the relay state, then fail the job so the next
                 stage does not start; resume later with resume_from_run
  fail           anything else (gn, toolchain setup, packaging...): fail
                 without saving (the tree is not worth 15+ GB of upload)
"""

import argparse
import json
import re
import sys
from pathlib import Path

BUILD_TIMEOUT_EXIT_CODE = 124  # build.py _BUILD_TIMEOUT_EXIT_CODE
NINJA_FAILED_EXIT_CODE = 125   # build.py _NINJA_FAILED_EXIT_CODE
# Limits: the job summary takes at most 1 MiB per step.
SUMMARY_MAX_TARGETS = 200
LINE_MAX = 400
BLOCK_MAX_LINES = 120
BLOCK_LINE_MAX = 1000  # compiler command lines are ~10 KB

# Optional timestamp of a downloaded Actions log line.
_TS = re.compile(r'^\ufeff?(?:\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d+)?Z )?')
_FAILED = re.compile(r'^FAILED: (?:\[code=(-?\w+)\] )?(.*?)\s*$')
_PROGRESS = re.compile(r'^\[\d+/\d+\] ')
# clang/clang-cl "file(l,c): error: ...", "fatal error: ...", MSVC/lld
# "foo.obj : error LNK2019: ...", "error C2065: ...", rustc "error[E0425]: ...".
_ERROR = re.compile(r'(?:^|[\s:(])(?:fatal )?error(?:\[\w+\]| [A-Z]+\d+)?:', re.IGNORECASE)
_NINJA_STOP = re.compile(r'^ninja: build stopped: (.*)$')


def _clean(line):
    return _TS.sub('', line.rstrip('\r\n'), count=1)


def parse_log(lines):
    """{'failures': [{'target', 'code', 'error', 'lines'}], 'stopped': reason}.

    A failure block starts at `FAILED: [code=N] target` and ends at the next
    ninja progress line, FAILED: line or `ninja:` line. 'error' is the first
    line of the block that looks like a compiler/linker error, else the first
    non-command line, else ''. A target that fails twice is listed once."""
    failures, seen, current, stopped = [], set(), None, None
    for raw in lines:
        line = _clean(raw)
        m = _FAILED.match(line)
        if m or _PROGRESS.match(line) or line.startswith('ninja: '):
            current = None
        if m:
            target = m.group(2)
            if target in seen:
                continue
            seen.add(target)
            current = {'target': target, 'code': m.group(1), 'error': '', 'lines': []}
            failures.append(current)
            continue
        stop = _NINJA_STOP.match(line)
        if stop:
            stopped = stop.group(1)
        if current is not None:
            if len(current['lines']) < BLOCK_MAX_LINES:
                current['lines'].append(line)
            if not current['error'] and _ERROR.search(line):
                current['error'] = line.strip()
    for f in failures:
        if not f['error']:
            # The first line is ninja's command line; take the next one.
            rest = [l.strip() for l in f['lines'][1:] if l.strip()]
            f['error'] = rest[0] if rest else ''
    return {'failures': failures, 'stopped': stopped}


def _short(text):
    text = text.replace('`', "'")
    return text if len(text) <= LINE_MAX else text[:LINE_MAX - 3] + '...'


def summary_markdown(parsed, run_id=None):
    failures = parsed['failures']
    if not failures:
        return ''
    out = ['### Compile errors: {} failed step{}'.format(
        len(failures), '' if len(failures) == 1 else 's')]
    if parsed['stopped']:
        out.append('ninja: build stopped: {}'.format(_short(parsed['stopped'])))
    out.append('')
    for f in failures[:SUMMARY_MAX_TARGETS]:
        out.append('* `{}`: `{}`'.format(_short(f['target']),
                                         _short(f['error']) or '(no error line found)'))
    if len(failures) > SUMMARY_MAX_TARGETS:
        out.append('* ... and {} more (artifact `compile-errors`)'.format(
            len(failures) - SUMMARY_MAX_TARGETS))
    if run_id:
        out.append('')
        out.append('Fix the errors, push, then continue from this run\'s saved state: '
                   'dispatch build-x64 with `resume_from_run={}` '
                   '(docs/BUILD.md "After a compile error").'.format(run_id))
    return '\n'.join(out) + '\n'


def full_text(parsed):
    out = []
    for f in parsed['failures']:
        out.append('FAILED: {}'.format(f['target']))
        out.append('  first error: {}'.format(f['error'] or '(none found)'))
        out.extend('  | ' + (l if len(l) <= BLOCK_LINE_MAX else l[:BLOCK_LINE_MAX] + ' [...]')
                   for l in f['lines'])
        out.append('')
    if parsed['stopped']:
        out.append('ninja: build stopped: {}'.format(parsed['stopped']))
    return '\n'.join(out) + '\n'


def stage_outcome(exit_code, parsed):
    """(action, reason); see the module docstring."""
    n = len(parsed['failures'])
    if exit_code == 0:
        return 'finished', 'build.py succeeded'
    if exit_code == BUILD_TIMEOUT_EXIT_CODE:
        return 'save-continue', 'ninja reached its deadline{}'.format(
            ' with {} failed step(s) so far'.format(n) if n else '')
    if exit_code == NINJA_FAILED_EXIT_CODE:
        return 'save-fail', 'ninja stopped with {} failed step(s)'.format(n)
    if n and parsed['stopped']:
        return 'save-fail', 'build.py exit {}: ninja stopped ({}) with {} failed step(s)'.format(
            exit_code, parsed['stopped'], n)
    return 'fail', 'build.py exit {} (not a ninja compile error)'.format(exit_code)


def finish(exit_code, log_path, out_dir, run_id=None):
    log_path, out_dir = Path(log_path), Path(out_dir)
    if log_path.is_file():
        with open(log_path, encoding='utf-8', errors='replace') as f:
            parsed = parse_log(f)
    else:
        parsed = {'failures': [], 'stopped': None}
    action, reason = stage_outcome(exit_code, parsed)
    if parsed['failures']:
        out_dir.mkdir(parents=True, exist_ok=True)
        (out_dir / 'compile-errors.md').write_text(summary_markdown(parsed, run_id),
                                                   encoding='utf-8')
        (out_dir / 'compile-errors.txt').write_text(full_text(parsed), encoding='utf-8')
    return {'action': action, 'reason': reason, 'errors': len(parsed['failures'])}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('finish')
    p.add_argument('--exit-code', type=int, required=True)
    p.add_argument('--log', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--run-id', default=None)
    args = parser.parse_args(argv)
    print(json.dumps(finish(args.exit_code, args.log, args.out, args.run_id)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
