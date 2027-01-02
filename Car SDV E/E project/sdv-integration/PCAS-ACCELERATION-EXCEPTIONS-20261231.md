# PCAS acceleration exception boundary

The PCAS cache, static latest-start table and incremental index are optional
representations, not policy changes. If any is enabled, the framework latches
reference-index-only operation for the current forecast configuration when it
observes an exception. The latch clears those representations under the runtime
mutex; it persists across stop/start and resets only when the forecast index is
reinitialized. The reference segment tree remains synchronized. TTL, admission,
forecast selection, PCAS fallback, loss, prediction-step budget and terminal
classification retain their existing rules.

Exceptions are deliberately conservative:

- A valid, matching submitted request has `actual_release_ns - release_ns`
  strictly greater than configured jitter. Equality is not an exception.
- A configured forecast has no matching valid request observed strictly beyond
  its release plus jitter. This is checked at an index lookup, including when
  the reference tree previously pruned that forecast without observing it.
  A separate per-record observation bit tracks validated matching submissions;
  pruning is not treated as an arrival. If allocating the observation bitmap
  fails, metadata is untrusted and the next lookup uses the reference index.
  Equality is not beyond jitter.
- Handler completion minus handler start exceeds the request's configured cost.
  These are existing monotonic wall-clock samples, including framework and OS
  scheduling effects; they are not execution WCET or isolated CPU time. A
  failed handler is included if the clock endpoints are valid. Invalid clock
  endpoints already fail the runtime instead of making another decision.
- Any configured forecast lacks observation or confidence, has confidence
  outside 0..1000 or below the configured threshold, has invalid cost/deadline,
  has an observation timestamp in the future, or is older than the configured
  stale limit. Equality at the age limit remains valid. The immutable metadata
  validity interval is aggregated once over **all** configured records,
  including observed and out-of-horizon records, so this may disable an arm
  even when the reference selector would not inspect that record. Original
  timestamps and confidences are never refreshed or changed.
- A submitted PCAS request is invalid or does not match its configured forecast
  identity, timing, or cost, or a batch has mixed scheduled releases. The
  existing rejection outcome is unchanged. This conservative rule allows an
  invalid request to disable the optional representations. A single-request
  `dispatch()` call is always rejected by PCAS; while workers are running, that
  rejection also latches the mismatch exception under the runtime mutex. Before
  start, while paused, while stopping, and after stop, it retains the same
  `InvalidRequest` outcome without latching.

The observation bit records a **validated matching batch submission**, not
admission or completion. It is set before service lookup, duplicate detection,
and capacity checks. Consequently a valid matching submission returning
`UnknownService`, `DuplicateJob`, or `CapacityReached` is still observed for
overdue-release detection. Unknown-service and capacity rejection do not
consume the reference forecast or create a terminal outcome; duplicate
rejection likewise adds no terminal outcome. Invalid or mismatched submissions
do not set the bit. These distinctions do not alter the existing return values,
forecast removals, terminal accounting, or deadline-miss counters.

Observation bits and a latched exception persist over stop/start. Internal
forecast-index reinitialization resets both; it does not reset the job identity
ledger or other lifetime accounting. Public forecast configuration is accepted
only for a paused runtime whose forecast set is empty, so callers needing a new
accounting epoch should construct a new framework instance.

The manifest's `pcas_acceleration_exceptions` object aggregates transitions,
observed late arrivals (`jitter`), wall-duration overruns, metadata failures,
invalid/mismatched requests, overdue unobserved releases, and reference queries
after a latch. A transition is counted once per forecast configuration; later
observable jitter/overrun/mismatch events can still increment their own event
counter. Metadata and overdue checks stop after the first latch. Counts are zero
when all three acceleration arms are disabled and are null when collection is
incomplete. Tracking overhead and the conservative global metadata check can
change real-time behavior. Equality claims apply only to identical input state,
not to separate live runs with different scheduling or clock observations.

The runtime cannot independently establish whether configured confidence is
calibrated, whether a forecast accurately describes an event that has not yet
been observed, a physical release before its submitted timestamp, or a true
WCET. Missing or invalid metadata disables the accelerated representations;
plausible but incorrect external metadata cannot be detected until it produces
an observable mismatch, lateness, absence, or measured duration overrun. An
unmodeled event not submitted to the runtime is not observable. No performance,
safety, or hard-real-time guarantee follows from this boundary.
