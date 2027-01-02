# L3 execution parity functional correction

The owner selected execution-level parity with the existing reference clock
sampling sequence. L3 now validates its temporal certificate using the existing
decision-completion sample and uses the saved reference decision whether that
validation succeeds or falls back. The reference dequeue sample and TTL check
remain unchanged. The dequeue boundary counter can still record that the region
expired after validation; it does not replace the reference decision.

The current live fixture compares handler count, terminal status and reason,
and clock call count across ten scripted clock modes, including the TTL boundary.
The previous divergent counterexample remains separately executable through the
existing hash-checked captured source/binary test lane. That lane requires the
two historical paths at CMake configure time and is not enabled by default in
CI. All other current live fixture coverage remains in the current test.

Functional evidence, local Debug build with GNU 13.3.0, no timing study:

* Red: before the runtime change, `mts_eq_temporal_live_tests` aborted on the
  mode-2 equality assertion for handler count; `mts_eq_historical_counterexample`
  passed in the same CTest invocation.
* Green: after the change, the selected safe CTest suite passed 76/76, including
  both live and historical tests and the registered timestamp provenance,
  generation, mutation, clock failure, and freshness tests.
* CTest's local `Testing/Temporary/LastTest.log` contains the green run; the red assertion is
  recorded above. Three tests were excluded: the source-mutating build
  provenance test and the contention analysis/campaign tests.

The historical capture is local and hash-identified, not portable CI evidence.
These scripted observations do not establish parity for every concurrent
execution or authenticate physical timestamp events. Prior diagnostic packets
are unchanged; their statements describe their historical snapshots. No
performance, WCET, physical safety, or timing-readiness claim is made.
