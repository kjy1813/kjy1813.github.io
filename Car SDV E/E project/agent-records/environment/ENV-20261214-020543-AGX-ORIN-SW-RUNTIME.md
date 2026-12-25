# Environment snapshot — ENV-20261214-020543-AGX-ORIN-SW-RUNTIME

- Observation time (KST): 2026-12-14 02:05:45–02:05:47 (point-in-time sample before SW runtime CPU measurements)
- Actor / task / branch: Hephaestus (OpenCode) / SW-03 runtime CPU workload baseline / `sdv/SW-03-runtime`
- Source commit: `6baac0727173b0e3387576e26bef30d84d1e376a`
- Platform: NVIDIA Jetson AGX Orin Developer Kit; device-tree model confirmed; board revision remains unknown.
- OS / kernel / L4T / JetPack: Ubuntu 24.04.4; Linux `6.8.12-1021-tegra`; L4T R39.2.1; exact JetPack version remains unconfirmed.
- Architecture / CPUs / memory: aarch64; 12 online CPUs (0–11); tegrastats reported RAM `6293/62878 MB` then `5133/62878 MB`.
- Toolchain: GCC/G++ 13.3.0; workspace-local CMake/CTest 3.28.3 and Ninja 1.11.1. CUDA/TensorRT not used in the measured CPU workload.
- Power / clocks / thermal: read-only `nvpmodel -q` reported MODE_50W. No clocks/power settings changed. `tegrastats` showed CPU core 2 at 100%/1497 MHz in the first sample, while CPUs 8–11 were near idle at 729 MHz; CPU temperature was 46.3–46.4°C, GR3D 0%. This is a point sample, not sustained thermal characterization.
- Affinity: shell allowed CPUs 0–11; benchmark processes were restricted with `taskset -c 8-11` to reduce interference from the busy core 2. Frequency scaling remained enabled/unlocked.
- Commands / outcomes: `nvpmodel -q` exit 0; `taskset -pc $$` exit 0; `getconf _NPROCESSORS_ONLN` exit 0; `timeout 3s tegrastats --interval 1000` yielded two samples and exit 124 because the deliberate timeout stopped the continuous sampler.
- Environment changes: none. No package installation, persistent affinity change, power/clock change, network configuration or physical CAN action.
- Limitations: exact JetPack release, board revision, per-core thermal history, workload-time CPU/GPU/EMC trace, and synchronized process clocks were not measured in this snapshot.
