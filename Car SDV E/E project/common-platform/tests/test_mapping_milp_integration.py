#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from typing import TypeAlias


SCRIPT = Path(__file__).parents[1] / "tools" / "mapping_milp.py"
sys.path.insert(0, str(SCRIPT.parent))

from mapping_milp_model import JsonValue  # noqa: E402


ProviderRecord: TypeAlias = dict[str, JsonValue]


def run(provider: Path, fixture: str, objective: str) -> tuple[int, ProviderRecord]:
    completed = subprocess.run(
        [sys.executable, str(SCRIPT), "--provider", str(provider),
         "--fixture", fixture, "--objective", objective, "--compare-oracle"],
        check=False,
        capture_output=True,
        text=True,
    )
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_milp_integration.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    nominal_code, nominal = run(provider, "tradeoff", "nominal")
    robust_code, robust = run(provider, "tradeoff", "robust")
    constrained_code, constrained = run(provider, "constraints", "robust")
    infeasible_code, infeasible = run(provider, "infeasible", "nominal")
    unavailable = subprocess.run(
        [sys.executable, "-S", str(SCRIPT), "--provider", str(provider),
         "--fixture", "tradeoff", "--objective", "nominal"],
        check=False,
        capture_output=True,
        text=True,
    )
    unavailable_record = json.loads(unavailable.stdout)
    capped = subprocess.run(
        [str(provider), "--fixture", "constraints", "--objective", "nominal",
         "--oracle", "--max-assignments", "1", "--max-routes", "1"],
        check=False,
        capture_output=True,
        text=True,
    )
    capped_record = json.loads(capped.stdout)

    checks = [
        check(nominal_code == 0 and nominal["result_status"] ==
              "optimal_within_candidate_routes"
              and nominal["exact_optimality_proven"] is True
              and nominal["gap_qualified_within_candidate_routes"] is False
              and nominal["oracle_objective_match"] is True
              and nominal["cpp_candidate"]["objective_numerator"]
              == 1_862_000_000,
              "nominal MILP matches exact finite-route oracle and validator"),
        check(robust_code == 0 and robust["result_status"] ==
              "optimal_within_candidate_routes"
              and robust["exact_optimality_proven"] is True
              and robust["gap_qualified_within_candidate_routes"] is False
              and robust["oracle_objective_match"] is True
              and robust["cpp_candidate"]["objective_numerator"]
              == 2_112_000_000,
              "robust MILP matches exact finite-route oracle and validator"),
        check(constrained_code == 0 and constrained["feasible_incumbent"] is True
              and constrained["oracle_objective_match"] is True,
              "nontrivial affinity, relation, RAM, CPU, route, and link model matches oracle"),
        check(infeasible_code == 1 and infeasible["result_status"] == "infeasible"
              and infeasible["candidate_scope_infeasible"] is True
              and infeasible["global_claim"] is False
              and infeasible["mip_dual_bound"] is None
              and infeasible["mip_gap"] is None,
              "infeasibility is limited to explicit candidate-route scope"),
        check(unavailable.returncode == 77
              and unavailable_record["result_status"] == "solver_unavailable",
              "missing optional solver remains a distinct unavailable result"),
        check(capped.returncode == 1
              and capped_record["status"] == "search_limit_reached"
              and capped_record["search_space_complete"] is False
              and capped_record["global_claim"] is False,
              "capped oracle cannot claim optimality or infeasibility"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
