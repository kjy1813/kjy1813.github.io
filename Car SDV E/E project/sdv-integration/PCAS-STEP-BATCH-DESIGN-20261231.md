# PCAS exact logical-step scan batching

Status: PROPOSED, before implementation. No improvement is established.

R19 measured higher PCAS than EDF median decision duration in all five strata,
with differences of roughly 635 to 1,991 ns per selected decision. This is a
descriptive comparison, not evidence that step charging is the bottleneck.
The counter-hypothesis is that batching does not reduce total workload elapsed
time or makes it worse. The historical R19 packet remains untouched.

The proposed change batches logical charges only for complete, side-effect-free
job scans in the existing bounded timeline simulation. A successful batch of
N charges must consume exactly N steps; a batch exceeding the remaining budget
must consume exactly the remaining steps and mark exhaustion. Reaching the
limit exactly must not itself mark exhaustion. Forecast preparation, candidate
construction, decision ordering, tie behavior, and simulated loss remain
unchanged. This is application-specific engineering, not a novelty claim for
batching. Full decision telemetry and budget-boundary behavior require
differential verification against the pre-change selector.

The measurement proposal is in `PCAS-CFGR-SECOND-CYCLE-MEASUREMENT-DRAFT-20261231.md`.
It is not preregistered until source, workloads, commands and evidence locations
are frozen separately. Equal workload and budget are required; all negative,
failed and incomplete runs are to be retained.

## Development correctness check

The differential driver emits every observable decision field for 13,440
candidate/forecast/intervention/budget combinations and another 21 budget
values on a fixture that requires advancing through an idle interval. The
baseline and optimized executables produced byte-identical output for these
13,461 cases. The baseline policy source was checked byte-for-byte against the
pre-change `262d128` source and compiled with the same C++17 `-O2` flags.
This is finite differential evidence, not proof over all possible inputs. The
driver is an executable rather than a self-checking CTest and must be compiled
with each source version and its outputs compared to reproduce this result.

The optimized Release build and all 31 configured CTest tests passed. A
separate read-only Oracle review established the scan-charge arithmetic
invariant and identified the idle-transition coverage gap, which was then
added to the differential driver. No timed comparison has been run.
