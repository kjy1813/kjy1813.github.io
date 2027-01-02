# P2 — SDV Software Platform, Integration & Validation

Status: IN_PROGRESS. Independent contribution: runtime/service integration and automated verification, using P1 topology as a versioned input. A minimal single-host worker/service prototype is implemented and CMake/CTest-tested on `sdv/SW-03-runtime`, stacked on the C++ CI branch; it is not yet merged or a production runtime. Versioned service-contract negotiation and forced cancellation remain outside this prototype.

## Problem
When periodic control/health services and variable AI/telemetry workloads share a central Linux compute node, how can software preserve timing under contention without unnecessary AI throughput loss? How can integration and regression results be reproduced?

## Architecture
Vehicle applications → versioned service framework (registration, lifecycle, health, signal abstraction) → middleware (vSomeIP candidate) → runtime/queues/resource manager → Linux AP / RTOS MCU. Test orchestration spans all layers.
Use existing middleware implementation; own service logic, scheduler, monitoring, integration tests and evidence. MCU software may follow ASW/RTE-like/BSW-like layering, not a certified AUTOSAR implementation.

## Runtime research
Compare FIFO, static priority, EDF and proposed criticality-aware deadline policy + adaptive low-priority rate control. Laxity L = absolute deadline - current monotonic time - estimated remaining service time. Define tie-breaks, queue bounds, overload/drop policy, starvation limits and recovery hysteresis. Do not present user-space queue policy as OS scheduler or CAN arbitration.
Separate dispatch-time and completion-time metrics. Compare default Linux and tuned CPU affinity/priority/resource isolation with controlled config. AI TensorRT workload is optional until baseline works; record GPU/CPU synchronization and throughput. No hard-real-time guarantee from observed percentiles.
Ablate priority, deadline, affinity and adaptive rate separately. Preserve same offered workload and count discarded/expired tasks as not completed on time.

## Integration and validation
Contract/version checks, deterministic configuration, service startup/restart and health monitoring; test stale/missing data, bounded queues, local fallback, synthetic workload bursts. Automate host/SIL unit + integration tests with CMake/CTest or pytest; actual MCU bench tests separately labelled HIL only if physical hardware interfaces with simulated plant.
Stretch: sandbox OTA with version compatibility, atomic activation and rollback. No production vehicle update.

## Current local prototype
- A `std::bad_alloc` escaping worker selection or bookkeeping invalidates the
  run through `RuntimeCounts::worker_allocation_failed`, independently of
  `clock_failed`. Queued accepted work and dequeued work without a committed
  terminal are counted as unfinished; this count is aggregate-only and does not
  identify unfinished jobs or fabricate terminal timestamps or reasons.
  Already committed terminal records remain intact. `wait_idle()`
  returns false and restart is blocked. Call `stop()` to join remaining active
  workers before reading final aggregate counts; active workers completing
  after invalidation are accounted as unfinished. The baseline runner reports
  `WORKER_ALLOCATION_FAILURE` rather than a successful run. This does not cover
  arbitrary exceptions or allocations on the caller/admission path.
  If terminal insertion fails after a freshness check was appended, the worker
  removes that uncommitted check while retaining earlier committed check/terminal
  pairs. A later trace failure does not remove a check whose terminal committed;
  an allocation failure while recording a trace increments `trace_dropped` and
  still invalidates the worker run.
  Dispatch-event allocation failures increment `dispatch_telemetry_dropped`,
  or `no_ready_idle_telemetry_dropped` for a no-ready event, before propagating
  to the worker invalidation path. An accompanying monotonic-clock failure
  retains its separate clock-failure state and counter.
