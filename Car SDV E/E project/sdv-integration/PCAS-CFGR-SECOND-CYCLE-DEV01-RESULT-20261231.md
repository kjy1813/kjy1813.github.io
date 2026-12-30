# PCAS and CFGR second-cycle DEV01 result

Status: **development-only, descriptive, inconclusive**. This result does not
establish a speedup, regression, novelty, safety, production readiness, or
holdout performance. R19 and P07 were not modified or reused as output paths.

## Procedure and completeness

Two frozen executable pairs were compared separately on the authorized AGX
testbed. Each track had one warm-up per arm and ten serial ABBA blocks, giving
42 processes per track and 84 in total. All processes exited zero; retained
stdout/stderr hashes matched the records. PCAS outputs matched byte-for-byte.
CFGR outputs matched after excluding elapsed-time fields, process timing and
build source-revision text; status, objective, selected assignment and route,
search counters, and graph telemetry were retained in the comparison.

The PCAS process executed 13,461 fixed decision cases and captured its output.
The CFGR process used one eight-function synthetic train input, seed 101,
group size two, full validation, fixed logical caps, and a nonbinding-intended
30-second wall limit. This is one development input, not a holdout or broad
sampling of problem sizes. The wall clock could affect search work in general;
these retained outputs had equal logical work. Complete process time includes
startup and output capture, which may obscure internal effects.

## Prespecified descriptive screen

For each ABBA block, ratio is `(B1+B2)/(A1+A2)`, proposed over baseline;
below one favors the proposed implementation. The screen required a median
at or below 0.95 and at least eight faster blocks for improvement, or a median
at or above 1.05 and at least eight slower blocks for regression. These are
practical development thresholds, not a statistical significance test.

| Track | Median ratio | Range | Faster / slower blocks | Verdict |
|---|---:|---:|---:|---|
| PCAS scan charging | 1.0140 | 0.9621–1.0436 | 3 / 7 | Inconclusive |
| CFGR endpoint lookup | 0.9896 | 0.9579–1.0559 | 7 / 3 | Inconclusive |

## Correctness and limitations

PCAS old/new decision outputs matched for 13,461 finite cases, including
prediction-budget exhaustion and a forecast-after-idle fixture. The Release
build and CTest passed 31/31. CFGR Release build and CTest passed 84/84; one
additional bounded development CLI comparison matched apart from timing and
source provenance. A later, separate differential check matched 24 cases over
two train seeds, four guidance modes and three group limits. The finite CFGR
fixture oracle tests 12 placement/route
combinations, not all models. A read-only Oracle review found no demonstrated
production regression under the immutable-input and budget invariants.

The runs used separate baseline and proposed binaries with frozen hashes;
source trees were dirty and complete dependency/toolchain closure was not
established. Power mode, clock state and temperature were not retained, and
host-wide exclusivity was not verified. The small number of process observations,
fixed ABBA order, short workloads and output-capture cost further limit timing
interpretation. Both favorable and unfavorable block ratios are retained in the
separate private raw and versioned derived evidence. No GPU, physical ECU,
vehicle, WCET or hard-real-time inference follows.
