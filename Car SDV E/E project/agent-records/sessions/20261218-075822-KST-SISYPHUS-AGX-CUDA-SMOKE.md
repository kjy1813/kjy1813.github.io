# Session 20261218-075822-KST-SISYPHUS-AGX-CUDA-SMOKE — CUDA kernel correctness smoke

- Start/end (KST, UTC+09:00): 2026-12-18 07:58:22–08:07:10 KST.
- Agent/platform/environment: Sisyphus-Junior (OpenCode) / Jetson AGX Orin / `ENV-20261218-075822-AGX-CUDA-TRT`.
- Task IDs/track: AGX-01 / CP-01 / COMMON.
- Status: REVIEW.
- Base commit/branch: `71fa73cdb71aa386cacc9cfc216a8ed3e4046c0e` / `sdv/SW-03-runtime`.
- Source changes: standalone CUDA smoke, common-platform reproduction docs, sanitized environment/run/session/tracking records; uncommitted and NOT_SYNCED.
- Objective: prove one minimal `sm_87` CUDA kernel actually executes with deterministic host/device correctness and explicit CUDA error handling, without a benchmark or system change; inventory native TensorRT runtime/development availability separately.

Touched project paths at closeout:
- `common-platform/tools/cuda_runtime_smoke.cu`
- `common-platform/README.md`
- `agent-records/experiments/2026-12-18/RUN-20261218-075822-AGX-CUDA-RUNTIME-SMOKE/`
- `agent-records/environment/ENV-20261218-075822-AGX-CUDA-TRT.md`
- `agent-records/environment/README.md`
- `agent-records/sessions/20261218-075822-KST-SISYPHUS-AGX-CUDA-SMOKE.md`
- `agent-records/sessions/README.md`
- `agent-records/experiments/README.md`
- `agent-records/handoff/LATEST.md`
- `BACKLOG.md`, `STATUS.md`, and `log.md`

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit/outcome | Observation/evidence |
|---|---|---|---|
| 07:58 | Recorded bounded claim in `BACKLOG.md` at clean base `71fa73c` | 0 | Scope excludes installs, settings, performance comparisons, TensorRT inference and repository binaries. |
| 07:59 | Read installed CUDA 13.2 declarations for `cudaMalloc`, `cudaMemcpy`, `cudaFree`, `cudaGetLastError`, `cudaDeviceSynchronize` and copy directions | 0 | Source uses the installed API declarations; external NVIDIA memory docs were 13.5 and are disclosed as a version-mismatched reference. |
| 08:00 | Compile exact source with `/usr/local/cuda-13.2/bin/nvcc -std=c++17 -arch=sm_87 -O2` to `/tmp/opencode` | 0 | NVCC 13.2 V13.2.86; source and binary hashes archived. |
| 08:00 | Run kernel and deterministic host reference | 0 | 256 elements, 0 mismatches, sum 1408, weighted sum 4375168, matching checksum 15914093750799126659. |
| 08:01 | Run intentional invalid CUDA call, invalid CLI and help | 0, 64 expected, 0 | CUDA invalid-argument error was recognized; unsupported option was not hidden as success. |
| 08:01 | Query native TensorRT packages, libraries, headers and `trtexec` | runtime query 0; dev/tool lookup unavailable | Runtime 10.16.2 present; native headers/dev package/trtexec not found; no inference attempted. |
| 08:07 | Validate all archived SHA-256 entries, manifest JSON and repository whitespace | 0 | Six checksum targets passed; JSON parsed; `git diff --check` was clean. |

## Technical decisions and alternatives

The utility uses one block of 256 threads and integer arithmetic so every copied-back value has a deterministic host reference. It checks allocation, both copy directions, launch status, device synchronization and both frees. Aggregate sum, weighted sum and a value-wise 64-bit checksum make the archived output compact while the element-by-element comparison remains authoritative. No CMake integration or repository binary was added because this smoke targets the already installed CUDA compiler directly and must stay isolated from unrelated builds.

## Problems and failed attempts

An `ldconfig -p` filter attempt failed because `rg` is unavailable in the command environment. It made no change and was replaced with direct file discovery, package queries and symlink resolution. The failure is unrelated to CUDA execution. The native TensorRT development surface remained unavailable; this was preserved as an inventory result rather than installing packages or fabricating inference.

## Verification

- Compile exit 0; kernel run exit 0 with 256/256 values correct.
- Intentional CUDA API error recognized as code 1; test exit 0 means the expected failure was observed, not suppressed.
- Invalid CLI exit 64 and help exit 0.
- JSON manifest validation and repository whitespace checks are recorded during closeout.
- `.cu` and Markdown LSP diagnostics were attempted, but no servers are configured for those extensions; NVCC compilation is the source static gate.

## Results and limitations

This session establishes minimal CUDA kernel execution and deterministic correctness on the AGX runtime at the recorded source/build hashes. It does not establish performance, sustained operation, concurrency behavior, thermal stability, production suitability, TensorRT readiness, or inference. The native TensorRT runtime shared libraries exist at 10.16.2, while headers and `trtexec` were not found; Python modules are neither required nor used as evidence for that C++ inventory.

No package install, persistent environment, power, clock, kernel, system, network, CAN, real-vehicle or concurrent benchmark action occurred.

## Handoff and sync

Lead should inspect the exact source and evidence, reproduce using the documented command if desired, and commit/push only after validation. Current status is NOT_SYNCED; no commit, push or PR action was performed by request.
