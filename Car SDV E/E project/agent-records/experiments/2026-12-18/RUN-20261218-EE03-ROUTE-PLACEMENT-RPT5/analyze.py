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
from collections import defaultdict
from pathlib import Path
from typing import Final

import numpy as np

ROUTE_NAME: Final[re.Pattern[str]] = re.compile(r"ee-route-(sparse|dense)-n(2|4|6)-r([1-5])-20261218\.jsonl")
PLACEMENT_NAME: Final[re.Pattern[str]] = re.compile(r"ee-placement-r([1-5])-20261218\.jsonl")
TOPOLOGY_ORDER: Final[tuple[str, ...]] = ("distributed", "domain", "zonal")
STRATEGY_ORDER: Final[tuple[str, ...]] = ("manual", "capacity-aware", "communication-aware", "exhaustive-oracle")


def read_jsonl(path: Path) -> list[dict]:
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]


def elapsed_summary(values: list[int]) -> dict[str, int | list[int]]:
    samples = np.asarray(values, dtype=np.int64)
    return {
        "samples_in_repetition_order": values,
        "median": int(np.median(samples)),
        "minimum": int(np.min(samples)),
        "maximum": int(np.max(samples)),
    }


def routing_analysis(paths: list[Path]) -> dict:
    rows: list[tuple[str, int, int, dict]] = []
    metadata: dict | None = None
    for path in paths:
        name = ROUTE_NAME.fullmatch(path.name)
        if name is None:
            raise RuntimeError(f"unexpected routing filename: {path.name}")
        records = read_jsonl(path)
        if len(records) != 2 or records[0]["record_type"] != "metadata":
            raise RuntimeError(f"unexpected routing records: {path.name}")
        if metadata is None:
            metadata = records[0]
        elif metadata != records[0]:
            raise RuntimeError("routing metadata differs across source files")
        rows.append((name.group(1), int(name.group(2)), int(name.group(3)), records[1]))

    conditions: list[dict] = []
    for fixture in ("sparse", "dense"):
        for middle_nodes in (2, 4, 6):
            selected = sorted(
                (row for row in rows if row[0] == fixture and row[1] == middle_nodes),
                key=lambda row: row[2],
            )
            comparisons = [row[3] for row in selected]
            reference_ns = [row["original_reference"]["elapsed_ns"] for row in comparisons]
            bfs_ns = [row["bounded_bfs"]["elapsed_ns"] for row in comparisons]
            conditions.append({
                "fixture": fixture,
                "middle_nodes": middle_nodes,
                "seeds": [row["seed"] for row in comparisons],
                "orders": [row["order"] for row in comparisons],
                "observed_wall_elapsed_ns": {
                    "original_reference": elapsed_summary(reference_ns),
                    "bounded_bfs": elapsed_summary(bfs_ns),
                },
                "materialized_completed_path_count": {
                    "reference": [
                        row["original_reference"]["materialized_completed_path_count"]
                        for row in comparisons
                    ],
                    "bounded_bfs": [
                        row["bounded_bfs"]["materialized_completed_path_count"]
                        for row in comparisons
                    ],
                },
                "reference_guard": {
                    "elapsed_ns": [row["reference_guard"]["elapsed_ns"] for row in comparisons],
                    "path_exploration_steps": [
                        row["reference_guard"]["path_exploration_steps"] for row in comparisons
                    ],
                    "completed_paths": [
                        row["reference_guard"]["completed_paths"] for row in comparisons
                    ],
                },
                "bounded_bfs_path_exploration_steps": [
                    row["bounded_bfs"]["path_exploration_steps"] for row in comparisons
                ],
                "routes_equivalent": [row["routes_equivalent"] for row in comparisons],
            })
    return {
        "source_file_count": len(paths),
        "metadata": metadata,
        "correctness": {
            "routes_equivalent_count": sum(row[3]["routes_equivalent"] for row in rows),
            "comparison_complete_count": sum(row[3]["comparison_complete"] for row in rows),
            "full_search_count": sum(
                row[3]["reference_guard"]["status"] == "Complete"
                and row[3]["comparison_complete"]
                and not row[3]["search_truncated"]
                for row in rows
            ),
            "search_truncated_count": sum(row[3]["search_truncated"] for row in rows),
        },
        "full_search_definition": (
            "The reference safety preflight completed and the comparison was not truncated; "
            "bounded BFS selected an equivalent route but did not enumerate the full route space."
        ),
        "conditions": conditions,
    }


def normalized_placement(records: list[dict]) -> list[dict]:
    normalized: list[dict] = []
    for record in records:
        item = dict(record)
        item.pop("elapsed_ns", None)
        normalized.append(item)
    return normalized


