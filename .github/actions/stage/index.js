// Copyright 2022 The ungoogled-chromium Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in ungoogled-chromium-windows/LICENSE.
//
// Adapted for ORBVERSE from ungoogled-chromium-windows .github/actions/stage.
// ORBVERSE changes: C:\orbverse root, orbverse_* artifact names, disk reports,
// x64 only, intermediate artifact deleted once the build has finished,
// incremental build cache (scripts/build_cache.py, docs/BUILD.md
// "Incremental builds"): stage 1 may restore the tree of an earlier build,
// the finishing stage uploads its tree as the next cache; seeding from the
// relay state of an old failed run (docs/BUILD.md "Seeding from a failed
// run", workflow_dispatch inputs seed_from_run / seed); after a compile
// error the stage still saves the relay state and fails, and stage 1 of a
// later run can continue it (docs/BUILD.md "After a compile error",
// workflow_dispatch input resume_from_run).
import * as fs from 'node:fs';
import * as path from 'node:path';
import { spawn } from 'node:child_process';
import * as core from '@actions/core';
import * as io from '@actions/io';
import * as exec from '@actions/exec';
import { DefaultArtifactClient } from '@actions/artifact';
import * as glob from '@actions/glob';

const BUILD_TIMEOUT_EXIT_CODE = 124;
// build.py: ninja ended with errors (-k 0: every independent step was tried).
const NINJA_FAILED_EXIT_CODE = 125;
const ROOT = 'C:\\orbverse';
const STATE_ARTIFACT = 'build-artifact';
const FINAL_ARTIFACT = 'orbverse-x64';
// Small artifact: every FAILED: ninja step + its first error line.
const ERRORS_ARTIFACT = 'compile-errors';
// The relay state of a stage that failed on compile errors is kept longer
// than a relay hand-over (4 days): it is what resume_from_run continues.
const STATE_RETENTION_DAYS = 4;
const FAILED_STATE_RETENTION_DAYS = 7;
const BUILD_LOG = `${ROOT}\\stage-build.log`;
const ERRORS_DIR = `${ROOT}\\compile-errors`;
const CACHE_DIR = `${ROOT}\\build\\orbverse-cache`;
// GitHub allows 1-90 days for public repositories (upload-artifact docs);
// a larger value is capped by the repository setting.
const CACHE_RETENTION_DAYS = 90;
// Split the cache archive into volumes (no single huge file in the artifact).
const CACHE_VOLUME = '4g';
// Job limit (timeout-minutes in build-x64.yml) and safety margin.
const JOB_LIMIT_MIN = 360;
const JOB_MARGIN_MIN = 15;
// Time to pack (7z) and upload the relay state after ninja stopped. Measured
// in the relay stages of 2026-12-27..29: ninja interrupt to artifact
// finalized 11-16.5 min (pack 9-14 min, upload 1.5-2.5 min); twice that.
const STATE_SAVE_MIN = 30;
// Do not start packing the cache with less time left than this.
const CACHE_MIN_REMAINING_MIN = 75;
const CACHE_MIN_FREE_GB = 60;
// After a new cache upload, keep this many build-cache-* artifacts per branch
// (the new one included); older ones are deleted to limit artifact storage.
const CACHE_KEEP = 2;
const STAGE_START_MS = Date.now();

async function diskReport(label) {
    await exec.exec('pwsh', ['-NoProfile', '-Command',
        `Write-Host '[orbverse-disk] ${label}'; Get-PSDrive -PSProvider FileSystem | ` +
        `Format-Table Name, @{n='UsedGB';e={[math]::Round($_.Used/1GB,1)}}, ` +
        `@{n='FreeGB';e={[math]::Round($_.Free/1GB,1)}} -AutoSize`], {ignoreReturnCode: true});
}

async function uploadWithRetry(artifact, name, files, rootDir, retentionDays = STATE_RETENTION_DAYS) {
    for (let i = 0; i < 5; ++i) {
        try {
            await artifact.deleteArtifact(name);
        } catch (e) {
            // ignored
        }
        try {
            await artifact.uploadArtifact(name, files, rootDir, {retentionDays, compressionLevel: 0});
            return;
        } catch (e) {
            console.error(`Upload artifact failed: ${e}`);
            // Wait 10 seconds between the attempts
            await new Promise(r => setTimeout(r, 10000));
        }
    }
    throw new Error(`Upload of artifact ${name} failed 5 times`);
}

function jobStartMs() {
    // Set by the first step of the job (build-x64.yml; the prepare action as
    // a fallback). Without it, this process start: a few minutes after the
    // real job start, which JOB_MARGIN_MIN covers.
    const v = Number(process.env.ORBVERSE_JOB_START_MS);
    return Number.isFinite(v) && v > 0 ? v : STAGE_START_MS;
}

