# CP-02 / R-01 — Workload, signal and clock contract proposal

Status: **Owner-approved contract directions (2026-12-12 KST); R-01 prototype is under PR #3 review and calibration remains pending.**
Task: CP-02, refined by R-01. The owner approved the structural contract and initial periods/deadlines below. Numeric synthetic signal ranges, payload/capacity values, burst parameters and measured timing tolerances remain labeled as configurable experiment inputs, not OEM facts or benchmark results.

## 1. Purpose and scope

Define one deterministic synthetic workload and message contract that can be replayed unchanged through modeled topologies and the AGX-hosted service/runtime baselines. Define a local timestamp model and an empirical uncertainty plan before timing results are compared. P1 placement costs and P2 execution scheduling may consume this common contract, but remain separate experiments and claims.

The owner approved using this contract direction for the prototype. Payload sizes, calibrated execution costs, virtual ECU capacities, queue capacities, phase durations and acceptable timing uncertainty remain configurable experiment variables; do not present their initial values as measured or production requirements. The synthetic workload is not an OEM requirement, production signal set, ASIL assignment, real actuator command, or physical CAN validation.

Related requirements: SYS-01 through SYS-07, SW-02 through SW-05, SAF-01 through SAF-04 and VAL-01 through VAL-03 in `docs/requirements.md`; T01/T03/T04/T07/T08/T10 in `docs/validation-plan.md`; EXP-C0/EXP-C1 and R-01/R-02 in `docs/experiment-matrix.md` and `BACKLOG.md`.

## 2. Contract objects

Keep scenario configuration, source samples, scheduled work and observed execution events distinct. The exact serialization format is open; the following is a language-neutral field contract.

### 2.1 Scenario configuration

| Field | Proposed type and meaning | Constraints / unresolved detail |
|---|---|---|
| `schema_version` | Nonempty version string (`major.minor` proposed) | Required; incompatibility is explicit, never silently defaulted |
| `scenario_id` | Stable nonempty string naming the workload profile | Must not encode a machine hostname or private device identifier |
| `seed` | Unsigned 64-bit integer for the run's deterministic workload seed | Required in each run manifest; each partition/run records its actual seed |
| `rng_algorithm` | Versioned identifier; AI-selected initial engine `std::mt19937_64` plus adapter `bounded-range-v1` | Record engine/adapter version; validate replay on supported build/toolchain |
| `partition` | Enum: `calibration`, `train`, `validation`, `holdout` | Holdout seeds/profiles are generated independently and not used to tune parameters |
| `freshness_uncertainty_limit_ns` | Optional nonnegative maximum clock-comparison uncertainty for freshness decisions | If unset or exceeded, affected clock-dependent freshness outcome is `UNKNOWN`, never implicitly valid |
| `phases[]` | Ordered array of `{phase_id, scenario_phase_offset_ns, duration_ns}`; IDs are strings, times unsigned 64-bit integers | Offset is from run origin; scenario-phase offsets are supported and hashed in config |
| `tasks[]` | Array of task records with stable string ID, positive `period_ns`, `relative_deadline_ns`, `task_phase_offset_ns`, payload/work profile, queue policy and testbench class label | Require `0 < D <= T`; initial approved tasks use `D=T`, later fixtures may use `D<T` |
| `run_id` | Nonempty identifier unique to the run | Required in every job identity and run manifest |
| `payload_bytes` | Explicit unsigned payload size/config variable | Synthetic experiment input, not an OEM/network frame limit |
| `virtual_capacity` | Explicit capacity with unit and provenance (e.g. work units/s or bytes/s) | Synthetic topology parameter; not inferred from a physical ECU |
| `signals[]` | Array of signal-catalogue references and typed synthetic value definitions | Stable signal ID, source, value type, SI unit, configurable synthetic range, optional frame and validity rules |
| `topology_ref` | Nonempty version/hash string for logical topology input | P1 uses the same workload semantics across topology variants |

Scenario changes that alter offered releases, signal values, payloads, deadlines, expiry, or terminal accounting create a new config identity and hash. Never change workload semantics only for a proposed variant.

### 2.2 Periodic task workload — owner-approved initial configuration

The owner approved these six existing periods as the initial workload. `D=T` is the initial deadline setting. The contract supports smaller deadlines (`0<D<T`) and per-task phase offsets so future experiments can vary them without changing field semantics. These are bench workload settings, not vehicle requirements or measured limits.

