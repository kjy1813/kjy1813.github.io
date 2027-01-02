# R-07 pilot validity correction revision 1

This append-only correction supersedes the original acceptance interpretation, not the original bytes. The original manifest SHA-256 was `89cdfd3f64bdd3995ee60d9bea4556913b00912648e9c5cabaa59c0ea0fde3ed`. Every raw/config/log hash in `raw-sha256.json` still matches the preserved artifact. No workload was rerun.

Strict reanalysis validates exact CPU identities `A/B/C x 0..29`, recognized terminal statuses, exact GPU sequences `0..159`, `COMPLETE` status, and each condition's emitted GPU configuration. Those integrity checks pass. They do not establish concurrent device execution.

The former `submit_start_ns..sync_end_ns` “overlap” is only a host-clock slot-lifetime intersection. It includes host bookkeeping and synchronization wait. CUDA events provide device durations in a separate clock domain and cannot supply absolute device intervals on the host monotonic timeline. Device execution overlap is therefore `UNPROVEN`.

The configured period is 2.5 ms, but achieved host release cadence differs by condition. Host-control achieved 400.018 Hz, GPU-compute 400.014 Hz, and GPU-memory 298.740 Hz. GPU-memory accumulated 12,253,454,610 ns release lateness, reached 134,838,302 ns maximum lateness, and had 158 releases more than one period late.

The `tegrastats` logs have wall-clock text but no captured monotonic sample timestamps or exact CPU-active window. Their full collector lifetimes include unmatched tails. Values remain raw external context only; condition comparison is unavailable.
