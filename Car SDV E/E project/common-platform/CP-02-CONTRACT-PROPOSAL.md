# CP-02 / R-01 — Workload, signal and clock contract proposal

Status: **PROPOSED — owner review required; not frozen for implementation.**
Task: CP-02, refined by R-01. Evidence level: design proposal only; no code, integration run or timing measurement is represented here.

## 1. Purpose and scope

Define one deterministic synthetic workload and message contract that can be replayed unchanged through modeled topologies and the AGX-hosted service/runtime baselines. Define a local timestamp model and an empirical uncertainty plan before timing results are compared. P1 placement costs and P2 execution scheduling may consume this common contract, but remain separate experiments and claims.

This proposal does not select final payload sizes, calibrated execution costs, topology capacities, queue bounds, scenario durations, criticality requirements, safety behavior, transport, or an implementation language. Those require evidence and/or owner review. The synthetic workload is not an OEM requirement, production signal set, ASIL assignment, real actuator command, or physical CAN validation.

Related requirements: SYS-01 through SYS-04 and VAL-01/VAL-02 in `docs/requirements.md`; T01/T03/T04/T07/T10 in `docs/validation-plan.md`; EXP-C0/EXP-C1 and R-01/R-02 in `docs/experiment-matrix.md` and `BACKLOG.md`.

## 2. Contract objects

Keep scenario configuration, source samples, scheduled work and observed execution events distinct. The exact serialization format is open; the following is a language-neutral field contract.

### 2.1 Scenario configuration

| Field | Proposed type and meaning | Constraints / unresolved detail |
|---|---|---|
| `schema_version` | Nonempty version string (`major.minor` proposed) | Required; incompatibility is explicit, never silently defaulted |
| `scenario_id` | Stable nonempty string naming the workload profile | Must not encode a machine hostname or private device identifier |
| `seed` | Unsigned 64-bit integer for the run's deterministic workload seed | RNG algorithm/version still to select and test across supported builds |
| `partition` | Enum: `calibration`, `train`, `validation`, `holdout` | Holdout seeds/profiles are generated independently and not used to tune parameters |
| `phases[]` | Ordered array of `{phase_id, offset_ns, duration_ns}`; IDs are strings, times unsigned 64-bit integers | `offset_ns` is from run origin; durations and profile-specific rates remain to calibrate |
| `tasks[]` | Array of task records with stable string ID, positive `period_ns`, positive `relative_deadline_ns`, payload/work profile, queue policy and testbench class label | Exact payload, costs, ranges and whether deadline may exceed period require owner review |
| `signals[]` | Array of signal-catalogue references and typed synthetic value definitions | Stable signal ID, source, value type, unit and validity rules; exact catalogue and units require owner review |
| `topology_ref` | Nonempty version/hash string for logical topology input | P1 uses the same workload semantics across topology variants |

Scenario changes that alter offered releases, signal values, payloads, deadlines, expiry, or terminal accounting create a new config identity and hash. Never change workload semantics only for a proposed variant.

### 2.2 Periodic task workload — initial inherited proposal

The periods below are copied from `common-platform/README.md`; this proposal does not promote them to owner-approved or measured requirements. Matching the relative deadline to the period is a starting proposal only.

| Task (provisional ID) | Period proposal | Relative deadline proposal | Bench label only |
|---|---:|---:|---|
| Simulated control | 10 ms | 10 ms | High |
| Health | 20 ms | 20 ms | High |
| Synthetic AI/ADAS | 33 ms | 33 ms | Medium |
| Body | 50 ms | 50 ms | Medium |
| Telemetry | 100 ms | 100 ms | Low |
| Logging | 500 ms | 500 ms | Low |

`period_ns` and `relative_deadline_ns` are proposed canonical units for configuration. Releases are derived from a run-local origin and integer period index (`origin + k × period`), rather than repeatedly adding period to the previous observed wake-up. The workload generator must report actual release times and lateness; it must not silently skip delayed releases. Work cost is selected by a `work_profile_id` and scenario, not inferred from payload bytes. CPU/GPU costs and payload lengths remain unset until calibration and review.

Criticality labels above are for testbench stratification only; they do not imply ASIL, functional-safety classification, or guaranteed scheduling behavior.

### 2.3 Signal sample envelope

| Field | Proposed type / meaning | Rule |
|---|---|---|
| `schema_version` | Contract version | Consumer rejects unsupported major version and records reason |
| `signal_id` | Stable ID from the versioned catalogue | Determines value type and unit; no production identifiers |
| `source_id` | Stable synthetic producer ID | Unique within a run; not a host name, MAC, serial or private identifier |
| `sequence` | Unsigned 64-bit sequence per `(run, source, signal)` | Duplicate, regression and gap are observable; wrap policy must be specified before implementation |
| `source_timestamp_ns` | Unsigned 64-bit source event/capture time in declared run clock domain | Never overwritten by receiver time |
| `validity` | Proposed enum `VALID` / `INVALID` | Invalid values carry a reason; stale is a receiver decision, not a sender validity value |
| `value` | Typed scalar or versioned structured payload | Type, range and nullability come from the catalogue |
| `unit` | Canonical unit from the catalogue | Required in schema; run payload may omit repetition only if the catalogue hash is attached |

