# Project status

Updated: 2026-12-11 KST | M0 / PLANNED

| Area | Status | Evidence |
|---|---|---|
| Project scope and two-track split | Draft documented | README, ADR-0001 |
| Hardware inventory | Needs verification | common-platform/README.md |
| Requirements / topology / interface | Draft | docs/requirements.md |
| Virtual ECU and baseline | PLANNED | no code or measurement yet |
| E/E optimizer | PLANNED | no implementation yet |
| SDV runtime and integration | PLANNED | no implementation yet |
| Physical CAN / MCU / SIL/HIL | PLANNED | no verified runs yet |
| Safety analysis | Draft plan | no completed HARA/FMEA/FTA |
| Portfolio | PLANNED | no measured claims |

## Next session
1. CP-01: AGX Orin board/OS/toolchain/CUDA/network interface/power mode inventory first; optional hardware inventory second.
2. CP-02: agree workload and vehicle signal/interface model; lock testbed limits and clock method.
3. EE-01: define three topology configurations and function graph.
4. SW-01: define service contracts and integration acceptance tests.
5. Review M0 deliverables before implementation.

## Open decisions
- Exact MCU board, CAN FD transceivers, Ethernet adapter/switch and budget.
- Primary middleware: vSomeIP candidate; DDS/Zenoh only if justified.
- MCU OS: FreeRTOS or Zephyr after board check.
- Linux real-time policy/clock precision and feasible deadlines.
- Separate implementation repository vs this project subtree (currently documentation hub only).

## Performance / troubleshooting status
- Performance-first policy and candidate KPI: DRAFT, see docs/performance-plan.md. Baselines not measured, final thresholds not frozen.
- Troubleshooting register initialized; no observed issues recorded yet. Actual problems only; planned risks are not incidents.
- Achievement register initialized; no verified improvement claims yet.

## Hardware decision (2026-12-11)
- **DECIDED:** AGX Orin is the primary and sufficient initial target for both P1 and P2. See [ADR-0002](docs/adr/0002-agx-orin-first.md).
- Orin Nano, MCU and PC are OPTIONAL extensions gated on verified AGX-only baseline and a justified need for physical distributed networking, RTOS or HIL evidence. Availability of owned Nano is not a prerequisite.
- Immediate next action: AGX inventory + reproducible local virtual ECU baseline. No physical hardware measurements performed yet.

## Detailed research plan v0.2
- P1: proposed scenario-aware robust mapping (nominal vs robust objectives and strong matched baselines). P2: proposed slack/interference-aware AI admission and bounded runtime. Both PROPOSED, no code or results.
- First actionable deliverable: AGX-01 inventory, then WP0–WP2 in docs/implementation-plan.md (schema, simulator, measured instrumentation). Do not implement adaptive method before baseline and root-cause evidence.
- Open choices requiring owner review/evidence: canonical workload, resource budgets, nominal/robust trade-off, application freshness requirements, acceptable AI goodput loss, solver availability on ARM64, deployment repository, exact kernel capabilities. Record in research-charter.md/ADR.
- Literature screening based on public abstracts and technical documentation; no comprehensive prior-art or reproducibility claim.

## Agent execution archive
Initialized 2026-12-11 KST: agent-records/ with environment, session, experiment, results, review and handoff templates. No actual AGX session, benchmark or troubleshooting incident was added in this documentation change. First agent task remains AGX-01. See agent-records/handoff/LATEST.md for current handoff.
