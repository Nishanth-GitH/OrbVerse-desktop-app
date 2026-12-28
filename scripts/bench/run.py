#!/usr/bin/env python3
# Copyright (c) 2026 The Orbverse Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Run browser benchmarks on a Windows runner (docs/SPEED-PLAN.md section 9).

Used by .github/workflows/bench-x64.yml (scripts/gen_workflow.py). Drives each
browser with chromedriver (Selenium), one fresh profile per run, browsers
interleaved (A B C A B C ...) so drift on the VM hits all of them equally.
Benchmarks are served from local directories (no internet in the loop).

Suites:
  speedometer  Speedometer 3.1 served from --speedometer DIR
  jetstream    JetStream 3 served from --jetstream DIR
  startup      warm start: launch, read Startup.* histograms locally
  memory       open --pages URLs, wait, sum private working set (USS)

Browser spec (repeatable --browser):
  name=orbverse,binary=C:\\o\\chrome.exe,driver=C:\\o\\chromedriver.exe,flags=--foo --bar
  optional localstate=FILE: copied to the fresh profile as "Local State"
  before launch (e.g. {"orbverse": {"adblock": {"enabled": false}}} for the
  adblock-off variant; pref name from docs/ADBLOCK-PLAN.md).
Output: one JSON file with every sample plus an environment record.

