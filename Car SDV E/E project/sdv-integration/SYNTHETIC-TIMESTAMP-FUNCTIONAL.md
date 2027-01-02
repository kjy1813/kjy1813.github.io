# Synthetic timestamp functional evidence

This record describes an earlier snapshot. The later parity correction and
current scripted tests are described in [the parity record](MTS-L3-EXECUTION-PARITY-20270102.md);
the historical divergence below is not a claim about the current runtime.

This is a logical-clock integration check, not a performance study or physical
timestamp verification. The driver samples its origin through the runtime, asks
the issuer to derive its schedule with checked offsets, and rejects an underflow
probe. It then advances the controlled clock to the checked event value, issues
an event capability with zero actual-release offset, and uses that runtime sample
for actual release. The enqueue trace must contain the same admission-time sample.
The clock remains constant over that interval. This is not evidence that a real
external release occurred at that time or that offsets are physically accurate.

The valid run uses a separately issued matching forecast capability, public batch
admission and a real worker. Negative modes preserve ordinary admission and
verify that the temporal path is not used; they do not claim all L3 mechanisms
or all PCAS optimizations are disabled. `stale` crosses a real stop/issuer-epoch
boundary. `freshness` additionally checks that the normal freshness evaluation
ran. The existing TTL-dependent handler-side-effect divergence remains: neither
live equivalence nor performance improvement is claimed.

## Observed functional run

The CMake test script was first run before the driver existed and failed with
`valid: driver failed: No such file or directory` (red). After compiling the
driver with `g++ -std=c++17 -Wall -Wextra -Werror -pedantic -pthread`, its test
script passed (green). Trace summaries from that run:

```text
mode=valid     origin=1000 actual_event=1005 admission=1005 temporal_uses=1 commit_reuses=1 handled=1 completed=1
mode=untagged  origin=1000 actual_event=1005 admission=1005 temporal_uses=0 commit_reuses=0 handled=1 completed=1
mode=altered   origin=1000 actual_event=1005 admission=1005 temporal_uses=0 commit_reuses=0 handled=1 completed=1
mode=foreign   origin=1000 actual_event=1005 admission=1005 temporal_uses=0 commit_reuses=0 handled=1 completed=1
mode=stale     origin=1000 actual_event=1005 admission=1005 temporal_uses=0 commit_reuses=0 handled=1 completed=1
mode=freshness origin=1000 actual_event=1005 admission=1005 temporal_uses=0 commit_reuses=0 handled=1 completed=1
```

The old runtime and timestamp regression executables were also compiled and
run directly: 20 individual test programs, nine timestamp fault modes and 19
timestamp-temporal modes passed. The full CMake/CTest suite was not run because
the project's provenance generation invokes Git, which was excluded for this
task; this direct run is not a substitute for the remaining CLI, bundle, Python,
and build-provenance tests. CMake registration is provided for later normal runs.
