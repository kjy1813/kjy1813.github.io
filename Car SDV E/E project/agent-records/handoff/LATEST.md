# Latest handoff — ZonalSDV

Updated: 2026-12-14 03:03 KST. Author: Hephaestus (OpenCode). Stage M0 / IN_PROGRESS.
- Primary target: Jetson AGX Orin. Optional Nano/MCU/PC later.
- PR #1 and PR #2 are MERGED to `main`; PR #2 merge commit is `6a1664f563a038faf21fcf67a3e5ac97df54d4c4`. Owner-approved CP-02 directions remain distinct from configurable/unmeasured synthetic values and timing uncertainty.
- PR #3 (`sdv/R-01-workload-core`) is OPEN against `main`, head `d2aef50fc620437c21309c04863107fd1ce1d1c1`, UNSTABLE: Prettier fails and Deploy passes; no review decision. Do not merge without independent review.
- PR #4 (`sdv/SW-CI-CMake`) is OPEN against PR #3 at `13995ab51284a3d71a1bf89ef34fc16cef72c357`, CLEAN; the observed six common-platform/runtime/E-E matrix checks passed. It remains unmerged.
- `sdv/SW-03-runtime` is a local branch stacked on PR #4. Commits `d9d615b`, `f3b7ff9`, and `6baac07` implement a bounded worker/service runtime, signal validation and CPU workload CLI. Prior implementation-session CMake/CTest passed 4/4 and CLI smoke passed; this continuation changed no C++ sources and did not rerun CTest. Runtime branch is not yet pushed/reviewed.
- AGX run [RUN-20261214-AGX-SW-SCHED-TRACE-RPT5](../experiments/2026-12-14/RUN-20261214-AGX-SW-SCHED-TRACE-RPT5/manifest.json): 4 scheduler/tracing conditions × 50 jobs; all 200 were late against a configured 1 ms deadline. Pooled CPU-work p50 1,001,799 ns. EDF trace-on/off paired repetition-median delta +6,637 ns (+0.62% descriptive). Fixed order, five repetitions and missing exact argv/worker/queue/loop/seed settings make ranking, causal overhead and full reproduction inconclusive. No improvement or hard-real-time claim.
- The run's manifests, configuration, raw traces, typed analysis script and summary are indexed. Clock uncertainty and trace-loss counters were not measured/retained; this is synthetic CPU work, not a calibrated application baseline.
- E/E branch `sdv/EE-02-mapping-validator` has no implementation. The written function-graph/topology model is PROPOSED and does not freeze the concrete C++ input/result interface or all constraint semantics; confirm API scope before coding.
- Next: publish the runtime branch/evidence for review; repeat with exact hashed invocation config, randomized matched condition order, controlled sub-deadline work sweep, and recorded clock/trace-loss settings. For EE-02, await owner choice on using the proposed research model as the v0.1 validator API. No physical CAN/HIL, safety, optimizer benefit, or owner conclusion is claimed.

After each session, update this pointer; session files preserve history. Use TEMPLATE.md. If multiple agents are working, list each active task/branch and unresolved conflict; do not overwrite another agent's progress.