| Task (synthetic ID) | Period | Initial relative deadline | Initial phase offset | Bench label only |
|---|---:|---:|---:|---|
| Simulated control | 10 ms | 10 ms | 0 ms | High |
| Health | 20 ms | 20 ms | 0 ms | High |
| Synthetic AI/ADAS | 33 ms | 33 ms | 0 ms | Medium |
| Body | 50 ms | 50 ms | 0 ms | Medium |
| Telemetry | 100 ms | 100 ms | 0 ms | Low |
| Logging | 500 ms | 500 ms | 0 ms | Low |

`period_ns`, `relative_deadline_ns` and `task_phase_offset_ns` are canonical nanosecond fields. Releases are derived from the run-local absolute origin plus task phase offset and integer period index, rather than repeatedly adding period to the previous observed wake-up. The workload generator reports scheduled and actual release times/lateness and never silently skips a delayed release. Work cost is selected by `work_profile_id` and scenario, not inferred from payload bytes. CPU/GPU costs are calibrated on AGX after the baseline; payload and virtual ECU capacity remain explicit synthetic experiment variables.

Criticality labels above are for testbench stratification only; they do not imply ASIL, functional-safety classification, or guaranteed scheduling behavior.

### 2.3 Signal sample envelope

| Field | Proposed type / meaning | Rule |
|---|---|---|
| `schema_version` | Contract version | Consumer rejects unsupported major version and records reason |
| `signal_id` | Stable ID from the versioned catalogue | Determines value type and unit; no production identifiers |
| `source_id` | Stable synthetic producer ID | Unique within a run; not a host name, MAC, serial or private identifier |
| `run_id` | Unique run identifier | Part of every `job_id`; prevents cross-run sequence collisions |
| `sequence` | Unsigned 64-bit sequence per `(run_id, source_id, signal_id)` | Duplicate, regression and gap are observable; wrap policy must be specified before implementation |
| `source_timestamp_ns` | Unsigned 64-bit source event/capture time in declared run clock domain | Never overwritten by receiver time |
| `source_clock_domain_id` | Nonempty clock-domain identifier for `source_timestamp_ns` | Required; source and receiver/check domains are separate fields |
| `validity` | Proposed enum `VALID` / `INVALID` | Invalid values carry a reason; stale is a receiver decision, not a sender validity value |
| `validation_reason` | Optional `SignalValidationReason` | Required when `validity=INVALID`, absent when `VALID`; values: `UNSUPPORTED_VERSION`, `INVALID_TYPE`, `INVALID_UNIT`, `INVALID_VALUE`, `OUT_OF_RANGE`, `DUPLICATE_SEQUENCE`, `SEQUENCE_REGRESSION` |
| `value` | Typed scalar or versioned structured payload | Type, range and nullability come from the catalogue |
| `unit` | Canonical unit from the catalogue | Required in schema; run payload may omit repetition only if the catalogue hash is attached |

At ingress, separately record `receive_timestamp_ns` and `receive_clock_domain_id`. Input freshness is source-event age at the pre-dispatch input-validation gate and uses `input_freshness_limit_ns`; result freshness is source-event age at result validation and uses `result_freshness_limit_ns`. TTL is the request validity window from release; deadline bounds valid result delivery. These are independent checks.

Use `source_clock_domain_id` for the signal's `source_timestamp_ns` and `check_clock_domain_id` for the freshness-check timestamp; ingress `receive_timestamp_ns` uses the receiving process's check domain. The canonical freshness reason enum for `UNKNOWN` is `CLOCK_DOMAIN_INCOMPARABLE`, `CLOCK_COMPARISON_UNKNOWN`, `SOURCE_TIME_AFTER_CHECK`, `SOURCE_TIMESTAMP_CONVERSION_OVERFLOW` or `CLOCK_UNCERTAINTY_INSUFFICIENT`. The offset uncertainty is an unsigned nonnegative nanosecond quantity when present; an absent uncertainty/limit is serialized as an empty CSV field and maps to `UNKNOWN`, never to zero.

For `SAME_DOMAIN`, `clock_offset_ns` is zero. For `VERIFIED_COMPARABLE` domains, record signed `clock_offset_ns` mapping source time into the check domain and compute age from `check_timestamp_ns - (source_timestamp_ns + clock_offset_ns)` with checked arithmetic; use this normalized source time in the freshness calculation without overwriting the recorded source timestamp. If the offset is unavailable, comparison status is `UNKNOWN` or `INCOMPARABLE`, not `VERIFIED_COMPARABLE`.

