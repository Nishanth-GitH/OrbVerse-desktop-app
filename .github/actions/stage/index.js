// Copyright 2022 The ungoogled-chromium Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in ungoogled-chromium-windows/LICENSE.
//
// Adapted for ORBVERSE from ungoogled-chromium-windows .github/actions/stage.
// ORBVERSE changes: C:\orbverse root, orbverse_* artifact names, disk reports,
// x64 only, intermediate artifact deleted once the build has finished.
import * as core from '@actions/core';
import * as io from '@actions/io';
import * as exec from '@actions/exec';
import { DefaultArtifactClient } from '@actions/artifact';
import * as glob from '@actions/glob';

const BUILD_TIMEOUT_EXIT_CODE = 124;
const ROOT = 'C:\\orbverse';
const STATE_ARTIFACT = 'build-artifact';
const FINAL_ARTIFACT = 'orbverse-x64';

async function diskReport(label) {
    await exec.exec('pwsh', ['-NoProfile', '-Command',
        `Write-Host '[orbverse-disk] ${label}'; Get-PSDrive -PSProvider FileSystem | ` +
        `Format-Table Name, @{n='UsedGB';e={[math]::Round($_.Used/1GB,1)}}, ` +
        `@{n='FreeGB';e={[math]::Round($_.Free/1GB,1)}} -AutoSize`], {ignoreReturnCode: true});
}

async function uploadWithRetry(artifact, name, files, rootDir) {
    for (let i = 0; i < 5; ++i) {
        try {
            await artifact.deleteArtifact(name);
        } catch (e) {
            // ignored
        }
        try {
            await artifact.uploadArtifact(name, files, rootDir, {retentionDays: 4, compressionLevel: 0});
            return;
        } catch (e) {
            console.error(`Upload artifact failed: ${e}`);
            // Wait 10 seconds between the attempts
            await new Promise(r => setTimeout(r, 10000));
        }
    }
    throw new Error(`Upload of artifact ${name} failed 5 times`);
}

async function run() {
    process.on('SIGINT', function() {
    })
    const finished = core.getBooleanInput('finished', {required: true});
    const from_artifact = core.getBooleanInput('from_artifact', {required: true});
    console.log(`finished: ${finished}, artifact: ${from_artifact}`);
    if (finished) {
        core.setOutput('finished', true);
        return;
    }

    const artifact = new DefaultArtifactClient();
    await diskReport('stage start');

    if (from_artifact) {
        await exec.exec(process.execPath, [`${import.meta.dirname}\\download.js`, STATE_ARTIFACT,
            `${ROOT}\\build`]);
        await diskReport('after artifact download');
        await exec.exec('7z', ['x', `${ROOT}\\build\\artifacts.zip`, `-o${ROOT}\\build`, '-y']);
        await io.rmRF(`${ROOT}\\build\\artifacts.zip`);
        await diskReport('after unpack');
    }

    await exec.exec('python', ['-m', 'pip', 'install', 'httplib2==0.22.0', 'clang==21.1.7'], {
        cwd: ROOT,
        ignoreReturnCode: true
    });
    const retCode = await exec.exec('python', ['build.py', '--ci', '-j', '2'], {
        cwd: ROOT,
        ignoreReturnCode: true
    });
    await diskReport(`after build.py (exit ${retCode})`);
    if (retCode === 0) {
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
    } else if (retCode === BUILD_TIMEOUT_EXIT_CODE) {
        await new Promise(r => setTimeout(r, 5000));
        await exec.exec('7z', ['a', '-tzip', `${ROOT}\\artifacts.zip`,
            `${ROOT}\\build\\src`, '-mx=3', '-mtc=on'], {ignoreReturnCode: true});
        await diskReport('after 7z archive');
        await uploadWithRetry(artifact, STATE_ARTIFACT, [`${ROOT}\\artifacts.zip`], ROOT);
        core.setOutput('finished', false);
    } else {
        throw new Error(`Build failed with exit code ${retCode}`);
    }
}

run().catch(err => core.setFailed(err.message));
