# CPU blocking-boundary sweep, bounded partial

- Run: `RUN-20261220-013722-SW03-BLOCKING-BOUNDARY`
- Status: `BLOCKED_PARTIAL_STALE_BINARY_NO_READY_SCHEMA`
- Evidence: AGX-measured deterministic synthetic CPU loop; one user-space worker; no GPU, install, system-setting change, commit, or push
- Source base: `0bad49614b86197daba022400a5369d055d2a747`, dirty local tree
- Binary SHA-256: `ef6fff5092f98cd2df1f33cdd508afa58f8226639fc5e444c88b6fc360051487`

## Preregistered design and stop

The archive froze nine calibration candidates, target A/B/C handler costs 0.619/1.446/0.828 ms, offsets 0.05/0.1/0.2/0.274/0.4/0.8 ms, seven methods, three repetitions, a 5 ms non-boundary control, paired trace-off controls, guard 0.05/0.8 ms ablations, and estimate 0.8/1.2 ablations. The 276-process order and preregistration were hashed before calibration outcomes. Every method used exact same-release batch admission except the separately labelled EDF per-job comparator.

The predeclared nonzero-status stop fired at ordinal 81. The 120% release-EDF arm configured C estimate 1,987,688 ns plus guard 274,000 ns against C deadline 2,000,000 ns and failed closed before any job. The campaign therefore retained 80 passing processes and one zero-job failed bundle, leaving 195 planned processes unattempted. Parameters were not changed and repetitions 2-3 were not run.

## Calibration and actual costs

All nine calibration processes passed with 216/216 unique terminal jobs and valid bundle hashes. No candidate was close to every target; the frozen nearest-median rule selected the nearest measured candidate rather than retuning.

| Task | Iterations | Calibration median | Frozen p95 estimate | Target | Median error |
|---|---:|---:|---:|---:|---:|
| A | 176,000 | 919,308 ns | 1,207,633 ns | 619,000 ns | +300,308 ns |
| B | 416,000 | 1,935,914 ns | 2,356,449 ns | 1,446,000 ns | +489,914 ns |
| C | 264,000 | 1,105,567 ns | 1,656,407 ns | 828,000 ns | +277,567 ns |

Actual main-matrix handler samples, reported per job rather than relabelled estimates, had pooled medians A/B/C = 695,242 / 1,653,063 / 1,042,782 ns across 252 samples per task. Their observed ranges were A 588,136-1,110,096 ns, B 1,389,619-2,589,700 ns, and C 882,028-1,697,175 ns. The main-sample median crossing implied by B+C-C-deadline is about 0.696 ms, not the requested 0.274 ms; offsets remained frozen.

## Retained boundary observations

The table is C misses out of six jobs for the single reached repetition. It is descriptive only.

| Method | 0.05 ms | 0.1 ms | 0.2 ms | 0.274 ms | 0.4 ms | 0.8 ms |
|---|---:|---:|---:|---:|---:|---:|
| FIFO batch | 6 | 6 | 6 | 6 | 6 | 6 |
| Static batch | 6 | 6 | 6 | 6 | 6 | 5 |
| EDF batch | 6 | 6 | 6 | 6 | 6 | 3 |
| EDF per-job | 6 | 6 | 6 | 6 | 6 | 3 |
| Fixed guard 0.274 ms | 0 | 0 | 0 | 0 | 6 | 3 |
| Release EDF | 2 | 0 | 0 | 0 | 0 | 0 |
| Cost slack | 0 | 1 | 0 | 0 | 0 | 0 |

All seven 5 ms negative-control processes had zero misses. Main ordinary EDF batch and per-job had the same C miss counts in this one repetition, but had separate admission paths and cannot be called equivalent. FIFO selected `BAC`; static and ordinary EDF selected `BCA`; fixed guard/release-aware runs commonly selected `CBA` when they deferred. Main retained 91 intentional policy `WAIT` events totaling 21,351,686 ns. Guard 0.05 ms missed 24/36 C jobs at offsets 0.2-0.8 ms, while guard 0.8 ms missed 0/36; this is one-run behavioral evidence, not a benefit claim. The 0.8 estimate arms missed 1/72 C jobs. The 1.2 arm is unavailable beyond its first failed configuration.

At offset 0.274 ms, trace-on minus trace-off C response medians ranged from -831,990 ns to +13,984 ns across methods. There is only one pair per method, so these values do not estimate causal trace overhead.

## Integrity, telemetry, and limits

- 1,440/1,440 observed study jobs were unique and terminal: 1,242 on time and 198 late; no drop, expiry, handler failure, or unfinished outcome occurred.
- Every attempted bundle matched its config/result/decision hashes, configured offset, policy, admission mode, selected iterations, and configured estimate multiplier. `raw-sha256.txt` covers 360 calibration/study artifacts.
- C configured phases were exact. Actual C release lateness across the main matrix had median 55,565 ns and range 52,766-582,022 ns.
- Trace and dispatch loss and dispatch-clock-unavailable counts were zero for retained rows.
- Sampled maximum thermal-zone reading was 49.750 C; minimum `MemAvailable` was 59,506,933,760 bytes. No 80 C, 8 GiB, 5 s, process-collision, or binary-hash safety stop fired.
- The retained binary emits the older 15-column decision schema and no `no_ready_idle_*` manifest fields. Current dirty source defines newer no-ready fields, so the binary/source pair is stale for that requested metric. No-ready time is unavailable for every run, not zero. Intentional policy `WAIT` remains separately measured.
- The original prestudy checksum file correctly continues to validate immutable preregistration/order inputs, but three launcher/script entries no longer match because pre-outcome bug fixes were applied in place; those failures and replacement stage hashes are retained. This prevents a clean independently rebuildable source/binary provenance claim.
- Only repetition 1 was reached. Host activity was not isolated, clock uncertainty is unknown, handler return is synchronous delivery, and observed maxima are not WCET.

Use `analysis.json`, `run-summary.csv`, and `condition-summary.csv` for exact values. Do not use this partial archive to claim causal superiority, general ranking, feasibility, or a guarantee.
