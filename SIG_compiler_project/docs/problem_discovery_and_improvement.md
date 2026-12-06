# Problem Discovery, Definition, and Improvement Method

This project is not a collection of CUDA, RTOS, and AUTOSAR demos. Each major track must identify an observable system problem, define it precisely, establish a baseline, find evidence for its cause, implement a targeted intervention, and verify whether the intervention solved or improved that problem without hiding regressions.

The final project is expected to include substantial, evidence-backed use of both real-time operating-system technology and AUTOSAR Adaptive. That is a final integration objective, not permission to start those tracks before the GPU/compiler/runtime Core gates pass.

## 1. Required problem-solving loop

Use this sequence for each issue, whether it is in the GPU runtime, Linux scheduling, AUTOSAR service path, or SPE monitor:

1. **Observe:** identify a reproducible symptom in a named workload and system path. Record what the user/request experiences.
2. **Define:** specify the scenario, affected request class, start/end events, metric, baseline, and failure condition. Avoid vague labels such as “slow” or “unstable.”
3. **Measure the baseline:** preserve the workload/arrival trace, configuration, environment, raw observations, and repetitions. Keep clock domains explicit.
4. **Analyze causes:** separate queueing, CPU wakeup, runtime dispatch, CUDA submission, GPU execution/completion, middleware/IPC, and monitor latency where observable. State competing hypotheses and evidence that discriminates between them.
5. **Propose a bounded intervention:** explain the mechanism expected to affect the named metric, expected side effects, safety boundaries, and a rollback path.
6. **Set acceptance criteria before the change:** require functional/correctness checks, a target metric, non-regression metrics, and error/fault behavior. Do not choose thresholds after seeing which result looks favorable; derive numerical thresholds from baseline and application needs.
7. **Compare fairly:** change one major factor at a time; reuse the same input shapes, precision, arrival schedule, background load, and measurement path. Retain negative and inconclusive results.
8. **Conclude and iterate:** classify the issue as solved, improved but unresolved, unchanged, or regressed. Attribute the result to evidence, update the problem record, and either accept the fix or revise the hypothesis.

## 2. Problem record template

Create one record per major problem, in a report or experiment artifact:

```text
Problem ID / subsystem:
Affected actor and request path:
Reproduction scenario and fixed workload/arrival trace:
Observed symptom:
Metric definition and clock domain:
Baseline configuration and raw evidence:
Root-cause hypotheses:
Evidence supporting/rejecting each hypothesis:
Intervention and mechanism:
Correctness, safety, and rollback checks:
Predeclared success and non-regression criteria:
Comparison conditions and repetitions:
Results, uncertainty, and negative cases:
Conclusion: solved / improved / unresolved / regressed:
Remaining risks and next experiment:
```

Do not fabricate a baseline, target value, success result, or root cause. If the current environment cannot safely reproduce the issue, mark it blocked and state what evidence is missing.

## 3. Apply the loop across project layers

### GPU compiler and runtime

Candidate issues include high-priority response delay behind long work, unnecessary blocking at submission/completion, slice launch overhead, output-range correctness, and throughput loss from small slices. Separate CPU ready-to-submit wait, CUDA submit overhead, GPU queue delay where observable, GPU execution time, and end-to-end request response. Compare FIFO unsliced, actual CUDA stream-priority unsliced, host fixed-priority unsliced, and fixed-priority slicing on the same trace. A host logical-time replay is useful for policy semantics but is not a hardware baseline.

### PREEMPT_RT Linux

Investigate CPU-side issues such as dispatcher wake-up jitter, service/runtime thread scheduling delay, and their effect on GPU submission time. Compare ordinary Linux and PREEMPT_RT with otherwise matched workload and configuration. Keep CPU scheduling latency distinct from GPU execution/completion. Installing or booting an RT kernel changes the host and requires explicit approval, a verified compatibility path, a maintenance window, and rollback plan.

### AUTOSAR Adaptive

Treat service discovery/startup, request delivery, lifecycle management, health supervision, deadline reporting, overload handling, and recovery as observable system behavior. Define the inference request path across client, service, runtime queue, GPU completion, and response. Measure service/IPC overhead and fault-detection/recovery behavior against a clearly named baseline. Verify licensing and actual AUTOSAR CAPI availability first; if using vsomeip or another substitute, call it a prototype and do not imply AUTOSAR conformance or certification.

### SPE Cortex-R5 / FreeRTOS monitor

Define an explicit monitoring problem such as a stale/missing runtime heartbeat or delayed status notification. Specify sequence numbers, timeout behavior, monitor state transitions, and safe recovery/reporting. Measure IVC round-trip and fault-detection latency, message loss, and recovery behavior. Keep Linux and R5 clock domains separate unless synchronization is measured. The R5 monitor observes/reports runtime health; it does not control or preempt CUDA work. Firmware, Device Tree, or IVC activation changes require explicit approval and a tested recovery plan.

