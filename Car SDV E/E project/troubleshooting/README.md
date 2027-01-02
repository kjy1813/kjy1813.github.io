# Troubleshooting register

Purpose: durable technical evidence for collaborative debugging and interviews. Record actual reproducible issues, including unsuccessful attempts and negative optimization results. Do not invent incidents. Planned risks can be tracked separately.

## Index
| ID | Track | Symptom | Status | Evidence |
|---|---|---|---|---|
| TS-CP-001 | COMMON | `nvcc` command not found although CUDA toolkit is installed | OPEN | [Case](TS-CP-001-nvcc-not-on-path.md), [AGX-01 session](../agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md) |
| TS-SW-001 | SW | No-Git provenance test discovers an enclosing CI checkout | FIXED_PENDING_VERIFICATION | [Case](TS-SW-001-provenance-fixture-git-discovery.md) |
| TS-SW-002 | SW | Nsight process-tree capture retains CUDA/NVTX but no CPU scheduling rows | INVESTIGATING | [Case](TS-SW-002-nsight-process-tree-scheduling-absent.md), [run](../agent-records/experiments/2026-12-19/RUN-20261219-030000-R07-NSIGHT-OVERLAP-CONTROLS/summary.md) |

Create TS-EE-001, TS-SW-001 or TS-CP-001 sequentially within each track after checking the index and concurrent work. Use TEMPLATE.md to create a case file, update index and log.md, link related task/run/ADR. Status OPEN / INVESTIGATING / FIXED_PENDING_VERIFICATION / VERIFIED / WONT_FIX. Preserve failed attempts and unresolved hypotheses. Never claim fixed based solely on compilation or a single favorable run.

Capture exact time KST when available, environment, observed symptoms, minimal reproducible case, diagnostic traces, hypotheses, experiments, root cause evidence, fix, before/after comparison, regressions and prevention. Keep credentials and sensitive machine identifiers out of public files. Store only isolated bench evidence.

## Link to AGX execution sessions
Keep this directory as the canonical incident and troubleshooting register. Each actual issue links the originating session in ../agent-records/sessions/ and related run in ../agent-records/experiments/ if applicable. Session reports link the TS case instead of copying its full diagnosis. Failed attempts remain in the case; unresolved issues and next actions also appear in the handoff.
