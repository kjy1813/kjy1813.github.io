# EE development ablation: cycle 1 commitment

This records the local protocol commitment before the first policy invocation.
The full private packet contains the development inputs, frozen commands,
module and model identities, failure rules, and independent review evidence.
Raw experiment data and private local paths are not included here.

- Command-sequencing anchor SHA-256: `89260a43b90d1dd98ac71a39b786719cb5745cb92a4aa1299ae678ce31f06549`
- V7 packet manifest SHA-256: `01a5ae86a6fdccb62bc76c03459f59472220298e21f139a78b43bf59bcc3ad66`
- V6 packet manifest SHA-256: `556f2e0e62f21b029d5ea8c687e1863c9682186e29676bec11da1d34d46e6ffb`
- V5 packet manifest SHA-256: `5e5fdbe01f97464f81f3454c555299d24000a77ee3bf9eec2475b67886b93690`
- Preregistered source commit: `85451d566e7e6e10101f67f357440e35e5b0fabc`
- Fixture: synthetic `sized-v1`, eight functions, robust objective, train only.
- Primary comparison: five paired local versus balanced observations with
  equal configured candidate, iteration and wall-time caps. All failures are
  retained and no per-seed policy selection is permitted.
- Decision: balanced is selected only if every required arm is admitted and
  its exact paired median objective reduction is at least 1%. Otherwise local
  is retained only if all five local arms are valid; otherwise the cycle is
  inconclusive.
- Profiling is a separate post-selection replay on the same development inputs.
  It cannot change the decision and does not reveal the exact work performed
  in a primary invocation.

This is one development ablation, not a holdout or generalized performance
claim. The previously exposed holdout is diagnostic-only. A genuinely new
holdout must be fixed separately after the selected policy and its five
artifact hashes are externally recorded. At most three improvement cycles are
permitted. No policy workload had run when this commitment was prepared.

## Direct-CLI execution amendment, before policy evaluation

The anchored V7 sequencing attempt stopped before any policy process because
of a path-comparison error. Its files and failure evidence remain unchanged.
The owner subsequently approved a simpler direct-CLI development evaluation:
use the published outer comparator and receipt verifier without the rejected
V7 sequencing wrapper. Keep the same five previously committed development
inputs, paired policy order, candidate/iteration/time caps, model identities,
one-policy selection rule, failure retention, and no-rerun policy.

The comparator's published supervisor-subprocess timing and its declared
exclusions must be reported as such. A separately bounded outer CLI invocation
is an observational guard, not a hard-real-time guarantee or a measurement of
optimization-only runtime. Profile runs are separate replays after the global
policy and five primary artifact hashes are fixed; they do not supply the
actual search counters of the primary invocations and cannot change selection.
All development inputs and prior holdouts are excluded from any new holdout.
