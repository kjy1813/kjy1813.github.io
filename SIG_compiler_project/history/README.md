# Source History Archive

This directory preserves a portable, source-only view of project history so the canonical project can be reviewed without depending on the separate website repository or this conversation.

For the 2026-12-07 snapshot:

- `2026-12-07/project_commits.patch` contains the committed project-path history from initial project creation through the published baseline commit. It excludes unrelated website paths.
- `2026-12-07/before_source.tar.gz` is the complete published project tree immediately before the current continuation changes.
- `2026-12-07/after_source.tar.gz` is the resulting project source tree, excluding this history archive directory to avoid recursive packaging.
- `2026-12-07/continuation.patch` is the unified before/after diff for the continuation changes.
- `2026-12-07/SHA256SUMS` records hashes for all four artifacts; `2026-12-07/manifest.md` records the source commit and scope.

The GitHub publication branch retains the commit-by-commit history. The patch archive is an additional portable copy of changes restricted to `SIG_compiler_project/`. Generated binaries, `.git/`, container volumes, `.omo/`, credentials, and unrelated website content are excluded.
