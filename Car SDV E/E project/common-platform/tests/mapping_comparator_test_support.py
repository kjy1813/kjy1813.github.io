from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
RUNNER = TOOLS / "mapping_comparator_supervisor.py"
JsonValue: TypeAlias = (
    str | int | float | bool | None
    | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]
EXPECTED_STAGES = [
    "controller_process",
    "supervisor_final_approval_checks",
]
EXPECTED_WORKER_STAGES = [
    "worker_cli_and_imports",
    "provenance_manifest_capture",
    "provider_model_process",
    "method_process",
    "cpp_validation_process",
    "candidate_record_construction",
    "candidate_serialization",
    "candidate_immutable_stage_write",
    "candidate_file_hash",
    "worker_final_provenance_recheck",
]
SCIPY_MODULES = {
    "mapping_milp.py", "mapping_milp_cli.py", "mapping_milp_constraints.py",
    "mapping_milp_matrix.py", "mapping_milp_provider.py",
    "mapping_milp_solver.py", "mapping_milp_timing.py",
}
FIXTURE_ARGUMENTS = [
    "--functions", "4", "--partition", "train", "--seed", "101",
    "--scenario-weight", "1", "--cpu-weight", "10", "--traffic-weight", "1",
    "--cpu-scale-ppm", "1000000",
    "--traffic-scale-bytes-per-second", "1000000",
]


def decode(completed: subprocess.CompletedProcess[str]) -> Record:
    if not completed.stdout:
        print(completed.stderr, file=sys.stderr)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return decoded


def base_command(provider: Path, method: str, artifact: Path,
                 budget_ms: int = 5_000) -> list[str]:
    return [
        sys.executable, str(RUNNER),
        "--provider", str(provider),
        "--method", method,
        "--budget-ms", str(budget_ms),
        "--artifact", str(artifact),
        "--fixture", "sized",
        "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ]


def run(command: list[str]) -> tuple[int, Record]:
    completed = subprocess.run(
        command, check=False, capture_output=True, text=True)
    return completed.returncode, decode(completed)


def write_slow_child(directory: Path, revision: str, budget_ms: int) -> Path:
    child = directory / "slow-child.py"
    child.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import sys\n"
        "import time\n"
        "print(json.dumps({\"record_type\": \"greedy\", "
        "\"status\": \"candidate_found\", "
        f"\"source_revision\": {revision!r}, "
        "\"limits\": {\"maximum_path_exploration_steps\": 1000000}, "
        f"\"timing\": {{\"requested_end_to_end_budget_ms\": {budget_ms}}}, "
        "\"assignment_node_indices\": [0, 2, 2, 3], "
        "\"route_candidate_indices\": [1, 2, 0], "
        "\"objective_numerator\": 2268914000000, "
        "\"objective_denominator\": 3000000000000}), flush=True)\n"
        "time.sleep(0.15)\n"
    )
    child.chmod(0o755)
    return child


def write_missing_child(directory: Path, revision: str, budget_ms: int) -> Path:
    child = directory / "missing-child.py"
    child.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "print(json.dumps({\"record_type\": \"greedy\", "
        "\"status\": \"candidate_found\", "
        f"\"source_revision\": {revision!r}, "
        "\"limits\": {\"maximum_path_exploration_steps\": 1000000}, "
        f"\"timing\": {{\"requested_end_to_end_budget_ms\": {budget_ms}}}}}))\n"
    )
    child.chmod(0o755)
    return child


def write_revision_proxy(directory: Path, provider: Path,
                         name: str, revision: str) -> Path:
    proxy = directory / f"{name}-provider.py"
    proxy.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import subprocess\n"
        "import sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        f"record['source_revision'] = {revision!r}\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n"
    )
    proxy.chmod(0o755)
    return proxy


def stage_names(record: Record) -> list[str]:
    timing = record["timing"]
    assert isinstance(timing, dict)
    phases = timing["stages"]
    assert isinstance(phases, list)
    return [
        phase["name"] for phase in phases
        if isinstance(phase, dict) and isinstance(phase.get("name"), str)
    ]


def worker_stage_names(record: Record) -> list[str]:
    timing = record["worker_timing"]
    assert isinstance(timing, dict)
    stages = timing["stages"]
    assert isinstance(stages, list)
    return [stage["name"] for stage in stages if isinstance(stage, dict)]


def manifest_names(record: Record) -> set[str]:
    return {Path(path).name for path in manifest_paths(record)}


def manifest_paths(record: Record) -> set[str]:
    provenance = record["provenance"]
    assert isinstance(provenance, dict)
    files = provenance["files"]
    assert isinstance(files, list)
    return {
        value["path"] for value in files
        if isinstance(value, dict) and isinstance(value.get("path"), str)
    }


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1
