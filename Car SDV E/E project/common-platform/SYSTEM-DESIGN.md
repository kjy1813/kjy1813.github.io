# Common system design v0.2 (AGX-only core)

## Software topology
```mermaid
flowchart TD
  W[Scenario replay / synthetic plant] --> V[Virtual ECU processes]
  V --> G[Logical zone gateways]
  G --> S[Versioned vehicle service registry]
  S --> C[Control / health workers]
  S --> A[AI admission controller and TensorRT worker]
  S --> L[Telemetry and logger]
  M[P1 allocator: topology + function graph] --> G
  C --> T[Event trace collector]
  A --> T
  G --> T
  W --> T
```
Single physical AGX; processes or namespaces share kernel, memory controller and power. Use local IPC/UDP transport first; vSomeIP adapter after contract stable. vcan optional if kernel supports. No claims of physical CAN arbitration or Ethernet timing.

## Workload and contracts
Initial owner-approved periods are control 10ms, health 20ms, AI 33ms, body 50ms, telemetry 100ms and logger 500ms. Start with D=T and zero phase offset; support 0<D<T and configurable phase offsets. Control is independent of optional AI unless an explicit dependency is configured. Scenario profiles first implemented: Steady, Perception Burst and Logging Burst; later profiles are Parking-like, Service Failure and Idle. Record Calibration/Training/Validation/Holdout partition, `std::mt19937_64` algorithm/version and explicit uint64 seed; holdout is not tuned.
Payload bytes and virtual ECU capacity are explicit synthetic config variables. CPU/GPU execution costs are calibrated on AGX after baseline, not inferred from payload. Define 8/16/32/64 logical functions or endpoints separately from physical ECU count.
Each signal sample follows the versioned Signal Catalogue in `CP-02-CONTRACT-PROPOSAL.md`. Job identity is `(run_id, task_id, sequence)`; releases/deadlines are absolute CLOCK_MONOTONIC ns values. Deadline, input/result freshness and request TTL are distinct. Use bounded queues and record exactly one terminal outcome per release: on-time, late, dropped, expired or unfinished-after-drain, with a typed reason for dropped, expired and unfinished outcomes. AI starts newest-valid-first for queued not-yet-dispatched requests; use the same behavior in every comparison baseline and report AI Goodput and result freshness. Control uses a synthetic bounded plant only; maintain an independent oracle with identical input/output semantics and tolerance.

The owner-approved CP-02 workload, signal-envelope, terminal-accounting and clock directions are recorded in [CP-02 contract proposal](CP-02-CONTRACT-PROPOSAL.md). Implementation proceeds against those directions; unmeasured ranges, costs, queue limits, freshness/TTL values and timing uncertainty remain versioned experiment inputs.

## Data formats (proposal, freeze in M0)
- functions.json: id, allowed_nodes, io_zone, cpu_cost_by_node_scenario_ns_per_job, ram_bytes, period_ns_by_scenario, relative_deadline_ns, task_phase_offset_ns, priority_class, separation_group.
- edges.json: producer, consumer, bytes_per_message, rational rate numerator/denominator by scenario, maximum_age_ns; explicit direction and multicast accounting.
- topology.json: topology_id, node capacities/affinity, links with routes, modeled capacity/overhead, modeled failure-domain id; mark model vs measured parameter source.
- scenario.json: version, run_id, seed, scenario_phase schedule, offered jobs, payloads, calibration reference, partition and input/result freshness/TTL limits.
- placement.json: input hashes, function-to-node mapping, solver status, objective/units, constraints, seed and time budget.
- manifest.json (canonical run manifest, same name used in `agent-records/experiments/`): source_commit, platform/OS/kernel/toolchain/build, hardware model/board revision/inventory reference, run_id/test_id, config/catalogue hashes, variant, partition, RNG algorithm/version and seed, warmup/duration/drain duration and policy, CLOCK_MONOTONIC source/domain/resolution/uncertainty, freshness_uncertainty_limit_ns, suspend/reboot/domain-change observation and handling, timestamp instrumentation mode, power/thermal state, trace overhead, offered/achieved load, terminal/miss counts, release-to-work-completion and release-to-first-valid-result-delivery latency summaries with sample populations/counts, analysis_version, result_summary, artifact paths/checksums, status and limitations. Latency summaries include only jobs with the corresponding event; result delivery uses the first valid delivery for each released job.
- events.csv: run_id, task_id, sequence, service, source, clock_domain_id, release_ns, enqueue_ns, dispatch_ns, start_ns, work_completion_ns, result_delivery_ns (first valid delivery), terminal_ns, relative_deadline_ns, deadline_ns, input_freshness_limit_ns, result_freshness_limit_ns, ttl_ns, ttl_expiry_ns, terminal_status, terminal_reason, input_validation_reason, freshness_check_ids_json (array), bytes, version; optional per-hop trace keyed by `(run_id, task_id, sequence)`. Missing stages explicit, not zero. Use bounded queues/logging and account queue drops, expiry, unfinished work and lost trace records separately. Count a service deadline miss once per `(run_id, task_id, sequence)` if no valid result delivery occurs by deadline; report separately from the exclusive terminal counts.

