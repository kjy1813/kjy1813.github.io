# PCAS research phase observer: build and usage

Status: opt-in research diagnostic, not production monitoring. Configure with
`-DSDV_PHASE_PROFILE=ON` to instrument the runtime library; the default is OFF.
The historical V2 measurements were built with the compiler flag
`-DCMAKE_CXX_FLAGS=-DSDV_PHASE_PROFILE` before this CMake option existed. Their
data and original recorded provenance remain unchanged.

Use one bounded run per process, with strict same-thread lexical nesting and
all instrumented workers stopped before normal process exit. The observer
aggregates counters across the process and prints once at exit; it is not a
coherent multi-runtime or long-lived service telemetry API. Reject missing output
or any relevant invalid scope count. Clock/atomic/registration costs perturb the
observed distribution, can be charged to parent residuals, and must be assessed
by matched on/off comparisons. No guarantee is made against counter overflow in
arbitrarily long runs or incomplete output after abnormal exit.

The forced-defer category includes two scan sites; the latter also encloses the
subsequent decision construction on its return path. Dispatch telemetry and
trace are separate roots and must not be added to dispatch decision duration.
See `STRUCTURAL-BOTTLENECK-RESEARCH-20261231-V2.md` for results and limits.
