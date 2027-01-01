# EE cycle 2: unusable primary execution

Status: `TERMINAL_UNUSABLE_NO_OBSERVATION`. This is an execution failure, not
an infeasible mapping or a measurement of either algorithm's performance.

The preregistered comparison targeted Local versus bounded four-function
reassignment under equal common candidate, iteration, and wall-time caps.
Before policy execution, all ten development-validation model preflights
completed. Their source revision, configuration and model identities were
checked. The subsequent retained ledger accounts for 20 planned primary
rows: every outer comparator and receipt invocation exited with status 2, and
no usable candidate, receipt, objective, or policy result was produced.

The operator's retained incident report attributes the input errors to
unsupported command-line overrides. That explanation is consistent with the
parser, but the captured command records contain only output redirections,
not the complete argument vectors; the exact arguments cannot therefore be
independently reconstructed. No failed row was retried or replaced. The
diagnostic output, original erroneous status records, and audit remain privately
retained rather than overwritten.

The user-authorized cycle limit is three. Cycle 1 ended in the previously
recorded Local holdout fallback. Cycle 2 is closed without observations; only
cycle 3 remains. This failure does not invalidate the separate small-fixture
functional result, but it provides no evidence that the new search policy
improves development or holdout performance.

- Source commit: `5633549f9dabc97129610efbd42832fac3011e6c`
- Prelaunch anchor commit: `77e7e28115f175cd90310ebc14e9fb788c43de6b`
- Primary evidence manifest SHA-256: `0be94d257806fbc8ab3e6eccb33033e3d743bee9f7a10403e5d62b87adcb1eea`

The manifest hash is a byte-consistency record, not authenticated chronology
or proof of absence of other invocations. No holdout evaluation was run in
cycle 2. A future cycle requires its own frozen inputs, commands, and criteria.