EE-02 v0.1 in `common-platform/include/ee/` and `common-platform/src/` implements typed in-memory C++ structs for functions, scenarios, topology, mapping and edge routes; general JSON model loading is not implemented. R-04 adds a one-way typed C++ solver record and index-only candidate return for the optional finite-route SciPy MILP adapter. Solver output records the finite candidate-route scope, configured time/gap, raw status, lower bound, gap, independently validator-checked incumbent and separate exact/gap-qualified/unproven/inconsistent proof state. Exact candidate-route optimality requires zero gap and exact reduced-objective agreement with C++; numeric range checks apply to hard coefficients and all C++ objective intermediates even when the corresponding objective weight is zero. Its CPU capacity microcore scale, fixed-point rounding, payload-only bandwidth accounting, one-hour numeric guard and weighted objective remain AI-proposed implementation details pending owner review, not frozen experiment defaults.
- freshness_checks.csv: one record per evaluated check; fields are run_id, task_id, sequence, check_id, check_kind (`INPUT`/`RESULT`), source_ref (`run_id`, source_id, signal_id, sequence), source_timestamp_ns, check_timestamp_ns, source_clock_domain_id, check_clock_domain_id, clock_comparison_status (`SAME_DOMAIN`/`VERIFIED_COMPARABLE`/`INCOMPARABLE`/`UNKNOWN`), nullable signed clock_offset_ns (zero for SAME_DOMAIN; source-to-check mapping for VERIFIED_COMPARABLE), nullable nonnegative clock_offset_uncertainty_ns, nullable freshness_uncertainty_limit_ns, freshness_limit_ns, nullable age_ns, check_outcome (`VALID`/`STALE`/`UNKNOWN`), and freshness_reason (required only for UNKNOWN, using the CP-02 enum). Empty CSV fields encode nulls.

## Current prototype and planned source tree
```text
common-platform/include/cp02/
common-platform/include/ee/                 (EE-02 v0.1 candidate validator)
common-platform/src/
common-platform/tests/
common-platform/configs/                    (planned; not implemented)
common-platform/tools/                      (planned; not implemented)
ee-architecture/{model,optimizer,tests,benchmarks}/ (planned research artifacts)
sdv-integration/{services,transport,runtime,workloads,tests,benchmarks}/
benchmarks/{manifests,raw,analysis,figures}/
troubleshooting/
```
The owner approved keeping code in this repository, initially under `common-platform/`. The R-01 core has CMake/CTest integration with preserved and contract-negative test drivers. `tools/workload_runner` emits deterministic modelled Virtual ECU traces; `tools/clock_calibration` measures clock-read and local process-marker diagnostics; `tools/realtime_baseline` measures a single-thread synthetic CPU baseline. A minimal bounded worker/service runtime and signal validation prototype is in open PR #5; it is not merged or a complete SDV application. The EE-02 validator and R-04 finite-route solver adapter are implemented under `common-platform/`; the adapter is an optional constrained baseline, not a scalable or full-route optimizer. Calibrated application costs, general JSON scenario parsing, middleware transport adapters and cross-process event instrumentation remain future scope. Use C++17+ for the core; Python is used only for the optional installed SciPy solver process. Version dependencies; do not rewrite middleware. Keep transport adapters and scheduler interfaces pluggable.

## AGX inventory & instrumentation
Record installed OS/L4T, kernel architecture, compiler/CMake, CUDA/TRT, CPU topology, available memory, driver capabilities, nvpmodel/power/clocks, tegrastats support and available tracing tools. Read-only checks before environment changes; record unavailable/permission-limited tools. Avoid exposing serial numbers or secrets. Monotonic local clock; timestamps around release/queue/dispatch/finish; record thread CPU time vs wall time. Sample tegrastats CPU/GPU/EMC/temperature and use available perf/ftrace/Nsight on separate diagnostic runs; measure observer overhead. No manual hardware clock overrides required for first run.
## Correctness and failure boundaries
Unit test schema, job accounting, mapping validator, deterministic seed, invalid/stale data, queue overflow and lifecycle. Local crash/restart tests only for synthetic services. No real actuator, external system, or production network. Hardware expansion after core evidence when physical timing/independent failure domain is needed.
