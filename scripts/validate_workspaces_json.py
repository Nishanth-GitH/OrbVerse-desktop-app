#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Python mirror of the Orbverse workspaces import validator.

docs/WORKSPACES-PROFILES-PLAN.md 9.3 and 16.2. The browser validates an
exported workspaces file in C++ (ParseImport() and Normalize() in
src-overlay/chrome/browser/orbverse/workspaces/workspace_json.cc and
workspace.cc). That code can only be built in CI, so this script keeps the
spec, the C++ rules and the JSON fixtures in scripts/testdata/workspaces/
consistent on every PR without a Chromium build:

  * validate_import() follows ParseImport() step by step and returns the
    same status, the same counts and the imported workspaces;
  * check_constants() reads the limits, colour names and debug-URL hosts
    from the C++ sources and fails when they differ from the ones here;
  * check_fixtures() runs every fixture and compares it with
    scripts/testdata/workspaces/expected.json.

URL checks approximate GURL canonicalization (scheme and host lower case,
tabs and newlines removed, "chrome://kill" == "chrome://kill/"). Fixtures
avoid URLs whose meaning depends on finer canonicalization details.

Usage:
  scripts/validate_workspaces_json.py FILE...    print the outcome per file
  scripts/validate_workspaces_json.py --check    constants + fixtures (CI)
