# Run <RUN-ID>

Template only; copy into run directory as summary.md and pair with manifest.json.
- Experiment/task/track and hypothesis:
- Test ID, platform, environment ID, evidence class, OS, kernel, toolchain, build, hardware model/revision/inventory reference:
- `source_commit`, dirty-state disclosure, config/catalogue hashes, seed, variant:
- Drain duration/policy and CLOCK_MONOTONIC source/domain/resolution/uncertainty, freshness-uncertainty limit:
- Suspend/reboot/domain-change observations and handling; timestamp-instrumentation mode/overhead:
- Baseline / paired run IDs and controlled conditions:
- Actual sanitized reproduction commands and exit codes:
- Offered load and achieved load (value and unit):
- Expected behavior and acceptance criteria:
- Observed behavior, raw evidence paths / artifact checksums:
- Released count and terminal counts (`completed_on_time`, `late`, `dropped`, `expired`, `unfinished_after_drain`):
- Service `deadline_miss_count` / `deadline_miss_rate` (separate from terminal counts):
- Work-completion latency = `work_completion_ns - release_ns` for every job with work completion; result-delivery latency = `result_delivery_ns - release_ns` for the first valid delivery per released job. Record each population's sample count and p50/p95/p99/max observed in ns, trace loss, and clock/thermal limitations:
- `analysis_version`, concise `result_summary`, artifact path/checksum entries:
- Guardrails, unexpected failures, deviations and status:
- TS/session links:
- Next run or analysis:
