#!/usr/bin/env python3
# -*- coding: utf-8 -*-

# Copyright (c) 2019 The ungoogled-chromium Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
# Adapted for ORBVERSE from ungoogled-chromium-windows build.py
# (see ungoogled-chromium-windows/LICENSE and NOTICE). ORBVERSE changes:
#   * Windows glue lives in ungoogled-chromium-windows/ instead of the repo root
#   * ORBVERSE overlay + patch series applied after the Windows patches
#   * upstream patches listed in patches/skip-upstream.txt are not applied
#   * flags.orbverse.gn appended to the GN args
#   * free-disk-space reports after each stage
#   * incremental build cache metadata (scripts/build_cache.py): pristine
#     copies, domain substitution cache and manifest in build/orbverse-cache
"""
ORBVERSE (ungoogled-chromium based) build script for Microsoft Windows
"""

import sys
import time
import argparse
import json
import os
import re
import shutil
import subprocess
import ctypes
import importlib.util
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / 'ungoogled-chromium' / 'utils'))
import downloads
import domain_substitution
import prune_binaries
import patches
from _common import ENCODING, USE_REGISTRY, ExtractorEnum, get_logger
sys.path.pop(0)
sys.path.insert(0, str(Path(__file__).resolve().parent / 'scripts'))
import orbverse_patchlib
import build_cache
sys.path.pop(0)

_ROOT_DIR = Path(__file__).resolve().parent
_GLUE_DIR = _ROOT_DIR / 'ungoogled-chromium-windows'
_PATCH_BIN_RELPATH = Path('third_party/git/usr/bin/patch.exe')
_BUILD_TIMEOUT_EXIT_CODE = 124
# Lines tagged orbverse-key: ignore are CI control only (they cannot change  # orbverse-key: ignore
# compiled output): the build cache key skips them (scripts/build_cache.py).  # orbverse-key: ignore
# ninja ended with errors (CI: -k 0, every independent target was tried).  # orbverse-key: ignore
_NINJA_FAILED_EXIT_CODE = 125  # orbverse-key: ignore
# CI ninja time limit (seconds). With --ninja-deadline the limit is the time
# left until that deadline, clamped to [min, max]; without it, max.
_NINJA_TIMEOUT_MAX = 4.5 * 60 * 60
_NINJA_TIMEOUT_MIN = 30 * 60


class _BuildTimeout(Exception):
    """Raised when the CI build time limit is reached."""


def _ninja_timeout(deadline, now=None):
    """Seconds ninja may run in CI. deadline: Unix time (seconds) by which
    ninja must have stopped so the relay state can still be packed and
    uploaded within the job limit (.github/actions/stage/index.js), or None."""
    if deadline is None:
        return _NINJA_TIMEOUT_MAX
    now = time.time() if now is None else now
    return min(_NINJA_TIMEOUT_MAX, max(_NINJA_TIMEOUT_MIN, deadline - now))


def _get_vcvars_path(name='64'):
    """
    Returns the path to the corresponding vcvars*.bat path

    As of VS 2017, name can be one of: 32, 64, all, amd64_x86, x86_amd64
    """
    vswhere_exe = '%ProgramFiles(x86)%\\Microsoft Visual Studio\\Installer\\vswhere.exe'
    result = subprocess.run(
        '"{}" -products * -prerelease -latest -property installationPath'.format(vswhere_exe),
        shell=True,
        check=True,
        stdout=subprocess.PIPE,
        universal_newlines=True)
    vcvars_path = Path(result.stdout.strip(), 'VC/Auxiliary/Build/vcvars{}.bat'.format(name))
    if not vcvars_path.exists():
        raise RuntimeError(
            'Could not find vcvars batch script in expected location: {}'.format(vcvars_path))
    return vcvars_path


def _run_build_process(*args, **kwargs):
    """
    Runs the subprocess with the correct environment variables for building
    """
    # Add call to set VC variables
    cmd_input = ['call "%s" >nul' % _get_vcvars_path()]
    cmd_input.append('set DEPOT_TOOLS_WIN_TOOLCHAIN=0')
    cmd_input.append(' '.join(map('"{}"'.format, args)))
    cmd_input.append('exit\n')
    subprocess.run(('cmd.exe', '/k'),
                   input='\n'.join(cmd_input),
                   check=True,
                   encoding=ENCODING,
                   **kwargs)