## 4. What counts as a meaningful final result

The final portfolio should tell a connected problem-to-result story rather than merely list integrations:

- **GPU/compiler/runtime:** a reproducible scheduling or execution problem, a legal compiler/runtime intervention, correctness evidence, and measured latency/throughput trade-offs.
- **Real-time OS:** a separately measured CPU scheduling problem and evidence showing whether PREEMPT_RT changes wake/dispatch/submission behavior under the same workload.
- **AUTOSAR Adaptive:** a functioning service path with lifecycle/health/failure behavior and measured integration overhead, using the actual implementation level honestly described.
- **FreeRTOS/SPE:** an independently functioning monitor protocol with heartbeat/timeout evidence and measured IPC/fault-detection behavior, without claiming GPU control or safety certification.
- **Integrated system:** an end-to-end request/failure scenario whose timeline identifies where delay or failure occurred, the targeted fix, the before/after evidence, and remaining limitations.

Success does not require every subsystem to improve every metric. It does require at least one clearly defined and reproducibly addressed problem per major claimed contribution, correct operation, transparent trade-offs, and preserved evidence. If an attempted intervention fails, the result is useful only when the cause and limits are established rather than hidden.

## 5. Ordering and hard boundaries

1. Finish M1 GPU correctness and scheduling-boundary evidence safely.
2. Build the real MLIR pass/codegen path in M2.
3. Integrate the cost-aware C++ runtime in M3.
4. Add PREEMPT_RT Linux, AUTOSAR Adaptive, and SPE FreeRTOS as substantial final integration tracks in their specified order and under their respective approval/feasibility gates.

Do not add RTOS/AUTOSAR work as a shortcut around missing GPU/compiler evidence. Do not claim WCET, hard real-time, ISO 26262/AUTOSAR certification, measured improvement, or causal root cause without supporting data.

## 6. Algorithm and kernel contribution standard

The project should create value through measured design work, not merely by connecting existing frameworks. The current detailed proposals are collected in `docs/advanced_algorithm_kernel_research_plan.md`; they are research hypotheses, not implementation claims.

| Track | Proposed design | Problem it must demonstrate | Required comparison |
|---|---|---|---|
| CUDA / compiler | K4 2D Tile-Range Sliced GEMM | Row slicing is too coarse or imbalanced for some matrix shapes | K2 tiled, existing row-sliced kernel, fixed 2D slices |
| GPU runtime | DATS (Deadline-Aware Tile Scheduler) | Fixed slice sizes cannot balance HP blocking and LP throughput across changing workloads | FIFO, fixed priority, EDF/LLF with fixed slices |
| RTOS | SA-LLF CPU dispatcher + PI/lock-budget instrumentation | CPU wake/dispatch/lock delay delays GPU submission | FIFO, fixed priority, EDF/LLF, PI vs non-PI |
| AUTOSAR | QAPS (Queue-Aware Progress Supervision) | Alive-only or fixed-timeout monitoring confuses overload with stalled execution | Alive-only, static timeout, stage-aware supervision |
| SPE / FreeRTOS | SHMP (Session-aware Health Monitoring Protocol) | Basic heartbeat cannot reliably classify stale, duplicate, reordered or missing messages | Basic heartbeat, sequence-only, session-aware protocol |

A proposed algorithm is worth implementing only after a baseline exposes the problem it targets. Each proposal must specify:

- input/state variables and the decision rule;
- invariants, bounded resource use and failure behavior;
- expected benefit and possible regressions;
- a baseline and ablation that isolate its mechanism;
- correctness, fault-injection and non-regression tests;
- raw evidence and a clear statement of what remains unverified.

For GPU work, prioritize an independently executable kernel boundary with a proof of disjoint output ownership and full reduction correctness. K4 uses 2D output-tile ranges while each tile performs the complete K reduction; it does not split K or require cross-slice partial sums. DATS uses observed CUDA completion to update an empirical cost model and dispatches only at completed slice boundaries. It is not GPU preemption and empirical quantiles are not WCET.

For RTOS work, first implement the dispatcher and instrumentation in user space. Do not modify the production Linux scheduler or install a new kernel to create the appearance of kernel-level novelty. A kernel patch is a separate, isolated research gate and requires evidence that user-space mechanisms cannot address the measured limitation.

For AUTOSAR, keep standard PHM/Execution Management/State Management API use separate from project-owned algorithms. QAPS is a project-level queue/progress classifier; it must be labeled PHM-inspired if the selected CAPI does not provide the corresponding standard API. For SPE, SHMP is a project-defined protocol and must first pass emulator fault-injection tests.

Do not claim novelty from naming an algorithm. Complete a related-work comparison before claiming novelty, and retain negative results when a new design loses throughput, increases jitter, or creates false alarms.

