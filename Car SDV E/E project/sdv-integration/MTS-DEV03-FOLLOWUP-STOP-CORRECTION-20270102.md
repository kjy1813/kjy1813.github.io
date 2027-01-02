# MTS DEV03 tagged follow-up: stopped results and correction

This append-only record supplements the earlier published DEV03 results; it
does not replace or alter those packets. Follow-ups C and D were separate
developmental campaigns, not a completed comparison or a holdout.

## Follow-up D: predeclared stop

The 245-row plan stopped under its predeclared comparison gate after 72 rows
started and finished; 173 rows were unattempted. Of the finished rows, 71
passed their per-row and within-block gate and the last recorded an
`identity_or_outcome_mismatch`. Normal and medium each had 35 starts; high had
two. The remaining high rows and all simultaneous, jitter, overrun and
freshness rows were unattempted, not zero-valued observations.

In high repeat 1, PCAS and L0 recorded the same admissions, handler outputs,
handler-entry order and terminal task/sequence identities, but the terminal
status for `c:3` differed: PCAS recorded on time and L0 recorded late. The
rows came from separate live processes with different actual event times; this
is not proof of identical internal state or a same-state selector fault, and
does not establish a cause. Preserve the full invalid group and raw failure;
do not discard the differing job. The relevant shadow and commit check counts
were zero, so their zero mismatch counts do not demonstrate those checks ran.
Handler-entry instrumentation was in-process, not an independent observer.

The user-requested MTS comparison conditions are incomplete. Freshness was not
evaluated in the completed scenarios; the intentional forecast-mismatch
control and separate profile-on diagnostics were not established by this
stopped campaign. Timing data must not be interpreted or compared after the
stop: no performance, ranking, speedup, causal or timing claim is made.

## Follow-up C: preserved raw data, limited provenance

C stopped after six starts: five successes followed by an EDF startup error;
239 rows were unattempted. The captured stderr alone does not establish the
cause of the startup error. C raw records are preserved, but full provenance
is no longer verifiable: three of its recorded bindings differ from current
files, including the build configuration, runner source and temporary binary.
The original binary bytes are no longer at the bound temporary location.
These mismatches do not themselves establish that C raw records were altered,
nor do they prove whether another copy of the original binary exists.

## Test incident and evidence boundary

A mistakenly configured exclusion allowed a Git provenance test to run; the
reported test created commits in its temporary sandbox, contrary to the
no-commit instruction. The independent audit did not invoke Git and did not
prove whether the user's working repository was mutated. It also did not
independently certify the reported full test count. Local digest matches are
consistency checks, not independent custody, a frozen source snapshot, or
proof of binary-to-source correspondence. Raw records remain non-public.
