# Latest correction

The original overlap interpretation is superseded by [correction revision 1](corrections/rev-001/README.md). The original raw data, profiler exports, `summary.md`, `analyze_overlap.py`, and `overlap-analysis.json` remain byte-for-byte preserved for audit.

Corrected disposition: controls and fixed cadence passed, but actual CPU/GPU execution overlap is **UNPROVEN**. The preregistered scheduler-record gate did not pass because no scheduler/context-switch records were retained. The corrected device clock envelopes are explicitly post-hoc and do not upgrade that gate. Adaptive work remains blocked independently because both GPU arms were positive in only 5/8 paired blocks and their median relative p99 increases were 1.23% and 0.16%, below the frozen 7/8 and 5% thresholds.
