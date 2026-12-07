# Novelty Risk (M0)

## Current claim status

**No novelty claim is established.** The specification's proposed combination—legality-aware MLIR output slicing, profile-calibrated cost metadata, and deadline/queue-aware CUDA dispatch—is a research hypothesis. Terminology such as “first,” “novel,” or “state-of-the-art” is not justified by this initial review.

## Risk register

| Risk | Level | Why | Evidence needed to reduce risk |
|---|---|---|---|
| Slice-boundary runtime scheduling is not new by itself | Critical | RTSS 2025 already splits embedded DNN inference into sequential chunks and schedules at chunk boundaries | Compare assumptions, granularity, APIs, analysis, and exact control at a code/algorithm level; reproduce the closest feasible baseline |
| Compiler + scheduler partitioning is already established | High | Quilt combines compiler partitioning and multi-tenant scheduling; RTInfer co-optimizes variants and concurrent schedules | Read their full methods and implementation; do not assume “MLIR-based” from an abstract that says compiler |
| GPU interference-aware priorities are established | High | Orion schedules client operators using profiling/resource demand; REEF handles preemption and best-effort padding | Identify which mechanism RT-MLIR adds beyond operator-level dispatch and quantify against the strongest comparable method |
| “MLIR generates GPU kernels” could be overstated | Critical | Current machine has no MLIR toolchain; CUDA prototype is not compiler codegen | Show C++ MLIR pass, meaningful IR rewrite, generated launch boundaries, GPU binary, runtime execution, FileCheck, numerical correctness |
| Runtime adaptive slicing could be confused with static plan selection | High | Spec distinguishes preselected variants from progress-aware remaining-output resizing | Keep M3 base terminology to profile-guided variant preselection + boundary scheduling; claim dynamic resizing only after cursor/invariant implementation and tests |
| Benchmark advantage could be baseline-induced | High | Naive GEMM and serialized-only execution can make slicing look artificially favorable | Include optimized tiled CUDA, cuBLAS, stream priority, controlled concurrency (1/2/4), fixed slices and same arrival traces; report negative cases |

## Safer contribution framing pending evidence

“We investigate whether an MLIR pass can generate legality-checked, independently launchable output-region variants for GEMM, and whether a profiled C++ dispatcher can improve measured high-priority tail response under explicit low-priority throughput constraints on AGX Orin.”

This is a proposed question, not a result. Full-paper related-work review, implementation, and measurements are prerequisites for any stronger claim.