- Admission returns `AllocationFailure` when an item cannot be committed because
  of `std::bad_alloc`; its uncommitted identity, queue entry and terminal record
  are rolled back so the item can be retried. A successfully appended earlier
  batch prefix remains admitted and is notified. The failing item is followed
  by `NotAttempted` results for the untouched suffix. If allocation of the batch
  result vector itself fails before processing starts, `std::bad_alloc` escapes
  with no item admitted. A lost attempted trace remains counted as trace loss.
  Queue-full and already-expired outcomes retain their existing terminal/count
  semantics. Previously accepted queued jobs may be terminally reclaimed for
  TTL before the current item's allocation failure; those committed outcomes
  are retained.
  If copying a registered service handler throws an exception other than
  `std::bad_alloc`, admission rolls back the current item and rethrows the
  original exception. An earlier accepted batch prefix remains committed and is
  notified, but no per-item result vector is returned on that exception path;
  callers must not assume the entire batch was rejected. Later items are not
  attempted. Previously committed TTL-reclamation outcomes remain committed.
- `synthetic_timestamp_driver` is a separate logical-clock functional driver,
  not a benchmark. Run it with `valid`, `untagged`, `altered`, `foreign`, `stale`,
  or `freshness`; `synthetic_timestamp_driver_tests` checks the complete matrix.
  It issues the origin and schedule through the runtime, samples an event through
  that same runtime immediately before batch admission, and checks the admission
  trace. The controlled clock holds that event value constant through admission.
  This does not authenticate a physical release or external clock. A historical
  L3-only clock sample caused TTL-dependent handler and terminal-reason divergence.
  The current correction instead validates with the existing decision-completion
  sample, preserves L0's clock calls and separate dequeue/TTL check, and uses the
  reference decision. Scripted parity tests pass; they do not prove equivalence for
  every concurrent execution or support performance claims. No timing experiment
  is performed. See [MTS-EQ DEV03](MTS-EQ-DEV03.md).
  The current live fixture strengthens the historical mode-2 and mode-9
  expectations to require parity. The original historical assertions remain in a
  separately captured source and executable; their hash-checked CTest lane needs
  explicit source and binary paths and is not part of standard CI. It exercises
  the captured runtime and cannot substitute for the current-runtime test.
- `VehicleServiceFramework::issue_timestamp_capability` samples the runtime clock
  and returns a value-bound, runtime-epoch capability. Forecast and request tags
  are checked independently at configuration and admission; missing, altered,
  foreign or stale tags do not acquire temporal provenance. Untagged inputs
  retain legacy admission and scheduling behavior. Stop and clock failure
  invalidate the issuer epoch. Live temporal L3 requires trusted configured
  forecasts and every queued request, with current-epoch verification at use
  and commit; invalid provenance uses the reference path. A queued request with
  result-freshness metadata also uses the reference path, because its source
  timestamp is not bound by the capability. A capability authenticates neither a physical release
  event nor the accuracy of caller-selected offsets.
  To configure runtime-issued forecasts, construct with an empty forecast list,
  issue capabilities from that instance, call `start_paused()`, then call
  `configure_release_forecasts()` before releasing workers. Forecasts supplied
  to the constructor cannot carry capabilities issued by that new instance and
  therefore do not receive timestamp provenance. Invalid offset arithmetic
  rejects only that issuance; a zero or regressed issuer clock fails the runtime
  clock and accounts queued and subsequently finishing active work as unfinished.
  Runtime clock samples share one synchronized, nondecreasing watermark; equal
  values are permitted and an observed zero or regression fails closed. This
  assumes the callback uses one comparable monotonic clock domain. A change of
  clock epoch that does not produce an observed numeric regression is not
  detectable, and issued values do not establish physical event timing. The
  clock callback must not re-enter the runtime or wait on a thread that needs
  the runtime lock; callbacks are serialized and may execute under that lock.
- Observable release, handler-duration, forecast metadata and request-identity
  exceptions conservatively latch PCAS acceleration to the reference index; see
  [the exception boundary](PCAS-ACCELERATION-EXCEPTIONS-20261231.md) for exact
  thresholds, counters, false positives and unobservable inputs.
- `--pcas-work-diagnostics on` enables versioned per-dispatch PCAS work
  counters in the final manifest; it requires PCAS and tracing. See
  [PCAS work diagnostics v1](PCAS-WORK-DIAGNOSTICS-20261231.md) for exact
  denominators, loss handling, legacy compatibility, and observer limitations.
