---
layout: page
title: Uncertainty-Based Dynamic Action Chunking
permalink: /papers/shorten-chunking/
description: Manuscript, method overview, results, and reproduction notes for uncertainty-guided action chunking and candidate selection in edge VLA systems.
---

**Manuscript:** _Uncertainty-Based Dynamic Action Chunking and Candidate Selection for Efficient Edge VLA Inference_  
**PDF language:** Korean, with an English title and abstract  
**System:** GR00T N1.7 on NVIDIA Jetson AGX Orin; LIBERO benchmark

[Download the manuscript PDF](/assets/papers/shorten-chunking/shorten-chunking-edge-vla.pdf) · [Source-bundle notes](/assets/papers/shorten-chunking/code/README.txt) · [Back to papers](/papers/)

## Summary

The method joins two decisions that are often treated separately:

1. Estimate action uncertainty over a predicted horizon and choose how many actions to execute before requesting a fresh observation.
2. Cluster action candidates during denoising, retain a representative from the largest cluster, and reduce the candidate batch for the remaining denoising computation.

The manuscript reports a 94.2% success rate over 2,000 LIBERO episodes and a lower DiT latency for its TensorRT implementation. These are the manuscript's reported aggregates, not a claim that every suite, backend, or comparison was run under one identical protocol.

## Results and interpretation

The later experiment handoff records two distinct result groups:

**LIBERO-10 v6, TensorRT:** 447 / 500 successes (89.4%). The comparison matched Fixed h=16 and Adaptive-maxdiff on the same task/state cohort. Shorten-Chunk versus Fixed had exact McNemar _p_ = 0.105, so the observed difference is not statistically conclusive.

**LIBERO-Spatial, Object, and Goal, PyTorch:** 1,437 / 1,500 successes (95.8%). These matched-state results used historical N1.7 AAC roots from separate campaigns, so runtime conditions were not paired. The pooled exact McNemar _p_ = 0.050251 is descriptive, slightly above 0.05, and was not multiplicity-adjusted.

The 94.2% figure in the manuscript is consistent with 1,884 successes out of the combined 2,000 Shorten-Chunk episodes, but that total combines the three-suite PyTorch follow-up with the separate LIBERO-10 TensorRT campaign. It should not be presented as a single homogeneous or thermally controlled experiment.

The manuscript also reports a 24.0% DiT latency reduction. Treat that as a result reported in the manuscript: the later handoff distinguishes TensorRT synchronized policy-wrapper timings from PyTorch module-level DiT timings, and those metrics are not interchangeable. In LIBERO-10 v6, Shorten-Chunk had lower per-call synchronized policy-wrapper p50 than Fixed (350.369 ms vs. 369.019 ms), but a higher episode-summed policy-wrapper p50 (6.691 s vs. 5.914 s) because it made more policy calls. The latter is not full simulator wall-clock time.

## Method at a glance

- Generated action horizon: `H = 40`
- Candidate count: `S = 8`
- Denoising steps: `K = 4`
- Action execution prefix: `h`, bounded to 8–16 for the adaptive method
- Candidate schedule for Shorten-Chunk: `(8, 8, 8, 1)`; this is an internal denoising batch schedule, not the action prefix&nbsp;`h`
- Candidate selection: largest connected component under the configured distance threshold, then the actual candidate nearest its centroid
- Horizon decision: compute prefix means of total entropy, locate the first maximal adjacent increase, apply the configured safety margin, and clamp the result to the supported range

The experiment handoff describes the LIBERO-10 v6 Shorten-Chunk arm as combining intermediate adaptive horizon selection and candidate pruning. Its outcome therefore does not isolate the causal effect of either component on its own.

## Reproduction materials

The code folder contains selected algorithm source snapshots and an Apache-2.0 license notice. They are not a standalone campaign runner. Full reproduction requires the matching AISA-VLA project, the pinned Isaac-GR00T integration, compatible LIBERO assets, suite-specific checkpoints, and the relevant PyTorch or TensorRT runtime. Checkpoints, raw rollout artifacts, and container images are not distributed here.

The campaign notes record the LIBERO-10 v6 setup as TensorRT 10.16.2.10 with observed GPU/EMC clock stability as the eligibility criterion. Temperature was recorded but not used for eligibility, no block met the earlier 3°C thermal-reference criterion, and CPU frequency could vary. Do not describe the comparison as thermally controlled.

[Download the manuscript PDF](/assets/papers/shorten-chunking/shorten-chunking-edge-vla.pdf) · [Adaptive horizon source](/assets/papers/shorten-chunking/code/adaptive_maxdiff.py) · [Largest-cluster source](/assets/papers/shorten-chunking/code/n1d7_largest_cluster.py) · [Schedule code](/assets/papers/shorten-chunking/code/n1d7_dynamic_selection.py)
