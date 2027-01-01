from __future__ import annotations

from dataclasses import dataclass
from typing import TypedDict

from mapping_milp_cli import Options


class PhaseTimingRecord(TypedDict):
    name: str
    started_offset_ns: int
    finished_offset_ns: int
    elapsed_ns: int


class ProcessTimingRecord(TypedDict):
    clock: str
    elapsed_scope: str
    elapsed_ns_at_record: int
    requested_end_to_end_budget_ms: int | None
    budget_exhausted_at_record: bool
    phases: list[PhaseTimingRecord]


@dataclass(frozen=True, slots=True)
class PhaseTiming:
    name: str
    started_ns: int
    finished_ns: int

    def record(self, process_started_ns: int) -> PhaseTimingRecord:
        return {
            "name": self.name,
            "started_offset_ns": self.started_ns - process_started_ns,
            "finished_offset_ns": self.finished_ns - process_started_ns,
            "elapsed_ns": self.finished_ns - self.started_ns,
        }


def remaining_solver_time_limit(options: Options,
                                elapsed_seconds: float) -> float | None:
    if options.maximum_end_to_end_time_seconds is None:
        return options.time_limit_seconds
    remaining = max(
        options.maximum_end_to_end_time_seconds - elapsed_seconds, 0.0)
    if options.time_limit_seconds is None:
        return remaining
    return min(options.time_limit_seconds, remaining)


def process_timing_record(
        phases: list[PhaseTiming], process_started_ns: int,
        record_ready_ns: int, maximum_end_to_end_time_seconds: float | None,
) -> ProcessTimingRecord:
    elapsed_ns = record_ready_ns - process_started_ns
    budget_ns = (None if maximum_end_to_end_time_seconds is None else
                 int(maximum_end_to_end_time_seconds * 1_000_000_000))
    return {
        "clock": "perf_counter_ns",
        "elapsed_scope": (
            "process_start_through_record_construction_excludes_stdout_flush_"
            "and_process_teardown"
        ),
        "elapsed_ns_at_record": elapsed_ns,
        "requested_end_to_end_budget_ms": (
            None if budget_ns is None else budget_ns // 1_000_000
        ),
        "budget_exhausted_at_record": (
            budget_ns is not None and elapsed_ns >= budget_ns
        ),
        "phases": [phase.record(process_started_ns) for phase in phases],
    }
