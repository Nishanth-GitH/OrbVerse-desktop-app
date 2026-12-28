#!/usr/bin/env python3
# Copyright (c) 2026 The ORBVERSE Project. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Build the Orbverse MSIX packages from the built browser files (Windows).

Called by package.py in the final build stage. Writes:
  build/orbverse_<v>_store_x64.msix       unsigned, for Partner Center upload
                                          (the Store signs it)
  build/orbverse_<v>_testsigned_x64.msix  same package signed with a throwaway
  build/orbverse_<v>_testsigned.cer       self-signed certificate, for local
                                          testing only (docs/PACKAGING.md)

Package layout:
  AppxManifest.xml, resources.pri, Assets\\*.png   (package root)
  Orbverse\\chrome.exe ...                          (the portable file set)

Needs the Windows SDK (makeappx.exe, makepri.exe, signtool.exe); the
windows-2022 runner has it. The pure functions (version mapping, manifest
rendering, identity) are tested on Linux by scripts/test_packaging.py.

Identity values (Partner Center > Product identity) come from environment
variables, else from packaging/msix/identity.json (placeholders):
  ORBVERSE_MSIX_IDENTITY_NAME, ORBVERSE_MSIX_PUBLISHER,
  ORBVERSE_MSIX_PUBLISHER_DISPLAY_NAME