function jobDeadlineMs() {
    return jobStartMs() + (JOB_LIMIT_MIN - JOB_MARGIN_MIN) * 60 * 1000;
}

// ninja must stop by then (build.py --ninja-deadline): the relay state is
// packed and uploaded before the job limit, whatever stage 1 spent on a cache
// or seed restore and the full preparation.
function ninjaDeadlineMs() {
    return jobDeadlineMs() - STATE_SAVE_MIN * 60 * 1000;
}

function minutesLeft() {
    return Math.floor((jobDeadlineMs() - Date.now()) / 60000);
}

function freeGB(dir) {
    try {
        const st = fs.statfsSync(dir);
        return (st.bavail * st.bsize) / 2 ** 30;
    } catch (e) {
        return -1;
    }
}

// The drive (C: or D:) with the most free space, for large temporary archives.
function roomiestDir(name) {
    const candidates = [`C:\\${name}`];
    if (fs.existsSync('D:\\')) {
        candidates.push(`D:\\${name}`);
    }
    let best = candidates[0];
    let bestFree = -1;
    for (const dir of candidates) {
        const free = freeGB(dir.slice(0, 3));
        console.log(`[orbverse-cache] ${dir.slice(0, 2)} free: ${free.toFixed(1)} GiB`);
        if (free > bestFree) {
            best = dir;
            bestFree = free;
        }
    }
    return {dir: best, free: bestFree};
}

async function python(args, extra = {}) {
    return await exec.getExecOutput('python', args, {cwd: ROOT, ignoreReturnCode: true, ...extra});
}

// Runs a command; kills its process tree at deadlineMs. Resolves the exit code.
function runUntil(cmd, args, deadlineMs) {
    return new Promise((resolve, reject) => {
        const child = spawn(cmd, args, {stdio: 'inherit', windowsHide: true});
        const timer = setTimeout(() => {
            console.error(`[orbverse-cache] ${cmd} ran past the deadline; killing it`);
            spawn('taskkill', ['/PID', String(child.pid), '/T', '/F'], {stdio: 'inherit'});
        }, Math.max(0, deadlineMs - Date.now()));
        child.on('error', e => { clearTimeout(timer); reject(e); });
        child.on('exit', code => { clearTimeout(timer); resolve(code === null ? -1 : code); });
    });
}

async function summary(line) {
    console.log(line);
    try {
        await core.summary.addRaw(line + '\n\n').write();
    } catch (e) {
        // no step summary outside Actions
    }
}

// Most recent unexpired cache artifact with exactly this name (the name holds
// the cache key) from another run on the same branch.
async function findCacheArtifact(name, token) {
    const api = process.env.GITHUB_API_URL || 'https://api.github.com';
    const repo = process.env.GITHUB_REPOSITORY;
    const url = `${api}/repos/${repo}/actions/artifacts?per_page=100&name=${encodeURIComponent(name)}`;
    const resp = await fetch(url, {headers: apiHeaders(token)});
    if (!resp.ok) {
        throw new Error(`artifact list failed: HTTP ${resp.status}`);
    }
    const body = await resp.json();
    const branch = process.env.GITHUB_REF_NAME;
    const thisRun = String(process.env.GITHUB_RUN_ID);
    const hits = (body.artifacts || []).filter(a => a.name === name && !a.expired &&
        a.workflow_run && a.workflow_run.head_branch === branch &&
        String(a.workflow_run.id) !== thisRun);
    hits.sort((a, b) => Date.parse(b.created_at) - Date.parse(a.created_at));
    return hits.length ? {id: hits[0].id, runId: hits[0].workflow_run.id,
        sha: hits[0].workflow_run.head_sha, size: hits[0].size_in_bytes} : null;
}

function apiHeaders(token) {
    return {
        'Authorization': `Bearer ${token}`,
        'Accept': 'application/vnd.github+json',
        'X-GitHub-Api-Version': '2022-11-28',
    };
}

// Delete all but the newest CACHE_KEEP build caches of this branch. Best effort.
async function pruneOldCaches(token) {
    const api = process.env.GITHUB_API_URL || 'https://api.github.com';
    const repo = process.env.GITHUB_REPOSITORY;
    const branch = process.env.GITHUB_REF_NAME;
    try {
        const caches = [];
        for (let page = 1; page <= 10; ++page) {
            const resp = await fetch(`${api}/repos/${repo}/actions/artifacts?per_page=100&page=${page}`,
                {headers: apiHeaders(token)});
            if (!resp.ok) {
                throw new Error(`artifact list failed: HTTP ${resp.status}`);
            }
            const body = await resp.json();
            const list = body.artifacts || [];
            caches.push(...list.filter(a => a.name.startsWith('build-cache-') && !a.expired &&
                a.workflow_run && a.workflow_run.head_branch === branch));
            if (list.length < 100) {
                break;
            }
        }
        caches.sort((a, b) => Date.parse(b.created_at) - Date.parse(a.created_at));
        for (const old of caches.slice(CACHE_KEEP)) {
            const resp = await fetch(`${api}/repos/${repo}/actions/artifacts/${old.id}`,
                {method: 'DELETE', headers: apiHeaders(token)});
            console.log(`[orbverse-cache] delete old cache ${old.name} (run ${old.workflow_run.id}): ` +
                `HTTP ${resp.status}`);
        }
    } catch (e) {
        core.warning(`[orbverse-cache] could not prune old caches: ${e.message}`);
    }
}