Every evaluated freshness check emits one `freshness_checks.csv` record keyed by `(run_id, task_id, sequence, check_id)` and source sample reference `(run_id, source_id, signal_id, sequence)`. Record `check_kind` (`INPUT` or `RESULT`), `source_timestamp_ns`, `check_timestamp_ns`, separate `source_clock_domain_id` and `check_clock_domain_id`, `clock_comparison_status` (`SAME_DOMAIN`, `VERIFIED_COMPARABLE`, `INCOMPARABLE`, `UNKNOWN`), nullable `clock_offset_uncertainty_ns`, nullable `freshness_uncertainty_limit_ns`, `freshness_limit_ns`, nullable `age_ns`, `check_outcome` (`VALID`, `STALE`, `UNKNOWN`), and nullable `freshness_reason`. In the CSV serialization, null values are represented by an empty field; `clock_offset_uncertainty_ns` is unsigned when present. Select exactly one reason for `UNKNOWN` in this order: `INCOMPARABLE` → `CLOCK_DOMAIN_INCOMPARABLE`; `UNKNOWN` comparison status → `CLOCK_COMPARISON_UNKNOWN`; `source_timestamp_ns > check_timestamp_ns` in a comparable domain → `SOURCE_TIME_AFTER_CHECK`; otherwise unset/unknown/excessive clock uncertainty or unset limit → `CLOCK_UNCERTAINTY_INSUFFICIENT`. For these cases, `age_ns` is empty and outcome is `UNKNOWN`. Only when domains are same/verified comparable, uncertainty is known and <= the configured limit, and `source_timestamp_ns <= check_timestamp_ns`, compute `age_ns = check_timestamp_ns - source_timestamp_ns`; age equal to the freshness limit is valid and greater age is stale. For a valid result, `check_timestamp_ns` equals `result_delivery_ns`; for a stale/unknown result the check timestamp exists but no result delivery is recorded. Input-validation failures carry the distinct signal `validation_reason` above; freshness decisions use the separate `freshness_reason` and stage-specific terminal mapping.

The direct age subtraction above applies to `SAME_DOMAIN`. For `VERIFIED_COMPARABLE`, `freshness_checks.csv` also records signed `clock_offset_ns`; use checked conversion `normalized_source_timestamp_ns = source_timestamp_ns + clock_offset_ns` before subtracting. The offset is zero for `SAME_DOMAIN`; it is required and versioned for `VERIFIED_COMPARABLE`, with its nonnegative uncertainty recorded separately. In all `VERIFIED_COMPARABLE` future-time checks and age equations, substitute `normalized_source_timestamp_ns` for the raw `source_timestamp_ns`; never compare unconverted timestamps across domains. If checked normalization overflows/underflows, outcome is `UNKNOWN` with `freshness_reason=SOURCE_TIMESTAMP_CONVERSION_OVERFLOW`; this is evaluated before normalized-source-after-check and uncertainty-limit reasons.

This normalization rule also governs the `SOURCE_TIME_AFTER_CHECK` reason precedence above: for `VERIFIED_COMPARABLE`, compare `normalized_source_timestamp_ns` to `check_timestamp_ns`; compare raw `source_timestamp_ns` only for `SAME_DOMAIN`. Apply the uncertainty reason only after a successful conversion and future-time check.

A `RESULT/VALID` freshness-check row means freshness passed, not that the result was delivered. `DROPPED/RESULT_QUEUE_FULL` may follow such a row; it has no `result_delivery_ns`, while the freshness-check record remains `VALID`. The statement above equating `check_timestamp_ns` with `result_delivery_ns` applies only when a result is actually delivered.

The catalogue uses explicit SI units and data types. The ranges below are **AI-proposed synthetic fixture bounds**, editable per hashed scenario, not owner-approved vehicle limits:

| Signal ID | Type | SI unit | Synthetic fixture range | Coordinate frame | Meaning |
|---|---|---|---|---|---|
| `vehicle.speed` | float64 | m/s | [0, 70] | none | Synthetic longitudinal vehicle speed |
| `vehicle.position` | vector3<float64> | m | x/y [-1000, 1000], z [-100, 100] | local right-handed ENU; origin defined per run | Synthetic local plant position |
| `vehicle.component_temperature` | float64 | K | [250, 400] | none | Synthetic component temperature |
| `body.state` | enum `OFF`, `ACTIVE`, `FAULT` | 1 (dimensionless) | closed enum | none | Synthetic body subsystem state |
| `actuator.request.synthetic` | float64 | 1 (dimensionless) | [-1, 1] | none | Normalized request consumed only by the simulated plant |
| `system.health` | enum `OK`, `DEGRADED`, `FAILED` | 1 (dimensionless) | closed enum | none | Synthetic health state |

