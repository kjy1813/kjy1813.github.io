#!/usr/bin/env python3

from __future__ import annotations

from copy import deepcopy
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


SCRIPT = Path(__file__).parents[1] / "tools" / "mapping_milp.py"
HOLDOUT_SCRIPT = Path(__file__).parents[1] / "tools" / "mapping_holdout.py"
sys.path.insert(0, str(SCRIPT.parent))

from mapping_milp_model import JsonValue  # noqa: E402


ProviderRecord: TypeAlias = dict[str, JsonValue]


def sized_arguments(function_count: int, partition: str, seed: int) -> list[str]:
    return [
        "--fixture", "sized",
        "--functions", str(function_count),
        "--partition", partition,
        "--seed", str(seed),
        "--scenario-weight", "1",
        "--cpu-weight", "10",
        "--traffic-weight", "1",
        "--cpu-scale-ppm", "1000000",
        "--traffic-scale-bytes-per-second", "1000000",
    ]


def run(provider: Path, fixture: str, objective: str) -> tuple[int, ProviderRecord]:
    completed = subprocess.run(
        [sys.executable, str(SCRIPT), "--provider", str(provider),
         "--fixture", fixture, "--objective", objective, "--compare-oracle",
         "--max-end-to-end-time-ms", "30000"],
        check=False,
        capture_output=True,
        text=True,
    )
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def run_sized(provider: Path, function_count: int, objective: str,
              artifact: Path | None) -> tuple[int, ProviderRecord]:
    command = [
        sys.executable, str(SCRIPT), "--provider", str(provider),
        *sized_arguments(function_count, "train", 101),
        "--objective", objective, "--compare-oracle",
    ]
    if artifact is not None:
        command.extend(("--freeze-candidate", str(artifact)))
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True,
    )
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def replay(provider: Path, artifact: Path) -> tuple[int, ProviderRecord]:
    completed = subprocess.run(
        [sys.executable, str(HOLDOUT_SCRIPT), "--provider", str(provider),
         "--artifact", str(artifact), "--holdout-seed", "303"],
        check=False,
        capture_output=True,
        text=True,
    )
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def digest(value: JsonValue) -> str:
    encoded = json.dumps(
        value, sort_keys=True, separators=(",", ":"), ensure_ascii=True,
    ).encode("ascii")
    return sha256(encoded).hexdigest()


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
    with TemporaryDirectory() as directory:
        artifact_path = Path(directory) / "candidate.json"
        sized_four_code, sized_four = run_sized(
            provider, 4, "nominal", artifact_path)
        artifact: JsonValue = json.loads(artifact_path.read_text())
        assert isinstance(artifact, dict)
        replay_code, replayed = replay(provider, artifact_path)

        topology_tamper = deepcopy(artifact)
        topology_hashes = topology_tamper["hashes"]
        assert isinstance(topology_hashes, dict)
        topology_hashes["topology_sha256"] = "0" * 64
        topology_path = Path(directory) / "topology-tamper.json"
        topology_path.write_text(json.dumps(topology_tamper))
        topology_code, topology_result = replay(provider, topology_path)

        invalid_candidate = deepcopy(artifact)
        candidate = invalid_candidate["candidate"]
        invalid_hashes = invalid_candidate["hashes"]
        assert isinstance(candidate, dict) and isinstance(invalid_hashes, dict)
        assignments = candidate["assignment_node_indices"]
        assert isinstance(assignments, list)
        assignments[0] = 99
        invalid_hashes["candidate_sha256"] = digest(candidate)
        invalid_path = Path(directory) / "invalid-candidate.json"
        invalid_path.write_text(json.dumps(invalid_candidate))
        invalid_code, invalid_result = replay(provider, invalid_path)

    sized_eight_code, sized_eight = run_sized(
        provider, 8, "robust", None)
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
    holdout_solve = subprocess.run(
         [sys.executable, str(SCRIPT), "--provider", str(provider),
          *sized_arguments(4, "holdout", 303), "--objective", "nominal"],
        check=False,
        capture_output=True,
        text=True,
    )
    expired = subprocess.run(
        [sys.executable, str(SCRIPT), "--provider", str(provider),
         "--fixture", "tradeoff", "--objective", "nominal",
         "--max-end-to-end-time-ms", "0"],
        check=False,
        capture_output=True,
        text=True,
    )
    expired_record = json.loads(expired.stdout)

    checks = [
        check(nominal_code == 0 and nominal["result_status"] ==
              "optimal_within_candidate_routes"
              and nominal["exact_optimality_proven"] is True
              and nominal["gap_qualified_within_candidate_routes"] is False
              and nominal["oracle_objective_match"] is True
              and nominal["cpp_candidate"]["objective_numerator"]
              == 1_862_000_000
              and nominal["solver_time_limit_seconds"] < 30.0
              and nominal["timing"]["elapsed_ns_at_record"] > 0
              and [phase["name"] for phase in nominal["timing"]["phases"]]
              == ["cli_and_startup", "provider_model_process", "model_parse",
                  "model_build", "solver", "candidate_validation_process",
                  "oracle_process"],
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
               and infeasible["mip_gap"] is None
               and "assignment_node_indices" not in infeasible
               and "route_candidate_indices" not in infeasible
               and "objective_numerator" not in infeasible
               and "objective_denominator" not in infeasible,
               "infeasibility is limited to explicit candidate-route scope"),
        check(unavailable.returncode == 77
              and unavailable_record["result_status"] == "solver_unavailable",
              "missing optional solver remains a distinct unavailable result"),
        check(capped.returncode == 1
              and capped_record["status"] == "search_limit_reached"
              and capped_record["search_space_complete"] is False
              and capped_record["global_claim"] is False,
              "capped oracle cannot claim optimality or infeasibility"),
        check(sized_four_code == 0
              and sized_four["exact_optimality_proven"] is True
              and sized_four["oracle_objective_match"] is True
              and sized_four["cpp_candidate"]["candidate_status"] == "feasible"
              and sized_four["frozen_candidate"]["status"] == "written"
              and "holdout" not in json.dumps(artifact).lower()
              and len(artifact["candidate"]["assignment_node_indices"]) == 4
              and len(artifact["candidate"]["route_candidate_indices"]) == 3
              and all(len(value) == 64
                      for value in artifact["hashes"].values()),
              "validated source candidate freezes explicit vectors and audit hashes without holdout data"),
        check(replay_code == 0 and replayed["result_status"] == "evaluated"
              and replayed["source_candidate"]["candidate_status"] == "feasible"
              and replayed["holdout_candidate"]["candidate_status"] == "feasible"
              and replayed["checks"]["source_model"] is True
              and replayed["checks"]["holdout_topology"] is True
              and replayed["checks"]["holdout_objective"] is True,
              "separate evaluator verifies source identity before replaying frozen vectors on holdout"),
        check(topology_code == 2
              and topology_result["result_status"] == "artifact_error"
              and topology_result["holdout_candidate"] is None,
              "tampered topology identity fails closed before holdout evaluation"),
        check(invalid_code == 1
              and invalid_result["result_status"] == "not_run"
              and invalid_result["reason"] == "source_candidate_rejected"
              and invalid_result["holdout_candidate"] is None,
              "source validator rejection prevents holdout evaluation"),
        check(sized_eight_code == 0
              and sized_eight["exact_optimality_proven"] is True
              and sized_eight["oracle_objective_match"] is True
              and sized_eight["cpp_candidate"]["candidate_status"] == "feasible"
              and sized_eight["oracle"]["assignment_combinations_evaluated"]
                  == 256,
              "eight-function SciPy solution matches complete bounded oracle and C++ validator"),
        check(holdout_solve.returncode == 2
              and "holdout is evaluation-only" in holdout_solve.stderr,
              "solver CLI rejects holdout optimization; only replay accepts holdout input"),
        check(expired.returncode == 1
              and expired_record["result_status"] ==
                  "end_to_end_time_limit_reached"
              and expired_record["feasible_incumbent"] is False
              and expired_record["solver_time_limit_seconds"] == 0.0
              and [phase["name"] for phase in
                   expired_record["timing"]["phases"]]
                  == ["cli_and_startup", "provider_model_process",
                      "model_parse", "model_build"],
              "expired Python E2E setup does not start solver or claim an incumbent"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