async function removeTree() {
    await io.rmRF(`${ROOT}\\build\\src`);
    await io.rmRF(CACHE_DIR);
}

// Seed mode (workflow_dispatch input seed_from_run): the relay state
// artifact of an OLD failed run (from before the build cache existed) plus a
// committed seed manifest (scripts/build_seed.py) stand in for a build cache.
// Returns 'seed'; throws on any problem (caller falls back to a full build).
async function restoreSeed(runId, seedInput, token) {
    if (!/^[0-9]+$/.test(runId)) {
        throw new Error(`seed_from_run must be a run id, got ${JSON.stringify(runId)}`);
    }
    const seedRel = seedInput || `build-seed/run-${runId}.tar.xz`;
    if (!/^build-seed\/[A-Za-z0-9._-]+\.tar\.xz$/.test(seedRel)) {
        throw new Error(`seed must be build-seed/<name>.tar.xz, got ${JSON.stringify(seedRel)}`);
    }
    const seedFile = path.join(ROOT, ...seedRel.split('/'));
    if (!fs.existsSync(seedFile)) {
        throw new Error(`seed file ${seedRel} is not in this commit`);
    }
    core.warning(`[orbverse-seed] SEED MODE: continuing the half-built tree of run ${runId} ` +
        `(seed ${seedRel}). Not a clean build: release builds must be full builds.`);
    const dl = roomiestDir('orbverse-seed-dl').dir;
    try {
        const dlCode = await exec.exec(process.execPath, [`${import.meta.dirname}\\download.js`,
            STATE_ARTIFACT, dl, runId], {ignoreReturnCode: true,
            env: {...process.env, ORBVERSE_GH_TOKEN: token}});
        if (dlCode !== 0) {
            throw new Error(`download of ${STATE_ARTIFACT} from run ${runId} failed`);
        }
        await diskReport('after seed artifact download');
        const zip = path.join(dl, 'artifacts.zip');
        if (!fs.existsSync(zip)) {
            throw new Error(`${STATE_ARTIFACT} of run ${runId} has no artifacts.zip: ${fs.readdirSync(dl)}`);
        }
        await removeTree();
        const x = await exec.exec('7z', ['x', zip, `-o${ROOT}\\build`, '-y'],
            {ignoreReturnCode: true, silent: true});
        await io.rmRF(dl);
        if (x !== 0) {
            throw new Error(`7z extract failed (${x})`);
        }
    } finally {
        await io.rmRF(dl);
    }
    await diskReport('after seed unpack');
    // An old relay state has no orbverse-cache; never trust one if present.
    await io.rmRF(CACHE_DIR);
    const install = await python(['scripts/build_cache.py', 'seed-install', '--seed', seedFile,
        '--build', `${ROOT}\\build`]);
    if (install.exitCode !== 0) {
        throw new Error(`build_cache.py seed-install failed (${install.exitCode}): ` +
            `${install.stderr.trim().split('\n').pop()}`);
    }
    const restore = await python(['scripts/build_cache.py', 'restore', '--seed',
        '--build', `${ROOT}\\build`]);
    if (restore.exitCode !== 0) {
        throw new Error(`build_cache.py restore --seed failed (${restore.exitCode})`);
    }
    const variant = install.stdout.split('\n').find(l => l.includes('installed seed manifest'));
    const stats = restore.stdout.split('\n').find(l => l.includes('[orbverse-cache] restored'));
    await summary(`**Build path: SEED** from the relay state of run ${runId} (${seedRel}). ` +
        `NOT a clean build. ${variant || ''} ${stats || ''}`);
    return 'seed';
}