The versioned Signal Catalogue defines ID, type, unit, range, frame and meaning. A value outside its configured range is invalid and records a reason. The actuator-shaped signal is never connected to hardware.

### 2.4 Scheduled job and event accounting

Each offered release identity is the tuple `(run_id, task_id, sequence)`; `run_id` scopes the sequence so the same task/sequence in two runs is not the same job. Record `release_ns`, `relative_deadline_ns`, absolute `deadline_ns = release_ns + relative_deadline_ns`, `task_phase_offset_ns`, optional positive `ttl_ns` and derived `ttl_expiry_ns = release_ns + ttl_ns` (checked for overflow), applicable input/result freshness limits, selected work profile, payload size and scenario/config hashes. `release_ns` belongs to the generator; it is not the time a worker happens to enqueue or start the job.

Record event stages separately when enabled: release, enqueue, dispatch, start, work completion, valid result delivery and terminal decision. Missing stages are absent/explicitly marked, never encoded as timestamp zero. `work_completion_ns` records when processing finished; `result_delivery_ns` records the first valid, fresh result made available to its consumer; later duplicate outputs for the same job are ignored for terminal classification and metrics. `terminal_ns` records when the unique terminal outcome was decided. For a delivered result, work completion and result delivery are both required and satisfy `release_ns <= work_completion_ns <= result_delivery_ns`. `terminal_ns` is required for every outcome and is not earlier than release or any recorded work-completion/result-delivery timestamp. `COMPLETED_ON_TIME` requires the first valid result delivery with `result_delivery_ns <= deadline_ns`; `LATE` requires the first valid result delivery with `result_delivery_ns > deadline_ns`. `DROPPED` and `EXPIRED` have no valid result delivery, but may retain `work_completion_ns` if processing finished. `UNFINISHED_AFTER_DRAIN` has no work-completion or result-delivery timestamp. An independent validator checks ordering and status consistency. Each event row carries the job tuple `(run_id, task_id, sequence)`, `clock_domain_id`, freshness-check record references and, for `DROPPED/INVALID_INPUT`, a `validation_reason`; cross-domain subtraction is forbidden unless comparability and uncertainty are established. Keep tracing optional and bounded, and count dropped trace records so instrumentation loss cannot masquerade as workload loss.

In the `events.csv` serialization, `freshness_check_ids_json` is a JSON array of `check_id` strings; all and only check records for the same job tuple must be referenced exactly once. `input_validation_reason` is an event-level field, distinct from a signal sample's `validation_reason`; `freshness_reason` belongs to a `freshness_checks.csv` record.

Terminal statuses are `COMPLETED_ON_TIME`, `LATE`, `DROPPED`, `EXPIRED`, and `UNFINISHED_AFTER_DRAIN`. `COMPLETED_ON_TIME` and `LATE` have no `terminal_reason`; each of the other three statuses requires one. `DROPPED` uses `QUEUE_FULL`, `SUPERSEDED`, `INVALID_INPUT`, `POLICY_DROP`, `RESULT_QUEUE_FULL` or `RESULT_CLOCK_UNKNOWN`; the runtime prototype additionally proposes `HANDLER_FAILED` for synchronous service exceptions, but that extension is not owner-approved. `EXPIRED` uses `TTL_EXPIRED_BEFORE_WORK`, `TTL_EXPIRED_AFTER_WORK`, `INPUT_FRESHNESS_LIMIT` or `RESULT_FRESHNESS_LIMIT`; `UNFINISHED_AFTER_DRAIN` uses `DRAIN_TIMEOUT`. Event-level `input_validation_reason` uses `MISSING_INPUT`, `UNSUPPORTED_VERSION`, `INVALID_TYPE`, `INVALID_UNIT`, `INVALID_VALUE`, `OUT_OF_RANGE`, `DUPLICATE_SEQUENCE` or `SEQUENCE_REGRESSION`.

The runtime prototype proposes `DROPPED/HANDLER_FAILED` for a synchronous service handler that throws before producing a valid result. This is an implementation extension, not an owner-approved contract decision. It carries no `work_completion_ns` or `result_delivery_ns`; review it before freezing the reason catalogue.

