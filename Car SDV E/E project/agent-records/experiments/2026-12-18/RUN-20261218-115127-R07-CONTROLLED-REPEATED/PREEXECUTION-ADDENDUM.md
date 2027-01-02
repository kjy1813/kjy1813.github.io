# Pre-execution provenance addendum

Recorded at 2026-12-18 11:58:02 KST before any campaign workload. Host-only CMake reconfiguration and CTest refreshed the runtime binary's embedded dirty-source provenance after the initial preregistration. The actual campaign runtime binary SHA-256 is `772b3e491ccd89f07678653f50c5dbeb222ab93cf339c5441ad0f35b5d9726e1`; the GPU binary remains `f31d7e288faf41e5089169189ead4c0d43d0eff55e460de4de4da3e342fb237c`.

No workload result existed when this addendum was written. Condition order, CPU graph, 250 Hz target, operation count, validity gates, telemetry method, cooldown, no-replacement rule, and profiler blocker are unchanged. Full host CTest passed 20/20 before execution, and process preflight found no competing contention, runtime baseline, `tegrastats`, Nsight, scheduler GPU, Compute Sanitizer, Python experiment, or Python benchmark process.
