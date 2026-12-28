#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline tests of Orbverse's default search engine (docs/SEARCH.md).

Guards the Google engine Orbverse puts back on top of ungoogled-chromium's
"No Search" entry:
  * its google.com URLs live only in prepopulated_engines.json, which must
    never appear in a domain_substitution.list (they would be rewritten to
    *.qjz9zk and blocked);
  * search/0001 applies on ungoogled's nosearch patch (rebuilt offline from
    that patch's own hunk) and nothing skips that patch;
  * the entry stays privacy-trimmed (no RLZ / field-trial / session / page
    URL / API-key parameters, no {google:baseURL});
  * the engine list, AI Mode off, suggestions on, Clean results (udm=14) and
    the private-window colour scheme patch stay wired.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import base64
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SEARCH = ROOT / 'patches' / 'orbverse' / 'search'
UC = ROOT / 'ungoogled-chromium'
NOSEARCH_REL = 'patches/core/ungoogled-chromium/replace-google-search-engine-with-nosearch.patch'
NOSEARCH = UC / NOSEARCH_REL
JSON_REL = 'third_party/search_engines_data/resources/definitions/prepopulated_engines.json'
GRDP = ROOT / 'src-overlay' / 'chrome' / 'app' / 'orbverse_search_strings.grdp'
DOMSUB_LISTS = [
    ROOT / 'ungoogled-chromium' / 'domain_substitution.list',
    ROOT / 'ungoogled-chromium-windows' / 'domain_substitution.list',
]
SERIES_ORDER = [
    '0001-google-engine.patch',
    '0002-same-engines-everywhere.patch',
    '0003-ai-mode-off.patch',
    '0004-suggestions-on.patch',
    '0005-google-params-clean-results.patch',
    '0006-settings-search-rows.patch',
    '0007-private-window-color-scheme.patch',
]
CLEAN_PREF = 'orbverse.search.google_clean_results'
# Google parameters that identify the user, the install, the session or the
# current page, or carry experiment state: never in the Orbverse entry.
FORBIDDEN = [
    '{google:baseURL}', '{google:baseSuggestURL}', '{google:baseSearchByImageURL}',
    '{google:RLZ}', '{google:searchFieldtrialParameter}', '{google:searchClient}',
    '{google:sourceId}', '{google:assistedQueryStats}', '{google:sessionToken}',
    '{google:currentPageUrl}', '{google:pageClassification}',
    '{google:suggestAPIKeyParameter}', '{google:suggestRid}',
    '{google:contextualSearchVersion}', '{google:contextualSearchContextData}',
    'new_tab_url', 'contextual_search_url',
]


def added_lines(patch_text, path=None):
    """'+' lines of a unified diff, optionally only for one file."""
    out, current = [], None
    for line in patch_text.splitlines():
        if line.startswith('+++ '):
            current = re.sub(r'^b/', '', line[4:].split('\t')[0].strip())
            continue
        if line.startswith('+') and (path is None or current == path):
            out.append(line[1:])
    return out


def patched_files(patch_text):
    return [re.sub(r'^b/', '', l[4:].split('\t')[0].strip())
            for l in patch_text.splitlines() if l.startswith('+++ ')]


def google_entry(patch_text):
    """The Google entry's JSON fields from search/0001's added lines."""
    body = '\n'.join(added_lines(patch_text, JSON_REL)).rstrip().rstrip(',')
    return json.loads('{' + body + '}')


def read(name):
    return (SEARCH / name).read_text(encoding='utf-8')


class SeriesTest(unittest.TestCase):

    def test_patches_listed_in_order(self):
        series = (ROOT / 'patches' / 'series').read_text(encoding='utf-8').splitlines()
        listed = [l.strip() for l in series if l.strip().startswith('orbverse/search/')]
        self.assertEqual(listed, ['orbverse/search/' + n for n in SERIES_ORDER])
        for n in SERIES_ORDER:
            self.assertTrue((SEARCH / n).is_file(), n)

    def test_nosearch_patch_applied_not_skipped(self):
        # search/0001's context is the "No Search" entry: the patch must stay
        # in ungoogled's series and must not be skipped.
        if not NOSEARCH.exists():
            self.skipTest('ungoogled-chromium submodule not checked out')
        series = (UC / 'patches' / 'series').read_text(encoding='utf-8').split()
        self.assertIn(NOSEARCH_REL[len('patches/'):], series)
        skip = (ROOT / 'patches' / 'skip-upstream.txt').read_text(encoding='utf-8')
        self.assertNotIn('replace-google-search-engine-with-nosearch', skip)