The validator enforces this reason/timestamp matrix (every status also requires `terminal_ns >= release_ns`; any recorded work-completion/result-delivery timestamp must be no later than `terminal_ns`):

| Status / reason | `work_completion_ns` | `result_delivery_ns` |
|---|---|---|
| `COMPLETED_ON_TIME` / `LATE` | required | required; first valid delivery |
| `DROPPED/QUEUE_FULL`, `SUPERSEDED`, `INVALID_INPUT`, `POLICY_DROP`, `HANDLER_FAILED` (proposed runtime extension) | absent (pre-work or handler failed before success) | absent |
| `DROPPED/RESULT_QUEUE_FULL` | required | absent |
| `DROPPED/RESULT_CLOCK_UNKNOWN` | required | absent |
| `EXPIRED/TTL_EXPIRED_BEFORE_WORK`, `INPUT_FRESHNESS_LIMIT` | absent (pre-work) | absent |
| `EXPIRED/TTL_EXPIRED_AFTER_WORK`, `RESULT_FRESHNESS_LIMIT` | required | absent |
| `UNFINISHED_AFTER_DRAIN/DRAIN_TIMEOUT` | absent | absent |

`DROPPED/INVALID_INPUT` requires `input_validation_reason` with the corresponding signal-validation subreason. Input freshness `UNKNOWN` maps to `DROPPED/POLICY_DROP`, has no `input_validation_reason`, and requires its `INPUT/UNKNOWN` freshness-check record; its `freshness_reason` carries the specific cause. Other policy drops have no input-validation or freshness reason. Result freshness `UNKNOWN` maps to `DROPPED/RESULT_CLOCK_UNKNOWN`, requires work completion and its `RESULT/UNKNOWN` freshness-check record, and uses `freshness_reason` for the specific cause. `INPUT_FRESHNESS_LIMIT` and `RESULT_FRESHNESS_LIMIT` require matching `STALE` freshness-check records. `DROPPED/RESULT_QUEUE_FULL` requires a `RESULT/VALID` freshness check but has no result delivery. `TTL_EXPIRED_BEFORE_WORK` and `TTL_EXPIRED_AFTER_WORK` require the TTL value/expiry timestamp and terminal time at or after expiry. `TTL_EXPIRED_BEFORE_WORK` is assigned at the pre-dispatch gate; while work is in flight, TTL does not cancel the work. At completion it is `TTL_EXPIRED_AFTER_WORK`, and if the work remains unfinished at drain it is `UNFINISHED_AFTER_DRAIN/DRAIN_TIMEOUT`.

Freshness records reference their source sample and job through `source_ref` and the event row's `freshness_check_ids_json` (a JSON array of `check_id` strings). Every referenced check must match the same `(run_id, task_id, sequence)`; every check belongs to exactly one job event, and that event lists all and only its checks. Unknown outcomes map to exactly one terminal outcome using the rules above.

Across event stages, any present timestamps satisfy `release_ns <= enqueue_ns <= dispatch_ns <= start_ns <= work_completion_ns <= result_delivery_ns <= terminal_ns`, omitting stages that did not occur or were not instrumented. `COMPLETED_ON_TIME`/`LATE` require dispatch, start, work-completion and result-delivery timestamps; pre-work drop/expiry reasons forbid dispatch, start, work completion and result delivery; result-queue/clock drops and after-work expiry require dispatch, start and work completion but forbid result delivery; `UNFINISHED_AFTER_DRAIN` forbids work-completion and result-delivery but may retain dispatch/start timestamps. All outcomes require terminal_ns.

For simultaneous checks, evaluate input validity/schema first, then TTL, then input freshness, then queue admission; if replacement succeeds, admit the newest request and mark the replaced request `DROPPED/SUPERSEDED`, otherwise mark the incoming request `DROPPED/QUEUE_FULL`. After work completion, evaluate TTL, result freshness, result-queue capacity, then valid delivery/deadline classification. At one decision timestamp, the first failing check in that order determines the reason/status. This ensures timestamp/status/reason combinations are deterministic and distinguishes completed-but-undelivered work. Invalid combinations are rejected by an independent validator. Every release reaches exactly one terminal outcome:

