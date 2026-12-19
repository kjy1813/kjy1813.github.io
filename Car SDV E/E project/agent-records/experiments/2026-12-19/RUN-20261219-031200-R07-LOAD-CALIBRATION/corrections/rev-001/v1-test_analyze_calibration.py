#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline -m pytest test_analyze_calibration.py

from __future__ import annotations

from analyze_calibration import Interval, interval_union_ns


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
