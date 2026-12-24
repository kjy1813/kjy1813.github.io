# SW-03 synthetic freshness study prelaunch commitment

This document records the digest of the frozen preregistration packet before
any study arm or holdout evaluation. The packet includes the private scenario
and order commitments, launcher, analyzer, tests, source archive, binary,
success criteria, and failure-retention rules. The private packet and raw
experiment data remain outside this public repository.

- Frozen-files index SHA-256: `b819fd77198838b5485b8b7b0be444879d7e502d012155da5991ac20e93e17c0`
- Preregistered source commit: `56848cc78e9dbbd667b93ab9ca59f81571c4b057`
- Runtime binary SHA-256: `b96ea4d7d1fab190d782a6267899e3625deefc039910a42f5034f839a8d657a1`
- Design: eight paired EDF versus fixed-guard blocks, with the same synthetic
  inputs within each pair and a frozen, balanced policy order.
- Freshness limit: 5 ms per task. Configured clock uncertainty and tolerance:
  1 ms each, explicitly unverified assumptions rather than measured bounds.

The study is synthetic and single-host. This commitment is not an outcome,
independent attestation of data authenticity, or performance claim. Failure,
invalid evidence, and unattempted runs remain reportable; no reruns are
authorized by this record. The sealed postrun evidence digest must be recorded
externally before outcome analysis.