TTL expiry does not cancel already-dispatched/in-flight work. Check TTL before dispatch and again when work completes: completed work whose TTL has expired is `EXPIRED/TTL_EXPIRED_AFTER_WORK`; work still incomplete at the declared drain point is `UNFINISHED_AFTER_DRAIN/DRAIN_TIMEOUT`. Do not emit a second terminal status if a later completion event appears after the run has been finalized.

`released = completed_on_time + late + dropped + expired + unfinished_after_drain`

The five terminal categories are mutually exclusive and their counts conserve all releases. Define one service deadline miss per released job as: no valid result was delivered by its absolute deadline. The first valid result delivery is canonical for that job; subsequent outputs cannot change its terminal status or metrics. Compute `deadline_miss_count = count(unique released job IDs with no valid result_delivery_ns <= deadline_ns)` and `deadline_miss_rate = deadline_miss_count / released_count`; when `released_count == 0`, report the rate as undefined, not zero. A job with a valid on-time result delivery is not a miss; each other job contributes at most one miss even though the separate miss count overlaps its one terminal category. Never add terminal counts to the miss count. A `COMPLETED_ON_TIME` job is not a miss; `LATE`, `DROPPED`, `EXPIRED` and `UNFINISHED_AFTER_DRAIN` each are a miss because none has a valid on-time delivery. Freshness is source-event age at the applicable input/result check; TTL is request validity from release; deadline bounds valid result delivery. Report terminal counts and deadline misses as separate dimensions. Report work-completion and result-delivery latency percentiles with their sample counts; P99 is conditional and never hides terminal losses. Drain duration and unfinished classification are in each run manifest.

Queues are bounded with capacity recorded per queue/task class. TTL is valid on `[release_ns, ttl_expiry_ns)`; input/result freshness age exactly at its limit is still valid (`age <= limit`), while greater age expires. Queue overflow produces `DROPPED/QUEUE_FULL`; request TTL crossing before work produces `EXPIRED/TTL_EXPIRED_BEFORE_WORK`, and TTL crossing after work produces `EXPIRED/TTL_EXPIRED_AFTER_WORK`; stale input/result use `INPUT_FRESHNESS_LIMIT`/`RESULT_FRESHNESS_LIMIT`. The AI newest-valid-first policy applies only to queued, not-yet-dispatched requests in the same stream: the replaced request receives `DROPPED/SUPERSEDED`; already-running inference is not canceled. Apply the same policy and queue semantics to all comparison baselines. Report AI Goodput (unique valid outputs delivered within result freshness limit per second) and output-age distributions alongside deadline-miss count/rate and terminal counts.

## 3. Scenario and replay proposal

Implement these initial profiles first: `Steady`, `PerceptionBurst`, and `LoggingBurst`. Add `ParkingLike`, `ServiceFailure`, and `Idle` only after the first three are reproducible. Perception/logging burst phase offsets, durations, payloads and offered rates are explicit configuration variables; no unmeasured multiplier is embedded in the algorithm.

- Each run records partition, `rng_algorithm=std::mt19937_64`, adapter version `bounded-range-v1`, and an explicit unsigned 64-bit seed. The engine/adapter is an AI-selected reproducibility default, not a separate owner choice. Calibration, Training, Validation and Holdout are separate sets; Holdout seeds/profiles are generated independently and never used for tuning. A changed method after Holdout inspection requires a fresh Holdout and disclosure.
- Same config, seed, topology inputs and release semantics must produce identical offered job identities, release indices and synthetic signal values. Any RNG-to-range mapping is versioned with the algorithm; do not rely on an unstated distribution implementation.
- Source generation and consumer admission are measured separately. The initial AI policy is newest-valid-first for queued, not-yet-dispatched inputs in the same stream; superseded requests are counted as Dropped. Already-running inference is not canceled. Use the identical queue and replacement policy in all comparison baselines.
- Report AI Goodput (unique valid inference results delivered within the configured result-freshness limit per second) and result age/freshness distributions as primary P2 metrics alongside latency and deadline misses.
- Logical endpoint/function counts (8/16/32/64) are not interchangeable with physical ECU count. AGX-hosted zones remain emulated; network costs across virtual zones are modeled/emulated, not physical bus measurements.
- Payload sizes, virtual ECU capacity, per-task CPU/GPU execution cost, offered-rate burst shape, phase duration, queue capacities, per-class Freshness/TTL and minimum useful AI Goodput remain explicit experiment parameters. CPU/GPU cost is calibrated on AGX before use; payload/capacity can be swept synthetically. Record each selected value, unit, source and config hash.

## 4. Local clock model and error plan

