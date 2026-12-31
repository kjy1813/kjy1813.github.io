# PCAS work diagnostics v1

This is opt-in measurement instrumentation, not a performance result. Use
`--pcas-work-diagnostics on` with PCAS and tracing enabled; default is `off`.
The existing decisions.v1 and decisions.pcas.v2 CSV fields and schemas do not
change. The final manifest contains the separate `pcas.work.v1` diagnostics
object, with one record for each retained dispatch event that actually called
PCAS. Join it to the existing sidecar using `(run_id, event_sequence)`.
An event that bypasses PCAS, including a pre-policy TTL selection or stop
drain, has no record. A missing record is not a zero-work decision. The object
is null when disabled, incomplete, or failed, including artifact finalization
failure after collection; its loss and clock-unavailable
counts must be checked before treating retained records as a complete run.

For each recorded PCAS decision:

- `forecast_visits` counts loop entries before attempting a prediction-budget
  charge, including an entry whose charge fails.
- `forecast_charged` counts successful forecast-preparation charges, before the
  separate counterfactual count cap and before forecast validation. These are
  records supplied to the selector, not all records in the index. The actual
  runtime supplies at most one selected forecast.
- `alternative_attempts` counts non-EDF ready candidates immediately before
  their alternative-first simulation call. The skipped EDF candidate does not
  count; a call that aborts does count.
- `baseline_entries`, `alternative_entries`, and `wait_entries` count calls to
  the corresponding simulation. Their matching `*_completions` count only calls
  returning a loss. Each `*_aborted` is entry minus completion, counting aborted calls,
  including budget exhaustion and non-budget invalid simulation state.

The legacy `pcas_candidates_evaluated` field retains its existing path-dependent
meaning and is not the denominator for these counters. Prediction-step charges,
fallbacks, ordering, and existing telemetry remain unchanged. Instrumentation
adds branches, counters, retained records, serialization and memory usage;
on/off performance equivalence is not assumed. No timed study was conducted.
