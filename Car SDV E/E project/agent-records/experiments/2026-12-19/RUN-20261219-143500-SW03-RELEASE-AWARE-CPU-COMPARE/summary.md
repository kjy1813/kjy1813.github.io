# SW-03 AGX CPU-only release-aware comparison

## Result boundary

This is a bounded, serial, synthetic CPU-loop experiment on the actual AGX Orin runtime path. It is not application work, WCET, hard-real-time evidence, or a scheduling guarantee. Five policy names were exposed through one-worker exact-release batches: FIFO, static priority, EDF, release-aware EDF, and release-aware cost/slack. EDF with per-job admission was run separately and is not exposure-equivalent.

There is no separate fixed-lookahead/guard policy in this source. Fixed lookahead, jitter allowance, guard, and max defer are parameters of `release-edf` and `cost-slack`; no unsupported sixth policy was invented.

All 60 main processes and 52 ablation/trace processes exited 0. All 112 retained comparison runs reported `PASS`; all 3,360 analyzed jobs were conserved. No drop, expiry, unfinished job, starvation-proxy event, trace loss, or checksum/config integrity failure was observed. The warmup and both calibration attempts are preserved but excluded from comparative analysis.

## Calibration and controlled phases

The preregistered 10x calibration was a faithful negative result: every repetition had 47/60 misses and queue high-water 8, so it did not isolate task cost. Before policy runs, work was scaled uniformly by 0.4 and recalibrated. The corrected 180-job calibration had zero misses and queue high-water 1. Pooled handler-wall p99 rounded upward to 0.1 ms gave configured estimates A=9.5 ms, B=21.0 ms, C=11.7 ms. Calibration maximum release lateness was 0.255 ms, below the fixed 0.5 ms jitter floor.

The practical early/late phases were frozen before comparison at 1 ms and 15 ms. C's relative deadline was 23 ms. The original 8 ms late phase was not used because calibrated B+C cost predicted that it would still miss, so it was not a valid negative control. This deviation is disclosed in `preregistration.md`; it is not represented as the normalized 0.8 case.

## Main outcomes

Every row below pools five independently launched repetitions and 150 jobs. Times are ns. Ready-idle is the aggregate one-worker queued-work idle proxy across five runs, not hardware CPU idle. Full per-task response, actual response, handler/CPU cost, queue/dequeue delays, cost error, guard exceedance, release and completion jitter, throughput, high-water, trace, checksums, and order counts are in `analysis.json`.

| Condition | On time | Miss/late | Response p99 | Actual response p99 | Release late p99 | Queue wait p99 | Ready-idle proxy | Starvation proxy |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| FIFO batch, early | 100 | 50 | 36,181,132 | 36,118,654 | 258,996 | 25,622,644 | 7,164,258 | 0 |
| Static priority batch, early | 115 | 35 | 37,160,369 | 37,083,307 | 127,781 | 29,176,098 | 8,013,386 | 0 |
| EDF batch, early | 120 | 30 | 37,231,347 | 37,137,261 | 296,438 | 29,229,605 | 11,143,729 | 0 |
| Release-aware EDF batch, early | 150 | 0 | 49,999,056 | 49,915,831 | 253,649 | 40,549,787 | 49,915,761 | 0 |
| Cost/slack batch, early | 150 | 0 | 37,222,903 | 37,105,996 | 171,477 | 18,734,903 | 9,734,118 | 0 |
| EDF per-job, early | 136 | 14 | 37,275,143 | 37,126,348 | 203,671 | 29,232,995 | 7,984,808 | 0 |
| FIFO batch, late | 150 | 0 | 26,740,115 | 26,586,465 | 247,479 | 11,653,051 | 10,251,878 | 0 |
| Static priority batch, late | 150 | 0 | 39,793,942 | 39,714,670 | 135,243 | 31,220,862 | 11,397,422 | 0 |
| EDF batch, late | 150 | 0 | 37,223,907 | 37,138,187 | 252,957 | 29,231,972 | 9,573,981 | 0 |
| Release-aware EDF batch, late | 150 | 0 | 37,252,226 | 37,180,203 | 118,332 | 29,267,076 | 7,342,753 | 0 |
| Cost/slack batch, late | 150 | 0 | 37,256,613 | 37,190,924 | 276,736 | 29,282,916 | 8,108,847 | 0 |
| EDF per-job, late | 150 | 0 | 37,127,483 | 37,046,827 | 1,556,817 | 29,155,906 | 8,504,144 | 0 |

Early-phase miss counts were repeatable for FIFO (10/10/10/10/10) and batch EDF (6/6/6/6/6), variable for static priority (9/6/6/7/7), and variable for per-job EDF (4/2/1/1/6). All late-phase conditions had zero misses. Terminal conservation is separate from deadline-miss accounting and passed for every run.