At ingress, separately record `receive_timestamp_ns` and `clock_domain_id`. A consumer may classify a sample as stale only when producer and consumer timestamps are known to be comparable and a reviewed maximum age exists. If clock comparability or uncertainty is insufficient, report age as unknown; do not fabricate zero age or silently accept/reject based on incomparable clocks. Version mismatch, invalid value, duplicate sequence and stale-age outcomes have distinct reason codes.

Initial signal concepts already proposed in `common-platform/README.md` are synthetic speed, position, temperature, body state, actuator-request-shaped synthetic state and health. Their data types, units, value ranges and freshness limits are unresolved owner decisions. No physical actuator is driven.

### 2.4 Scheduled job and event accounting

Each offered release receives a unique `run_id` string plus `job_id` string, task ID, unsigned 64-bit release sequence, `release_ns`, absolute `deadline_ns = release_ns + relative_deadline_ns`, selected work profile and scenario/config hashes. `release_ns` belongs to the generator; it is not the time a worker happens to enqueue or start the job.

Record event stages separately when enabled: release, enqueue, dispatch, start, completion and terminal outcome. Missing stages are absent/explicitly marked, never encoded as timestamp zero. An event row carries its stage clock domain and timestamp. Keep tracing optional and bounded, and count dropped trace records so instrumentation loss cannot masquerade as workload loss.

Proposed terminal outcomes: `COMPLETED_ON_TIME`, `LATE`, `DROPPED`, `UNFINISHED_AFTER_DRAIN`. A separate terminal reason distinguishes queue-full, expired, superseded, invalid-input and other declared rejection causes. Every released job must reach exactly one terminal outcome after the declared drain point:

`released = completed_on_time + late + dropped + unfinished_after_drain`

The categories are mutually exclusive. Deadline miss rate uses all released jobs as denominator and counts late, dropped and unfinished exactly once. Report completion-latency percentiles alongside the count of completed jobs; P99 over completions is conditional and does not hide loss. Drain duration and unfinished classification must be frozen in each run manifest.

## 3. Scenario and replay proposal

Reuse the existing scenario families: steady, correlated perception burst, parking-like I/O activity, logging burst, service unavailable, and low-load idle. A smaller main matrix should be chosen before implementation; do not multiply every profile by every topology and scheduler without a question.

- Same config, seed, topology inputs and release semantics must produce identical offered job identities, release indices and synthetic signal values.
- Calibration/train, validation and holdout are distinct. The exact profiles, seeds and RNG algorithm are still open. Holdout is not read for tuning; a changed method after holdout use requires a fresh holdout and disclosure.
- Source generation and consumer admission are measured separately. If AI is deferred, expired or replaced newest-only, all baselines must use the same semantics and account for each original offered request.
- Logical endpoint/function counts (8/16/32/64) are not interchangeable with physical ECU count. AGX-hosted zones remain emulated; network costs across virtual zones are modeled/emulated, not physical bus measurements.
- Payload sizes, per-task execution work, offered-rate burst shape, phase duration, queue capacities, AI expiry/freshness and any minimum useful AI rate remain open. Do not invent them from the provisional periods.

## 4. Local clock model and error plan

### 4.1 Proposed comparison boundary

The first implementation and benchmark stage is one physical AGX Orin. All release, event and completion timestamps used in a local duration must be captured from one verified host-monotonic clock domain. Wall-clock UTC/KST is metadata for ordering records only; it is not subtracted to calculate latency. Each run records the selected clock source/name, clock domain, resolution, power/thermal state and timestamp instrumentation mode. The exact Linux clock API and suspend behavior are owner/implementation review items; no cross-device timestamp comparison is authorized by this proposal.

For same-domain timestamps `t_start` and `t_end`, calculate a duration as `t_end - t_start`. Store clock-domain identifiers with events and reject or mark unknown any subtraction across domains. A reboot or clock-domain change starts a new run. Processes on the same AGX must pass a cross-process comparability check before their timestamps are combined.

### 4.2 Empirical uncertainty plan (not a WCET guarantee)

Before interpreting fine-grained latency differences, R-02 should produce a clock/instrumentation calibration record:

1. Query and record reported clock resolution and the selected clock source for the exact OS/kernel/build.
2. Measure back-to-back timestamp-read deltas and the instrumentation path with tracing disabled/enabled, under idle and representative load. Preserve distributions, sample counts, quantization and lost-trace counts.
3. Run two local processes that exchange a sequence-numbered synchronization marker and compare timestamps only within the common host clock. Verify ordering and estimate observed cross-process disagreement; do not call the observed maximum a proven bound.
4. Estimate per-event timestamp uncertainty from clock quantization/resolution, timestamp-call overhead and event-hook placement. Report the measurement method, percentile and maximum observed separately; unknown terms remain unknown rather than zero.
5. For an interval spanning `Δt`, report endpoint uncertainty and any measured fractional clock-rate uncertainty `ε_rate` separately. A proposed conservative interval uncertainty is `U_interval = U_start + U_end + ε_rate × Δt`; any unknown term makes the combined uncertainty unknown. This is an empirical accounting model, not a deterministic worst-case guarantee.
6. Compare tracing-off and tracing-on with the identical seeded workload. Report observer overhead and lost events. If timing resolution/uncertainty is comparable to the claimed effect, that effect is not distinguishable under this setup and must not be claimed.

Deadline evaluation uses the observed timestamp semantics and strict declared deadline. Additionally report how many outcomes lie within the measured uncertainty neighborhood of the threshold; do not silently forgive those misses. Report max observed as max observed, never WCET. The acceptance threshold for usable timing precision is an owner decision to make after this calibration.

Cross-host or physical multi-node one-way latency is OUT OF SCOPE for this proposal. If introduced later, it requires separately verified synchronization method, offset/drift uncertainty and platform-specific baseline/proposed measurements. Otherwise report RTT or local segments only.

## 5. Proposed acceptance tests before freezing CP-02

These are planned contract tests, not tests already run:

| Test | Invariant | Expected evidence |
|---|---|---|
| CP02-C0 deterministic generation | Same versioned config and seed produce same releases, sequence IDs and values | Two-run fixture diff, generator/RNG version and hashes |
| CP02-C1 release/deadline semantics | Absolute releases derive from origin and integer period index; deadline derives from release plus relative deadline | Boundary tests for first, delayed and phase-transition releases |
| CP02-C2 terminal accounting | Every released job receives one and only one terminal outcome after drain | Conservation check including queue overflow, expired, late and unfinished cases |
| CP02-C3 signal validation | Unsupported version, invalid type/unit, invalid value and duplicate/regressing sequence are distinguished | Positive and negative contract fixtures |
| CP02-C4 freshness and clock domain | Age is computed only for comparable clock domains with known uncertainty | Same-host comparable case and different/unknown-domain rejection/unknown case |
| CP02-C5 clock error calibration | Resolution, read overhead, trace overhead and loss are reported; observed maxima are not called bounds | Calibration artifact and tracing-off/on comparison |
| CP02-C6 workload equivalence | Topology/scheduler variants receive identical offered request semantics | Config/sequence hashes and oracle output comparison |

## 6. Owner review required before implementation is frozen

No owner choice is inferred. Please review these decision points before the proposal becomes the canonical implementation contract:

| Decision | Current AI proposal | Owner decision needed |
|---|---|---|
| CP02-D1 Periods/deadlines | Retain the six documented periods; initially set relative deadline equal to period | Confirm/modify the table and identify any task dependency/freshness constraint |
| CP02-D2 Signal catalogue | Keep synthetic concepts only; define each type and unit in a versioned catalogue | Approve names, units, ranges and whether any listed concept is unnecessary |
| CP02-D3 Scenario/seed split | Use existing scenario families and separate calibration/train/validation/holdout | Select the small initial matrix, holdout policy and portable RNG before coding |
| CP02-D4 Workload calibration | Leave payload sizes, CPU/GPU work, phase lengths and rate shapes unset until measured/calibrated | Decide calibration source and which values may be synthetic knobs |
| CP02-D5 Freshness/overload | Require explicit max age/TTL, queue bound and terminal reason per applicable task | Approve per-class TTL, queue limits, and defer/drop/replace semantics |
| CP02-D6 Clock source/precision | Single verified AGX monotonic domain; empirical resolution/overhead/uncertainty report; no cross-device one-way latency | Approve implementation clock source and minimum acceptable uncertainty after calibration |
| CP02-D7 Implementation location | Keep this file as proposal; implementation path remains undecided | Confirm whether code stays in this documentation repository or a separate repository |

Separate issue to reconcile before safety-fallback implementation: `docs/requirements.md` currently states 50 ms in SAF-01 but a 30 ms detection target in the non-functional notes. This proposal does not choose between or silently alter those values.

## 7. Change gate

After owner review, update this proposal with the decision and timestamp, promote only approved fields into the canonical contract, and implement CP-02/R-01 fixtures plus the independent semantic oracle. Until then, this document remains PROPOSED. No code, CMake install, environment change, performance result, owner viewpoint or safety claim is authorized by this draft.

On 2026-12-12, the owner requested continued project progress. A separate AI-owned, parameterized R-01 release/accounting prototype was started in stacked PR #3; it does not freeze or imply owner acceptance of any proposal values.
