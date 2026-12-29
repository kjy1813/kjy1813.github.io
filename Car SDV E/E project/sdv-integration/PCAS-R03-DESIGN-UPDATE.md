# PCAS R03 design update

Status: `PROPOSED`. This is a research-design update, not an implementation,
performance claim, originality claim, or real-time guarantee. PCAS means
Predictive Chain-Aware Scheduling as defined in
[`PCAS-RESEARCH-20261229.md`](PCAS-RESEARCH-20261229.md).

## 1. R03 evidence and interpretation

R03 is descriptive evidence from a single-process, nonpreemptive runtime:

- Four scenarios, six matched pairs per scenario, two arms, and 48 runs were
  completed. All 2,304/2,304 jobs were on time and fresh.
- No `WAIT` events or observed saturation occurred. Queue high water was
  `1 / 1 / 2 / 3` for `normal / high / varied / collision`.
- A separate reanalysis pooled 288 policy decisions per arm and scenario. Mean
  decision time in ns, `EDF / fixed-guard`, was respectively:
  `365 / 2332`, `343 / 2873`, `359 / 2156`, and `326 / 1979`.
- Corresponding p95 decision time in ns was:
  `704 / 6464`, `576 / 9248`, `864 / 6912`, and `864 / 7168`.
- In the collision stratum, average queue time was about 247 us versus about
  183 us of worker time. In the other strata, worker time dominated.

These are observed summaries, not causal effects. They do not establish that
the queue, worker, policy, IPC, GPU, clock, or any other component is the
bottleneck. The absence of misses, `WAIT`, and saturation also means R03 does
not demonstrate a need for adaptive intervention. Decision timestamps measure
`next_dispatch` under the runtime lock; they are not OS scheduling or end-to-end
chain measurements.

R03 has no validated chain metadata, no cross-process or transport timing, and
no GPU or OS-scheduler evidence. The current runtime policy implementation has
EDF, `FixedLookaheadGuard`, `ReleaseAwareEdf`, and `ReleaseAwareCostSlack` in
[`src/runtime_policy.cpp`](src/runtime_policy.cpp); it does not implement PCAS.

Evidence pointers: the prior research record is
[`PCAS-RESEARCH-20261229.md`](PCAS-RESEARCH-20261229.md), and the policy
implementation is [`src/runtime_policy.cpp`](src/runtime_policy.cpp). R03
metrics retained here are on-time/fresh count, `WAIT` and saturation count,
  queue high water, mean/p95 decision cost, queue-versus-worker time, and the
  future proposal's decision-cost, deadline, freshness, goodput, defer, fallback,
and prediction-work measures.

## 2. Minimal gated PCAS proposal

The first implementation should be a small opt-in selector over the existing
user-space queue. It must not change a running nonpreemptive handler.

### Gate A: cheap current-state risk

At each dispatch, bounded by a fixed queue scan or maintained summary, compute:

1. queue depth and active/in-flight state;
2. earliest queued deadline and request-TTL expiry;
3. oldest release age and first-defer age, once that field is actually
   instrumented;
4. configured forecast cost plus guard for the current candidates; and
5. recent miss, stale, and trace-loss state.

If no mandatory TTL or risk condition is present, return the frozen baseline
selection. Do not inspect future releases or chain metadata on this path.

### Gate B: bounded future lookahead

Only when Gate A crosses a preregistered threshold, inspect at most `F_cap`
forecasts in a fixed horizon. Use a fixed prediction-work and decision-cost
budget. A candidate may be deferred only when the bounded calculation says it
would conflict with an imminent forecast under the configured cost plus guard.
The calculation is an estimate, not a WCET or schedulability proof.

### Optional chain feature

Chain reasoning is enabled only when all of the following are present and
validated: immutable chain and instance identity, ordered edge identity,
producer/consumer relation, data-causality or dependence evidence, comparable
edge timestamps, and a bounded downstream estimate with confidence and age.
Missing, stale, inconsistent, cyclic, or clock-uncertain metadata makes the
chain feature `UNAVAILABLE`; it must not be synthesized or inferred from task
names. The selector then uses the no-chain path and records the reason. This
feature is an optional ablation, not a prerequisite for the minimal PCAS path.

### Selection, fallback, and defer contract

1. Expire only queued requests whose request TTL has elapsed. Evaluate source
   and result freshness at delivery and retain `VALID`, `STALE`, and `UNKNOWN`
   separately.
2. Use the baseline order when risk is below threshold or lookahead is not
   opened.
3. Under risk, prefer candidates that do not cross the bounded threat's
   estimated latest-start boundary.
4. If the work or prediction budget is exhausted, metadata is stale, or the
   predictor fails, immediately select the frozen conservative fallback and
   record a reason such as `FALLBACK_STALE_OR_UNCERTAIN` or
   `PREDICTION_BUDGET_EXCEEDED`.
5. If no candidate is allowed, defer only until the bounded wake time. A
   queued job whose measured defer cap is reached is selected by the frozen
   oldest-defer/deadline rule. No hidden retry or unbounded scan is allowed.
6. Queue-full remains a pre-admission rejection, distinct from an admitted
   `DROPPED` terminal outcome.

The first PCAS implementation should use algorithmic work caps and counters.
Those caps bound the intended calculation, not synchronous wall-clock
execution, and must not be described as hard timing bounds.

## 3. Explicit distinction from existing policies

