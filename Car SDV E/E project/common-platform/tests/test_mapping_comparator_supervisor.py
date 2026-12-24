#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter_ns
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
RUNNER = TOOLS / "mapping_comparator_supervisor.py"
CONTROLLER = TOOLS / "mapping_comparator_launcher.py"
sys.path.insert(0, str(TOOLS))

from mapping_comparator_supervisor import cleanup_stage  # noqa: E402


JsonValue: TypeAlias = (
    str | int | float | bool | None
    | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]
FIXTURE_ARGUMENTS = [
    "--functions", "4", "--partition", "train", "--seed", "101",
    "--scenario-weight", "1", "--cpu-weight", "10", "--traffic-weight", "1",
    "--cpu-scale-ppm", "1000000",
    "--traffic-scale-bytes-per-second", "1000000",
]


def command(provider: Path, artifact: Path, budget_ms: int = 5_000) -> list[str]:
    return [
        sys.executable, str(RUNNER),
        "--provider", str(provider),
        "--method", "greedy",
        "--budget-ms", str(budget_ms),
        "--artifact", str(artifact),
        "--fixture", "sized",
        "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ]


def write_child(root: Path, name: str, body: str) -> Path:
    child = root / name
    child.write_text("#!/usr/bin/env python3\n" + body)
    child.chmod(0o755)
    return child


def with_child(arguments: list[str], child: Path) -> list[str]:
    return [*arguments, "--algorithm-command-json",
            json.dumps([sys.executable, str(child)])]


def run(arguments: list[str]) -> tuple[int, Record, int]:
    started_ns = perf_counter_ns()
    completed = subprocess.run(
        arguments, check=False, capture_output=True, text=True)
    observed_ns = perf_counter_ns() - started_ns
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded, observed_ns


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def stage_elapsed(record: Record, name: str) -> int:
    timing = record["timing"]
    assert isinstance(timing, dict)
    stages = timing["stages"]
    assert isinstance(stages, list)
    for stage in stages:
        if isinstance(stage, dict) and stage.get("name") == name:
            elapsed = stage.get("elapsed_ns")
            assert isinstance(elapsed, int)
            return elapsed
    return 0


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_supervisor.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    revision_output = subprocess.run(
        [str(provider), "--fixture", "sized", "--objective", "nominal",
         *FIXTURE_ARGUMENTS, "--emit-model"], check=False,
        capture_output=True, text=True)
    revision = json.loads(revision_output.stdout)["source_revision"]
    assert isinstance(revision, str)
    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        # Given a zero-exit child with malformed output, when supervised, then
        # the comparator must reject it with a nonzero exit.
        malformed = write_child(root, "malformed.py", "print('not-json')\n")
        malformed_code, malformed_record, _ = run(with_child(
            command(provider, root / "malformed.json"), malformed))

        # Given dangling user symlinks, when launched, then preflight must refuse
        # them without starting the method child or replacing either entry.
        marker = root / "started"
        marker_child = write_child(
            root, "marker.py",
            f"from pathlib import Path\nPath({str(marker)!r}).write_text('yes')\n",
        )
        dangling_target = root / "dangling.json"
        dangling_target.symlink_to(root / "missing-target")
        target_code, target_record, _ = run(with_child(
            command(provider, dangling_target), marker_child))
        marker.unlink(missing_ok=True)
        dangling_late_target = root / "dangling-late.json"
        dangling_late = dangling_late_target.with_name(
            f"{dangling_late_target.name}.late.raw")
        dangling_late.symlink_to(root / "missing-late")
        late_code, late_record, _ = run(with_child(
            command(provider, dangling_late_target), marker_child))

        # Given a valid child that completes after budget, when the outer process
        # wall is observed, then the result is ineligible and never canonical.
        slow = write_child(
            root, "slow.py",
            "import json\nimport time\n"
            "print(json.dumps({'record_type':'greedy',"
            f"'source_revision':{revision!r},"
            "'limits':{'maximum_path_exploration_steps':1000000},"
            "'timing':{'requested_end_to_end_budget_ms':50},"
            "'status':'candidate_found',"
            "'assignment_node_indices':[0,2,2,3],"
            "'route_candidate_indices':[1,2,0],"
            "'objective_numerator':2268914000000,"
            "'objective_denominator':3000000000000}), flush=True)\n"
            "time.sleep(0.08)\n",
        )
        slow_target = root / "slow.json"
        slow_code, slow_record, slow_wall_ns = run(with_child(
            command(provider, slow_target, 50), slow))

        # Given a deliberately expensive manifest recheck, when controller work
        # fits but outer approval crosses budget, then no target is published.
        large_child = write_child(
            root, "large-child.py",
            "import json\n"
            "print(json.dumps({'record_type':'greedy',"
            f"'source_revision':{revision!r},"
            "'limits':{'maximum_path_exploration_steps':1000000},"
            "'timing':{'requested_end_to_end_budget_ms':20000},"
            "'status':'candidate_found',"
            "'assignment_node_indices':[0,2,2,3],"
            "'route_candidate_indices':[1,2,0],"
            "'objective_numerator':2268914000000,"
            "'objective_denominator':3000000000000}))\n#"
            + "x" * 32_000_000,
        )
        calibration_target = root / "calibration.json"
        calibration_command = with_child(
            command(provider, calibration_target, 20_000), large_child)
        calibration_command[1] = str(CONTROLLER)
        calibration_code, calibration, _ = run(calibration_command)
        calibration_timing = calibration["timing"]
        assert isinstance(calibration_timing, dict)
        controller_elapsed_ns = calibration_timing["elapsed_ns"]
        assert isinstance(controller_elapsed_ns, int)
        check_elapsed_ns = stage_elapsed(
            calibration, "controller_final_approval_checks")
        crossing_budget_ms = (
            controller_elapsed_ns + max(2_000_000, check_elapsed_ns // 2)
        ) // 1_000_000
        crossing_target = root / "crossing.json"
        crossing_child = write_child(
            root, "crossing-child.py",
            large_child.read_text().replace(
                "requested_end_to_end_budget_ms':20000",
                f"requested_end_to_end_budget_ms':{crossing_budget_ms}"))
        crossing_code, crossing, _ = run(with_child(
            command(provider, crossing_target, crossing_budget_ms),
            crossing_child))
        crossing_timing = crossing["timing"]
        crossing_controller = crossing["controller_timing"]
        assert isinstance(crossing_timing, dict)
        assert isinstance(crossing_controller, dict)

        # Given an unverified path, when cleanup is requested, then retention is
        # explicit and the path remains untouched.
        retention_fixture = root / "retention-fixture"
        retention_fixture.mkdir()
        (retention_fixture / "owned-content").write_text("retained")
        retention_record = cleanup_stage(retention_fixture)

        # Given a normal run, when final approval succeeds, then the published
        # bytes, stage labels, proof limits, and timing scope are exact.
        artifact = root / "valid.json"
        valid_code, valid_record, observed_ns = run(
            command(provider, artifact))
        timing = valid_record.get("timing")
        worker_timing = valid_record.get("worker_timing")
        provenance = valid_record.get("provenance")
        artifact_record = valid_record.get("artifact")
        stage_names = [] if not isinstance(worker_timing, dict) else [
            stage.get("name") for stage in worker_timing.get("stages", [])
            if isinstance(stage, dict)
        ]

        checks = [
            check(malformed_code != 0
                  and malformed_record.get("eligibility")
                  != "approval_within_budget",
                  "malformed exit-zero child is rejected nonzero"),
            check(target_code == 2 and late_code == 2
                  and target_record.get("eligibility") == "ineligible_path_exists"
                  and late_record.get("eligibility") == "ineligible_path_exists"
                  and os.path.lexists(dangling_target)
                  and os.path.lexists(dangling_late)
                  and not marker.exists(),
                  "dangling target and stale symlink are refused before work"),
            check(slow_code != 0
                  and slow_record.get("eligibility")
                  == "ineligible_budget_exceeded"
                  and slow_wall_ns >= 50_000_000
                  and not slow_target.exists()
                  and isinstance(slow_record.get("artifact"), dict)
                  and Path(str(slow_record["artifact"].get("staged_path"))).exists()
                  and slow_record["artifact"].get("cleanup") == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  },
                  "outer wall over budget retains its unverified stage"),
            check(calibration_code == 0 and crossing_code != 0
                  and crossing.get("eligibility")
                  == "ineligible_budget_exceeded"
                  and crossing_controller["elapsed_ns"]
                  < crossing_budget_ms * 1_000_000
                  <= crossing_timing["elapsed_ns"]
                  and not crossing_target.exists(),
                  "slow final recheck crossing outer budget cannot publish"),
            check(retention_record == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  }
                  and retention_fixture.exists(),
                  "unverified staging retention is explicit and non-destructive"),
            check(valid_code == 0 and artifact.exists()
                  and valid_record.get("eligibility")
                  == "approval_within_budget"
                  and isinstance(artifact_record, dict)
                  and artifact_record.get("sha256")
                  == sha256(artifact.read_bytes()).hexdigest(),
                  "actual published bytes match the approved digest"),
            check(isinstance(timing, dict)
                  and timing.get("elapsed_ns", observed_ns + 1) <= observed_ns
                  and timing.get("scope")
                  == "supervisor_through_controller_exit_and_final_approval"
                  and timing.get("full_process_wall_claimed") is False,
                  "supervisor timing excludes and disclaims its own output and exit"),
            check("candidate_record_construction" in stage_names
                  and "candidate_serialization" in stage_names,
                  "record construction and byte serialization are distinct stages"),
            check(isinstance(provenance, dict)
                  and provenance.get("dependency_proof_status")
                  in ("partial", "unavailable"),
                  "dependency closure never overclaims complete proof"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
