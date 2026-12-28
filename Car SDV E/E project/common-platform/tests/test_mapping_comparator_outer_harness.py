#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias

from mapping_comparator_test_support import write_revision_proxy


TOOLS = Path(__file__).parents[1] / "tools"
HARNESS = TOOLS / "mapping_comparator_outer_harness.py"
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


def command(provider: Path, artifact: Path, budget_ms: int,
            supervisor: Path | None = None) -> list[str]:
    arguments = [sys.executable, str(HARNESS)]
    if supervisor is not None:
        arguments.extend(("--supervisor-runner", str(supervisor)))
    arguments.extend((
        "--provider", str(provider), "--method", "greedy",
        "--budget-ms", str(budget_ms), "--artifact", str(artifact),
        "--fixture", "sized", "--objective", "nominal",
        "--fixture-arguments-json", json.dumps(FIXTURE_ARGUMENTS),
    ))
    return arguments


def receipt_path(artifact: Path) -> Path:
    return artifact.with_name(f"{artifact.name}.receipt.json")


def write_fake_supervisor(root: Path, delay_seconds: float) -> Path:
    fake = root / f"fake-supervisor-{delay_seconds}.py"
    fake.write_text(
        "#!/usr/bin/env python3\n"
        "from hashlib import sha256\n"
        "import json\n"
        "from pathlib import Path\n"
        "import sys\n"
        "import time\n"
        "artifact = Path(sys.argv[sys.argv.index('--artifact') + 1])\n"
        "content = b'approved-artifact\\n'\n"
        "artifact.write_bytes(content)\n"
        "artifact.chmod(0o400)\n"
        "record = {'schema_version': 3,"
        "'record_type': 'mapping_comparator_result',"
        "'eligibility': 'approval_within_budget',"
        "'method': 'greedy',"
        "'artifact': {'status': 'written', 'path': str(artifact),"
        "'sha256': sha256(content).hexdigest(),"
        "'file_sha256': sha256(content).hexdigest()},"
        "'provenance': {'dependency_proof_status': 'partial'}}\n"
        "print(json.dumps(record, separators=(',', ':')), flush=True)\n"
        f"time.sleep({delay_seconds!r})\n"
    )
    fake.chmod(0o755)
    return fake


def write_rejected_supervisor(root: Path) -> Path:
    fake = root / "rejected-supervisor.py"
    fake.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import sys\n"
        "private = sys.argv[sys.argv.index('--artifact') + 1]\n"
        "record = {'schema_version': 3,"
        "'record_type': 'mapping_comparator_result',"
        "'eligibility': 'ineligible_provenance',"
        "'method': 'greedy',"
        "'artifact': {'status': 'rejected_staging', 'path': private,"
        "'nested_provider_data': {'private_path': private}},"
        "'provenance': {'source_revision': private,"
        "'dependency_proof_status': 'partial'},"
        "'timing': {'private_path': private}}\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(1)\n"
    )
    fake.chmod(0o755)
    return fake


def write_missing_supervisor(root: Path) -> Path:
    fake = root / "missing-supervisor.py"
    fake.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import sys\n"
        "private = sys.argv[sys.argv.index('--artifact') + 1]\n"
        "record = {'schema_version': 3,"
        "'record_type': 'mapping_comparator_result',"
        "'eligibility': 'approval_within_budget',"
        "'method': 'greedy',"
        "'artifact': {'status': 'written', 'path': private,"
        "'nested_provider_data': {'private_path': private}},"
        "'provenance': {'dependency_proof_status': 'partial'}}\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
    )
    fake.chmod(0o755)
    return fake


