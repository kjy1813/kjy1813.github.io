# Session 20261219-143330-KST-SISYPHUS-SW03-RELEASE-AWARE-CPU-COMPARE - bounded serial AGX comparison

- Start / end (KST, UTC+09:00): 2026-12-19 14:33-14:50 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / Jetson AGX Orin / existing AGX environment records plus run-local snapshots
- Task IDs / track: SW-03 / R-06 / PERF-01
- Status: REVIEW
- Base commit / branch: `0bad49614b86197daba022400a5369d055d2a747` / `sdv/SW-03-runtime`, dirty source
- Source changes (files, commit, PR): no runtime source change, commit, push, or PR; local evidence only, NOT_SYNCED
- Objective / requirement / hypothesis: compare actual CPU-only release-aware policies against batch-exposed standard policies and separately labeled per-job EDF under bounded, serial, calibrated conditions; preserve negative results and unsupported surfaces.

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 14:33 | Read project/runtime/research/evidence contracts; inspect source, tests and prior runs | 0 | Five policy names exist; fixed lookahead/guard is parameterization, not a separate policy. |
| 14:35 | Strict incremental build and full CTest | 0 | No rebuild needed; CTest 26/26 passed in 31.00 s. |
| 14:37 | Frozen 10x actual-work calibration | 0 process; negative workload result | 47/60 late per repetition and queue high-water 8; preserved as overloaded, unsuitable for isolated estimates. |
| 14:38 | Disclosed 0.4 work-size correction and repeated calibration | 0 | 180/180 on time, queue high-water 1; estimates frozen at A/B/C 9.5/21.0/11.7 ms. |
| 14:40-14:43 | `run_main.sh`, 60 synchronous one-worker processes | 0/60 failures | Five batch policies plus separate per-job EDF, practical 1/15 ms phases, five rotated blocks. |
| 14:44-14:47 | `run_ablations.sh`, 52 synchronous processes | 0/52 failures | Estimate/guard/jitter/lookahead and paired trace controls completed. |
| 14:47-14:50 | Offline analysis, integrity checks and bounded environment retry | 0 after one explicit analysis fix | 3,360 analyzed jobs, every run conserved, no drops/expiry/unfinished/starvation/trace loss. |

## Technical decisions and alternatives

- Runtime one-worker batch exposure is the main fairness surface. Per-job EDF is reported separately because workers may start before all same-release jobs are visible.
- Corrected calibration happened before policy outcomes. The first overloaded calibration remains immutable. The late phase moved from 8 to 15 ms because calibrated B+C predicted 8 ms would not be a negative control; this is explicitly a practical controlled phase, not the normalized 0.8 case.
- Zero lookahead is unsupported and was not invented. A supported 0.5 ms lookahead excludes the 1 ms future release for the no-lookahead-exposure ablation.

## Problems and failed attempts

- Offline pytest resolution failed because pytest was not cached; no install was allowed. The analysis test was converted to dependency-free assertions and then passed.
- Analysis initially assumed queue timestamps existed for trace-off rows and failed on an empty maximum. It now records unavailable queue metrics as null, not zero.
- Intended pre/post `tegrastats --count 1` failed because this installed binary lacks `--count`; both failures are preserved. A bounded post-run timeout retry worked, but no pre/continuous thermal trace exists.
- Main `pgrep -x runtime_baseline` checks warned that the name exceeded 15 characters and were ineffective. Commands remained synchronous and independent process checks were clear, but absence of unrelated concurrent work is not proven.

## Verification

- Full strict CTest passed 26/26 before measurement.
- Main status ledger: 60/60 exit 0. Ablation/trace ledger: 52/52 exit 0.
- Analysis test, Python compilation, and no-excuse audit passed; Python LSP was unavailable by prior decision.
- `analysis.json` reports all 112 comparison manifests PASS, all 3,360 jobs conserved, and zero trace loss.
- `raw-result-sha256.txt` covers 115 raw result files including warmup and both calibrations. Top-level checksum audit passed.
- Manual surface: actual executable was launched through the public CLI for every condition, including successful release-aware configurations and separately observed trace-off unavailable fields.

## Results and limitations

- Early-phase misses: FIFO 50/150, static priority 35/150, batch EDF 30/150, per-job EDF 14/150, release-aware EDF 0/150, cost/slack 0/150. Every late-phase condition had 0/150 misses.
- Early worker order was FIFO `ABC`, static/EDF `BCA`, release-aware EDF `CBA`, and cost/slack `ACB`, each 50/50 groups. Per-job EDF mixed `ACB` 31/50 and `BCA` 19/50.
- Only the 0.5 ms lookahead ablation changed terminal counts: both release-aware methods had 18/90 misses. Estimate, guard and jitter ranges each remained 0/90 misses, a negative result.
- Release-aware EDF early had 62/150 estimate+guard exceedances and response p99 49.999 ms despite zero misses. Policy-dependent observed cost invalidates a general ranking or guarantee claim.
- Paired trace response-median deltas had mixed signs and median -63.137 us; positive trace overhead was not resolved.
- MODE_50W was unchanged and no GPU launched. Clock uncertainty, continuous thermal/frequency state, host isolation and independent result delivery remain unavailable.

## Handoff and sync

- Evidence: [run summary](../experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/summary.md), [manifest](../experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/manifest.json), [analysis](../experiments/2026-12-19/RUN-20261219-143500-SW03-RELEASE-AWARE-CPU-COMPARE/analysis.json).
- Lead should interpret terminal/order evidence with the admission and observed-cost confounds. Do not claim a general performance win, fixed-lookahead policy, normalized 0.8 result, WCET, or hard-real-time guarantee.
- Local evidence contains raw bundle argv/paths and remains NOT_SYNCED for lead sanitation/review. No private evidence was published, committed or pushed.
