#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


TOOLS = Path(__file__).parents[1] / "tools"
SUPERVISOR = TOOLS / "mapping_comparator_supervisor.py"
RECEIPT_CLI = TOOLS / "mapping_comparator_receipt.py"
sys.path.insert(0, str(TOOLS))

import mapping_comparator_process as process  # noqa: E402
import mapping_comparator_public as public  # noqa: E402
import mapping_comparator_receipt as receipt  # noqa: E402
from mapping_milp_model import JsonValue  # noqa: E402


FIXTURE_ARGUMENTS = [
    "--functions", "4", "--partition", "train", "--seed", "101",
    "--scenario-weight", "1", "--cpu-weight", "10", "--traffic-weight", "1",
    "--cpu-scale-ppm", "1000000",
    "--traffic-scale-bytes-per-second", "1000000",
]


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def command(provider: Path, artifact: Path) -> list[str]:
    return [
        sys.executable, str(SUPERVISOR),
        "--provider", str(provider), "--method", "scipy",
        "--budget-ms", "5000", "--artifact", str(artifact),
        "--fixture", "sized", "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ]


def run(arguments: list[str]) -> dict[str, JsonValue]:
    completed = subprocess.run(
        arguments, check=False, capture_output=True, text=True)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return decoded


def contract() -> dict[str, JsonValue]:
    return receipt.comparison_contract(
        "greedy", "sized", "nominal", tuple(FIXTURE_ARGUMENTS), 5_000)


def legacy_receipt(artifact_digest: str) -> bytes:
    record = {
        "schema_version": 1,
        "record_type": "mapping_comparator_receipt",
        "commit_status": "committed",
        "artifact_sha256": artifact_digest,
        "classification": "within_target_provenance_partial",
        "dependency_proof_status": "partial",
        "method_identity": "configured_builtin",
        "trusted_production_claim": False,
        "external_e2e": {
            "clock": "perf_counter_ns",
            "scope":
                "outer_before_supervisor_spawn_through_stdout_capture_and_exit",
            "elapsed_ns": 123,
            "target_ms": 5_000,
            "complete_supervisor_subprocess": True,
            "excluded_scope": [
                "post_exit_artifact_hash", "post_exit_classification",
                "receipt_creation_and_publication", "outer_result_serialization",
                "stdout_flush", "outer_process_exit",
            ],
        },
        "limitations": {
            "authenticity_proven": False,
            "same_uid_replacement_prevented": False,
        },
    }
    return (json.dumps(record, sort_keys=True, separators=(",", ":"))
            + "\n").encode("ascii")


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_final_reliability.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory() as directory:
        root = Path(directory)

        collision_target = root / "collision.json"
        original_clock = process.perf_counter_ns
        process.perf_counter_ns = lambda: 777
        collision_temporary = root / (
            f".{collision_target.name}.{os.getpid()}.777.tmp")
        collision_temporary.write_bytes(b"foreign-user-data\n")
        try:
            try:
                process.atomic_write(collision_target, b"candidate\n")
            except process.ComparatorProcessError:
                collision_rejected = True
            else:
                collision_rejected = False
        finally:
            process.perf_counter_ns = original_clock

        custom_python = root / "custom-python"
        custom_python.write_text(
            "#!/usr/bin/env python3\n"
            "import os, sys\n"
            "os.execv(sys.executable, [sys.executable, *sys.argv[1:]])\n")
        custom_python.chmod(0o755)
        python_command = command(provider, root / "custom-python.json")
        python_command.extend(("--python-executable", str(custom_python)))
        python_record = run(python_command)

        custom_runner = root / "custom-scipy.py"
        custom_runner.write_text("#!/usr/bin/env python3\nprint('{}')\n")
        custom_runner.chmod(0o755)
        runner_command = command(provider, root / "custom-runner.json")
        runner_command.extend(("--scipy-runner", str(custom_runner)))
        runner_record = run(runner_command)

        markerless = root / "markerless.json"
        markerless_content = b'{}\n'
        markerless.write_bytes(markerless_content)
        markerless.chmod(0o400)
        markerless_digest = sha256(markerless_content).hexdigest()
        receipt.publish_receipt(
            markerless,
            {"sha256": markerless_digest, "file_sha256": markerless_digest},
            "within_target_provenance_partial", "partial",
            "configured_builtin", 123, 5_000,
            method="greedy", comparison_contract=contract())
        persisted = json.loads(receipt.receipt_path(markerless).read_text())
        markerless_cli = subprocess.run([
            sys.executable, str(RECEIPT_CLI), "--artifact", str(markerless),
        ], check=False, capture_output=True, text=True)
        markerless_result = json.loads(markerless_cli.stdout)

        legacy = root / "legacy.json"
        marker = {
            "comparator_observation": {
                "standalone_timing_claim": False,
                "timing_classification":
                    "requires_digest_bound_outer_result",
            },
        }
        legacy_content = json.dumps(marker, separators=(",", ":")).encode("ascii")
        legacy.write_bytes(legacy_content)
        legacy.chmod(0o400)
        receipt.receipt_path(legacy).write_bytes(
            legacy_receipt(sha256(legacy_content).hexdigest()))
        receipt.receipt_path(legacy).chmod(0o400)
        legacy_verified = receipt.verify_declared_receipt(legacy)

        timing = public.outer_result_base({}, 0, 123, 5_000, "")["external_e2e"]
        assert isinstance(timing, dict)

        collision_preserved = collision_temporary.exists() and \
            collision_temporary.read_bytes() == b"foreign-user-data\n"
        target_safe = not collision_target.exists() or \
            collision_target.read_bytes() == b"candidate\n"
        checks = [
            check(collision_preserved and target_safe
                  and (collision_rejected or collision_target.exists()),
                  "atomic write collision never removes unowned data"),
            check(python_record.get("method_identity") == "caller_override"
                  and python_record.get("trusted_method_claim") is False,
                  "custom Python executable is an untrusted method override"),
            check(runner_record.get("method_identity") == "caller_override"
                  and runner_record.get("trusted_method_claim") is False,
                  "custom SciPy runner is an untrusted method override"),
            check(persisted.get("schema_version") == 3
                  and persisted.get("method") == "greedy"
                  and persisted.get("comparison_contract") == contract(),
                  "receipt persists method and canonical comparison contract"),
            check(markerless_cli.returncode == 1
                  and markerless_result.get("status") == "invalid",
                  "receipt CLI rejects markerless artifact pairs"),
            check(legacy_verified is not None
                  and not receipt.usable_observation(legacy_verified),
                  "legacy unbound receipt is parsed but never usable"),
            check(timing.get("interpretation") == "deadline_compliance_only"
                  and timing.get("optimization_runtime_claimed") is False
                  and timing.get("child_budget_forwarding")
                  == "full_requested_budget_without_setup_subtraction"
                  and timing.get("candidate_evaluation_budget_comparability")
                  == "local_search_methods_only",
                  "outer timing is deadline-only and limits comparability scope"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