def placement_analysis(paths: list[Path]) -> dict:
    runs: list[tuple[int, list[dict]]] = []
    for path in paths:
        name = PLACEMENT_NAME.fullmatch(path.name)
        if name is None:
            raise RuntimeError(f"unexpected placement filename: {path.name}")
        records = read_jsonl(path)
        if len(records) != 772:
            raise RuntimeError(f"unexpected placement record count: {path.name}")
        runs.append((int(name.group(1)), records))
    runs.sort(key=lambda run: run[0])
    baseline = normalized_placement(runs[0][1])
    invariant = all(normalized_placement(records) == baseline for _, records in runs[1:])
    first = runs[0][1]
    topology_records = [record for record in first if record["record_type"] == "topology"]
    resources_equal = len({
        (
            row["function_count"], row["edge_count"], row["scenario_count"],
            row["node_count"], row["directed_link_count"],
            row["total_cpu_capacity_microcores"], row["total_memory_capacity_bytes"],
            row["total_directed_link_capacity_bytes_per_second"],
        )
        for row in topology_records
    }) == 1

    results_by_run: list[dict[tuple[str, str], dict]] = []
    for _, records in runs:
        results_by_run.append({
            (record["topology"], record["strategy"]): record
            for record in records if record["record_type"] == "result"
        })
    conditions: list[dict] = []
    for topology in TOPOLOGY_ORDER:
        for strategy in STRATEGY_ORDER:
            key = (topology, strategy)
            result = results_by_run[0][key]
            elapsed = [run[key]["elapsed_ns"] for run in results_by_run]
            assignments = {
                row["function"]: row["node"] for row in first
                if row["record_type"] == "assignment"
                and (row["topology"], row["strategy"]) == key
            }
            routes = {
                row["edge"]: row["links"] for row in first
                if row["record_type"] == "route"
                and (row["topology"], row["strategy"]) == key
            }
            scenario_metrics = [
                {field: value for field, value in row.items()
                 if field not in {"record_type", "topology", "strategy"}}
                for row in first if row["record_type"] == "scenario_headroom"
                and (row["topology"], row["strategy"]) == key
            ]
            conditions.append({
                "topology": topology,
                "strategy": strategy,
                "status": result["status"],
                "validation_status": result["validation_status"],
                "observed_host_elapsed_ns": elapsed_summary(elapsed),
                "search": {
                    field: result[field] for field in (
                        "assignment_combinations_evaluated", "route_combinations_evaluated",
                        "path_exploration_steps", "path_exploration_limit_reached",
                        "assignment_space_complete", "routing_space_complete",
                    )
                },
                "modeled_objective_components_ppm": {
                    field: result[field] for field in (
                        "worst_cpu_utilization_ppm", "worst_memory_utilization_ppm",
                        "worst_link_utilization_ppm",
                        "aggregate_routed_traffic_utilization_ppm",
                    )
                },
                "assignment": assignments,
                "routes": routes,
                "modeled_scenario_cpu_traffic_headroom": scenario_metrics,
            })
    exhaustive = [row for row in conditions if row["strategy"] == "exhaustive-oracle"]
    return {
        "source_file_count": len(paths),
        "record_count_per_file": 772,
        "result_condition_count": len(conditions),
        "topologies": topology_records,
        "topology_resources_equal": resources_equal,
        "modeled_outputs_invariant_across_repetitions": invariant,
        "all_results_feasible": all(row["validation_status"] == "Feasible" for row in conditions),
        "all_exhaustive_searches_complete": all(
            row["search"]["assignment_space_complete"]
            and row["search"]["routing_space_complete"]
            and not row["search"]["path_exploration_limit_reached"]
            for row in exhaustive
        ),
        "conditions": conditions,
        "exhaustive_oracle_topology_comparison": [
            {
                "topology": row["topology"],
                "modeled_objective_components_ppm": row["modeled_objective_components_ppm"],
                "modeled_scenario_cpu_traffic_headroom":
                    row["modeled_scenario_cpu_traffic_headroom"],
            }
            for row in exhaustive
        ],
    }


def main() -> None:
    bundle = Path(__file__).resolve().parent
    raw = bundle / "raw"
    route_paths = sorted(raw.glob("ee-route-*-20261218.jsonl"))
    placement_paths = sorted(raw.glob("ee-placement-r*-20261218.jsonl"))
    if len(route_paths) != 30 or len(placement_paths) != 5:
        raise RuntimeError("expected 30 routing and 5 placement source files")
    output = {
        "analysis_version": "ee03-agx-routing-placement-v1",
        "routing": routing_analysis(route_paths),
        "placement": placement_analysis(placement_paths),
        "metric_classes": {
            "measured": [
                "routing original_reference.elapsed_ns", "routing bounded_bfs.elapsed_ns",
                "routing reference_guard.elapsed_ns", "placement result.elapsed_ns",
            ],
            "generated_modeled": [
                "placement objective ppm", "placement CPU and memory utilization",
                "placement traffic", "placement headroom",
            ],
            "algorithmic_counts_not_memory_bytes": [
                "routing materialized_completed_path_count", "path exploration steps",
                "placement combinations evaluated",
            ],
        },
        "claim_limits": {
            "confidence_claim": "none; five samples per condition",
            "routing_claim": "selected routes matched in 30 complete, untruncated comparisons",
            "placement_claim": "all emitted candidates were feasible; only exhaustive-oracle searches were complete",
            "excluded_claims": [
                "no total mapping algorithm before/after claim",
                "no bytes or RSS claim from completed-path counts",
                "no calibrated AGX resource, schedulability, physical-network, architecture-superiority, or hard-real-time claim",
                "no causal speedup claim from single-call elapsed samples",
            ],
            "reference_timing_boundary": "safety preflight excluded from the timed original reference call",
        },
    }
    print(json.dumps(output, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
