# Correction: tagged L3 cohort invalid

An independent review reproduced that a single runtime-issued plan and event
capability could be attached to distinct job identities and forecast indexes
when their timestamp values matched. That defect undermines the trust boundary
used by the real-clock tagged L3 development cohort. The prior cohort's
activation, matched-correctness and performance interpretations are invalid;
its raw records remain preserved as historical evidence and must not be used
to support those claims. This correction does not rewrite the earlier packet.

The review also identified early-event consumption, acceptance of equal release
and TTL/deadline boundaries, legacy capability activation without a separately
sampled event, and a throwing clock callback escaping the clock-failure path.
Corrective implementation and verification are in progress; no new performance
experiment is authorized until independent review of the correction. A local
Release strict build passed 88/88 tests with only the Git-using provenance
integration test excluded. That passing gate is not independent approval. This file
is a local public-facing correction, not evidence of publication or a Git push.

A separate read-only AI review of the correction flagged an unresolved callback
failure outside the monotonic-clock fix: a throwing injectable thread-CPU clock
can escape worker or trace handling. It also flagged exception safety in worker
bookkeeping and temporal replay for further investigation. These findings have
not been independently reproduced or fixed in this correction. No readiness or
performance claim follows; retain the performance block pending review and
resolution of applicable findings. The wall/monotonic clock callback path is
covered by the new throwing-clock tests, but that does not cover thread-CPU
clock exceptions.

## Thread-CPU callback follow-up

The thread-CPU callback exception reported above was reproduced at trace
fallback, worker start and worker completion. The callback boundary now maps
exceptions to the existing unavailable optional CPU sample; it does not invent a
zero duration or turn an optional diagnostic failure into a monotonic-clock or
terminal failure. Missing endpoints make the corresponding thread-CPU interval
unavailable. Timestamp plan creation now rejects invalid task/run identities
before reserving either job or forecast index. These are functional corrections,
not an independent review or permission to resume performance work. The
earlier tagged cohort remains invalid and its evidence remains unchanged.
The follow-up Release, profile-off functional gate passed 98/98 tests, including
the active historical counterexample; the Git-using provenance integration test
was excluded. Earlier observations above remain as a historical record, while
the separate worker-bookkeeping and replay exception-safety findings remain
open. No performance experiment was run.

## Worker allocation follow-up

The worker-side `std::bad_alloc` abort was reproduced during PCAS candidate
selection, dequeue trace construction, and terminal storage across baseline,
L0 and L3 settings. The worker now reports a distinct sticky allocation-failed
run; accepted queued and in-flight work without committed terminals is counted
as unfinished without invented timestamps. Committed terminals are retained.
Callers must join via `stop()` before using final counts. Targeted tests include
tagged L3 activation, postterminal failure and two concurrent workers. The
Release profile-off functional suite passed 111/111 non-Git tests, including the
historical counterexample. The Git-using provenance test was excluded. This
does not cover arbitrary exceptions or caller-side admission allocations, does
not restore the invalid cohort, and does not authorize performance claims.

## Admission allocation follow-up

Queue insertion and enqueue-trace allocation failures were reproduced in the
shared FIFO/PCAS/MTS admission path. The current correction returns an explicit
allocation failure for an uncommitted item, rolls back its identity and any
uncommitted queue or terminal record, and notifies previously accepted batch
items. Remaining batch items are explicitly not attempted. Previously committed
TTL-reclamation outcomes are retained. Worker-failure unfinished accounting is
aggregate-only; no per-job terminal or timestamp is fabricated. The strict
Release profile-off non-Git functional gate passed 193/193 including the
historical counterexample. The Git-using provenance test was excluded. The
earlier tagged cohort remains invalid; this does not authorize performance work.