Worker-start order confirms distinct policy behavior, not equivalence: early FIFO was `ABC` 50/50 groups, batch EDF and static priority were `BCA` 50/50, release-aware EDF was `CBA` 50/50, and cost/slack was `ACB` 50/50. Per-job EDF was `ACB` 31/50 and `BCA` 19/50 because the worker can start before all same-release jobs are visible. This admission difference is why per-job EDF is not a fair substitute for the batch-exposed policy comparison.

## Estimate and guard fidelity

Ordinary early EDF observed handler p99 values A=7.863 ms, B=18.386 ms, C=10.505 ms, all below estimates. Cost/slack early was similarly below estimates and had zero guard exceedances. Release-aware EDF early instead observed A=9.618 ms, B=25.369 ms, C=14.111 ms; 32/50 B jobs and 30/50 C jobs exceeded estimate+0.5 ms guard. It still had zero misses, but its estimates were not conservative in that condition and its response p99/idle were materially higher.

The policy-dependent execution-cost shift is an uncontrolled confound, plausibly involving frequency/wake behavior but not causally diagnosed here. Therefore the experiment supports the observed terminal/order differences only; it does not support a general performance ranking or a claim that release-aware EDF's zero misses were cost-model guaranteed.

## Ablations and negative results

Each release-aware ablation pooled three runs and 90 jobs at the early phase. Estimate multipliers 0.8 and 1.2, guard 0 and 1 ms, and jitter allowance 0 and 1 ms all produced zero misses for both release-aware methods. These are faithful negative outcome ablations: no terminal-count contribution was detected in the tested range. With lookahead reduced to 0.5 ms, both methods produced 18/90 misses, exactly 6 in each repetition, and reverted to `BCA`; finite future-release exposure was necessary in this fixture.

Estimate-error and guard outcomes were not uniformly benign. Release-aware EDF's 0.8 estimate ablation had 69/90 estimate+guard exceedances, while the 1.2 estimate case had zero. Full p50/p95/p99 errors and guard counts are retained in `analysis.json`. Zero lookahead is rejected by the runtime contract and was not run; 0.5 ms is the supported no-future-exposure ablation.

The five paired EDF trace controls had identical 6 misses per run with tracing on and off. Per-block response-median on-minus-off deltas were +49,138, -190,357, -63,137, -831,516, and -48,048 ns; median was -63,137 ns. The mixed signs and apparent negative median mean this experiment did not resolve positive tracing overhead from run variability. Trace-on worker-wall-minus-handler p99 was 71,617 ns; trace-off stage timestamps and ready-idle are correctly unavailable, not zero.

## Environment, integrity, and limitations

- Source base was `0bad49614b86197daba022400a5369d055d2a747` with dirty source captured by the binary. Exact current source hashes are in `source-sha256.txt`; executable SHA-256 is in `binary-sha256.txt`.
- Build: C++17, GNU 13.3.0, Ninja, Debug. Full strict build was current and CTest passed 26/26 immediately before calibration.
- AGX power mode was `MODE_50W` before and after. Commands were CPU-affined to inherited CPUs 8-11. No GPU workload, install, or system/power/clock/security setting change occurred.
- The intended pre/post `tegrastats --count 1` snapshots failed because this installed version does not support `--count`; both failure logs are preserved. A bounded post-run retry observed GPU 0% and roughly 47.9-48.25 C, but there is no pre-run or continuous thermal/frequency record. Thermal equivalence and throttling absence are therefore not proven.
- The main script's `pgrep -x runtime_baseline` guard emitted a process-name-length warning and was ineffective. Runs were still synchronous, the campaign launched one child at a time, and independent pre/post process checks found no runtime process; this is evidence of script seriality, not proof that no unrelated host work existed.
- Source provenance describes build-time observation, not runtime-tree attestation. Clock uncertainty is unknown. The synchronous handler return is both work completion and result delivery, so independent delivery overhead is unavailable.
- P99 uses pooled jobs and sorted floor index; repetitions, not jobs, are the independent units. Five main and three ablation repetitions are too few for inferential confidence intervals. Observed maxima are not worst-case bounds.

## Reproduction and artifacts

`main-commands.tsv` and `ablation-commands.tsv` preserve every exact command; status TSVs preserve every exit. Each non-overwriting bundle contains normalized config, manifest, raw `result.csv`, hashes, source/build/environment fields, and trace status. Calibration and command stderr logs are retained, including failed collection attempts.

```sh
uv run --offline test_analyze.py
uv run --offline analyze.py > analysis.json
sha256sum -c artifact-sha256.txt
```

No source code, commit, push, PR, or prior raw artifact was changed by this experiment.
