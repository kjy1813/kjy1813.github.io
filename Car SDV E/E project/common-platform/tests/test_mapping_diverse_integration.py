#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
MILP = TOOLS / "mapping_milp.py"
LOCAL_SEARCH = TOOLS / "mapping_local_search.py"
sys.path.insert(0, str(TOOLS))

from mapping_frozen_candidate import load_artifact  # noqa: E402
from mapping_frozen_config import provider_arguments  # noqa: E402

JsonValue: TypeAlias = (
    None | bool | int | float | str | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]


def fixture_arguments() -> list[str]:
    return [
        "--fixture", "diversified", "--objective", "nominal",
        "--functions", "4", "--ecus", "3", "--options-per-function", "2",
        "--scenario-count", "2", "--max-fan-out", "1",
        "--colocate-pairs", "0", "--separate-node-pairs", "0",
        "--separate-domain-pairs", "0",
        "--node-cpu-capacity-microcores", "1000000",
        "--node-memory-capacity-bytes", "256",
        "--link-capacity-bytes-per-second", "1000000",
        "--partition", "train", "--seed", "101",
        "--scenario-weight", "1", "--cpu-weight", "10",
        "--traffic-weight", "1", "--cpu-scale-ppm", "1000000",
        "--traffic-scale-bytes-per-second", "1000000",
    ]


def record(completed: subprocess.CompletedProcess[str]) -> Record:
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return decoded


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def frozen_record(path: Path) -> Record:
    if not path.exists():
        return {}
    decoded: JsonValue = json.loads(path.read_text())
    assert isinstance(decoded, dict)
    return decoded


def optional_record(completed: subprocess.CompletedProcess[str]) -> Record:
    return record(completed) if completed.stdout else {}


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_diverse_integration.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    common = fixture_arguments()
    solver_completed = subprocess.run(
        [sys.executable, str(MILP), "--provider", str(provider), *common,
         "--time-limit", "1", "--compare-oracle"],
        check=False, capture_output=True, text=True,
    )
    heuristic_completed = subprocess.run(
        [str(provider), *common, "--local-search", "--deterministic-multi-start",
         "--max-candidate-evaluations", "1000",
         "--max-local-search-iterations", "100", "--max-wall-time-ms", "1000"],
        check=False, capture_output=True, text=True,
    )
    solver = record(solver_completed)
    heuristic = record(heuristic_completed)
    with TemporaryDirectory() as directory:
        root = Path(directory)
        milp_artifact_path = root / "milp.json"
        frozen_solver_completed = subprocess.run(
            [sys.executable, str(MILP), "--provider", str(provider), *common,
             "--freeze-candidate", str(milp_artifact_path)],
            check=False, capture_output=True, text=True,
        )
        frozen_solver = optional_record(frozen_solver_completed)
        milp_artifact = frozen_record(milp_artifact_path)

        search_artifact_path = root / "multi-start.json"
        frozen_search_completed = subprocess.run(
            [sys.executable, str(LOCAL_SEARCH), "--provider", str(provider),
             *common, "--deterministic-multi-start",
             "--max-candidate-evaluations", "1000",
             "--max-local-search-iterations", "100",
             "--max-wall-time-ms", "1000", "--freeze-candidate",
             str(search_artifact_path)],
            check=False, capture_output=True, text=True,
        )
        frozen_search = optional_record(frozen_search_completed)
        search_artifact = frozen_record(search_artifact_path)
        replay_arguments = provider_arguments(
            load_artifact(search_artifact_path).config, "holdout", 303,
        ) if search_artifact_path.exists() else []
    checks = [
        check(solver_completed.returncode == 0
              and solver["result_status"] == "optimal_within_candidate_routes"
              and solver["oracle_objective_match"] is True
              and solver["cpp_candidate"]["candidate_status"] == "feasible",
              "diversified MILP matches the complete finite-route oracle and validator"),
        check(heuristic_completed.returncode == 0
              and heuristic["status"] == "candidate_found"
              and heuristic["search_policy"] == "deterministic_two_start"
              and heuristic["limits"]["maximum_wall_time_ms"] == 1000,
              "diversified multi-start returns a validated wall-bounded candidate"),
        check(solver["fixture_config"] == heuristic["fixture_config"]
              and solver["candidate_scope"] == heuristic["candidate_scope"]
              == "finite_endpoint_route_candidates"
              and solver["time_limit_seconds"] == 1.0
              and solver["fixture_config"]["route_scope"] == "placement-only"
              and solver["fixture_config"]["route_generation"]
                  == "direct-endpoint-candidates-v1"
              and solver["fixture_config"]["topology_family"]
                  == "forward-banded-dag-v1"
              and solver["fixture_config"]["relation_generation"]
                  == "disjoint-adjacent-function-pairs-v1",
              "solver and multi-start expose identical fixture and finite-route scope"),
        check(frozen_solver_completed.returncode == 0
              and frozen_solver["frozen_candidate"]["status"] == "written"
              and milp_artifact["source_config"]["fixture"] == "diversified"
              and milp_artifact["hashes"]["candidate_sha256"]
                  == frozen_solver["frozen_candidate"]["candidate_sha256"]
              and len(milp_artifact["candidate"]["assignment_node_indices"])
                  == 4
              and len(milp_artifact["candidate"]["route_candidate_indices"])
                  == 3
              and all(len(value) == 64
                      for value in milp_artifact["hashes"].values()),
              "diversified MILP freezes exact vectors and identity hashes"),
        check(frozen_search_completed.returncode == 0
              and frozen_search["local_search"]["search_policy"]
                  == "deterministic_two_start"
              and search_artifact["source_config"]["fixture"]
                  == "diversified"
              and search_artifact["candidate"] == frozen_search["candidate"]
              and all(len(value) == 64
                      for value in search_artifact["hashes"].values())
              and replay_arguments[:2] == ["--fixture", "diversified"]
              and replay_arguments[replay_arguments.index("--partition") + 1]
                  == "holdout"
              and "--link-capacity-bytes-per-second" in replay_arguments,
              "diversified deterministic multi-start freezes exact vectors and hashes"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
