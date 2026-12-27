# Vendored ungoogled-chromium-windows glue

Unmodified copy of the build inputs of
https://github.com/ungoogled-software/ungoogled-chromium-windows at the commit
in `UPSTREAM_COMMIT` (tag matching Chromium 159.0.8154.112-1): `patches/`,
`downloads.ini`, `flags.windows.gn`, `pruning.list`, `domain_substitution.list`,
`revision.txt`, `devutils/`. Licence: `LICENSE` (BSD-3-Clause).

The scripts adapted from upstream (`build.py`, `package.py`,
`.github/actions/*`) live at the repo root. To rebase: replace these files with
the new upstream versions, then diff upstream's build.py/package.py/actions
against ours and carry over changes.