Exit code 0 = every file imports (or --check passed).
"""

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORKSPACES_SRC = ROOT / 'src-overlay/chrome/browser/orbverse/workspaces'
FIXTURES = Path(__file__).resolve().parent / 'testdata' / 'workspaces'

# workspace.h / workspace_json.h
MAX_NAME_LENGTH = 64
MAX_WORKSPACES = 100
MAX_TABS_PER_WORKSPACE = 500
MAX_TITLE_LENGTH = 1024
MAX_GROUPS_PER_WORKSPACE = 100
MAX_IMPORT_FILE_SIZE = 10 * 1024 * 1024
EXPORT_FORMAT = 'orbverse.workspaces'
EXPORT_VERSION = 1
# url::kMaxURLChars
MAX_URL_CHARS = 2 * 1024 * 1024
MAX_GROUP_KEY_BYTES = 16
FALLBACK_NAME = 'Imported workspace'

COLOR_NAMES = ('grey', 'blue', 'red', 'yellow', 'green', 'pink', 'purple',
               'cyan', 'orange')
LAZY_LOAD_NAMES = ('on', 'off')

# IsForbiddenRestoreUrl(): chrome:// hosts that act in the browser process,
# whatever the path.
BROWSER_DEBUG_HOSTS = (
    'quit',
    'restart',
    'inducebrowsercrashforrealz',
    'inducebrowserdcheckforrealz',
    'inducebrowserheapcorruption',
)
# blink::IsRendererDebugURL() on Windows release builds: exact URLs ...
RENDERER_DEBUG_URLS = frozenset((
    'chrome://checkcrash/',
    'chrome://badcastcrash/',
    'chrome://crash/',
    'chrome://crashdump/',
    'chrome://kill/',
    'chrome://hang/',
    'chrome://shorthang/',
    'chrome://memory-exhaust/',
    'chrome://blink-oom/',
    'chrome://blink-oom/worker/',
    'chrome://v8-oom/',
    'chrome://crash/rust',
    'chrome://crash/cfg',
    'chrome://heapcorruptioncrash/',
))
# ... and chrome://crash/renderer/<action> (ParseCrashURL).
RENDERER_ASAN_ACTIONS = frozenset(('heap-overflow', 'heap-underflow',
                                   'use-after-free',
                                   'member-dereference-after-free'))

# Status names: ImportStatus in workspace_json.h, in snake case.
OK = 'ok'
TOO_LARGE = 'too_large'
NOT_JSON = 'not_json'
WRONG_FORMAT = 'wrong_format'
NEWER_VERSION = 'newer_version'
INVALID = 'invalid'
NOTHING_TO_IMPORT = 'nothing_to_import'
NO_ROOM = 'no_room'

# base::kWhitespaceUTF16
_WHITESPACE = frozenset([0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x20, 0x85, 0xA0,
                         0x1680, 0x2028, 0x2029, 0x202F, 0x205F, 0x3000] +
                        list(range(0x2000, 0x200B)))
_UUID_RE = re.compile(r'^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-'
                      r'[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$')
_SCHEME_RE = re.compile(r'^([A-Za-z][A-Za-z0-9+.\-]*):')
_HOST_RE = re.compile(r"^[A-Za-z0-9.\-_~!$&'()*+,;=%\u0080-\uffff]+$")
_INT32_MIN = -2**31
_INT32_MAX = 2**31 - 1


# --------------------------------------------------------------------------
# Text (SanitizeText() in workspace.cc). Works on UTF-16 code units like the
# C++ std::u16string.

def _to_units(text):
    data = text.encode('utf-16-le', 'surrogatepass')
    return [int.from_bytes(data[i:i + 2], 'little')
            for i in range(0, len(data), 2)]


def _from_units(units):
    data = b''.join(u.to_bytes(2, 'little') for u in units)
    return data.decode('utf-16-le', 'surrogatepass')


def _is_control(unit):
    return unit < 0x20 or 0x7F <= unit <= 0x9F or unit in (0x2028, 0x2029)


def _trim(units, leading=True, trailing=True):
    start, end = 0, len(units)
    if leading:
        while start < end and units[start] in _WHITESPACE:
            start += 1
    if trailing:
        while end > start and units[end - 1] in _WHITESPACE:
            end -= 1
    return units[start:end]


def sanitize_text(text, max_length):
    units = [u for u in _to_units(text) if not _is_control(u)]
    units = _trim(units)
    if len(units) > max_length:
        units = units[:max_length]
        if units and 0xD800 <= units[-1] <= 0xDBFF:
            units.pop()
        units = _trim(units, leading=False)
    return _from_units(units)


def sanitize_name(name):
    return sanitize_text(name, MAX_NAME_LENGTH)


def sanitize_title(title):
    return sanitize_text(title, MAX_TITLE_LENGTH)


def _utf16_len(text):
    return len(_to_units(text))


def unique_name(name, taken):
    """UniqueName() in workspace_json.cc: "Work (2)", "Work (3)"..."""
    if name not in taken:
        return name
    for n in range(2, 1000):
        suffix = ' (%d)' % n
        base_name = name
        if _utf16_len(base_name) + len(suffix) > MAX_NAME_LENGTH:
            units = _to_units(name)[:MAX_NAME_LENGTH - len(suffix)]
            base_name = sanitize_name(_from_units(units))
        candidate = base_name + suffix
        if candidate not in taken:
            return candidate
    return name


# --------------------------------------------------------------------------
# URLs (IsAllowedImportUrl() / IsForbiddenRestoreUrl()).

def canonicalize_url(spec):
    """A small GURL stand-in. Returns (scheme, host, path, query, ref, spec)
    or None when GURL would call the URL invalid."""
    spec = re.sub(r'[\t\n\r]', '', spec)
    spec = spec.strip(''.join(chr(c) for c in range(0x21)))
    match = _SCHEME_RE.match(spec)
    if not match:
        return None
    scheme = match.group(1).lower()
    rest = spec[match.end():]
    ref = query = None
    if '#' in rest:
        rest, ref = rest.split('#', 1)
    if '?' in rest:
        rest, query = rest.split('?', 1)
    if scheme in ('http', 'https', 'file', 'chrome'):
        rest = rest.replace('\\', '/')
        authority_and_path = rest.lstrip('/')
        if '/' in authority_and_path:
            authority, path = authority_and_path.split('/', 1)
            path = '/' + path
        else:
            authority, path = authority_and_path, '/'
        if scheme == 'file' and (not rest.startswith('//') or
                                 rest.startswith('///') or
                                 re.fullmatch(r'[A-Za-z][:|]', authority)):
            # file:///C:/x, file:C:/x and file://C:/x have no host.
            path = '/' + authority_and_path
            authority = ''
        if '@' in authority:
            authority = authority.rsplit('@', 1)[1]
        host, port = authority, None
        if authority.startswith('['):
            close = authority.find(']')
            if close < 0:
                return None
            host, tail = authority[:close + 1], authority[close + 1:]
            port = tail[1:] if tail.startswith(':') else None
        elif ':' in authority:
            host, port = authority.rsplit(':', 1)
        if port:
            if not port.isdigit() or int(port) > 65535:
                return None
        host = host.lower()
        if scheme != 'file':
            if not host:
                return None
            if not host.startswith('[') and not _HOST_RE.match(host):
                return None
        canonical = '%s://%s%s%s%s%s' % (
            scheme, host, (':' + port) if port else '', path,
            ('?' + query) if query is not None else '',
            ('#' + ref) if ref is not None else '')
        return scheme, host, path, query, ref, canonical
    path = rest
    canonical = '%s:%s%s%s' % (scheme, path,
                               ('?' + query) if query is not None else '',
                               ('#' + ref) if ref is not None else '')
    return scheme, '', path, query, ref, canonical


def is_forbidden_restore_url(parts):
    scheme, host, path, query, ref, _ = parts
    if scheme == 'javascript':
        return True
    if scheme != 'chrome':
        return False
    if host in BROWSER_DEBUG_HOSTS:
        return True
    segments = [s.strip() for s in path.split('/') if s.strip()]
    if host == 'crash' and len(segments) == 2:
        return segments[0] == 'renderer' and segments[1] in RENDERER_ASAN_ACTIONS
    if query is None and ref is None:
        return 'chrome://%s%s' % (host, path) in RENDERER_DEBUG_URLS
    return False


def is_allowed_import_url(spec):
    if not isinstance(spec, str):
        return False
    parts = canonicalize_url(spec)
    if parts is None or len(parts[5]) > MAX_URL_CHARS:
        return False
    scheme, host, path = parts[0], parts[1], parts[2]
    if scheme == 'about':
        return path == 'blank'
    if scheme not in ('http', 'https', 'file', 'chrome'):
        return False
    return not is_forbidden_restore_url(parts)


def url_host(spec):
    parts = canonicalize_url(spec)
    return parts[1] if parts else ''


# --------------------------------------------------------------------------
# JSON helpers matching base::DictValue::Find*().

def _find_string(d, key):
    value = d.get(key)
    return value if isinstance(value, str) else None


def _find_int(d, key):
    value = d.get(key)
    if isinstance(value, bool) or not isinstance(value, int):
        return None
    if not _INT32_MIN <= value <= _INT32_MAX:
        return None
    return value


def _find_bool(d, key):
    value = d.get(key)
    return value if isinstance(value, bool) else None


def _reject_constant(name):
    raise ValueError('not JSON: %s' % name)


def parse_json(data):
    """base::JSONReader::Read(text, JSON_PARSE_RFC), roughly: strict UTF-8,
    no comments, no trailing commas, no NaN/Infinity."""
    if isinstance(data, bytes):
        data = data.decode('utf-8')
    return json.loads(data, parse_constant=_reject_constant)


# --------------------------------------------------------------------------
# Normalize() in workspace.cc.

def normalize(workspace):
    tabs = workspace['tabs']
    if tabs:
        old_active = min(max(workspace['active_tab'], 0), len(tabs) - 1)
        order = ([i for i, t in enumerate(tabs) if t['pinned']] +
                 [i for i, t in enumerate(tabs) if not t['pinned']])
        workspace['active_tab'] = order.index(old_active)
        tabs = [tabs[i] for i in order]
    tabs = tabs[:MAX_TABS_PER_WORKSPACE]

    keys = set()
    groups = []
    for group in workspace['groups']:
        if (not group['key'] or group['key'] in keys or
                len(groups) >= MAX_GROUPS_PER_WORKSPACE):
            continue
        keys.add(group['key'])
        group['title'] = sanitize_title(group['title'])
        groups.append(group)

    for tab in tabs:
        if tab['pinned'] or (tab['group'] is not None and
                             tab['group'] not in keys):
            tab['group'] = None
    closed = set()
    open_key = None
    for tab in tabs:
        if open_key is not None and tab['group'] != open_key:
            closed.add(open_key)
            open_key = None
        if tab['group'] is not None:
            if tab['group'] in closed:
                tab['group'] = None
            else:
                open_key = tab['group']

    used = {t['group'] for t in tabs if t['group'] is not None}
    workspace['groups'] = [g for g in groups if g['key'] in used]
    workspace['tabs'] = tabs
    if not tabs:
        workspace['active_tab'] = 0
    else:
        workspace['active_tab'] = min(max(workspace['active_tab'], 0),
                                      len(tabs) - 1)
    workspace['name'] = sanitize_name(workspace['name'])


def _group_from_value(value):
    if not isinstance(value, dict):
        return None
    key = _find_string(value, 'key')
    if not key or len(key.encode('utf-8')) > MAX_GROUP_KEY_BYTES:
        return None
    color = _find_string(value, 'color')
    collapsed = _find_bool(value, 'collapsed')
    return {
        'key': key,
        'title': sanitize_title(_find_string(value, 'title') or ''),
        'color': color if color in COLOR_NAMES else 'grey',
        'collapsed': bool(collapsed),
    }


# --------------------------------------------------------------------------
# ParseImport() in workspace_json.cc.

def validate_import(data, existing_ids=(), existing_names=(),
                    room=MAX_WORKSPACES, fallback_name=FALLBACK_NAME):
    """Returns {'status', 'workspaces', 'skipped_tabs',
    'skipped_workspaces'}. A workspace's 'id' is the id from the file, or
    None when the browser would make a new one."""
    outcome = {'status': OK, 'workspaces': [], 'skipped_tabs': 0,
               'skipped_workspaces': 0}
    if isinstance(data, str):
        size = len(data.encode('utf-8', 'surrogatepass'))
    else:
        size = len(data)
    if size > MAX_IMPORT_FILE_SIZE:
        outcome['status'] = TOO_LARGE
        return outcome
    try:
        root = parse_json(data)
    except (ValueError, UnicodeDecodeError, RecursionError):
        outcome['status'] = NOT_JSON
        return outcome
    if not isinstance(root, dict):
        outcome['status'] = WRONG_FORMAT
        return outcome
    if _find_string(root, 'format') != EXPORT_FORMAT:
        outcome['status'] = WRONG_FORMAT
        return outcome
    version = _find_int(root, 'version')
    if version is None or version < 1:
        outcome['status'] = INVALID
        return outcome
    if version > EXPORT_VERSION:
        outcome['status'] = NEWER_VERSION
        return outcome
    entries = root.get('workspaces')
    if not isinstance(entries, list):
        outcome['status'] = INVALID
        return outcome
    if room == 0:
        outcome['status'] = NO_ROOM
        return outcome

    used_ids = {i.lower() for i in existing_ids}
    used_names = set(existing_names)
    for entry in entries:
        if not isinstance(entry, dict):
            outcome['status'] = INVALID
            outcome['workspaces'] = []
            return outcome
        if len(outcome['workspaces']) >= min(room, MAX_WORKSPACES):
            outcome['skipped_workspaces'] += 1
            continue

        id_string = _find_string(entry, 'id')
        workspace_id = (id_string.lower()
                        if id_string and _UUID_RE.match(id_string) else None)
        if workspace_id in used_ids:
            workspace_id = None
        name = sanitize_name(_find_string(entry, 'name') or '')
        if not name:
            name = fallback_name
        color = _find_string(entry, 'color')
        active_tab = _find_int(entry, 'active_tab')
        lazy_load = 'inherit'
        settings = entry.get('settings')
        if isinstance(settings, dict):
            lazy = _find_string(settings, 'lazy_load')
            if lazy in LAZY_LOAD_NAMES:
                lazy_load = lazy
        workspace = {
            'id': workspace_id,
            'name': name,
            'color': color if color in COLOR_NAMES else 'grey',
            'active_tab': active_tab if active_tab is not None else 0,
            'lazy_load': lazy_load,
            'groups': [],
            'tabs': [],
        }
        groups = entry.get('groups')
        if isinstance(groups, list):
            for value in groups:
                group = _group_from_value(value)
                if group:
                    workspace['groups'].append(group)
        tabs = entry.get('tabs')
        if isinstance(tabs, list):
            active_shift = 0
            for index, value in enumerate(tabs):
                url = _find_string(value, 'url') if isinstance(value,
                                                               dict) else None
                if (url is None or not is_allowed_import_url(url) or
                        len(workspace['tabs']) >= MAX_TABS_PER_WORKSPACE):
                    outcome['skipped_tabs'] += 1
                    if index < workspace['active_tab']:
                        active_shift += 1
                    continue
                title = sanitize_title(_find_string(value, 'title') or '')
                if not title:
                    title = url_host(url)
                workspace['tabs'].append({
                    'url': canonicalize_url(url)[5],
                    'title': title,
                    'pinned': bool(_find_bool(value, 'pinned')),
                    'group': _find_string(value, 'group'),
                })
            workspace['active_tab'] -= active_shift
        if not workspace['tabs']:
            outcome['skipped_workspaces'] += 1
            continue
        normalize(workspace)
        if not workspace['name']:
            workspace['name'] = fallback_name
        workspace['name'] = unique_name(workspace['name'], used_names)
        used_names.add(workspace['name'])
        if workspace['id'] is not None:
            used_ids.add(workspace['id'])
        outcome['workspaces'].append(workspace)

    outcome['status'] = OK if outcome['workspaces'] else NOTHING_TO_IMPORT
    return outcome


# --------------------------------------------------------------------------
# Consistency with the C++ sources and the fixtures.

def _read(path):
    return path.read_text(encoding='utf-8')


def check_constants(src=WORKSPACES_SRC):
    """Returns a list of mismatches between this file and the C++ code."""
    errors = []
    workspace_h = _read(src / 'workspace.h')
    json_h = _read(src / 'workspace_json.h')
    json_cc = _read(src / 'workspace_json.cc')
    workspace_cc = _read(src / 'workspace.cc')

    def expect_number(text, name, value, where):
        match = re.search(r'\b%s\s*=\s*([^;]+);' % name, text)
        if not match:
            errors.append('%s: %s not found' % (where, name))
            return
        expr = match.group(1).strip()
        if not re.fullmatch(r'[0-9 *]+', expr):
            errors.append('%s: %s = %s is not a plain number' %
                          (where, name, expr))
            return
        actual = 1
        for factor in expr.split('*'):
            actual *= int(factor)
        if actual != value:
            errors.append('%s: %s is %d, the Python mirror has %d' %
                          (where, name, actual, value))

    for name, value in (('kMaxNameLength', MAX_NAME_LENGTH),
                        ('kMaxWorkspaces', MAX_WORKSPACES),
                        ('kMaxTabsPerWorkspace', MAX_TABS_PER_WORKSPACE),
                        ('kMaxTitleLength', MAX_TITLE_LENGTH),
                        ('kMaxGroupsPerWorkspace', MAX_GROUPS_PER_WORKSPACE)):
        expect_number(workspace_h, name, value, 'workspace.h')
    expect_number(json_h, 'kMaxImportFileSize', MAX_IMPORT_FILE_SIZE,
                  'workspace_json.h')
    expect_number(json_h, 'kExportVersion', EXPORT_VERSION, 'workspace_json.h')
    match = re.search(r'kExportFormat\[\]\s*=\s*"([^"]*)"', json_h)
    if not match or match.group(1) != EXPORT_FORMAT:
        errors.append('workspace_json.h: kExportFormat differs')

    colors = re.findall(r'TabGroupColorId::k\w+,\s*"(\w+)"', workspace_cc)
    if tuple(colors) != COLOR_NAMES:
        errors.append('workspace.cc: colour names %s differ from %s' %
                      (colors, list(COLOR_NAMES)))

    match = re.search(r'kBrowserDebugHosts\[\]\s*=\s*\{([^}]*)\}', json_cc)
    hosts = tuple(re.findall(r'"([^"]+)"', match.group(1))) if match else ()
    if hosts != BROWSER_DEBUG_HOSTS:
        errors.append('workspace_json.cc: kBrowserDebugHosts %s differ' %
                      (list(hosts),))
    for scheme_check in ('SchemeIsHTTPOrHTTPS()', 'SchemeIsFile()',
                         'SchemeIs("chrome")', 'IsAboutBlank()',
                         'kMaxURLChars'):
        if scheme_check not in json_cc:
            errors.append('workspace_json.cc: IsAllowedImportUrl() no longer '
                          'uses %s; update the Python mirror' % scheme_check)
    match = re.search(r'key->size\(\)\s*>\s*(\d+)', json_cc)
    if not match or int(match.group(1)) != MAX_GROUP_KEY_BYTES:
        errors.append('workspace_json.cc: group key limit differs')
    match = re.search(r'fallback_name\s*=\s*u"([^"]*)"', json_h)
    if not match or match.group(1) != FALLBACK_NAME:
        errors.append('workspace_json.h: fallback name differs')
    return errors


def summarize(outcome):
    """The comparable part of an outcome (expected.json format)."""
    summary = {
        'status': outcome['status'],
        'skipped_tabs': outcome['skipped_tabs'],
        'skipped_workspaces': outcome['skipped_workspaces'],
        'workspaces': [],
    }
    for workspace in outcome['workspaces']:
        summary['workspaces'].append({
            'id_kept': workspace['id'] is not None,
            'name': workspace['name'],
            'color': workspace['color'],
            'active_tab': workspace['active_tab'],
            'lazy_load': workspace['lazy_load'],
            'groups': [[g['key'], g['title'], g['color'], g['collapsed']]
                       for g in workspace['groups']],
            'tabs': [[t['url'], t['title'], t['pinned'], t['group']]
                     for t in workspace['tabs']],
        })
    return summary


def _compare(expected, actual, path='$'):
    """Yields differences; keys missing from `expected` are not compared."""
    if isinstance(expected, dict) and isinstance(actual, dict):
        for key, value in expected.items():
            if key not in actual:
                yield '%s.%s: missing' % (path, key)
            else:
                yield from _compare(value, actual[key], '%s.%s' % (path, key))
    elif isinstance(expected, list) and isinstance(actual, list):
        if len(expected) != len(actual):
            yield '%s: %d items, expected %d' % (path, len(actual),
                                                 len(expected))
        for i, (e, a) in enumerate(zip(expected, actual)):
            yield from _compare(e, a, '%s[%d]' % (path, i))
    elif expected != actual:
        yield '%s: %r, expected %r' % (path, actual, expected)


def check_fixtures(fixtures=FIXTURES):
    """Returns a list of failures for scripts/testdata/workspaces."""
    errors = []
    expected_all = json.loads(_read(fixtures / 'expected.json'))
    files = sorted(p.name for p in fixtures.glob('*.json')
                   if p.name != 'expected.json')
    for name in files:
        if name not in expected_all:
            errors.append('%s: no entry in expected.json' % name)
    for name, expected in sorted(expected_all.items()):
        if name.startswith('_'):
            continue
        path = fixtures / name
        if not path.exists():
            errors.append('%s: listed in expected.json but missing' % name)
            continue
        context = expected.get('context', {})
        outcome = validate_import(
            path.read_bytes(),
            existing_ids=context.get('existing_ids', ()),
            existing_names=context.get('existing_names', ()),
            room=context.get('room', MAX_WORKSPACES))
        for problem in _compare(expected.get('result', {}),
                                summarize(outcome)):
            errors.append('%s: %s' % (name, problem))
    return errors


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('files', nargs='*', type=Path)
    parser.add_argument('--check', action='store_true',
                        help='compare with the C++ sources and run the '
                        'fixtures in scripts/testdata/workspaces')
    args = parser.parse_args(argv)
    if not args.check and not args.files:
        parser.error('give FILE... or --check')
    failed = False
    if args.check:
        errors = check_constants() + check_fixtures()
        for error in errors:
            print('FAIL', error)
        print('workspaces validator: %s' % ('FAILED' if errors else 'ok'))
        failed = bool(errors)
    for path in args.files:
        outcome = validate_import(path.read_bytes())
        summary = summarize(outcome)
        tabs = sum(len(w['tabs']) for w in summary['workspaces'])
        print('%s: %s, %d workspaces, %d tabs, %d tabs skipped, '
              '%d workspaces skipped' % (
                  path, outcome['status'], len(summary['workspaces']), tabs,
                  outcome['skipped_tabs'], outcome['skipped_workspaces']))
        failed = failed or outcome['status'] != OK
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