- `RuntimeOptions::pcas_static_periodic_metadata` and the independent CLI
  option `--pcas-static-periodic on|off` default to off. When enabled, the
  baseline passes task/run identity, first release, period, relative deadline,
  burst size, finite count, and cost alongside the original forecasts. Only
  when every descriptor matches every finite record does PCAS precompute each
  record's guarded latest-start value. The original forecast index, records,
  observation times, and segment tree remain authoritative. Missing or invalid
  descriptors use the original computation. The manifest reports validated
  builds, selected-record static lookups and reference fallback queries; a cache
  hit bypasses the static lookup counter. The reference tree is completed before
  optional setup; allocation failure discards optional state and uses that tree.
  Separate setup counters report static values and incremental nodes actually
  prepared, plus allocation failures, not elapsed cost or allocation totals.
  No performance benefit is established.
- If baseline periodic descriptor allocation fails, the run stops rather than
  silently changing ablations; normal finalization records `FAIL`, exit code 2,
  and `PERIODIC_DESCRIPTOR_ALLOCATION_FAILED` when bundle finalization succeeds.
  Finalizing the manifest can itself fail, including during persistent memory
  exhaustion, so a retained failure manifest is not guaranteed in that case.
- `RuntimeOptions::pcas_incremental_periodic_index` or
  `--pcas-incremental-periodic on|off` independently enables finite per-task
  ordered sets of original forecast positions. It validates the same descriptors
  even when static precomputation is off, selects within the existing jitter and
  horizon bounds, and updates the affected set on every reference-tree removal.
  Unmatched metadata and clock regression use the reference tree and invalidate
  an active query cache. It never generates a new forecast or
  uses a hyperperiod. Manifest counters report builds, index passes, removals,
  fallbacks and regressions. An index pass can find no forecast, and a validity
  cache hit bypasses the pass. Counters add instrumentation overhead.
- C++ callers can opt into PCAS forecast-query caching by setting
  `RuntimeOptions::pcas_forecast_query_cache = true` before constructing the
  framework; the default is `false`. The option does not change other policies.
  `runtime_baseline --pcas-forecast-cache on|off` independently controls it and
  records the value in hashed configuration and aggregate counters in the
  manifest. Hits are reused queries; misses are enabled-cache queries passed to
  the chosen index; fallbacks count all PCAS reference-index queries,
  including when disabled; invalidations count discarded cached entries; clock
  regressions are invalidations caused by backward query time. Counters describe
  completed repetitions and are null on incomplete runs. They add instrumentation
  overhead and do not change decision CSV schemas. It reuses only an original indexed
  forecast while its query validity interval is safe, and falls back to the
  existing index after a boundary, clock regression, removal or reconfiguration.
  Forecast age, admission, TTL and the prediction budget are still evaluated
  by the existing runtime path. No performance improvement is established.
- `VehicleServiceFramework` provides one in-process virtual ECU with a bounded pending queue, service registration, owner-thread start/stop/restart, duplicate run/task/sequence rejection, and a terminal-outcome ledger capped at the CP-02 one-million-release limit per framework instance. The ledger persists across stop/restart; construct a new framework for a new accounting epoch. A synchronous handler return is the local result-delivery event in this prototype; it is not a transport measurement. Handler exceptions map to the AI-proposed `DROPPED/HANDLER_FAILED` extension documented in CP-02; owner review is pending. `CapacityReached` is a pre-admission rejection, not a terminal outcome. The runtime does not model separate process failure domains or a Linux scheduler policy.
- `validate_signal` checks run/source identity, schema version, typed value/unit/range, expected source, coordinate frame, source validity, distinct duplicate/regressing sequence outcomes, clock-domain comparability, future timestamps and freshness. Freshness age equal to the limit is accepted; a different clock domain is explicitly classified incomparable. These are in-memory API errors; event-file serialization and cross-clock conversion are not implemented.
- `runtime_baseline` drives periodic CPU-only synthetic work through the real worker/service path, emitting per-job release/response/terminal CSV rows and summary metrics. The `on|off` trace-mode argument toggles bounded trace collection; lost trace rows are counted. The CLI labels these runs `MEASURED_SYNTHETIC_CPU_WORKLOAD`; a run can only be called multi-worker when its recorded worker count confirms that configuration. The command is:

```sh
runtime_baseline RUN_ID REPEATS JOBS WORK_ITERATIONS WORKERS QUEUE_CAPACITY \
  fifo|static-priority|edf|fixed-guard|release-edf|cost-slack on|off \
  PERIOD_NS RELATIVE_DEADLINE_NS \
  [--csv-output PATH] [--bundle-output PATH] [--seed N] \
  [--trace-capacity N] \
  [--admission-mode per-job|same-release-batch] \
  [--lookahead-ns N] [--release-jitter-ns N] [--guard-ns N] \
  [--max-defer-ns N] \
  [--result-freshness-limit-ns N] \
  [--source-sample-period-ns N] \
  [--configured-clock-offset-uncertainty-ns N] \
  [--freshness-uncertainty-limit-ns N] \
  [--task ID,JOBS,PERIOD_NS,DEADLINE_NS,PHASE_NS,PRIORITY,BURST_SIZE,WORK_ITERATIONS[,ESTIMATED_COST_NS]]...
```

- `sdv-integration` builds with CMake and registers runtime, lifecycle/accounting, startup-failure, CLI-surface, signal, provenance lifecycle, build-provenance, interruption, symlink-rejection and common-platform contract tests. CPU loop cost is synthetic and uncalibrated, so this is a measured software microbaseline, not application performance evidence or a hard-real-time claim.
- Every valid invocation creates a private, non-overwriting run bundle before opening outputs or launching work. `--bundle-output PATH` selects the exact new directory; otherwise a unique directory is created below the system temporary directory. The bundle starts with atomically published and synced `config.json` and `manifest.json`; the manifest is in `RUNNING` state and already contains the normalized-config SHA-256. Normal completion fsyncs `result.csv`, `decisions.csv`, and `source_samples.csv`, atomically changes the state to `PASS` or `FAIL`, records event and loss counts, and hashes all outputs. If the read-only hashing utility or an artifact is unavailable, the digest remains null with an explicit reason. Interruption leaves the initial `RUNNING` manifest and any partial outputs for recovery; an existing bundle directory is never reused.
- Without `--task`, the positional job/work/period/deadline values define the original single task. Repeatable `--task` entries define independently varied task IDs, counts, periods, deadlines, phase offsets, static priorities, burst sizes and work costs; their counts must sum to positional `JOBS`. A burst group shares one scheduled release and groups repeat each task period. Declaration order then task sequence deterministically breaks equal-release generation ties; runtime FIFO/static-priority/EDF ties still use lock-serialized enqueue order.
- Admission defaults to the existing `per-job` path. Opt-in `same-release-batch` groups only requests whose configured `release_ns` values are exactly equal, samples each request's actual release separately, and processes the ordered group while holding the runtime mutex once. A mixed scheduled-release batch is rejected before any item is admitted; queue capacity, duplicate identity, TTL, terminal records and traces remain per item, so partial acceptance is explicit in the returned result vector. The runner sleeps only until the known release of the current group and never waits under the runtime lock or waits for unrelated future asynchronous arrivals. This is a deterministic single-process queue experiment mechanism, not a production safety, real-time, or complete arrival-coalescing claim.
- Result freshness is optional and implements only the same-domain `RESULT` subset of CP-02. Enabling `--result-freshness-limit-ns` also requires `--source-sample-period-ns`; workers first cross a clock-free readiness barrier, then policy, forecast, index and source state must finish inside a fixed 10 ms setup guard. Workers remain paused through the absolute wait to that boundary, so initial idle telemetry cannot begin before the common producer timeline; release must still complete before the first scheduled job or the run fails closed. At each due tick one observed `CLOCK_MONOTONIC` generation timestamp is shared across all task sources and retained in `source_samples.csv`; missed ticks are logged as `MISSED` and never backfilled with fabricated samples. Finalization fails closed unless every consumed source tuple is the latest generated event at its actual release and the event/tick stream and observation order are conserved. Source timestamps are never copied from scheduled or actual release. The global limit applies to every configured task, so the selected synthetic 5 ms study limit is `--result-freshness-limit-ns 5000000`, not a vehicle requirement. `--configured-clock-offset-uncertainty-ns` is an input assumption, not an observed clock measurement. A known result-age denominator requires that value and `--freshness-uncertainty-limit-ns`; absent or excessive configured uncertainty yields `UNKNOWN` and `DROPPED_RESULT_CLOCK_UNKNOWN`. Cross-domain inputs are `UNKNOWN`; verified cross-domain conversion and canonical standalone `freshness_checks.csv` linkage are not implemented. Age equal to the limit is valid, greater age maps to `EXPIRED_RESULT_FRESHNESS_LIMIT`, and unconfigured invocations retain deadline-only behavior.
- `fixed-guard`, `release-edf` and `cost-slack` are CPU-only, one-worker, nonpreemptive policies over the same real worker/service path. All require `same-release-batch`, a positive finite lookahead and maximum defer, and explicit release-jitter and guard values; each interval is capped at one hour. `fixed-guard` additionally requires `lookahead_ns >= guard_ns`, so its pre-release guard cannot extend outside its declared horizon. It is the cost-independent control: ordinary EDF outside `[forecast release - guard, forecast release + jitter)` and bounded idle inside that fixed window, without requiring or consulting cost estimates. `release-edf` idles when starting EDF work would consume a forecast job's estimated latest-start slack. `cost-slack` first considers a ready job whose guarded estimate fits before that boundary; otherwise it uses the same bounded idle/fallback. A running handler is never preempted. Forecast identity and release/deadline must match at dispatch; cost must also match for the cost-aware policies. Unsupported multi-worker configurations are rejected.
- Cost estimates are external configuration, not measured WCET, and are unused by `fixed-guard`. The guard, jitter allowance, finite horizon and maximum defer are recorded in `config.json` and its hashed manifest; `individual_feasibility_guarantee` is false. Estimation error, arrivals beyond the horizon, OS delay and other interference can still cause misses, so no release-aware mode provides a per-job feasibility or hard-real-time guarantee. FIFO, static priority, EDF, fixed guard, per-job admission, exact-release batch admission and their accounting remain separate selectable baselines.
- Schema version 2 records the exact task graph, seed rule, worker/queue/policy/trace capacity, inherited affinity, and the shared `clock_gettime(CLOCK_MONOTONIC)` wall-clock API plus `CLOCK_THREAD_CPUTIME_ID` worker clock. Raw job rows retain the canonical terminal timestamp independently of the optional trace terminal. Dequeue is sampled after selected queue removal; TTL is then evaluated against that post-decision sample; worker start is sampled after the TTL check immediately before handler entry. Wall and thread-CPU interval endpoints are paired at handler entry and immediately after handler return, before freshness and terminal bookkeeping. A job expiring during scheduler selection is therefore `EXPIRED_BEFORE_WORK` and never enters its handler.
- Freshness-enabled rows record source/check timestamps and domains, the 5 ms or other configured synthetic limit, configured uncertainty inputs, nullable age, `VALID`/`STALE`/`UNKNOWN`, and a typed unknown reason. `source_samples.csv` separately records scheduled producer ticks, observed generation timestamps, lateness and missed events through the final release horizon; a late wake cannot emit a tick beyond that horizon. Summaries and manifests keep valid, stale, and unknown counts separate. The violation-rate denominator is only valid plus stale; unknown is excluded and retained explicitly, and the rate is undefined when no known outcomes exist. Known coverage is reported over offered jobs, so pre-work terminal outcomes remain visible as `NOT_EVALUATED` rather than being silently zero-filled. `valid_result_delivery_throughput_per_second` counts only delivered fresh results (`COMPLETED_ON_TIME` plus `LATE`) over the timeline-anchor-to-successful-`wait_idle` window; stop, snapshots, final validation, and serialization are excluded.
- `decisions.csv` keeps three disjoint event classes. `SELECTED` and policy `WAIT` are retained `next_dispatch` outcomes; `WAIT` means candidates existed but policy requested a bounded defer, with requested wake, actual resume, duration and reason. `NO_READY_IDLE` means the worker entered the condition-variable wait with an empty queue, never a policy defer. Its start is sampled while holding the runtime mutex immediately before `wait` atomically unlocks, and resume is sampled immediately after `wait` reacquires that mutex; duration therefore includes wake and lock reacquisition but excludes scheduler decisions and handler execution. Admission, stop and clock-unavailable wakes are explicit. Policy-event and no-ready-idle counts, durations, clock failures and bounded-capacity losses are aggregated separately in the manifest; no-ready fields are JSON `null` when tracing is off. The runtime does not fabricate a resume, stage, or terminal timestamp after clock failure. These samples are observations, not a clock-accuracy, WCET, feasibility, or hard-real-time guarantee.
- Synchronous handler return remains both work completion and result delivery in this in-process prototype. The rows and manifest state that no independent result-delivery event exists; they do not invent a delivery delay. Source commit and whole-repository dirty state are observed during CMake configure for contributing build-configuration changes and at the dependency-driven build edge for contributing source changes; they describe that binary, not the repository at run time. An unavailable Git commit or dirty-state observation is emitted as JSON `null`, and a later edit made without rebuilding is intentionally not attributed to the existing binary. Power mode, thermal summary, and clock uncertainty remain `UNKNOWN` unless a later platform-specific collector can observe them safely. CSV job rows still go to stdout by default; `--csv-output PATH` mirrors them to the chosen file while summaries remain on stderr. The bundle retains and separately hashes `result.csv`, `decisions.csv`, and `source_samples.csv`.
- `runtime_contention_gpu.cu`, `runtime_contention_pilot.py`, `runtime_contention_contract.py` and `runtime_contention_analysis.py` form an opt-in AGX experiment harness outside the runtime scheduler. The pilot serializes CPU-only, no-kernel CUDA host control, compute-heavy CUDA and memory-access CUDA conditions while reusing one EDF same-release CPU graph. Analysis requires exact CPU/GPU identities, statuses and emitted configuration, reports achieved host release cadence/lateness, labels submit-to-slot-sync intersections as host bookkeeping, leaves device execution overlap UNPROVEN, and marks unaligned `tegrastats` condition comparison unavailable. This is synthetic characterization infrastructure, not TensorRT inference, an adaptive controller or a production runtime path.

