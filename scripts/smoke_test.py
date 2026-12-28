#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Smoke test of a built Orbverse (docs/TESTING.md section 3, PLAN 9.2).

Runs on the Windows runner after the build relay (job `smoke` in
build-x64.yml), against the `orbverse-x64` artifact:

  1. launch      chrome.exe starts with a fresh temporary profile
  2. local_page  a page served from 127.0.0.1 loads
  3. example_com https://example.com loads (needs network)
  4. new_tab     chrome://new-tab-page-third-party renders the Orbverse page
  5. adblock     the bundled EasyList blocks a request on a local test page
                 (rule `/ads/banners/*$image`; the local server must never see
                 the blocked request while it sees the control image)
  6. version     chrome://version names Orbverse

Two drivers:
  * selenium  (preferred): the chromedriver.exe built with the browser
    (orbverse_*_chromedriver_x64.zip) + `pip install selenium==4.*`. Test
    tooling only; nothing of it is shipped.
  * cli       (fallback, no extra tools): one `chrome.exe --headless
    --dump-dom` / `--screenshot` run per check, same profile folder.

Screenshots, results.json and summary.md go to --out. The summary is also
appended to $GITHUB_STEP_SUMMARY. The exit code is 0 even when checks fail
(the job must never block the release); --strict returns 1 on any failure.

Usage:
  python scripts/smoke_test.py --artifact-dir dl --out smoke
  python scripts/smoke_test.py --exe path\\to\\chrome.exe --driver chromedriver.exe --out smoke
