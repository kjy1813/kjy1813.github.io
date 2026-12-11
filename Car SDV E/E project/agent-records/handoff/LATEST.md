# Latest handoff — ZonalSDV

Updated: 2026-12-12 03:36 KST. Author: Hephaestus (OpenCode). Stage M0 / IN_PROGRESS.
- Primary target: Jetson AGX Orin. Optional Nano/MCU/PC later.
- PR #1 (`sdv/AGX-01-inventory`) is MERGED. PR #2 (`sdv/CP-02-contract-proposal`) is OPEN against `main`; this follow-up clarifies timestamp/status semantics, metric definition, unit/schema alignment, owner approval and sanitized current-state records. Re-review and merge are pending; check the live PR for its current head SHA.
- CP-02 owner-approved design directions are now documented: initial periods/deadlines and phase semantics, SI-typed synthetic signals, initial scenarios/partitions, AGX-calibrated compute costs, bounded queues, independent deadline/freshness/TTL, newest-valid-first queued AI semantics shared with baselines, CLOCK_MONOTONIC and the synthetic 30+20=50 ms fallback budget. Numeric fixture/workload/queue/freshness/TTL inputs and acceptable timing uncertainty remain configurable or unmeasured.
- PR #3 (`sdv/R-01-workload-core`) is OPEN and stacked on PR #2. Its existing C++17 workload/accounting prototype and recorded 26 standalone checks are being reused; no replacement implementation is planned. The current branch has reproduced those 26 checks locally.
- The AGX Orin Developer Kit is confirmed on kernel `6.8.12-1021-tegra`; no GPU workload is being launched. Workspace-local CMake/CTest 3.28.3 and Ninja 1.11.1 are available under `$CAR_PROJECT/.tools/root/usr`; system packages and persistent settings were not changed. Board revision, JetPack release and physical CAN transceiver readiness remain unknown. NVCC 13.2 lookup workaround is documented in [TS-CP-001](../../troubleshooting/TS-CP-001-nvcc-not-on-path.md).
- No CMake/CTest run, calibrated clock uncertainty or integrated workload benchmark is yet established. Do not claim runtime performance, safety, physical CAN or HIL verification.
- The current task session/evidence record is still in progress; historical CP-02 continuation records remain as timestamped history. Markdown LSP is unavailable in this workspace.
- Next: complete CP-02 review fixes, merge PR #2 after verification, merge the updated CP-02 branch into PR #3 without force-push, extend timestamp/reason/accounting tests, then run CMake/CTest and a CPU-only calibration/baseline with separate run evidence.

After each session, update this pointer; session files preserve history. Use TEMPLATE.md. If multiple agents are working, list each active task/branch and unresolved conflict; do not overwrite another agent's progress.
