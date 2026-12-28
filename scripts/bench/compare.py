#!/usr/bin/env python3
# Copyright (c) 2026 The Orbverse Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Compare benchmark results and apply the regression gates (SPEED-PLAN 9.4-9.5).

Used by .github/workflows/bench-x64.yml. Reads run.py JSON files, computes per
(suite, metric, browser) the median and a 95 % bootstrap confidence interval
of the median, and compares a candidate browser with a baseline:

  metric                      higher is   fail if                   warn if
  speedometer score           better      < 97 % and CIs disjoint   < 99 %
  jetstream score             better      < 97 % and CIs disjoint   < 99 %
  startup (histogram means)   worse       > 110 % and CIs disjoint  > 105 %
  memory uss_bytes            worse       > 107 % and CIs disjoint  > 103 %

A difference is only claimed when the intervals do not overlap. Writes a
Markdown report; with --gate, exits 1 on any failure.

Usage:
  compare.py results.json [more.json] --candidate orbverse --baseline ungoogled \
      [--gate] [--report report.md]
"""

import argparse
import json
import random
import statistics
import sys
from collections import defaultdict
from pathlib import Path

# metric -> (higher_is_better, fail_ratio, warn_ratio)
GATES = {
    ('speedometer', 'score'): (True, 0.97, 0.99),
    ('jetstream', 'score'): (True, 0.97, 0.99),
    ('startup', 'Startup.FirstWebContents.NonEmptyPaint3'): (False, 1.10, 1.05),
    ('startup', 'Startup.BrowserWindow.FirstPaint'): (False, 1.10, 1.05),
    ('memory', 'uss_bytes'): (False, 1.07, 1.03),
}


def bootstrap_ci(values, rounds=2000, seed=1):
    if len(values) < 2:
        return (values[0], values[0]) if values else (None, None)
    rng = random.Random(seed)
    medians = sorted(statistics.median(rng.choices(values, k=len(values)))
                     for _ in range(rounds))
    return medians[int(0.025 * rounds)], medians[int(0.975 * rounds) - 1]


def collect(paths):
    data = defaultdict(list)
    envs = []
    for path in paths:
        result = json.loads(Path(path).read_text(encoding='utf-8'))
        envs.append(result.get('env', {}))
        for s in result.get('samples', []):
            if 'error' in s:
                continue
            for key, value in s.items():
                if key in ('suite', 'browser', 'round', 'tabs') or not isinstance(value, (int, float)):
                    continue
                data[(s['suite'], key, s['browser'])].append(float(value))
    return data, envs


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('results', nargs='+', type=Path)
    parser.add_argument('--candidate', required=True)
    parser.add_argument('--baseline', required=True)
    parser.add_argument('--gate', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()

    data, envs = collect(args.results)
    lines = ['# Benchmark report: {} vs {}'.format(args.candidate, args.baseline), '',
             'Environment: `{}`'.format(json.dumps(envs[0] if envs else {})[:400]), '',
             '| Suite | Metric | Browser | n | Median | 95 % CI |',
             '|---|---|---|---|---|---|']
    for (suite, metric, browser), values in sorted(data.items()):
        lo, hi = bootstrap_ci(values)
        lines.append('| {} | {} | {} | {} | {:.2f} | {:.2f}-{:.2f} |'.format(
            suite, metric, browser, len(values), statistics.median(values), lo, hi))

    lines += ['', '| Gate | Ratio | CIs overlap | Verdict |', '|---|---|---|---|']
    failures = 0
    for (suite, metric), (higher_better, fail_ratio, warn_ratio) in GATES.items():
        cand = data.get((suite, metric, args.candidate))
        base = data.get((suite, metric, args.baseline))
        if not cand or not base:
            continue
        ratio = statistics.median(cand) / statistics.median(base)
        (clo, chi), (blo, bhi) = bootstrap_ci(cand), bootstrap_ci(base)
        overlap = not (chi < blo or bhi < clo)
        worse_fail = ratio < fail_ratio if higher_better else ratio > fail_ratio
        worse_warn = ratio < warn_ratio if higher_better else ratio > warn_ratio
        verdict = 'FAIL' if worse_fail and not overlap else 'warn' if worse_warn else 'ok'
        failures += verdict == 'FAIL'
        lines.append('| {} {} | {:.3f} | {} | {} |'.format(
            suite, metric, ratio, 'yes' if overlap else 'no', verdict))

    report = '\n'.join(lines) + '\n'
    print(report)
    if args.report:
        args.report.write_text(report, encoding='utf-8')
    return 1 if args.gate and failures else 0


if __name__ == '__main__':
    sys.exit(main())
