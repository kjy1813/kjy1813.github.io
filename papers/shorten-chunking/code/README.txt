Selected algorithm source snapshots for:
“Uncertainty-Based Dynamic Action Chunking and Candidate Selection for Efficient Edge VLA Inference”

Included files
--------------
- adaptive_maxdiff.py: H=40 entropy prefix-mean/max-difference horizon selection.
- n1d7_largest_cluster.py: deterministic largest-cluster selection and actual centroid-nearest representative.
- n1d7_dynamic_selection.py: N1.7 survivor-selection and denoising-schedule logic.
- LICENSE: Apache License 2.0 from the AISA-VLA source project.

These source snapshots were copied from the AISA-VLA working tree. They are provided for inspection and are not a standalone or complete reproduction package. In particular, the modules depend on other AISA-VLA package modules; full campaign reproduction additionally requires the pinned Isaac-GR00T integration, LIBERO assets, compatible checkpoints, and the matching PyTorch or TensorRT environment. No checkpoints or raw rollout data are included.

The TensorRT LIBERO-10 campaign and the PyTorch three-suite follow-up are separate campaigns with distinct timing boundaries. Do not pool their latency measurements as if they came from the same backend or protocol.
