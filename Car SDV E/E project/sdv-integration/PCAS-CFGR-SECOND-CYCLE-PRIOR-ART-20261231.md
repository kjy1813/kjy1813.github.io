# PCAS and CFGR second-cycle prior-art note

Status: research context only, 2026-12-31. This is not a claim of novelty,
performance improvement, or independent evaluation. The previous R19 and P07
experiment packets and their derived analyses are unchanged by this note.

## Existing methods

- Leinweber, Hartenstein, and Andelfinger, [Enabling Cross-Event Optimization in
  Discrete-Event Simulation Through Compile-Time Event Batching](https://arxiv.org/abs/1805.04303)
  (2018), combine multiple events into compilable batches while preserving
  causality using model-dependent lookahead. This is precedent for batching,
  not evidence that PCAS logical-budget accounting follows their design.
- Lagerkvist and Schulte, [Advisors for Incremental Propagation](https://link.springer.com/chapter/10.1007/978-3-540-74970-7_30)
  (2007), describe propagator state and variable-change information for
  incremental constraint propagation. They are precedent for dependency-aware
  incremental evaluation, not a proof that this project's validator can skip
  any particular check.
- Verfaillie and Schiex, [Solution Reuse in Dynamic Constraint Satisfaction
  Problems](https://cdn.aaai.org/AAAI/1994/AAAI94-302.pdf) (1994), study reuse
  and repair of solutions as constraints change. Reuse and no-good recording
  must not be presented as independently novel techniques here.
- Sierra and Varela, [Pruning by dominance in best-first search for the job
  shop scheduling problem with total flow time](https://link.springer.com/article/10.1007/s10845-008-0167-4)
  (2010), derive sufficient dominance conditions for a scheduling search.
  Their objective-preserving pruning does not automatically preserve this
  project's decision telemetry or bounded-search enumeration.
- Duplyakin et al., [Avoiding the Ordering Trap in Systems Performance
  Measurement](https://www.usenix.org/system/files/atc23-duplyakin.pdf)
  (2023), analyze order dependence in system benchmarking. Rotated or randomized
  order alone does not establish that the testbed is isolated or eliminate
  time-varying confounders.

## Project-specific questions

1. Can a PCAS implementation reduce actual simulation work while preserving
   each decision, optional loss field, and the exact logical prediction-step
   counter, including exhaustion at every budget boundary?
2. Can CFGR avoid repeated work without changing candidate order, feedback,
   logical budgets, or full per-candidate feasibility validation? A cache keyed
   only by function assignment is insufficient because different routes for the
   same assignment can have different link-capacity outcomes.
3. Does either change reduce observed cost under a separately registered,
   matched development experiment? Existing R19 and P07 outcomes alone do not
   answer this question. Actual-clock deadlines can make a faster search visit
   more candidates, so deterministic equivalence and timed behavior must be
   reported separately.

Any project contribution must be described as a specific implementation,
invariant, and measured outcome. Existing component techniques and a proposed
combination do not by themselves establish scientific originality.