## Deliverables
Service API/interface doc, C++ framework/runtime code, deterministic test scripts, baseline/proposed measurements, ablation analysis, CI/CT result records, regression report, demo, P2-specific portfolio.
Implemented prototype paths are `include/sdv/`, `src/`, `tests/` and `tools/`; resource-manager integration, middleware adapters and AI admission are future work.

## Operator-controlled cooperative study mode

`tools/operator_study.py` is a separate opt-in executor. Invoke it only with
`--mode operator-controlled` and an operator-authored immutable JSON manifest.
The manifest supplies the exact allowlisted environment, argv order, run IDs,
binary digest, CPU affinity, timeout and empty bundle paths. Every argv must
contain the exact `--bundle-output PATH` declared for that row, and each path
must be a unique direct child of the private output root. The executor runs
serially with no shell, retries, or OS-setting changes; it uses the persistent
digest-keyed `fcntl.flock` lease shared by the strict launcher and never
unlinks an existing lease file. It freezes and rechecks the manifest and
binary before every launch.

The manifest must declare at least five pairs in an alternating, fixed policy
order. Pair members must use the same actual runtime arguments except for the
run ID, policy and bundle path, and their declared controls must match those
arguments and the executor settings. The separately hashed preregistration JSON
must contain a matching `study_spec` with the ordered run IDs, policy order,
controls, six denominator definitions and normalized argument template. The
functional fixtures in `tests/operator_study_test.py` illustrate this schema;
their synthetic values are not recommended performance-study parameters.

