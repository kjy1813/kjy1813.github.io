#!/usr/bin/env python3

from __future__ import annotations

from copy import deepcopy
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import Literal, TypeAlias, assert_never


TOOLS = Path(__file__).parents[1] / "tools"
MILP = TOOLS / "mapping_milp.py"
LOCAL_SEARCH = TOOLS / "mapping_local_search.py"
HOLDOUT = TOOLS / "mapping_holdout.py"
TEST_ONLY_SOURCE_SEED = 900_000_001
TEST_ONLY_HOLDOUT_SEED = 900_000_007

JsonValue: TypeAlias = (
    None | bool | int | float | str | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]
Producer: TypeAlias = Literal["milp", "multi-start"]


def fixture_arguments(objective: str) -> list[str]:
    return [
        "--fixture", "diversified", "--objective", objective,
        "--functions", "4", "--ecus", "3", "--options-per-function", "2",
        "--scenario-count", "2", "--max-fan-out", "1",
        "--colocate-pairs", "0", "--separate-node-pairs", "0",
        "--separate-domain-pairs", "0",
        "--node-cpu-capacity-microcores", "1000000",
        "--node-memory-capacity-bytes", "256",
        "--link-capacity-bytes-per-second", "1000000",
        "--partition", "train", "--seed", str(TEST_ONLY_SOURCE_SEED),
        "--scenario-weight", "1", "--cpu-weight", "10",
        "--traffic-weight", "1", "--cpu-scale-ppm", "1000000",
        "--traffic-scale-bytes-per-second", "1000000",
    ]


def run(command: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command, check=False, capture_output=True, text=True,
    )


def record(completed: subprocess.CompletedProcess[str]) -> Record:
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return decoded


def artifact_record(path: Path) -> Record:
    decoded: JsonValue = json.loads(path.read_text())
    assert isinstance(decoded, dict)
    return decoded


def producer_command(provider: Path, producer: Producer, objective: str,
                     artifact: Path) -> list[str]:
    common = fixture_arguments(objective)
    match producer:
        case "milp":
            return [sys.executable, str(MILP), "--provider", str(provider),
                    *common, "--freeze-candidate", str(artifact)]
        case "multi-start":
            return [
                sys.executable, str(LOCAL_SEARCH), "--provider", str(provider),
                *common, "--balanced-deterministic-multi-start",
                "--incremental-objective",
                "--max-three-function-move-combinations", "8",
                "--max-four-function-move-combinations", "2",
                "--max-candidate-evaluations", "1000",
                "--max-local-search-iterations", "100",
                "--max-wall-time-ms", "30000",
                "--freeze-candidate", str(artifact),
            ]
        case unreachable:
            assert_never(unreachable)


def replay_command(provider: Path, artifact: Path, seed: int) -> list[str]:
    return [
        sys.executable, str(HOLDOUT), "--provider", str(provider),
        "--artifact", str(artifact), "--holdout-seed", str(seed),
    ]


def digest(value: JsonValue) -> str:
    encoded = json.dumps(
        value, sort_keys=True, separators=(",", ":"), ensure_ascii=True,
    ).encode("ascii")
    return sha256(encoded).hexdigest()


def verify_case(provider: Path, root: Path, producer: Producer,
                objective: str) -> tuple[bool, Path]:
    artifact_path = root / f"{producer}-{objective}.json"
    produced = run(producer_command(provider, producer, objective, artifact_path))
    if produced.returncode == 77:
        raise SystemExit(77)
    produced_record = record(produced)
    artifact = artifact_record(artifact_path)
    replayed = run(replay_command(
        provider, artifact_path, TEST_ONLY_HOLDOUT_SEED,
    ))
    replay = record(replayed)
    vectors = artifact["candidate"]
    hashes = artifact["hashes"]
    match producer:
        case "multi-start":
            local_search = produced_record["local_search"]
            assert isinstance(local_search, dict)
            limits = local_search["limits"]
            assert isinstance(limits, dict)
            producer_valid = (
                local_search["status"] in {
                    "candidate_found", "search_limit_reached",
                    "wall_time_limit_reached",
                }
                and local_search["search_policy"] ==
                    "deterministic_two_start_balanced"
                and limits["incremental_objective_enabled"] is True
                and limits["maximum_three_function_move_combinations"] == 8
                and limits["maximum_four_function_move_combinations"] == 2
                and produced_record["search_policy_controls"] == {
                    "incremental_objective_enabled": True,
                    "maximum_candidate_evaluations": 1000,
                    "maximum_end_to_end_time_ms": None,
                    "maximum_four_function_move_combinations": 2,
                    "maximum_local_search_iterations": 100,
                    "maximum_three_function_move_combinations": 8,
                    "maximum_wall_time_ms": 30000,
                    "multi_start_allocation": "balanced",
                }
            )
            policy_controls: JsonValue = produced_record["search_policy_controls"]
        case "milp":
            validation = produced_record["cpp_candidate"]
            frozen = produced_record["frozen_candidate"]
            assert isinstance(validation, dict)
            assert isinstance(frozen, dict)
            producer_valid = (
                produced_record["feasible_incumbent"] is True
                and validation["candidate_status"] == "feasible"
                and frozen["status"] == "written"
                and produced_record["result_status"] in {
                    "optimal_within_candidate_routes",
                    "gap_qualified_feasible",
                    "feasible_unproven",
                }
            )
            policy_controls = None
        case unreachable:
            assert_never(unreachable)
    return (
        produced.returncode in (0, 1)
        and producer_valid
        and replayed.returncode == 0
        and replay["result_status"] == "evaluated"
        and replay["holdout_feasible"] is True
        and replay["candidate"] == vectors
        and replay["artifact_hashes"] == hashes
        and replay["candidate_sha256"] == hashes["candidate_sha256"]
        and all(value is True for value in replay["checks"].values())
        and artifact["source_config"]["objective"] == objective
        and artifact["search_policy_controls"] == policy_controls
        and replay["source_search_policy_controls"] == policy_controls
        and replay["source_candidate"]["record_type"] == "candidate_validation"
        and replay["holdout_candidate"]["record_type"] == "candidate_validation",
        artifact_path,
    )


