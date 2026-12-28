// Adapted from ungoogled-chromium-windows (BSD-3-Clause, see ungoogled-chromium-windows/LICENSE).
import { DefaultArtifactClient } from '@actions/artifact';

// Runs in a separate process so file handles leaked by failed download retries
// in @actions/artifact are released before the downloaded archive is extracted.
// Optional third argument: id of ANOTHER workflow run of this repository
// (build cache); needs ORBVERSE_GH_TOKEN with actions: read.
async function run() {
    const [artifactName, path, runId] = process.argv.slice(2);
    const artifact = new DefaultArtifactClient();
    let options = {};
    if (runId) {
        const [owner, repo] = process.env.GITHUB_REPOSITORY.split('/');
        options = {findBy: {token: process.env.ORBVERSE_GH_TOKEN, workflowRunId: Number(runId),
            repositoryOwner: owner, repositoryName: repo}};
    }
    const artifactInfo = await artifact.getArtifact(artifactName, options);
    await artifact.downloadArtifact(artifactInfo.artifact.id, {path, ...options});
}

run().catch(err => {
    console.error(err);
    process.exit(1);
});
