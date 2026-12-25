# SW-03 comparison correction revision 1

Created 2026-12-19 KST after Oracle review. This is append-only post-hoc reanalysis. No performance process, workload, install, setting change, commit, or push occurred. Original raw files, logs, thresholds, `analysis.json`, `summary.md`, `analyze.py`, and `test_analyze.py` remain unchanged. `manifest.v1.json` preserves the original top-level manifest.

## Superseded interpretation

- Dequeue and worker-start share the same retained timestamp. Their zero delta is not a measured scheduler-decision overhead. Revision 1 reports the recorded zero interval separately and sets `decision_overhead_ns` to null.
- Policy-dependent handler costs prevent a causal policy ranking. The observed terminal/order differences remain descriptive only.
- Pooled job p99 is diagnostic. Repetitions, not pooled jobs, are independent; p99 is neither a confidence bound nor WCET.
- Zero misses do not mean equal behavior. Cost/slack estimate 0.8 produced `ACB` for 30/30 groups, while estimate 1.2 produced `CBA` for 30/30 groups.
- The 0.5 ms lookahead result is one tested endpoint using perfect, finite, known forecasts. It does not establish a general lookahead law or behavior with forecast error, missing jobs, or an unbounded horizon.
- Trace-off queue high-water is unavailable and remains null, not zero.
- The completion-rate field is explicitly `completed_rows_per_second_over_release_to_final_completion_drain`; it includes finite drain and counts only rows with retained completion timestamps.

## Strict validation correction

Revision 1 expands expected `(run_id, task_id, sequence)` keys from every normalized task graph and repetition. For each of 112 retained runs it requires configured count = expanded key count = observed row count = unique observed key count, exact expected/observed key-set equality, and an allowed terminal status. It also requires each embedded normalized config to equal its `config.json`, validates config/result SHA-256, and compares semantic configs across repetitions after excluding only run identity and output paths.

All 112 runs pass these checks. Expected, observed, and unique job counts are each 3,360. This replaces v1's tautology `len(rows) == sum(Counter(row.terminal))`.

## Headline task C results

Response p99 uses the preregistered sorted floor index. Pooled condition p99 is included only as a diagnostic comparator.

| Condition | Task C misses / 50 | Task C response p99 ns | Task C handler p99 ns | Pooled response p99 ns, diagnostic |
|---|---:|---:|---:|---:|
| FIFO early | 50 | 36,258,750 | 10,510,699 | 36,181,132 |
| Static priority early | 35 | 28,316,937 | 10,504,619 | 37,160,369 |
| Batch EDF early | 30 | 28,370,231 | 10,504,907 | 37,231,347 |
| Per-job EDF early | 14 | 28,339,536 | 11,264,884 | 37,275,143 |
| Release-aware EDF early | 0 | 14,274,338 | 14,111,035 | 49,999,056 |
| Cost/slack early | 0 | 17,873,700 | 10,483,403 | 37,222,903 |
| FIFO late | 0 | 22,251,417 | 10,482,251 | 26,740,115 |
| Static priority late | 0 | 16,483,279 | 11,261,269 | 39,793,942 |
| Batch EDF late | 0 | 14,540,191 | 10,497,803 | 37,223,907 |
| Per-job EDF late | 0 | 22,049,212 | 10,492,619 | 37,127,483 |
| Release-aware EDF late | 0 | 14,381,210 | 10,505,931 | 37,252,226 |
| Cost/slack late | 0 | 14,848,439 | 10,502,444 | 37,256,613 |

Task C carries every main-condition miss, so its miss count equals each condition's total miss count in these retained rows. This is an observed fixture property, not a general scheduler property.

## Ablations and trace control

- Cost/slack estimate 0.8: 0/90 misses, `ACB` 30/30.
- Cost/slack estimate 1.2: 0/90 misses, `CBA` 30/30.
- Other tested estimate/guard/jitter endpoints also had zero misses but must be interpreted with their recorded order and cost distributions, not as behavioral equivalence.
- Both 0.5 ms lookahead endpoints had 18/90 misses and `BCA` 30/30 under perfect finite forecasts.
- Trace on/off each had 30 misses across five runs. Trace-off high-water, stage timestamps, and ready-idle remain unavailable. Mixed paired medians do not establish tracing overhead.

## Source provenance

All 12 paths in the original `source-sha256.txt` still matched their recorded hashes before correction. `source-snapshot/` preserves exactly those bytes and `source-snapshot-sha256.txt` restates their hashes. This is a hash-matched recorded source subset, not a complete rebuildable source tree: CMake files, all transitive headers, tool binaries, and full dirty-tree state were not captured by the original ledger.

## Reproduction

From this directory:

```sh
uv run --offline test_analysis_core.py
uv run --offline test_retained_analysis.py
uv run --offline analyze_correction.py > corrected-analysis.json
sha256sum --check sha256sums.txt
```

Expected: tests exit 0; every condition reports strict identity/config/result validation true; trace-off queue high-water is null; correction checksums pass.
