#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline -m pytest test_analyze_calibration.py

from __future__ import annotations

from dataclasses import replace

import pytest

from analyze_calibration import Interval, interval_union_ns
from calibration_profiler import (
    KernelExpectation,
    KernelRow,
    TraceValidationError,
    compute_logical_bytes_per_kernel,
    validate_target_trace,
)


def test_interval_union_merges_overlap_and_adjacency() -> None:
    # Given
    intervals = (
        Interval(start_ns=10, end_ns=20),
        Interval(start_ns=15, end_ns=25),
        Interval(start_ns=25, end_ns=30),
        Interval(start_ns=40, end_ns=45),
    )

    # When
    duration_ns = interval_union_ns(intervals)

    # Then
    assert duration_ns == 25


def expected_compute_trace() -> tuple[KernelExpectation, list[KernelRow]]:
    expectation = KernelExpectation(
        process_basename="runtime_contention_gpu",
        short_name="compute_kernel",
        demangled_name="<unnamed>::compute_kernel(float *, unsigned long, unsigned int)",
        device_id=0,
        grid_x=256,
        block_x=256,
        operation_count=12,
        period_ns=20_000_000,
    )
    rows = [
        KernelRow(
            start_ns=index * 20_000_000,
            end_ns=index * 20_000_000 + 2_000_000,
            process_basename="runtime_contention_gpu",
            process_key=1,
            short_name="compute_kernel",
            demangled_name=expectation.demangled_name,
            device_id=0,
            context_id=1,
            stream_id=7,
            grid_x=256,
            block_x=256,
        )
        for index in range(12)
    ]
    return expectation, rows


def test_compute_logical_bytes_when_one_read_and_write_per_thread() -> None:
    assert compute_logical_bytes_per_kernel(grid_x=256, block_x=256) == 524_288


def test_target_trace_when_unrelated_kernel_exists() -> None:
    expectation, rows = expected_compute_trace()
    unrelated = replace(
        rows[0],
        process_basename="system_helper",
        short_name="helper_kernel",
        demangled_name="helper_kernel()",
    )

    trace = validate_target_trace([unrelated, *rows], expectation)

    assert len(trace.kernels) == 12
    assert trace.excluded_unrelated_rows == 1
    assert trace.window_start_ns == 0
    assert trace.window_end_ns == 240_000_000


@pytest.mark.parametrize(
    ("field", "value", "message"),
    [
        ("process_basename", "other_process", "process"),
        ("device_id", 1, "device"),
        ("short_name", "other_kernel", "name"),
    ],
)
def test_target_trace_rejects_partial_identity_mismatch(
    field: str, value: str | int, message: str
) -> None:
    expectation, rows = expected_compute_trace()
    rows[0] = replace(rows[0], **{field: value})

    with pytest.raises(TraceValidationError, match=message):
        validate_target_trace(rows, expectation)


def test_target_trace_rejects_wrong_count() -> None:
    expectation, rows = expected_compute_trace()

    with pytest.raises(TraceValidationError, match="count"):
        validate_target_trace(rows[:-1], expectation)


def test_target_trace_rejects_multiple_process_keys() -> None:
    expectation, rows = expected_compute_trace()
    rows[-1] = replace(rows[-1], process_key=2)

    with pytest.raises(TraceValidationError, match="process"):
        validate_target_trace(rows, expectation)


def test_target_trace_rejects_kernel_start_outside_window() -> None:
    expectation, rows = expected_compute_trace()
    rows[-1] = replace(rows[-1], start_ns=240_000_000, end_ns=242_000_000)

    with pytest.raises(TraceValidationError, match="window"):
        validate_target_trace(rows, expectation)
