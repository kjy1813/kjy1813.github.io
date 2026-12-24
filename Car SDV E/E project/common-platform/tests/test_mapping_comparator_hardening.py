#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter_ns


TOOLS = Path(__file__).parents[1] / "tools"
LAUNCHER = TOOLS / "mapping_comparator_supervisor.py"
sys.path.insert(0, str(TOOLS))

from mapping_comparator_cli import Method, parse  # noqa: E402
from mapping_comparator_test_support import (  # noqa: E402
    Record,
    check,
    manifest_names,
)
from mapping_milp_model import JsonValue  # noqa: E402


FIXTURE_ARGUMENTS = [
    "--functions", "4", "--partition", "train", "--seed", "101",
    "--scenario-weight", "1", "--cpu-weight", "10", "--traffic-weight", "1",
    "--cpu-scale-ppm", "1000000",
    "--traffic-scale-bytes-per-second", "1000000",
]
PARENT_MODULES = {
    "mapping_comparator.py",
    "mapping_comparator_cli.py",
    "mapping_comparator_contract.py",
    "mapping_comparator_modes.py",
    "mapping_comparator_process.py",
    "mapping_comparator_public.py",
    "mapping_comparator_receipt.py",
    "mapping_comparator_receipt_io.py",
    "mapping_comparator_receipt_model.py",
    "mapping_comparator_stage.py",
    "mapping_holdout_receipt.py",
    "mapping_frozen_candidate.py",
    "mapping_frozen_config.py",
    "mapping_milp_model.py",
}


