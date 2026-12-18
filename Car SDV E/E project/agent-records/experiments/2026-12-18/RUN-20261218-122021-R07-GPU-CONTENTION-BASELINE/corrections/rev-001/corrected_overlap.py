from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class EvidenceError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class CpuAlignmentAudit:
    execution_bound_usable: bool
    work_window_excess_ns: int
    trace_window_excess_ns: int
    reason: str


@dataclass(frozen=True, slots=True)
class CpuTimingRow:
    worker_start_ns: int
    work_completion_ns: int
    trace_terminal_ns: int
    worker_wall_interval_ns: int
    worker_thread_cpu_interval_ns: int

    def alignment_audit(self) -> CpuAlignmentAudit:
        work_wall_ns = self.work_completion_ns - self.worker_start_ns
        trace_wall_ns = self.trace_terminal_ns - self.worker_start_ns
        return CpuAlignmentAudit(
            execution_bound_usable=False,
            work_window_excess_ns=max(0, self.worker_thread_cpu_interval_ns - work_wall_ns),
            trace_window_excess_ns=max(0, self.worker_thread_cpu_interval_ns - trace_wall_ns),
            reason="terminal thread-CPU sample has no enclosing monotonic timestamp",
        )


@dataclass(frozen=True, slots=True)
class LaunchRecord:
    sequence: int
    api_start_ns: int
    api_end_ns: int
    submit_start_ns: int
    submit_end_ns: int
    kernel_start_ns: int
    kernel_end_ns: int
    correlation_id: int


@dataclass(frozen=True, slots=True)
class OffsetBounds:
    lower_ns: int
    upper_ns: int


@dataclass(frozen=True, slots=True)
class MappedLaunch:
    api_start_lower_ns: int
    api_start_upper_ns: int
    kernel_start_lower_ns: int
    kernel_start_upper_ns: int
    kernel_end_lower_ns: int
    kernel_end_upper_ns: int


@dataclass(frozen=True, slots=True)
class PercentileResult:
    index_zero_based: int
    value: int


def common_offset_bounds(launches: tuple[LaunchRecord, ...]) -> OffsetBounds:
    if not launches:
        raise EvidenceError("at least one launch is required")
    lower_ns = max(launch.submit_start_ns - launch.api_start_ns for launch in launches)
    upper_ns = min(launch.submit_end_ns - launch.api_start_ns for launch in launches)
    if lower_ns > upper_ns:
        raise EvidenceError("launch brackets have no common clock offset")
    return OffsetBounds(lower_ns, upper_ns)


def map_launch(launch: LaunchRecord, bounds: OffsetBounds) -> MappedLaunch:
    return MappedLaunch(
        api_start_lower_ns=launch.api_start_ns + bounds.lower_ns,
        api_start_upper_ns=launch.api_start_ns + bounds.upper_ns,
        kernel_start_lower_ns=launch.kernel_start_ns + bounds.lower_ns,
        kernel_start_upper_ns=launch.kernel_start_ns + bounds.upper_ns,
        kernel_end_lower_ns=launch.kernel_end_ns + bounds.lower_ns,
        kernel_end_upper_ns=launch.kernel_end_ns + bounds.upper_ns,
    )


def lower_percentile(values: tuple[int, ...], percent: int) -> PercentileResult:
    if not values:
        raise EvidenceError("at least one percentile value is required")
    if percent < 0 or percent > 100:
        raise EvidenceError("percent must be between zero and one hundred")
    ordered = sorted(values)
    index = (len(ordered) - 1) * percent // 100
    return PercentileResult(index, ordered[index])
