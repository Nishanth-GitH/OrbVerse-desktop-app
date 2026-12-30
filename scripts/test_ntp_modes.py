#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Offline checks of the new tab page prompt box modes (docs/NTP-PROMPT-BOX.md
"Modes").

  * every Google address the hand-offs use is built in
    orbverse_ntp_handler.cc (src-overlay) from real Google hosts, never a
    domain-substituted one (*.9oo91e.qjz9zk, which ungoogled-chromium blocks),
    and none of the files involved is on a domain_substitution.list;
  * the page never builds a Google address itself;
  * Image mode posts to Lens's upload address, Create image / Canvas fill in
    Gemini's q= (as Chromium's own @gemini shortcut), File mode is AI Mode;
  * every mode string the page reads is registered by the patches and exists
    in orbverse_webui_strings.grdp, with the approved words;
  * ntp/0005 is last in patches/series and declares SearchImageWithLens.
Usage: python3 -m unittest discover -s scripts -p 'test_*.py' -v
"""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OVERLAY = ROOT / 'src-overlay'
HANDLER_REL = ('chrome/browser/ui/webui/new_tab_page_third_party/'
               'orbverse_ntp_handler.cc')
HANDLER = OVERLAY / HANDLER_REL
RES = OVERLAY / 'chrome' / 'browser' / 'resources' / 'new_tab_page_third_party'
PAGE_FILES = [RES / 'orbverse_ntp.ts', RES / 'orbverse_search_box.ts']
GRDP = OVERLAY / 'chrome' / 'app' / 'orbverse_webui_strings.grdp'
NTP = ROOT / 'patches' / 'orbverse' / 'ntp'
PATCH_0005 = NTP / '0005-prompt-box-modes.patch'
SERIES = ROOT / 'patches' / 'series'
DOMSUB_LISTS = [
    ROOT / 'ungoogled-chromium' / 'domain_substitution.list',
    ROOT / 'ungoogled-chromium-windows' / 'domain_substitution.list',
]
GOOGLE_HOSTS = {'www.google.com', 'lens.google.com', 'gemini.google.com'}
# What ungoogled-chromium's domain_regex.list turns google.com into.
SUBSTITUTED = re.compile(r'9oo91e|qjz9zk|9oo91eapis')

# Approved words (mock-ups m_img/m_file/m_create/m_canvas, owner 2026-12-30).
APPROVED = {
    'IDS_ORBVERSE_NTP_MODE_IMAGE': 'Image',
    'IDS_ORBVERSE_NTP_MODE_FILE': 'File',
    'IDS_ORBVERSE_NTP_MODE_CREATE': 'Create image',
    'IDS_ORBVERSE_NTP_MODE_CANVAS': 'Canvas',
    'IDS_ORBVERSE_NTP_PLACEHOLDER_IMAGE': 'Ask about this image…',
    'IDS_ORBVERSE_NTP_PLACEHOLDER_FILE': 'Ask about this file…',
    'IDS_ORBVERSE_NTP_PLACEHOLDER_CREATE': 'Describe the image…',
    'IDS_ORBVERSE_NTP_PLACEHOLDER_CANVAS': 'What should we write or build?',
    'IDS_ORBVERSE_NTP_HINT_IMAGE':
        'Enter opens Google Lens with your image and question',
    'IDS_ORBVERSE_NTP_HINT_FILE':
        'Enter opens Google AI Mode with your question — attach the file '
        'again there (Google has no way to receive it from a link)',
    'IDS_ORBVERSE_NTP_HINT_CREATE': 'Enter opens Gemini with your description',
    'IDS_ORBVERSE_NTP_HINT_CANVAS':
        'Enter opens Gemini Canvas with your request',
}


def added_lines(patch_text):
    return [l[1:] for l in patch_text.splitlines()
            if l.startswith('+') and not l.startswith('+++ ')]


def grdp_messages():
    text = GRDP.read_text(encoding='utf-8')
    out = {}
    for name, body in re.findall(
            r'<message name="(IDS_[A-Z0-9_]+)"[^>]*>(.*?)</message>', text,
            re.S):
        out[name] = ' '.join(body.split())
    return out


def registered_strings():
    """loadTimeData key -> IDS from the ntp patches' added lines."""
    out = {}
    for patch in sorted(NTP.glob('*.patch')):
        for line in added_lines(patch.read_text(encoding='utf-8')):
            m = re.search(r'\{"(orbverse[A-Za-z]+)",\s*(IDS_[A-Z0-9_]+)\}',
                          line)
            if m:
                out[m.group(1)] = m.group(2)
    return out


