#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
HOLDOUT_SCRIPT = TOOLS / "mapping_holdout.py"
sys.path.insert(0, str(TOOLS))

from mapping_frozen_candidate import create_artifact, write_artifact  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


ProviderRecord: TypeAlias = dict[str, JsonValue]


def provider_record(provider: Path, arguments: list[str]) -> ProviderRecord:
    completed = subprocess.run(
        [str(provider), *arguments], check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return decoded


def provider_arguments(function_count: int, partition: str,
                       seed: int) -> list[str]:
    return [
        "--fixture", "sized", "--objective", "nominal",
        "--functions", str(function_count), "--partition", partition,
        "--seed", str(seed), "--scenario-weight", "1",
        "--cpu-weight", "10", "--traffic-weight", "1",
        "--cpu-scale-ppm", "1000000",
        "--traffic-scale-bytes-per-second", "1000000",
    ]


def freeze(provider: Path, artifact_path: Path, function_count: int,
           seed: int, assignments: tuple[int, ...],
           routes: tuple[int, ...]) -> None:
    arguments = provider_arguments(function_count, "train", seed)
    model = provider_record(provider, [*arguments, "--emit-model"])
    candidate_arguments = [*arguments, "--validate-candidate"]
    for node in assignments:
        candidate_arguments.extend(("--assignment-node", str(node)))
    for route in routes:
        candidate_arguments.extend(("--route-candidate", str(route)))
    validation = provider_record(provider, candidate_arguments)
    assert validation["candidate_status"] == "feasible"
    write_artifact(
        artifact_path,
        create_artifact(model, validation, assignments, routes),
    )


def replay(provider: Path, artifact: Path, seed: int
           ) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(HOLDOUT_SCRIPT), "--provider", str(provider),
         "--artifact", str(artifact), "--holdout-seed", str(seed)],
        check=False, capture_output=True, text=True,
    )


def decoded_stdout(completed: subprocess.CompletedProcess[str]
                   ) -> ProviderRecord:
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return decoded


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def overloaded_candidate() -> tuple[tuple[int, ...], tuple[int, ...]]:
    assignments = tuple(
        0 if index % 4 == 0 or (index % 4 == 3 and index < 32)
        else index % 4
        for index in range(64)
    )
    routes = tuple(
        2 * (0 if assignments[index] == index % 4 else 1)
        + (0 if assignments[index + 1] == (index + 1) % 4 else 1)
        for index in range(63)
    )
    return assignments, routes


def write_failing_provider(path: Path, provider: Path) -> None:
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import os\n"
        "import sys\n"
        "arguments = sys.argv[1:]\n"
        "if '--validate-candidate' in arguments and "
        "arguments[arguments.index('--partition') + 1] == 'holdout':\n"
        "    print('{\"schema_version\":1,\"record_type\":"
        "\"candidate_validation\",\"candidate_status\":"
        "\"invalid_input\",\"validation_status\":null}')\n"
        "    raise SystemExit(1)\n"
        f"os.execv({str(provider)!r}, [{str(provider)!r}, *arguments])\n"
    )
    path.chmod(0o755)


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_holdout.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory() as directory:
        root = Path(directory)
        feasible_artifact = root / "feasible.json"
        freeze(provider, feasible_artifact, 4, 101, (0, 1, 2, 3), (0, 0, 0))

        same_seed = replay(root / "provider-must-not-run", feasible_artifact, 101)
        feasible = replay(provider, feasible_artifact, 303)
        feasible_record = decoded_stdout(feasible)

        assignments, routes = overloaded_candidate()
        infeasible_artifact = root / "infeasible.json"
        freeze(provider, infeasible_artifact, 64, 1, assignments, routes)
        infeasible = replay(provider, infeasible_artifact, 1001)
        infeasible_record = decoded_stdout(infeasible)

        failing_provider = root / "failing-provider"
        write_failing_provider(failing_provider, provider)
        provider_failure = replay(failing_provider, feasible_artifact, 303)
        provider_failure_record = decoded_stdout(provider_failure)

    checks = [
        check(same_seed.returncode == 2 and same_seed.stdout == ""
              and "holdout seed must differ from source seed" in same_seed.stderr,
              "source seed reuse is rejected before any provider evaluation"),
        check(feasible.returncode == 0
              and feasible_record["result_status"] == "evaluated"
              and feasible_record["holdout_feasible"] is True,
              "real feasible holdout is an evaluated outcome"),
        check(infeasible.returncode == 0
              and infeasible_record["result_status"] == "evaluated"
              and infeasible_record["holdout_feasible"] is False
              and infeasible_record["holdout_candidate"]["candidate_status"]
                  == "infeasible"
              and infeasible_record["holdout_candidate"]["validation_status"]
                  == "infeasible_mapping",
              "real infeasible holdout remains an evaluated outcome"),
        check(provider_failure.returncode == 2
              and provider_failure_record["result_status"] == "provider_error"
              and provider_failure_record["holdout_candidate"] is None,
              "provider validation failure is operational and nonzero"),
    ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
