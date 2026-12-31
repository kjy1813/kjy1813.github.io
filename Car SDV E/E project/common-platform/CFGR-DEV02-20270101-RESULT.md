# CFGR DEV02 bounded development result

This is a synthetic, single-host development study, not a production, causal,
global-optimum, hard-real-time, safety, or independent-attestation claim. The
448 planned observations cover seven arms, two regimes, two seeds and two
repeats. All observations had parsed output; statuses were 280 search limit,
122 candidate found and 46 wall-time limit. There were no external timeouts.
Nonzero process exit and invalid output are not interchangeable.

All 448 returned candidates passed post-run full-candidate revalidation by the
same implementation and matched four reported objective fields. The separate
arithmetic oracle independently matched only the 224 four-node candidates; its
domain excludes the other 224 three-node candidates. Fixture generation is
shared with the bridge. Thus the three-node candidates have only same-implementation
revalidation, not independent arithmetic replay.

In each of the four CFGR wall-regime arms, 16 of 32 candidates were reported as
verified after the limit, rather than within it. The three other arms do not emit
the availability field, so their within-deadline availability is unknown. The
448 post-run validation results are not 448 within-deadline results.

For four-node work-regime inputs, each CFGR ablation had 16 matched pairs with
the baseline on reported groups, assignment candidates, route evaluations and
exact objective. Median per-pair arm/baseline process-wall ratios were 0.4488
for input-validation reuse, 1.0568 for cache and 0.4796 for both; corresponding
internal-search ratios were 0.3921, 1.0535 and 0.4314. These descriptive ratios
are not independent samples, causal effects, or generalized speedups. Equal
reported counters do not prove equal physical work. Process timing includes
polling and scheduling latency. Three-node results and ordinary Local work are
not included in these matched comparisons.

Cache hits were zero in all 64 cache-enabled work-regime observations, including
the matched workload. In the distinct wall regime, 12 of 32 observations per
cache-enabled arm reported hits, with a maximum of 47. Wall-regime hits cannot
be substituted for matched-work activation. RSS and first-feasible, first-best,
and individual-validator times were not usable or available for these claims.

The Release build used GCC 13.3.0 with `-O3 -DNDEBUG` and no profiling switch.
The build reported source revision `unknown`. The captured source archive has
SHA-256 `02c49c45f47f1420292cd3ec13197a07c2ba8a3ea570e530bbc18b60c90fa33c`;
its 254 captured files were locally compared with the corresponding working-tree
files and matched byte-for-byte. The archive, captured tree, build records and
executable hashes provide local binding only: they are not independent custody,
a clean-commit assertion or proof of the complete toolchain closure. The study
predates the publication commit; it was not executed from that commit.

The host was not isolated or pinned by the runner, and available process and
environment screens do not prove exclusive use. Only two seeds and two repeats
were used. No inferential tail, power, thermal, WCET, physical ECU or general
performance claim is supported. The underlying observations remain private.
