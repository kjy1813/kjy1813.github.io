# Session 20261218-081827-KST-SISYPHUS-AGX-CUDA-REVIEW-FIXES — CUDA evidence review corrections

- Start/end (KST, UTC+09:00): 2026-12-18 08:18:27–08:26:22 KST.
- Agent/platform/environment: Sisyphus-Junior (OpenCode) / Jetson AGX Orin / existing `ENV-20261218-075822-AGX-CUDA-TRT`.
- Task IDs/track: AGX-01 / CP-01 / COMMON review continuation.
- Status: REVIEW.
- Base commit/branch: `71fa73cdb71aa386cacc9cfc216a8ed3e4046c0e` / `sdv/SW-03-runtime`.
- Objective: address Oracle findings without changing the measured workload or claiming performance: portable published checksums, exact expected CUDA error, honored allocation-cleanup failure, and accurate host-reference wording.

## Changed paths

- `common-platform/tools/cuda_runtime_smoke.cu`
- `common-platform/README.md`
- `agent-records/experiments/2026-12-18/RUN-20261218-075822-AGX-CUDA-RUNTIME-SMOKE/`
- `agent-records/sessions/20261218-075822-KST-SISYPHUS-AGX-CUDA-SMOKE.md`
- `agent-records/sessions/20261218-081827-KST-SISYPHUS-AGX-CUDA-REVIEW-FIXES.md`
- `agent-records/sessions/README.md`
- `agent-records/experiments/README.md`
- `agent-records/handoff/LATEST.md`
- `BACKLOG.md`, `STATUS.md`, and `log.md`

## Actual work and observations

| Time KST | Action/command (sanitized) | Exit/outcome | Observation/evidence |
|---|---|---|---|
| 08:18 | Recorded review-fix continuation claim before source execution | 0 | Scope reserved only source failure handling and existing smoke evidence/tracking. |
| 08:19 | Changed expected-error branch to require `cudaErrorInvalidValue`; propagated first-allocation cleanup failure after second-allocation failure | source update | Unexpected CUDA success or a different error now exits 1; cleanup failure exits 2. |
| 08:19 | NVCC 13.2 compile with `-std=c++17 -arch=sm_87 -O2` to a temporary binary | 0 | Post-fix source SHA-256 `18bcb0c6...37f303`; local-only binary SHA-256 `add0b705...dc04d0`. |
| 08:20 | Actual kernel execution | 0 | 256 elements, 0 mismatches, output sum 1408, weighted sum 4375168, checksum 15914093750799126659. |
| 08:20 | `--exercise-error-path` | 0 | Exact observed code 1 equals `cudaErrorInvalidValue`; message `invalid argument`. |
| 08:20 | Unsupported option | 64 expected | Relative invocation emitted sanitized usage and did not hide malformed input as success. |
| 08:23 | Removed original and post-fix temporary binaries, verified both absent, then ran `sha256sum -c sha256sums.txt` from the run directory | 0; 6/6 OK | Ledger verified only five published run files plus relative project source; no local binary or absolute path was required. |

## Provenance correction

The original actual GPU observation remains recorded: source `f46c5f4f...dff39`, local-only binary `9a1f4c16...21265`, 256 elements, zero mismatches, sums 1408/4375168, checksum 15914093750799126659, kernel exit 0, error-path exit 0 and malformed CLI exit 64. The review-fix run uses source `18bcb0c6...37f303` and local-only binary `add0b705...dc04d0`; its result values and exits are the same. Manifest revision 2 retains both full hashes and the pre-review manifest hash `86ea1d5f...954ac`.

`sha256sums.txt` now contains only portable relative repository artifacts. Binary hashes are observations in `manifest.json`, labeled `LOCAL_ONLY`, and neither temporary binary exists after the audit. The host calculation is described as a deterministic reference, not an independent oracle.

## Verification and limits

- Actual post-fix CUDA compile, kernel, exact-error and malformed-CLI paths passed with the exits above.
- Portable checksum audit after binary removal: `build-run.log`, `manifest.json`, `review-fix-build-run.log`, `summary.md`, `tensorrt-native-inventory.txt`, and relative source all `OK`.
- Manifest parsed as JSON; repository whitespace and sensitive-path scans are final closeout gates.
- Final JSON parse, `git diff --check`, prohibited host/private-path scan and host-oracle wording scan passed; only sanitized temporary `/tmp/opencode` command history remains from the original run.
- `.cu` LSP remains unavailable; NVCC compilation is the source static gate.
- No benchmark, timing comparison, install, persistent environment, package, power, clock, kernel, network, CAN, vehicle, commit, push or merge action occurred.

## Handoff and sync

Lead should independently inspect source and revision-2 evidence, run the portable checksum command from the run directory, and commit/push only if accepted. Work remains NOT_SYNCED.