Other switches: ORBVERSE_MSIX_TESTSIGN=0 skips the test-signed variant;
ORBVERSE_WINSDK_BIN=<dir with makeappx.exe> overrides the SDK lookup.
"""

import json
import os
import re
import secrets
import shutil
import subprocess
import tempfile
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent
TEMPLATE = HERE / 'AppxManifest.xml.in'
IDENTITY_FILE = HERE / 'identity.json'
ASSETS = HERE / 'Assets'
APP_DIR = 'Orbverse'

# Must equal toast_activator_clsid in
# patches/orbverse/branding/0003-install-modes-names.patch (tested).
TOAST_ACTIVATOR_CLSID = '9FD83E14-8E3C-4D5B-8811-09E44239134C'

# Build outputs that are useless (or misleading) inside the package: Windows
# services need a system-level install, which Orbverse does not support.
EXCLUDED_FROM_MSIX = {
    'elevation_service.exe',
    'elevated_tracing_service.exe',
}

ENV_KEYS = {
    'name': 'ORBVERSE_MSIX_IDENTITY_NAME',
    'publisher': 'ORBVERSE_MSIX_PUBLISHER',
    'publisher_display_name': 'ORBVERSE_MSIX_PUBLISHER_DISPLAY_NAME',
}
_NAME_RE = re.compile(r'^[A-Za-z0-9.\-]{3,50}$')
_VERSION_RE = re.compile(r'^(\d+)\.(\d+)\.(\d+)\.(\d+)-orb(\d+)$')


class MsixError(RuntimeError):
    pass


def msix_version(orbverse_version):
    """Map '159.0.8154.112-orb1' to the MSIX version '159.8154.11201.0'.

    MSIX versions have four 16-bit parts and the Store reserves the last one
    (must be 0). Chromium's minor part is always 0, so: major, build,
    patch * 100 + Orbverse revision, 0. Monotonic as long as the Orbverse
    revision stays below 100 and the patch below 655.
    """
    m = _VERSION_RE.match(orbverse_version)
    if not m:
        raise MsixError('Unexpected Orbverse version: {!r}'.format(orbverse_version))
    major, minor, build, patch, orb = (int(x) for x in m.groups())
    if minor != 0:
        raise MsixError('Chromium minor version is not 0: {}'.format(orbverse_version))
    if orb >= 100:
        raise MsixError('Orbverse revision must be below 100: {}'.format(orbverse_version))
    third = patch * 100 + orb
    for part in (major, build, third):
        if part > 65535:
            raise MsixError('MSIX version part over 65535: {}'.format(orbverse_version))
    return '{}.{}.{}.0'.format(major, build, third)


def load_identity(environ=None):
    environ = os.environ if environ is None else environ
    defaults = json.loads(IDENTITY_FILE.read_text(encoding='utf-8'))
    identity = dict(defaults)
    for key, env in ENV_KEYS.items():
        value = environ.get(env, '').strip()
        if value:
            identity[key] = value
    if not _NAME_RE.match(identity['name']):
        raise MsixError('Invalid MSIX identity name: {!r}'.format(identity['name']))
    if not identity['publisher'].startswith('CN='):
        raise MsixError('MSIX publisher must be a distinguished name starting '
                        'with CN=: {!r}'.format(identity['publisher']))
    identity['placeholder'] = (identity['name'] == defaults['name'] or
                               identity['publisher'] == defaults['publisher'])
    return identity


def render_manifest(identity, version, arch='x64', template=None):
    text = TEMPLATE.read_text(encoding='utf-8') if template is None else template
    attr = {'"': '&quot;'}
    values = {
        'IDENTITY_NAME': escape(identity['name'], attr),
        'PUBLISHER': escape(identity['publisher'], attr),
        'PUBLISHER_DISPLAY_NAME': escape(identity['publisher_display_name']),
        'VERSION': version,
        'ARCH': arch,
        'APP_DIR': APP_DIR,
        'TOAST_CLSID': TOAST_ACTIVATOR_CLSID,
    }
    for key, value in values.items():
        text = text.replace('@{}@'.format(key), value)
    left = re.findall(r'@[A-Z_]+@', text)
    if left:
        raise MsixError('Unreplaced manifest markers: {}'.format(sorted(set(left))))
    return text


def find_sdk_tool(name, environ=None):
    environ = os.environ if environ is None else environ
    override = environ.get('ORBVERSE_WINSDK_BIN')
    if override:
        tool = Path(override) / name
        if tool.exists():
            return tool
        raise MsixError('{} not found in ORBVERSE_WINSDK_BIN={}'.format(name, override))
    roots = []
    for var in ('ProgramFiles(x86)', 'ProgramFiles'):
        if environ.get(var):
            roots.append(Path(environ[var]) / 'Windows Kits' / '10' / 'bin')

    def version_key(path):
        return tuple(int(x) for x in path.parent.parent.name.split('.'))

    for root in roots:
        found = [p for p in root.glob('10.*/x64/' + name)
                 if re.match(r'^10(\.\d+)+$', p.parent.parent.name)]
        if found:
            return sorted(found, key=version_key)[-1]
    found = shutil.which(name)
    if found:
        return Path(found)
    raise MsixError('{} not found (Windows SDK)'.format(name))


def _run(args, **kwargs):
    print('[orbverse-msix]', ' '.join(str(a) for a in args))
    subprocess.run([str(a) for a in args], check=True, **kwargs)


def _link_or_copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    try:
        os.link(src, dst)
    except OSError:
        shutil.copy2(src, dst)


def _stage(build_outputs, files, staging, manifest_text):
    if staging.exists():
        shutil.rmtree(staging)
    app = staging / APP_DIR
    count = 0
    for rel in files:
        rel = Path(rel)
        if rel.name in EXCLUDED_FROM_MSIX:
            continue
        src = build_outputs / rel
        if src.is_dir():
            for sub in src.rglob('*'):
                if sub.is_file():
                    _link_or_copy(sub, app / rel / sub.relative_to(src))
                    count += 1
        else:
            _link_or_copy(src, app / rel)
            count += 1
    if not (app / 'chrome.exe').exists():
        raise MsixError('chrome.exe missing from the staged files')
    if not (app / 'notification_helper.exe').exists():
        print('WARNING: notification_helper.exe missing; toast activation '
              'from Action Center will not work')
    shutil.copytree(ASSETS, staging / 'Assets')
    (staging / 'AppxManifest.xml').write_text(manifest_text, encoding='utf-8')
    print('[orbverse-msix] staged {} files in {}'.format(count, staging))


def _make_pri(staging, work):
    """resources.pri lets Windows pick the right asset scale. Without it the
    unqualified Assets\\*.png fallbacks are used (still a valid package)."""
    try:
        makepri = find_sdk_tool('makepri.exe')
        pri_root = work / 'pri'
        if pri_root.exists():
            shutil.rmtree(pri_root)
        shutil.copytree(staging / 'Assets', pri_root / 'Assets')
        shutil.copy2(staging / 'AppxManifest.xml', pri_root / 'AppxManifest.xml')
        config = work / 'priconfig.xml'
        _run([makepri, 'createconfig', '/cf', config, '/dq', 'en-GB',
              '/pv', '10.0.0', '/o'])
        _run([makepri, 'new', '/pr', pri_root, '/cf', config,
              '/mn', pri_root / 'AppxManifest.xml',
              '/of', staging / 'resources.pri', '/o'])
    except (MsixError, OSError, subprocess.CalledProcessError) as e:
        print('::warning::MSIX: resources.pri not built ({}); using '
              'unqualified assets'.format(e))
        stale = staging / 'resources.pri'
        if stale.exists():
            stale.unlink()


def _test_sign(msix, signed, cer, publisher, work):
    signtool = find_sdk_tool('signtool.exe')
    shutil.copy2(msix, signed)
    pfx = work / 'testsign.pfx'
    env = dict(os.environ)
    env.update({
        'ORB_PUBLISHER': publisher,
        'ORB_PFX': str(pfx),
        'ORB_CER': str(cer),
        'ORB_PFX_PASSWORD': secrets.token_hex(16),
    })
    script = (
        "$ErrorActionPreference = 'Stop'; "
        "$c = New-SelfSignedCertificate -Type Custom -Subject $env:ORB_PUBLISHER "
        "-KeyUsage DigitalSignature -FriendlyName 'Orbverse MSIX test signing' "
        "-CertStoreLocation 'Cert:\\CurrentUser\\My' -NotAfter (Get-Date).AddDays(30) "
        "-TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}'); "
        "$p = ConvertTo-SecureString -String $env:ORB_PFX_PASSWORD -Force -AsPlainText; "
        "Export-PfxCertificate -Cert $c -FilePath $env:ORB_PFX -Password $p | Out-Null; "
        "Export-Certificate -Cert $c -FilePath $env:ORB_CER | Out-Null; "
        "Remove-Item -Path ('Cert:\\CurrentUser\\My\\' + $c.Thumbprint)")
    try:
        _run(['powershell', '-NoProfile', '-NonInteractive', '-Command', script], env=env)
        print('[orbverse-msix] signtool sign', signed.name)
        subprocess.run([str(signtool), 'sign', '/fd', 'SHA256', '/f', str(pfx),
                        '/p', env['ORB_PFX_PASSWORD'], str(signed)], check=True)
    finally:
        if pfx.exists():
            pfx.unlink()


def build(build_outputs, files, out_dir, orbverse_version, arch='x64'):
    """Build the MSIX packages. Returns the list of files written."""
    identity = load_identity()
    if identity['placeholder']:
        print('::warning::MSIX identity uses placeholders from '
              'packaging/msix/identity.json; set the ORBVERSE_MSIX_* repository '
              'variables from Partner Center before uploading (docs/PACKAGING.md)')
    version = msix_version(orbverse_version)
    manifest = render_manifest(identity, version, arch)
    out_dir = Path(out_dir)
    work = Path(tempfile.mkdtemp(prefix='msix_work_', dir=str(out_dir)))
    written = []
    try:
        staging = work / 'staging'
        _stage(Path(build_outputs), files, staging, manifest)
        _make_pri(staging, work)
        makeappx = find_sdk_tool('makeappx.exe')
        store = out_dir / 'orbverse_{}_store_{}.msix'.format(orbverse_version, arch)
        if store.exists():
            store.unlink()
        _run([makeappx, 'pack', '/o', '/d', staging, '/p', store])
        written.append(store)
        if os.environ.get('ORBVERSE_MSIX_TESTSIGN', '1') != '0':
            signed = out_dir / 'orbverse_{}_testsigned_{}.msix'.format(
                orbverse_version, arch)
            cer = out_dir / 'orbverse_{}_testsigned.cer'.format(orbverse_version)
            try:
                _test_sign(store, signed, cer, identity['publisher'], work)
                written += [signed, cer]
            except (MsixError, OSError, subprocess.CalledProcessError) as e:
                print('::warning::MSIX: test-signed variant not built: {}'.format(e))
                for path in (signed, cer):
                    if path.exists():
                        path.unlink()
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return written
