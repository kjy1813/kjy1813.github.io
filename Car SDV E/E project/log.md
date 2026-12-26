# Project log

All times KST (UTC+09:00); if exact minute unavailable use date and explicitly mark time unspecified. Append-only record; correct errors with a new entry, not silent edits.

## 2026-12-11 (KST, time unspecified) — Kickoff / M0
- Actor: ChatGPT; user selected shared-platform, two-project approach and requested GitHub collaboration documentation.
- Work: established ZonalSDV scope, P1 E/E architecture/function mapping and P2 SDV integration/runtime, common testbed, provisional requirements, validation/safety plans, roadmap and backlog.
- Decision: one common hardware environment, separate technical hypotheses and evidence. Initial documentation only.
- Evidence: README, ADR-0001, roadmap, track specs and requirements.
- Tests: none. No code build, hardware connection, benchmark or safety certification performed.
- Blockers: hardware and toolchain inventory, precise vehicle model and interfaces, clock synchronization, degree/role verification for future postings.
- Next: CP-01 inventory; CP-02 workload/interface design; EE-01 and SW-01 in parallel after shared schema.

## Entry template
Date/time KST:
Actor / Task:
Base commit / branch:
Objective:
Changes:
Commands and environment:
Observed results (include failures):
Evidence:
Decision / next steps:

## 2026-12-11 (KST, time unspecified) — Performance-first and troubleshooting policy
- Actor: ChatGPT; user requested meaningful resume-grade performance improvements and troubleshooting records.
- Decision: each track targets independently verified performance improvement, with credible baseline, root-cause analysis, fair comparison, repeatability and regression evidence. Candidate target ranges remain provisional until baseline measurement.
- Changes: performance plan, achievement register, troubleshooting index/template, collaboration rules, roadmap, backlog, track objectives and validation protocol.
- Tests: documentation changes only; no hardware/software benchmark executed; no observed incident or verified performance improvement yet.
- Next: CP-01/CP-02, then baseline profiling and selection of primary KPIs. Track failures continuously.

## 2026-12-11 (KST, time unspecified) — ADR-0002 AGX-first primary platform
- Actor: ChatGPT; user explicitly selected AGX Orin as the initial development and evaluation platform, with Orin Nano or other hosts only if expansion is useful.
- Decision: AGX-only development, virtual ECUs and all core P1/P2 optimization measurements are on the critical path. Optional physical MCU/CAN, Orin Nano zone and PC/CI are gated expansions, not prerequisites.
- Changes: ADR-0002, common-platform architecture, README, roadmap, backlog, project-specific measurement guidance, collaboration and status docs.
- Evidence: documentation commit. No code execution, hardware inventory or measured performance yet.
- Next: AGX-01 environment and hardware capabilities; AGX-02 virtual ECU baseline; compare proposed vs baseline on the same AGX.

## 2026-12-11 (KST, time unspecified) — Research-first detailed design v0.2
- Actor: ChatGPT; owner requested personal differentiation, technical depth, meaningful problem solving, performance and an evidence-based personal conclusion.
- Decision/proposal: common thesis on conditional centralization; P1 scenario-aware robust placement; P2 interference/slack-aware AI admission. Owner's stated project goals are confirmed; technical hypotheses and conclusion are not yet confirmed.
- Work: initial public literature/doc screening, detailed system design, algorithm definitions, comparison/falsification protocol, weekly implementation packages, owner decision and conclusion templates.
- Evidence: planning documents only. No hardware commands, code builds, performance data, resolved incidents or literature reproduction executed. Prior art does not establish novelty.
- Next: AGX-01 inventory, R-01/R-02 shared workload & instrumentation; freeze baselines before choosing improvements.

## 2026-12-11 22:36 KST (request time) — Agent execution evidence archive
- Actor: ChatGPT; owner requested all project work performed on AGX Orin, results, process, problems and troubleshooting be captured on GitHub.
- Change: created agent-records/ with structured environment/session/experiment/result/review/handoff templates and indices; updated collaboration rules and links to canonical troubleshooting and achievement registers.
- Evidence: documentation commit only; no AGX access, hardware commands, code builds, test results or observed incidents.
- Next: executing agent records AGX-01 environment snapshot and first session, then commits/pushes scoped evidence and reports PR/commit and sync status.

## 2026-12-11 22:51 KST — First AGX-01 / CP-01 inventory session
- Actor: Hephaestus (OpenCode); task start 22:48 KST; branch `sdv/AGX-01-inventory`; source/base commit `cde6582`.
- Commands/environment: cloned the provided repository in the local workspace; verified clean latest `main`; performed read-only OS/kernel/device/L4T, compiler/runtime, storage, power/thermal, interface and clock checks on the NVIDIA Jetson AGX Orin Developer Kit. Exact sanitized observations and exit outcomes are in the session report and environment snapshot.
- Observed: Ubuntu 24.04.4; kernel 6.8.12-tegra; L4T R39.2.1; MODE_50W; GCC/G++ 13.3.0; Python 3.12.3; Docker 29.7.2; TensorRT library package 10.16.2.10. CMake/NVCC unavailable; TensorRT Python binding unavailable; can0/can1 DOWN; no vcan0. Board revision and JetPack version not confirmed.
- Changes: added a sanitized environment snapshot and session report; updated their indices, active backlog claim, project status and handoff. No code or device configuration changed; no package install, build, benchmark, physical CAN test or performance claim.
- Failures/limitations: no project build attempted because CMake/NVCC are unavailable. `timeout 3s tegrastats --interval 1000` yielded two valid samples and exit 124 because the deliberate timeout stopped the continuous collector. Markdown LSP diagnostics unavailable because no `.md` server is configured.
- Evidence: `agent-records/environment/ENV-20261211-224804-AGX-ORIN.md`; `agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md`.
- Next: complete outstanding AGX inventory checks; seek owner approval before environment/package changes; then review CP-02/R-01 workload and interface decisions. GitHub sync and PR remain pending until verified.

## 2026-12-11 22:55 KST — AGX-01 initial inventory sync and handoff
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01, branch `sdv/AGX-01-inventory`; session 20261211-224804-KST-HEPHAESTUS-AGX-01.
- Changes: committed sanitized environment, session report and index, backlog/status, chronological entry and handoff as five scoped commits (`64c8999`, `62b49d8`, `6b9f06d`, `86e04fb`, `40606b3`). No project code or AGX configuration changed.
- Commands/results: `GIT_MASTER=1 git diff --check` passed before commits; `GIT_MASTER=1 git push -u origin sdv/AGX-01-inventory` succeeded. `gh pr create ...` created PR #1; `gh pr view 1 --json state,url,headRefName,baseRefName,isDraft` confirmed OPEN, base `main`, head `sdv/AGX-01-inventory`.
- Evidence: environment/session records linked above. Markdown LSP diagnostics could not run because no Markdown server is configured; no software build/test applies to this documentation-only inventory.
- State/limitation: PR is open and not merged/reviewed. AGX-01/CP-01 remains IN_PROGRESS pending board revision, JetPack/CUDA/driver, profiling, CAN and permissions follow-up; CMake/NVCC are unavailable. No benchmark or improvement claim.
- Next: complete missing read-only inventory; get owner direction before installing toolchain packages or changing device/network settings; then continue CP-02/R-01.

## 2026-12-11 23:00 KST — TS-CP-001 NVCC command lookup diagnosis
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01, same AGX Orin environment and branch `sdv/AGX-01-inventory`.
- Symptom: bare `nvcc --version` returned `command not found` (exit 127), initially appearing to indicate no CUDA compiler.
- Diagnosis: `cuda-nvcc-13-2 13.2.86-1` and `cuda-toolkit-13-2 13.2.2-1` are installed; executable exists at `/usr/local/cuda-13.2/bin/nvcc`; that directory is absent from active PATH. Running `PATH=/usr/local/cuda-13.2/bin:$PATH nvcc --version` returned release 13.2, V13.2.86 (exit 0). Nsight Systems 2025.6.3 and GDB 15.1 also confirmed. `can0`/`can1` use `mttcan`, both DOWN.
- Root cause: command lookup PATH omission, not missing CUDA/NVCC package. No persistent PATH, package, device or network setting changed. CMake remains uninstalled; no project build was attempted.
- Evidence: [TS-CP-001](troubleshooting/TS-CP-001-nvcc-not-on-path.md), [session report](agent-records/sessions/20261211-224804-KST-HEPHAESTUS-AGX-01.md), [environment snapshot](agent-records/environment/ENV-20261211-224804-AGX-ORIN.md).
- Status/next: cause and scoped workaround verified; TS remains OPEN until intended build environment and CMake readiness are resolved. Continue missing AGX inventory; seek owner direction before persistent PATH/package changes.

## 2026-12-11 23:11 KST — AGX-01 / CP-01 read-only inventory continuation
- Actor / task: Hephaestus (OpenCode), continuation session `20261211-231150-KST-HEPHAESTUS-AGX-01-CONT`, branch `sdv/AGX-01-inventory`, source commit `34b4d19`.
- Commands/environment: confirmed PR #1 still OPEN and branch clean; checked model board-ID properties, filtered NVIDIA driver version, GPU device-node read/write access, `can0`/`can1` details, and JetPack/L4T package state. Exact sanitized outputs are in the continuation session and environment records.
- Observed: board-ID properties unavailable; NVRM release build `r595_00`; GPU control/GPU nodes readable and writable, nvmap readable/not writable; CAN interfaces use `mttcan`, both DOWN/CAN STOPPED with 50 MHz controller clocks; JetPack meta-package absent, L4T core 39.2.1.
- Root cause/decision: no new failure found; board revision/JetPack cannot be inferred from unavailable properties/package. No CAN activation, serial-number read, package install, permission change, or persistent PATH update.
- Changes: added follow-up environment/session records; updated indices, README status wording, BACKLOG, STATUS, log and handoff. No source code, benchmark or hardware configuration change.
- Limits: no physical CAN transceiver/bus evidence, no full permission audit, no CMake install/build, and no performance run. PR #1 was open at the beginning of continuation; updated records remain pending push at this log timestamp.
- Next: owner direction before package or persistent shell/device changes; then CP-02/R-01 interface/workload review. AGX-01 remains IN_PROGRESS while explicit unknowns are reviewed.

