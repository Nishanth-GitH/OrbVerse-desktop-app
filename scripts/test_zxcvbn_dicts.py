#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Tests for make_zxcvbn_dicts.py and the committed dictionary file."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_zxcvbn_dicts as mk  # pylint: disable=wrong-import-position
sys.path.pop(0)


class BuildTest(unittest.TestCase):

    def test_token_kept_in_lowest_rank_list_only(self):
        lists = mk.build({
            'passwords': {'password': 2, 'jennifer': 40},
            'surnames': {'smith': 1},
            'male_names': {'michael': 1},
            'female_names': {'jennifer': 3, 'mary': 1},
        })
        by_name = dict(lists)
        self.assertEqual(by_name['passwords'], ['password'])
        self.assertEqual(by_name['female_names'], ['mary', 'jennifer'])

    def test_rare_short_comma_and_non_ascii_tokens_dropped(self):
        lists = mk.build({
            'passwords': {'ab': 150, 'a,b': 3, 'caf\u00e9': 4, 'ok': 5},
            'surnames': {}, 'male_names': {}, 'female_names': {},
        })
        self.assertEqual(dict(lists)['passwords'], ['ok'])

    def test_cutoff(self):
        words = {f'word{i:05d}': i + 1 for i in range(30005)}
        lists = mk.build({'passwords': words, 'surnames': {},
                          'male_names': {}, 'female_names': {}})
        self.assertEqual(len(dict(lists)['passwords']), 30000)

    def test_serialise_separates_lists_with_empty_line(self):
        text = mk.serialise([('a', ['x', 'y']), ('b', ['z'])])
        self.assertEqual(text, 'x\ny\n\nz\n')


class CommittedFileTest(unittest.TestCase):

    def test_committed_file_is_valid(self):
        text = mk.DEFAULT_OUT.read_text(encoding='ascii')
        self.assertTrue(text.endswith('\n'))
        lists = text[:-1].split('\n\n')
        self.assertEqual(len(lists), len(mk.DICTIONARIES))
        seen = set()
        for (name, cutoff), block in zip(mk.DICTIONARIES, lists):
            tokens = block.split('\n')
            self.assertTrue(tokens, name)
            if cutoff:
                self.assertLessEqual(len(tokens), cutoff)
            # RankedDicts stores ranks in 15 bits and uses bytes >= 0x80 as
            # markers.
            self.assertLess(len(tokens), 1 << 15)
            for token in tokens:
                self.assertTrue(token and token.isascii() and ' ' not in token,
                                repr(token))
                self.assertNotIn(token, seen)
                seen.add(token)
        self.assertIn('password', seen)


if __name__ == '__main__':
    unittest.main()
