#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline analyze.py > analysis.json

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from pathlib import Path
from typing import Final

import numpy as np

FILE_NAME: Final[re.Pattern[str]] = re.compile(
    r"ee-fullmap-(sparse|dense)-n(4|5|6)-r([1-5])-20261218\.jsonl"
)
FIXTURES: Final[tuple[str, ...]] = ("sparse", "dense")
MIDDLE_NODE_COUNTS: Final[tuple[int, ...]] = (4, 5, 6)
EQUIVALENCE_FIELDS: Final[tuple[str, ...]] = (
    "candidate_equivalent",
    "assignments_equivalent",
    "routes_equivalent",
    "validation_equivalent",
    "objective_equivalent",
    "metrics_equivalent",
)
TIMING_FIELDS: Final[dict[str, str]] = {
    "mapping_wall": "mapping_wall_elapsed_ns",
    "routing": "routing_elapsed_ns",
    "validator_evaluator": "validator_evaluator_elapsed_ns",
}
type JsonValue = None | bool | int | float | str | list[JsonValue] | JsonObject
type JsonObject = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class ArchiveError(RuntimeError):
    message: str

    def __str__(self) -> str:
        return self.message


def elapsed_summary(values: list[int]) -> dict[str, int | list[int]]:
    samples = np.asarray(values, dtype=np.int64)
    return {
        "samples": values,
        "median": int(np.median(samples)),
        "minimum": int(np.min(samples)),
        "maximum": int(np.max(samples)),
    }


def paired_timing(rows: list[dict], field: str) -> JsonObject:
    reference = [row["original_reference"][field] for row in rows]
    bfs = [row["bounded_bfs"][field] for row in rows]
    differences = [
        reference_value - bfs_value
        for reference_value, bfs_value in zip(reference, bfs, strict=True)
    ]
    return {
        "original_reference": elapsed_summary(reference),
        "bounded_bfs": elapsed_summary(bfs),
        "paired_reference_minus_bfs": elapsed_summary(differences),
    }


def capped_status(row: dict) -> str:
    complete = (
        row["reference_guard"]["status"] == "Complete"
        and row["comparison_complete"]
        and not row["search_truncated"]
    )
    if not complete or any(row[field] is None for field in EQUIVALENCE_FIELDS):
        return "UNKNOWN"
    if all(row[field] for field in EQUIVALENCE_FIELDS):
        return "CAPPED_MATCH"
    return "CAPPED_MISMATCH"


def method_status(rows: list[dict], method: str) -> dict[str, list[str]]:
    return {
        "method": [row[method]["method_status"] for row in rows],
        "candidate": [row[method]["candidate_status"] for row in rows],
        "validation": [row[method]["validation_status"] for row in rows],
    }


def condition_analysis(
    fixture: str, middle_nodes: int, rows: list[dict]
) -> JsonObject:
    selected = [
        row
        for row in rows
        if row["fixture"] == fixture and row["middle_nodes"] == middle_nodes
    ]
    selected.sort(key=lambda row: row["seed"])
    if len(selected) != 5:
        raise ArchiveError(f"expected five rows for {fixture} n={middle_nodes}")
    return {
        "fixture": fixture,
        "middle_nodes": middle_nodes,
        "graph": {
            field: selected[0][field]
            for field in (
                "node_count",
                "directed_link_count",
                "function_count",
                "edge_count",
            )
        },
        "seeds": [row["seed"] for row in selected],
        "orders": [row["order"] for row in selected],
        "limits": selected[0]["limits"],
        "comparison_status": [capped_status(row) for row in selected],
        "statuses": {
            "original_reference": method_status(selected, "original_reference"),
            "bounded_bfs": method_status(selected, "bounded_bfs"),
        },
        "equivalence": {
            **{field: [row[field] for row in selected] for field in EQUIVALENCE_FIELDS},
            "mapping_assignments_and_routes": [
                row["assignments_equivalent"] and row["routes_equivalent"]
                for row in selected
            ],
            "feasibility": [row["validation_equivalent"] for row in selected],
        },
        "timings_ns": {
            name: paired_timing(selected, field)
            for name, field in TIMING_FIELDS.items()
        },
        "reference_guard": {
            "status": [row["reference_guard"]["status"] for row in selected],
            "elapsed_ns": [row["reference_guard"]["elapsed_ns"] for row in selected],
            "path_exploration_steps": [
                row["reference_guard"]["path_exploration_steps"] for row in selected
            ],
            "completed_paths": [
                row["reference_guard"]["completed_paths"] for row in selected
            ],
            "node_pairs_checked": [
                row["reference_guard"]["node_pairs_checked"] for row in selected
            ],
            "outside_timed_mapping_call": True,
        },
        "materialized_completed_path_count": {
            method: [row[method]["materialized_completed_path_count"] for row in selected]
            for method in ("original_reference", "bounded_bfs")
        },
        "objectives": {
            method: [row[method]["objective"] for row in selected]
            for method in ("original_reference", "bounded_bfs")
        },
    }


