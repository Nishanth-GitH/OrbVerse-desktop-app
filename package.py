#!/usr/bin/env python3
# -*- coding: utf-8 -*-

# Copyright (c) 2018 The ungoogled-chromium Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
# Adapted for ORBVERSE from ungoogled-chromium-windows package.py
# (see ungoogled-chromium-windows/LICENSE and NOTICE). ORBVERSE changes:
# output names (ORBVERSE_<version>_...), SHA256SUMS.txt, revision paths,
# separate chromedriver zip for benchmarking (docs/SPEED-PLAN.md T1).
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

sys.path.insert(0, str(Path(__file__).resolve().parent / 'ungoogled-chromium' / 'utils'))
import filescfg
from _common import ENCODING, get_chromium_version
sys.path.pop(0)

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
    args = parser.parse_args()

    build_outputs = Path('build/src/out/Default')

    version = _get_orbverse_version()
    if not version.startswith(get_chromium_version() + '-'):
        raise RuntimeError('orbverse_version.txt ({}) does not match Chromium {}'.format(
            version, get_chromium_version()))
    installer = Path('build/ORBVERSE_{}_installer_{}.exe'.format(
        version, _get_target_cpu(build_outputs)))
    shutil.copyfile('build/src/out/Default/mini_installer.exe', installer)

    timestamp = None
    try:
        with open('build/src/build/util/LASTCHANGE.committime', 'r') as ct:
            timestamp = int(ct.read())
    except FileNotFoundError:
        pass

    output = Path('build/ORBVERSE_{}_portable_{}.zip'.format(
        version, _get_target_cpu(build_outputs)))

    excluded_files = set([
        Path('mini_installer.exe'),
        Path('mini_installer_exe_version.rc'),
        Path('setup.exe'),
        Path('chrome.packed.7z'),
    ])
    files_generator = filescfg.filescfg_generator(
        Path('build/src/chrome/tools/build/win/FILES.cfg'),
        build_outputs, args.cpu_arch, excluded_files)
    filescfg.create_archive(
        files_generator, tuple(), build_outputs, output, timestamp)

    # chromedriver.exe (built by `ninja ... chromedriver`) in its own zip, for
    # the benchmark workflow (docs/SPEED-PLAN.md section 9, T1). Not part of the
    # user-facing packages. Missing file = warning, never a failed build.
    packages = [installer, output]
    chromedriver = build_outputs / 'chromedriver.exe'
    if chromedriver.exists():
        driver_zip = Path('build/ORBVERSE_{}_chromedriver_{}.zip'.format(
            version, _get_target_cpu(build_outputs)))
        with zipfile.ZipFile(driver_zip, 'w', zipfile.ZIP_DEFLATED) as zf:
            zf.write(chromedriver, 'chromedriver.exe')
        packages.append(driver_zip)
    else:
        print('WARNING: {} not found; chromedriver zip not created'.format(chromedriver))

    lines = []
    for path in packages:
        digest = hashlib.sha256()
        with open(path, 'rb') as f:
            for chunk in iter(lambda: f.read(1 << 20), b''):
                digest.update(chunk)
        lines.append('{}  {}'.format(digest.hexdigest(), path.name))
    Path('build/ORBVERSE_{}_SHA256SUMS.txt'.format(version)).write_text(
        '\n'.join(lines) + '\n', encoding=ENCODING)

if __name__ == '__main__':
    main()