### 4.1 Approved comparison boundary

The first implementation and benchmark stage is one physical AGX Orin. Use `CLOCK_MONOTONIC` as the host clock for absolute release, phase offsets, event timestamps, deadlines, TTL and freshness-age calculations; timestamp storage and duration calculations use unsigned nanoseconds. Wall-clock UTC/KST is metadata for log ordering only and is never subtracted for latency. Each run records clock source (`CLOCK_MONOTONIC`), clock domain, reported resolution, suspend/reboot handling, power/thermal state and timestamp instrumentation mode. Cross-device timestamp comparison is not authorized by this single-host contract.

Periodic release time is absolute: `run_origin_ns + task_phase_offset_ns + sequence × period_ns`; deadline is `release_ns + relative_deadline_ns`. For same-domain timestamps `t_start` and `t_end`, calculate a duration as `t_end - t_start`. Store clock-domain identifiers with events and reject or mark unknown any subtraction across domains. A reboot or clock-domain change starts a new run. Processes on the same AGX must pass a cross-process comparability check before their timestamps are combined.

### 4.2 Empirical uncertainty plan (not a WCET guarantee)

Before interpreting fine-grained latency differences, R-02 should produce a clock/instrumentation calibration record. The minimum acceptable Timing Uncertainty is deliberately left unfrozen until this calibration. If suspend is detected during a run, mark that run invalid for deadline/response comparisons instead of inferring elapsed time; reboot or clock-domain change starts a new run. Record the observed suspend/reboot state and response in the run manifest:

1. Query and record reported clock resolution and the selected clock source for the exact OS/kernel/build.
2. Measure back-to-back timestamp-read deltas and the instrumentation path with tracing disabled/enabled, under idle and representative load. Preserve distributions, sample counts, quantization and lost-trace counts.
3. Run two local processes that exchange a sequence-numbered synchronization marker and compare timestamps only within the common host clock. Verify ordering and estimate observed cross-process disagreement; do not call the observed maximum a proven bound.
4. Estimate per-event timestamp uncertainty from clock quantization/resolution, timestamp-call overhead and event-hook placement. Report the measurement method, percentile and maximum observed separately; unknown terms remain unknown rather than zero.
5. For an interval spanning `Δt`, report endpoint uncertainty and any measured fractional clock-rate uncertainty `ε_rate` separately. A proposed conservative interval uncertainty is `U_interval = U_start + U_end + ε_rate × Δt`; any unknown term makes the combined uncertainty unknown. This is an empirical accounting model, not a deterministic worst-case guarantee.
6. Compare tracing-off and tracing-on with the identical seeded workload. Report observer overhead and lost events. If timing resolution/uncertainty is comparable to the claimed effect, that effect is not distinguishable under this setup and must not be claimed.

Deadline evaluation uses the observed timestamp semantics and strict declared deadline. Additionally report how many outcomes lie within the measured uncertainty neighborhood of the threshold; do not silently forgive those misses. Report max observed as max observed, never WCET. The acceptance threshold for usable timing precision is an owner decision to make after this calibration.

Cross-host or physical multi-node one-way latency is OUT OF SCOPE for this proposal. If introduced later, it requires separately verified synchronization method, offset/drift uncertainty and platform-specific baseline/proposed measurements. Otherwise report RTT or local segments only.

## 5. Acceptance tests before declaring CP-02 implementation complete

These are planned contract tests, not tests already run:

| Test | Invariant | Expected evidence |
|---|---|---|
| CP02-C0 deterministic generation | Same versioned config and seed produce same releases, sequence IDs and values | Two-run fixture diff, generator/RNG version and hashes |
| CP02-C1 release/deadline semantics | Absolute releases derive from origin and integer period index; deadline derives from release plus relative deadline | Boundary tests for first, delayed and phase-transition releases |
| CP02-C2 terminal accounting | Every release receives exactly one terminal outcome; reason-specific timestamp presence/absence is validated; deadline miss is computed once per job from valid result delivery by deadline and remains separate from conserved status counts | Conservation check; every status/reason row; repeated on-time-then-late delivery; completed-then-result-queue-dropped/expired fixtures; in-flight TTL expiry yields one Expired-on-completion or Unfinished-after-drain outcome; miss count never double-counts a job |
| CP02-C3 signal validation | Missing input, unsupported version, invalid type/unit/value/range, duplicate/regressing sequence and unknown clock comparability have distinct validation reasons | Positive and negative contract fixtures with reason codes; missing input yields `MISSING_INPUT` |
| CP02-C4 freshness and clock domain | Age is computed only for same or verified-comparable domains with a known offset and uncertainty within the run limit | Same-domain and converted-domain boundary cases; offset overflow/source-after-check; incomparable/unknown/uncertain-domain reason and UNKNOWN fixtures |
| CP02-C5 clock error calibration | Clock source/domain, resolution, read/trace overhead, suspend/reboot handling and loss are recorded; observed maxima are not called bounds | Calibration artifact and tracing-off/on comparison with run-manifest metadata |
| CP02-C6 workload equivalence | Topology/scheduler variants receive identical offered request semantics | Config/sequence hashes and oracle output comparison |
| CP02-C7 queue and AI policy | Bounded queue, deterministic check order, TTL/input freshness/result freshness expiry, typed drop reason, newest-first replacement and equal baseline semantics | TTL expiry before work and after work, TTL expiry during uncancellable work; input/result freshness; queue-full, result-queue-full, supersede, drain-timeout; exact-boundary and simultaneous-failure fixtures; Goodput/freshness counters |
| CP02-C8 safety timing split | Detect ≤30 ms, transition ≤20 ms after detection, total fallback ≤50 ms from last valid heartbeat | T08 trace reports all three timestamps/budgets plus measured clock uncertainty |

## 6. Owner-approved directions and remaining experimental variables

The owner approved these design directions on 2026-12-12. The approval does not convert AI-proposed synthetic signal ranges, per-run seeds, payload/capacity values, workload costs, burst parameters, freshness/TTL limits or measured timing uncertainty into production requirements or measured facts.

| Decision | Owner-approved direction | Remaining experimental/configuration values |
|---|---|---|
| CP02-D1 Periods/deadlines | Use the six listed periods with D=T initially; support 0<D<T and phase offsets | Per-run D/offset values remain scenario configuration; initial model requires 0<D≤T |
| CP02-D2 Signal catalogue | Use SI units and explicit data types; catalogue defines ranges, coordinate frames and meanings; no production IDs | Numeric fixture ranges in §2.3 are AI-proposed synthetic bounds, swept/changed by hashed scenario as needed |
| CP02-D3 Scenarios/partitions/RNG | First implement Steady, PerceptionBurst and LoggingBurst; partition Calibration/Training/Validation/Holdout; record algorithm/version and uint64 seed | `std::mt19937_64` with `bounded-range-v1` is an AI-selected deterministic implementation default; phase values and seeds are run inputs; later scenario profiles are extensions |
| CP02-D4 Workload costs/payloads | Calibrate CPU/GPU costs on AGX after baseline; payload and virtual ECU capacity are explicit synthetic experiment variables | Record units, chosen values, calibration provenance and config hashes; never infer execution cost from bytes |
| CP02-D5 Deadline/freshness/TTL/queues | Keep these separate; use bounded queues; account every Dropped/Expired/Unfinished job with the reason/timestamp matrix in §2.4; start AI with newest-valid-first and apply the same policy to comparators | Per-class TTL/freshness, queue capacity and overload values are scenario inputs |
| CP02-D6 Clock | Use `CLOCK_MONOTONIC`, absolute release times and ns; measure instrumentation overhead and Timing Uncertainty | Set acceptable uncertainty after calibration; no cross-device one-way timing claim |
| CP02-D7 Implementation location | Keep source inside this GitHub Car SDV E/E project, initially under `common-platform/` | No third-party dependency is currently proposed for R-01; document any dependency/version/license if introduced |

Approved synthetic bench timing split: detect loss within 30 ms from the last valid heartbeat; complete the fallback transition within 20 ms after detection; establish the synthetic safe state within 50 ms from the last valid heartbeat. These values apply only to the isolated experiment and are not OEM requirements, hard-real-time guarantees or an ISO 26262/ASIL claim. T08 records all three timestamps and clock uncertainty.

## 7. Change gate

Implement against the approved directions above, preserving unmeasured values as versioned experiment inputs with hashes/seeds. Do not label synthetic ranges/costs or timing targets as measured or production requirements. Tests cover release/deadline/phase semantics, run identity, work/result/terminal timestamp order, first-valid-delivery behavior under repeats, every reason/timestamp matrix row, deadline-miss uniqueness, signal validity, RNG reproducibility, AI policy equivalence and the safety timing split. Performance optimization remains gated on an AGX baseline and observed bottleneck evidence.
