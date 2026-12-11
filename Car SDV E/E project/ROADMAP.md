# Development roadmap

Planning assumption: 2026-12-11 to 2027-03-18 (14 weeks). Actual 2027 recruiting dates are not assumed confirmed. Dates are targets, not completed work.

| Milestone | Target | Common | P1 E/E | P2 SDV | Exit gate |
|---|---|---|---|---|---|
| M0 | Dec 11–24 | Inventory, requirements, interface and clock plan | 3 topology designs, function graph | Service and test specification | Reviewed scope + ADR + test criteria |
| M1 | Dec 25–Jan 7 | Host-only virtual ECU and reproducible workload | Manual mapping and baseline | FIFO/default runtime baseline | Repeatable logs, functional tests |
| M2 | Jan 8–21 | Bench network, MCU RTOS, gateway | CAN/Ethernet signal mapping | Service lifecycle and integration | Physical or clearly labelled SIL round trip |
| M3 | Jan 22–Feb 4 | Instrumentation | Greedy/MILP mapping and constraints | Static priority/EDF and adaptive policy | Fair baseline comparisons |
| M4 | Feb 5–18 | AI workload and isolated failure tests | Fault containment and model validation | Runtime under load and local fallback | Traceable test records |
| M5 | Feb 19–Mar 4 | Repeatable test runs | Topology/mapping report | Regression automation, runtime report | Raw data + scripts + limitations |
| M6 | Mar 5–18 | Reproducibility and final review | Portfolio P1 | Portfolio P2 | Demo, report, verified results |

## Priority
P0: stable common baseline, P1 mapping optimizer with feasible constraints, P2 runtime with fair comparisons, reproducible measurement and isolated failure handling.
P1: physical two-zone expansion, automated integration tests, ISO 26262-inspired traceability.
P2/stretch: OTA/rollback, additional middleware, topology sizing, more detailed energy/cost models. Cut stretch before sacrificing baseline correctness.

Gate failure: retain evidence, reduce scope explicitly in ADR, revise dates; do not report unfinished work as passed.

## Performance-first exit gates
M1: freeze reproducible baseline and workload. M3: profile root cause before selecting proposed optimization; review primary KPI and constraints. M4–M5: paired comparisons against credible baselines, ablation, stress and regression tests with raw data. M6: independently review evidence and record at least one meaningful verified performance contribution per track as a goal. If no improvement is validated, report the outcome and limitations rather than invent a success. Drop stretch features first. Troubleshooting register maintained throughout.
