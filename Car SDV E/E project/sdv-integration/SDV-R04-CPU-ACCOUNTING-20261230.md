# R04 CPU accounting: offered utilization and active-worker cost

Status: **sanitized descriptive reanalysis note**. This note adds no experiment
and makes no external authenticity or attestation claim. It separates three CPU
quantities that must not be substituted for one another.

## Scope and notation

R04 used three streams of 16 offered jobs each per run, a configured period `T = 6 ms`, and
the same one-worker synthetic CPU path described in the [R04 result](SDV-R04-RESULT-20261230.md).
For stream `i`, let `C_i` be the measured worker thread-CPU time for its work
interval. Let `C_child` be child user plus system CPU from the process-level
measurement, and let `E_runner` be the runner elapsed interval used by that
measurement.

The terms below are definitions of different denominators:

1. **Worker-thread offered utilization**

   ```text
   U_cpu = sum over streams i of mean(C_i / T)
   ```

   This is the mean per-stream worker thread CPU cost divided by the configured
   6 ms offered period, then summed across the offered streams. It is a
   workload/accounting quantity, not whole-host utilization and not proof of
   CPU saturation.

2. **Active-worker CPU share over the offered interval**

   ```text
   U_active = sum of measured active-worker CPU time / 98 ms
   ```

   The 98 ms denominator is schedule-derived: from the first scheduled release
   to the last scheduled release plus one period. It is not a measured elapsed
   interval. The numerator sums recorded job worker-CPU intervals; it does not
   include all child-process CPU outside those intervals.

3. **Whole-child CPU divided by runner elapsed time**

   ```text
   P_child_runner = 100 * C_child / E_runner
   ```

   This is the process-level percentage reported in the public R04 table. Its
   elapsed denominator includes startup, host observation, and collection
   overhead, so it is not the same metric as either worker-thread offered
   utilization or active-worker CPU share. The public R04 report explicitly
   documents this denominator and limitation.

## Reconciled R04 values

The independent calculation reconciled to the R04 evidence gives:

| Arm | `U_cpu` (worker thread CPU / 6 ms offered period) | `U_active` (active worker CPU / 98 ms offered interval) | `P_child_runner` (public process metric) |
| --- | ---: | ---: | ---: |
| EDF | `0.582006` | `0.570128` | `44.836791%` |
| fixed-guard | `0.579673` | `0.567843` | `44.525079%` |

The process percentages are consistent with the rounded arm summaries in the
[R04 result](SDV-R04-RESULT-20261230.md#arm-summaries). They should not be
converted back into either offered-utilization value: the denominators and
included intervals differ.

For comparison, R03 worker-thread offered-utilization medians were `0.111870`
for EDF and `0.116281` for fixed-guard. Its separate child-process CPU medians
were `20.423%` and `21.231%`. R03 likewise defines child CPU as child user plus
system CPU divided by runner elapsed wall time and says it is not a saturation proof; see
[R03 CPU interpretation](SDV-R03-RESULT-20261230.md#cpu-interpretation).

## What the residual does and does not show

Subtracting measured active worker CPU from whole-child CPU leaves a residual of
approximately `22.878-27.255 ms` in the reconciled R04 accounting. That residual
is CPU charged to the child outside the measured active-worker intervals under
the selected measurements. It cannot be attributed simply to startup. One
EDF sample had `83.056 ms` child CPU and `182.668 ms` runner elapsed time,
while the configured setup guard was 10 ms; the setup configuration is not
itself a measurement of CPU consumed.

Possible contributors are therefore left unattributed here. The evidence does
not identify how much belongs to startup, host observation, collection,
scheduler/runtime bookkeeping, or other process activity. No system-wide CPU
measurement was taken, and these values do not establish CPU saturation,
reservation, or contention with noncooperating processes.

## R04 qualification outcome

R04's preregistered high-load gate required at least `4/6` matched pairs with
both arms at or above 60% on the reported CPU criterion. The observed result was
`0/6`; the public R04 report lists the per-block process percentages and records
that actual high load was not established
([load criterion](SDV-R04-RESULT-20261230.md#load-criterion-and-qualification)).

Accordingly, the qualification failed because the required high-load condition
was not established. This is not evidence that either scheduling policy failed
under a proven saturated condition, nor evidence that the residual is startup
cost. R04 remains a developmental, descriptive follow-up rather than an
independent holdout or causal comparison.

## Evidence and publication boundary

This note was reconciled against the private raw independent calculation and the
sanitized R03/R04 result records. The private raw artifacts and their storage
locations are intentionally not named or published here. No external attestation
is claimed. The public result records remain the citation surface:

- [SDV-R04-RESULT-20261230.md](SDV-R04-RESULT-20261230.md)
- [SDV-R03-RESULT-20261230.md](SDV-R03-RESULT-20261230.md)
