#!/usr/bin/env python3
# Copyright (c) 2026 The Orbverse Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""List Chrome field-trial features that Orbverse does not get (SPEED-PLAN 4.2).

ungoogled-chromium builds with disable_fieldtrial_testing_config=true and no
variations seed, so a feature Chrome enables through a field trial stays at
its code default in Orbverse. This script reads
testing/variations/fieldtrial_testing_config.json and the BASE_FEATURE()
definitions of a Chromium checkout and prints, for one platform:

  * GAP       studies whose enabled features are still DISABLED_BY_DEFAULT and
              not in patches/orbverse/speed/0001-feature-defaults.patch
  * PRUNE     features in our list that upstream now enables by default
  * MISSING   features in our list that no longer exist (rebase breakage)

Names that match the exclusion patterns (Google services, surveys, storage
migrations; SPEED-PLAN 4.2.3 "Excluded") are listed separately as EXCLUDED.
Nothing is uploaded; the output is plain text or JSON.

The checkout only needs the feature files and the JSON, e.g.:
  git clone --filter=blob:none --no-checkout --depth 1 \
      --branch <version> https://github.com/chromium/chromium.git src
  git -C src sparse-checkout set --no-cone '*features*.cc' '*_features.cc' \
      '*switches*.cc' /testing/variations/fieldtrial_testing_config.json
  git -C src checkout

Usage:
  finch_gap.py --src SRC [--patch PATCH] [--platform windows] [--json OUT]
"""

import argparse
import json
import os
import re
import sys
from pathlib import Path

FEATURE_RE = re.compile(
    r'BASE_FEATURE\(\s*(?:k(\w+)\s*,\s*(?:"(\w+)"\s*,\s*)?|"(\w+)"\s*,\s*)'
    r'(?:base::)?(FEATURE_(?:ENABLED|DISABLED)_BY_DEFAULT|[\w:]+)', re.S)
OUR_RE = re.compile(r'^\+\s*(enable|disable)\(\s*([\w:]+::)?k(\w+)\s*\)', re.M)

EXCLUDE = re.compile(
    r'Glic|Lens|Compose|Ntp|NTP|Realbox|Hats|HaTS|Survey|IPH_|Iph|Aim|Gemini|'
    r'Sync|Signin|SignIn|Account|Gaia|Optimization|Autofill|Wallet|Pay|'
    r'Translate|SafeBrowsing|Enterprise|Shopping|Commerce|'
    r'DiskCacheBackendExperiment|DomStorageSqlite|IdbSqlite|IsolatedProcess|'
    r'PreconnectToSearch|ConfigureQuicHints|WebUI(Reload|BackForward|Home|'
    r'SplitTabs)Button|InitialWebUI|TopChromeWebUI|Actor|Skills|Contextual')


def scan_features(src):
    """Return {name: default} for every BASE_FEATURE in *.cc under src."""
    out = {}
    for root, dirs, files in os.walk(src):
        dirs[:] = [d for d in dirs if d not in ('.git', 'out', 'third_party')
                   or root == str(src) and d == 'third_party']
        for name in files:
            if not name.endswith('.cc'):
                continue
            path = Path(root) / name
            try:
                text = path.read_text(encoding='utf-8', errors='replace')
            except OSError:
                continue
            if 'BASE_FEATURE(' not in text:
                continue
            for m in FEATURE_RE.finditer(text):
                feature = m.group(2) or m.group(3) or m.group(1)
                default = m.group(4)
                state = ('ENABLED' if default.endswith('ENABLED_BY_DEFAULT') else
                         'DISABLED' if default.endswith('DISABLED_BY_DEFAULT') else
                         'COND')
                out.setdefault(feature, (state, path.relative_to(src).as_posix()))
    return out


def our_list(patch):
    if not patch or not Path(patch).exists():
        return {}
    return {m.group(3): m.group(1) for m in OUR_RE.finditer(
        Path(patch).read_text(encoding='utf-8'))}


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--src', type=Path, required=True, help='Chromium checkout')
    parser.add_argument('--patch', type=Path,
                        default=Path(__file__).resolve().parents[2] /
                        'patches/orbverse/speed/0001-feature-defaults.patch')
    parser.add_argument('--platform', default='windows')
    parser.add_argument('--json', type=Path, help='write the result as JSON')
    args = parser.parse_args()

    config = json.loads((args.src / 'testing/variations/fieldtrial_testing_config.json')
                        .read_text(encoding='utf-8'))
    features = scan_features(args.src)
    ours = our_list(args.patch)

    gap, excluded = [], []
    for study, entries in sorted(config.items()):
        for entry in entries:
            if args.platform not in entry.get('platforms', []):
                continue
            for exp in entry.get('experiments', []):
                enabled = exp.get('enable_features', [])
                off = [f for f in enabled
                       if features.get(f, ('?',))[0] != 'ENABLED' and f not in ours]
                if not off:
                    continue
                row = {'study': study, 'group': exp.get('name'),
                       'features': [{'name': f, 'default': features.get(f, ('?', '?'))[0],
                                     'file': features.get(f, ('?', '?'))[1]} for f in off],
                       'disable_features': exp.get('disable_features', []),
                       'params': exp.get('params', {})}
                (excluded if any(EXCLUDE.search(f) for f in off) or EXCLUDE.search(study)
                 else gap).append(row)
                break  # first (default) group of the study only

    prune = sorted(f for f, how in ours.items()
                   if how == 'enable' and features.get(f, ('?',))[0] == 'ENABLED')
    missing = sorted(f for f in ours if f not in features)

    result = {'platform': args.platform, 'gap': gap, 'excluded': excluded,
              'prune': prune, 'missing': missing}
    if args.json:
        args.json.write_text(json.dumps(result, indent=1), encoding='utf-8')
    for row in gap:
        print('GAP      {} [{}]: {}{}'.format(
            row['study'], row['group'],
            ', '.join('{}({})'.format(f['name'], f['file']) for f in row['features']),
            '  params={}'.format(row['params']) if row['params'] else ''))
    for row in excluded:
        print('EXCLUDED {}: {}'.format(row['study'],
                                       ', '.join(f['name'] for f in row['features'])))
    for f in prune:
        print('PRUNE    {} is ENABLED_BY_DEFAULT upstream; drop it from 0001'.format(f))
    for f in missing:
        print('MISSING  {} no longer defined upstream; fix 0001'.format(f))
    print('summary: {} gap studies, {} excluded, {} to prune, {} missing'.format(
        len(gap), len(excluded), len(prune), len(missing)))
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