Needs: Python 3.10+, `pip install selenium==4.* psutil`.
[U] Result extraction from the Speedometer/JetStream pages uses their DOM
summary elements; re-check the selectors when the pinned suite version
changes (the script fails loudly if it cannot find a score).
"""

import argparse
import http.server
import json
import platform
import re
import shutil
import socketserver
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

COMMON_FLAGS = ['--no-first-run', '--no-default-browser-check',
                '--disable-background-networking', '--disable-component-update',
                '--window-size=1280,900']

# Score readers: JS returning a number or null while the run is going.
SPEEDOMETER_JS = r'''
  const el = document.querySelector('#result-number');
  if (el && el.textContent.trim() && document.querySelector('#summary.selected, #summary:not([hidden])')) {
    const v = parseFloat(el.textContent); return isNaN(v) ? null : v; }
  return null;'''
JETSTREAM_JS = r'''
  const el = document.querySelector('#result-summary .score');
  if (el && el.textContent.trim()) { const v = parseFloat(el.textContent); return isNaN(v) ? null : v; }
  return null;'''
JETSTREAM_START_JS = r'''
  if (window.JetStream && typeof JetStream.start === 'function') { JetStream.start(); return true; }
  const b = document.querySelector('#status a, .button, #start'); if (b) { b.click(); return true; }
  return false;'''


def parse_browser(spec):
    out = {'flags': []}
    for part in re.split(r',(?=\w+=)', spec):
        key, _, value = part.partition('=')
        out[key.strip()] = value.split() if key.strip() == 'flags' else value.strip()
    for key in ('name', 'binary', 'driver'):
        if not out.get(key):
            raise SystemExit('--browser needs {}=: {}'.format(key, spec))
    return out


def serve(dirs):
    """Serve {url_prefix: dir} on 127.0.0.1; return the base URL."""
    class Handler(http.server.SimpleHTTPRequestHandler):
        def translate_path(self, path):
            for prefix, root in dirs.items():
                if path.startswith('/' + prefix + '/'):
                    rel = path[len(prefix) + 2:].split('?', 1)[0].split('#', 1)[0]
                    return str(Path(root) / (rel or 'index.html'))
            return str(Path(tempfile.gettempdir()) / '__none__')

        def log_message(self, *args):
            pass

    server = socketserver.ThreadingTCPServer(('127.0.0.1', 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return 'http://127.0.0.1:{}'.format(server.server_address[1])


def make_driver(browser, profile):
    from selenium import webdriver
    from selenium.webdriver.chrome.service import Service
    options = webdriver.ChromeOptions()
    options.binary_location = browser['binary']
    for flag in COMMON_FLAGS + ['--user-data-dir=' + str(profile)] + browser['flags']:
        options.add_argument(flag)
    options.add_experimental_option('excludeSwitches', ['enable-automation'])
    return webdriver.Chrome(service=Service(browser['driver']), options=options)


def wait_js(driver, script, timeout):
    end = time.time() + timeout
    while time.time() < end:
        value = driver.execute_script(script)
        if value is not None:
            return value
        time.sleep(2)
    raise TimeoutError('no result after {} s'.format(timeout))


def run_speedometer(driver, base, args):
    driver.get('{}/speedometer/index.html?iterationCount={}&startAutomatically=true'.format(
        base, args.speedometer_iterations))
    return {'score': wait_js(driver, 'return (function(){' + SPEEDOMETER_JS + '})()', 1800)}


def run_jetstream(driver, base, args):
    driver.get('{}/jetstream/index.html'.format(base))
    wait_js(driver, 'return document.readyState === "complete" ? true : null', 120)
    time.sleep(5)
    if not driver.execute_script('return (function(){' + JETSTREAM_START_JS + '})()'):
        raise RuntimeError('could not start JetStream')
    return {'score': wait_js(driver, 'return (function(){' + JETSTREAM_JS + '})()', 3600)}


def read_histogram_mean(driver, name):
    driver.get('chrome://histograms/#' + name)
    time.sleep(2)
    text = driver.find_element('tag name', 'body').text
    m = re.search(re.escape(name) + r'.*?mean\s*=\s*([\d.]+)', text, re.S)
    return float(m.group(1)) if m else None


def run_startup(driver, base, args):
    # The driver already launched the browser with a fresh profile. Chromium
    # records Startup.* histograms locally even with metrics reporting off.
    time.sleep(5)
    out = {}
    for name in ('Startup.FirstWebContents.NonEmptyPaint3',
                 'Startup.BrowserWindow.FirstPaint'):
        out[name] = read_histogram_mean(driver, name)
    if not any(v is not None for v in out.values()):
        raise RuntimeError('no Startup.* histogram found (names changed?)')
    return out


def browser_uss(binary):
    import psutil
    target = str(Path(binary).resolve()).lower()
    total = 0
    for proc in psutil.process_iter(['exe']):
        try:
            if (proc.info['exe'] or '').lower() == target:
                total += proc.memory_full_info().uss
        except (psutil.NoSuchProcess, psutil.AccessDenied):
            continue
    return total


def run_memory(driver, base, args, browser):
    pages = [line.strip() for line in Path(args.pages).read_text().splitlines()
             if line.strip() and not line.startswith('#')]
    for i, url in enumerate(pages):
        if i:
            driver.switch_to.new_window('tab')
        driver.get(url.replace('{base}', base))
    time.sleep(args.memory_settle)
    return {'tabs': len(pages), 'uss_bytes': browser_uss(browser['binary'])}


def environment(browsers):
    env = {'platform': platform.platform(), 'python': sys.version.split()[0],
           'time_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}
    if sys.platform == 'win32':
        ps = ('Get-CimInstance Win32_Processor | Select-Object -First 1 Name,NumberOfCores,'
              'NumberOfLogicalProcessors | ConvertTo-Json; '
              '(Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory')
        env['hardware'] = subprocess.run(['powershell', '-NoProfile', '-Command', ps],
                                         capture_output=True, text=True).stdout
    env['browsers'] = {}
    for b in browsers:
        version = subprocess.run(['powershell', '-NoProfile', '-Command',
                                  '(Get-Item "{}").VersionInfo.ProductVersion'.format(b['binary'])],
                                 capture_output=True, text=True).stdout.strip() \
            if sys.platform == 'win32' else '?'
        env['browsers'][b['name']] = {'binary': b['binary'], 'version': version,
                                      'flags': b['flags']}
    return env


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--browser', action='append', required=True, type=parse_browser)
    parser.add_argument('--suite', action='append', required=True,
                        choices=['speedometer', 'jetstream', 'startup', 'memory'])
    parser.add_argument('--rounds', type=int, default=5, help='interleaved rounds')
    parser.add_argument('--speedometer', type=Path, help='Speedometer 3.1 checkout')
    parser.add_argument('--speedometer-iterations', type=int, default=10)
    parser.add_argument('--jetstream', type=Path, help='JetStream 3 checkout')
    parser.add_argument('--pages', type=Path, help='memory suite: one URL per line')
    parser.add_argument('--memory-settle', type=int, default=60)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()

    dirs = {}
    if args.speedometer:
        dirs['speedometer'] = args.speedometer
    if args.jetstream:
        dirs['jetstream'] = args.jetstream
    base = serve(dirs)
    runners = {'speedometer': run_speedometer, 'jetstream': run_jetstream,
               'startup': run_startup}
    result = {'env': environment(args.browser), 'samples': []}

    for suite in args.suite:
        for rnd in range(args.rounds):
            order = args.browser if rnd % 2 == 0 else list(reversed(args.browser))
            for browser in order:
                profile = Path(tempfile.mkdtemp(prefix='bench-profile-'))
                sample = {'suite': suite, 'browser': browser['name'], 'round': rnd}
                driver = None
                try:
                    if browser.get('localstate'):
                        shutil.copyfile(browser['localstate'], profile / 'Local State')
                    driver = make_driver(browser, profile)
                    if suite == 'memory':
                        sample.update(run_memory(driver, base, args, browser))
                    else:
                        sample.update(runners[suite](driver, base, args))
                except Exception as exc:  # keep going; failures are reported
                    sample['error'] = '{}: {}'.format(type(exc).__name__, exc)
                finally:
                    if driver:
                        driver.quit()
                    time.sleep(3)
                    shutil.rmtree(profile, ignore_errors=True)
                print(json.dumps(sample), flush=True)
                result['samples'].append(sample)
                args.out.write_text(json.dumps(result, indent=1), encoding='utf-8')
    errors = [s for s in result['samples'] if 'error' in s]
    print('{} samples, {} errors -> {}'.format(len(result['samples']), len(errors), args.out))
    return 1 if errors and len(errors) == len(result['samples']) else 0


if __name__ == '__main__':
    sys.exit(main())
