# Backlog

Status values: PLANNED, IN_PROGRESS, BLOCKED, REVIEW, VERIFIED. All initial tasks unassigned and PLANNED. Assign before starting.

| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| CP-01 | P0 | Inventory hardware and toolchains | — | versioned environment record |
| CP-02 | P0 | Workload, interfaces, clock model | CP-01 | reviewed schema and clock error plan |
| CP-03 | P0 | Virtual ECU simulator and repeatable baseline | CP-02 | fixed-seed runs, unit tests |
| CP-04 | P0 | Bench MCU RTOS/CAN and Ethernet gateway | CP-02 | isolated bench round trip and trace |
| CP-05 | P0 | Timestamp and benchmark collection | CP-03 | documented clock and loss accounting |
| EE-01 | P0 | Distributed, Domain, Zonal models | CP-02 | equivalent workload and topology diagrams |
| EE-02 | P0 | Function graph, hard constraints, manual baseline | EE-01 | constraint validator with infeasible cases |
| EE-03 | P0 | Greedy + MILP mapping optimizer | EE-02 | comparison on same instances, solver gap |
| EE-04 | P0 | Network and architecture verification | EE-03, CP-05 | measured/modelled results distinguished |
| EE-05 | P1 | Fault containment/local fallback design | CP-04, EE-01 | fault impact and bounded test report |
| SW-01 | P0 | Versioned vehicle service contract | CP-02 | contract tests |
| SW-02 | P0 | Service gateway/middleware lifecycle | SW-01, CP-03 | restart and invalid/stale input tests |
| SW-03 | P0 | FIFO/static priority/EDF baselines | SW-02, CP-05 | same workload and queue semantics |
| SW-04 | P0 | Adaptive mixed-criticality runtime | SW-03 | ablation and deadline/AI trade-off |
| SW-05 | P0 | Automated integration/regression test harness | SW-02 | repeatable pass/fail reports |
| SW-06 | P1 | AI workload and failure recovery | SW-04, CP-04 | controlled load and recovery evidence |
| SW-07 | P2 | OTA/rollback sandbox prototype | SW-05 | version compatibility and rollback tests |
| DOC-01 | P0 | Safety requirements and traceability | CP-02 | reviewable requirement-to-test matrix |
| DOC-02 | P0 | Two distinct technical reports and demo | EE-04, SW-05 | results linked to raw evidence |
| DOC-03 | P1 | Literature/standards review | — | sources, versions, limits recorded |

## Claim template
ID / owner / start timestamp KST / branch / files / status / blocker / expected evidence. Update this table or add an adjacent task note before starting.

## Performance and troubleshooting workstream (initial PLANNED)
| ID | Priority | Task | Depends | Done when |
|---|---|---|---|---|
| PERF-01 | P0 | Profile/freeze credible baselines and select primary KPI per track | CP-03, EE-02, SW-03 | versioned benchmark, workload and baseline trace |
| PERF-02 | P0 | E/E optimization and root-cause evidence | PERF-01, EE-03 | feasibility checked, strong baseline comparison, measured/modelled distinction |
| PERF-03 | P0 | SDV runtime optimization and ablation | PERF-01, SW-04 | latency/misses and AI throughput jointly reported |
| PERF-04 | P0 | Regression, repeatability and resume evidence review | PERF-02, PERF-03 | raw runs, uncertainty, guardrails, verified or explicitly unverified claim |
| TS-TRACK | P0 | Continuous troubleshooting and failed-attempt documentation | — | issue index, reproducible symptoms, tested fixes, regression evidence |
