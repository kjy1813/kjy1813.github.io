# RT-MLIR Project Dossier

**Dossier revision:** 2026-12-07 KST

**Canonical source tree:** `/home/junyeong/sig_project/`

**Target:** NVIDIA Jetson AGX Orin Developer Kit; exact module SKU/P-number is not recorded.

**Status:** M0 feasibility artifacts exist; the bounded M1 hand-written CUDA/scheduling reproduction gate is met for the encoded fixtures and one profiled trace scenario. AISA impact and broader generalization remain unknown; M2+ are not started.

This dossier is the portable orientation for a new reader, researcher, or coding agent. It records what was intended, what code exists, what was run, what failed, and what is still unknown. It does not replace the unified specification or raw reports.

## Start here

1. [`../../README.md`](../../README.md) — short project summary and current state.
2. [`../../RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md`](../../RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md) — scope and authoritative milestone/acceptance gates.
3. [`evidence_ledger.md`](evidence_ledger.md) — implemented/host-tested/GPU-tested/sanitized/profiled/unverified separation.
4. [`project_history.md`](project_history.md) — dated decisions and development sequence.
5. [`failures_and_open_questions.md`](failures_and_open_questions.md) — failed commands, corrected mistakes, negative results, and unresolved risks.
6. [`reproduction.md`](reproduction.md) — build and test commands, expected surfaces, device dependencies, and limitations.
7. [`file_map.md`](file_map.md) — source/document/artifact map and historical-document interpretation.

## Research question

Can an MLIR legality-aware transformation generate independent GPU output slices, and can a C++ runtime choose the next slice at observed CUDA completion boundaries so that high-priority response improves without unacceptable low-priority throughput loss?

This is a hypothesis, not an established contribution. CUDA stream priority is a scheduling hint and is not in-flight preemption. No WCET, hard-real-time, certification, novelty, or general performance-improvement claim is supported.

## Current project in one page

- K0 vector add, K1 naive GEMM, K2 16×16 tiled GEMM, K3 full-K output-row slicing, and a matched tiled row-sliced baseline are implemented as hand-written CUDA references.
- Host contracts validate dimensions, declared element capacities, fixed `sm_87` Grid Y bounds, row ranges, and generated row partitions.
- The C++ `SerialDispatcher` supports FIFO/fixed-priority one-in-flight request selection. The logical replay is a unitless host model and is not hardware evidence.
- A CUDA completion event adapter records and polls stream events; the opt-in GPU experiment connects event completion to the dispatcher.
- Encoded K0–K3 GPU correctness cases passed on the AGX Orin. Four Compute Sanitizer modes passed for the expanded correctness harness and an earlier scheduler runner. The four-policy HP/LP matrix has a pre-registered 20-repetition follow-up (320 rows) over two LP shapes and two release offsets; output checks passed, but the 320-trial matrix was not run under Sanitizer. One host event trace plus one Nsight Systems 2026.3.1 CUDA timeline show HP dispatch/kernel execution between LP slices for a fixed-sliced case. Results are workload-dependent and slicing incurs a clear stream-span cost.
- Nsight Systems 2025.6.3 refused the CUDA 13.2 pairing; a matching JetPack 7.2.1/L4T 39.2.1 Nsight 2026.3.1 CLI was extracted under `/tmp` without installing packages and collected one `.nsys-rep` trace. AISA-side impact was not measured.
- The compiler contribution does not exist yet: no MLIR pass, legality analysis, generated IR, emitted compiler binary, or compiler-generated GPU kernel is present.
- PREEMPT_RT, AUTOSAR Adaptive, and SPE/FreeRTOS implementation is deferred until Core gates pass. Their compatibility, licensing, support, and recovery paths remain open.

## Evidence vocabulary

Use these labels precisely:

| Label | Meaning |
|---|---|
| Source-present | The implementation exists in the repository; behavior is not implied. |
| Host-built | CMake/Ninja compiled it in the project container. |
| Host-tested | CPU-only tests exercised the stated contracts/state transitions. |
| GPU-tested | The stated fixture ran on the target GPU in a dated run. |
| Sanitized | The stated binary/fixtures ran under a named Compute Sanitizer tool. |
| Profiled | A profiler collected a valid trace. The current M1 experiment is **not** profiled. |
| Exploratory measurement | Small raw run with limited repetitions; not a general effect estimate. |
| Unverified | No corresponding direct evidence exists. |

Older dated reports are intentionally preserved. Their “not run” statements describe their own snapshot, not a current status claim. Use the later dated reports linked in [`evidence_ledger.md`](evidence_ledger.md) for subsequent evidence.