## 2026-12-11 23:18 KST — AGX inventory continuation pushed for review
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01 continuation on `sdv/AGX-01-inventory`.
- Sync: `GIT_MASTER=1 git push` succeeded. `GIT_MASTER=1 git ls-remote origin refs/heads/sdv/AGX-01-inventory` returned `324fb4efe412f40746e371b09d9f0da29566903b`; `gh pr view 1 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed PR #1 OPEN with matching head hash and base `main`.
- Contents: follow-up environment/session evidence, root README correction, status/backlog/log/handoff updates. No code or device-setting changes.
- State: review pending; AGX-01 remains IN_PROGRESS because exact board revision/JetPack and physical CAN readiness are unconfirmed, and CMake is absent. No benchmark or performance claim.

## 2026-12-11 23:20 KST — Session closeout records synchronized
- Actor / task: Hephaestus (OpenCode), AGX-01 / CP-01 continuation.
- Commands/results: `GIT_MASTER=1 git push` succeeded; remote update was `324fb4e..6dd7d9a`. `GIT_MASTER=1 git ls-remote origin refs/heads/sdv/AGX-01-inventory` and `gh pr view 1 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed remote branch/PR head `6dd7d9a8820eeced3e192a6af0bb7798b671ba86`; PR #1 OPEN, base `main`. `GIT_MASTER=1 git status --short --branch` showed a clean branch; `GIT_MASTER=1 git diff --check` passed.
- Changed: session end/index, active backlog, status and handoff now reflect this continuation and verified sync. No project code or hardware configuration changed.
- Next: review PR #1; AGX-01 remains IN_PROGRESS until board revision/JetPack and physical CAN readiness are resolved or explicitly accepted as unavailable; CMake setup requires owner direction.

## 2026-12-11 23:30 KST — CP-02 / R-01 contract proposal started
- Actor / task: Hephaestus (OpenCode), session `20261211-233027-KST-HEPHAESTUS-CP-02`; source commit `b108bef`; branch `sdv/CP-02-contract-proposal`, stacked on the open AGX-01 branch.
- Context: PR #1 was confirmed OPEN. Existing requirements/system/validation/research docs had candidate periods and field lists but no complete typed workload contract, terminal-conservation rule or empirical clock-uncertainty acceptance plan.
- Changes: added [CP-02 contract proposal](common-platform/CP-02-CONTRACT-PROPOSAL.md), linked it from README/SYSTEM-DESIGN, and updated the active backlog, status, session index and handoff. No code or device setting changed.
- Decision discipline: workload/clock choices remain PROPOSED. Payload/cost/seed/TTL/queue fields and clock API/precision require owner review or calibration. Noted SAF-01's 50 ms vs non-functional 30 ms detection-target discrepancy without selecting a value.
- Failure/limitation: attempted `git switch -c sdv/CP-02-contract-proposal` returned exit 128 because the local branch already existed; inspection found it checked out at `b108bef`, with no remote ref. No branch or existing work was overwritten. No build/test/clock calibration was run.
- Next: validate and sync a stacked PR #2 targeting `sdv/AGX-01-inventory`; keep proposal unimplemented until owner review. AGX-01/PR #1 remains open.

