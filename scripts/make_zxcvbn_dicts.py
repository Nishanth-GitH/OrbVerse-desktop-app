#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Build the zxcvbn dictionaries that Orbverse bundles (security/0023).

Chromium's password strength checks (zxcvbn-cpp: weak-password warning on
save, Password Checkup's "weak passwords") get their word lists from Google's
component updater, which ungoogled-chromium never contacts. Without them
zxcvbn only sees patterns, so "password1" or "jennifer" look strong. Orbverse
ships a small set of the lists in browser_resources.pak instead.

Input: the `data/` directory of https://github.com/rianhunter/zxcvbn-cpp at
the revision Chromium documents in third_party/zxcvbn-cpp/README.chromium
(cf092c952cd2325ce390b2691231a8f1cb195d59), MIT licence (LICENSE.txt there).
Only these lists are used (the Wikipedia and Wiktionary TV/film lists are left
out because their source texts are CC BY-SA):

    passwords.txt      first 30000 tokens (as upstream zxcvbn)
    surnames.txt       first 10000 tokens (US Census)
    male_names.txt     all (US Census)
    female_names.txt   all (US Census)

The filtering follows zxcvbn's data-scripts/build_frequency_lists.py: a token
stays only in the list where it has the lowest rank, short tokens that are
rarer than 10**len are dropped, tokens with a comma or double quote are
dropped. Orbverse also drops non-ASCII tokens (zxcvbn-cpp's RankedDicts uses
bytes >= 0x80 as markers).

Output format (read by passwords/zxcvbn_dictionaries.cc): one token per line,
lists separated by one empty line, in the order above.

Usage: scripts/make_zxcvbn_dicts.py DATA_DIR [--out PATH]
"""

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_OUT = (ROOT / 'src-overlay/chrome/browser/orbverse/security/passwords/'
               'resources/zxcvbn_dicts.txt')

# (name, cutoff or None), in output order.
DICTIONARIES = (
    ('passwords', 30000),
    ('surnames', 10000),
    ('male_names', None),
    ('female_names', None),
)


def read_list(path):
    """Token -> rank (1-based, by line) for a zxcvbn frequency list."""
    ranks = {}
    rank = 0
    for line in path.read_text(encoding='utf-8').splitlines():
        parts = line.split()
        if not parts:
            continue
        rank += 1
        ranks.setdefault(parts[0], rank)
    return ranks


def keep_token(token, rank):
    if rank >= 10 ** len(token):  # rare and short
        return False
    if ',' in token or '"' in token:
        return False
    return token.isascii() and token.isprintable() and token == token.strip()


def build(freq_lists):
    """freq_lists: {name: {token: rank}} -> [(name, [tokens by rank])]."""
    best = {}  # token -> (rank, name)
    for name, _ in DICTIONARIES:
        for token, rank in freq_lists[name].items():
            if token not in best or rank < best[token][0]:
                best[token] = (rank, name)
    result = []
    for name, cutoff in DICTIONARIES:
        pairs = sorted(((rank, token)
                        for token, rank in freq_lists[name].items()
                        if best[token][1] == name and keep_token(token, rank)))
        tokens = [token for _, token in pairs]
        if cutoff:
            tokens = tokens[:cutoff]
        result.append((name, tokens))
    return result


def serialise(lists):
    return '\n\n'.join('\n'.join(tokens) for _, tokens in lists) + '\n'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('data_dir', type=Path)
    parser.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = parser.parse_args(argv)
    freq_lists = {name: read_list(args.data_dir / f'{name}.txt')
                  for name, _ in DICTIONARIES}
    lists = build(freq_lists)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(serialise(lists), encoding='ascii', newline='\n')
    for name, tokens in lists:
        print(f'{name}: {len(tokens)} tokens')
    print(f'wrote {args.out}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