def run(arguments: list[str]) -> tuple[int, Record]:
    completed = subprocess.run(
        arguments, check=False, capture_output=True, text=True)
    if not completed.stdout:
        print(completed.stderr, file=sys.stderr)
    decoded: JsonValue = json.loads(completed.stdout)
    assert isinstance(decoded, dict)
    return completed.returncode, decoded


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_outer_harness.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        # Given supervisor output followed by delayed exit, when external wall
        # exceeds target, then the artifact is preserved as posthoc ineligible.
        delayed_target = root / "delayed.json"
        delayed_code, delayed = run(command(
            provider, delayed_target, 20,
            write_fake_supervisor(root, 0.08)))

        # Given partial provenance within target, when classified after exit,
        # then the result is observational and never a trusted eligibility claim.
        partial_target = root / "partial.json"
        partial_code, partial = run(command(
            provider, partial_target, 5_000,
            write_fake_supervisor(root, 0.0)))

        rejected_target = root / "private-rejected.json"
        rejected_code, rejected = run(command(
            provider, rejected_target, 5_000,
            write_rejected_supervisor(root)))

        missing_target = root / "private-missing.json"
        missing_code, missing = run(command(
            provider, missing_target, 5_000,
            write_missing_supervisor(root)))

        # Given pre-existing user bytes, when the harness starts, then it refuses
        # before invoking a supervisor and leaves those bytes unchanged.
        existing_target = root / "existing.json"
        existing_target.write_text("user-data")
        existing_code, existing = run(command(
            provider, existing_target, 5_000,
            write_fake_supervisor(root, 0.0)))

        existing_receipt_target = root / "existing-receipt.json"
        existing_receipt = receipt_path(existing_receipt_target)
        existing_receipt.write_text("user-receipt")
        existing_receipt_code, existing_receipt_record = run(command(
            provider, existing_receipt_target, 5_000,
            write_fake_supervisor(root, 0.0)))

        invalid_parent = root / "private-parent"
        invalid_parent.write_text("not a directory")
        os_error_code, os_error = run(command(
            provider, invalid_parent / "private-artifact.json", 5_000))

        # Given the real supervisor, when it completes within target, then the
        # harness hashes the artifact after exit and records TOCTOU limitations.
        real_target = root / "real.json"
        real_code, real = run(command(provider, real_target, 5_000))

        # Given a clean revision but incomplete dependency proof, when benchmark
        # mode is requested, then the outer classification names that refusal.
        benchmark_target = root / "benchmark.json"
        benchmark_command = command(
            write_revision_proxy(root, provider, "proof", "a" * 40),
            benchmark_target, 5_000)
        benchmark_command.append("--benchmark-mode")
        benchmark_code, benchmark = run(benchmark_command)

        checks = [
            check(delayed_code != 0
                  and delayed.get("classification") == "posthoc_ineligible"
                  and delayed_target.read_text() == "approved-artifact\n"
                  and delayed["artifact"]["status"]
                  == "posthoc_ineligible_preserved"
                  and not receipt_path(delayed_target).exists()
                  and delayed["external_e2e"]["elapsed_ns"] >= 80_000_000,
                  "delayed supervisor exit is posthoc ineligible and preserved"),
            check(partial_code != 0
                  and partial.get("classification")
                  == "within_target_untrusted_supervisor_override"
                  and partial["artifact"]["pairing_persisted"] is True
                  and partial["receipt"]["status"] == "committed"
                  and receipt_path(partial_target).exists()
                  and "eligibility" not in partial
                  and partial["trusted_production_claim"] is False
                  and str(root) not in json.dumps(partial),
                  "paired override remains untrusted without private paths"),
            check(rejected_code != 0
                  and rejected.get("classification") == "supervisor_rejected"
                  and str(root) not in json.dumps(rejected)
                  and "nested_provider_data" not in json.dumps(rejected),
                  "rejected supervisor data is reduced to a safe summary"),
            check(missing_code != 0
                  and missing.get("classification") == "posthoc_artifact_missing"
                  and str(root) not in json.dumps(missing)
                  and "nested_provider_data" not in json.dumps(missing),
                  "missing artifact output cannot echo supervisor paths"),
            check(existing_code != 0
                  and existing.get("classification")
                  == "refused_preexisting_path"
                  and existing_target.read_text() == "user-data"
                  and str(root) not in json.dumps(existing),
                  "pre-existing artifact is refused without overwrite"),
            check(existing_receipt_code != 0
                  and existing_receipt_record.get("classification")
                  == "refused_preexisting_path"
                  and existing_receipt.read_text() == "user-receipt"
                  and not existing_receipt_target.exists(),
                  "pre-existing receipt is refused and preserved before work"),
            check(os_error_code != 0
                  and os_error.get("classification") == "harness_error"
                  and str(root) not in json.dumps(os_error),
                  "local filesystem errors never expose their path"),
            check(real_code == 0
                  and real.get("classification")
                  == "within_target_provenance_partial"
                  and real["artifact"]["hash_matches_supervisor"] is True
                  and real["artifact"]["same_inode_guaranteed"] is False
                  and real["artifact"]["pairing_persisted"] is True
                  and real["receipt"]["status"] == "committed"
                  and real["receipt"]["classification"]
                  == "within_target_provenance_partial"
                  and receipt_path(real_target).exists()
                  and str(root) not in json.dumps(real)
                  and str(provider) not in json.dumps(real)
                  and "child_command" not in json.dumps(real)
                  and real_target.stat().st_mode & 0o077 == 0
                  and real_target.exists(),
                  "real artifact commits a truthful partial receipt"),
            check(benchmark_code != 0
                  and benchmark.get("classification")
                  == "benchmark_proof_unavailable"
                  and benchmark["supervisor"]["eligibility"]
                  == "benchmark_proof_unavailable"
                  and not benchmark_target.exists()
                  and not receipt_path(benchmark_target).exists(),
                  "benchmark proof refusal remains explicit after process exit"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
