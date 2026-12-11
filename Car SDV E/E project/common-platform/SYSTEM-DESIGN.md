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
Initial workload (synthetic, subject to calibration): control 10ms, health 20ms, AI 33ms, body 50ms, telemetry 100ms, logger 500ms. Control independent of optional AI by default; if AI required by a dependency graph, define freshness/minimum output semantics and enforce them. Separate source release from consumer admission, use seeded replay of identical offered requests. Define 8/16/32/64 logical functions or ECU endpoints as separate counts, not interchangeable.
Scenario templates: steady, correlated perception burst, parking-like I/O activity, logging burst, service unavailable, low-load idle. Specify actual period/payload/dependency/cost values in config after M0. Reserve independently generated held-out profiles and seeds; not used for tuning.
Every message: schema version, scenario/run ID, source, sequence, release timestamp (monotonic ns), deadline, type, units, validity and payload. Registry start/stop/restart state; reject stale/invalid/version mismatch, log terminal reason. Control uses synthetic bounded plant state only. Maintain oracle on same input/output semantics, tolerance and loss policy.

Detailed CP-02 workload, signal-envelope, terminal-accounting and clock-error proposal (not frozen): [CP-02 contract proposal](CP-02-CONTRACT-PROPOSAL.md). Owner review is required before implementation uses its candidate fields or timing assumptions.

## Data formats (proposal, freeze in M0)
- functions.json: id, allowed_nodes, io_zone, cpu_cost_by_scenario_us_per_job, ram_bytes, period_us_by_scenario, deadline_us, priority_class, separation_group.
- edges.json: producer, consumer, bytes_per_message, rate_by_scenario_hz, maximum_age_us; explicit direction and multicast accounting.
- topology.json: topology_id, node capacities/affinity, links with routes, modeled capacity/overhead, modeled failure-domain id; mark model vs measured parameter source.
- scenario.json: version, seed, phase schedule, offered jobs, payloads, calibration reference, train/holdout label.
- placement.json: input hashes, function-to-node mapping, solver status, objective/units, constraints, seed and time budget.
- run.json: commit, platform/OS/kernel/build, config hashes, variant, warmup/duration/drain, seed, clocks/thermal/power, trace overhead, raw files and outcome.
- events.csv: run_id, job_id, service, source, seq, release_ns, enqueue_ns, dispatch_ns, start_ns, finish_ns, deadline_ns, terminal_status, bytes, version; optional per-hop trace keyed by job_id. Missing stages explicit, not zero. Nonblocking or bounded logging with lost-trace accounting.

## Prototype and planned source tree
```text
common-platform/include/cp02/
common-platform/src/
common-platform/tests/
common-platform/configs/                    (planned; not implemented)
common-platform/tools/                      (planned; not implemented)
ee-architecture/{model,optimizer,validator,tests,benchmarks}/
sdv-integration/{services,transport,runtime,workloads,tests,benchmarks}/
benchmarks/{manifests,raw,analysis,figures}/
troubleshooting/
```
The R-01 code under `common-platform/include/cp02`, `src` and `tests` is an AI-directed prototype, not the owner-frozen contract or the complete runtime. C++17+ and CMake/CTest remain proposed; the current test was compiled directly with G++ because CMake is unavailable. Python for analysis/optimization is a candidate if ARM64 package feasibility is verified. Version dependencies; do not rewrite middleware. Keep transport adapter and scheduler interface pluggable. Final implementation repository and build system remain owner decisions.

## AGX inventory & instrumentation
Record installed OS/L4T, kernel architecture, compiler/CMake, CUDA/TRT, CPU topology, available memory, driver capabilities, nvpmodel/power/clocks, tegrastats support and available tracing tools. Read-only checks before environment changes; record unavailable/permission-limited tools. Avoid exposing serial numbers or secrets. Monotonic local clock; timestamps around release/queue/dispatch/finish; record thread CPU time vs wall time. Sample tegrastats CPU/GPU/EMC/temperature and use available perf/ftrace/Nsight on separate diagnostic runs; measure observer overhead. No manual hardware clock overrides required for first run.
## Correctness and failure boundaries
Unit test schema, job accounting, mapping validator, deterministic seed, invalid/stale data, queue overflow and lifecycle. Local crash/restart tests only for synthetic services. No real actuator, external system, or production network. Hardware expansion after core evidence when physical timing/independent failure domain is needed.