def _run_build_process_timeout(*args, timeout):
    """
    Runs the subprocess with the correct environment variables for building
    """
    # Add call to set VC variables
    cmd_input = ['call "%s" >nul' % _get_vcvars_path()]
    cmd_input.append('set DEPOT_TOOLS_WIN_TOOLCHAIN=0')
    cmd_input.append(' '.join(map('"{}"'.format, args)))
    cmd_input.append('exit\n')
    with subprocess.Popen(('cmd.exe', '/k'), encoding=ENCODING, stdin=subprocess.PIPE, creationflags=subprocess.CREATE_NEW_PROCESS_GROUP) as proc:
        proc.stdin.write('\n'.join(cmd_input))
        proc.stdin.close()
        try:
            proc.wait(timeout)
            if proc.returncode != 0:
                raise RuntimeError('Build failed!')
        except subprocess.TimeoutExpired:
            print('Sending keyboard interrupt')
            for _ in range(3):
                ctypes.windll.kernel32.GenerateConsoleCtrlEvent(1, proc.pid)
                time.sleep(1)
            try:
                proc.wait(10)
            except:
                proc.kill()
            raise _BuildTimeout


def _report_disk(label):
    """Logs free disk space on the build drive (risk R1 measurement)."""
    try:
        usage = shutil.disk_usage(_ROOT_DIR)
        gib = 1024 ** 3
        print('[orbverse-disk] {}: total={:.1f} GiB used={:.1f} GiB free={:.1f} GiB'.format(
            label, usage.total / gib, usage.used / gib, usage.free / gib), flush=True)
    except OSError as exc:
        print('[orbverse-disk] {}: unavailable ({})'.format(label, exc), flush=True)


def _report_pgo_profiles():
    """Logs whether the PGO profiles the speed plan relies on are present.

    Orbverse: a missing profile silently costs speed (docs/SPEED-PLAN.md
    §4.1), so make it visible in every stage log without failing the build.
    """
    checks = [
        ('v8 builtins', Path('v8') / 'tools' / 'builtins-pgo' / 'profiles' / 'x64-rl.profile'),
    ]
    pgo_dir = Path('chrome') / 'build' / 'pgo_profiles'
    profdata = sorted(pgo_dir.glob('*.profdata')) if pgo_dir.is_dir() else []
    for name, path in checks:
        state = 'present' if path.is_file() else 'MISSING'
        print('[orbverse-pgo] {}: {} ({})'.format(name, state, path), flush=True)
    print('[orbverse-pgo] chrome profiles: {}'.format(
        ', '.join(p.name for p in profdata) if profdata else 'MISSING'), flush=True)


def _report_dir_size(label, path):
    """Logs the size of a build directory, e.g. the ThinLTO cache."""
    try:
        total = sum(f.stat().st_size for f in path.rglob('*') if f.is_file())
        print('[orbverse-disk] {}: {:.2f} GiB'.format(label, total / 2**30), flush=True)
    except OSError as exc:
        print('[orbverse-disk] {}: unavailable ({})'.format(label, exc), flush=True)


def _make_tmp_paths():
    """Creates TMP and TEMP variable dirs so ninja won't fail"""
    tmp_path = Path(os.environ['TMP'])
    if not tmp_path.exists():
        tmp_path.mkdir()
    tmp_path = Path(os.environ['TEMP'])
    if not tmp_path.exists():
        tmp_path.mkdir()