def negative_cases(provider: Path, root: Path, artifact_path: Path,
                   policy_artifact_path: Path) -> bool:
    artifact = artifact_record(artifact_path)
    vector_tamper = deepcopy(artifact)
    candidate = vector_tamper["candidate"]
    assert isinstance(candidate, dict)
    assignments = candidate["assignment_node_indices"]
    assert isinstance(assignments, list)
    assignments[0] = 99
    vector_path = root / "vector-tamper.json"
    vector_path.write_text(json.dumps(vector_tamper))
    vector_result = run(replay_command(
        provider, vector_path, TEST_ONLY_HOLDOUT_SEED,
    ))
    vector_record = record(vector_result)

    identity_tamper = deepcopy(artifact)
    source = identity_tamper["source_config"]
    hashes = identity_tamper["hashes"]
    assert isinstance(source, dict) and isinstance(hashes, dict)
    source["node_count"] = 4
    hashes["source_config_sha256"] = digest(source)
    tamper_path = root / "identity-tamper.json"
    tamper_path.write_text(json.dumps(identity_tamper))
    tampered = run(replay_command(provider, tamper_path, TEST_ONLY_HOLDOUT_SEED))
    tamper_record = record(tampered)

    policy_tamper = artifact_record(policy_artifact_path)
    policy = policy_tamper["search_policy_controls"]
    assert isinstance(policy, dict)
    policy["multi_start_allocation"] = "rerun_optimizer"
    policy_path = root / "policy-tamper.json"
    policy_path.write_text(json.dumps(policy_tamper))
    policy_result = run(replay_command(
        provider, policy_path, TEST_ONLY_HOLDOUT_SEED,
    ))
    policy_record = record(policy_result)
    same_seed = run(replay_command(
        provider, artifact_path, TEST_ONLY_SOURCE_SEED,
    ))
    return (
        vector_result.returncode == 2
        and vector_record["result_status"] == "artifact_error"
        and vector_record["holdout_candidate"] is None
        and tampered.returncode == 2
        and tamper_record["result_status"] == "artifact_error"
        and tamper_record["holdout_candidate"] is None
        and policy_result.returncode == 2
        and policy_record["result_status"] == "artifact_error"
        and policy_record["holdout_candidate"] is None
        and same_seed.returncode == 2
        and "holdout seed must differ" in same_seed.stderr
    )


def main() -> int:
    if len(sys.argv) != 3 or sys.argv[2] not in {"multi-start", "all"}:
        print("test_mapping_diverse_replay.py PROVIDER multi-start|all",
              file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    producers: tuple[Producer, ...] = (
        ("milp", "multi-start") if sys.argv[2] == "all" else ("multi-start",)
    )
    with TemporaryDirectory(prefix="mapping-diverse-replay-") as directory:
        root = Path(directory)
        outcomes: list[bool] = []
        first_artifact: Path | None = None
        multi_start_artifact: Path | None = None
        for producer in producers:
            for objective in ("nominal", "robust"):
                passed, artifact = verify_case(
                    provider, root, producer, objective,
                )
                outcomes.append(passed)
                if first_artifact is None:
                    first_artifact = artifact
                if producer == "multi-start" and objective == "nominal":
                    multi_start_artifact = artifact
                print(f"{'PASS' if passed else 'FAIL'}: {producer} {objective} "
                      "source freeze and real disposable holdout replay")
        assert first_artifact is not None
        policy_artifact = multi_start_artifact or first_artifact
        negatives_passed = negative_cases(
            provider, root, first_artifact, policy_artifact,
        )
        outcomes.append(negatives_passed)
        print(f"{'PASS' if negatives_passed else 'FAIL'}: diversified replay "
              "rejects vector/identity tamper and source-seed reuse")
    return 0 if all(outcomes) else 1


if __name__ == "__main__":
    raise SystemExit(main())