// Resume mode (workflow_dispatch input resume_from_run): the relay state a
// failed run saved after a compile error. It carries build\\orbverse-cache
// (full, incremental or seeded lineage), so the normal build cache restore
// runs on it: same key checks, tracked files reset to pristine, the CURRENT
// ORBVERSE re-applied, unchanged files keep their mtimes. Returns 'resume';
// throws on any problem (caller falls back to a full build).
async function restoreResume(runId, token) {
    if (!/^[0-9]+$/.test(runId)) {
        throw new Error(`resume_from_run must be a run id, got ${JSON.stringify(runId)}`);
    }
    if (runId === String(process.env.GITHUB_RUN_ID)) {
        throw new Error('resume_from_run is this run');
    }
    const dl = roomiestDir('orbverse-resume-dl').dir;
    try {
        const dlCode = await exec.exec(process.execPath, [`${import.meta.dirname}\\download.js`,
            STATE_ARTIFACT, dl, runId], {ignoreReturnCode: true,
            env: {...process.env, ORBVERSE_GH_TOKEN: token}});
        if (dlCode !== 0) {
            throw new Error(`download of ${STATE_ARTIFACT} from run ${runId} failed ` +
                '(expired, or that run saved no state)');
        }
        await diskReport('after resume artifact download');
        const zip = path.join(dl, 'artifacts.zip');
        if (!fs.existsSync(zip)) {
            throw new Error(`${STATE_ARTIFACT} of run ${runId} has no artifacts.zip: ${fs.readdirSync(dl)}`);
        }
        await removeTree();
        const x = await exec.exec('7z', ['x', zip, `-o${ROOT}\\build`, '-y'],
            {ignoreReturnCode: true, silent: true});
        await io.rmRF(dl);
        if (x !== 0) {
            throw new Error(`7z extract failed (${x})`);
        }
    } finally {
        await io.rmRF(dl);
    }
    await diskReport('after resume unpack');
    if (!fs.existsSync(path.join(CACHE_DIR, 'manifest.json'))) {
        throw new Error(`the state of run ${runId} has no orbverse-cache manifest`);
    }
    const restore = await python(['scripts/build_cache.py', 'restore', '--resume-from', runId,
        '--build', `${ROOT}\\build`]);
    if (restore.exitCode !== 0) {
        throw new Error(`build_cache.py restore --resume-from failed (${restore.exitCode}): ` +
            `${restore.stderr.trim().split('\n').pop()}`);
    }
    const stats = restore.stdout.split('\n').find(l => l.includes('[orbverse-cache] restored'));
    const lineage = restore.stdout.split('\n').find(l => l.includes('[orbverse-cache] resuming'));
    await summary(`**Build path: RESUME** from the state run ${runId} saved after its compile ` +
        `error. ${lineage || ''} ${stats || ''}`);
    return 'resume';
}

// Stage 1: restore the saved state of a failed run (resume_from_run), the
// seed (seed_from_run) or the cache of an earlier build if one fits exactly.
// Returns 'resume', 'incremental', 'seed' or 'full'. Never throws: any
// problem = full build (ninja still stops by the deadline, so the progress
// of that full build is saved).
async function tryRestoreCache(token) {
    let dl = null;
    try {
        const decide = await python(['scripts/build_cache.py', 'decide']);
        const dec = JSON.parse(decide.stdout.trim().split('\n').pop());
        if (dec.mode !== 'try-cache') {
            await summary(`**Build path: FULL** (${dec.reason})` +
                (dec.source !== 'cache' ? ` (${dec.note} ignored)` : ''));
            return 'full';
        }
        if (dec.source === 'resume') {
            console.log(`[orbverse-cache] ${dec.note}`);
            return await restoreResume(String(dec.run), token);
        }
        if (dec.source === 'seed') {
            return await restoreSeed(String(dec.run), String(process.env.ORBVERSE_SEED || '').trim(), token);
        }
        const keyOut = await python(['scripts/build_cache.py', 'key'], {silent: true});
        if (keyOut.exitCode !== 0) {
            throw new Error(`cache key failed: ${keyOut.stderr}`);
        }
        const key = JSON.parse(keyOut.stdout.trim().split('\n').pop());
        console.log(`[orbverse-cache] key ${key.key}: ${JSON.stringify(key.components)}`);
        const found = await findCacheArtifact(key.name, token);
        if (!found) {
            await summary(`**Build path: FULL** (no cache artifact \`${key.name}\` on this branch)`);
            return 'full';
        }
        console.log(`[orbverse-cache] using ${key.name} from run ${found.runId} ` +
            `(commit ${found.sha}, ${(found.size / 2 ** 30).toFixed(1)} GiB)`);
        dl = roomiestDir('orbverse-cache-dl').dir;
        const dlCode = await exec.exec(process.execPath, [`${import.meta.dirname}\\download.js`,
            key.name, dl, String(found.runId)], {ignoreReturnCode: true,
            env: {...process.env, ORBVERSE_GH_TOKEN: token}});
        if (dlCode !== 0) {
            throw new Error('cache download failed');
        }
        await diskReport('after cache download');
        const first = fs.readdirSync(dl).filter(f => /^build-cache\.zip\.001$/.test(f));
        if (first.length !== 1) {
            throw new Error(`cache artifact has no build-cache.zip.001: ${fs.readdirSync(dl)}`);
        }
        const x = await exec.exec('7z', ['x', path.join(dl, first[0]), `-o${ROOT}\\build`, '-y'],
            {ignoreReturnCode: true, silent: true});
        await io.rmRF(dl);
        dl = null;
        if (x !== 0) {
            throw new Error(`7z extract failed (${x})`);
        }
        await diskReport('after cache unpack');
        const restore = await python(['scripts/build_cache.py', 'restore', '--build', `${ROOT}\\build`]);
        if (restore.exitCode !== 0) {
            throw new Error(`build_cache.py restore failed (${restore.exitCode})`);
        }
        const stats = restore.stdout.split('\n').find(l => l.includes('[orbverse-cache] restored'));
        await summary(`**Build path: INCREMENTAL** from run ${found.runId} (commit ${found.sha}). ` +
            (stats || ''));
        return 'incremental';
    } catch (e) {
        core.warning(`[orbverse-cache] cache not usable, falling back to a full build: ${e.message}`);
        await removeTree();
        if (dl) {
            await io.rmRF(dl);
        }
        await summary(`**Build path: FULL** (cache/seed/resume restore failed: ${e.message})`);
        return 'full';
    }
}

