# Session 20261217-223217-KST-HEPHAESTUS-SW03-EE03-CONT — contention diagnostics

- Start / end (KST, UTC+09:00): 2026-12-17 22:32–2026-12-18 01:08.
- Agent / platform / task: Hephaestus (OpenCode), AGX Orin host, SW-03 / R-02 / R-06; E/E integration checked separately.
- Source: runtime code `46c96fa`, clean experiment build at `86dc68edc7e34e3c3e2bfc83a7943c8a496356b0`; E/E comparison source `8fd490b`. No existing PR was merged.
- Objective: integrate external independent analysis without treating it as approval, confirm actual policy selection in bounded mixed/burst workloads, and preserve all raw records.

## Actions and observed results

| Time KST | Action | Outcome |
|---|---|---|
| 2026-12-17 23:08 | Recomputed owner-supplied external CSV analysis using `floor((N-1)*p)` | Published low/high response p50 121,266/65,446,063 ns and p99 182,467/127,366,810 ns match. See [review note](../reviews/REV-20261217-230819-EXTERNAL-SW03-ANALYSIS.md). |
| 2026-12-18 00:15–00:18 | Built Release from clean source; read-only power/thermal point samples; ran calibration and 30 mixed policy/worker conditions sequentially on CPUs 8–11 | 2,700/2,700 outcomes conserved; all 725 backlogged selections were FIFO-compatible; no policy ranking. [Bundle](../experiments/2026-12-18/RUN-20261218-SW03-MIXED-POLICY-W12-RPT5/summary.md). |
| 2026-12-18 after mixed | Executed 15 reverse-declaration-order policy runs sequentially with cyclic policy rotation | 1,125/1,125 outcomes conserved; static 155/155 and EDF 154/154 non-FIFO backlogged selections; priorities and deadlines aligned. [Bundle](../experiments/2026-12-18/RUN-20261218-SW03-REVERSE-POLICY-W1-RPT5/summary.md). |
| 2026-12-18 before handoff | Built and tested both code tracks, then a temporary combined overlay without a merge; verified archive scripts and SHA-256 | Runtime CTest 16/16; E/E initial CTest 10/10; combined CTest 26/26; all archived checksums passed. |

## Limitations and next action

- Original 200/200-late diagnostic and prior 2,000-row sweep were not overwritten. New workloads are synthetic; fixed cyclic ordering, unknown clock uncertainty and absent continuous thermal/frequency telemetry preclude scheduler-ranking or causal claims.
- Trace samples are under the runtime mutex; thread CPU is distinct from handler wall interval, and synchronous handler return is the only modeled delivery event. Queue high-water with trace loss is only a lower bound.
- Independent human review and merge approval remain outstanding. Push scoped commits and evidence; then compare conflicting priority/deadline orders and quantify tracing overhead. No GPU, physical CAN, HIL, system power/kernel change, or adaptive runtime experiment was performed.
