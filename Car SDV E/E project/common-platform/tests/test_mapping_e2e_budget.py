#!/usr/bin/env python3

from __future__ import annotations

import json
from math import isclose
from pathlib import Path
import subprocess
import sys


TOOLS = Path(__file__).parents[1] / "tools"
MILP_SCRIPT = TOOLS / "mapping_milp.py"
sys.path.insert(0, str(TOOLS))

import mapping_milp  # noqa: E402
from mapping_milp_cli import parse  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def run_bridge(provider: Path, mode: str, budget_ms: int,
               inner_wall_ms: int | None = None) -> tuple[int, dict[str, JsonValue]]:
    command = [
        str(provider), "--fixture", "tradeoff", "--objective", "nominal",
        mode, "--max-end-to-end-time-ms", str(budget_ms),
    ]
    if inner_wall_ms is not None:
        command.extend(("--max-wall-time-ms", str(inner_wall_ms)))
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def run_milp(provider: Path, budget_ms: int) -> tuple[int, dict[str, JsonValue]]:
    completed = subprocess.run(
        [sys.executable, str(MILP_SCRIPT), "--provider", str(provider),
         "--fixture", "tradeoff", "--objective", "nominal",
         "--max-end-to-end-time-ms", str(budget_ms)],
        check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def check_real_milp_validation(provider: Path) -> int:
    code, record = run_milp(provider, 10_000)
    phases = record["timing"]["phases"]
    if code == 77:
        unavailable = (
            record["result_status"] == "solver_unavailable"
            and all(phase["name"] != "candidate_validation_process"
                    for phase in phases)
        )
        if not unavailable:
            return check(False, "missing MILP solver reports explicit unavailability")
        print("SKIP: real Python MILP solver is unavailable")
        return 77
    assignments = record.get("assignment_node_indices")
    routes = record.get("route_candidate_indices")
    assert isinstance(assignments, list)
    assert isinstance(routes, list)
    revalidated = subprocess.run(
        [str(provider), "--fixture", "tradeoff", "--objective", "nominal",
         "--validate-candidate",
         *[item for node in assignments
           for item in ("--assignment-node", str(node))],
         *[item for route in routes
           for item in ("--route-candidate", str(route))]],
        check=False, capture_output=True, text=True)
    revalidated_record: JsonValue = json.loads(revalidated.stdout)
    assert isinstance(revalidated_record, dict)
    return check(
        code == 0
        and record["feasible_incumbent"] is True
        and record["incumbent_provenance"] ==
            "scipy_decoded_cpp_revalidated"
        and assignments == [0, 1, 1, 2]
        and routes == [2]
        and record["objective_numerator"] == 1_862_000_000
        and record["objective_denominator"] == 300_000_000
        and record["cpp_candidate"]["candidate_status"] == "feasible"
        and record["cpp_candidate"]["validation_status"] == "feasible"
        and revalidated.returncode == 0
        and revalidated_record["objective_numerator"] ==
            record["objective_numerator"]
        and revalidated_record["objective_denominator"] ==
            record["objective_denominator"]
        and record["source_revision"] ==
            record["cpp_candidate"]["source_revision"]
        and sum(phase["name"] == "candidate_validation_process"
                 for phase in phases) == 1,
        "real Python MILP emits the exact C++-revalidated incumbent")


def main() -> int:
    if len(sys.argv) not in (2, 3):
        print("test_mapping_e2e_budget.py PROVIDER [--real-milp-validation]",
              file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    if len(sys.argv) == 3:
        if sys.argv[2] != "--real-milp-validation":
            print("unknown test mode", file=sys.stderr)
            return 2
        return check_real_milp_validation(provider)
    expired_results = [
        run_bridge(provider, mode, 0)
        for mode in ("--oracle", "--local-search", "--greedy")
    ]
    retained_code, retained = run_bridge(
        provider, "--local-search", 500, inner_wall_ms=0)
    greedy_code, greedy = run_bridge(provider, "--greedy", 1_000)
    expired_milp_code, expired_milp = run_milp(provider, 0)
    options = parse([
        "--provider", str(provider), "--fixture", "tradeoff",
        "--objective", "nominal", "--max-end-to-end-time-ms", "100",
        "--time-limit", "1.0",
    ])

    checks = [
        check(all(code == 1
                  and record["objective_numerator"] is None
                  and isinstance(record["source_revision"], str)
                  and record["timing"]["budget_exhausted_before_algorithm"]
                      is True
                  and record["timing"]["phase_offsets_ns"]
                      ["algorithm_start"] is None
                  for code, record in expired_results),
              "expired C++ E2E budgets start no oracle, heuristic, or greedy"),
        check(retained_code == 1
              and retained["status"] == "wall_time_limit_reached"
              and retained["candidate_evaluations"] == 1
              and retained["objective_numerator"] is not None
              and retained["timing"]["budget_exhausted_before_algorithm"]
                  is False,
              "algorithm timeout retains the completed feasible incumbent"),
        check(greedy_code == 0
              and greedy["status"] == "candidate_found"
              and greedy["timing"]["budget_enforcement"] ==
                  "cooperative_pre_algorithm_only"
              and greedy["timing"]["hard_deadline_guard"] is False,
              "Greedy reports pre-algorithm cooperative E2E enforcement"),
        check(expired_results[-1][1]["status"] == "search_limit_reached"
              and expired_results[-1][1]["timing"]
                  ["budget_exhausted_before_algorithm"] is True
              and expired_results[-1][1]["timing"]["budget_enforcement"] ==
                  "cooperative_pre_algorithm_only"
              and expired_results[-1][1]["timing"]
                  ["hard_deadline_guard"] is False,
              "Greedy pre-start expiry reports an accurate cooperative status"),
        check(options.maximum_end_to_end_time_seconds == 0.1
              and isclose(mapping_milp._remaining_solver_time_limit(
                  options, elapsed_seconds=0.04), 0.06),
              "Python MILP subtracts provider/setup time from solver allowance"),
        check(mapping_milp._remaining_solver_time_limit(
                   options, elapsed_seconds=0.1) == 0.0,
              "Python MILP reports no solver allowance after setup expiry"),
        check(expired_milp_code == 1
              and expired_milp["result_status"] ==
                  "end_to_end_time_limit_reached"
               and expired_milp["cpp_candidate"] is None
               and "assignment_node_indices" not in expired_milp
               and "route_candidate_indices" not in expired_milp
               and "objective_numerator" not in expired_milp
               and "objective_denominator" not in expired_milp
               and isinstance(expired_milp["source_revision"], str)
              and all(phase["name"] != "candidate_validation_process"
                      for phase in expired_milp["timing"]["phases"]),
              "real Python MILP zero budget starts no solver validation"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