// Finishing stage: upload build/src + build/orbverse-cache as the next cache.
// Never throws and never runs past the job deadline.
async function produceCache(artifact, token) {
    let out = null;
    try {
        if (['off', 'false', '0'].includes(String(process.env.ORBVERSE_BUILD_CACHE || '').toLowerCase())) {
            console.log('[orbverse-cache] ORBVERSE_BUILD_CACHE is off; not caching');
            return;
        }
        if (!fs.existsSync(path.join(CACHE_DIR, 'manifest.json'))) {
            await summary('Build cache: not saved (no manifest: tree not prepared for caching)');
            return;
        }
        const nameOut = await python(['scripts/build_cache.py', 'name', '--build', `${ROOT}\\build`]);
        if (nameOut.exitCode !== 0) {
            await summary('Build cache: not saved (key changed during the relay, see log)');
            return;
        }
        const name = nameOut.stdout.trim().split('\n').pop().trim();
        const left = minutesLeft();
        if (left < CACHE_MIN_REMAINING_MIN) {
            await summary(`Build cache: not saved (only ${left} min left in this job; ` +
                `next build of this version will be full)`);
            return;
        }
        const room = roomiestDir('orbverse-cache-pack');
        if (room.free < CACHE_MIN_FREE_GB) {
            await summary(`Build cache: not saved (only ${room.free.toFixed(0)} GiB free)`);
            return;
        }
        out = room.dir;
        await io.mkdirP(out);
        // Upload needs time too: give 7z at most 60 % of what is left.
        const packDeadline = Date.now() + Math.floor((jobDeadlineMs() - Date.now()) * 0.6);
        const code = await runUntil('7z', ['a', '-tzip', path.join(out, 'build-cache.zip'),
            `${ROOT}\\build\\src`, CACHE_DIR, '-mx=3', '-mtc=on', `-v${CACHE_VOLUME}`, '-bd'],
            packDeadline);
        await diskReport('after cache archive');
        if (code !== 0) {
            throw new Error(`7z exited with ${code}`);
        }
        fs.copyFileSync(path.join(CACHE_DIR, 'manifest.json'), path.join(out, 'build-cache-manifest.json'));
        const files = fs.readdirSync(out).map(f => path.join(out, f));
        const deadline = jobDeadlineMs();
        const timer = setTimeout(() => {
            // An unfinished upload never becomes a usable artifact; outputs are
            // already written, so end the step instead of hitting the job limit.
            console.error('[orbverse-cache] cache upload ran past the deadline; giving up');
            process.exit(0);
        }, Math.max(0, deadline - Date.now()));
        try {
            await artifact.uploadArtifact(name, files, out,
                {retentionDays: CACHE_RETENTION_DAYS, compressionLevel: 0});
        } finally {
            clearTimeout(timer);
        }
        await summary(`Build cache: saved as \`${name}\` (${files.length} files, ` +
            `${CACHE_RETENTION_DAYS} days)`);
        await pruneOldCaches(token);
    } catch (e) {
        core.warning(`[orbverse-cache] build cache not saved: ${e.message}`);
    } finally {
        if (out) {
            await io.rmRF(out);
        }
    }
}

const DEFAULT_NINJA_JOBS = 4;

// Parallel compile jobs: ORBVERSE_NINJA_JOBS if it is an integer 1..16,
// otherwise DEFAULT_NINJA_JOBS.
function ninjaJobs(value) {
    const n = Number.parseInt(value ?? '', 10);
    if (Number.isInteger(n) && n >= 1 && n <= 16 && String(n) === String(value).trim()) {
        return n;
    }
    if (value) {
        console.log(`ignoring ORBVERSE_NINJA_JOBS=${value} (want 1..16)`);
    }
    return DEFAULT_NINJA_JOBS;
}

