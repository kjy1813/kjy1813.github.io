# SDV isolation alternatives

Status: `PROPOSED`, documentation only. This report does not select an
alternative, authorize a rerun, or change the previously frozen study policy.

## Decision boundary

The existing strict launcher remains the reference policy for the stopped
study. Its private ledger implementation (`launch_boundary.py` and
`process_scope.py`) requires a private XDG runtime directory and a digest-keyed
cooperative lock, then scans every same-UID process and reads its executable
identity. An inaccessible `/proc/<pid>/exe` is a failure, not an unknown that
may be ignored. The scanner can detect the same binary at its snapshot, but a
snapshot does not remove a post-scan launch/exit race. It also does not prove
absence of foreign-UID work or unrelated CPU/GPU interference. `taskset` limits
the selected process affinity; it is not a reservation.

The current exact strict condition has not passed. A fresh read-only invocation
of the existing scan using a non-workload command failed with `EACCES` while
inspecting a same-UID executable, before any policy workload ran. No PID,
process name, user path, or personal host detail is recorded here. The earlier
failed runs and their sealed evidence remain preserved and must not be resumed
or reinterpreted as successful comparisons.

## Alternatives

| Alternative | What it controls or observes | What it cannot establish | Administrative boundary |
|---|---|---|---|
| **A. Strict full scan under a dedicated UID** | Run the unchanged full same-UID executable scan and cooperative lock under the dedicated experiment account; reject any scan error; retain preflight and post-run records. | A dedicated UID is not host-wide process exclusion, CPU reservation, or proof against foreign-UID work, kernel activity, GPU contention, or a race after the scan. The exact account, directory permissions, and non-workload scan still require verification; this report does not claim they passed. | Switching/staging under the dedicated UID and creating or accessing its restricted runtime/output/lock directories require administrator assistance in the current session. No security, sudoers, service, kernel, power, clock, or global configuration change is proposed. |
| **B. Trusted-operator cooperative alternative (explicitly weaker)** | Use an operator-controlled private XDG runtime directory and digest-keyed lock; run one study process at a time; record the exact source/config/seed/order digests; apply `taskset` affinity; capture sanitized pre/post process and interference observations; fail or qualify on observed anomalies. | The operator/lock is not strict detection and is not an attestation. It does not prove no same-UID duplicate, foreign-UID job, post-scan race, scheduler interference, thermal/power drift, GPU overlap, or host-wide isolation. Affinity is not reservation, and pre/post observations do not cover the entire run window. | No administrator access is needed if the current operator can create and access the private local files and directory. This is only a proposed execution condition, not an authorization to weaken the frozen study or to claim strict isolation. |

Alternative B is a practical way to obtain separately labeled exploratory evidence
when Alternative A is unavailable, but it must not be pooled with strict-policy
evidence or described as equivalent. If the research question requires strict
same-UID detection, host isolation, or a security boundary, it is not an
acceptable substitute.

## Experimental independence and safety controls

Either alternative can preserve experimental design controls independently of
host isolation:

1. Create a new preregistration and a new holdout. Do not reuse the stopped
   campaign's holdout, workload order, or authorization.
2. Freeze and hash the source snapshot, launcher, analyzer, configuration,
   task graph, seeds, and run-order file before opening the holdout.
3. Use independent input seeds for each replicate and record the seed mapping
   before execution. Keep the offered workload and task identities matched
   across policy arms.
4. Freeze policy order independently of outcomes, preferably with a balanced
   or randomized order generated before the holdout is opened. Do not reorder
   after observing results.
5. Run serially under the cooperative lock. Record pre-run and post-run
   observations of visible process identities, affinity, load/interference
   indicators, and relevant power/thermal state only where available and
   permitted. Treat missing observations as missing, not as clean state.
6. Preserve every failure, denial, timeout, partial bundle, and anomalous
   observation. Define in advance whether an observed anomaly invalidates a
   run, qualifies it, or leaves it in the analysis set.

Independent seeds and fixed or randomized order support independent inputs and
counterbalance order effects. They do **not** ensure interference isolation,
physical-system security, scheduler reservation, or causal attribution of a
timing difference to the runtime policy.

## Safety and scope

This proposal changes no security policy, `sudoers` rule, service, kernel
setting, power/clock mode, CUDA setting, or global host configuration. It does
not stop or kill processes and does not request credentials. Any physical
vehicle, actuator, production service, or external target remains out of scope.

The strict dedicated-UID path remains blocked until an administrator has made
the required staging accessible and a fresh non-workload scan has actually
passed under that UID. The current session cannot access the exact dedicated-UID
staging privileges needed to perform that verification. The existence of a
dedicated account alone is not evidence of a passed scan or host isolation. The
weaker path is only a user decision point; this report does not choose it and
does not alter the prior frozen run.

## Evidence boundary

- Fresh scan status: denied with `EACCES` during same-UID executable inspection,
  before workload/policy execution; sanitized, with no PID or personal host
  details published.
- Performance evidence: none produced by this report; no new workload or
  performance measurement was run.
- Existing diagnosis: [`ENVIRONMENT-DIAGNOSIS-20261226.md`](ENVIRONMENT-DIAGNOSIS-20261226.md).
- Existing stopped-campaign record: [`POSTRUN-20261225.md`](POSTRUN-20261225.md).
- Review state: report only, intended for review in existing PR #5; merge is not
  requested or performed.