## 2026-12-11 23:43 KST — CP-02 proposal pushed as stacked PR #2
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 session `20261211-233027-KST-HEPHAESTUS-CP-02`.
- Changes: proposal, project links/status, session report/index, log and handoff committed on `sdv/CP-02-contract-proposal`; no code or device setting changed.
- Sync: push succeeded. `gh pr view 2 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed [PR #2](https://github.com/kjy1813/kjy1813.github.io/pull/2) OPEN at `c68aa7d`, base `sdv/AGX-01-inventory`; PR #1 remains OPEN at `b108bef` over `main`. Neither is merged.
- Verification limits: document cross-review only; `git diff --check` passed before commits. No schema tests, implementation, build, clock calibration or benchmark run. Markdown LSP is unavailable in this workspace.
- Next: owner reviews CP02-D1 through D7 and the 50 ms vs 30 ms safety detection target discrepancy. Keep all proposed fields unapproved until decisions are recorded.

## 2026-12-11 23:48 KST — CP-02 session closeout verified
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 session `20261211-233027-KST-HEPHAESTUS-CP-02`.
- Commands/results: `GIT_MASTER=1 git status --short --branch` showed a clean worktree; remote branch `sdv/CP-02-contract-proposal` matched `da0a51c`; `gh pr view 2 --json state,url,headRefName,headRefOid,baseRefName,isDraft` confirmed PR #2 OPEN with matching head and base `sdv/AGX-01-inventory`; PR #1 remained OPEN over `main`.
- State: proposal and session records are synced for owner review. CP-02 stays IN_PROGRESS/PROPOSED; owner decisions and implementation tests remain outstanding.

## 2026-12-12 00:36 KST — R-01 parameterized release/accounting prototype
- Actor / task: Hephaestus (OpenCode), session `20261212-003618-KST-HEPHAESTUS-R01-WORKLOAD`; base `4b0e3f3`; branch `sdv/R-01-workload-core`, stacked on CP-02 PR #2.
- Scope: implemented caller-parameterized C++17 periodic release generation, deadline classification, exact-once terminal outcome accounting and focused standalone tests under `common-platform/`. No proposal workload values or clock source are frozen.
- TDD evidence: first compile attempt before adding the API header failed as expected (`cp02/workload.hpp` missing). After implementation, strict-warning G++ build and the test driver passed 26 checks. The documented `common-platform/` command was rerun successfully; its temporary binary was removed.
- Commands: `g++ -std=c++17 -Wall -Wextra -Werror -pedantic -I include src/workload.cpp tests/workload_tests.cpp -o workload_tests`; `./workload_tests`; `rm workload_tests` (all from `common-platform/`).
- Limits: CMake remains unavailable and was not installed. clangd is unavailable; LSP diagnostics could not run. No JSON parsing, runtime/service integration, clock capture/calibration, physical CAN or benchmark is included. This is standalone host correctness only.
- State/next: R-01 prototype is AI-directed and parameterized under the owner's general request to continue; CP-02 fields remain PROPOSED and require review. Update records and submit stacked PR #3 for review.

## 2026-12-12 01:00 KST — R-01 prototype opened for review
- Actor / task: Hephaestus (OpenCode), session `20261212-003618-KST-HEPHAESTUS-R01-WORKLOAD`, branch `sdv/R-01-workload-core`.
- Sync: PR #3 was created OPEN with head `a460cac`, base `sdv/CP-02-contract-proposal`; remote branch and PR head matched at verification. PR #2 remains OPEN. Review order is #1 → #2 → #3.
- Evidence: strict-warning G++ build and 26 passing standalone checks; source/test docs and session records are in the stacked PR. No CMake, runtime integration, clock measurement or benchmark run.
- Next: review prototype scope and CP-02 owner decisions; keep task IN_PROGRESS until approved schema integration and corresponding tests are complete.

## 2026-12-12 02:05–02:54 KST — CP-02 owner-approved documentation continuation
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 continuation on `sdv/CP-02-contract-proposal`, local source head `4b0e3f354baee2157393958fee7dd028d8ddf38d`.
- Context verified: `gh pr view` showed PR #1 MERGED and PR #2 OPEN against `main`, at the recorded source head. Owner-approved CP-02 directions had been provided; prior local documents still contained stale “owner review pending” wording and conflated late completions with terminal drops/expiry.
- Changes: clarified owner approval versus configurable experimental values in the contract, common-platform docs, system requirements/safety/validation plans, SDV research design and research charter; distinguished conserved terminal outcomes from potentially overlapping deadline-late completed-work metrics; recorded this continuation in session/index, status, backlog and handoff records.
- Decisions preserved: six initial periods with D=T and support for D<T/phase offsets; SI-typed synthetic signals; initial Steady/Perception Burst/Logging Burst and separate data partitions; AGX-calibrated compute costs; bounded queues; distinct deadline/freshness/TTL; newest-valid-first queued AI admission applied equally to baselines; CLOCK_MONOTONIC; synthetic 30 ms detection + 20 ms transition = 50 ms fallback targets. Numeric fixture/workload/queue/freshness/TTL values and measured clock uncertainty remain experimental inputs or unmeasured.
- Verification: `GIT_MASTER=1 git diff --check` passed; `git diff --no-index --check /dev/null <new-session-report>` produced no whitespace errors. Targeted `grep` found no remaining stale owner-review-pending or conflated deadline-miss formula in the edited contract docs. `rg` is unavailable in the environment. Markdown LSP is not configured.
- Failures/limitations: several patch attempts failed exact-context matching and made no change; files were reread before narrower edits. No R-01 code/test, build, AGX clock calibration, CUDA/TensorRT smoke test or benchmark was run.
- Sync: documentation edits remain local/uncommitted and NOT_SYNCED; no push or PR update was attempted. PR #2 remote still points to `4b0e3f3`.
- Evidence: [session report](agent-records/sessions/20261212-020500-KST-HEPHAESTUS-CP-02-CONT.md); [CP-02 contract](common-platform/CP-02-CONTRACT-PROPOSAL.md); current pointer [handoff](agent-records/handoff/LATEST.md).
- Next: continue R-01 implementation and tests under the approved contract; retain no-measurement status until empirical work is performed. Empirical AGX clock calibration precedes interpreting timing results.

## 2026-12-13 12:56 KST — R-01 contract core, tools and initial AGX evidence
- Actor / task: Hephaestus (OpenCode), CP-02 / R-01 / CP-03 prep / R-02, branch `sdv/R-01-workload-core`; merged base `6a1664f563a038faf21fcf67a3e5ac97df54d4c4`.
- Sync: PR #2 was confirmed MERGED. Latest `main` was merged normally into R-01 at `43c4f13`, conflicts were resolved by retaining CP-02 owner-approved docs and R-01 history, and PR #3 was retargeted to `main`. No force-push. PR #3 is OPEN, MERGEABLE, head `02117a09eca6c79ec1682c9ff64af251b4cc1aa9`.
- Changes: extended R-01 with run-scoped job IDs, phase offsets, `0<D<=T`, optional TTL expiry overflow checks, five typed terminal categories/reasons/timestamps, conservation and unique-job deadline-miss counts; retained the original test driver and added contract-negative tests. Added CMake/CTest, a deterministic modelled Virtual ECU/workload runner, a read-only clock diagnostic and a timed single-thread CPU baseline tool. Refactored the baseline CLI out of the measurement source to keep each C++ module below 250 pure LOC.
- Verification: workspace-local CMake 3.28.3/Ninja 1.11.1 configured/built with GCC 13.3.0 and strict warnings; CTest passed 2/2. Existing 26 regression checks and the new contract test driver pass. CLI help, invalid arguments, all three modeled scenarios and a valid real-time run were manually exercised. `git diff --check` passed before evidence recording.
- Clock evidence: initial AGX `CLOCK_MONOTONIC` resolution 1 ns. No-dedicated-workload read interval p50/p95/p99 128/192/224 ns and max observed 84,353 ns; local marker RTT p50/p95 8,096/8,608 ns; midpoint discrepancy max 253,028 ns. Under concurrent CPU baseline, read interval p50/p95/p99 96/128/160 ns and marker RTT p50/p95 8,064/14,720 ns. These discrepancies include IPC/scheduler asymmetry; clock uncertainty remains UNKNOWN, not a bound.
- CPU baseline: five sequential 200 ms runs, seed 7, 1,000 synthetic loop iterations/job, 44 jobs/run. All 220 jobs completed on time with no terminal loss or deadline miss. Pooled response p50/p95/p99/max 85,721/136,910/159,183/185,967 ns; pooled release-lateness p50/p95/p99/max 73,283/125,710/148,072/174,799 ns; median rate 219.932 jobs/s. A concurrent 500 ms, 100,000-iteration/job synthetic run also completed 107/107 on time; max observed response 4.512 ms. This is a CPU-only microbaseline, not calibrated application cost, multi-worker runtime, or an optimization result.
- Failures/limitations: initial CMake launch lacked the extracted `librhash.so.0` path; fixed with command-scoped workspace-local `LD_LIBRARY_PATH`, no package/system changes. Initial aggregate initializers triggered strict `-Wmissing-field-initializers`; tests were corrected. A TTL overflow fixture first reached deadline overflow and was corrected to isolate TTL validation. Markdown/CMake/clangd LSP servers are unavailable. Review agents: Oracle lanes hit usage limits; the security lane requires unavailable team mode; QA/context tasks timed out. Manual QA and CTest evidence are recorded, but independent PR #3 review remains pending.
- Evidence: [session](agent-records/sessions/20261213-024518-KST-HEPHAESTUS-R01-CONT.md); [clock bundle](agent-records/experiments/2026-12-13/RUN-20261213-AGX-CLOCK-CAL-01/manifest.json); [five-run baseline bundle](agent-records/experiments/2026-12-13/RUN-20261213-R01-CPU-BASELINE-RPT5/manifest.json).
- Next: obtain independent PR #3 review, then build the minimal multi-worker/service Virtual ECU runtime, repeat clock/instrumentation calibration with tracing-on/off, and establish matched application-level baseline before P1 optimizer/adaptive P2 work. Board revision, exact JetPack version and physical CAN readiness remain unknown.

## 2026-12-13 13:14 KST — R-01 evidence bundle and PR #3 handoff update
- Actor / task: Hephaestus (OpenCode), continuation session `20261213-024518-KST-HEPHAESTUS-R01-CONT`, branch `sdv/R-01-workload-core`, source head `02117a09eca6c79ec1682c9ff64af251b4cc1aa9`.
- Changes: published two compact run bundles with manifests, checksums, five raw 44-row baseline traces and clock diagnostic artifacts; updated experiment/session indices, status, backlog and handoff. Five-repeat CPU results are recorded as CPU-only synthetic-loop measurements, separate from modelled Virtual ECU traces.
- Validation: both run manifests and config JSON parse; artifact SHA-256 values match their manifest entries; `git diff --check` and CTest 2/2 pass. Markdown LSP is unavailable.
- GitHub: PR #3 is OPEN against `main`, MERGEABLE, at the recorded source head. No CI checks were reported at verification. PR #3 is not merged.
- Review status: earlier review agents were inconclusive due tool usage/timeouts/team-mode availability; focused replacements are pending. Do not claim independent approval or merge until review is complete.
- Next: collect focused PR #3 reviews, push evidence/status commits normally, then proceed to multi-worker Virtual ECU/service runtime and an application-level baseline. Clock uncertainty acceptance, tracing-on/off observer cost, board revision, JetPack and physical CAN readiness remain unresolved.

## 2026-12-13 14:02 KST — PR #3 review findings fixed and pushed
- Actor / task: Hephaestus (OpenCode), R-01 review follow-up on `sdv/R-01-workload-core`.
- Findings/fixes: a terminal success/late outcome now rejects delivery at or after `ttl_expiry_ns`; shared run-ID validation caps IDs at 128 ASCII bytes and requires an alphanumeric first byte, preventing CSV formula-leading IDs; `clock_calibration` explicitly requires C++17. Added TTL-boundary and ID-boundary negative tests. Review fixes are commits `d9802a8`, `cb5a10c`, `09ccbdc`.
- Verification: CMake/CTest 2/2 passes; `clock_calibration` builds even with project `CMAKE_CXX_STANDARD=14`; `workload_runner` rejects `-formula` and 129-byte IDs; the real-time baseline still accepts a valid run ID and completes a short smoke run.
- GitHub: PR #3 is OPEN, base `main`, MERGEABLE at `09ccbdc1e079bb79fd4267e3a4c484943cd923b4`. Refreshed Deploy passes. The repository-wide Prettier job fails across 72 files; the same failure was present on merged PR #1, and main has no branch-protection required checks. No unrelated files were reformatted.
- Review status: first pass discovered these issues; focused independent re-review is in progress. Do not merge PR #3 or claim approval until review completes.
- Next: publish the current handoff/session update, finish focused review, then continue with multi-worker Virtual ECU/service queues and an application-level matched baseline. Full clock-uncertainty calibration and P1 optimizer/P2 adaptive runtime remain open.

## 2026-12-13 14:21 KST — TTL/run-ID/CMake fixes pushed to PR #3
- Actor / task: Hephaestus (OpenCode), R-01 review follow-up, branch `sdv/R-01-workload-core`.
- Findings/fixes: the accounting validator no longer accepts COMPLETED/LATE deliveries at or after the exclusive TTL boundary; tests cover exact-boundary expiry. Shared run-ID validation now caps at 128 ASCII bytes, requires an alphanumeric prefix, and is used by both CLIs, preventing oversized per-job copies and CSV formula-leading IDs. The standalone clock tool target explicitly requires C++17, verified with a CMake project defaulting to C++14.
- Verification: workspace-local CMake build and CTest pass 2/2; CLI rejects `-formula` and a 129-byte ID, accepts valid IDs, and the measured baseline smoke completes. Source-size check: `workload.cpp` 231 pure LOC, `workload_runner.cpp` 250, `realtime_baseline.cpp` 235, `clock_calibration.cpp` 192.
- Sync/CI: commits `d9802a8`, `cb5a10c`, `09ccbdc`, `bffb567` are pushed normally. PR #3 is OPEN/MERGEABLE at `bffb567`; refreshed Deploy passes, Prettier fails repo-wide as before on PR #1, and `main` has no required check protection. PR #3 remains unmerged.
- Review: focused independent reviewers are still running; initial issues are fixed, but no independent approval is claimed until those lanes finish.
- Next: finish focused review and move to multi-worker Virtual ECU/service queues plus an application-level baseline. P1 optimizer/adaptive runtime work stays gated on that baseline and observed bottleneck evidence.

## 2026-12-13 14:25 KST — Final input-boundary and build-standard fixes verified
- Actor / task: Hephaestus (OpenCode), R-01 PR #3 follow-up.
- Fixes: TTL-expired deliveries cannot be classified as Completed/Late; run-ID validation is shared by the core and both CLIs, capped at 128 ASCII bytes, and rejects non-alphanumeric first bytes; `clock_calibration` has an explicit C++17 target feature. The shared validator was moved inline to keep `workload.cpp` at 231 pure LOC.
- Verification: workspace-local CMake build and CTest 2/2 passed after all fixes; a separate build with project default C++14 successfully built the clock target as C++17. CLI rejects formula-leading and 129-byte IDs, help works, and valid modeled/measured smoke runs pass. `workload_runner.cpp` is 250 pure LOC; realtime baseline 235.
- GitHub: normal push updated PR #3 to `bffb56701c19c90b62343c8af3fa308e326e7828`, base `main`, MERGEABLE. Deploy passed; Prettier failed repo-wide across 72 files as on merged PR #1. Main has no required checks; no unrelated formatting changes.
- Review: initial findings were fixed; focused independent re-review of the new head remains pending. No approval/merge claimed.
- Next: obtain independent review, then proceed to multi-worker runtime and a matched application-level baseline. Full clock uncertainty, trace observer overhead, P1 optimizer and adaptive P2 remain open.

## 2026-12-13 20:55 KST — PR #3 independent evidence audit and checksum correction
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation; audited isolated worktree at PR head `0ae73d20611a3ba13545fcb3af0a360aa014e779`, base `6a1664f563a038faf21fcf67a3e5ac97df54d4c4`.
- Review outcome: INCONCLUSIVE; PR #3 remained OPEN/MERGEABLE with no GitHub reviews. Goal, code-quality, security lanes returned no substantive verdict; delegated QA/context parent tasks timed out. Independent evidence subtasks found no current core accounting defect, documented deferred signal/freshness/runtime requirements, and detected a baseline manifest checksum mismatch.
- Finding/correction: `sha256sum` found manifest hashes for baseline CSVs 02–05 did not match committed file bytes. Corrected only the four hashes in the run manifest, preserving prior incorrect values in `integrity_audit`; the CSVs and measured values were not regenerated or altered. Verified config, summary and CSV 01 hashes already matched.
- Host verification: strict direct C++17 builds and both regression/contract drivers passed; `workload_runner`, `realtime_baseline` and `clock_calibration` CLI smoke ran. A 100 ms modeled Steady run reported 23/23 on-time; short host CPU smoke reported 6/6 and zero misses. `git diff --check` passed in the isolated review worktree. CMake/CTest was not rerun there because CMake/Ninja and the documented workspace-local tool directory were unavailable.
- CI/evidence gap: at audited PR head, Deploy passed and repository-wide Prettier failed on 78 files. Existing CI has no C++ build/test job. Baseline artifacts cite source commit `02117a0`; no integrated runtime or improvement claim is supported.
- Changes: corrected CPU baseline `manifest.json`; updated its `summary.md`, review report/index, session report/index, `STATUS.md`, `BACKLOG.md`, `agent-records/README.md`, `handoff/LATEST.md`, and this log. No source C++ changes, no history rewrite, and no merge.
- Evidence: [review report](agent-records/reviews/REV-20261213-204824-HEPHAESTUS-R01-PR-REVIEW.md), [session report](agent-records/sessions/20261213-204824-KST-HEPHAESTUS-R01-PR-REVIEW.md), [baseline manifest](agent-records/experiments/2026-12-13/RUN-20261213-R01-CPU-BASELINE-RPT5/manifest.json).
- Next: commit/push scoped records normally, verify refreshed live CI state, obtain an actual independent GitHub review, and add/execute C++ tests in CI before considering merge.

## 2026-12-13 21:09 KST — Focused review retries and corrected evidence recheck
- Actor / task: Hephaestus (OpenCode), continuation of R-01 PR #3 review.
- Review retries: scoped goal, core code-quality, and CLI QA reviewers returned PASS for the implemented release/accounting prototype and exercised CLI paths. Security remains INCONCLUSIVE because its required team-mode capability is unavailable. Context parent task timed out; its completed evidence subtasks identified requirements as deferred scope and found the checksum issue. Overall review remains INCONCLUSIVE and is not an approval.
- Recheck after manifest correction: `jq -e` parsed manifest/config; every `baseline-*.csv` SHA-256 now matches its manifest entry; `wc -l` shows 45 lines per CSV. The CSV data remains unchanged.
- Records: updated the review/session reports and indexes plus STATUS, BACKLOG and LATEST handoff to distinguish passed targeted lanes from inconclusive lanes. No C++ source changed.
- Next: finish scoped documentation commits/push normally; verify the live PR head/checks; do not merge until independent GitHub review is received and security/context gaps are addressed or explicitly accepted by the owner.

## 2026-12-13 21:29 KST — Context retry confirms pre-correction evidence blocker
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Context result: a focused context retry returned FAIL for the then-remote PR head `0ae73d2`: baseline manifest hashes for repetitions 02–05 did not match the committed CSVs. The scope audit found no overlooked requirement to implement the deferred signal/config, freshness, bounded-queue or service-runtime layers in this release/accounting-core PR.
- Correction/sync state: manifest-only hash correction is local commit `7bdb939`; CSVs were not changed, all five current CSV hashes match locally, and old values are preserved in `integrity_audit`. This correction and follow-up review/status commits are not yet pushed at this log entry; recheck the new remote head before closing the context finding.
- Review state: goal/core/CLI QA retries pass for their scoped checks; security remains INCONCLUSIVE because team-mode capability is unavailable; no GitHub approval exists. Overall review remains INCONCLUSIVE and PR #3 must stay open.
- Next: complete the remaining scoped log commit, push normally, verify the corrected manifest is present at the live PR head, rerun the context audit against that head, and refresh CI state. Do not merge.

## 2026-12-13 21:48 KST — Summary artifact hash corrected after pushed context review
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live state checked: PR #3 OPEN, base `6a1664f`, head `6a1916e`, mergeable with CI state UNSTABLE; no reviews. Deploy passed; Prettier failed repository-wide on 79 files. No C++ build/test CI job exists.
- Context recheck: the five CSV hashes corrected in `7bdb939` matched at head `6a1916e`, but the `summary.md` checksum was stale because the correction note modified that summary. The manifest now records the final summary hash `036ff74a9e77ac4c8e4e41d25d2772e67ab842c99a2db456f693d47dcfd51ad8`; the originally recorded and intermediate summary hashes are preserved under `integrity_audit`.
- Verification: `jq` parsed manifest/config; a loop recomputed every listed artifact SHA-256 and all seven values matched. All five CSVs remain 45 lines; no CSV or measured value changed. `git diff --check` passed.
- Records: updated status/backlog/handoff, review report/index, session report/index and experiment summary/manifest. No C++ source changed.
- Next: commit and push this follow-up normally, then verify the latest remote head and all seven artifact hashes in a fresh context review; leave PR open and unmerged. Security lane still lacks a verdict because team mode is unavailable.

## 2026-12-13 21:57 KST — Seven-artifact manifest revalidated locally
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Follow-up: updated the summary's integrity note, refreshed its manifest SHA-256, and preserved the manifest's initially recorded `summary.md` hash plus the intermediate pushed hash in `integrity_audit`.
- Verification: manifest/config JSON parse; recomputed all seven artifact hashes (config, five CSVs, summary) and all match. The five CSVs remain unchanged at 45 lines each. `git diff --check` passed.
- Sync: this correction and status/review/session/log updates are local/unpushed; latest remote PR head remains `6a1916e`. Context re-review is pending after a normal push. PR remains open/unmerged, with no independent GitHub review; security verdict remains unavailable.
- Next: push scoped documentation commits normally, verify the live PR head and checks, and have a focused context audit confirm all seven remote artifact hashes; do not merge.

## 2026-12-13 22:10 KST — Final context audit passes artifacts, finds stale status text
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live audit: exact PR head `fb64402cad7dbd22dc51f7acdc5a5e8b92cd03a7` was OPEN/UNSTABLE with no reviews. All seven baseline artifact hashes matched. The five CSV blobs were unchanged by `451acaf`. Prettier failed on 79 repository-wide files; Deploy was still in progress at this observation.
- Finding: context reviewer returned FAIL only for project tracking text: STATUS/BACKLOG/LATEST at `fb64402` still said already-pushed hash fixes were local/pending. Follow-up records now distinguish immutable audit head `fb64402` from the live PR ref and state both artifact corrections are pushed. No code or evidence artifacts changed in this follow-up.
- Review status: context artifact-verification finding is resolved and stale tracking wording has been corrected. Security remains INCONCLUSIVE due unavailable team-mode capability; no independent GitHub approval exists. Overall PR review remains INCONCLUSIVE and merge is not authorized.
- Next: confirm the pushed status/handoff wording at the current live PR head and refresh CI state; obtain independent security/GitHub review. Leave PR open.

## 2026-12-13 22:20 KST — Tracking text aligned to pushed evidence commits
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Context: audit at `fb64402` passed all seven manifest-artifact hashes, then flagged STATUS/BACKLOG/LATEST as still describing fixes already pushed in `7bdb939` and `451acaf` as local/pending.
- Correction: project status now distinguishes immutable audit head `fb64402` from the live PR reference; backlog/handoff state both artifact corrections are pushed and link mutable PR status/checks. Review/session records preserve the stale-wording finding and the INCONCLUSIVE overall review (security lane unavailable; no GitHub approval).
- No source code, raw CSV, or measured value changed. Manifest and summary corrections are present in pushed `451acaf`; all seven artifacts matched at `fb64402`.
- Next step recorded at that time: push these scoped tracking-only records normally, verify the live PR head/checks, and confirm no stale local/pending claims remain. Follow-up entry below records the eventual sync; do not merge PR #3.

## 2026-12-13 22:39 KST — Final context wording qualified by observation time
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- A context check at pushed head `6a36e48` passed the seven-artifact manifest audit and confirmed STATUS/BACKLOG/LATEST no longer claim fixes are pending. It found two historical “next push” phrases in this review report and log; they have been made time-qualified rather than presented as current state.
- The overall review remains INCONCLUSIVE: goal/core/CLI QA and artifact-integrity checks pass, but the security lane remains unavailable and GitHub has no independent approval. PR #3 remains unmerged.
- Local follow-up commits now cover status (`15f72ab`), handoff (`4fab741`), report/index (`c5cc1ef`), and session index (`3647660`); this append-only entry records the continuation. These are documentation-only; no source, CSV, or measurement changed.
- Next step recorded at this observation: push the remaining tracking-only docs normally, then check the exact live head for PR state/checks and stale current-state wording. Follow-up entry below records the outcome. Do not merge.

## 2026-12-13 22:52 KST — Final pushed-head context audit passes
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live head: `9584787285dbdc4c2f9bd66831d48f8b84fe5a0c`, PR #3 OPEN/MERGEABLE/UNSTABLE, no submitted reviews. Prettier failed and Deploy passed on this exact head.
- Evidence: independent context audit recomputed all seven baseline artifact hashes; all match the committed manifest. It found no current non-historical claim that pushed hash corrections remain local or pending. No raw CSV or measurement changed.
- Review: scoped goal, core-quality, CLI QA, and context integrity/tracking checks pass. Security remains INCONCLUSIVE because required team mode is unavailable; no GitHub reviewer approval exists, so the overall review remains INCONCLUSIVE and PR #3 stays open.
- Follow-up: this final handoff-timestamp/log update is documentation-only. Push it normally and check refreshed live PR status/CI; do not merge.

## 2026-12-13 23:12 KST — Final current-state context check passes
- Actor / task: Hephaestus (OpenCode), R-01 / PR #3 review continuation.
- Live PR audit at `7ae4f351616a3994600d94edd454330d7d32c224`: OPEN, MERGEABLE, UNSTABLE, unmerged, no reviews. Prettier failed; Deploy passed.
- The isolated context reviewer confirmed the GitHub head matched the worktree, all seven manifest artifact hashes matched, CSV data was unchanged, and no current status/review/session/handoff/log claim says pushed fixes are local or pending. Dated historical next-step entries are marked as such.
- Review disposition remains INCONCLUSIVE: scoped goal/code/QA/context checks pass, but a security review could not run because team mode is unavailable and there is no independent GitHub approval. Do not merge.
- Next: archive this exact-head review observation, push the documentation-only record normally, and confirm updated PR checks/head. Preserve the repository-wide Prettier failure as existing quality debt; do not reformat unrelated projects.

## 2026-12-14 07:08 KST — EE-02 candidate mapping validator v0.1
- Actor / task: Hephaestus (OpenCode), session `20261214-044422-KST-HEPHAESTUS-EE-02-VALIDATOR`, branch `sdv/EE-02-mapping-validator`, base `13995ab51284a3d71a1bf89ef34fc16cef72c357`.
- Changes: created a C++17 in-memory mapping model and independent validator under `common-platform/` per the existing source-location decision. It distinguishes invalid model, invalid candidate mapping, infeasible candidate, and feasible candidate; covers exact assignments, scenario CPU/RAM, deadline necessity, I/O/interface affinity, relation constraints, directed paths and link bandwidth. No optimizer, parser, performance objective or owner conclusion is included.
- TDD/verification: the direct API test first failed to link with `validate_mapping` undefined. After implementation, workspace-local CMake 3.28.3/Ninja 1.11.1 configure/build passed; CTest passed 3/3 (`workload_tests`, `workload_contract_tests`, `mapping_validator_tests`). Direct mapping test driver printed 17 PASS checks.
- Corrections/failures: an initial fixture set D=1,000,000 ns while its burst period was 500,000 ns; corrected the fixture to D=400,000 ns. An initial E/E-local CMake target duplicated its definition and failed CMP0002; removed the duplicate and moved the implementation to `common-platform/` to honor the approved source location.
- Scope/limits: AI-proposed v0.1 schema only; numeric capacities/costs/rates remain configurable synthetic inputs. CPU capacity microcores, conservative ceiling rounding, payload-only link traffic and one-hour arithmetic guard are not owner-frozen defaults. No optimizer or proof of global instance infeasibility; no performance/hardware-network measurement.
- Sync at this entry: NOT_SYNCED. PR #4 is the intended base. PR #5 runtime code is a separate open branch/PR and remains unmerged. Next: finish tracking docs, push EE-02 branch, open a stacked PR, and request review.

## 2026-12-14 07:51 KST — EE-02 verification continuation
- Actor / task: Hephaestus (OpenCode), EE-02 / SW-03 handoff continuation; EE-02 branch `sdv/EE-02-mapping-validator` at base `13995ab51284a3d71a1bf89ef34fc16cef72c357`.
- Rebuilt `common-platform/` with workspace-local CMake 3.28.3/Ninja 1.11.1; build passed and CTest passed 3/3. Direct `mapping_validator_tests` emitted 17 passing mapping cases.
- Refreshed tracking: README and STATUS now reflect the runtime's fresh local CTest 9/9; BACKLOG scope points to the actual `common-platform/` implementation and status is REVIEW. EE-02 remains explicitly AI-proposed and unpushed.
- No model values were frozen and no optimizer, JSON parser, physical network test or performance claim was added. clangd/Markdown LSP are unavailable in this environment; no source edits were made in this continuation.
- Sync remains NOT_SYNCED at this entry; intended base remains open PR #4. Push EE-02 and open a review PR only after runtime review changes are pushed; do not merge either PR without independent review.

## 2026-12-14 08:05 KST — EE-02 validator published for review
- Actor / task: Hephaestus (OpenCode), EE-02 continuation on `sdv/EE-02-mapping-validator`.
- Three scoped commits were pushed normally; head `8efcaf07bf3333bc14f533e2824c50cff2519646`. PR #6 is OPEN against `sdv/SW-CI-CMake` (PR #4): https://github.com/kjy1813/kjy1813.github.io/pull/6.
- PR #6 hosted C++ matrix checks pass for common-platform, sdv-integration and ee-architecture. Local verification remains CTest 3/3 and 17 direct mapping validator checks; no source changes were made after those tests.
- PR #5 is also pushed at `2fa67b2` with all three hosted C++ checks passing. No independent review approval exists; do not merge either stacked PR.
- EE-02 remains an AI-proposed in-memory candidate validator, not an optimizer/global-infeasibility proof or owner-frozen model. Numeric defaults and logical fault-domain semantics remain unapproved/configurable.

## 2026-12-14 08:12 KST — Final published heads and checks confirmed
- PR #5 is OPEN/CLEAN at head `79f8547692d7a936333760787ef6d157b623c4b5`; PR #6 is OPEN/CLEAN at head `dc3c7567e98c9c7699715a70a193d4f9d5b007e8`. Both target the unmerged PR #4 branch, and all three hosted C++ matrix checks pass on each current head.
- Both worktrees are clean and track their pushed feature branches. Independent review is pending; neither PR was merged.

## 2026-12-17 21:46 KST — EE-03 evaluator and deterministic baseline slice ready for review
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 / R-03 / R-04, interrupted work started 2026-12-14 20:47 KST and resumed on `sdv/EE-02-mapping-validator` from `b6f6c12`.
- Changes: added public fixed-ppm mapping evaluation, explicit lexicographic comparison, manual/capacity-aware/communication-aware candidates and a caller-capped tiny exhaustive oracle. Split routing, greedy and exhaustive implementation modules and separate evaluator/baseline test drivers. Preserved `validate_mapping` as feasibility authority.
- Objective/routing: worst CPU, worst RAM, worst link and aggregate routed link-byte ppm, in that fixed order with no hidden weights. Greedy uses one canonical shortest simple directed path and may miss feasible alternate routes. Exhaustive covers allowed-node assignments and simple directed routes only, with reported global assignment/route-combination caps and independent completeness flags.
- Correctness findings: exact normalization matched 100,000 generated integer cases. A failing regression showed route-cap truncation incorrectly marked a fully reached assignment space incomplete; accounting was corrected. A separate fixture error (`D > T`) was corrected without changing validator semantics.
- Commands/results: clean workspace-local CMake/Ninja build under `/tmp/opencode/ee03-clean-build`; CTest passed 5/5 with zero failures. Direct mapping drivers passed 17 validator, 6 evaluator and 17 baseline checks. C++ LSP was attempted but unavailable because `clangd` is not installed and prior installation was declined.
- Evidence: `ee-architecture/MAPPING-BASELINES.md`; `agent-records/sessions/20261214-204700-KST-SISYPHUS-JUNIOR-EE-03.md`; `common-platform/tests/mapping_evaluator_tests.cpp`; `common-platform/tests/mapping_baseline_tests.cpp`.
- Limits/next: local changes are NOT_SYNCED; no commit, push, merge, solver, performance benchmark, calibrated AGX cost, physical network or architecture superiority claim. Lead reviews the API/objective and decides publication.

## 2026-12-17 22:07 KST — EE-03 evaluator detail metrics completed
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 evaluator continuation on the same local NOT_SYNCED branch and base.
- TDD/API change: a multi-scenario/three-node/two-edge fixture first failed to compile because `MappingEvaluation::metrics` did not exist. Added deterministic per-node/scenario CPU, per-node RAM, per-link/scenario traffic, per-edge logical demand/actual inter-node/hop-counted routed traffic, and per-scenario CPU/RAM/link/overall headroom.
- Expected/observed fixture values: nominal node-A CPU 150,000 microcores/150,000 ppm, RAM 20/100 bytes, each routed link 100 bytes/s/100,000 ppm, remote edge 100 inter-node and 200 routed link-bytes/s, local edge 50 demand but zero inter-node/routed bytes, and overall headroom 800,000 ppm. Burst worst CPU is 500,000 ppm, links 200 bytes/s, inter-node 200 bytes/s, routed 400 link-bytes/s and overall headroom 500,000 ppm. All matched.
- UNKNOWN/overflow: saturating raw sums set explicit overflow flags; raw or ppm headroom is absent when overflowed/unrepresentable, and normalized headroom is absent for zero capacity. Tests cover memory sum overflow, zero-capacity/zero-load nodes, two-hop traffic overflow and invalid mapping metric absence.
- Verification: clean GNU 13.3.0/Ninja build at `/tmp/opencode/ee03-metrics-build`; CTest 5/5, zero failures, 0.33 s. Direct drivers passed 17 validator, 17 evaluator and 17 baseline checks. No benchmark was run.
- Limits: aggregate objective and validator statuses are unchanged. Values remain synthetic; no calibrated AGX, solver, physical network or performance claim. No commit or push.

## 2026-12-17 22:46 KST — EE-03 path exploration bounded before route generation
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 / R-04 / P1, worktree base `0d66168`; local changes remain NOT_SYNCED.
- TDD red: the new high-branching and independent-enumeration tests failed to compile because greedy accepted no limit, exhaustive limits had no path-work field, and results exposed no path counter/truncation cause. This established the missing contract before implementation.
- Changes: replaced recursive eager simple-path enumeration with iterative depth-ordered traversal; charged every directed-link entry inspected from a reachable prefix, including unusable and dead-end work, to one explicit call-wide budget. Greedy scoring/final routing and exhaustive assignment/route search now propagate path truncation as `SearchLimitReached`. Exhaustive assignment and route Cartesian products are iterative, and capped results cannot report global infeasibility.
- API: `GreedySearchLimits::maximum_path_exploration_steps` is newly required; `ExhaustiveSearchLimits` adds the same required field. `MappingCandidateResult` adds `path_exploration_steps` and `path_exploration_limit_reached`. This is a deliberate source-incompatible change with no hidden unbounded default.
- Green verification: fresh GNU 13.3.0/Ninja strict-warning build succeeded at `/tmp/opencode/ee03-path-budget-clean-build`; CTest passed 6/6 with zero failures in 0.04 s. The focused driver printed four PASS checks: exact 60-step truncation for exhaustive, capacity-aware and communication-aware paths, plus complete tiny-search agreement with independent four-candidate enumeration. `git diff --check` passed.
- Limits: work and generated-path storage are bounded by the caller's finite path-step budget, but the underlying simple-path space remains exponential. This is host correctness, not a solve-time or memory benchmark, scalable-solver claim, calibrated AGX result, physical-network result or global architecture conclusion. C++/Markdown LSP diagnostics were unavailable because no servers are installed; strict compilation was used instead. No commit, push or merge was performed.

## 2026-12-17 23:04 KST — Greedy first canonical path changed to bounded BFS
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 / R-04 / P1, worktree base `0d66168`; local changes remain NOT_SYNCED.
- TDD red: the new internal driver first compared `first_canonical_path` with retained `visit_canonical_paths` across sparse and dense cyclic graphs. Path and stable tie checks passed, while exact-cap success and complete unreachable-frontier checks failed under the old iterative-hop first-path implementation as intended.
- Changes: replaced only greedy's `first_canonical_path` implementation with queue-based BFS and predecessor reconstruction. The depth-limited visitor and exhaustive caller remain unchanged. Added a strict CMake test target and documented separate greedy-BFS versus exhaustive-reference inspection accounting.
- Cap semantics: greedy charges each link-vector entry inspected from a BFS-dequeued node; exhaustive charges entries inspected from depth-limited simple-path prefixes. A path found on the final permitted inspection and an unreachable frontier exhausted exactly at the cap are complete. The same numeric cap can therefore stop greedy and exhaustive/reference search at different points.
- Verification: fresh GNU 13.3.0/Ninja strict build completed 33 steps; CTest passed 7/7 with zero failures in 0.05 s. The direct path driver printed five PASS checks, including all ordered sparse/dense node-pair parity, stable `{0, 16}` tie selection, 37-step exact success versus 36-step truncation, 12-step complete unreachable exhaustion versus 11-step truncation and zero-step colocated routing. Existing exact 60-step public truncation tests still pass. `git diff --check` passed.
- Limits: the failed bare `cmake` attempt (not on `PATH`) was resolved with the documented command-scoped workspace-local tools; no install or persistent setting changed. C++/Markdown LSP remains unavailable because servers are not installed and prior installation was declined. No performance benchmark, elapsed-time/memory improvement claim, solver, calibrated workload, physical network test, commit or push was performed.

## 2026-12-17 23:27 KST — Deterministic multi-choice placement benchmark fixture
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 / R-03 / R-04 / EXP-C0 / EXP-E1, worktree base `0d66168`; local changes remain NOT_SYNCED.
- Changes: added `ee03-small-placement-v1`, a library runner, JSONL CLI, CMake tests and contract documentation. Three topology variants share four functions, three execution/traffic scenarios and two allowed nodes per function. Each has five nodes, 4,000,000 microcores, 1,000 modeled RAM bytes, eight directed links and 1,600,000 aggregate link bytes/s; chain, hub and dual-central tree structures are explicit.
- Comparisons: manual, capacity-aware, communication-aware and exhaustive-oracle candidates all return `CandidateFound`/`Feasible`. Domain and Zonal communication-aware placements differ from capacity/oracle choices. Every oracle evaluates 16 assignments and 16 unique tree-route combinations with both spaces complete. A separate enumerator builds routes and checks all assignment vectors independently.
- TDD finding: the first oracle test had eight PASS and one FAIL because it assumed every assignment was feasible. Runtime evidence showed feasible counts 16/15/16; the Domain all-hub assignment exceeds node capacity while search remains complete. The test was corrected to require multiple feasible choices plus complete 16-assignment enumeration; no production algorithm changed.
- Verification: fresh workspace-local CMake/Ninja GNU 13.3.0 strict build completed 38 steps; CTest passed 9/9 in 0.13 s. Two actual CLI runs each produced 772 valid JSON records and matched exactly except intentionally variable `elapsed_ns`. Help passed and invalid arguments returned 2; `git diff --check` passed.
- Output/limits: metadata records fixed lexicographic objective order with no weights, `seed=null`, search bounds, `0d66168...-dirty` source state, compiler/build/clock and caveats. Raw single-call elapsed fields were observed but not compared; no controlled AGX benchmark, solver gap, calibrated cost, physical-network/fault-domain evidence, optimization gain or topology superiority claim was produced.
- Evidence: [session](agent-records/sessions/20261217-231101-KST-SISYPHUS-JUNIOR-EE-03-BENCHMARK.md), [benchmark contract](ee-architecture/MAPPING-BASELINES.md), [tests](common-platform/tests/mapping_benchmark_tests.cpp), [CLI](common-platform/tools/mapping_benchmark.cpp).

## 2026-12-18 00:00 KST — Benchmark build provenance follows incremental source state
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 benchmark reproducibility, worktree base `0d66168`; local changes remain NOT_SYNCED.
- Red evidence: a disposable Git fixture under `/tmp/opencode` configured and built the benchmark clean, then edited and recompiled the CLI source without manual reconfiguration. The focused CTest failed as intended because stdout retained the clean SHA instead of `SHA-dirty`.
- Changes: replaced configure-time Git compile definitions with a generated header refreshed before every benchmark target build. Both revision and scoped status queries must succeed; otherwise metadata is `unknown`. Output now identifies `build-time` capture and `common-platform source tree` dirty scope.
- Regression: the temporary source tree includes spaces and checks initial clean SHA, incremental source dirty, a new commit after configure, tracked CMake dirty and simulated unavailable Git. Commits use command-scoped fixture identity and do not alter existing Git configuration.
- Verification: the identical focused test changed from 0/1 to 1/1; fresh GNU 13.3.0/Ninja strict build passed 39/39 steps and full CTest passed 10/10 in 21.14 s. Manual JSON parsing reported `0d66168...-dirty`, `build-time` and the documented source scope; `git diff --check` passed.
- Limits/evidence: files outside `common-platform` do not affect its dirty marker. No AGX performance run, timing comparison, package/system change, commit, push or merge occurred. See [session](agent-records/sessions/20261218-000020-KST-SISYPHUS-JUNIOR-EE-03-PROVENANCE.md), [generator](common-platform/cmake/GenerateSourceRevision.cmake) and [regression](common-platform/tests/mapping_benchmark_provenance_test.cmake).

## 2026-12-18 00:44 KST — Bounded original-path versus BFS comparison harness
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 / R-04 / P1, worktree base `083233c`.
- TDD: comparison tests first linked unsuccessfully because `path_comparison::run` was undefined. After implementation, sparse route equality, dense seeded stable tie, complete no path and reference path-guard behavior pass. Guard exhaustion leaves the original method `NotRun` and equivalence unknown rather than comparing a partial result.
- Changes: added a tool-local verbatim `canonical_paths` copy from immutable `0d66168d8acc9e0388e8987b454da70905ad1b87`, a bounded preflight, unchanged current BFS adapter, hard-bounded configurable fixtures, raw method timing/completed-path-count results and JSONL CLI. No optimizer algorithm or public `mapping.hpp` contract changed.
- Verification: fresh strict GNU 13.3.0/Ninja build completed 46 steps; CTest passed 12/12 in 20.24 s. CLI help, one sparse correctness smoke and invalid input were exercised; focused post-fix CTest passed 2/2. The invalid case initially emitted metadata before validation and was corrected to reject before stdout.
- Limits: `materialized_completed_path_count` is completed path vectors retained, not process RSS, bytes or total allocations. Preflight overhead is separately reported and excluded from historical-call time. No repeated/paired/AGX performance experiment was run and no performance gain, solver result, objective change or architecture conclusion is claimed. Changes are local NOT_SYNCED; see [session](agent-records/sessions/20261218-003300-KST-SISYPHUS-JUNIOR-EE-03-PATH-COMPARE.md).

## 2026-12-18 01:08 KST — EE-03 AGX route and placement diagnostics
- Actor / task: Hephaestus (OpenCode), EE-03 / EXP-E1; Release binary from clean source `8fd490b326cb912368848fe1048f8ccdc31af181`, original reference `0d66168d8acc9e0388e8987b454da70905ad1b87`, AGX Orin/GCC 13.3.0, process affinity CPUs 8–11.
- Ran 30 seeded routing comparisons: sparse/dense × 2/4/6 middle nodes × 5 repetitions, alternating reference-first/BFS-first. All 30 selected equivalent routes and completed without truncation. Dense six-middle-node reference retained 1,956 completed paths and took 1.309–1.489 ms in individual calls; BFS retained one and took 2.592–3.680 µs. The reference safety preflight is excluded from its timed call; retained paths are not bytes/RSS. Five samples, dynamic clocks, point-only temperature and host activity prevent generalized speedup or causal claims.
- Five placement CLI invocations used the same four-function/three-scenario synthetic fixture; all 60 candidate results were feasible. Complete 16-assignment oracle outputs and modeled CPU/RAM/link/traffic trade-offs are preserved. Fixed execution order and model differences preclude architecture superiority or complete before/after mapping speed claims.
- Verification: archived 35 raw JSONL files byte-for-byte; deterministic analysis/tests and 43 artifact checksums pass. Independent runtime plus E/E source overlay CTest passed 26/26 without merge. See [bundle](agent-records/experiments/2026-12-18/RUN-20261218-EE03-ROUTE-PLACEMENT-RPT5/summary.md).
- No solver, GPU/physical network test, global setting change or independent PR approval. New source and evidence await normal push at this entry.

## 2026-12-18 02:14–02:28 KST — R-03 nominal/robust objective-isolation fixture
- Actor / task: Sisyphus-Junior (OpenCode), R-03 / R-04 / EE-03, base `1811b3c`, current worktree; local NOT_SYNCED.
- TDD: C++ first failed on missing `mapping_objective_fixture.hpp`; Python first failed on missing `mapping_objective_milp.py`. The workspace-local CMake command required existing command-scoped library/Ninja paths; no package or system setting changed.
- Changes: added a fixed A/B/X CPU-only fixture, separately named objective evaluator, uncapped complete two-assignment C++ enumeration, JSONL CLI and optional SciPy 1.11.4 MILP cross-check. Existing `validate_mapping`, `evaluate_mapping_cost`, `mapping_cost_less` and bounded exhaustive oracle semantics were not changed.
- Results: nominal selects X on ECU2 with peaks `[500000,450000,900000]`, sum 1,850,000 ppm and mean 616,666.67 ppm. Robust selects X on ECU1 with peaks `[700000,650000,600000]`, worst 700,000 ppm and nominal mean 650,000 ppm. Both SciPy runs returned status 0, gap 0.0, matched independently recomputed metrics and passed actual C++ validator revalidation.
- Verification: GCC 13.3.0 strict clean build; normal CTest 16/16 with optional SciPy tests disabled; optional installed-SciPy CTest 18/18; solver-unavailable exit 77 and limit/infeasible/unbounded/unknown status mapping covered. Python 3.12.3, NumPy 1.26.4, SciPy 1.11.4, aarch64. LSP unavailable because clangd/basedpyright are not installed and prior install was declined.
- Limits: synthetic host correctness only; zero RAM load and communication, no general topology/link/route/separation/latency/schedulability solver support, no benchmark or performance/architecture claim. Bundled HiGHS exact version remains unknown. No commit, push, merge or PR.
- Evidence: [session](agent-records/sessions/20261218-021455-KST-SISYPHUS-JUNIOR-R03-OBJECTIVE.md), [fixture contract](ee-architecture/OBJECTIVE-ISOLATION-FIXTURE.md).

## 2026-12-18 02:45–03:01 KST — Full communication-aware greedy historical-path versus BFS harness
- Actor / task: Sisyphus-Junior (OpenCode), EE-03 / R-04 / P1, base `1811b3c`, current worktree; local NOT_SYNCED.
- TDD/design: the first focused build failed on the intentionally missing comparison header. Added one private function-pointer seam so exact `0d66168` full-path lookup and current bounded BFS execute the same existing placement, scoring, tie, constraint, final-route, validation, evaluation and lexicographic-objective code. Removed an initial duplicate route builder before clean verification.
- Safety/output: a bounded visitor must completely cover every ordered node pair before any recursive historical call. Guard or BFS truncation skips equivalence proof. JSONL emits source revisions, graph/seed/order/limits, each method's full wall/routing/combined validator-evaluator time, mappings/objectives and candidate/assignment/route/validation/objective/detailed-metric equivalence.
- Verification: fresh strict GNU 13.3.0/Ninja build completed 59 steps; focused mapping CTest passed 7/7 and full normal CTest passed 19/19 in 21.71 s. Four/five-middle-node sparse/dense unit cases match all outputs. CLI help, invalid input, complete BFS-first sparse+dense execution and reference-guard failure were manually exercised.
- Observed host smoke only: sparse reference/BFS wall-routing-validator/evaluator ns were 452646/97249/177602 and 541159/74882/203522; dense values were 7505761/7031867/249540 and 650280/62529/276804. All six equivalence fields were true. These are individual host observations, not a controlled benchmark or gain claim.
- Limits/next: historical path-inspection count is unavailable; materialized paths are not bytes/RSS; guard is excluded from mapping wall time. No AGX run, dependency/system change, runtime-worktree edit, commit, push or merge. Lead reviews/commits, then runs the controlled AGX experiment. See [session](agent-records/sessions/20261218-024547-KST-SISYPHUS-JUNIOR-EE-03-FULL-MAP-COMPARE.md).

## 2026-12-18 03:47–04:14 KST — General finite-route MappingProblem MILP adapter
- Actor / task: Sisyphus-Junior (OpenCode), R-04 / EE-03 / P1, base `610c066`; local NOT_SYNCED.
- TDD red: the first strict C++ compile failed on missing `ee/mapping_solver.hpp`; the first Python driver failed on missing `mapping_milp_model`. Tests then locked exact objectives, all validator hard constraints, fractional-rate ceiling, route scope, cap/overflow handling and a synthetic status-1 incumbent before implementation.
- Changes: added a typed C++ solver input/JSON output bridge, explicit endpoint-specific route sets, exact weighted/scaled nominal/robust objective evaluator, capped deterministic finite-route oracle, index-only candidate reconstruction and actual validator recheck. Python parses the typed record and builds a SciPy 1.11.4 integer MILP for assignment, affinity/deadline, scenario CPU, RAM, relations, directed routing and link capacity. Existing lexicographic evaluator/oracle behavior is unchanged.
- Results: nominal selects X→n2 with exact `1862000000/300000000`; robust selects X→n1 with `2112000000/300000000`. Both report status 0, bound equal to reduced scalar objective, gap 0.0, exact oracle match and C++ feasibility. A second constrained topology matches; hard infeasibility is labeled finite-candidate only. Solver-unavailable exits 77 and a capped oracle reports incomplete search.
- Verification: fresh strict normal CTest 22/22; optional installed-SciPy CTest 25/25; Python no-excuse audit has zero violations; byte compilation and direct CLI help/happy/error paths pass. LSP unavailable because clangd/basedpyright are not installed and prior installation was declined.
- Limits: supplied finite routes only, no global full-route proof, general JSON loader, latency/schedulability, protocol overhead, calibrated AGX result, benchmark, performance gain or architecture conclusion. No dependency install, global setting change, commit, push, merge or PR. See [session](agent-records/sessions/20261218-034725-KST-SISYPHUS-JUNIOR-R04-MILP.md) and [contract](ee-architecture/GENERAL-MAPPING-MILP.md).

## 2026-12-18 05:15 KST — R-04 independent-review correctness fixes
- Actor / task: Sisyphus-Junior (OpenCode), R-04 / EE-03 / P1, continuation on local base `610c066`; NOT_SYNCED.
- Red evidence: Python lacked an exact objective-proof/classification seam. C++ focused tests failed for zero-weight hidden weighted-peak overflow, zero-weight hidden `Q*C*T` overflow and hard link traffic `2^53+1` bypassing the exact-double coefficient gate.
- Changes: exact candidate-route proof now requires a validator-feasible incumbent, gap exactly zero and exact reduced SciPy objective agreement with the C++ numerator. Positive-gap, unproven and contradictory status/incumbent combinations remain non-proof. Numeric input checks now cover every C++ objective intermediate and hard link coefficient independently of objective weights; oracle numeric failure is never reported as infeasibility.
- Verification: fresh workspace-local strict builds passed normal CTest 22/22 and optional SciPy CTest 25/25. Focused results are 18/18 C++, 10/10 Python status/proof and 6/6 integration checks. Direct nominal/robust CLI outputs have exact C++ objective match, gap 0.0 and finite-route/global-false scope. Python byte compilation and no-excuse audit pass; clangd/basedpyright remain unavailable.
- Limits: no package installation, system change, standalone performance experiment, commit, push or merge. Existing CTest correctness targets were run to satisfy the required full regression gate. Lead review remains required before publication.

## 2026-12-18 05:20 KST — R-04 numeric validation module split and final rerun
- The post-write size gate found `mapping_solver_input.cpp` at 274 pure lines. Numeric-range validation moved without public API or behavior change to `mapping_solver_numeric.cpp`; resulting implementation sizes are 111 and 164 pure lines.
- After the split, fresh strict builds and complete normal/optional CTest reruns again passed 22/22 and 25/25. Direct nominal and robust solver CLIs again produced zero-gap exact C++ objective matches with finite-route scope and no global claim.
- No dependency install, standalone performance experiment, commit, push or merge occurred. The changes remain local NOT_SYNCED for lead review.

## 2026-12-18 07:36–07:53 KST — Deterministic size-controlled mapping partitions
- Actor / task: Sisyphus-Junior (OpenCode), R-01 / R-04 / EE-03 / P1, base `8ae0cad`; local NOT_SYNCED.
- TDD: the strict C++ target first failed on the missing size-controlled fixture API. The installed-SciPy integration first failed because the solver CLI did not accept generated fixture arguments. Both turned green after implementation. Post-write audit split Python CLI parsing when `mapping_milp.py` reached 302 pure LOC; resulting modules are 201/106 pure LOC.
- Changes: added deterministic 4/8/16/32/64-function `sized-v1` inputs over four nodes, `F-1` chain edges, 12 directed links and four endpoint candidates per edge. Pairwise-distinct explicit train/validation/holdout seeds use `std::mt19937_64` plus `bounded-range-v1`; only CPU/rate data changes by partition. Nominal/robust share workload, hard constraints, weights and scales. Provider JSON records all dimensions, seeds, selected partition, RNG and oracle limits.
- Holdout semantics: `--evaluate-holdout` solves train/validation once, then sends the exact same assignment and route-candidate indices through the C++ validator under holdout data. Output marks same indices and tuning false. Python source solving and provider oracle use reject holdout; no independent holdout optimum is called held-out evaluation.
- Correctness results: 4-function nominal SciPy status 0/gap 0.0 matches the complete 16-combination C++ oracle at `1333744000000/3000000000000`; the frozen map remains feasible on holdout at `1345924000000/3000000000000`. Eight-function robust matches all 256 assignment/route combinations at `2808606000000/3000000000000`. Both incumbents pass actual C++ validation and use multiple nodes. The 64-function holdout emits `ready`, 4 nodes, 63 edges/route sets, 12 links and 252 candidates without search.
- Verification: fresh strict normal CMake/Ninja CTest passed 24/24 in 26.94 s; optional installed NumPy 1.26.4/SciPy 1.11.4 CTest passed 27/27 in 32.36 s; targeted post-format fixture/provider/integration CTest passed 3/3. Python byte compilation and no-excuse audit pass. `git diff --check` passed before record closeout. `clangd`/`basedpyright` remain unavailable because installation was previously declined.
- Arithmetic check: generated execution is at most 480,000 ns/job, below the unchanged `maximum_model_time_ns` cap. The existing `execution_ns_per_job * 1,000,000` product is at most 480,000,000,000, below `uint64_t` and the exact-double coefficient gate.
- Limits/next: synthetic host correctness only; no hardware/performance benchmark, calibrated workload, scalable 16/32/64 solve, physical network result, full-route global proof, architecture conclusion, dependency install, global setting, commit, push or merge. Lead reviews and decides future AGX sequential benchmarking.

## 2026-12-18 08:20–08:44 KST — Two-phase frozen mapping correction
- Actor / task: Sisyphus-Junior (OpenCode), R-01 / R-04 / EE-03 / P1, continuation on local base `8ae0cad`; NOT_SYNCED.
- Review/red evidence: live duplicate `--partition` reproduced validation data mislabeled as holdout; training required/emitted all three seeds; the old frozen claim omitted vectors/hashes and was not gated on source C++ validation. Failing-first Python/C++ duplicate tests and one-seed fixture compile test failed as intended.
- Changes: all scalar options reject duplicates; sized provider receives/emits one selected-partition seed. Train/validation freezing requires a feasible C++ source candidate and writes exact assignment/route vectors plus seven canonical SHA-256 identities. Separate `mapping_holdout.py` verifies source model/config/topology/objective/candidate/validation, revalidates source, checks holdout topology/objective/fixture compatibility and only then evaluates unchanged vectors.
- Adversarial results: topology-hash tampering exits as `artifact_error`; a modified/rehashed invalid candidate returns `not_run/source_candidate_rejected` with no holdout candidate. No-incumbent/source-rejection freeze status is also `not_run`.
- Verification: fresh strict normal CTest 25/25 and optional installed-SciPy CTest 28/28; post-final-edit reruns passed 25/25 in 27.37 s and 28/28 in 32.31 s. Python byte compilation and no-excuse audit pass. Manual help, duplicate rejection, four-function source solve/oracle/artifact and separate holdout replay pass; all nine replay checks were true.
- Limits: no-tuning and one-time holdout use are experiment policy, not secrecy or technical prevention. SHA-256 values are deterministic identities, not signed authentication; distinct seeds do not prove statistical independence. No performance/hardware run, dependency install, global setting, commit, push or merge.

## 2026-12-18 08:53–09:00 KST — Holdout seed and outcome-semantics correction
- Actor / task: Sisyphus-Junior (OpenCode), R-01 / R-04 / EE-03 / P1, continuation on local base `8ae0cad`; NOT_SYNCED.
- Failing-first evidence: the new focused driver reported `FAIL` for source-seed rejection and operational provider-validation failure while real feasible and real infeasible holdout checks already passed. The infeasible case uses a real 64-function frozen candidate that is feasible at source seed 1 and `infeasible`/`infeasible_mapping` at holdout seed 1001.
- Changes: replay compares the requested holdout seed to artifact source metadata before provider execution. Completed provider pairs are limited to exit-0 `feasible`/`feasible` and exit-1 `infeasible`/`infeasible_mapping`; other validation records become `provider_error` with exit 2. Honest infeasibility remains `evaluated`, `holdout_feasible=false`, exit 0.
- Verification: failing-first focused test turned green 4/4; Python byte compilation passed; direct MILP status and integration drivers passed; affected CTest slice passed 7/7. Manual CLI returned evaluated feasible exit 0, same-seed rejection exit 2 before a deliberately nonexistent provider path, missing-provider `provider_error` exit 2, and help exit 0. No performance test, dependency install, environment change, commit, push or merge occurred. `basedpyright` remains unavailable because installation was previously declined.
- Limits: distinct seeds prevent identical deterministic generator replay but do not prove statistical independence. The fault-injected provider case validates control-flow semantics only and is not an independent scientific result.

## 2026-12-18 10:00 KST — Sized fixture and freeze/replay publication prepared
- Actor / task: Sisyphus-Junior (OpenCode), R-01 / R-04 / EE-03 / P1 on `sdv/EE-02-mapping-validator` for PR #6.
- Publication commits: `a5a353d` deterministic sized fixtures; `fae641f` validated candidate freeze; `874d4da` holdout replay; `fbdc643` bridge/CMake integration; `5681b2a` workflow contract; `a9e4821` research scope; `0fcbecb` session records.
- Pre-publication checks: scoped status/diff/history and PR target were inspected; `git diff --check` passed; privacy scan found no credentials, private keys, tokens, personal paths or large artifacts. The only secret-keyword matches explicitly state that seed secrecy is not provided.
- Verification evidence carried forward: prior fresh strict normal CTest passed 25/25 and optional installed-NumPy 1.26.4/SciPy 1.11.4 CTest passed 28/28; focused correction CTest passed 7/7; manual source freeze and separate replay covered feasible, infeasible, same-seed, tamper and provider-error paths. No benchmark was run during publication.
- State: implementation, tests, contracts and immutable records are committed for a normal push to existing PR #6. Independent GitHub approval is still absent; no merge, force push, benchmark, dependency installation or global setting change is authorized or claimed.

## 2026-12-18 10:06–10:28 KST — R-04 bounded AGX MILP scale matrix
- Actor / task: Sisyphus-Junior (OpenCode), R-04 / EE-03 / P1, source `51cb1da9cbb36baf2534d830a184da3407cf8654` on `sdv/EE-02-mapping-validator`.
- Protocol: preregistered one strictly serial nominal and robust solve at F=4/8/16/32/64, train seed 101, 30-second limit, zero requested relative gap, fixed weights/scales and CPU affinity 8–11. Complete finite oracle only at 4/8. Ten C++-validated candidates were frozen before commitment-revealed holdout seed 303; each unchanged candidate was replayed once without tuning.
- Results: both objectives at F=4–32 returned exact `optimal_within_candidate_routes`, zero gap and equal incumbent/bound. F=64 returned status 1/`limit` with validated incumbents: nominal objective/bound 9,593,318/9,522,834, gap 0.7347%, 30.64 s; robust 10,619,933.999999983/10,578,914, gap 0.3863%, 30.63 s. All four small oracle comparisons completed 16 or 256 combinations and matched exactly. All ten holdout evaluations were feasible; they are not holdout optima.
- Difficulty: variables/rows scale from 32/98 to 512/698; dense coefficient count rises 113.96x. Size 32 took 3.13/3.34 s while size 64 exhausted the bound. One observation per condition, dynamic clocks and no continuous thermal/isolation control support descriptive difficulty only, not confidence, asymptotics, or speedup.
- Preserved failures: ten initial shell launches failed before solver start because `/usr/bin/time` is absent; BusyBox `time` was used without install and failed files were not overwritten. CMake version lookup initially omitted scoped `LD_LIBRARY_PATH`; `tegrastats --count` was unsupported; first dimension analysis omitted `PYTHONPATH`. All are recorded and did not alter matrix/holdout settings.
- Verification/evidence: Release build succeeded; full optional-SciPy CTest passed 29/29. Raw solver/status/bound/gap/incumbent/oracle/holdout/time/resource/environment files, frozen vectors, preregistration, compact results and limitations are under [RUN-20261218-100657-EE-R04-MILP-SCALE](agent-records/experiments/2026-12-18/RUN-20261218-100657-EE-R04-MILP-SCALE/summary.md). No install, system/power/clock change, exhaustive search above 8, commit or push.

## 2026-12-18 11:32 KST - R-04 scale seed provenance correction
- Provenance review found seed 303 was selected and used in the 07:52 sized-fixture session, before the 10:06 scale study. The later run-local commitment reveal therefore did not make it an untouched or fresh independent holdout.
- Reclassified all ten unchanged seed-303 replays as previously exposed, reused validation evidence. Their validator-feasible outcomes remain unchanged; they do not establish independent replication, statistical independence, holdout optimality or fresh held-out generalization.
- Preserved every raw output, candidate, preregistration, compact result and `holdout-reveal.txt`. Added a checksummed `provenance-correction.md`, updated canonical summary/index language and retained prior manifest/summary/checksum anchors in manifest audit history. No new run, benchmark, replay, tuning, commit or push.

## 2026-12-19 03:36–03:46 KST — R-05 SciPy versus constructive/move/swap
- Actor / task: Sisyphus-Junior (OpenCode), R-05 / EE-03 / P1, base `51cb1da`; local NOT_SYNCED with preexisting uncommitted heuristic source.
- TDD/change: the adapter regression first failed because no local-search freeze script existed. Added a minimal adapter that revalidates C++ search vectors/objective and reuses the frozen artifact/holdout evaluator; completed and zero-wall-time retained-incumbent cases pass.
- Protocol: one serial train observation for each algorithm/objective/F=8/16/32/64 under identical source seed, constraints, finite routes, weights/scales and 30-second internal limits. Sixteen validated artifacts were hash-committed before selecting a distinct OS-random holdout seed; all were replayed once with no post-reveal tuning.
- Results: SciPy exact through F=32 and bounded at F=64 with 0.7347%/0.3863% gaps. Heuristic locally optimal but 4.956–9.856% above SciPy train candidates and mismatched both F=8 complete oracles. All 16 holdout outcomes feasible; heuristic 3.664–10.841% higher than paired SciPy candidates. Negative result retained.
- Verification/evidence: strict Release build and optional-SciPy CTest 32/32 pass; Python compile/no-excuse, 51 JSON parses, artifact/archive hashes, privacy scan and actual CLI train/replay surface pass. Evidence is [RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC](agent-records/experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/summary.md).
- Limits: one fixed-order synthetic family observation, finite routes, dynamic clocks, no statistical-independence/repeatability/global-optimality/calibrated/physical-network claim. Equal internal limits have disclosed different startup boundaries. No install, runtime/global change, commit or push.

## 2026-12-19 04:08 KST — R-05 derived-unit and provenance correction
- Oracle review found the public table/results juxtaposed C++ objective numerators with raw reduced-unit SciPy bounds. Raw records report divisor 2,000,000. Canonical schema v2 now includes raw objective/bound, divisor and numerator-equivalent bound for all eight pairs. F64 comparable bounds are 19,045,668,000,000 nominal and 21,157,828,000,000 robust; reported gaps and outcomes are unchanged.
- Preserved the prior results, summary and checksum index byte-for-byte under explicit v1 names with original hashes. Raw solver/heuristic/holdout records, preregistration, candidates, commitment and reveal files were not edited or rerun.
- Provenance downgrade: commitment/reveal chronology is operator-attested only because there is no external timestamp/signature/independent observer. The asserted benchmark-executed adapter preimage and patch to final source are unavailable, so the previous help-only assertion is not independently verifiable.
- Machine audit checked all eight raw-to-derived conversions and preserved artifact hashes; canonical/superseded JSON parses and refreshed checksums pass. Evidence: [correction](agent-records/experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/provenance-correction.md), [audit](agent-records/experiments/2026-12-19/RUN-20261219-033649-EE-R05-SOLVER-HEURISTIC/correction-audit.txt).
- No benchmark, holdout, tuning, install, runtime/global change, commit or push occurred.

## 2026-12-19 12:15 KST — R-04/R-05 scoped publication to PR #6
- Actor / task: Sisyphus-Junior (OpenCode), R-04 / R-05 / EE-03 publication on `sdv/EE-02-mapping-validator`.
- Commits: `54ed4ba` scenario-aware local search, `1d08794` frozen-candidate adapter, `f7943c1` protocol boundaries, `91e9f2d` corrected R-04 archive, `31449ce` corrected R-05 archive, and `7b9bff2` tracking/handoff. The normal push advanced PR #6 from `51cb1da` to `7b9bff2395f33cbc5f2b56e24cba8652f471c11a`; `git ls-remote` and `gh pr view` matched that head.
- Verification: workspace-local strict build succeeded; fresh normal CTest passed 29/29. Both evidence `sha256sum -c` audits passed. Manual train local search returned a validated finite-route candidate, the adapter revalidated/froze it, and direct holdout optimization was rejected as evaluation-only. `git diff --check` passed.
- Privacy/scope: explicit path staging only; no ignored/untracked private material was added. Publication scans found no credentials, private keys, personal workspace paths, MAC/IP addresses or private endpoints in the committed evidence. Private local material outside the listed source/test/document/evidence paths was neither deleted nor uploaded.
- Integrity limits preserved: R-04 seed 303 remains reused validation, not fresh holdout; R-05 chronology remains operator-attested, the asserted executed adapter preimage/patch remains unavailable, and the divisor-2,000,000 bound correction plus superseded v1 files remain archived. No broad performance, statistical-independence, global-route, physical-network or architecture claim was added.
- GitHub state at 12:15 KST: PR #6 OPEN at the matching head; refreshed hosted C++ checks were queued/in progress. No force push, merge, dependency installation, settings change or benchmark occurred.

## 2026-12-21 02:45 KST — R-05 safe source publication preparation
- Actor / task: Sisyphus-Junior (OpenCode), R-05 / PERF-02 E/E source review from base `fbdb01f`.
- Source commits: `78f5876` through `098d7d6` split exact indexed/incremental objectives, bounded cycle search, deterministic balanced multi-start, diversified fixtures, bridge/Python end-to-end timing and source provenance into reviewable units.
- Verification: fresh GNU 13.3.0 strict Release build and optional-SciPy CTest passed 55/55 in 45.88 s. Manual CLI checks covered help, a balanced incremental candidate with full vectors/objective/provenance, and holdout-optimization rejection. `git diff --check` and targeted privacy scans found no private path, credential, private-key, MAC/IP or private endpoint in the selected source/tests/docs.
- Publication scope: source, tests and sanitized documentation only. Local raw experiment bundles, private-context session reports, build outputs, bytecode and `audit-live-source.txt` remain untracked or unstaged and were not changed or deleted.
- Limits: no benchmark experiment, holdout evaluation, tuning, performance/quality improvement, global-route proof, hard deadline, physical-network or hardware claim. A downstream clean-source comparison requires a new protocol, clean revision, exact binary SHA-256 and external whole-command elapsed.