class NtpModesTest(unittest.TestCase):

    def test_handler_urls_are_real_google_hosts(self):
        text = HANDLER.read_text(encoding='utf-8')
        self.assertIsNone(SUBSTITUTED.search(text))
        urls = re.findall(r'"(https?://[^"]+)"', text)
        self.assertTrue(urls)
        for url in urls:
            host = re.match(r'https://([^/?#]+)', url)
            self.assertIsNotNone(host, url)
            self.assertIn(host.group(1), GOOGLE_HOSTS, url)

    def test_handoff_addresses(self):
        text = HANDLER.read_text(encoding='utf-8')
        consts = dict(re.findall(r'constexpr char (k\w+)\[\] = "([^"]*)";',
                                 text))
        self.assertEqual(consts['kGoogleSearchUrl'],
                         'https://www.google.com/search')
        self.assertEqual(consts['kGoogleLensUrl'], 'https://lens.google.com/')
        self.assertEqual(consts['kGoogleLensUploadUrl'],
                         'https://lens.google.com/v3/upload')
        self.assertEqual(consts['kGeminiAppUrl'],
                         'https://gemini.google.com/app')
        # File mode = AI Mode (udm=50); Gemini gets the prompt in q=.
        self.assertRegex(text, r'"udm",\s*"50"')
        self.assertRegex(text, r'AppendOrReplaceQueryParameter\(\s*url, "q",'
                               r'\s*base::StrCat')
        # Image mode posts multipart with the picture as encoded_image.
        self.assertIn('"encoded_image"', text)
        self.assertIn('params.post_data = network::ResourceRequestBody::'
                      'CreateFromCopyOfBytes', text)

    def test_no_file_on_domain_substitution_list(self):
        rels = {HANDLER_REL} | {
            str(p.relative_to(OVERLAY)) for p in PAGE_FILES}
        for lst in DOMSUB_LISTS:
            if not lst.exists():
                continue
            listed = set(lst.read_text(encoding='utf-8').split())
            self.assertFalse(rels & listed, lst)

    def test_page_builds_no_google_address(self):
        for path in PAGE_FILES:
            text = path.read_text(encoding='utf-8')
            self.assertNotRegex(text, r'https?://[a-z.]*google\.com', path)
            self.assertIsNone(SUBSTITUTED.search(text), path)

    def test_mode_strings_registered_and_approved(self):
        registered = registered_strings()
        messages = grdp_messages()
        used = set()
        for path in PAGE_FILES:
            used |= set(re.findall(r"getStringF?\(\s*'(orbverse[A-Za-z]+)'",
                                   path.read_text(encoding='utf-8')))
        mode_keys = {k for k in used if re.match(
            r'orbverse(Mode(Image|File|Create|Canvas|Close)|Hint|Placeholder|'
            r'RemoveAttachment|LensFallback)', k)}
        self.assertEqual(len(mode_keys), 15)
        for key in mode_keys:
            self.assertIn(key, registered, key)
            self.assertIn(registered[key], messages, key)
        for ids, words in APPROVED.items():
            self.assertEqual(messages.get(ids), words, ids)
        self.assertIn('$1', messages['IDS_ORBVERSE_NTP_MODE_CLOSE'])

    def test_patch_last_and_declares_lens_method(self):
        series = [l.strip() for l in SERIES.read_text().splitlines()
                  if l.strip() and not l.startswith('#')]
        self.assertEqual(series[-1], 'orbverse/ntp/0005-prompt-box-modes.patch')
        added = '\n'.join(added_lines(PATCH_0005.read_text(encoding='utf-8')))
        self.assertIn('SearchImageWithLens(array<uint8> image', added)
        self.assertIn('=> (bool sent);', added)


if __name__ == '__main__':
    unittest.main()