| Policy | Existing decision characteristic | What PCAS adds or does not add |
| --- | --- | --- |
| EDF | Selects the queued candidate with the earliest absolute deadline, with enqueue order as tie-break. | PCAS may use EDF as its low-risk or fallback baseline; it does not rename EDF or claim a better EDF theorem. |
| `fixed-guard` | Cost-independent control. It waits inside a configured release guard window and otherwise follows the ordinary baseline; it does not consult estimated execution cost. | PCAS is not a fixed release window. Its lookahead is threshold-triggered, risk-based, and may use cost estimates only as bounded, explicitly uncertain inputs. |
| `release-edf` | Uses a forecast's estimated latest-start slack to decide whether starting the current EDF candidate would threaten that release. | PCAS may reuse this kind of bounded slack calculation, but adds a cheap current-risk gate, confidence/staleness handling, and an optional validated chain feature. This is composition, not a claim of novelty. |
| `cost-slack` | When a future threat exists, tries a ready candidate whose guarded estimated finish fits before the future boundary; otherwise it uses bounded defer/fallback behavior. | PCAS must be evaluated against this policy directly. Its optional chain context and gated activation are hypotheses to test, not established improvements. |

The comparison is only fair when admission mode, queue capacity, worker count,
offered releases, freshness rules, and accounting are identical. If admission
semantics differ, the result is labeled as a separate admission comparison.

## 4. Measured versus hypothesized

| Item | Status |
| --- | --- |
| R03 completion/freshness, decision summaries, queue high water, and time-stratum observations | Measured descriptive observations above |
| A queue or worker bottleneck caused any observed timing | Not established |
| A cheap risk gate can avoid unnecessary lookahead | Proposed hypothesis |
| Validated chain context can improve selection under an identified bottleneck | Proposed hypothesis; unavailable until chain evidence exists |
| Prediction budgets prevent critical-tail harm | Proposed control; must be measured, not assumed |
| PCAS is faster, more accurate, novel, or superior to EDF/fixed-guard/release-aware policies | Not claimed |
| OS, GPU, cross-ECU, transport, preemption, WCET, schedulability, safety, or hard-real-time behavior | Not measured and not claimed |

## 5. Counterhypotheses and matched evaluation guardrails

The design must be stopped or simplified if any of these explanations fit the
data as well as or better than PCAS:

- R03 is underloaded, so all policies are indistinguishable and no intervention
  is needed.
- Worker execution, not dispatch policy, dominates the relevant tail.
- The apparent collision queue time is workload or arrival-pattern behavior,
  not a policy bottleneck.
- A tuned EDF, fixed guard, release-EDF, or cost-slack policy matches or beats
  PCAS once decision cost is included.
- Chain metadata is too incomplete or noisy to justify an online feature.
- Fallback/defer increases starvation, expiry, queue-full rejection, or stale
  results under overload.

Future evaluation must freeze the workload, offered-release denominator,
admission mode, queue capacity, worker count, service semantics, seed mapping,
run order, hardware/power/thermal conditions, and freshness/accounting rules.
Thresholds, guards, horizons, confidence cutoffs, and budgets may be selected
only on calibration data, frozen on validation, and evaluated once on an
independent holdout. Required arms are EDF, fixed-guard, release-EDF,
cost-slack, PCAS, risk-only, and always-lookahead; chain-only is runnable only
when validated chain metadata exists. `no-fallback` is simulation-only.

Report absolute values and uncertainty by run/block, not only pooled job
counts. Preserve all offered, admitted, completed, late, expired, dropped,
stale, unknown, queue-full, trace-loss, and budget-exhausted outcomes.

## 6. Required tests and metrics before a result claim

### Functional tests

- Gate A below threshold returns the baseline without lookahead.
- Gate B never examines more than `F_cap` forecasts or exceeds the declared
  work/decision counters.
- Low confidence, stale forecast, trace loss, cyclic graph, invalid identity,
  and predictor failure each select the conservative fallback with a distinct
  reason.
- Missing chain metadata selects the no-chain path and records `UNAVAILABLE`;
  fabricated IDs, edges, timestamps, and estimates are rejected.
- A running handler is never interrupted, cancelled, or retroactively
  reordered.
- TTL expiry, queue-full rejection, admitted terminal drop, and freshness
  `UNKNOWN` retain separate statuses and denominators.
- Defer-cap selection is deterministic and distinguishes release age from
  first-policy-defer age.
- `SELECTED`, policy `WAIT`, and `NO_READY_IDLE` retain separate decision rows.

### Evaluation metrics

At minimum, report valid result-delivery p50/p95/p99, absolute deadline miss
rate over all offered releases, goodput under a frozen active window, decision
cost for selected/WAIT/all decisions, queue high water and saturation, defer
age, freshness outcomes, prediction work, fallback rate, and trace loss.
Chain-complete, chain-partial, and chain-unattributed samples must be separate.
If all arms meet the deadline or no saturation is observed, report the study as
indistinguishable or unnecessary for that workload rather than claiming an
improvement.

## 7. R03 limitations and stop rule

R03 has no observed `WAIT` behavior, saturation, validated chain, independent
result-delivery event, or causal intervention. Its decision-cost summaries are
descriptive and do not establish a production overhead budget. The evidence
therefore supports a small, gated design for future testing, not a conclusion
that PCAS solves a bottleneck.

Do not add chain complexity or claim performance benefit unless a matched
intervention first identifies a bottleneck and the independent holdout shows a
predeclared benefit after decision cost and failure outcomes are included. If
standard baselines are equivalent or better, retain the standard baseline and
stop PCAS expansion.