async function run() {
    process.on('SIGINT', function() {
    })
    if (core.getInput('mode') === 'check') {
        await runCheck();
        return;
    }
    const finished = core.getBooleanInput('finished', {required: true});
    const from_artifact = core.getBooleanInput('from_artifact', {required: true});
    console.log(`finished: ${finished}, artifact: ${from_artifact}`);
    if (finished) {
        core.setOutput('finished', true);
        return;
    }

    const artifact = new DefaultArtifactClient();
    const token = core.getInput('github-token');
    // Child processes (build.py, the Chromium build) must not see the token.
    delete process.env['INPUT_GITHUB-TOKEN'];
    await diskReport('stage start');

    // Before the cache key: it includes the pinned libclang bindings version.
    await exec.exec('python', ['-m', 'pip', 'install', 'httplib2==0.22.0', 'clang==21.1.7'], {
        cwd: ROOT,
        ignoreReturnCode: true
    });

    if (from_artifact) {
        await exec.exec(process.execPath, [`${import.meta.dirname}\\download.js`, STATE_ARTIFACT,
            `${ROOT}\\build`]);
        await diskReport('after artifact download');
        await exec.exec('7z', ['x', `${ROOT}\\build\\artifacts.zip`, `-o${ROOT}\\build`, '-y']);
        await io.rmRF(`${ROOT}\\build\\artifacts.zip`);
        await diskReport('after unpack');
    } else {
        await tryRestoreCache(token);
    }

    // ninja -j: the windows-2022 runner has 4 vCPU / 16 GB (docs/BUILD.md
    // "Parallel jobs"). Links stay serial without a flag: with use_thin_lto
    // Chromium computes concurrent_links = 1 on a 16 GB machine
    // (build/toolchain/concurrent_links.gni) and forbids setting it by hand.
    // Repository variable ORBVERSE_NINJA_JOBS overrides (e.g. 2 after an OOM).
    const jobs = ninjaJobs(process.env.ORBVERSE_NINJA_JOBS);
    console.log(`ninja jobs: ${jobs}`);
    const ninjaDeadline = ninjaDeadlineMs();
    console.log(`[orbverse-time] job start ${new Date(jobStartMs()).toISOString()}, ninja deadline ` +
        `${new Date(ninjaDeadline).toISOString()} (job limit ${JOB_LIMIT_MIN} min - ` +
        `${STATE_SAVE_MIN} min state save - ${JOB_MARGIN_MIN} min margin; ` +
        `${Math.floor((ninjaDeadline - Date.now()) / 60000)} min from now)`);
    // build.py output also goes to BUILD_LOG: build_errors.py reads every
    // FAILED: ninja step from it.
    const logFd = fs.openSync(BUILD_LOG, 'w');
    const toLog = line => {
        try {
            fs.writeSync(logFd, line + '\n');
        } catch (e) {
            // never fail the build over the error log
        }
    };
    let retCode;
    try {
        retCode = await exec.exec('python', ['build.py', '--ci', '-j', String(jobs),
            '--ninja-deadline', String(Math.floor(ninjaDeadline / 1000))], {
            cwd: ROOT,
            ignoreReturnCode: true,
            listeners: {stdline: toLog, errline: toLog}
        });
    } finally {
        fs.closeSync(logFd);
    }
    await diskReport(`after build.py (exit ${retCode})`);
    const outcome = await stageOutcome(retCode);
    console.log(`[orbverse-stage] ${outcome.action}: ${outcome.reason}`);
    if (outcome.errors > 0) {
        await reportCompileErrors(artifact);
    }
    if (outcome.action === 'finished') {
        core.setOutput('finished', true);
        // package.py writes orbverse_<version>_* (installer, portable zip,
        // chromedriver zip, MSIX packages, SHA256SUMS).
        const globber = await glob.create(`${ROOT}\\build\\orbverse_*`, {matchDirectories: false});
        const packageList = await globber.glob();
        console.log(`Packages: ${packageList.join(', ')}`);
        if (packageList.length === 0) {
            throw new Error('build.py succeeded but no orbverse_* packages were found');
        }
        await uploadWithRetry(artifact, FINAL_ARTIFACT, packageList, `${ROOT}\\build`);
        try {
            await artifact.deleteArtifact(STATE_ARTIFACT);
        } catch (e) {
            // ignored: stage 1 may finish without a state artifact
        }
        await produceCache(artifact, token);
    } else if (outcome.action === 'save-continue') {
        await saveState(artifact, STATE_RETENTION_DAYS);
        core.setOutput('finished', false);
    } else if (outcome.action === 'save-fail') {
        // Keep the work: the same relay state as on a timeout, then fail the
        // job, so the next stage of this run does not start (its needs: fails).
        core.setOutput('finished', false);
        const runId = process.env.GITHUB_RUN_ID;
        let saved = '';
        try {
            await saveState(artifact, FAILED_STATE_RETENTION_DAYS);
            saved = ` Relay state saved as ${STATE_ARTIFACT} (${FAILED_STATE_RETENTION_DAYS} days): ` +
                `after fixing, dispatch build-x64 with resume_from_run=${runId} ` +
                '(docs/BUILD.md "After a compile error").';
        } catch (e) {
            saved = ` Relay state NOT saved: ${e.message}.`;
        }
        await summary(`**Stage failed: ${outcome.errors} compile error(s)** (${outcome.reason}).${saved}`);
        throw new Error(`Build failed: ${outcome.reason}${incrementalHint()}.${saved}`);
    } else {
        throw new Error(`Build failed with exit code ${retCode}${incrementalHint()}`);
    }
}

