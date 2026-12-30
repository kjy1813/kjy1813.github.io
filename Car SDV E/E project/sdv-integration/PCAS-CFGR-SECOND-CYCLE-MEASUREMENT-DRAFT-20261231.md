# PCAS and CFGR second-cycle measurement draft

Status: **DRAFT, NOT PREREGISTERED, NOT RUN**. This document is an experimental
design proposal, not a result. The concrete workloads, executable hashes,
source snapshots, limits, environment observations, output locations, and
analysis implementation must be frozen in a new packet before measurements.
Do not use or change R19 or P07 as an output directory, and do not use a
holdout input for development selection.

## Question and falsifier

Compare each optimized implementation with its own frozen pre-optimization
implementation. The hypothesis is that eliminating repeated implementation work
reduces total cost without changing the intended decision or search semantics.
The counter-hypothesis is that the change has no meaningful benefit or regresses
under the same workload. A reproducible semantic mismatch rejects the optimized
implementation regardless of timing.

## Baseline and correctness gate

- Build baseline and optimized code in separate directories from captured,
  immutable source inputs using the same compiler, build mode, flags, and
  dependencies. Record complete commands and executable SHA-256 digests.
- For PCAS compare complete dispatch decisions, including selected index, wake,
  action, fallback reason, evaluated count, optional losses, prediction steps,
  and budget at exact-boundary and counterexample inputs.
- For CFGR compare status, selected assignments and routes, objective,
  feasibility and feedback, graph ordering, and group/assignment/route counters
  under deterministic clock observations and identical logical limits.
- A missing comparison surface makes the relevant correctness gate BLOCKED; a
  matching aggregate objective alone is not equivalence.
- For equal-work timing, use the existing deterministic clock or a nonbinding
  real-time limit and identical logical budgets. Real-clock wall deadlines may
  change how many candidates are evaluated, even with correct code; report that
  behavior separately rather than treating unequal work as a pure speedup.

## Proposed execution and analysis

For each separately frozen workload and track, conduct one untimed warm-up per
build, then ten serial ABBA blocks: baseline, optimized, optimized, baseline.
This gives 20 timed process observations per implementation. No builds or other
project experiments should run concurrently. Record available read-only system,
thermal and frequency observations without altering services, clocks, power,
affinity, or security settings. Cooperative access does not prove host-wide
isolation.

Measure external monotonic elapsed time for the complete process. Retain every
invocation, including failures, timeouts, incomplete work and unfavorable
measurements. Per block calculate `ratio = (B1+B2)/(A1+A2)`; report all raw
times, each ratio, the median ratio and spread, and the number of blocks faster
or slower. Process startup is included in both arms and may mask internal cost.
Additional internal cost, allocation, and energy claims require actual relevant
instrumentation and must not be inferred from elapsed time.

The proposed **development screening**, not a statistical significance test,
classifies an improvement only if correctness passes, all ten blocks are valid,
the median ratio is at most 0.95, and optimized is faster in at least eight
blocks. Classify a regression when the median ratio is at least 1.05 and
optimized is slower in at least eight blocks. Otherwise report inconclusive;
missing correctness evidence or incomplete blocks are blocked/incomplete. The
5% margin is a proposed practical threshold, not a measured noise floor.

Before launch, register fixed input identities, detailed commands, output schema,
timeouts, execution order, all failure handling, and the evidence root in a new
versioned packet. Preserve raw and derived outputs separately; do not silently
repeat or replace failed runs.
