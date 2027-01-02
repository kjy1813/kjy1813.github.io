from __future__ import annotations

import sqlite3
from contextlib import closing
from dataclasses import dataclass
from pathlib import Path
from typing import Final

FLOAT_BYTES: Final = 4
READS_AND_WRITES_PER_THREAD: Final = 2


class TraceValidationError(RuntimeError):
    def __init__(self, category: str, detail: str) -> None:
        self.category = category
        self.detail = detail
        super().__init__(f"kernel {category} mismatch: {detail}")


@dataclass(frozen=True, slots=True)
class KernelExpectation:
    process_basename: str
    short_name: str
    demangled_name: str
    device_id: int
    grid_x: int
    block_x: int
    operation_count: int
    period_ns: int


@dataclass(frozen=True, slots=True)
class KernelRow:
    start_ns: int
    end_ns: int
    process_basename: str
    process_key: int
    short_name: str
    demangled_name: str
    device_id: int
    context_id: int
    stream_id: int
    grid_x: int
    block_x: int


@dataclass(frozen=True, slots=True)
class ValidatedTrace:
    kernels: tuple[KernelRow, ...]
    window_start_ns: int
    window_end_ns: int
    excluded_unrelated_rows: int


def compute_logical_bytes_per_kernel(grid_x: int, block_x: int) -> int:
    return grid_x * block_x * FLOAT_BYTES * READS_AND_WRITES_PER_THREAD


def load_kernel_rows(sqlite_path: Path) -> list[KernelRow]:
    query = """
        SELECT k.start, k.end, p.name, k.globalPid, short.value, demangled.value,
               k.deviceId, k.contextId, k.streamId, k.gridX, k.blockX
        FROM CUPTI_ACTIVITY_KIND_KERNEL AS k
        JOIN StringIds AS short ON short.id = k.shortName
        JOIN StringIds AS demangled ON demangled.id = k.demangledName
        JOIN PROCESSES AS p ON p.globalPid = k.globalPid
        ORDER BY k.start
    """
    uri = f"file:{sqlite_path}?mode=ro"
    with closing(sqlite3.connect(uri, uri=True)) as connection:
        raw_rows = connection.execute(query).fetchall()
    return [
        KernelRow(
            start_ns=int(row[0]),
            end_ns=int(row[1]),
            process_basename=Path(str(row[2])).name,
            process_key=int(row[3]),
            short_name=str(row[4]),
            demangled_name=str(row[5]),
            device_id=int(row[6]),
            context_id=int(row[7]),
            stream_id=int(row[8]),
            grid_x=int(row[9]),
            block_x=int(row[10]),
        )
        for row in raw_rows
    ]


def validate_target_trace(
    rows: list[KernelRow], expectation: KernelExpectation
) -> ValidatedTrace:
    target: list[KernelRow] = []
    excluded = 0
    for row in rows:
        process_matches = row.process_basename == expectation.process_basename
        name_matches = row.short_name == expectation.short_name
        if not process_matches and not name_matches:
            excluded += 1
            continue
        if not process_matches:
            raise TraceValidationError("process", row.process_basename)
        if not name_matches or row.demangled_name != expectation.demangled_name:
            raise TraceValidationError("name", row.short_name)
        if row.device_id != expectation.device_id:
            raise TraceValidationError("device", str(row.device_id))
        if row.grid_x != expectation.grid_x or row.block_x != expectation.block_x:
            raise TraceValidationError(
                "launch geometry", f"grid={row.grid_x}, block={row.block_x}"
            )
        if row.end_ns <= row.start_ns:
            raise TraceValidationError("interval", f"[{row.start_ns}, {row.end_ns})")
        target.append(row)

    target.sort(key=lambda row: row.start_ns)
    if len(target) != expectation.operation_count:
        raise TraceValidationError(
            "count", f"expected {expectation.operation_count}, observed {len(target)}"
        )
    window_start = target[0].start_ns
    window_end = window_start + expectation.operation_count * expectation.period_ns
    if any(row.start_ns >= window_end for row in target):
        raise TraceValidationError("window", f"expected starts before {window_end}")
    if len({row.process_key for row in target}) != 1:
        raise TraceValidationError("process", "multiple process keys")
    if len({row.context_id for row in target}) != 1:
        raise TraceValidationError("context", "multiple contexts")
    if len({row.stream_id for row in target}) != 1:
        raise TraceValidationError("stream", "multiple streams")
    return ValidatedTrace(
        kernels=tuple(target),
        window_start_ns=window_start,
        window_end_ns=window_end,
        excluded_unrelated_rows=excluded,
    )