// Compile check (check-x64.yml, docs/BUILD.md "Compile check job"): restore
// the relay state of run ORBVERSE_RESUME_FROM_RUN exactly like a resumed
// stage 1 (restoreResume), then `build.py --check-only` builds only the
// outputs of ORBVERSE-touched files with ninja -k 0. Never saves, uploads or
// deletes relay state or packages: its only artifact is CHECK_ARTIFACT.
// Fails if there are compile errors (or the check did not complete).
const CHECK_ARTIFACT = 'check-errors';
// ninja stops by job start + this (job limit 360 min): the report still fits.
const CHECK_NINJA_MIN = 330;
const CHECK_LOG = `${ROOT}\\check-build.log`;
const CHECK_DIR = `${ROOT}\\check-errors`;
const CHECK_TARGETS = `${ROOT}\\build\\check-targets.txt`;

async function runCheck() {
    const token = core.getInput('github-token');
    delete process.env['INPUT_GITHUB-TOKEN'];
    const runId = (process.env.ORBVERSE_RESUME_FROM_RUN || '').trim();
    if (!runId) {
        throw new Error('check mode needs resume_from_run (a run that saved build-artifact)');
    }
    await diskReport('check start');
    // Before the cache key check: it includes the pinned libclang bindings.
    await exec.exec('python', ['-m', 'pip', 'install', 'httplib2==0.22.0', 'clang==21.1.7'], {
        cwd: ROOT,
        ignoreReturnCode: true
    });
    // Throws on any problem: a compile check without the tree is pointless.
    await restoreResume(runId, token);

    const deadline = jobStartMs() + CHECK_NINJA_MIN * 60 * 1000;
    const jobs = ninjaJobs(process.env.ORBVERSE_NINJA_JOBS);
    console.log(`[orbverse-time] check: ninja deadline ${new Date(deadline).toISOString()} ` +
        `(${Math.floor((deadline - Date.now()) / 60000)} min from now), ${jobs} jobs`);
    const args = ['build.py', '--ci', '--check-only', '-j', String(jobs),
        '--ninja-deadline', String(Math.floor(deadline / 1000))];
    const glob_ = (process.env.ORBVERSE_CHECK_FILES_GLOB || '').trim();
    if (glob_) {
        args.push('--check-files-glob', glob_);
    }
    const logFd = fs.openSync(CHECK_LOG, 'w');
    const toLog = line => {
        try {
            fs.writeSync(logFd, line + '\n');
        } catch (e) {
            // never fail over the log
        }
    };
    let retCode = -1;
    try {
        retCode = await exec.exec('python', args, {
            cwd: ROOT,
            ignoreReturnCode: true,
            listeners: {stdline: toLog, errline: toLog}
        });
    } catch (e) {
        core.warning(`[orbverse-check] build.py did not run: ${e.message}`);
    } finally {
        fs.closeSync(logFd);
    }
    await diskReport(`after check build.py (exit ${retCode})`);

    let res = {errors: -1, reason: `build.py exit ${retCode}`};
    try {
        await io.rmRF(CHECK_DIR);
        const out = await python(['scripts/build_errors.py', 'finish', '--exit-code', String(retCode),
            '--log', CHECK_LOG, '--out', CHECK_DIR], {silent: true});
        res = JSON.parse(out.stdout.trim().split('\n').pop());
    } catch (e) {
        core.warning(`[orbverse-check] build_errors.py failed: ${e.message}`);
    }
    fs.mkdirSync(CHECK_DIR, {recursive: true});
    const md = path.join(CHECK_DIR, 'compile-errors.md');
    let targetsLine = '';
    if (fs.existsSync(CHECK_TARGETS)) {
        fs.copyFileSync(CHECK_TARGETS, path.join(CHECK_DIR, 'check-targets.txt'));
        targetsLine = fs.readFileSync(CHECK_TARGETS, 'utf8').split('\n')[0];
    }
    let verdict;
    if (res.errors > 0) {
        verdict = `**Compile check: ${res.errors} failed step(s)** (${res.reason}). ${targetsLine}`;
    } else if (retCode === 0) {
        verdict = `**Compile check: clean.** ${targetsLine}`;
    } else if (retCode === BUILD_TIMEOUT_EXIT_CODE) {
        verdict = `**Compile check INCOMPLETE: ninja reached its deadline** with no errors so far. ${targetsLine}`;
    } else {
        verdict = `**Compile check failed before compiling** (${res.reason}); see the job log ` +
            'and check-build.log in the artifact.';
    }
    await summary(verdict);
    if (fs.existsSync(md)) {
        await summary(fs.readFileSync(md, 'utf8'));
    }
    try {
        if (fs.existsSync(CHECK_LOG)) {
            fs.copyFileSync(CHECK_LOG, path.join(CHECK_DIR, 'check-build.log'));
        }
        const files = fs.readdirSync(CHECK_DIR).map(f => path.join(CHECK_DIR, f));
        const artifact = new DefaultArtifactClient();
        await artifact.uploadArtifact(CHECK_ARTIFACT, files, CHECK_DIR, {retentionDays: 14});
    } catch (e) {
        core.warning(`[orbverse-check] ${CHECK_ARTIFACT} not uploaded: ${e.message}`);
    }
    if (retCode !== 0) {
        throw new Error(verdict.replace(/\*\*/g, ''));
    }
}