def main() -> None:
    bundle = Path(__file__).resolve().parent
    paths = sorted((bundle / "raw").glob("*.jsonl"))
    if len(paths) != 30:
        raise ArchiveError("expected exactly 30 successful raw JSONL files")
    rows: list[dict] = []
    metadata: dict | None = None
    for path in paths:
        name = FILE_NAME.fullmatch(path.name)
        if name is None:
            raise ArchiveError(f"unexpected raw filename: {path.name}")
        records = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
        if len(records) != 2 or records[0]["record_type"] != "metadata":
            raise ArchiveError(f"unexpected records in {path.name}")
        if metadata is None:
            metadata = records[0]
        elif metadata != records[0]:
            raise ArchiveError("metadata differs across successful files")
        row = records[1]
        expected = (name.group(1), int(name.group(2)), int(name.group(3)))
        observed = (row["fixture"], row["middle_nodes"], row["seed"])
        if observed != expected:
            raise ArchiveError(f"filename/content mismatch in {path.name}")
        rows.append(row)
    if metadata is None:
        raise ArchiveError("metadata is unavailable")
    failed_path = bundle / "failed" / "ee-fullmap-sparse-n2-r1-20261218.jsonl"
    if failed_path.read_bytes() != b"":
        raise ArchiveError("failed n2 stdout must remain byte-empty")

    conditions = [
        condition_analysis(fixture, middle_nodes, rows)
        for fixture in FIXTURES
        for middle_nodes in MIDDLE_NODE_COUNTS
    ]
    correctness = {
        field: sum(row[field] is True for row in rows) for field in EQUIVALENCE_FIELDS
    }
    correctness.update(
        {
            "mapping_equivalent": sum(
                row["assignments_equivalent"] is True
                and row["routes_equivalent"] is True
                for row in rows
            ),
            "feasibility_equivalent": sum(
                row["validation_equivalent"] is True for row in rows
            ),
            "comparison_complete": sum(row["comparison_complete"] for row in rows),
            "search_truncated": sum(row["search_truncated"] for row in rows),
            "capped_match": sum(capped_status(row) == "CAPPED_MATCH" for row in rows),
        }
    )
    output = {
        "analysis_version": "ee03-agx-full-mapping-v1",
        "source_file_counts": {"successful_comparisons": 30, "failed_attempts": 1},
        "source_revision": {
            "emitted": metadata["current_source_revision"],
            "status": "dirty",
        },
        "reference_source_commit": metadata["reference_source_commit"],
        "correctness": correctness,
        "conditions": conditions,
        "failed_attempt": {
            "fixture": "sparse",
            "middle_nodes": 2,
            "repetition": 1,
            "exit_code": 2,
            "reason": "CLI accepts middle_nodes only in the inclusive range [4,8]",
            "archived_stdout_bytes": 0,
            "stderr_archived": False,
        },
        "formulas": {
            "paired_difference_ns": "original_reference_ns - bounded_bfs_ns per repetition",
            "median": "numpy.median of the five retained integer samples; serialized as int",
            "mapping_equivalent": "assignments_equivalent AND routes_equivalent",
            "capped_match": "complete guard and comparison, no truncation, and all six emitted equivalence fields true",
        },
        "coverage_limits": {
            "fixtures": ["sparse", "dense"],
            "middle_nodes": [4, 5, 6],
            "repetitions_per_condition": 5,
            "reference_path_cap": 100000,
            "guard_step_cap": 50000000,
            "bfs_step_cap": 50000000,
            "status_scope": "CAPPED_MATCH is observed agreement in these capped fixtures, not algorithmic equality",
            "timing_scope": "single-call observations; routing and validator/evaluator are instrumented portions within mapping wall time and are not additive",
            "reference_guard_scope": "all ordered node pairs; preflight elapsed time is outside the timed reference mapping call",
            "path_count_scope": "materialized completed LinkPath vectors retained; not bytes, allocations, or RSS",
            "environment_scope": "no continuous thermal/frequency monitoring, clock-uncertainty measurement, or isolation proof",
            "claims_excluded": [
                "generalized or causal speedup",
                "algorithmic equality outside retained fixtures and caps",
                "memory-byte or RSS reduction",
                "physical-network, schedulability, hard-real-time, or architecture-superiority result",
            ],
        },
    }
    print(json.dumps(output, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