def _gn_args(args, source_tree):
    """Content of out/Default/args.gn."""
    gn_flags = (_ROOT_DIR / 'ungoogled-chromium' / 'flags.gn').read_text(encoding=ENCODING)
    gn_flags += '\n'
    windows_flags = (_GLUE_DIR / 'flags.windows.gn').read_text(encoding=ENCODING)
    if args.x86:
        windows_flags = windows_flags.replace('x64', 'x86')
        windows_flags += '\nv8_enable_drumbrake=false\n'
    elif args.arm:
        windows_flags = windows_flags.replace('x64', 'arm64')
    if args.tarball:
        windows_flags += '\nchrome_pgo_phase=0\n'
    # Point V8 metagen at the local libclang and Python cindex bindings
    clang_spec = importlib.util.find_spec('clang')
    if clang_spec is None or not clang_spec.submodule_search_locations:
        get_logger().error('Python clang bindings not found. Install them with: pip install clang')
        sys.exit(1)
    libclang_so = source_tree / 'third_party' / 'llvm-build' / 'Release+Asserts' / 'bin' / 'libclang.dll'
    libclang_bindings_dir = Path(list(clang_spec.submodule_search_locations)[0]).parent
    windows_flags += f'\nv8_metagen_libclang_so="{libclang_so.resolve().as_posix()}"\n'
    windows_flags += f'v8_metagen_libclang_bindings_dir="{libclang_bindings_dir.resolve().as_posix()}"\n'
    gn_flags += windows_flags
    gn_flags += '\n' + (_ROOT_DIR / 'flags.orbverse.gn').read_text(encoding=ENCODING)
    return gn_flags


def _check_only(args):  # orbverse-key: ignore
    """--check-only (docs/BUILD.md "Compile check job", scripts/compile_check.py):  # orbverse-key: ignore
    regenerate the ninja files, then build only the outputs of what ORBVERSE  # orbverse-key: ignore
    touches with ninja -k 0 (no packaging). Exit codes as the normal build:  # orbverse-key: ignore
    124 deadline, 125 compile errors."""  # orbverse-key: ignore
    sys.path.insert(0, str(_ROOT_DIR / 'scripts'))  # orbverse-key: ignore
    import compile_check  # orbverse-key: ignore
    sys.path.pop(0)  # orbverse-key: ignore
    ninja = 'third_party\\ninja\\ninja.exe'  # orbverse-key: ignore
    jobs = ['-j', str(args.thread_count)] if args.thread_count is not None else []  # orbverse-key: ignore
    print('[orbverse-check] regenerating ninja files (gn gen through ninja)', flush=True)  # orbverse-key: ignore
    _run_build_process_timeout(ninja, '-C', 'out\\Default', 'build.ninja',  # orbverse-key: ignore
                               timeout=_ninja_timeout(args.ninja_deadline))  # orbverse-key: ignore
    compile_check.write_check_ninja(_ROOT_DIR, Path('out', 'Default'),  # orbverse-key: ignore
                                    report_path=_ROOT_DIR / 'build' / 'check-targets.txt',  # orbverse-key: ignore
                                    files_glob=args.check_files_glob)  # orbverse-key: ignore
    timeout = _ninja_timeout(args.ninja_deadline)  # orbverse-key: ignore
    print('[orbverse-time] check ninja time limit {:.0f} min'.format(timeout / 60), flush=True)  # orbverse-key: ignore
    try:  # orbverse-key: ignore
        _run_build_process_timeout(ninja, '-k', '0', *jobs, '-C', 'out\\Default',  # orbverse-key: ignore
                                   '-f', compile_check.CHECK_NINJA, compile_check.CHECK_TARGET,  # orbverse-key: ignore
                                   timeout=timeout)  # orbverse-key: ignore
    finally:  # orbverse-key: ignore
        _report_disk('after check ninja')  # orbverse-key: ignore
