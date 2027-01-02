# Erratum rev-001

This revision supersedes only the compute logical-byte derivation and the interpretation of profiler kernel interval union in the v1 report. The preregistration, all original `raw/` evidence, and the v1 report remain unchanged. Byte-identical v1 snapshots are retained beside this erratum.

## Corrected compute logical bytes

`compute_kernel` launches 256 blocks of 256 threads. The 65,536 participating threads each perform one indexed 4-byte float read and one 4-byte float write. The work parameter controls arithmetic repetitions between those accesses; it does not repeat the memory accesses.

Therefore every compute condition has:

- logical bytes per kernel: `256 * 256 * (4 + 4) = 524,288`
- logical bytes per 12-kernel condition: `524,288 * 12 = 6,291,456`

The v1 values, 33,554,432 bytes per kernel and 402,653,184 bytes per condition, were 64 times too high because they used both full 16 MiB allocations instead of the elements touched by the launched threads. Memory-mode logical-byte values are unchanged. All logical-byte values describe algorithmic accesses, not measured physical DRAM traffic.

## Corrected profiler interpretation

The v2 metric is `profiler_on_target_process_traced_kernel_duty_percent`, not device busy time or GPU-wide utilization. For each condition, the analyzer:

1. Selects the `runtime_contention_gpu` process and the exact expected compute or memory kernel name.
2. Requires exactly 12 rows on device 0 with 256x256 launch geometry and one context and stream.
3. Defines the observation window as `[first selected kernel start, first start + 12 * 20 ms)`.
4. Requires every selected kernel start inside that window, clips interval ends at the window end, merges half-open intervals, and divides their union by 240 ms.
5. Fails closed on target process, name, device, geometry, count, context, stream, interval, or window mismatch. Completely unrelated process-and-kernel rows are excluded and counted.

The eight archived captures each passed with 12 selected rows and zero unrelated rows. The duty ratios are numerically unchanged because the v1 captures happened to contain only the intended rows and no interval crossed the observation-window end. The claim boundary is materially narrower and now auditable.

## Sanitized evidence

`gpu-analysis-v2.json` records corrected totals, target-process duty ratios, profiler artifact checksums, process basename, device, and exclusion counts. `kernel-traces/*.csv` contains 12 rows per condition with kernel identity and launch geometry. Timestamps are relative to the condition window; raw process IDs are omitted, and context and stream IDs are remapped to condition-local zero-based indices.

The source used for the derivation is `sdv-integration/tools/runtime_contention_gpu.cu`, SHA-256 `157f5531bbe95e3d386570decf58b1df69fbb9006e4e07644400cfca9068e57b`.

## Preserved v1 checksums

| Artifact | SHA-256 |
| --- | --- |
| `preregistration.json` | `42c674f031b3522cebf6a808f8b480df20d4c21acc63014ce6748536cf750de6` |
| `gpu-analysis.json` | `d86baaed1912a6f47118bdd15b726bd5072add291e1531f0dc7f30718bf02c7d` |
| `cpu-analysis.json` | `80d7c6221126c56cc55a55d563447f7cf6b4c843c44bd1e7d45f1b477d967324` |
| `summary.md` | `df0b1da9e64afc8ae702b8d1fc84819800168d834db2ab2c2a492bdb41a98fa7` |
| `manifest.json` | `2f5a59788b45f6cbbb859b364a26b1cda2551b73be6817903fd1f4ece9277b99` |
| v1 `analyze_calibration.py` | `d718ba74371436ef12406e8bc3741647fdd2a58e2ad87b22d88ee7d04c62f6e2` |
| v1 `test_analyze_calibration.py` | `701e2183fe2b5b042a540dab0a779f8c7f6f3ed636232f0d0f8d7e61b6a550c0` |

## Reproduction

No workload or GPU command is required. With the original local-only profiler directory available:

```sh
uv run --offline analyze_calibration.py . LOCAL_PROFILE_DIR corrections/rev-001/gpu-analysis-v2.json
uv run --offline -m pytest test_analyze_calibration.py
```

This correction does not establish GPU-wide utilization, physical DRAM traffic, profiler overhead, cross-clock alignment, thermal stability, CPU/GPU overlap, or causal interference.
