# Project File Map

## Authority and overview

- `README.md` — current summary and links.
- `RT_MLIR_AGX_Orin_Unified_Project_Spec_v3.md` — authoritative scope and milestone gates; its original design-state header predates implementation and should be read with dated evidence.
- `AGENTS.md` — workspace, GPU, system-change, and publication rules.
- `docs/dossier/` — portable orientation, history, evidence, failures, and reproduction guide.
- `history/` — source-only commit patches, before/after snapshots, and checksums for portable code history.
- `log.md` — synchronized local copy of the latest GitHub handoff log plus the dated 2026-12-07 continuation entry; the remote branch remains authoritative.

## CUDA kernels and contracts

- `kernels/include/rtmlir/kernels.cuh` — tensor views, capacity declarations, ranges, validation/launch API.
- `kernels/reference/contracts.cpp` — dimensions/capacity/product/range/Grid Y checks and row partitions.
- `kernels/reference/vector_add.cu` — K0.
- `kernels/reference/gemm_naive.cu` — K1 correctness-oriented FP32 GEMM.
- `kernels/reference/gemm_tiled.cu` — K2 16×16 shared-memory baseline.
- `kernels/reference/gemm_rows_sliced.cu` — K3 naive output-row slices; full K reduction per slice.
- `kernels/reference/gemm_rows_tiled.cu` — tiled row-sliced comparison matched to K2.
- `kernels/tests/host_contracts.cpp` — GPU-free input, Grid Y, and row-partition tests.
- `kernels/tests/cuda_correctness.cpp` and `test_support.hpp` — opt-in GPU correctness harness and provisional CPU-reference tolerance.

## Runtime

- `runtime/include/rtmlir/runtime/serial_dispatcher.hpp`, `runtime/serial_dispatcher.cpp` — FIFO/fixed-priority one-in-flight queue and matching completion/failure tokens.
- `runtime/include/rtmlir/runtime/logical_replay.hpp`, `runtime/logical_replay.cpp` — deterministic unitless logical-time replay, not hardware timing.
- `runtime/include/rtmlir/runtime/cuda_completion.hpp`, `runtime/cuda_completion.cpp` — CUDA event ownership/query and observed completion-to-dispatcher transition.
- `runtime/tests/scheduler_tests.cpp` — host scheduler semantics.
- `runtime/tests/cuda_completion_tests.cpp` — host completion-state and stale/error transition tests.
- `runtime/tests/cuda_completion_gpu_tests.cpp` — explicit one-vector GPU completion smoke.
- `runtime/tests/scheduler_gpu_experiment.cpp`, `scheduler_gpu_trial.cpp`, `scheduler_gpu_trial.hpp`, `priority_stream_trial.cpp` — opt-in four-baseline HP/LP trace runner; not part of default CTest.
- `runtime/tests/gpu_trial_support.hpp`, `gpu_trial_support.cpp` — shared test-only GEMM device buffers and CUDA timing-event helpers.

## Build, platform, and design documents

- `CMakeLists.txt` — C++/CUDA libraries and executables; GPU integration executables are opt-in, not CTest entries.
- `containers/`, `docs/container_workflow.md` — host-specific container; CUDA host mount is read-only.
- `DEPENDENCIES.md`, `docs/PLATFORM_COMPAT.md`, `reports/environment_report.md` — dated environment and compatibility unknowns.
- `reports/feasibility.md`, `docs/implementation_decisions.md` — M0 conditional go and explicit decisions.
- `docs/M1_plan.md` — M1 source/test matrix and current exit gate state.
- `docs/problem_discovery_and_improvement.md` — issue→baseline→hypothesis→intervention→comparison method.
- `docs/related_work_matrix.md`, `docs/novelty_risk.md` — prior work and unproven novelty risks.
- `docs/advanced_algorithm_kernel_research_plan.md` — K4/DATS/SA-LLF/QAPS/SHMP proposals only.

## Dated reports

- `reports/m1_gpu_correctness_2026-12-07.md` — first bounded correctness run.
- `reports/m1_host_partition_invariants_2026-12-07.md` — exhaustive finite host partition sweep.
- `reports/m1_cuda_completion_adapter_2026-12-07.md` — host adapter stage; later superseded by device path report.
- `reports/m1_gpu_completion_and_correctness_2026-12-07.md` — later device query, completion smoke, and correctness run.
- `reports/m1_gpu_boundary_matrix_2026-12-07.md` — expanded tile/tail/slice matrix and four-tool sanitizer evidence.
- `reports/m1_scheduler_experiment_2026-12-07.md` — earlier two-policy pilot, metrics, errors, and limitations.
- `reports/m1_scheduler_gpu_raw_2026-12-07.csv` — six raw primary timing rows.
- `reports/m1_scheduler_4baseline_experiment_2026-12-07.md` — latest comparison including FIFO, host priority, CUDA priority streams, and fixed slicing.
- `reports/m1_scheduler_4baseline_raw_2026-12-07.csv` — twelve latest raw rows across four baselines.
- `reports/m1_scheduler_matrix_experiment_2026-12-07.md` — two-shape/two-release/five-repetition scheduler matrix and interpretation.
- `reports/m1_scheduler_matrix_raw_2026-12-07.csv` — all 80 per-cell observations.
- `reports/m1_scheduler_followup_20rep_2026-12-07.md` — pre-registered 20-repetition follow-up protocol, results, statistical limits, and reproduction details.
- `reports/m1_scheduler_matrix_followup_raw_2026-12-07.csv` — 320 clean per-cell observations from the follow-up.
- `reports/m1_scheduler_matrix_followup_stdout_2026-12-07.log` — full unedited runner stdout, including per-trial correctness confirmations and the CSV data section.
- `reports/m1_scheduler_followup_analysis.py` — executable DuckDB/NumPy checks and descriptive analysis for the 320-row data.
- `reports/m1_completion_boundary_trace_2026-12-07.md` — Nsight/CUPTI investigation and application-level completion-trace evidence/limits.
- `reports/m1_completion_boundary_trace_raw_2026-12-07.csv` — clean 70-event host-observed dispatch-boundary trace.
- `reports/m1_completion_boundary_trace_stdout_2026-12-07.log`, `reports/m1_completion_boundary_trace_stderr_2026-12-07.log` — full trace and output-validation transcripts.
- `reports/m1_completion_boundary_nsys_2026-12-07.nsys-rep` — one Nsight Systems 2026.3.1 CUDA activity report for the fixed-sliced trace scenario.
- `reports/m1_completion_boundary_nsys_gpu_trace_cuda_gpu_trace.csv`, `reports/m1_completion_boundary_nsys_api_cuda_api_sum.csv`, `reports/m1_completion_boundary_nsys_api_trace_cuda_api_trace.csv` — exported GPU kernel, CUDA API summary, and API correlation traces.
- `reports/m1_completion_boundary_nsys_cli_2026-12-07.log` — exact Nsight CLI invocation output.
- `reports/m1_kernel_implementation.md`, `reports/next_actions_after_review.md`, `reports/ai_review_brief.md`, `reports/ai_handoff_2026-12-06.md` — historical snapshots; consult the dossier for supersession notes.

## Excluded from portable publication

Do not copy `.git/`, `build/`, `.omo/`, CUDA binaries, container volumes, host model weights, credentials, or unrelated website files into the dossier. The current build output is reproducible/generated and should not be committed as source evidence.