"""

import argparse
import base64
import http.server
import json
import os
import shutil
import socketserver
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import uuid
import zipfile
from pathlib import Path

PASS, FAIL, SKIP = 'pass', 'fail', 'skip'
CHECKS = ('launch', 'local_page', 'example_com', 'new_tab', 'adblock', 'version')
NTP_URL = 'chrome://new-tab-page-third-party'
VERSION_URL = 'chrome://version'
EXAMPLE_URL = 'https://example.com/'
PRODUCT = 'Orbverse'
LOCAL_TITLE = 'Orbverse smoke local page'
# Path matching the bundled EasyList rule `/ads/banners/*$image`
# (src-overlay/components/orbverse_adblock/resources/default_lists/easylist.txt).
AD_PATH = '/ads/banners/orbverse-smoke.png'
CONTROL_PATH = '/static/orbverse-smoke-control.png'
# The engine loads its lists in the background after startup (400 ms hold with
# pass-through, docs/ADBLOCK-PLAN.md), so the first page load may pass.
ADBLOCK_ATTEMPTS = 6
ADBLOCK_RETRY_DELAY = 5.0
# Switches the smoke test must never pass (it would test a weaker browser).
FORBIDDEN_SWITCHES = ('--no-sandbox', '--disable-web-security',
                      '--disable-encryption', '--disable-extensions-except')
PNG_1X1 = base64.b64decode(
    'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==')


# --- pure helpers (unit-tested in test_smoke_test.py) -----------------------

def common_switches(profile_dir):
    return [
        '--user-data-dir=' + str(profile_dir),
        '--no-first-run',
        '--no-default-browser-check',
        '--disable-background-timer-throttling',
        '--window-size=1280,900',
        '--lang=en-US',
    ]


def check_switches(switches):
    for switch in switches:
        for bad in FORBIDDEN_SWITCHES:
            if switch == bad or switch.startswith(bad + '='):
                raise ValueError('smoke test must not pass ' + bad)
    return switches


def cli_command(exe, profile_dir, url, mode, screenshot=None):
    """chrome.exe command line for the cli driver; mode: dump-dom|screenshot."""
    cmd = [str(exe), '--headless'] + common_switches(profile_dir) + [
        '--virtual-time-budget=10000']
    if mode == 'dump-dom':
        cmd.append('--dump-dom')
    elif mode == 'screenshot':
        cmd.append('--screenshot=' + str(screenshot))
    else:
        raise ValueError(mode)
    cmd.append(url)
    check_switches(cmd[1:])
    return cmd


def find_one(folder, pattern):
    """First file matching pattern (recursive, sorted), or None."""
    matches = sorted(Path(folder).rglob(pattern)) if folder and Path(folder).is_dir() else []
    return matches[0] if matches else None


def adblock_verdict(hits, nonce):
    """hits: request paths (with query) the local server saw.
    Returns PASS (control loaded, ad never requested), FAIL (ad requested),
    or None (control not seen yet: inconclusive)."""
    tag = 'n=' + nonce
    ad = any(h.startswith(AD_PATH) and tag in h for h in hits)
    control = any(h.startswith(CONTROL_PATH) and tag in h for h in hits)
    if ad:
        return FAIL
    if control:
        return PASS
    return None


def adblock_page(nonce):
    return ('<!doctype html><meta charset="utf-8"><title>adblock {n}</title>'
            '<p>Orbverse ad blocker smoke test</p>'
            '<img id="control" src="{c}?n={n}" width="40" height="40">'
            '<img id="ad" src="{a}?n={n}" width="40" height="40">'
            '<script>window.__orb={{}};'
            'for(const id of ["control","ad"]){{const i=document.getElementById(id);'
            'i.onload=()=>window.__orb[id]="load";i.onerror=()=>window.__orb[id]="error";}}'
            '</script>').format(n=nonce, c=CONTROL_PATH, a=AD_PATH)


def local_page():
    return ('<!doctype html><meta charset="utf-8"><title>{t}</title>'
            '<h1 id="ok">Local page OK</h1>'
            '<script>document.body.dataset.js="1"</script>').format(t=LOCAL_TITLE)


def text_has_product(text):
    return PRODUCT.lower() in (text or '').lower()


def ntp_ok(dom_or_flags):
    """dom_or_flags: page HTML (cli) or {'page': bool, 'searchBox': int} (selenium)."""
    if isinstance(dom_or_flags, dict):
        return bool(dom_or_flags.get('page')) and dom_or_flags.get('searchBox', 0) > 0
    html = dom_or_flags or ''
    return 'id="page"' in html and 'id="searchBox"' in html


def summarize(results, driver_name, exe):
    icon = {PASS: 'PASS', FAIL: 'FAIL', SKIP: 'SKIP'}
    failed = [r for r in results if r['status'] == FAIL]
    lines = ['## Orbverse smoke test', '',
             '{} of {} checks passed (driver: {}). Screenshots: artifact `orbverse-smoke`.'.format(
                 sum(r['status'] == PASS for r in results), len(results), driver_name),
             'Informational only: a failure here never blocks the build or the release.', '',
             '| Check | Result | Detail |', '|---|---|---|']
    for r in results:
        detail = str(r.get('detail', '')).replace('|', '\\|').replace('\n', ' ')[:300]
        lines.append('| {} | {} | {} |'.format(r['name'], icon[r['status']], detail))
    lines += ['', 'Binary: `{}`'.format(exe)]
    if failed:
        lines += ['', '**Failed:** ' + ', '.join(r['name'] for r in failed)]
    return '\n'.join(lines) + '\n'


# --- local test server ------------------------------------------------------

class TestServer:
    """127.0.0.1 server for the local pages; records every request path."""

    def __init__(self):
        self.hits = []
        self._lock = threading.Lock()
        self.pages = {'/index.html': local_page()}
        outer = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_GET(self):  # noqa: N802
                with outer._lock:
                    outer.hits.append(self.path)
                path = self.path.split('?', 1)[0]
                if path.endswith('.png'):
                    body, ctype = PNG_1X1, 'image/png'
                elif path in outer.pages:
                    body, ctype = outer.pages[path].encode('utf-8'), 'text/html; charset=utf-8'
                else:
                    self.send_error(404)
                    return
                self.send_response(200)
                self.send_header('Content-Type', ctype)
                self.send_header('Cache-Control', 'no-store')
                self.send_header('Content-Length', str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *args):
                pass

        self._server = socketserver.ThreadingTCPServer(('127.0.0.1', 0), Handler)
        self._server.daemon_threads = True
        self.base = 'http://127.0.0.1:{}'.format(self._server.server_address[1])
        threading.Thread(target=self._server.serve_forever, daemon=True).start()

    def snapshot(self):
        with self._lock:
            return list(self.hits)

    def close(self):
        self._server.shutdown()
        self._server.server_close()


# --- drivers ----------------------------------------------------------------

class SeleniumDriver:
    name = 'selenium'

    def __init__(self, exe, driver, profile, headed=False):
        from selenium import webdriver  # pylint: disable=import-outside-toplevel
        from selenium.webdriver.chrome.service import Service  # pylint: disable=import-outside-toplevel
        options = webdriver.ChromeOptions()
        options.binary_location = str(exe)
        switches = common_switches(profile) + ([] if headed else ['--headless=new'])
        for switch in check_switches(switches):
            options.add_argument(switch)
        options.add_experimental_option('excludeSwitches', ['enable-automation'])
        self.d = webdriver.Chrome(service=Service(str(driver)), options=options)
        self.d.set_page_load_timeout(60)
        self.version = self.d.capabilities.get('browserVersion', '?')

    def goto(self, url):
        self.d.get(url)

    def js(self, script):
        return self.d.execute_script(script)

    def wait_js(self, script, timeout=20):
        end = time.time() + timeout
        value = None
        while time.time() < end:
            value = self.js(script)
            if value:
                return value
            time.sleep(0.5)
        return value

    def title(self):
        return self.d.title

    def body_text(self):
        return self.js('return document.body ? document.body.innerText : ""')

    def screenshot(self, path):
        self.d.save_screenshot(str(path))

    def close(self):
        try:
            self.d.quit()
        except Exception:  # pylint: disable=broad-except
            pass


class CliDriver:
    name = 'cli'

    def __init__(self, exe, profile, timeout=90):
        self.exe, self.profile, self.timeout = exe, profile, timeout
        self.version = '?'

    def run(self, url, mode, screenshot=None):
        cmd = cli_command(self.exe, self.profile, url, mode, screenshot)
        proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        try:
            out, err = proc.communicate(timeout=self.timeout)
        except subprocess.TimeoutExpired:
            kill_tree(proc)
            raise TimeoutError('{} did not exit within {} s'.format(mode, self.timeout))
        return proc.returncode, out.decode('utf-8', 'replace'), err.decode('utf-8', 'replace')

    def dom(self, url):
        code, out, err = self.run(url, 'dump-dom')
        if code != 0:
            raise RuntimeError('exit {}: {}'.format(code, err.strip()[-300:]))
        return out

    def screenshot_url(self, url, path):
        self.run(url, 'screenshot', screenshot=Path(path).resolve())

    def close(self):
        pass


def kill_tree(proc):
    if os.name == 'nt':
        subprocess.run(['taskkill', '/T', '/F', '/PID', str(proc.pid)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    else:
        proc.kill()
    proc.wait()


# --- checks -----------------------------------------------------------------

def _shot(drv, out, name, url=None):
    path = out / '{}.png'.format(name)
    try:
        if isinstance(drv, SeleniumDriver):
            drv.screenshot(path)
        else:
            drv.screenshot_url(url, path)
        return path.name if path.exists() else None
    except Exception:  # pylint: disable=broad-except
        return None


def _adblock_loop(server, load):
    """load(nonce) -> extra detail text. Returns (verdict, detail)."""
    verdict, detail = None, ''
    for attempt in range(1, ADBLOCK_ATTEMPTS + 1):
        nonce = uuid.uuid4().hex[:12]
        extra = load(nonce)
        verdict = adblock_verdict(server.snapshot(), nonce)
        detail = 'attempt {}: {}{} request seen: {}'.format(
            attempt, extra, AD_PATH, verdict == FAIL)
        if verdict == PASS:
            break
        time.sleep(ADBLOCK_RETRY_DELAY)
    return verdict, detail


def selenium_checks(drv, server, out):
    """Check name -> function returning (status, detail[, screenshot])."""
    def launch():
        return PASS, 'browser {} started'.format(drv.version)

    def local():
        drv.goto(server.base + '/index.html')
        ok = drv.title() == LOCAL_TITLE and drv.wait_js('return document.body.dataset.js', 5)
        return (PASS if ok else FAIL, 'title: {!r}'.format(drv.title()),
                _shot(drv, out, '2-local_page'))

    def example():
        try:
            drv.goto(EXAMPLE_URL)
        except Exception as e:  # pylint: disable=broad-except
            return (FAIL, 'load error: {}'.format(e).splitlines()[0],
                    _shot(drv, out, '3-example_com'))
        ok = 'Example Domain' in drv.title()
        return (PASS if ok else FAIL, 'title: {!r}'.format(drv.title()),
                _shot(drv, out, '3-example_com'))

    def new_tab():
        drv.goto(NTP_URL)
        flags = drv.wait_js(
            'const s=document.getElementById("searchBox");'
            'return (document.getElementById("page") && s && s.childElementCount>0)'
            ' ? {page: true, searchBox: s.childElementCount} : null', 20) or {}
        return (PASS if ntp_ok(flags) else FAIL,
                'title {!r}, #page {}, #searchBox children {}'.format(
                    drv.title(), bool(flags.get('page')), flags.get('searchBox', 0)),
                _shot(drv, out, '4-new_tab'))

    def adblock():
        def load(nonce):
            server.pages['/adblock.html'] = adblock_page(nonce)
            drv.goto(server.base + '/adblock.html')
            state = drv.wait_js('return (window.__orb && window.__orb.control && window.__orb.ad)'
                                ' ? window.__orb : null', 10) or {}
            return 'control {}, ad image {}; '.format(state.get('control'), state.get('ad'))
        verdict, detail = _adblock_loop(server, load)
        return PASS if verdict == PASS else FAIL, detail, _shot(drv, out, '5-adblock')

    def version():
        drv.goto(VERSION_URL)
        text = drv.body_text() or ''
        first = next((l for l in text.splitlines() if text_has_product(l)), text[:120])
        return (PASS if text_has_product(text) else FAIL, first.strip()[:200],
                _shot(drv, out, '6-version'))

    return dict(zip(CHECKS, (launch, local, example, new_tab, adblock, version)))


def cli_checks(drv, server, out):
    """Check name -> function returning (status, detail[, screenshot])."""
    def launch():
        dom = drv.dom('about:blank')
        return PASS if '<html' in dom.lower() else FAIL, 'headless run exited 0'

    def local():
        url = server.base + '/index.html'
        dom = drv.dom(url)
        ok = LOCAL_TITLE in dom and 'data-js="1"' in dom
        return (PASS if ok else FAIL, 'title found: {}'.format(LOCAL_TITLE in dom),
                _shot(drv, out, '2-local_page', url))

    def example():
        dom = drv.dom(EXAMPLE_URL)
        return (PASS if 'Example Domain' in dom else FAIL,
                '"Example Domain" in page: {}'.format('Example Domain' in dom),
                _shot(drv, out, '3-example_com', EXAMPLE_URL))

    def new_tab():
        dom = drv.dom(NTP_URL)
        return (PASS if ntp_ok(dom) else FAIL,
                '#page and #searchBox in DOM: {}'.format(ntp_ok(dom)),
                _shot(drv, out, '4-new_tab', NTP_URL))

    def adblock():
        def load(nonce):
            server.pages['/adblock.html'] = adblock_page(nonce)
            drv.dom(server.base + '/adblock.html')
            return ''
        verdict, detail = _adblock_loop(server, load)
        return (PASS if verdict == PASS else FAIL, detail,
                _shot(drv, out, '5-adblock', server.base + '/adblock.html'))

    def version():
        dom = drv.dom(VERSION_URL)
        return (PASS if text_has_product(dom) else FAIL,
                '"{}" on chrome://version: {}'.format(PRODUCT, text_has_product(dom)),
                _shot(drv, out, '6-version', VERSION_URL))

    return dict(zip(CHECKS, (launch, local, example, new_tab, adblock, version)))


def run_checks(checks, res):
    """Run every check; an exception fails that check only. A failed launch
    skips the rest (nothing to test)."""
    for name in CHECKS:
        try:
            res[name] = checks[name]()
        except Exception as e:  # pylint: disable=broad-except
            traceback.print_exc()
            msg = str(e).strip().splitlines()[0][:250] if str(e).strip() else type(e).__name__
            res[name] = (FAIL, 'error: ' + msg)
        if name == 'launch' and res[name][0] != PASS:
            break


def to_results(res):
    results = []
    for name in CHECKS:
        if name not in res:
            results.append({'name': name, 'status': SKIP, 'detail': 'not run'})
            continue
        status, detail, *rest = res[name]
        entry = {'name': name, 'status': status, 'detail': detail}
        if rest and rest[0]:
            entry['screenshot'] = rest[0]
        results.append(entry)
    return results


# --- setup and main ---------------------------------------------------------

def unpack(artifact_dir, work):
    """Unzip the portable and chromedriver zips; return (chrome.exe, chromedriver.exe|None)."""
    portable = find_one(artifact_dir, 'orbverse_*_portable_*.zip')
    if not portable:
        raise FileNotFoundError('no orbverse_*_portable_*.zip in ' + str(artifact_dir))
    with zipfile.ZipFile(portable) as zf:
        zf.extractall(work / 'browser')
    exe = find_one(work / 'browser', 'chrome.exe')
    if not exe:
        raise FileNotFoundError('chrome.exe not found in ' + portable.name)
    driver = None
    driver_zip = find_one(artifact_dir, 'orbverse_*_chromedriver_*.zip')
    if driver_zip:
        with zipfile.ZipFile(driver_zip) as zf:
            zf.extractall(work / 'driver')
        driver = find_one(work / 'driver', 'chromedriver.exe')
    return exe, driver


def selenium_available():
    try:
        import selenium  # noqa: F401  pylint: disable=import-outside-toplevel,unused-import
        return True
    except ImportError:
        return False


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--artifact-dir', help='downloaded orbverse-x64 artifact folder')
    parser.add_argument('--exe', help='chrome.exe (instead of --artifact-dir)')
    parser.add_argument('--driver', help='chromedriver.exe (optional)')
    parser.add_argument('--out', default='smoke', help='output folder')
    parser.add_argument('--force-cli', action='store_true', help='do not use selenium')
    parser.add_argument('--headed', action='store_true', help='selenium: show the window')
    parser.add_argument('--strict', action='store_true', help='exit 1 if a check fails')
    args = parser.parse_args(argv)

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='orbsmoke-'))
    profile = work / 'profile'
    res, driver_name, exe, notes = {}, 'none', args.exe, []
    server = drv = None
    try:
        driver = args.driver
        if not exe:
            exe, found = unpack(args.artifact_dir, work)
            driver = driver or found
        use_selenium = not args.force_cli and driver and selenium_available()
        if not use_selenium and not args.force_cli:
            notes.append('selenium or chromedriver missing: cli driver used')
        server = TestServer()
        if use_selenium:
            try:
                drv = SeleniumDriver(exe, driver, profile, args.headed)
            except Exception as e:  # pylint: disable=broad-except
                notes.append('selenium launch failed ({}); cli driver used'.format(
                    str(e).splitlines()[0][:200]))
                drv = None
        if drv is None:
            drv = CliDriver(exe, profile)
        driver_name = drv.name
        make = selenium_checks if isinstance(drv, SeleniumDriver) else cli_checks
        run_checks(make(drv, server, out), res)
    except Exception as e:  # pylint: disable=broad-except
        traceback.print_exc()
        res['launch'] = (FAIL, 'setup error: {}'.format(e))
    finally:
        if drv:
            drv.close()
        if server:
            server.close()

    results = to_results(res)
    summary = summarize(results, driver_name, exe)
    if notes:
        summary += '\n' + '\n'.join('Note: ' + n for n in notes) + '\n'
    (out / 'results.json').write_text(json.dumps(
        {'driver': driver_name, 'exe': str(exe), 'notes': notes, 'results': results},
        indent=2), encoding='utf-8')
    (out / 'summary.md').write_text(summary, encoding='utf-8')
    print(summary)
    step_summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if step_summary:
        with open(step_summary, 'a', encoding='utf-8') as f:
            f.write(summary)
    shutil.rmtree(work, ignore_errors=True)
    failed = any(r['status'] != PASS for r in results)
    return 1 if (args.strict and failed) else 0


if __name__ == '__main__':
    sys.exit(main())