class DomainSubstitutionTest(unittest.TestCase):

    def test_json_not_on_domain_substitution_lists(self):
        for lst in DOMSUB_LISTS:
            if not lst.exists():
                continue
            listed = set(lst.read_text(encoding='utf-8').split())
            self.assertNotIn(JSON_REL, listed, lst)

    def test_domain_regex_would_rewrite_google(self):
        # Proves why the file must stay unlisted: the regexes do match.
        regex_list = UC / 'domain_regex.list'
        if not regex_list.exists():
            self.skipTest('ungoogled-chromium submodule not checked out')
        url = google_entry(read('0001-google-engine.patch'))['search_url']
        rewritten = url
        for line in regex_list.read_text(encoding='utf-8').splitlines():
            if line.strip():
                pattern, repl = line.split('#', 1)
                rewritten = re.sub(pattern, repl, rewritten)
        self.assertNotEqual(rewritten, url)
        self.assertIn('qjz9zk', rewritten)

    def test_google_domains_only_in_json(self):
        # Every other file the search patches touch, and the overlay strings,
        # must add no domain the regexes rewrite (several are on the lists).
        for name in SERIES_ORDER:
            text = read(name)
            for path in patched_files(text):
                if path == JSON_REL:
                    continue
                for line in added_lines(text, path):
                    self.assertNotRegex(line, r'google\.com|gstatic\.com|googleapis\.com',
                                        '{} {}'.format(name, path))
        self.assertNotRegex(GRDP.read_text(encoding='utf-8'), r'\.com\b')

    def test_only_0001_touches_json(self):
        for name in SERIES_ORDER[1:]:
            self.assertNotIn(JSON_REL, patched_files(read(name)), name)


class GoogleEntryTest(unittest.TestCase):

    def setUp(self):
        self.entry = google_entry(read('0001-google-engine.patch'))

    def test_identity(self):
        self.assertEqual(self.entry['name'], 'Google')
        self.assertEqual(self.entry['keyword'], 'google.com')

    def test_literal_https_google_urls(self):
        e = self.entry
        self.assertTrue(e['search_url'].startswith(
            'https://www.google.com/search?q={searchTerms}&'))
        self.assertIn('{orbverse:googleParams}', e['search_url'])
        self.assertEqual(e['suggest_url'],
                         'https://www.google.com/complete/search?client=chrome&q={searchTerms}')
        for url in [e['favicon_url'], e['image_url']] + e['alternate_urls']:
            self.assertTrue(url.startswith('https://www.google.com/'), url)
        self.assertIn('udm', e['search_intent_params'])

    def test_privacy_trims(self):
        text = '\n'.join(added_lines(read('0001-google-engine.patch'), JSON_REL))
        for token in FORBIDDEN:
            self.assertNotIn(token, text)

    def test_applies_on_nosearch(self):
        # Rebuild the nosearch patch's view of the file from its own hunk,
        # apply it, then search/0001 (exactly as the build does).
        if not NOSEARCH.exists():
            self.skipTest('ungoogled-chromium submodule not checked out')
        if shutil.which('patch') is None:
            self.skipTest('GNU patch not installed')
        nosearch = NOSEARCH.read_text(encoding='utf-8')
        header, hunk = nosearch.split('\n@@', 1)
        start = int(re.match(r' -(\d+),', hunk).group(1))
        old = [l[1:] for l in hunk.split('\n', 1)[1].splitlines() if l[:1] in (' ', '-')]
        lines = ['// line {}'.format(i) for i in range(1, start)] + old + ['      "id": 1', '    }']
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp) / JSON_REL
            target.parent.mkdir(parents=True)
            target.write_text('\n'.join(lines) + '\n', encoding='utf-8')
            for patch_text in (nosearch, read('0001-google-engine.patch')):
                res = subprocess.run(['patch', '-p1', '--forward', '-s', '-d', tmp],
                                     input=patch_text, text=True, capture_output=True)
                self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
            result = target.read_text(encoding='utf-8')
        self.assertIn('"name": "Google"', result)
        self.assertNotIn('nosearch', result)
        self.assertIn('"type": "SEARCH_ENGINE_GOOGLE"', result)


class EnginesTest(unittest.TestCase):

    def test_engine_list_google_first(self):
        text = '\n'.join(added_lines(read('0002-same-engines-everywhere.patch')))
        self.assertIn('&TemplateURLPrepopulateData::google}', text)
        types = re.findall(r'SEARCH_ENGINE_[A-Z]+', text.split('kOrbverseEngineTypes[]', 1)[1]
                           .split('};', 1)[0])
        self.assertEqual(types, ['SEARCH_ENGINE_BING', 'SEARCH_ENGINE_DUCKDUCKGO',
                                 'SEARCH_ENGINE_BRAVE', 'SEARCH_ENGINE_ECOSIA',
                                 'SEARCH_ENGINE_PERPLEXITY'])
        self.assertIn('engines = GetOrbverseEngines();', text)

    def test_choice_screen_not_forced(self):
        for name in SERIES_ORDER:
            self.assertNotIn('force-search-engine-choice-screen', read(name))
            self.assertNotIn('CHOICE_SCREEN_IN_CHROME', '\n'.join(added_lines(read(name))))


