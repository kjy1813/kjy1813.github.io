# Session 20261217-223217-KST-HEPHAESTUS-EE03-CONT — bounded routing comparison

- Start / end (KST, UTC+09:00): 2026-12-17 22:32–2026-12-18 01:08.
- Agent / platform / task: Hephaestus (OpenCode), AGX Orin host, EE-03 / R-03 / R-04 / EXP-E1.
- Source: clean experiment build `8fd490b326cb912368848fe1048f8ccdc31af181`; retained historical reference `0d66168d8acc9e0388e8987b454da70905ad1b87`. Existing PRs were not merged.
- Objective: apply owner-supplied independent routing analysis, bound path exploration and compare only identical complete route semantics.

## Actual work and evidence

| Time KST | Action | Outcome |
|---|---|---|
| 2026-12-17 22:32 onward | Reviewed existing EE-02/EE-03, independent analysis and runtime contracts | Confirmed eager path generation bypassed the prior route-combination cap; new source uses explicit path-work bounds and greedy BFS. |
| 2026-12-18 00:53 onward | Executed 30 sequential sparse/dense route comparisons and five placement CLI runs under process affinity CPUs 8–11 | All 30 route selections matched; dense six-middle-node retained-path counts were 1,956 versus 1. Exact five-sample elapsed values and modeled objective vectors are in the [bundle](../experiments/2026-12-18/RUN-20261218-EE03-ROUTE-PLACEMENT-RPT5/summary.md). |
| 2026-12-18 before handoff | Validated archive analysis, SHA-256 and temporary integrated source overlay | All 35 raw JSONL copies and 43 listed artifact checksums passed archive verification; combined runtime/E/E CTest passed 26/26. |

## Limitations and next action

- Reference preflight is excluded from its timed path call. Completed path count is not process RSS or total allocation; five samples, fixed/dynamic host conditions and unknown clock uncertainty do not support generalized gain or causal claims.
- Topologies are synthetic, resource budgets are modeled and placement metrics are not physical AGX network measurements. Lexicographic objective is distinct from unimplemented nominal/robust objectives.
- Obtain independent review before merging. Compare matched full mapping workloads, preserve telemetry and add nominal/robust solver baselines only with clear objective definitions. No system-wide setting or physical network was modified.
