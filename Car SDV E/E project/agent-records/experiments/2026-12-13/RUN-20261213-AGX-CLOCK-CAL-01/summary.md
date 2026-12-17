# AGX CLOCK_MONOTONIC diagnostic calibration

- Source commit: `02117a09eca6c79ec1682c9ff64af251b4cc1aa9`; source tree was clean.
- Platform: NVIDIA Jetson AGX Orin Developer Kit, aarch64, kernel `6.8.12-1021-tegra`, power mode observed as `MODE_50W`; no clocks, power mode, PATH, or system packages changed.
- No-dedicated-workload sample: started/ended 2026-12-13 04:45:02 KST; resolution 1 ns; 100,000 back-to-back read intervals p50/p95/p99 = 128/192/224 ns, max observed 84,353 ns; 2,000 process-marker RTT p50/p95 = 8,096/8,608 ns; child-versus-parent bracket-midpoint discrepancy p50/p95/max = 32/112/253,028 ns.
- Concurrent CPU-loop sample: 2026-12-13 04:46:06 KST; clock calibration ran concurrently with a 500 ms single-thread synthetic CPU baseline (100,000 iterations/job, 107 jobs). Read intervals p50/p95/p99 = 96/128/160 ns, max observed 21,600 ns; marker RTT p50/p95 = 8,064/14,720 ns; midpoint discrepancy p50/p95/max = 48/688/14,705 ns.
- Concurrent baseline sub-run `baseline-final-load-20261213-01`: 107/107 on time, zero deadline misses; response p50/p95/p99/max = 1,168,538/3,386,327/4,503,496/4,512,087 ns; release-lateness p50/p95/p99/max = 76,982/2,294,269/3,398,423/3,406,246 ns. This is the same uncalibrated CPU loop, not an application workload.
- Raw samples are in the two adjacent `clock-calibration-*.txt` files. CMake target: `clock_calibration`.
- The concurrent baseline summary is published as `concurrent-baseline-summary.txt`; its 107-row CSV is retained as a checksum-addressed local-only artifact because the concurrent run is ancillary to the clock diagnostic.
- These are instrument observations only. Midpoint discrepancy includes IPC/scheduler asymmetry; max observed is not an uncertainty bound. No tracing-on/off comparison, fractional rate uncertainty, suspend/reboot test, or owner-accepted precision threshold was measured. `clock_uncertainty_ns` remains unknown.
