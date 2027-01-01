# AGX Orin agent execution archive

Initialized 2026-12-11 KST. AGX-01 environment observations, an initial clock diagnostic, and a measured CPU-only single-thread microbaseline are recorded. A bounded runtime prototype and a synthetic CPU scheduler diagnostic are tracked in separate PR #5; the diagnostic has incomplete invocation metadata and does not establish a calibrated application baseline or improvement.

This is the evidence hub for all agents (Codex, Claude Code, ChatGPT and the owner). Planning documents remain elsewhere in this project. Record what actually happened, not speculative results.

| Location | Purpose |
|---|---|
| [environment/](environment/README.md) | Sanitized hardware/software snapshots, dependencies and changes |
| [sessions/](sessions/README.md) | Timestamped work sessions, commands, outputs, successes, failures |
| [experiments/](experiments/README.md) | Run IDs, configs, manifests, sanitized evidence including failed runs |
| [results/](results/README.md) | Baseline/proposed comparison, graphs, analysis and limitations |
| [reviews/](reviews/README.md) | Code/design/evidence reviews and independent verification |
| [handoff/](handoff/LATEST.md) | Current next action, blockers and inter-agent transfer |
| [../troubleshooting/](../troubleshooting/README.md) | Canonical problem, root cause, attempted fixes and regression evidence |
| [../docs/adr/](../docs/adr/0001-shared-testbed.md) | Architecture decisions and alternatives |
| [../docs/achievement-register.md](../docs/achievement-register.md) | Resume-grade reviewed claims |
| [../log.md](../log.md) | Chronological project summary and links |

## Workflow (mandatory)
1. Start: read README, AGENTS, STATUS, BACKLOG, LATEST, relevant research design and existing issues. Claim task/branch, confirm scope, record start timestamp KST and source commit.
2. Execute: preserve actual command, exit code, sanitized output, environment ID, source changes, hypothesis/test and observed results. Record failures promptly in a TS case when meaningful. No fabricated run or owner opinion.
3. Test: assign unique run ID; save manifest/config, actual test logs, compact CSV/JSON, metrics and limitations. For a benchmark use credible matched baselines, repeat runs, guards and uncertainty. Failed/invalid runs remain indexed.
4. Finish: save one session report; update applicable indices, log, STATUS and BACKLOG; link TS/ADR/results; record what remains and update handoff. Review before claiming verified.
5. Sync: use scoped task branch and authorized Git access; commit/push and open PR, review before merge. Report actual evidence links and branch/PR/commit. If blocked, retain local work and mark NOT_SYNCED; never overwrite another agent or force push.

## IDs and paths
- Session: YYYYMMDD-HHMMSS-KST-AGENT-TASK (add suffix on collision), one .md file in sessions/.
- Environment: ENV-YYYYMMDD-HHMMSS-PLATFORM, one .md snapshot in environment/.
- Run: RUN-YYYYMMDD-HHMMSS-TRACK-TASK-variant-seed-rNN, one directory under experiments/YYYY-MM-DD/; use unique suffix on collision.
- Result: RES-TRACK-EXPERIMENT-YYYYMMDD-HHMMSS, one directory under results/.
- TS IDs use existing troubleshooting conventions; review IDs REV-YYYYMMDD-HHMMSS-AGENT-TASK.
Use KST (UTC+09:00) explicitly; preserve UTC if the device logs UTC. Use actual clock, not invented timestamps. Track values COMMON, EE, SW, CROSS. IDs are examples, not observed data.

## Publication and size
This repository may be public and served by GitHub Pages. Commit only sanitized evidence: no secrets, keys, tokens, personal info, private paths, device serial/MAC, private network details, full environment dumps, or third-party confidential material. Keep compact text/CSV/JSON and selected graphs, not build caches, large models, binaries or full profiling dumps. Large/private raw artifacts stay in an owner-approved storage location; record permitted artifact ID, SHA-256, availability and limits, not a sensitive URL. No automatic indiscriminate log upload. Every claim must point to evidence accessible to its intended reviewer or explicitly disclose the gap.
