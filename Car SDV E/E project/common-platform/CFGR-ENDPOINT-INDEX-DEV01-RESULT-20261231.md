# CFGR endpoint index DEV01 development result

Status: descriptive, development-only and **inconclusive**. The P07 packet
and prior analyses were not changed. No scientific novelty, performance
improvement, global optimum or production-readiness claim is made.

The index resolves endpoint function IDs once per search on the same validated,
unchanged model. Route enumeration order and full candidate validation remain
unchanged. The Release build and 84/84 configured CTest tests passed, including
the independent 12-combination placement/route fixture. A read-only Oracle
review found no demonstrated correctness regression, while noting that a
binding wall-clock budget can alter how much work a faster search completes.
An additional post-study baseline/proposed comparison matched exit codes and
all non-timing, non-source-revision JSON fields in 24 development cases across
two train seeds, four guidance modes and three group limits. This is finite
differential evidence, separate from the preregistered timing screen.

A separate developer packet compared frozen baseline and optimized Release
executables on one eight-function train fixture with identical search settings.
It completed one warm-up per arm and ten serial ABBA blocks. All 42 processes
exited zero, retained output hashes matched, and all output fields except
timing and source-revision text matched across arms. The median optimized over
baseline process-time ratio was 0.9896, range 0.9579 to 1.0559; seven of ten
blocks favored the optimized arm. This misses the preregistered 0.95 median and
eight-block development screen and is inconclusive, not a speedup claim.

The comparison includes process startup and output capture. Only one synthetic
train input was measured, power/clocks/temperature were not retained, host-wide
exclusivity was unverified, and complete dependency provenance was not proved.
The raw packet and derived analysis are retained separately and include negative
and positive block outcomes. More varied fixtures, explicit work profiling,
independent review, and controlled repetitions are needed before drawing a
general conclusion.
