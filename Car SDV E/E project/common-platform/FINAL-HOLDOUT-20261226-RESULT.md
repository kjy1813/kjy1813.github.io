# EE cycle 1 final holdout result

Decision: `LOCAL_FALLBACK`. This is a bounded synthetic, finite-route result,
not a production, physical-network, global-optimum or general performance claim.

The preregistered development candidate was balanced two-start search. The
final evaluation used five new seed blocks crossed with five frozen source
candidate pairs. The retained ledger contains one serial evaluator record for
each of the 50 planned calls; all 25 local and all 25 balanced calls were valid
and feasible. The 25 pair cells are not independent: their ten artifacts
contain only two distinct candidate contents. Five seed blocks are the reported
repeated units, and sampler independence is not established.

The exact balanced objective reductions, one median per seed block, were:

```text
-51225/1402082
-4635/1471322
-32505/469897
63435/1499473
-73845/1354858
```

The median was `-51225/1402082`, approximately -3.6535%. Positive values
favor balanced. Balanced therefore did not meet the preregistered minimum 1%
reduction; all local evaluations were valid and feasible, so the frozen rule
selects the exact local fallback. The old exposed holdout remains diagnostic-only
and was not used as a confirmation result.

- Preregistered source: `85451d566e7e6e10101f67f357440e35e5b0fabc`
- Pre-evaluation protocol anchor commit: `d51cf3304a3cd62da02739d2b7b99dc20cf91cbf`
- Pre-evaluation seed-registry commit: `1a9c5532857c013f04a4f481aa6faaf327ffee60`
- Sanitized result SHA-256: `5b2d0397796d760afbe9b5d9dc1316ed45b98576dc8c647af9255bb00483549c`
- Evaluator-record manifest SHA-256: `96f52735a6d0f5405ba4dc7bd8e008eeea8aea6048deff4e7b7c0f6e07d5c7ba`
- Final evidence-manifests index SHA-256: `bfff3e8968ac2d403be8c33fbd3cd8842ec9b8f3d29b4c4e445cc75be8354e70`

An independent local audit reconciled the retained commands, outputs, model
identities, hashes and exact decision arithmetic. It cannot exclude unrecorded
off-ledger invocations. The final evidence envelope does not contain every
top-level relay and environment file; those are separately retained. The two
pre-anchor read-only checks lack retained command transcripts. Relay agreement
and hash consistency are not signature authentication. Native dependency
closure and same-user replacement resistance remain unproved.

Holdout optimality gaps and actual primary-search evaluation counts are not
available. Separate profile replays are diagnostic and must not be relabeled as
the work performed by the primary invocations. All raw evidence, unsuccessful
prelaunch attempts, and the prior diagnostic-only holdout remain retained
outside this public repository.
