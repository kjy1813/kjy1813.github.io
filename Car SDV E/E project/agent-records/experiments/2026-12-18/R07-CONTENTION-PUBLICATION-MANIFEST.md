# R-07 public evidence manifest

Created 2026-12-19 for public synchronization of the three 2026-12-18 R-07 campaigns. Original run files remain unchanged. This manifest records the publication boundary; it does not replace the campaign manifests or correction records.

## Published evidence

- `RUN-20261218-105442-R07-AGX-CPU-GPU-CONTENTION-PILOT`: 49 files, including the exploratory raw results, original invalid interpretation, append-only correction, and failure records. The complete run manifest SHA-256 is `26bdae9eae84193d251b7d1850e2fa7468a96371dd34f01a661eacc2377f1457`.
- `RUN-20261218-115127-R07-CONTROLLED-REPEATED`: 249 files, including preregistration, protocol, safe numeric CSV traces, analyses, the failed GPU-memory gate, and summary. The complete local run manifest SHA-256 is `de92715341813aff555d4f7426135f6fb1bfb475b7fc576b7220a429c08f55c8` and retains hashes for every included and local-only run artifact.
- `RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE`: 255 files, including preregistration, protocol, safe numeric CPU/GPU/telemetry traces, original summary and analyzer, correction notice, correction tests/analyzer, checksums, and retraction narrative. The complete local run manifest SHA-256 is `8f2ff7210c8cb4631ea8f376f16760bd93a263a4d3d01a291b51f78c3c47a7a4` and retains hashes for every original campaign artifact.

The published correction explicitly supersedes the original 8/8 GPU-memory and 2/8 GPU-compute execution-overlap claims. Original failures and the flawed interpretation remain visible; no raw result was rewritten or deleted to improve the outcome.

## Local-only originals

The following originals are intentionally not published because this repository is public:

- Controlled campaign: 128 files, exactly 32 each of `data/*/commands.json`, `data/*/cpu-bundle/config.json`, `data/*/cpu-bundle/manifest.json`, and `data/*/cpu.stderr.log`. They contain private absolute workspace/build/output paths. Their individual hashes remain in the complete run manifest above.
- Profiled baseline: the same 128 operational files for the same reason. Their individual hashes remain in the complete run manifest above.
- Profiled baseline binary report: `profiler/RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE-nsys.nsys-rep`, 683,329 bytes, SHA-256 `2ba01410cd6854f889ae272b40bdf45eebfa38fd7fa4e90162cd9a8cab53d978`.
- Profiled baseline SQLite export: `profiler/RUN-20261218-122021-R07-GPU-CONTENTION-BASELINE-nsys.sqlite`, 1,683,456 bytes, SHA-256 `5d588fbdb6da6789d318efd1e28f3495730d3f0960b58c690a1cd8d6cbe28118`.
- Profiled CUDA API export: `profiler/cuda-api_cuda_api_trace.csv`, SHA-256 `9c6fbe121626ec4e22762765b598cfc36ef1da0439b190d4706cb24b79d7a674`; it includes process and thread IDs.
- Profiled CUDA GPU export: `profiler/cuda-gpu_cuda_gpu_trace.csv`, SHA-256 `68bd4ac5df87e53e681a1dc515485f5e6ff375c20c1880040dfedc01cb06ad6e`; it is retained with the excluded profiler set rather than detached from its provenance.
- Original overlap JSON: `overlap-analysis.json`, SHA-256 `ca403be8fbe9c9023a27f32687c1fcc27bab634522e8b51a64e0cea38210486d`; it includes profiler process IDs. Its flawed claims remain published in `summary.md` and are explicitly retracted by `LATEST-CORRECTION.md` and `corrections/rev-001/README.md`.
- Corrected detailed JSON: `corrections/rev-001/corrected-analysis.json`, SHA-256 `e913fb9a8eb2277b4553671ca7f4ccec874efce1dad1b6b8ac0898f8a1ba1168`; it includes profiler process IDs.
- Corrected per-launch trace: `corrections/rev-001/per-launch-bounds.csv`, SHA-256 `d726056453fc970cf98106136180a0e35e88e3b73eb1b29a03b158939e3dd74d`; it includes GPU process IDs. The sanitized aggregate conclusions and assumptions are published in the correction README.
- Original profiled-baseline session: `agent-records/sessions/20261218-122021-KST-SISYPHUS-R07-GPU-CONTENTION-BASELINE.md`, SHA-256 `542d64625f7be3d84738eb003991420dfd10b9703d3f609ecc03861546bc8d25`; it includes private temporary paths. The public run summary, correction session, and project log preserve its commands, outcomes, failures, and retraction without those paths.
- Seven `sdv-integration/**/__pycache__/*.pyc` files are generated caches and are not evidence.

The baseline append-only evidence manifest SHA-256 is `8f60326929cb66dd2b89541b943c42ea6b3aff84bd602ef79bf561b93bcb4573`; it records the profiler hashes and raw counts. The correction checksum list SHA-256 is `1f7d9290c7d6273f8c4e43bbc6aaaf041d555d7204e4937480ca34fa5dcc4b52` and remains published.

## Privacy and integrity review

- Secret-pattern scan found no private keys, GitHub tokens, AWS access keys, bearer tokens, or password assignments in the three run trees.
- The two Nsight binary containers were inspected rather than inferred from their extensions. They embed a local username, absolute workspace and temporary paths, profiler session identifiers, process identifiers, command lines, process/thread metadata, and environment metadata.
- No excluded original was edited, sanitized in place, deleted, or moved. Public files are the existing safe originals plus this boundary manifest.