function incrementalHint() {
    try {
        const m = JSON.parse(fs.readFileSync(path.join(CACHE_DIR, 'manifest.json'), 'utf8'));
        if (m.generation > 0) {
            return ' (incremental build from the build cache' +
                (m.seeded_from ? `, seeded from run ${m.seeded_from.run_id}` : '') +
                (m.resumed_from ? `, resumed from run ${m.resumed_from.run_id}` : '') +
                ': if this is not a real compile error, re-run with force_full_build or ' +
                '"[full build]" in the commit message)';
        }
    } catch (e) {
        // no manifest
    }
    return '';
}

// What the stage does after build.py (scripts/build_errors.py stage_outcome):
// finished | save-continue | save-fail | fail. Also writes ERRORS_DIR.
// Without a usable answer from Python, decide by the exit code alone.
async function stageOutcome(retCode) {
    try {
        await io.rmRF(ERRORS_DIR);
        const out = await python(['scripts/build_errors.py', 'finish', '--exit-code', String(retCode),
            '--log', BUILD_LOG, '--out', ERRORS_DIR, '--run-id', String(process.env.GITHUB_RUN_ID || '')],
            {silent: true});
        const res = JSON.parse(out.stdout.trim().split('\n').pop());
        if (['finished', 'save-continue', 'save-fail', 'fail'].includes(res.action)) {
            return res;
        }
        throw new Error(`unknown action ${res.action}`);
    } catch (e) {
        core.warning(`[orbverse-stage] build_errors.py failed (${e.message}); deciding by exit code`);
        const action = retCode === 0 ? 'finished' : retCode === BUILD_TIMEOUT_EXIT_CODE ? 'save-continue' :
            retCode === NINJA_FAILED_EXIT_CODE ? 'save-fail' : 'fail';
        return {action, reason: `build.py exit ${retCode}`, errors: 0};
    }
}

// Job summary + artifact compile-errors. Best effort.
async function reportCompileErrors(artifact) {
    try {
        const md = path.join(ERRORS_DIR, 'compile-errors.md');
        if (!fs.existsSync(md)) {
            return;
        }
        await summary(fs.readFileSync(md, 'utf8'));
        const files = fs.readdirSync(ERRORS_DIR).map(f => path.join(ERRORS_DIR, f));
        try {
            await artifact.deleteArtifact(ERRORS_ARTIFACT);
        } catch (e) {
            // none yet (an earlier stage of this run may have uploaded one)
        }
        await artifact.uploadArtifact(ERRORS_ARTIFACT, files, ERRORS_DIR, {retentionDays: 14});
    } catch (e) {
        core.warning(`[orbverse-stage] compile errors not uploaded: ${e.message}`);
    }
}

// Pack build/src (+ build/orbverse-cache, the build cache metadata, which
// travels with the tree) and upload it as the relay state artifact. ninja
// stopped by its deadline, so STATE_SAVE_MIN are left for this.
async function saveState(artifact, retentionDays) {
    await new Promise(r => setTimeout(r, 5000));
    const parts = [`${ROOT}\\build\\src`];
    if (fs.existsSync(CACHE_DIR)) {
        parts.push(CACHE_DIR);
    }
    console.log(`[orbverse-time] saving relay state, ${minutesLeft()} min left in this job`);
    await exec.exec('7z', ['a', '-tzip', `${ROOT}\\artifacts.zip`,
        ...parts, '-mx=3', '-mtc=on'], {ignoreReturnCode: true});
    await diskReport('after 7z archive');
    await uploadWithRetry(artifact, STATE_ARTIFACT, [`${ROOT}\\artifacts.zip`], ROOT, retentionDays);
}

run().catch(err => core.setFailed(err.message));