class BehaviourTest(unittest.TestCase):

    def test_ai_mode_off(self):
        added = added_lines(read('0003-ai-mode-off.patch'))
        self.assertIn('BASE_FEATURE(kAimEnabled, base::FEATURE_DISABLED_BY_DEFAULT);', added)

    def test_suggestions_on(self):
        text = read('0004-suggestions-on.patch')
        self.assertIn('prefs::kSearchSuggestEnabled', text)
        self.assertIn('+      true,', text)
        self.assertIn('-      false,', text)

    def test_clean_results(self):
        text = read('0005-google-params-clean-results.patch')
        added = '\n'.join(added_lines(text))
        self.assertIn('"{}"'.format(CLEAN_PREF), added)
        self.assertIn('RegisterBooleanPref(prefs::kOrbverseGoogleCleanResults, false)', added)
        self.assertIn('parameter == "orbverse:googleParams"', added)
        self.assertIn('HandleReplacement("udm", "14"', added)
        # Never overrides a Google mode the caller asked for (AI Mode udm=50).
        self.assertIn('additional_query_params.find("udm=")', added)
        self.assertNotIn('"udm", "50"', added)
        self.assertIn('std::make_unique<UIThreadSearchTermsData>(profile->GetPrefs())', added)

    def test_settings_rows(self):
        text = read('0006-settings-search-rows.patch')
        added = '\n'.join(added_lines(text))
        self.assertIn('pref-key="{}"'.format(CLEAN_PREF), added)
        self.assertIn('pref-key="search.suggest_enabled"', added)
        self.assertIn('(*s_allowlist)[::prefs::kOrbverseGoogleCleanResults]', added)
        self.assertIn('<part file="orbverse_search_strings.grdp" />', added)
        grdp = GRDP.read_text(encoding='utf-8')
        for ids in re.findall(r'IDS_ORBVERSE_SETTINGS_[A-Z_]+', added):
            self.assertIn('name="{}"'.format(ids), grdp)
        self.assertIn('Clean results (Web view)', grdp)

    def test_private_window_color_scheme(self):
        added = '\n'.join(added_lines(read('0007-private-window-color-scheme.patch')))
        self.assertIn('GetBrowserColorScheme()', added)
        self.assertIn('BrowserColorScheme::kDark', added)
        # Passthrough only: nothing injected into pages.
        for token in ('InsertCSS', 'ExecuteJavaScript', 'user_script'):
            self.assertNotIn(token, added)


class SubrepoFetchTest(unittest.TestCase):
    """check_patches.py fetches prepopulated_engines.json from its DEPS repo."""

    DEPS = ("  'src/third_party/search_engines_data/resources':\n"
            "    Var('chromium_git') + '/external/search_engines_data.git' + '@' + "
            "'54e52a25f58421c226805a39507a42e2ff364b28',\n")
    GITILES_URL = ('https://chromium.googlesource.com/external/search_engines_data.git/+/'
                   '54e52a25f58421c226805a39507a42e2ff364b28/definitions/'
                   'prepopulated_engines.json?format=TEXT')

    def fetcher(self, subrepo_dir=None):
        """RawFetcher whose network answers only DEPS (mirror) and gitiles."""
        sys.path.insert(0, str(ROOT / 'scripts'))
        try:
            import check_patches  # pylint: disable=import-outside-toplevel
        finally:
            sys.path.pop(0)
        f = check_patches.RawFetcher('159.0.8154.112', subrepo_dir)
        f.urls = []
        responses = {
            check_patches.RAW.format(version='159.0.8154.112', path='DEPS'):
                self.DEPS.encode(),
            self.GITILES_URL: base64.b64encode(b'{}'),
        }

        def get_url(url, method='GET'):  # pylint: disable=unused-argument
            f.urls.append(url)
            return responses.get(url)
        f._get_url = get_url  # pylint: disable=protected-access
        return f

    def test_gitiles_fallback(self):
        f = self.fetcher()
        self.assertEqual(f._get(JSON_REL), b'{}')  # pylint: disable=protected-access
        self.assertIn(self.GITILES_URL, f.urls)

    def test_subrepo_dir(self):
        with tempfile.TemporaryDirectory() as tmp:
            local = Path(tmp) / JSON_REL
            local.parent.mkdir(parents=True)
            local.write_bytes(b'local')
            f = self.fetcher(tmp)
            self.assertEqual(f._get(JSON_REL), b'local')  # pylint: disable=protected-access
            self.assertNotIn(self.GITILES_URL, f.urls)

    def test_mirror_file_not_redirected(self):
        f = self.fetcher()
        self.assertIsNone(f._get('components/no/such/file.cc'))  # pylint: disable=protected-access
        self.assertFalse(any('googlesource' in u for u in f.urls))


if __name__ == '__main__':
    unittest.main()