def command(provider: Path, artifact: Path, budget_ms: int,
            method: Method = "greedy") -> list[str]:
    return [
        sys.executable, str(LAUNCHER),
        "--provider", str(provider),
        "--method", method,
        "--budget-ms", str(budget_ms),
        "--artifact", str(artifact),
        "--fixture", "sized",
        "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ]


def run(arguments: list[str]) -> tuple[int, Record, int]:
    started_ns = perf_counter_ns()
    completed = subprocess.run(
        arguments, check=False, capture_output=True, text=True)
    elapsed_ns = perf_counter_ns() - started_ns
    if not completed.stdout:
        print(completed.stderr, file=sys.stderr)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded, elapsed_ns


def write_child(root: Path, name: str, body: str) -> Path:
    child = root / name
    child.write_text("#!/usr/bin/env python3\n" + body)
    child.chmod(0o755)
    return child


def valid_record(revision: str, budget_ms: int = 5_000) -> str:
    return (
        "{\"record_type\":\"greedy\",\"status\":\"candidate_found\","
        f"\"source_revision\":{json.dumps(revision)},"
        "\"limits\":{\"maximum_path_exploration_steps\":1000000},"
        f"\"timing\":{{\"requested_end_to_end_budget_ms\":{budget_ms}}},"
        "\"assignment_node_indices\":[0,2,2,3],"
        "\"route_candidate_indices\":[1,2,0],"
        "\"objective_numerator\":2268914000000,"
        "\"objective_denominator\":3000000000000}"
    )


def algorithm_override(arguments: list[str], child: Path,
                       interpreter_flags: list[str] | None = None) -> None:
    flags = [] if interpreter_flags is None else interpreter_flags
    arguments.extend((
        "--algorithm-command-json",
        json.dumps([sys.executable, *flags, str(child)]),
    ))


def write_provider_proxy(root: Path, provider: Path) -> Path:
    proxy = root / "slow-provider.py"
    proxy.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import subprocess\n"
        "import sys\n"
        "import time\n"
        f"provider = {str(provider.resolve())!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--validate-candidate' in sys.argv:\n"
        "    time.sleep(0.08)\n"
        "    record['test_padding'] = 'x' * 16000000\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n"
    )
    proxy.chmod(0o755)
    return proxy


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_hardening.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    revision_record = subprocess.run(
        [str(provider), "--fixture", "sized", "--objective", "nominal",
         *FIXTURE_ARGUMENTS, "--emit-model"], check=False,
        capture_output=True, text=True)
    revision = json.loads(revision_record.stdout)["source_revision"]
    assert isinstance(revision, str)
    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        # Given a zero total budget, when the method returns no vectors, then
        # budget precedence wins while the complete child telemetry is retained.
        zero_code, zero, _ = run(command(provider, root / "zero.json", 0))

        # Given the real SciPy runner without site packages, when it exits 77,
        # then availability remains the method status rather than invalid mapping.
        no_scipy_interpreter = write_child(
            root, "python-no-scipy",
            "import importlib.abc\n"
            "from pathlib import Path\n"
            "import runpy, sys, types\n"
            "sys.modules.setdefault('numpy', types.ModuleType('numpy'))\n"
            "class BlockScipy(importlib.abc.MetaPathFinder):\n"
            "    def find_spec(self, fullname, path=None, target=None):\n"
            "        if fullname == 'scipy' or fullname.startswith('scipy.'):\n"
            "            raise ModuleNotFoundError(\n"
            "                \"No module named 'scipy'\", name='scipy')\n"
            "        return None\n"
            "sys.meta_path.insert(0, BlockScipy())\n"
            "script = sys.argv[1]\n"
            "sys.argv = sys.argv[1:]\n"
            "sys.path.insert(0, str(Path(script).resolve().parent))\n"
            "runpy.run_path(script, run_name='__main__')\n",
        )
        unavailable_command = command(
            provider, root / "unavailable.json", 5_000, "scipy")
        unavailable_command.extend((
            "--python-executable", str(no_scipy_interpreter),
        ))
        unavailable_code, unavailable, _ = run(unavailable_command)

        # Given existing user data at either publication path, when launched,
        # then the runner refuses before starting any comparator child.
        marker = root / "algorithm-started"
        marker_child = write_child(
            root, "marker.py",
            f"from pathlib import Path\nPath({str(marker)!r}).write_text('started')\n"
            f"print({valid_record(revision)!r})\n",
        )
        target = root / "existing.json"
        target.write_text("user-target")
        existing_command = command(provider, target, 5_000)
        algorithm_override(existing_command, marker_child)
        existing_code, existing, _ = run(existing_command)
        late_target = root / "late-existing.json"
        late_path = late_target.with_name(f"{late_target.name}.late.raw")
        late_path.write_text("user-late")
        existing_late_command = command(provider, late_target, 5_000)
        algorithm_override(existing_late_command, marker_child)
        existing_late_code, existing_late, _ = run(existing_late_command)

        # Given a Python interpreter flag before the script, when provenance is
        # captured, then the script and full parent import closure are manifest.
        valid_child = write_child(
            root, "valid.py", f"print({valid_record(revision)!r})\n")
        valid_artifact = root / "valid.json"
        valid_command = command(provider, valid_artifact, 5_000)
        algorithm_override(valid_command, valid_child, ["-B"])
        valid_code, valid, observed_wall_ns = run(valid_command)

        # Given source mutation after the algorithm exits, when final provenance
        # is checked immediately before publish, then no canonical target appears.
        mutable_child = write_child(
            root, "mutable.py",
            "from pathlib import Path\n"
            "import time\n"
            f"print({valid_record(revision)!r}, flush=True)\n"
            "time.sleep(0.03)\n"
            "path = Path(__file__)\n"
            "path.write_text(path.read_text() + '\\n# changed\\n')\n",
        )
        mutation_artifact = root / "mutation.json"
        mutation_command = command(provider, mutation_artifact, 5_000)
        algorithm_override(mutation_command, mutable_child, ["-B"])
        mutation_code, mutation, _ = run(mutation_command)

        # Given a large authoritative validation record and a narrow budget,
        # when staging completes late, then the target is absent and raw is late.
        slow_artifact = root / "slow-write.json"
        slow_child = write_child(
            root, "slow-valid.py",
            f"print({valid_record(revision, 100)!r})\n")
        slow_command = command(
            write_provider_proxy(root, provider), slow_artifact, 100)
        algorithm_override(slow_command, slow_child, ["-B"])
        slow_code, slow, _ = run(slow_command)

        default_options = parse([
            "--provider", str(provider), "--method", "scipy",
            "--budget-ms", "1", "--artifact", str(root / "unused.json"),
            "--fixture", "sized", "--objective", "nominal",
        ], TOOLS / "mapping_milp.py")

        valid_bytes = valid_artifact.read_bytes()
        timing = valid["timing"]
        assert isinstance(timing, dict)
        checks = [
            check(zero_code == 1
                  and zero["eligibility"] == "ineligible_budget_exceeded"
                  and zero["method_status"] == "search_limit_reached"
                  and isinstance(zero["child"], dict),
                  "zero budget outranks no-vector method status"),
            check(unavailable_code == 77
                  and unavailable["eligibility"] == "ineligible_method_status"
                  and unavailable["method_status"] == "solver_unavailable"
                  and unavailable["child"]["missing_module"] == "scipy",
                  "solver unavailability remains searchable child telemetry"),
            check(existing_code == 2 and existing_late_code == 2
                  and existing["eligibility"] == "ineligible_path_exists"
                  and existing_late["eligibility"] == "ineligible_path_exists"
                  and target.read_text() == "user-target"
                  and late_path.read_text() == "user-late"
                  and not marker.exists(),
                  "existing target or late path is refused non-destructively"),
            check(valid_code == 0
                  and PARENT_MODULES.issubset(manifest_names(valid))
                  and valid_child.name in manifest_names(valid)
                  and Path(sys.executable).resolve().name in manifest_names(valid),
                  "manifest covers interpreter, flagged script, and parent closure"),
            check(valid["artifact"]["sha256"]
                  == sha256(valid_bytes).hexdigest(),
                  "reported artifact SHA-256 matches bytes read by the test"),
            check(timing["elapsed_ns"] <= observed_wall_ns
                  and timing["scope"] ==
                  "supervisor_through_controller_exit_and_final_approval"
                  and timing["full_process_wall_claimed"] is False
                  and isinstance(zero["child_timing"], dict),
                  "launcher wall includes worker exit and retains child timing"),
            check(mutation_code == 1
                  and mutation["eligibility"] == "ineligible_provenance"
                  and not mutation_artifact.exists(),
                  "final provenance recheck catches post-algorithm mutation"),
            check(slow_code == 1
                  and slow["eligibility"] == "ineligible_budget_exceeded"
                  and not slow_artifact.exists()
                  and Path(slow["artifact"]["staged_path"]).exists()
                  and slow["artifact"]["cleanup"] == {
                      "status": "retained",
                      "ownership": "unverified",
                      "reason": "ownership_unverified",
                  }
                  and (Path(slow["artifact"]["staged_path"]).stat().st_mode
                       & 0o077) == 0,
                  "slow rejected staging is audited and retained after budget"),
            check(default_options.python_executable == Path(sys.executable),
                  "default SciPy interpreter is the current Python executable"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