Each row is journaled with a durable `STARTED` record before spawn and a
durable terminal record immediately after completion. The journal preserves
interrupted `STARTED` rows. A successful process must emit the runtime's
private `config.json`, `manifest.json`, `result.csv`, `decisions.csv`, and
`source_samples.csv` bundle artifacts plus the complete `key=value` summary on
stderr. The executor derives latency samples from `result.csv`
`actual_response_ns`, valid completion from `completed_on_time_count +
late_count`, drops from `dropped_count`, and keeps freshness valid/stale/unknown
counts separate. Freshness violation rate uses only the valid-plus-stale
denominator; unknown and not-evaluated outcomes are not silently converted to
zero. Missing artifacts, incomplete summaries, invalid counts, or zero
offered-work denominators become `metrics_unavailable`, never fabricated
zeroes; process CPU is captured from child `rusage` and elapsed time. Inputs
are sanitized synthetic data only. Raw stdout/stderr and bundles are not
automatically redacted and must never be published.

`decisions.csv` retains the stable `decisions.v1` 17-column dispatch schema.
PCAS-only loss telemetry is written separately to the current
`decisions.pcas.v2.csv` artifact and is declared with schema and checksum in
`manifest.json`. Historical `decisions.pcas.v1.csv` artifacts remain valid
25-column persisted evidence; consumers must select the declared versioned
artifact rather than infer PCAS columns from the legacy file.

