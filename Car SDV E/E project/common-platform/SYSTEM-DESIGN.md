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
Each signal sample follows the versioned Signal Catalogue in `CP-02-CONTRACT-PROPOSAL.md`. Job identity includes run ID, task ID and sequence; releases/deadlines are absolute CLOCK_MONOTONIC ns values. Deadline, source/result freshness and request TTL are distinct. Use bounded queues and record exactly one terminal outcome per release: on-time, late, dropped, expired or unfinished-after-drain, with reason for drop/expiry. AI starts newest-valid-first for queued not-yet-dispatched requests; use the same behavior in every comparison baseline and report AI Goodput and result freshness. Control uses a synthetic bounded plant only; maintain an independent oracle with identical input/output semantics and tolerance.

The owner-approved CP-02 workload, signal-envelope, terminal-accounting and clock directions are recorded in [CP-02 contract proposal](CP-02-CONTRACT-PROPOSAL.md). Implementation proceeds against those directions; unmeasured ranges, costs, queue limits, freshness/TTL values and timing uncertainty remain versioned experiment inputs.

## Data formats (proposal, freeze in M0)
- functions.json: id, allowed_nodes, io_zone, cpu_cost_by_scenario_us_per_job, ram_bytes, period_us_by_scenario, deadline_us, priority_class, separation_group.
- edges.json: producer, consumer, bytes_per_message, rate_by_scenario_hz, maximum_age_us; explicit direction and multicast accounting.
- topology.json: topology_id, node capacities/affinity, links with routes, modeled capacity/overhead, modeled failure-domain id; mark model vs measured parameter source.
- scenario.json: version, seed, phase schedule, offered jobs, payloads, calibration reference, train/holdout label.
- placement.json: input hashes, function-to-node mapping, solver status, objective/units, constraints, seed and time budget.
- run.json: commit, platform/OS/kernel/build, config hashes, variant, warmup/duration/drain, seed, clocks/thermal/power, trace overhead, raw files and outcome.
- events.csv: run_id, job_id, service, source, seq, release_ns, enqueue_ns, dispatch_ns, start_ns, completion_ns, deadline_ns, freshness_limit_ns, ttl_ns, terminal_status, terminal_reason, bytes, version; optional per-hop trace keyed by job_id. Missing stages explicit, not zero. Use bounded queues/logging and account queue drops, expiry, unfinished work and lost trace records separately. Deadline lateness is computed from completed-work timestamps and may overlap a terminal loss outcome.

## Proposed source tree (not created yet)
```text
common-platform/{include,src,configs,tests,tools}/
ee-architecture/{model,optimizer,validator,tests,benchmarks}/
sdv-integration/{services,transport,runtime,workloads,tests,benchmarks}/
benchmarks/{manifests,raw,analysis,figures}/
troubleshooting/
```
C++17+ and CMake/CTest candidates for runtime; Python for analysis and optimization solver interface if ARM64 package works. Version dependencies; do not rewrite middleware. Keep transport adapter and scheduler interface pluggable. Actual implementation location pending owner decision; docs in current Pages folder only.

## AGX inventory & instrumentation
Record installed OS/L4T, kernel architecture, compiler/CMake, CUDA/TRT, CPU topology, available memory, driver capabilities, nvpmodel/power/clocks, tegrastats support and available tracing tools. Read-only checks before environment changes; record unavailable/permission-limited tools. Avoid exposing serial numbers or secrets. Monotonic local clock; timestamps around release/queue/dispatch/finish; record thread CPU time vs wall time. Sample tegrastats CPU/GPU/EMC/temperature and use available perf/ftrace/Nsight on separate diagnostic runs; measure observer overhead. No manual hardware clock overrides required for first run.
## Correctness and failure boundaries
Unit test schema, job accounting, mapping validator, deterministic seed, invalid/stale data, queue overflow and lifecycle. Local crash/restart tests only for synthetic services. No real actuator, external system, or production network. Hardware expansion after core evidence when physical timing/independent failure domain is needed.
