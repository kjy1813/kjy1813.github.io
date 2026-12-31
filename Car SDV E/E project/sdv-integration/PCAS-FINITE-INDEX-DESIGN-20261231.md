# PCAS finite-index acceleration design

Status: PROPOSED. No acceleration or speedup is established by this record.
Existing R19, P07, DEV01 and V2 evidence remains unchanged.

## Observation and falsification

The V2 observer attributed 27.16% of instrumented dispatch time in one
synthetic workload to future-release/forecast index lookup. The observer itself
substantially perturbed timing, and this is not a reliable ranking of native
costs. The counterhypothesis is that maintaining additional metadata and
checking validity intervals costs more than the existing segment-tree lookup,
or that this workload is not representative. A later independently reviewed
serial, observer-free, same-workload ablation with all combinations of the two
controls can disprove a benefit. Hold inputs, admission, policy, clock semantics,
telemetry and logical prediction budget constant; retain negative results.

## Reference and boundaries

The configured forecast vector is finite. Its identity is the actual record,
including the original observation timestamp and confidence, not a generated
periodic occurrence. The baseline runner assigns forecast indices from the
globally sorted plan, not per-task sequence numbers. The runtime interface does
not receive periods, phases, burst sizes or an authoritative periodic end
condition. Those inputs would be required to infer additional occurrences;
no such inference is permitted. A finite index may only point to configured
records and must terminate at their actual end.

The production PCAS path uses the existing segment index to select at most one
record, ordered by guarded latest start, then release and forecast index. Its
jitter window can select a past release that masks a future one; the selector
then applies its own rules. Do not replace that with a multi-forecast sequence,
filter the past record earlier, or change EDF fallback. Simultaneous releases,
ties, saturation and exact interval boundaries must retain reference behavior.

Any per-task incremental structure must represent arbitrary removals by actual
forecast index, not assume admissions arrive in task order. Configuration and
reinitialization invalidate all derived state; observation, expiration, queue
full, admission and dequeue must update or invalidate every affected entry.
Unknown formats, unsupported identities, non-monotonic query time, uncertain
validity or failed invariants require the unchanged reference index. A reuse
interval must account for horizon entry, jitter exit, guarded-latest-start
expiration and all mutations; EOF is not evidence of a recurring release.

The ready queue, actual release, TTL and admission checks remain live and
unchanged. Every decision field, selected identity, wake, fallback reason, loss,
forecast confidence and age, original observation time and logical prediction
step count and budget must match the reference for identical runtime state.
Acceleration must not refresh stale observations or change which logical work
is charged. Control combinations must be independently selectable without
altering existing policy interventions.

## Correctness gate

Before performance experiments, compare the complete reference and accelerated
runtime paths across all control combinations, including arbitrary and duplicate
observation, absent and stale confidence, TTL and admission outcomes, equal
release times, jitter masking, saturation, time boundaries, reconfiguration,
EOF and budget exhaustion. A direct selector-only comparison does not prove
runtime index integration. Review any unsupported cases and confirm they use
the original index. No benchmark or holdout is authorized by this document.