The executor also checks bundle invocation and configuration, artifact hashes,
unique result identities and terminal-count conservation. A small actual
runtime exercise has verified the execution path, but is functional QA rather
than a policy performance comparison. Availability of an isolated local
testbed must be established separately before a research experiment.

This mode takes the digest-keyed cooperative lock but does not perform the
strict same-UID scan and does not claim foreign-UID exclusion, CPU/GPU
isolation, reservation, security, causality, or performance equivalence. Its
evidence is not pooled with strict-mode evidence. A first launch/error stops
the sequence and records later runs as `unattempted`.

## Performance-first target
Primary candidate: critical service P99 completion latency and deadline miss rate at fixed offered workload, with output equivalence and AI throughput guardrail. Strong comparisons include static priority and EDF, not just FIFO. Secondary: jitter, gateway processing delay, equivalent-coverage regression test duration and recovery time. Profile scheduling, queuing, execution and resource contention separately before choosing optimization. Target ranges and evidence rules: [performance plan](../docs/performance-plan.md). Record actual issues and failed approaches in [troubleshooting](../troubleshooting/README.md).

## AGX-first execution scope (ADR-0002)
- AGX Linux is the primary P2 performance device. First use local services, virtual ECUs, synthetic control, health and optional TensorRT AI load on the same machine to profile CPU/GPU contention, queueing, scheduling and timing.
- Baseline FIFO, priority and EDF vs proposed runtime on **the same AGX configuration**; record nvpmodel/power, clocks, thermal state, build and middleware versions, task losses and AI throughput guardrail.
- AGX-local service/process crashes can test lifecycle/recovery logic but cannot prove independent ECU failover during AGX power or kernel failure. Physical Nano+MCU is a later optional network/fallback study.

## v0.2 research candidate
See [RESEARCH-DESIGN.md](RESEARCH-DESIGN.md): measured interference and slack-aware admission control for AI jobs, with bounded in-flight inference and age-aware goodput. Compare tuned fixed AI rates and simple feedback, not just FIFO, at equal control requirements. No assumption of arbitrary CUDA kernel preemption or certified real-time behavior. Explicitly separate software queue policy from OS scheduling.
