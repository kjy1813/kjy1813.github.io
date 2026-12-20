#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
LOCAL_SEARCH = TOOLS / "mapping_local_search.py"
HOLDOUT = TOOLS / "mapping_holdout.py"

JsonValue: TypeAlias = str | int | float | bool | None | list["JsonValue"] | dict[str, "JsonValue"]
JsonRecord: TypeAlias = dict[str, JsonValue]


def adapter_command(provider: Path, artifact: Path,
                    wall_time_ms: int) -> list[str]:
    return [
        sys.executable,
        str(LOCAL_SEARCH),
        "--provider",
        str(provider),
        "--fixture",
        "sized",
        "--objective",
        "robust",
        "--functions",
        "4",
        "--partition",
        "train",
        "--seed",
        "101",
        "--scenario-weight",
        "1",
        "--cpu-weight",
        "10",
        "--traffic-weight",
        "1",
        "--cpu-scale-ppm",
        "1000000",
        "--traffic-scale-bytes-per-second",
        "1000000",
        "--max-candidate-evaluations",
        "1000000",
        "--max-local-search-iterations",
        "1000",
        "--max-wall-time-ms",
        str(wall_time_ms),
        "--freeze-candidate",
        str(artifact),
        "--compare-oracle",
    ]


def run_adapter(provider: Path, artifact: Path,
                wall_time_ms: int) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        adapter_command(provider, artifact, wall_time_ms),
        check=False,
        capture_output=True,
        text=True,
    )


def decode(text: str) -> JsonRecord:
    value: JsonValue = json.loads(text)
    assert isinstance(value, dict)
    return value


def replay(provider: Path, artifact: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(HOLDOUT), "--provider", str(provider),
         "--artifact", str(artifact), "--holdout-seed", "303"],
        check=False,
        capture_output=True,
        text=True,
    )


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_local_search_freeze.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    help_result = subprocess.run(
        [sys.executable, str(LOCAL_SEARCH), "--help"],
        check=False,
        capture_output=True,
        text=True,
    )
    invalid_arguments = adapter_command(provider, Path("unused.json"), 30_000)
    invalid_arguments.extend((
        "--max-three-function-move-combinations", str(2**64),
    ))
    invalid_limit = subprocess.run(
        invalid_arguments, check=False, capture_output=True, text=True,
    )
    with TemporaryDirectory() as directory:
        root = Path(directory)
        completed_artifact = root / "completed.json"
        completed = run_adapter(provider, completed_artifact, 30_000)
        completed_record = decode(completed.stdout)
        completed_frozen = decode(completed_artifact.read_text())
        completed_replay = replay(provider, completed_artifact)

        limited_artifact = root / "limited.json"
        limited = run_adapter(provider, limited_artifact, 0)
        limited_record = decode(limited.stdout)
        limited_frozen = decode(limited_artifact.read_text())
        limited_replay = replay(provider, limited_artifact)

    checks = [
        check(
            help_result.returncode == 0
            and help_result.stderr == ""
            and "mapping_local_search.py --provider" in help_result.stdout,
            "local-search adapter exposes its complete help surface",
        ),
        check(
            invalid_limit.returncode == 2
            and invalid_limit.stdout == ""
            and "outside uint64 range" in invalid_limit.stderr,
            "local-search adapter rejects a three-function bound above uint64",
        ),
        check(
            completed.returncode == 0
            and completed_record["result_status"] == "candidate_found"
            and completed_record["source_candidate_status"] == "feasible"
            and completed_record["oracle_objective_match"] is True
            and completed_record["search_policy_controls"] == {
                "incremental_objective_enabled": False,
                "maximum_three_function_move_combinations": 0,
                "multi_start_allocation": "single",
            }
            and completed_record["frozen_candidate"]["status"] == "written",
            "completed local search freezes a C++-validated oracle-matching candidate",
        ),
        check(
            completed_frozen["candidate"] == completed_record["candidate"]
            and completed_frozen["search_policy_controls"]
            == completed_record["search_policy_controls"]
            and completed_frozen["hashes"]["candidate_sha256"]
            == completed_record["frozen_candidate"]["candidate_sha256"]
            and completed_replay.returncode == 0,
            "completed local-search artifact preserves vectors and replays through holdout",
        ),
        check(
            limited.returncode == 1
            and limited_record["result_status"] == "wall_time_limit_reached"
            and limited_record["source_candidate_status"] == "feasible"
            and limited_record["frozen_candidate"]["status"] == "written",
            "wall-time limit remains non-infeasible while retaining a frozen incumbent",
        ),
        check(
            limited_frozen["candidate"] == limited_record["candidate"]
            and limited_replay.returncode == 0,
            "limited incumbent uses the same immutable artifact and replay path",
        ),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
