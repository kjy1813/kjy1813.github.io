# Latest handoff — ZonalSDV

Updated: 2026-12-12 03:36 KST. Author: Hephaestus (OpenCode). Stage M0 / IN_PROGRESS.
- Primary target: Jetson AGX Orin. Optional Nano/MCU/PC later.
- PR #1 (`sdv/AGX-01-inventory`) and PR #2 (`sdv/CP-02-contract-proposal`) are MERGED to `main`; PR #2 merge commit is `6a1664f563a038faf21fcf67a3e5ac97df54d4c4`.
- CP-02 owner-approved design directions are now documented: initial periods/deadlines and phase semantics, SI-typed synthetic signals, initial scenarios/partitions, AGX-calibrated compute costs, bounded queues, independent deadline/freshness/TTL, newest-valid-first queued AI semantics shared with baselines, CLOCK_MONOTONIC and the synthetic 30+20=50 ms fallback budget. Numeric fixture/workload/queue/freshness/TTL inputs and acceptable timing uncertainty remain configurable or unmeasured.
- PR #3 (`sdv/R-01-workload-core`) remains OPEN and is being updated with a normal merge of `main`. Its existing C++17 workload/accounting prototype and 26 standalone checks are being reused; no replacement implementation is planned.
- The AGX Orin Developer Kit is confirmed on kernel `6.8.12-1021-tegra`; no GPU workload is being launched. Workspace-local CMake/CTest 3.28.3 and Ninja 1.11.1 are available under `$CAR_PROJECT/.tools/root/usr`; system packages and persistent settings were not changed. Board revision, JetPack release and physical CAN transceiver readiness remain unknown. NVCC 13.2 lookup workaround is documented in [TS-CP-001](../../troubleshooting/TS-CP-001-nvcc-not-on-path.md).
- The 26-check G++ command was rerun successfully against PR #3 before the merge. No CMake/CTest run, calibrated clock uncertainty or integrated workload benchmark is yet established. Do not claim runtime performance, safety, physical CAN or HIL verification.
- The current task session/evidence record is still in progress; historical CP-02 continuation records remain as timestamped history. Markdown LSP is unavailable in this workspace.
- Next: finish conflict resolution on PR #3 without rewriting commits, add contract negative tests and CMake/CTest, then run CPU-only clock calibration and a scoped workload baseline with separate run evidence.

After each session, update this pointer; session files preserve history. Use TEMPLATE.md. If multiple agents are working, list each active task/branch and unresolved conflict; do not overwrite another agent's progress.
