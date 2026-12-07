# Archive Manifest: 2026-12-07

## Snapshot boundary

- Published project baseline: `publish/rt-mlir-ai-handoff` at `7d827adc5467d81956d4c659b3dc1063e333ef26`.
- `before_source.tar.gz` is the project path at that commit, before this continuation's documentation and log updates.
- `continuation.patch` is the staged, binary-safe Git diff from that commit to the continuation source changes. It contains only `SIG_compiler_project/` paths.
- `after_source.tar.gz` is the publication staging tree synchronized from canonical `/home/junyeong/sig_project/`, with the archive's own dated directory excluded to avoid recursion. It includes source, reports, raw CSV, documentation, and the synchronized dated `log.md`. The published tree retains its pre-existing empty `.gitkeep` placeholder, which is absent from the canonical source folder.
- `project_commits.patch` is the chronological patch history for the project path from the initial project-directory commit through the published baseline above. Website paths are excluded.

## Exclusions and interpretation

The after snapshot excludes `.git/`, generated `build/`, `.omo/`, and `history/2026-12-07/` itself. No container volumes or credentials are included. The source history patch and before/after snapshots are portable supplements; the publication branch remains the authority for commit metadata. The canonical source folder itself has no Git history.

This archive records code and documentation states, not a claim that the latest matrix was rerun during archive creation. The 80-row GPU experiment evidence remains the dated report and CSV; the 80-trial matrix was not run under Sanitizer. Nsight trace and AISA impact measurements remain unavailable, and M1 remains incomplete.

`SHA256SUMS` verifies the four archive artifacts. Run `sha256sum --check SHA256SUMS` from this directory before relying on them.
