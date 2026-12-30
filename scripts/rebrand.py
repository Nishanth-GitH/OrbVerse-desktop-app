#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Rename the product in Chromium's user-visible strings: "Chromium" -> "Orbverse".

Run by scripts/apply_orbverse.py (apply_all) AFTER patches/series and BEFORE
domain substitution, on exactly the files listed in branding/rebrand.json, so
the build cache (scripts/build_cache.py) tracks them like patched files
(orbverse_patchlib.orbverse_touched_files includes them).

What is changed:
  * the text of <message> elements in the listed .grd/.grdp sources. Only
    text outside <ph> placeholders changes (placeholder examples, attribute
    values, names and comments are untouched)
  * the matching <translation> elements of every .xtb file of the group:
    "Chromium" is replaced in the translated text, and the translation id is
    renamed to the id of the new English text. Grit looks translations up by
    a fingerprint of the English text (grit/extern/tclib.py), so changing the
    English text without renaming the id would silently drop the translation.

What is kept (KEEP_AFTER): the Chromium project and its legal attribution
("The Chromium Authors", "the Chromium open source project", "The Chromium
Projects"), ChromiumOS / "Chromium OS" and "Chromium.org" style host names.
Lower-case "chromium" (URLs, file names) is never touched.

"Chrome" (and "Google Chrome") -> "Orbverse" only in the messages a group
lists under "chrome" (a source path -> message names, or "*" for every
message of that file): Chromium's own strings say "Chrome" in places such
as the task manager, infobars, Settings and the address bar's action
suggestions. Names of Google services and products stay ("Chrome Web
Store", "Chrome Apps", "Chrome Root Store", "Chrome Enterprise",
"ChromeOS"...), see CHROME_KEEP. Every listed name must exist in its file.

In the English text of a changed message, "a Orbverse" becomes "an
Orbverse" (translations keep their own grammar).

The replacement is deterministic and the step is idempotent: on an already
rebranded tree it changes nothing.

Usage: scripts/rebrand.py --tree SRC [--check]  (--check: report, write nothing)
"""

import argparse
import hashlib
import html
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'scripts'))
import orbverse_patchlib  # pylint: disable=wrong-import-position
sys.path.pop(0)

CONFIG = orbverse_patchlib.REBRAND_CONFIG

OLD = 'Chromium'
NEW = 'Orbverse'

# "Chromium" followed by one of these (after optional placeholders and
# spaces) names the Chromium project, not the product: keep it.
KEEP_AFTER = re.compile(
    r'(?:\x00|\s)*(?:Authors\b|[Oo]pen[- ]source\b|[Pp]rojects?\b|OS\b|\.org\b|'
    r'[Ee]mbedded [Ff]ramework\b)')
# A word glued to "Chromium" (ChromiumOS, a path or host) is never the
# product name; a hyphenated compound ("Chromium-Menü") is.
# ASCII word characters only: CJK text has no spaces ("安装Chromium").
WORD = re.compile(r'(?<![\w.\-/])Chromium(?![\w/])', re.ASCII)

# "Chrome" as the product in the listed messages: not glued to a word, path
# or host, and not the start of a Google product or service name.
CHROME_KEEP = (r'Web\s?Store|Webstore|Enterprise|Browser Cloud|for Testing|Root|Apps?\b|'
               r'[Ee]xtension|OS\b|Remote Desktop|Sync\b|Labs\b')
CHROME_WORD = re.compile(r'(?<![\w.\-/])(?:Google\s+)?Chrome(?![\w/])(?!\s*(?:' + CHROME_KEEP +
                         r'))', re.ASCII)

# <message ...>body</message>; attribute values may contain '>'.
_ATTRS = r'((?:[^>"\']|"[^"]*"|\'[^\']*\')*)'
MESSAGE = re.compile(r'<message\b' + _ATTRS + r'>(.*?)</message>', re.S)
TRANSLATION = re.compile(r'<translation\b' + _ATTRS + r'>(.*?)</translation>', re.S)
ATTR = re.compile(r'([\w:-]+)\s*=\s*("([^"]*)"|\'([^\']*)\')')
# A grd placeholder (<ph name="X">...</ph>, may hold <ex>), an xtb one
# (<ph name="X"/>), or an XML comment.
PH = re.compile(r'<ph\b' + _ATTRS + r'(?:/>|>.*?</ph>)|<!--.*?-->', re.S)
_WHITESPACE = re.compile(r'(?P<start>\s*)(?P<body>.+?)(?P<end>\s*)\Z', re.S)


class RebrandError(Exception):
    """The tree does not look like the one branding/rebrand.json was made for."""


def attrs(text):
    return {m.group(1): m.group(3) if m.group(3) is not None else m.group(4)
            for m in ATTR.finditer(text)}


# --------------------------------------------------------------------------
# Grit message ids (grit/extern/tclib.py and grit/node/message.py).

def fingerprint(text):
    """grit tclib.FingerPrint: first 64 bits of the MD5, as a signed int."""
    fp = int(hashlib.md5(text.encode('utf-8')).hexdigest()[:16], 16)
    if fp & 0x8000000000000000:
        fp = -((~fp & 0xFFFFFFFFFFFFFFFF) + 1)
    return fp


def message_id(presentable, meaning=''):
    """grit tclib.GenerateMessageId."""
    fp = fingerprint(presentable)
    if meaning:
        fp2 = fingerprint(meaning)
        if fp < 0:
            fp = fp2 + (fp << 1) + 1
        else:
            fp = fp2 + (fp << 1)
    return str(fp & 0x7fffffffffffffff)


def presentable_content(body):
    """The text grit fingerprints for a <message> body: placeholders become
    their upper-case names, entities are decoded, comments dropped, outer
    whitespace and ''' quotes stripped."""
    out = []
    pos = 0
    for m in PH.finditer(body):
        out.append(html.unescape(body[pos:m.start()]))
        if not m.group(0).startswith('<!--'):
            out.append(attrs(m.group(1)).get('name', '').upper())
        pos = m.end()
    out.append(html.unescape(body[pos:]))
    text = ''.join(out).strip()
    if text.startswith("'''"):
        text = text[3:]
    if text.endswith("'''"):
        text = text[:-3]
    m = _WHITESPACE.match(text)
    return m.group('body') if m else text


# --------------------------------------------------------------------------
# Replacement.

def rebrand_text(body):
    """Replace the product name in marked-up text (grd message body or xtb
    translation), outside placeholders and comments. Returns (text, count)."""
    pieces = []  # (is_markup, text)
    pos = 0
    for m in PH.finditer(body):
        pieces.append((False, body[pos:m.start()]))
        pieces.append((True, m.group(0)))
        pos = m.end()
    pieces.append((False, body[pos:]))
    # One string where every placeholder is a single \x00, so KEEP_AFTER can
    # look past a placeholder ("<a>Chromium</a> open source project").
    flat = ''.join('\x00' if markup else text for markup, text in pieces)
    # Text right after a BEGIN_LINK_CHROMIUM-style placeholder is the link
    # to the Chromium project, in every language: keep it.
    project_links = set()
    flat_pos = 0
    for markup, text in pieces:
        if markup:
            flat_pos += 1
            name = attrs(text[3:]).get('name', '') if text.startswith('<ph') else ''
            if name.upper().startswith('BEGIN') and 'CHROMIUM' in name.upper():
                project_links.add(flat_pos)
        else:
            flat_pos += len(text)
    hits = {m.start() for m in WORD.finditer(flat)
            if not KEEP_AFTER.match(flat, m.end())
            and m.start() - (len(flat[:m.start()]) - len(flat[:m.start()].rstrip()))
            not in project_links}
    if not hits:
        return body, 0
    out = []
    flat_pos = 0
    for markup, text in pieces:
        if markup:
            out.append(text)
            flat_pos += 1
            continue
        i = 0
        while i < len(text):
            if flat_pos + i in hits:
                out.append(NEW)
                i += len(OLD)
            else:
                out.append(text[i])
                i += 1
        flat_pos += len(text)
    return ''.join(out), len(hits)


def rebrand_chrome_text(body):
    """Replace "Chrome"/"Google Chrome" (CHROME_WORD) outside placeholders
    and comments. Returns (text, count)."""
    out, count, pos = [], 0, 0

    def plain(text):
        nonlocal count
        new, n = CHROME_WORD.subn(NEW, text)
        count += n
        return new
    for m in PH.finditer(body):
        out.append(plain(body[pos:m.start()]))
        out.append(m.group(0))
        pos = m.end()
    out.append(plain(body[pos:]))
    return ''.join(out), count


ARTICLE = re.compile(r'(?<!\w)([Aa]) (?=Orbverse\b)')


def fix_articles(body):
    """English only (the .grd text, never a translation): "a Orbverse" ->
    "an Orbverse", outside placeholders and comments."""
    out, pos = [], 0
    for m in PH.finditer(body):
        out.append(ARTICLE.sub(r'\1n ', body[pos:m.start()]))
        out.append(m.group(0))
        pos = m.end()
    out.append(ARTICLE.sub(r'\1n ', body[pos:]))
    return ''.join(out)


def rebrand_source(text, chrome=None, chrome_ids=None):
    """Rebrand every <message> of a .grd/.grdp. Returns (new_text, id_map,
    stats). id_map: old translation id -> new id, for translateable messages
    whose text changed. chrome: message names (a set, or "*" for all) where
    "Chrome" is replaced too; the old ids of those messages are added to
    chrome_ids (a set) so their translations get the same treatment.
    stats['chrome_names']: the listed names found in the file."""
    id_map = {}
    stats = {'messages': 0, 'replacements': 0, 'chrome_names': set()}
    chrome = chrome or ()

    def repl(m):
        head, body = m.group(1), m.group(2)
        a = attrs(head)
        new_body, count = rebrand_text(body)
        in_chrome = chrome == '*' or a.get('name') in chrome
        if in_chrome:
            stats['chrome_names'].add(a.get('name'))
            new_body, extra = rebrand_chrome_text(new_body)
            count += extra
        if not count:
            return m.group(0)
        new_body = fix_articles(new_body)
        stats['messages'] += 1
        stats['replacements'] += count
        if a.get('translateable', 'true') != 'false':
            meaning = a.get('meaning', '')
            old_id = message_id(presentable_content(body), meaning)
            new_id = message_id(presentable_content(new_body), meaning)
            id_map[old_id] = new_id
            if in_chrome and chrome_ids is not None:
                chrome_ids.add(old_id)
        return '<message' + head + '>' + new_body + '</message>'

    return MESSAGE.sub(repl, text), id_map, stats


def rebrand_xtb(text, id_map, chrome_ids=()):
    """Rename the ids of the translations in id_map and rebrand their text
    ("Chrome" too for the ids in chrome_ids). A translation whose new id is
    already in the file is dropped (that English text is already
    translated). Returns (new_text, stats)."""
    present = {attrs(m.group(1)).get('id') for m in TRANSLATION.finditer(text)}
    stats = {'renamed': 0, 'replacements': 0, 'dropped': 0}

    def repl(m):
        head, body = m.group(1), m.group(2)
        old_id = attrs(head).get('id')
        if old_id not in id_map:
            return m.group(0)
        new_id = id_map[old_id]
        if new_id != old_id and new_id in present:
            stats['dropped'] += 1
            return ''
        new_body, count = rebrand_text(body)
        if old_id in chrome_ids:
            new_body, extra = rebrand_chrome_text(new_body)
            count += extra
        stats['renamed'] += 1
        stats['replacements'] += count
        head = head.replace('"{}"'.format(old_id), '"{}"'.format(new_id), 1)
        return '<translation' + head + '>' + new_body + '</translation>'

    new = TRANSLATION.sub(repl, text)
    if stats['dropped']:
        # A dropped translation leaves an empty line behind.
        new = re.sub(r'\n[ \t]*(?=\r?\n)', '', new)
    return new, stats


# --------------------------------------------------------------------------
# Config and tree.

def load_config(root=ROOT):
    return json.loads((Path(root) / CONFIG).read_text(encoding='utf-8'))


def xtb_paths(group):
    """Tree-relative paths of every .xtb of a group."""
    return ['{}{}.xtb'.format(group['xtb_prefix'], lang) for lang in group['langs']]


def target_files(root=ROOT):
    """Every tree-relative path the rebrand step may write, sorted (the same
    list the build cache tracks)."""
    return orbverse_patchlib.rebrand_files(root)


GRD_XTB = re.compile(r'<file\s+path="([^"]+\.xtb)"\s+lang="([^"]+)"')


def _norm(path):
    parts = []
    for part in path.split('/'):
        if part == '..':
            parts.pop()
        elif part not in ('', '.'):
            parts.append(part)
    return '/'.join(parts)


def grd_langs(grd_text, grd_rel, xtb_prefix):
    """The .xtb file suffixes ("de", "iw" for lang="he") of the files a .grd's
    <translations> list, checked against the group's xtb_prefix (paths in
    the .grd are relative to it)."""
    langs = []
    base = grd_rel.rsplit('/', 1)[0]
    for path, _lang in GRD_XTB.findall(grd_text):
        full = _norm(base + '/' + path)
        if not full.startswith(xtb_prefix):
            raise RebrandError('{}: {} does not start with {}'.format(grd_rel, full, xtb_prefix))
        langs.append(full[len(xtb_prefix):-len('.xtb')])
    return langs


def _read(path):
    # newline='' keeps CRLF files byte-identical apart from the replacements.
    with open(path, encoding='utf-8', newline='') as f:
        return f.read()


def _write(path, text):
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def rebrand_tree(tree, root=ROOT, write=True, log=print, only_langs=None):
    """Rebrand the tree. Returns totals (plus 'groups': per-group counts).
    Raises RebrandError if a listed file is missing or a .grd's translation
    list no longer matches the config. only_langs: rewrite only the .xtb
    files of these languages (scripts/check_patches.py samples a few)."""
    tree = Path(tree)
    totals = {'messages': 0, 'replacements': 0, 'xtb_files': 0, 'translations': 0,
              'xtb_replacements': 0, 'untranslated': 0, 'files_changed': 0, 'groups': {}}
    for group in load_config(root)['groups']:
        xtbs = ['{}{}.xtb'.format(group['xtb_prefix'], lang) for lang in group['langs']
                if only_langs is None or lang in only_langs]
        missing = [rel for rel in [group['grd']] + group['sources'] + xtbs
                   if not (tree / rel).is_file()]
        if missing:
            raise RebrandError('missing in the tree: {}'.format(missing[:10]))
        langs = grd_langs(_read(tree / group['grd']), group['grd'], group['xtb_prefix'])
        if sorted(langs) != sorted(group['langs']):
            raise RebrandError(
                '{}: translations changed upstream (added {}, removed {}); update {}'.format(
                    group['grd'], sorted(set(langs) - set(group['langs'])),
                    sorted(set(group['langs']) - set(langs)), CONFIG))
        chrome = group.get('chrome', {})
        stray = sorted(set(chrome) - set(group['sources']))
        if stray:
            raise RebrandError('{}: "chrome" lists files that are not sources: {}'.format(
                group['name'], stray))
        id_map, chrome_ids = {}, set()
        msgs = 0
        for rel in group['sources']:
            old = _read(tree / rel)
            names = chrome.get(rel)
            new, ids, stats = rebrand_source(
                old, names if names == '*' else set(names or ()), chrome_ids)
            if names and names != '*':
                missing_names = sorted(set(names) - stats['chrome_names'])
                if missing_names:
                    raise RebrandError('{}: no message {} (renamed upstream? update {})'.format(
                        rel, missing_names[:5], CONFIG))
            id_map.update(ids)
            msgs += stats['messages']
            totals['replacements'] += stats['replacements']
            if new != old:
                totals['files_changed'] += 1
                if write:
                    _write(tree / rel, new)
        totals['messages'] += msgs
        seen = set()
        for rel in xtbs:
            old = _read(tree / rel)
            new, stats = rebrand_xtb(old, id_map, chrome_ids)
            seen.update(attrs(m.group(1)).get('id') for m in TRANSLATION.finditer(old))
            totals['xtb_files'] += 1
            totals['translations'] += stats['renamed']
            totals['xtb_replacements'] += stats['replacements']
            if new != old:
                totals['files_changed'] += 1
                if write:
                    _write(tree / rel, new)
        # Translateable messages no locale translates: new strings, or
        # strings an earlier Orbverse patch already reworded.
        untranslated = [old for old in id_map if old not in seen]
        totals['untranslated'] += len(untranslated)
        totals['groups'][group['name']] = {
            'messages': msgs, 'ids': len(id_map), 'untranslated': len(untranslated)}
        log('[orbverse] rebrand {}: {} messages, {} translated ids, {} untranslated, '
            '{} xtb files'.format(group['name'], msgs, len(id_map) - len(untranslated),
                                  len(untranslated), len(xtbs)))
    return totals


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--tree', type=Path, required=True, help='Chromium source root')
    parser.add_argument('--check', action='store_true', help='report only, write nothing')
    args = parser.parse_args()
    try:
        totals = rebrand_tree(args.tree, write=not args.check)
    except RebrandError as exc:
        raise SystemExit('[orbverse] rebrand: {}'.format(exc))
    print('[orbverse] rebrand: {}'.format(json.dumps(totals, sort_keys=True)))


if __name__ == '__main__':
    sys.exit(main())
