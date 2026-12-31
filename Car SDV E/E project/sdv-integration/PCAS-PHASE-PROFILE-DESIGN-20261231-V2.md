# PCAS opt-in phase observer design V2

Status: development instrumentation only; no policy optimization.
The uninstrumented production build remains the default. A separate build
defines `SDV_PHASE_PROFILE` and measures nested wall-clock scopes using a
thread-local parent chain. Each parent subtracts its direct children's inclusive
durations; unattributed work remains in explicit parent residuals. Clock reads,
scope bookkeeping and relaxed atomic aggregation perturb the execution and may
be attributed to parents, so reported durations are instrumented observations,
not exact uninstrumented costs. Invalid or negative samples are counted.

The requested queue/TTL scan, candidate materialization, forecast-index lookup,
EDF lookup, forced-defer scans, forecast preparation, guarded-risk calculation,
counterfactual simulation, trace and dispatch-telemetry functions are separate
named scopes. Dispatch telemetry is outside the decision root and not added to
it. PCAS decisions and the prediction budget must remain identical for direct
same-input evaluation; on/off runtime behavior may differ because instrumentation
changes real scheduling, clock boundaries and admission timing.

Before any performance conclusion, use a new versioned diagnostic packet with
profile-off/on comparisons, fixed workloads, real output consistency, phase
accounting and observer overhead. Existing R19, P07, DEV01 and V1/V2 results
are immutable. The user's proposed offline schedule and CFGR prefix algorithms
remain unimplemented.
