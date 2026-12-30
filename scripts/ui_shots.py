#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Full-window screenshots of the Orbverse browser UI (docs/TESTING.md
section 4).

Runs on the Windows runner (job `ui-shots` in build-x64.yml) against the
`orbverse-x64` artifact. For every state in STATES and every theme it starts
chrome.exe with a fresh temporary profile and a 1920x1080 window at 0,0,
drives the real browser UI with the keyboard and mouse (SendInput through
ctypes; pywinauto, when installed, for focus and for finding tabs and menu
rows through UI Automation), then captures the screen area of the browser
window (Pillow ImageGrab, else mss): toolbar, omnibox dropdown, menus,
bubbles and the page together, not just page content.

Each state is independent: own profile, own browser process, a failure is
logged and the next state runs. Output in --out:

  <theme>/<NN>-<state>.png   one PNG per state and theme
  index.html                 contact sheet (all PNGs, captions, errors)
  results.json, summary.md   (summary also appended to $GITHUB_STEP_SUMMARY)

The exit code is always 0: the screenshots are for people to look at, they
never fail a run. Test tooling only (pywinauto, Pillow, mss are pip-installed
in the job); nothing of it is shipped.

Usage (Windows):
  python scripts/ui_shots.py --artifact-dir dl --out ui-shots
  python scripts/ui_shots.py --exe path\\to\\chrome.exe --themes dark --only find-bar,app-menu
