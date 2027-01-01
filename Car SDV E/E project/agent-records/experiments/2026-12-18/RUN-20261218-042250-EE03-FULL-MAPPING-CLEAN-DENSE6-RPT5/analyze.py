#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# --- How to run ---
# From this bundle: uv run --offline analyze.py > analysis.json

from __future__ import annotations

import json
import re
import statistics
from dataclasses import dataclass
from pathlib import Path
from typing import Final, TypedDict

FILE_NAME: Final[re.Pattern[str]] = re.compile(
    r"ee-clean-dense6-r([1-5])-20261218\.jsonl"
)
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
EXPECTED_ORDERS: Final[list[str]] = [
    "reference-first",
    "bfs-first",
    "reference-first",
    "bfs-first",
    "reference-first",
]


class ElapsedSummary(TypedDict):
    samples: list[int]
    median: int
    minimum: int
    maximum: int


class PairedTiming(TypedDict):
    original_reference: ElapsedSummary
    bounded_bfs: ElapsedSummary
    paired_reference_minus_bfs: ElapsedSummary


@dataclass(frozen=True, slots=True)
class ArchiveError(RuntimeError):
    message: str

    def __str__(self) -> str:
        return self.message


def elapsed_summary(values: list[int]) -> ElapsedSummary:
    return {
        "samples": values,
        "median": int(statistics.median(values)),
        "minimum": min(values),
        "maximum": max(values),
    }


def paired_timing(rows: list[dict], field: str) -> PairedTiming:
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


def load_rows(bundle: Path) -> tuple[dict, list[dict]]:
    paths = sorted((bundle / "raw").glob("*.jsonl"))
    if len(paths) != 5:
        raise ArchiveError("expected exactly five raw JSONL files")
    rows: list[dict] = []
    metadata: dict | None = None
    for path in paths:
        name = FILE_NAME.fullmatch(path.name)
        if name is None:
            raise ArchiveError(f"unexpected raw filename: {path.name}")
        records = [
            json.loads(line)
            for line in path.read_text(encoding="utf-8").splitlines()
        ]
        if len(records) != 2 or records[0]["record_type"] != "metadata":
            raise ArchiveError(f"unexpected records in {path.name}")
        if metadata is None:
            metadata = records[0]
        elif metadata != records[0]:
            raise ArchiveError("metadata differs across raw files")
        row = records[1]
        repetition = int(name.group(1))
        if (row["fixture"], row["middle_nodes"], row["seed"]) != (
            "dense",
            6,
            repetition,
        ):
            raise ArchiveError(f"filename/content mismatch in {path.name}")
        rows.append(row)
    if metadata is None:
        raise ArchiveError("metadata is unavailable")
    rows.sort(key=lambda row: row["seed"])
    if [row["order"] for row in rows] != EXPECTED_ORDERS:
        raise ArchiveError("paired-method order does not match the run plan")
    return metadata, rows


def main() -> None:
    metadata, rows = load_rows(Path(__file__).resolve().parent)
    runs = [dict(row, repetition=row["seed"], comparison_status=capped_status(row)) for row in rows]
    correctness = {
        field: sum(row[field] is True for row in rows) for field in EQUIVALENCE_FIELDS
    }
    correctness.update(
        {
            "comparison_complete": sum(row["comparison_complete"] for row in rows),
            "search_truncated": sum(row["search_truncated"] for row in rows),
            "capped_match": sum(capped_status(row) == "CAPPED_MATCH" for row in rows),
        }
    )
    output = {
        "analysis_version": "ee03-clean-dense6-v1",
        "source_file_count": 5,
        "source_revision": {
            "emitted": metadata["current_source_revision"],
            "build_time_status": "clean",
        },
        "reference_source_commit": metadata["reference_source_commit"],
        "orders": [row["order"] for row in rows],
        "correctness": correctness,
        "runs": runs,
        "timings_ns": {
            name: paired_timing(rows, field)
            for name, field in TIMING_FIELDS.items()
        },
        "reference_guard": {
            field: [row["reference_guard"][field] for row in rows]
            for field in (
                "status",
                "elapsed_ns",
                "path_exploration_steps",
                "completed_paths",
                "node_pairs_checked",
            )
        },
        "materialized_completed_path_count": {
            method: [row[method]["materialized_completed_path_count"] for row in rows]
            for method in ("original_reference", "bounded_bfs")
        },
        "dirty_archive_comparison": {
            "run_id": "RUN-20261218-EE03-FULL-MAPPING-RPT5",
            "source_revision_status": "dirty",
            "qualified_only": True,
            "timing_medians_ns": {
                "mapping_wall": {"original_reference": 5057026, "bounded_bfs": 147234},
                "routing": {"original_reference": 4819902, "bounded_bfs": 10785},
                "validator_evaluator": {"original_reference": 132898, "bounded_bfs": 67969},
            },
            "qualification": "separate sequential observations with different build provenance and uncontrolled thermal, frequency, host-isolation, and clock uncertainty; descriptive comparison only",
        },
        "formulas": {
            "paired_difference_ns": "original_reference_ns - bounded_bfs_ns for the same repetition",
            "median": "statistics.median of five retained integer samples",
            "capped_match": "complete guard and comparison, no truncation, and all six emitted equivalence fields true",
        },
        "coverage_limits": {
            "fixture": "dense",
            "middle_nodes": 6,
            "seeds": [1, 2, 3, 4, 5],
            "reference_path_cap": 100000,
            "guard_step_cap": 50000000,
            "bfs_step_cap": 50000000,
            "clean_scope": "build-time source provenance only",
            "timing_scope": "five sequential single-call observations; no confidence, causality, generalized performance, or speedup claim",
            "path_count_scope": "materialized completed LinkPath vectors; not bytes, allocations, or RSS",
            "environment_scope": "no continuous thermal/frequency telemetry, fixed-clock proof, host-isolation proof, or measured clock uncertainty",
        },
    }
    print(json.dumps(output, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
