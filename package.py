#!/usr/bin/env python3
# -*- coding: utf-8 -*-

# Copyright (c) 2018 The ungoogled-chromium Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
# Adapted for ORBVERSE from ungoogled-chromium-windows package.py
# (see ungoogled-chromium-windows/LICENSE and NOTICE). ORBVERSE changes:
# output names (orbverse_<version>_..., docs/PLAN.md D1), SHA256SUMS.txt,
# revision paths, separate chromedriver zip for benchmarking
# (docs/SPEED-PLAN.md T1), portable launcher, MSIX packages
# (docs/PACKAGING.md).
"""
ORBVERSE packaging script for Microsoft Windows
"""

import sys
if sys.version_info.major < 3:
    raise RuntimeError('Python 3 is required for this script.')

import argparse
import os
import platform
from pathlib import Path
import shutil
import hashlib
import zipfile

ROOT = Path(__file__).resolve().parent

sys.path.insert(0, str(Path(__file__).resolve().parent / 'ungoogled-chromium' / 'utils'))
import filescfg
from _common import ENCODING, get_chromium_version
sys.path.pop(0)

# Lowercase file-name prefix of every output (docs/PLAN.md D1). The stage
# action uploads build/orbverse_* (.github/actions/stage/index.js).
OUTPUT_PREFIX = 'orbverse'
PORTABLE_LAUNCHER = ROOT / 'packaging' / 'portable' / 'Orbverse Portable.cmd'


def output_name(version, kind, cpu=None, ext=''):
    """orbverse_<version>_<kind>[_<cpu>]<ext>"""
    parts = [OUTPUT_PREFIX, version, kind] + ([cpu] if cpu else [])
    return '_'.join(parts) + ext


# Switches the portable launcher must never pass (docs/SECURITY-SPEED-PLAN.md
# C8: --disable-encryption stores passwords and cookies in plain text).
FORBIDDEN_LAUNCHER_SWITCHES = ('--disable-encryption', '--no-sandbox',
                               '--disable-web-security')


def check_portable_launcher(text):
    for line in text.splitlines():
        stripped = line.strip().lower()
        if stripped.startswith('rem ') or stripped.startswith('::'):
            continue
        for switch in FORBIDDEN_LAUNCHER_SWITCHES:
            if switch in stripped:
                raise RuntimeError(
                    'portable launcher must not pass {}'.format(switch))


def _write_portable_launcher(dest_dir):
    """Copy the portable launcher with CRLF line endings (cmd.exe needs them
    for labels; git may check it out either way)."""
    text = PORTABLE_LAUNCHER.read_text(encoding='utf-8')
    check_portable_launcher(text)
    dest = Path(dest_dir) / PORTABLE_LAUNCHER.name
    dest.write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('ascii'))
    return dest


def _sha256(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            digest.update(chunk)
    return digest.hexdigest()

def _get_orbverse_version():
    version_path = Path(__file__).resolve().parent / 'orbverse_version.txt'
    return version_path.read_text(encoding=ENCODING).strip()

_cached_target_cpu = None

def _get_target_cpu(build_outputs):
    global _cached_target_cpu
    if not _cached_target_cpu:
        with open(build_outputs / 'args.gn', 'r') as f:
            args_gn_text = f.read()
            for cpu in ('x64', 'x86', 'arm64'):
                if f'target_cpu="{cpu}"' in args_gn_text:
                    _cached_target_cpu = cpu
                    break
    assert _cached_target_cpu
    return _cached_target_cpu

def main():
    """Entrypoint"""

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--cpu-arch',
        metavar='ARCH',
        default=platform.architecture()[0],
        choices=('64bit', '32bit', 'arm'),
        help=('Filter build outputs by a target CPU. '
              'This is the same as the "arch" key in FILES.cfg. '
              'Default (from platform.architecture()): %(default)s'))
    parser.add_argument('--no-msix', action='store_true',
                        help='Do not build the MSIX packages')
    args = parser.parse_args()

    build_outputs = Path('build/src/out/Default')

    version = _get_orbverse_version()
    if not version.startswith(get_chromium_version() + '-'):
        raise RuntimeError('orbverse_version.txt ({}) does not match Chromium {}'.format(
            version, get_chromium_version()))
    cpu = _get_target_cpu(build_outputs)
    installer = Path('build') / output_name(version, 'installer', cpu, '.exe')
    shutil.copyfile('build/src/out/Default/mini_installer.exe', installer)

    timestamp = None
    try:
        with open('build/src/build/util/LASTCHANGE.committime', 'r') as ct:
            timestamp = int(ct.read())
    except FileNotFoundError:
        pass

    output = Path('build') / output_name(version, 'portable', cpu, '.zip')

    excluded_files = set([
        Path('mini_installer.exe'),
        Path('mini_installer_exe_version.rc'),
        Path('setup.exe'),
        Path('chrome.packed.7z'),
    ])
    package_files = list(filescfg.filescfg_generator(
        Path('build/src/chrome/tools/build/win/FILES.cfg'),
        build_outputs, args.cpu_arch, excluded_files))
    launcher_dir = Path('build/portable_launcher')
    launcher_dir.mkdir(parents=True, exist_ok=True)
    launcher = _write_portable_launcher(launcher_dir)
    filescfg.create_archive(
        package_files, (launcher,), build_outputs, output, timestamp)

    # chromedriver.exe (built by `ninja ... chromedriver`) in its own zip, for
    # the benchmark workflow (docs/SPEED-PLAN.md section 9, T1). Not part of the
    # user-facing packages. Missing file = warning, never a failed build.
    packages = [installer, output]
    chromedriver = build_outputs / 'chromedriver.exe'
    if chromedriver.exists():
        driver_zip = Path('build') / output_name(version, 'chromedriver', cpu, '.zip')
        with zipfile.ZipFile(driver_zip, 'w', zipfile.ZIP_DEFLATED) as zf:
            zf.write(chromedriver, 'chromedriver.exe')
        packages.append(driver_zip)
    else:
        print('WARNING: {} not found; chromedriver zip not created'.format(chromedriver))

    # MSIX for the Microsoft Store (docs/PACKAGING.md). A failure here must
    # not throw away a multi-day build: it is reported as a GitHub warning and
    # the installer and zip are still uploaded, unless ORBVERSE_MSIX_REQUIRED=1.
    if args.no_msix:
        print('MSIX packaging skipped (--no-msix)')
    else:
        try:
            sys.path.insert(0, str(ROOT / 'packaging' / 'msix'))
            import build_msix  # pylint: disable=import-outside-toplevel
            sys.path.pop(0)
            packages += build_msix.build(
                build_outputs, package_files, Path('build'), version, cpu)
        except Exception as e:  # pylint: disable=broad-except
            if os.environ.get('ORBVERSE_MSIX_REQUIRED') == '1':
                raise
            print('::warning::MSIX packaging failed: {}'.format(e))

    lines = ['{}  {}'.format(_sha256(path), path.name) for path in packages]
    (Path('build') / output_name(version, 'SHA256SUMS', ext='.txt')).write_text(
        '\n'.join(lines) + '\n', encoding=ENCODING)

if __name__ == '__main__':
    main()