"""

import argparse
import html
import json
import os
import re
import shutil
import socketserver
import http.server
import subprocess
import sys
import tempfile
import threading
import time
import traceback
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import smoke_test  # pylint: disable=wrong-import-position
sys.path.pop(0)

WIDTH, HEIGHT = 1920, 1080
THEMES = ('dark', 'light')
EXAMPLE = 'https://example.com/'
ARTICLE_TITLE = 'Orbverse UI test article'
LINK_TITLE = 'Orbverse UI test link'
INDEX_TITLE = 'Orbverse UI test page'
# ThemeService::BrowserColorScheme (prefs browser.theme.color_scheme2, and
# the older browser.theme.color_scheme): 0 system, 1 light, 2 dark.
COLOR_SCHEME = {'light': 1, 'dark': 2}

# --- states -------------------------------------------------------------------
#
# A state: name (file name), title (caption), launch (URLs on the command
# line; none = the new tab page), first_run (True: no --no-first-run, so the
# first-run welcome opens), steps (run in order, then the screenshot).
# Steps:
#   ('wait', seconds)
#   ('wait_title', text, timeout)  window title contains text
#   ('key', chord)                 e.g. 'ctrl+shift+s', 'alt+f', 'f9', 'up'
#   ('type', text)
#   ('nav', url)                   Ctrl+L, type url, Enter
#   ('hover_tab', index)           mouse over tab N (UIA, else tab strip guess)
#   ('rclick_content',)            right click in the middle of the page
#   ('menu_item', name, fallback)  open a menu row found by UIA name; else the
#                                  fallback chords (comma separated)
#   ('park_mouse',)                mouse to a neutral spot (no hover effects)
# '{local}' in URLs and text is the 127.0.0.1 test server.

WAIT_EXAMPLE = ('wait_title', 'Example Domain', 25)
WAIT_ARTICLE = ('wait_title', ARTICLE_TITLE, 15)

STATES = (
    {'name': 'new-tab', 'title': 'New tab page',
     'launch': [], 'steps': [('wait', 4)]},
    {'name': 'omnibox-focused', 'title': 'Omnibox focused, empty',
     'launch': [], 'steps': [('wait', 3), ('key', 'ctrl+l'), ('key', 'delete'), ('wait', 1.5)]},
    {'name': 'omnibox-typing', 'title': 'Omnibox typing "hello" (dropdown)',
     'launch': [], 'steps': [('wait', 3), ('key', 'ctrl+l'), ('type', 'hello'), ('wait', 2)]},
    {'name': 'site-loaded', 'title': 'example.com: centred address bar, lock, shield',
     'launch': [EXAMPLE], 'steps': [WAIT_EXAMPLE, ('park_mouse',), ('wait', 1.5)]},
    {'name': 'app-menu', 'title': 'App menu open',
     'launch': [EXAMPLE], 'steps': [WAIT_EXAMPLE, ('key', 'alt+f'), ('wait', 1.2)]},
    {'name': 'app-menu-more', 'title': 'App menu, More submenu',
     'launch': [EXAMPLE], 'steps': [WAIT_EXAMPLE, ('key', 'alt+f'), ('wait', 1),
                                    ('menu_item', '^More$', 'up,up,up,right'), ('wait', 1.2)]},
    {'name': 'find-bar', 'title': 'Find bar (Ctrl+F) with a query',
     'launch': ['{local}/article.html'],
     'steps': [WAIT_ARTICLE, ('key', 'ctrl+f'), ('wait', 0.8), ('type', 'orbverse'),
               ('wait', 1.2)]},
    {'name': 'settings', 'title': 'Settings (top)',
     'launch': ['chrome://settings/'], 'steps': [('wait', 4)]},
    {'name': 'settings-appearance', 'title': 'Settings > Appearance',
     'launch': ['chrome://settings/appearance'], 'steps': [('wait', 4)]},
    {'name': 'settings-privacy', 'title': 'Settings > Privacy',
     'launch': ['chrome://settings/privacy'], 'steps': [('wait', 4)]},
    {'name': 'welcome-first-run', 'title': 'First run: welcome',
     'launch': [], 'first_run': True, 'steps': [('wait', 6)]},
    {'name': 'welcome-import', 'title': 'Welcome: import',
     'launch': ['chrome://welcome/import'], 'steps': [('wait', 4)]},
    {'name': 'welcome-look', 'title': 'Welcome: look',
     'launch': ['chrome://welcome/look'], 'steps': [('wait', 4)]},
    {'name': 'welcome-privacy', 'title': 'Welcome: privacy',
     'launch': ['chrome://welcome/privacy'], 'steps': [('wait', 4)]},
    {'name': 'welcome-default', 'title': 'Welcome: default browser',
     'launch': ['chrome://welcome/default'], 'steps': [('wait', 4)]},
    {'name': 'welcome-done', 'title': 'Welcome: done',
     'launch': ['chrome://welcome/done'], 'steps': [('wait', 4)]},
    {'name': 'command-bar', 'title': 'Command bar (Ctrl+K) with text',
     'launch': [EXAMPLE], 'steps': [WAIT_EXAMPLE, ('key', 'ctrl+k'), ('wait', 1),
                                    ('type', 'split'), ('wait', 1.2)]},
    {'name': 'split-view', 'title': 'Split view (Alt+Shift+N)',
     'launch': [EXAMPLE], 'steps': [WAIT_EXAMPLE, ('key', 'alt+shift+n'), ('wait', 3),
                                    ('park_mouse',)]},
    {'name': 'reading-mode', 'title': 'Reading mode (F9) on a text page',
     'launch': ['{local}/article.html'], 'steps': [WAIT_ARTICLE, ('key', 'f9'), ('wait', 3.5)]},
    {'name': 'screenshot-bar', 'title': 'Screenshot bar (Ctrl+Shift+S)',
     'launch': [EXAMPLE], 'steps': [WAIT_EXAMPLE, ('key', 'ctrl+shift+s'), ('wait', 1.5)]},
    {'name': 'tab-hover', 'title': 'Tab hover card',
     'launch': [EXAMPLE, '{local}/article.html'],
     'steps': [WAIT_ARTICLE, ('wait', 2), ('hover_tab', 0), ('wait', 2.5)]},
    {'name': 'link-context-menu', 'title': 'Right-click on a link',
     'launch': ['{local}/link.html'],
     'steps': [('wait_title', LINK_TITLE, 15), ('rclick_content',), ('wait', 1.2)]},
    {'name': 'downloads-bubble', 'title': 'Downloads bubble',
     'launch': ['{local}/index.html'],
     'steps': [('wait_title', INDEX_TITLE, 15), ('nav', '{local}/download/orbverse-ui-test.txt'),
               ('wait', 3.5)]},
)
STEP_KINDS = {'wait': 1, 'wait_title': 2, 'key': 1, 'type': 1, 'nav': 1, 'hover_tab': 1,
              'rclick_content': 0, 'menu_item': 2, 'park_mouse': 0}

# --- keys ---------------------------------------------------------------------

VK = {
    'ctrl': 0x11, 'shift': 0x10, 'alt': 0x12, 'win': 0x5B,
    'enter': 0x0D, 'esc': 0x1B, 'tab': 0x09, 'space': 0x20, 'backspace': 0x08,
    'delete': 0x2E, 'home': 0x24, 'end': 0x23, 'pageup': 0x21, 'pagedown': 0x22,
    'left': 0x25, 'up': 0x26, 'right': 0x27, 'down': 0x28,
}
VK.update({'f{}'.format(i): 0x6F + i for i in range(1, 13)})
EXTENDED = {0x2E, 0x24, 0x23, 0x21, 0x22, 0x25, 0x26, 0x27, 0x28, 0x5B}
MODIFIERS = ('ctrl', 'shift', 'alt', 'win')


def parse_chord(chord):
    """'ctrl+shift+s' -> [0x11, 0x10, 0x53] (modifiers first, in order)."""
    parts = [p.strip().lower() for p in chord.split('+')]
    if not parts or any(not p for p in parts):
        raise ValueError('bad chord: {!r}'.format(chord))
    codes = []
    for i, part in enumerate(parts):
        if part in VK:
            code = VK[part]
        elif len(part) == 1 and (part.isalpha() or part.isdigit()):
            code = ord(part.upper())
        else:
            raise ValueError('unknown key {!r} in {!r}'.format(part, chord))
        if i < len(parts) - 1 and part not in MODIFIERS:
            raise ValueError('only the last key of {!r} may be a non-modifier'.format(chord))
        codes.append(code)
    return codes


# --- pure helpers (unit-tested in test_ui_shots.py) ----------------------------

def shot_name(index, state):
    return '{:02d}-{}.png'.format(index + 1, state['name'])


def expand(value, local):
    return value.replace('{local}', local) if isinstance(value, str) else value


def browser_command(exe, profile, theme, state, local):
    """chrome.exe command line for one state."""
    cmd = [str(exe), '--user-data-dir=' + str(profile)]
    if not state.get('first_run'):
        cmd.append('--no-first-run')
    cmd += ['--no-default-browser-check', '--lang=en-US',
            '--window-position=0,0', '--window-size={},{}'.format(WIDTH, HEIGHT)]
    if theme == 'dark':
        cmd.append('--force-dark-mode')
    cmd += [expand(u, local) for u in state.get('launch', [])]
    smoke_test.check_switches(cmd[1:])
    return cmd


def preferences(theme, download_dir):
    """Default/Preferences of the fresh profile."""
    scheme = COLOR_SCHEME[theme]
    return {
        'browser': {'theme': {'color_scheme': scheme, 'color_scheme2': scheme},
                    'check_default_browser': False},
        'download': {'default_directory': str(download_dir), 'prompt_for_download': False,
                     'directory_upgrade': True},
        'profile': {'exit_type': 'Normal', 'exited_cleanly': True},
    }


def select_states(only):
    if not only:
        return list(STATES)
    wanted = [w.strip() for w in only.split(',') if w.strip()]
    names = {s['name'] for s in STATES}
    unknown = [w for w in wanted if w not in names]
    if unknown:
        raise ValueError('unknown state(s): {}'.format(', '.join(unknown)))
    return [s for s in STATES if s['name'] in wanted]


def contact_sheet(results, meta):
    """index.html: every screenshot, grouped by theme, with status and errors."""
    esc = html.escape
    parts = ['<!doctype html><meta charset="utf-8"><title>Orbverse UI screenshots</title>',
             '<style>body{font:14px system-ui,sans-serif;margin:24px;background:#f3f3f5;'
             'color:#1b1b1f}h2{margin-top:32px}.g{display:grid;grid-template-columns:'
             'repeat(auto-fill,minmax(480px,1fr));gap:16px}figure{margin:0;background:#fff;'
             'border-radius:8px;padding:8px;box-shadow:0 1px 3px #0002}img{width:100%;'
             'display:block;border-radius:4px}figcaption{padding:6px 2px 0}.e{color:#b3261e;'
             'white-space:pre-wrap;font-size:12px}.m{color:#666;font-size:12px}</style>',
             '<h1>Orbverse UI screenshots</h1>',
             '<p class="m">{}</p>'.format(esc(' | '.join(
                 '{}: {}'.format(k, v) for k, v in meta.items())))]
    for theme in dict.fromkeys(r['theme'] for r in results):
        parts.append('<h2>{}</h2><div class="g">'.format(esc(theme)))
        for r in (r for r in results if r['theme'] == theme):
            img = ''
            if r.get('file'):
                src = esc('{}/{}'.format(theme, r['file']), quote=True)
                img = '<a href="{0}"><img loading="lazy" src="{0}" alt="{1}"></a>'.format(
                    src, esc(r['title'], quote=True))
            err = '<div class="e">{}</div>'.format(esc(r['error'])) if r.get('error') else ''
            notes = '<div class="m">{}</div>'.format(esc('; '.join(r['notes']))) \
                if r.get('notes') else ''
            parts.append('<figure>{}<figcaption><b>{}</b> {} <span class="m">{} {}</span>'
                         '{}{}</figcaption></figure>'.format(
                             img, esc(r['name']), esc(r['title']), esc(r['status']),
                             esc(r.get('size', '')), notes, err))
        parts.append('</div>')
    return '\n'.join(parts) + '\n'


def summarize(results, meta):
    ok = sum(r['status'] == 'ok' for r in results)
    lines = ['## Orbverse UI screenshots', '',
             '{} of {} screenshots taken (artifact `orbverse-ui-shots`, open index.html). '
             'Informational only: never fails the run.'.format(ok, len(results)), '']
    lines += ['- {}: {}'.format(k, v) for k, v in meta.items()]
    failed = [r for r in results if r['status'] != 'ok']
    if failed:
        lines += ['', '| State | Theme | Problem |', '|---|---|---|']
        for r in failed:
            lines.append('| {} | {} | {} |'.format(
                r['name'], r['theme'],
                str(r.get('error', '')).replace('|', '\\|').replace('\n', ' ')[:200]))
    return '\n'.join(lines) + '\n'


def article_page():
    para = ('Orbverse is a private browser built on ungoogled-chromium. This page is a long '
            'article so that reading mode has text to work with, and so that the find bar '
            'has several matches for the word orbverse on the page. ')
    body = ''.join('<h2>Section {0}</h2><p>{1}</p><p>{1}</p>'.format(i, para * 3)
                   for i in range(1, 7))
    return ('<!doctype html><html lang="en"><meta charset="utf-8"><title>{t}</title>'
            '<body style="max-width:760px;margin:40px auto;font:18px Georgia,serif">'
            '<article><h1>{t}</h1><p><i>By the Orbverse test suite</i></p>{b}</article>'
            '</body></html>').format(t=ARTICLE_TITLE, b=body)


def link_page():
    # The whole viewport is one link: a right click anywhere in the page hits it.
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<body style="margin:0"><a href="https://example.com/" style="display:flex;'
            'align-items:center;justify-content:center;height:100vh;font:32px system-ui">'
            'A link to example.com</a></body>').format(t=LINK_TITLE)


def index_page():
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<h1>{t}</h1>').format(t=INDEX_TITLE)


# --- local server -------------------------------------------------------------

class PageServer:
    """127.0.0.1 server: test pages and one download."""

    def __init__(self):
        pages = {'/article.html': article_page(), '/link.html': link_page(),
                 '/index.html': index_page()}

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):  # noqa: N802
                path = self.path.split('?', 1)[0]
                headers = {}
                if path in pages:
                    body, ctype = pages[path].encode('utf-8'), 'text/html; charset=utf-8'
                elif path.startswith('/download/'):
                    body, ctype = b'Orbverse UI test download\r\n' * 2000, 'text/plain'
                    headers['Content-Disposition'] = 'attachment; filename="{}"'.format(
                        path.rsplit('/', 1)[1])
                else:
                    self.send_error(404)
                    return
                self.send_response(200)
                self.send_header('Content-Type', ctype)
                self.send_header('Content-Length', str(len(body)))
                self.send_header('Cache-Control', 'no-store')
                for k, v in headers.items():
                    self.send_header(k, v)
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *args):
                pass

        self._server = socketserver.ThreadingTCPServer(('127.0.0.1', 0), Handler)
        self._server.daemon_threads = True
        self.base = 'http://127.0.0.1:{}'.format(self._server.server_address[1])
        threading.Thread(target=self._server.serve_forever, daemon=True).start()

    def close(self):
        self._server.shutdown()
        self._server.server_close()


# --- Windows desktop ------------------------------------------------------------

class WindowsDesktop:
    """Input, windows and screen capture through ctypes (pywinauto optional)."""

    def __init__(self):
        import ctypes  # pylint: disable=import-outside-toplevel
        from ctypes import wintypes  # pylint: disable=import-outside-toplevel
        self.ct, self.wt = ctypes, wintypes
        self.user32 = ctypes.windll.user32
        try:
            ctypes.windll.shcore.SetProcessDpiAwareness(2)  # per-monitor: real pixels
        except Exception:  # pylint: disable=broad-except
            self.user32.SetProcessDPIAware()
        try:
            self.dwmapi = ctypes.windll.dwmapi
        except Exception:  # pylint: disable=broad-except
            self.dwmapi = None
        ulong_ptr = ctypes.c_size_t

        class KEYBDINPUT(ctypes.Structure):
            _fields_ = [('wVk', wintypes.WORD), ('wScan', wintypes.WORD),
                        ('dwFlags', wintypes.DWORD), ('time', wintypes.DWORD),
                        ('dwExtraInfo', ulong_ptr)]

        class MOUSEINPUT(ctypes.Structure):
            _fields_ = [('dx', wintypes.LONG), ('dy', wintypes.LONG),
                        ('mouseData', wintypes.DWORD), ('dwFlags', wintypes.DWORD),
                        ('time', wintypes.DWORD), ('dwExtraInfo', ulong_ptr)]

        class _U(ctypes.Union):
            _fields_ = [('ki', KEYBDINPUT), ('mi', MOUSEINPUT)]

        class INPUT(ctypes.Structure):
            _fields_ = [('type', wintypes.DWORD), ('u', _U)]

        self.KEYBDINPUT, self.INPUT = KEYBDINPUT, INPUT
        try:
            import pywinauto  # noqa: F401  pylint: disable=import-outside-toplevel,unused-import
            self.pywinauto = True
        except Exception:  # pylint: disable=broad-except
            self.pywinauto = False

    # screen
    def screen_size(self):
        return self.user32.GetSystemMetrics(0), self.user32.GetSystemMetrics(1)

    def set_taskbar_visible(self, visible):
        hwnd = self.user32.FindWindowW('Shell_TrayWnd', None)
        if hwnd:
            self.user32.ShowWindow(hwnd, 5 if visible else 0)

    def set_apps_dark(self, dark):
        """Windows app colour mode (what --force-dark-mode-less Chromium follows)."""
        import winreg  # pylint: disable=import-outside-toplevel
        key = winreg.CreateKey(winreg.HKEY_CURRENT_USER,
                               r'Software\Microsoft\Windows\CurrentVersion\Themes\Personalize')
        try:
            old = winreg.QueryValueEx(key, 'AppsUseLightTheme')[0]
        except OSError:
            old = None
        winreg.SetValueEx(key, 'AppsUseLightTheme', 0, winreg.REG_DWORD, 0 if dark else 1)
        winreg.CloseKey(key)
        return old

    def restore_apps_theme(self, old):
        if old is None:
            return
        import winreg  # pylint: disable=import-outside-toplevel
        key = winreg.CreateKey(winreg.HKEY_CURRENT_USER,
                               r'Software\Microsoft\Windows\CurrentVersion\Themes\Personalize')
        winreg.SetValueEx(key, 'AppsUseLightTheme', 0, winreg.REG_DWORD, old)
        winreg.CloseKey(key)

    # windows
    def find_window(self, pid, timeout=30):
        """Largest visible Chrome_WidgetWin_1 top-level window of pid."""
        ct, wt = self.ct, self.wt
        end = time.time() + timeout
        proto = ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
        while time.time() < end:
            found = []

            def cb(hwnd, _):
                if not self.user32.IsWindowVisible(hwnd):
                    return True
                owner = wt.DWORD()
                self.user32.GetWindowThreadProcessId(hwnd, ct.byref(owner))
                if owner.value != pid:
                    return True
                cls = ct.create_unicode_buffer(64)
                self.user32.GetClassNameW(hwnd, cls, 64)
                if cls.value != 'Chrome_WidgetWin_1':
                    return True
                l, t, r, b = self.rect(hwnd)
                if (r - l) > 400 and (b - t) > 300:
                    found.append(((r - l) * (b - t), hwnd))
                return True
            self.user32.EnumWindows(proto(cb), 0)
            if found:
                return max(found)[1]
            time.sleep(0.5)
        raise TimeoutError('no browser window within {} s'.format(timeout))

    def title(self, hwnd):
        buf = self.ct.create_unicode_buffer(512)
        self.user32.GetWindowTextW(hwnd, buf, 512)
        return buf.value

    def rect(self, hwnd):
        r = self.wt.RECT()
        if self.dwmapi is not None:
            # DWMWA_EXTENDED_FRAME_BOUNDS: the visible frame, no invisible borders
            if self.dwmapi.DwmGetWindowAttribute(hwnd, 9, self.ct.byref(r),
                                                 self.ct.sizeof(r)) == 0:
                return r.left, r.top, r.right, r.bottom
        self.user32.GetWindowRect(hwnd, self.ct.byref(r))
        return r.left, r.top, r.right, r.bottom

    def focus(self, hwnd):
        if self.pywinauto:
            try:
                from pywinauto import Application  # pylint: disable=import-outside-toplevel
                Application(backend='win32').connect(handle=hwnd).window(handle=hwnd).set_focus()
            except Exception:  # pylint: disable=broad-except
                pass
        if self.user32.GetForegroundWindow() != hwnd:
            # Alt tap lifts the foreground lock for this process.
            self.user32.keybd_event(0x12, 0, 0, 0)
            self.user32.keybd_event(0x12, 0, 2, 0)
            self.user32.ShowWindow(hwnd, 9)
            self.user32.SetForegroundWindow(hwnd)
            self.user32.BringWindowToTop(hwnd)
        time.sleep(0.3)
        return self.user32.GetForegroundWindow() == hwnd

    # input
    def _send(self, inputs):
        arr = (self.INPUT * len(inputs))(*inputs)
        self.user32.SendInput(len(inputs), arr, self.ct.sizeof(self.INPUT))

    def _key(self, vk=0, scan=0, flags=0):
        inp = self.INPUT(type=1)
        inp.u.ki = self.KEYBDINPUT(wVk=vk, wScan=scan, dwFlags=flags, time=0, dwExtraInfo=0)
        return inp

    def key(self, chord):
        codes = parse_chord(chord)
        down = [self._key(vk=c, flags=1 if c in EXTENDED else 0) for c in codes]
        up = [self._key(vk=c, flags=(1 if c in EXTENDED else 0) | 2) for c in reversed(codes)]
        self._send(down)
        time.sleep(0.05)
        self._send(up)
        time.sleep(0.15)

    def type_text(self, text):
        for ch in text:  # KEYEVENTF_UNICODE: independent of the keyboard layout
            self._send([self._key(scan=ord(ch), flags=4), self._key(scan=ord(ch), flags=4 | 2)])
            time.sleep(0.04)

    def move(self, x, y):
        self.user32.SetCursorPos(int(x), int(y))

    def right_click(self, x, y):
        self.move(x, y)
        time.sleep(0.2)
        self.user32.mouse_event(0x0008, 0, 0, 0, 0)  # RIGHTDOWN
        self.user32.mouse_event(0x0010, 0, 0, 0, 0)  # RIGHTUP

    def uia_rects(self, pid, control_type, name_re=None):
        """Screen rects of UIA elements of pid (all its windows, menus too)."""
        if not self.pywinauto:
            return []
        from pywinauto import Desktop  # pylint: disable=import-outside-toplevel
        rx = re.compile(name_re) if name_re else None
        rects = []
        for win in Desktop(backend='uia').windows(process=pid):
            for el in win.descendants(control_type=control_type):
                name = el.element_info.name or ''
                if rx and not rx.search(name):
                    continue
                r = el.rectangle()
                if r.width() > 0 and r.height() > 0:
                    rects.append((r.left, r.top, r.right, r.bottom))
        return rects

    def grab(self, box, path):
        try:
            from PIL import ImageGrab  # pylint: disable=import-outside-toplevel
            ImageGrab.grab(bbox=box, all_screens=True).save(str(path))
            return
        except ImportError:
            pass
        import mss  # pylint: disable=import-outside-toplevel
        import mss.tools  # pylint: disable=import-outside-toplevel
        with mss.mss() as sct:
            l, t, r, b = box
            img = sct.grab({'left': l, 'top': t, 'width': r - l, 'height': b - t})
            mss.tools.to_png(img.rgb, img.size, output=str(path))


# --- running a state --------------------------------------------------------------

class StateRunner:
    """Launches the browser for one state, runs its steps, captures."""

    def __init__(self, desktop, exe, work, local, launch=subprocess.Popen, kill=None):
        self.d, self.exe, self.work, self.local = desktop, exe, Path(work), local
        self.launch, self.kill = launch, kill or smoke_test.kill_tree

    def run(self, state, theme, path):
        notes = []
        profile = Path(tempfile.mkdtemp(prefix='p-', dir=str(self.work)))
        downloads = profile / 'downloads'
        downloads.mkdir()
        (profile / 'Default').mkdir()
        (profile / 'Default' / 'Preferences').write_text(
            json.dumps(preferences(theme, downloads)), encoding='utf-8')
        proc = self.launch(browser_command(self.exe, profile, theme, state, self.local))
        try:
            hwnd = self.d.find_window(proc.pid)
            if not self.d.focus(hwnd):
                notes.append('window not in the foreground after focus')
            self.step(('park_mouse',), hwnd, proc.pid, notes)  # no hover from the last state
            time.sleep(1.5)
            for step in state['steps']:
                self.step(step, hwnd, proc.pid, notes)
            box = self.d.rect(hwnd)
            self.d.grab(box, path)
            return box, notes
        finally:
            self.kill(proc)
            shutil.rmtree(profile, ignore_errors=True)

    def step(self, step, hwnd, pid, notes):
        kind, args = step[0], [expand(a, self.local) for a in step[1:]]
        if kind == 'wait':
            time.sleep(args[0])
        elif kind == 'wait_title':
            text, timeout = args
            end = time.time() + timeout
            while text not in self.d.title(hwnd) and time.time() < end:
                time.sleep(0.4)
            if text not in self.d.title(hwnd):
                notes.append('title {!r} has no {!r}'.format(self.d.title(hwnd), text))
            time.sleep(0.8)
        elif kind == 'key':
            self.d.key(args[0])
        elif kind == 'type':
            self.d.type_text(args[0])
        elif kind == 'nav':
            self.d.key('ctrl+l')
            time.sleep(0.4)
            self.d.type_text(args[0])
            time.sleep(0.3)
            self.d.key('enter')
        elif kind == 'park_mouse':
            l, t, r, b = self.d.rect(hwnd)
            self.d.move(r - 40, b - 40)
        elif kind == 'hover_tab':
            rects = []
            try:
                rects = self.d.uia_rects(pid, 'TabItem')
            except Exception as e:  # pylint: disable=broad-except
                notes.append('UIA tabs: {}'.format(e))
            l, t, _, _ = self.d.rect(hwnd)
            if len(rects) > args[0]:
                x0, y0, x1, y1 = sorted(rects)[args[0]]
                x, y = (x0 + x1) // 2, (y0 + y1) // 2
            else:
                x, y = l + 150 + 230 * args[0], t + 22
                notes.append('tab position guessed (no UIA tab items)')
            self.d.move(x - 30, y)
            time.sleep(0.3)
            self.d.move(x, y)
        elif kind == 'rclick_content':
            l, t, r, b = self.d.rect(hwnd)
            self.d.right_click((l + r) // 2, t + (b - t) * 3 // 5)
        elif kind == 'menu_item':
            name_re, fallback = args
            rects = []
            try:
                rects = self.d.uia_rects(pid, 'MenuItem', name_re)
            except Exception as e:  # pylint: disable=broad-except
                notes.append('UIA menu: {}'.format(e))
            if rects:
                x0, y0, x1, y1 = rects[0]
                self.d.move((x0 + x1) // 2, (y0 + y1) // 2)
                time.sleep(0.3)
                self.d.key('right')
            else:
                notes.append('menu row {} not found by UIA; keys {}'.format(name_re, fallback))
                for chord in fallback.split(','):
                    self.d.key(chord)
        else:
            raise ValueError('unknown step ' + kind)


def run_all(states, themes, runner, out, before_theme=None, log=print):
    """Every (theme, state); a failure is recorded and the next one runs."""
    results = []
    for theme in themes:
        (out / theme).mkdir(parents=True, exist_ok=True)
        if before_theme:
            try:
                before_theme(theme)
            except Exception as e:  # pylint: disable=broad-except
                log('[ui-shots] theme setup {} failed: {}'.format(theme, e))
        for state in states:
            index = next(i for i, s in enumerate(STATES) if s['name'] == state['name'])
            name = shot_name(index, state)
            path = out / theme / name
            entry = {'name': state['name'], 'title': state['title'], 'theme': theme}
            started = time.time()
            try:
                box, notes = runner.run(state, theme, path)
                entry.update(status='ok' if path.is_file() else 'error', file=name,
                             size='{}x{}'.format(box[2] - box[0], box[3] - box[1]),
                             notes=notes)
                if not path.is_file():
                    entry['error'] = 'no PNG written'
                    entry.pop('file')
            except Exception as e:  # pylint: disable=broad-except
                traceback.print_exc()
                entry.update(status='error', error='{}: {}'.format(type(e).__name__, e)[:500])
            entry['seconds'] = round(time.time() - started, 1)
            log('[ui-shots] {} {}: {}{}'.format(theme, state['name'], entry['status'],
                                                ' ({})'.format(entry['error'])
                                                if entry.get('error') else ''))
            results.append(entry)
    return results


def write_outputs(out, results, meta):
    (out / 'results.json').write_text(json.dumps({'meta': meta, 'results': results}, indent=2),
                                      encoding='utf-8')
    (out / 'index.html').write_text(contact_sheet(results, meta), encoding='utf-8')
    summary = summarize(results, meta)
    (out / 'summary.md').write_text(summary, encoding='utf-8')
    print(summary)
    step_summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if step_summary:
        with open(step_summary, 'a', encoding='utf-8') as f:
            f.write(summary)


def main(argv=None, desktop_factory=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--artifact-dir', help='downloaded orbverse-x64 artifact folder')
    parser.add_argument('--exe', help='chrome.exe (instead of --artifact-dir)')
    parser.add_argument('--out', default='ui-shots')
    parser.add_argument('--themes', default=','.join(THEMES), help='dark,light')
    parser.add_argument('--only', default='', help='comma separated state names')
    args = parser.parse_args(argv)

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='orbshots-'))
    meta = {'exe': args.exe or '', 'window': '{}x{}'.format(WIDTH, HEIGHT)}
    results = []
    server = desktop = None
    old_theme = None
    try:
        themes = [t.strip() for t in args.themes.split(',') if t.strip()]
        bad = [t for t in themes if t not in THEMES]
        if bad:
            raise ValueError('unknown theme(s): ' + ', '.join(bad))
        states = select_states(args.only)
        exe = args.exe
        if not exe:
            exe, _ = smoke_test.unpack(args.artifact_dir, work)
        meta['exe'] = str(exe)
        if desktop_factory is None and os.name != 'nt':
            raise RuntimeError('ui_shots.py needs Windows (real window capture)')
        desktop = (desktop_factory or WindowsDesktop)()
        size = desktop.screen_size()
        meta['screen'] = '{}x{}'.format(*size)
        meta['pywinauto'] = getattr(desktop, 'pywinauto', False)
        if size[0] < WIDTH or size[1] < HEIGHT:
            meta['warning'] = 'screen smaller than {}x{}: shots are clipped'.format(WIDTH, HEIGHT)
        desktop.set_taskbar_visible(False)
        server = PageServer()
        runner = StateRunner(desktop, exe, work, server.base)

        def before_theme(theme):
            nonlocal old_theme
            prev = desktop.set_apps_dark(theme == 'dark')
            if old_theme is None:
                old_theme = prev
            time.sleep(1)
        results = run_all(states, themes, runner, out, before_theme)
    except Exception as e:  # pylint: disable=broad-except
        traceback.print_exc()
        meta['setup_error'] = '{}: {}'.format(type(e).__name__, e)[:500]
    finally:
        if server:
            server.close()
        if desktop:
            for undo in (lambda: desktop.set_taskbar_visible(True),
                         lambda: desktop.restore_apps_theme(old_theme)):
                try:
                    undo()
                except Exception:  # pylint: disable=broad-except
                    pass
        shutil.rmtree(work, ignore_errors=True)
    write_outputs(out, results, meta)
    return 0


if __name__ == '__main__':
    sys.exit(main())
