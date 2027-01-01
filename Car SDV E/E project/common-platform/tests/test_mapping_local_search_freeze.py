#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias

from mapping_comparator_forgery_support import contradictory_provider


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
        "--max-four-function-move-combinations",
        "2",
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


def forging_provider(root: Path, provider: Path, name: str,
                     search_status: str | None = None,
                     search_return_code: int | None = None,
                     oracle_revision: str | None = None) -> Path:
    path = root / f"forge-{name}.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\nimport subprocess\nimport sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"search_status = {search_status!r}\n"
        f"search_return_code = {search_return_code!r}\n"
        f"oracle_revision = {oracle_revision!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--local-search' in sys.argv and search_status is not None:\n"
        "    record['status'] = search_status\n"
        "if '--oracle' in sys.argv and oracle_revision is not None:\n"
        "    record['source_revision'] = oracle_revision\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(search_return_code if '--local-search' in sys.argv "
        "and search_return_code is not None else completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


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

        no_incumbent_artifact = root / "no-incumbent.json"
        no_incumbent_command = adapter_command(
            provider, no_incumbent_artifact, 30_000)
        no_incumbent_command.extend(("--max-end-to-end-time-ms", "0"))
        no_incumbent = subprocess.run(
            no_incumbent_command, check=False, capture_output=True, text=True)
        no_incumbent_record = decode(no_incumbent.stdout)

        rejected_results: list[tuple[subprocess.CompletedProcess[str], Path]] = []
        for name, status, return_code in (
                ("no-feasible-with-vectors", "no_feasible_mapping", 0),
                ("candidate-with-error-exit", "candidate_found", 2)):
            artifact = root / f"{name}.json"
            forged_provider = forging_provider(
                root, provider, name, status, return_code)
            rejected_results.append((
                run_adapter(forged_provider, artifact, 30_000), artifact))

        contradictory_results: dict[
            str, tuple[subprocess.CompletedProcess[str], Path]
        ] = {}
        for mode in ("false-wall-limit", "limited-locally-optimal"):
            artifact = root / f"{mode}.json"
            forged_provider = contradictory_provider(root, provider, mode)
            contradictory_results[mode] = (
                run_adapter(forged_provider, artifact, 0), artifact)

        oracle_artifact = root / "oracle-revision-mismatch.json"
        oracle_provider = forging_provider(
            root, provider, "oracle-revision-mismatch",
            oracle_revision="mismatched-revision")
        oracle_mismatch = run_adapter(
            oracle_provider, oracle_artifact, 30_000)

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
                "maximum_candidate_evaluations": 1000000,
                "maximum_end_to_end_time_ms": None,
                "maximum_four_function_move_combinations": 2,
                "maximum_local_search_iterations": 1000,
                "maximum_three_function_move_combinations": 0,
                "maximum_wall_time_ms": 30000,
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
        check(
            no_incumbent.returncode == 1
            and no_incumbent_record["result_status"]
                == "wall_time_limit_reached"
            and no_incumbent_record["candidate"] is None
            and no_incumbent_record["source_candidate_status"] is None
            and no_incumbent_record["frozen_candidate"] == {
                "status": "not_run", "reason": "no_incumbent"}
            and not no_incumbent_artifact.exists(),
            "budget limit without an incumbent reports no candidate or artifact",
        ),
        check(
            all(result.returncode == 2 and not artifact.exists()
                for result, artifact in rejected_results),
            "standalone freeze rejects invalid status and process exit pairs",
        ),
        check(
            contradictory_results["false-wall-limit"][0].returncode == 2
            and not contradictory_results["false-wall-limit"][1].exists(),
            "standalone freeze rejects a false wall-limit flag",
        ),
        check(
            contradictory_results["limited-locally-optimal"][0].returncode == 2
            and not contradictory_results[
                "limited-locally-optimal"][1].exists(),
            "standalone freeze rejects a locally optimal limited result",
        ),
        check(
            oracle_mismatch.returncode == 2 and not oracle_artifact.exists(),
            "standalone freeze rejects an oracle from another revision",
        ),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