# orbverse-key: ignore
def main():
    """CLI Entrypoint"""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        '--disable-ssl-verification',
        action='store_true',
        help='Disables SSL verification for downloading')
    parser.add_argument(
        '--7z-path',
        dest='sevenz_path',
        default=USE_REGISTRY,
        help=('Command or path to 7-Zip\'s "7z" binary. If "_use_registry" is '
              'specified, determine the path from the registry. Default: %(default)s'))
    parser.add_argument(
        '--winrar-path',
        dest='winrar_path',
        default=USE_REGISTRY,
        help=('Command or path to WinRAR\'s "winrar.exe" binary. If "_use_registry" is '
              'specified, determine the path from the registry. Default: %(default)s'))
    parser.add_argument(
        '-j',
        type=int,
        dest='thread_count',
        help=('Number of CPU threads to use for compiling'))
    parser.add_argument(
        '--ci',
        action='store_true'
    )
    parser.add_argument(
        '--x86',
        action='store_true'
    )
    parser.add_argument(
        '--arm',
        action='store_true'
    )
    parser.add_argument(
        '--tarball',
        action='store_true'
    )
    parser.add_argument(
        '--ninja-deadline',
        type=float,
        default=None,
        help=('CI: Unix time (seconds) by which ninja must stop. Its time limit is '
              'the time left, clamped to 30 min .. 4.5 h (default: 4.5 h)'))
    parser.add_argument(  # orbverse-key: ignore
        '--check-only',  # orbverse-key: ignore
        action='store_true',  # orbverse-key: ignore
        help=('CI compile check (check-x64.yml): on an existing tree, build only the '  # orbverse-key: ignore
              'outputs of ORBVERSE-touched files (scripts/compile_check.py), no packaging'))  # orbverse-key: ignore
    parser.add_argument(  # orbverse-key: ignore
        '--check-files-glob',  # orbverse-key: ignore
        default='',  # orbverse-key: ignore
        help='with --check-only: comma separated fnmatch patterns of touched files to check')  # orbverse-key: ignore
    args = parser.parse_args()

    # Set common variables
    source_tree = _ROOT_DIR / 'build' / 'src'
    downloads_cache = _ROOT_DIR / 'build' / 'download_cache'

    if args.check_only and (not args.ci or not (source_tree / 'BUILD.gn').exists()):  # orbverse-key: ignore
        parser.error('--check-only needs --ci and a restored tree (build/src/BUILD.gn)')  # orbverse-key: ignore
    _report_disk('build.py start')
    if not args.ci or not (source_tree / 'BUILD.gn').exists():
        # Incremental build cache metadata (scripts/build_cache.py) is only
        # recorded for fresh CI trees; a stale copy must never survive.
        cache_dir = _ROOT_DIR / 'build' / build_cache.CACHE_DIR
        if cache_dir.exists():
            shutil.rmtree(cache_dir)
        record_cache = args.ci and not args.tarball and not args.x86 and not args.arm \
            and not (source_tree / '.orbverse_applied').exists()
        # Setup environment
        source_tree.mkdir(parents=True, exist_ok=True)
        downloads_cache.mkdir(parents=True, exist_ok=True)
        _make_tmp_paths()

        # Extractors
        extractors = {
            ExtractorEnum.SEVENZIP: args.sevenz_path,
            ExtractorEnum.WINRAR: args.winrar_path,
        }

        # Prepare source folder
        if args.tarball:
            # Download chromium tarball
            get_logger().info('Downloading chromium tarball...')
            download_info = downloads.DownloadInfo([_ROOT_DIR / 'ungoogled-chromium' / 'downloads.ini'])
            downloads.retrieve_downloads(download_info, downloads_cache, None, True, args.disable_ssl_verification)
            try:
                downloads.check_downloads(download_info, downloads_cache, None)
            except downloads.HashMismatchError as exc:
                get_logger().error('File checksum does not match: %s', exc)
                exit(1)

            # Unpack chromium tarball
            get_logger().info('Unpacking chromium tarball...')
            downloads.unpack_downloads(download_info, downloads_cache, None, source_tree, extractors)
        else:
            # Clone sources
            # Relative output path as upstream: clone.py writes it into a gclient
            # spec, which rejects absolute paths. build.py runs with cwd=_ROOT_DIR.
            subprocess.run([sys.executable, str(Path('ungoogled-chromium', 'utils', 'clone.py')), '-o', 'build\\src', '-p', 'win32' if args.x86 else 'win-arm64' if args.arm else 'win64'], check=True)

        _report_disk('after source retrieval')

        # Retrieve windows downloads
        get_logger().info('Downloading required files...')
        download_info_win = downloads.DownloadInfo([_GLUE_DIR / 'downloads.ini'])
        downloads.retrieve_downloads(download_info_win, downloads_cache, None, True, args.disable_ssl_verification)
        try:
            downloads.check_downloads(download_info_win, downloads_cache, None)
        except downloads.HashMismatchError as exc:
            get_logger().error('File checksum does not match: %s', exc)
            exit(1)

        # Prune binaries
        pruning_list = (_ROOT_DIR / 'ungoogled-chromium' / 'pruning.list') if args.tarball else (_GLUE_DIR / 'pruning.list')
        unremovable_files = prune_binaries.prune_files(
            source_tree,
            pruning_list.read_text(encoding=ENCODING).splitlines()
        )
        if unremovable_files:
            get_logger().error('Files could not be pruned: %s', unremovable_files)
            parser.exit(1)

        _report_disk('after pruning')

        # Unpack downloads
        DIRECTX = source_tree / 'third_party' / 'microsoft_dxheaders' / 'src'
        ESBUILD = source_tree / 'third_party' / 'devtools-frontend' / 'src' / 'third_party' / 'esbuild'
        if DIRECTX.exists():
            shutil.rmtree(DIRECTX)
            DIRECTX.mkdir()
        if ESBUILD.exists():
            shutil.rmtree(ESBUILD)
            ESBUILD.mkdir()
        get_logger().info('Unpacking downloads...')
        downloads.unpack_downloads(download_info_win, downloads_cache, None, source_tree, extractors)

        # Apply patches (minus the ones in patches/skip-upstream.txt)
        skip_list = orbverse_patchlib.load_skip_list(_ROOT_DIR)
        ucp_kept, ucp_skipped = orbverse_patchlib.upstream_series(
            _ROOT_DIR, 'ungoogled-chromium/patches', skip_list)
        win_kept, win_skipped = orbverse_patchlib.upstream_series(
            _ROOT_DIR, 'ungoogled-chromium-windows/patches', skip_list)
        for skipped in ucp_skipped + win_skipped:
            get_logger().info('Skipping upstream patch (patches/skip-upstream.txt): %s', skipped)
        # First, ungoogled-chromium-patches
        patches.apply_patches(
            ucp_kept,
            source_tree,
            patch_bin_path=(source_tree / _PATCH_BIN_RELPATH)
        )
        # Then Windows-specific patches
        patches.apply_patches(
            win_kept,
            source_tree,
            patch_bin_path=(source_tree / _PATCH_BIN_RELPATH)
        )
        # Then ORBVERSE overlay files + patch series (before domain substitution)
        apply_cmd = [sys.executable, str(_ROOT_DIR / 'scripts' / 'apply_orbverse.py'),
                     '--tree', str(source_tree),
                     '--patch-bin', str(source_tree / _PATCH_BIN_RELPATH)]
        if record_cache:
            apply_cmd += ['--pristine-dir', str(cache_dir)]
        subprocess.run(apply_cmd, check=True)
        record_cache = record_cache and (cache_dir / 'pristine_states.json').exists()

        # Substitute domains
        domain_substitution_list = (_ROOT_DIR / 'ungoogled-chromium' / 'domain_substitution.list') if args.tarball else (_GLUE_DIR / 'domain_substitution.list')
        domain_substitution.apply_substitution(
            _ROOT_DIR / 'ungoogled-chromium' / 'domain_regex.list',
            domain_substitution_list,
            source_tree,
            (cache_dir / build_cache.DOMSUB_CACHE) if record_cache else None
        )
        if record_cache:
            # Never fail the build over cache metadata: no manifest = no cache.
            try:
                states = json.loads((cache_dir / 'pristine_states.json').read_text())
                build_cache.write_manifest(source_tree, cache_dir, states,
                                           build_cache.key_components(_ROOT_DIR),
                                           root=_ROOT_DIR)
                get_logger().info('Build cache manifest written (%d tracked files)', len(states))
            except Exception as exc:  # pylint: disable=broad-except
                get_logger().warning('Build cache metadata not written: %s', exc)
                shutil.rmtree(cache_dir, ignore_errors=True)
        _report_disk('after patching and domain substitution')

    # Check if rust-toolchain folder has been populated
    HOST_CPU_IS_64BIT = sys.maxsize > 2**32
    RUST_DIR_DST = source_tree / 'third_party' / 'rust-toolchain'
    RUST_DIR_SRC64 = source_tree / 'third_party' / 'rust-toolchain-x64'
    RUST_DIR_SRC86 = source_tree / 'third_party' / 'rust-toolchain-x86'
    RUST_DIR_SRCARM = source_tree / 'third_party' / 'rust-toolchain-arm'
    RUST_DIR_SRC64_DEV = source_tree / 'third_party' / 'rust-toolchain-x64-dev'
    RUST_FLAG_FILE = RUST_DIR_DST / 'INSTALLED_VERSION'
    if not args.ci or not RUST_FLAG_FILE.exists():
        # Directories to copy from source to target folder
        DIRS_TO_COPY = ['bin', 'lib']

        # Loop over all source folders
        for rust_dir_src in [RUST_DIR_SRC64, RUST_DIR_SRC86, RUST_DIR_SRCARM]:
            # Loop over all dirs to copy
            for dir_to_copy in DIRS_TO_COPY:
                # Copy bin folder for host architecture
                if (dir_to_copy == 'bin') and (HOST_CPU_IS_64BIT != (rust_dir_src == RUST_DIR_SRC64)):
                    continue

                # Create target dir
                target_dir = RUST_DIR_DST / dir_to_copy
                if not os.path.isdir(target_dir):
                    os.makedirs(target_dir)

                # Loop over all subfolders of the rust source dir
                for cp_src in rust_dir_src.glob(f'*/{dir_to_copy}/*'):
                    cp_dst = target_dir / cp_src.name
                    if cp_src.is_dir():
                        shutil.copytree(cp_src, cp_dst, dirs_exist_ok=True)
                    else:
                        shutil.copy2(cp_src, cp_dst)

        # Add rustc-dev (rustc_private crates for the x64 host, needed by Crubit)
        for cp_src in RUST_DIR_SRC64_DEV.glob('*/lib/*'):
            shutil.copytree(cp_src, RUST_DIR_DST / 'lib' / cp_src.name, dirs_exist_ok=True)

        # Generate version file
        with open(RUST_FLAG_FILE, 'w') as f:
            subprocess.run([source_tree / 'third_party' / 'rust-toolchain-x64' / 'rustc' / 'bin' / 'rustc.exe', '--version'], stdout=f)

    args_gn = source_tree / 'out/Default/args.gn'
    if not args.ci or not (source_tree / 'out/Default').exists():
        # Output args.gn
        (source_tree / 'out/Default').mkdir(parents=True)
        args_gn.write_text(_gn_args(args, source_tree), encoding=ENCODING)
    else:
        # Resumed relay stage or restored build cache: the flags are part of
        # the cache key, but the libclang bindings path depends on the Python
        # install of this runner. Rewrite only on a real difference, so an
        # unchanged args.gn keeps its mtime (no gn regeneration).
        wanted = _gn_args(args, source_tree)
        if args_gn.read_text(encoding=ENCODING) != wanted:
            get_logger().info('args.gn differs from the one in the tree; rewriting it')
            args_gn.write_text(wanted, encoding=ENCODING)

    # Enter source tree to run build commands
    os.chdir(source_tree)

    if not args.ci or not os.path.exists('out\\Default\\gn.exe'):
        # Run GN bootstrap
        _run_build_process(
            sys.executable, 'tools\\gn\\bootstrap\\bootstrap.py', '-o', 'out\\Default\\gn.exe',
            '--skip-generate-buildfiles')

        # Run gn gen
        _run_build_process('out\\Default\\gn.exe', 'gen', 'out\\Default', '--fail-on-unused-args')

    if not args.ci or not os.path.exists('third_party\\rust-toolchain\\bin\\bindgen.exe'):
        # Build bindgen
        _run_build_process(
            sys.executable,
            'tools\\rust\\build_bindgen.py', '--skip-test')

    # Build Crubit's cc_bindings_from_rs (rust_crubit_root in flags.windows.gn)
    CRUBIT_ROOT = Path('third_party', 'rust-toolchain', 'crubit')
    CRUBIT_EXE = CRUBIT_ROOT / 'bin' / 'cc_bindings_from_rs.exe'
    if not args.ci or not CRUBIT_EXE.exists():
        rust_bin = Path('third_party', 'rust-toolchain', 'bin').resolve()
        crubit_target = Path('out', 'crubit').resolve()
        crubit_env = dict(os.environ)
        crubit_env['RUSTC'] = str(rust_bin / 'rustc.exe')
        crubit_env['CARGO_HOME'] = str(crubit_target / 'cargo_home')
        # Link the C runtime statically like rustc.exe, so no VCRUNTIME140.dll is needed
        crubit_env['RUSTFLAGS'] = '-Ctarget-feature=+crt-static'
        _run_build_process(
            str(rust_bin / 'cargo.exe'), 'build', '--release', '--locked',
            '-p', 'cc_bindings_from_rs', '--bin', 'cc_bindings_from_rs',
            '--manifest-path', str((CRUBIT_ROOT / 'lib' / 'third_party' / 'crubit' / 'Cargo.toml').resolve()),
            '--target-dir', str(crubit_target),
            env=crubit_env)
        CRUBIT_EXE.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(crubit_target / 'release' / 'cc_bindings_from_rs.exe', CRUBIT_EXE)
        # Windows has no rpath: put rustc_driver-*.dll (and its deps) next to the exe
        for dll in rust_bin.glob('*.dll'):
            shutil.copy2(dll, CRUBIT_EXE.parent / dll.name)
        subprocess.run([str(CRUBIT_EXE), '--help'], stdout=subprocess.DEVNULL, check=True)

    _report_disk('before ninja')
    _report_pgo_profiles()
    if args.check_only:  # orbverse-key: ignore
        _check_only(args)  # orbverse-key: ignore
        return  # orbverse-key: ignore

    # Ninja commandline
    ninja_commandline = ['third_party\\ninja\\ninja.exe']
    if args.ci:  # orbverse-key: ignore
        # Keep going after a failed step: collect every compile error of the  # orbverse-key: ignore
        # stage and build all independent targets until the deadline.  # orbverse-key: ignore
        ninja_commandline += ['-k', '0']  # orbverse-key: ignore
    if args.thread_count is not None:
        ninja_commandline.append('-j')
        ninja_commandline.append(args.thread_count)
    ninja_commandline.append('-C')
    ninja_commandline.append('out\\Default')
    ninja_commandline.append('chrome')
    ninja_commandline.append('chromedriver')
    ninja_commandline.append('mini_installer')

    # Run ninja
    if args.ci:
        timeout = _ninja_timeout(args.ninja_deadline)
        print('[orbverse-time] ninja time limit {:.0f} min{}'.format(
            timeout / 60, ' (deadline {})'.format(time.strftime(
                '%Y-%m-%dT%H:%M:%SZ', time.gmtime(args.ninja_deadline)))
            if args.ninja_deadline is not None else ''), flush=True)
        try:
            _run_build_process_timeout(*ninja_commandline, timeout=timeout)
        finally:
            _report_disk('after ninja')
            _report_dir_size('thinlto-cache', Path('out') / 'Default' / 'thinlto-cache')
        # package
        os.chdir(_ROOT_DIR)
        subprocess.run([sys.executable, 'package.py', '--cpu-arch', '32bit' if args.x86 else 'arm' if args.arm else '64bit'], check=True)
    else:
        _run_build_process(*ninja_commandline)


if __name__ == '__main__':
    try:
        main()
    except _BuildTimeout:
        sys.exit(_BUILD_TIMEOUT_EXIT_CODE)
    except RuntimeError as exc:  # orbverse-key: ignore
        if str(exc) != 'Build failed!':  # orbverse-key: ignore
            raise  # orbverse-key: ignore
        print('[orbverse-build] ninja failed (compile errors); exit code {}'.format(  # orbverse-key: ignore
            _NINJA_FAILED_EXIT_CODE), flush=True)  # orbverse-key: ignore
        sys.exit(_NINJA_FAILED_EXIT_CODE)  # orbverse-key: ignore
