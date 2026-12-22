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
        "record = {'schema_version': 3,"
        "'eligibility': 'approval_within_budget',"
        "'artifact': {'status': 'written', 'path': str(artifact),"
        "'sha256': sha256(content).hexdigest()},"
        "'provenance': {'dependency_proof_status': 'partial'}}\n"
        "print(json.dumps(record, separators=(',', ':')), flush=True)\n"
        f"time.sleep({delay_seconds!r})\n"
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

        # Given pre-existing user bytes, when the harness starts, then it refuses
        # before invoking a supervisor and leaves those bytes unchanged.
        existing_target = root / "existing.json"
        existing_target.write_text("user-data")
        existing_code, existing = run(command(
            provider, existing_target, 5_000,
            write_fake_supervisor(root, 0.0)))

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
                  and delayed["external_e2e"]["elapsed_ns"] >= 80_000_000,
                  "delayed supervisor exit is posthoc ineligible and preserved"),
            check(partial_code == 0
                  and partial.get("classification")
                  == "within_target_provenance_partial"
                  and "eligibility" not in partial
                  and partial["trusted_production_claim"] is False,
                  "partial provenance is observational rather than eligible"),
            check(existing_code != 0
                  and existing.get("classification")
                  == "refused_preexisting_path"
                  and existing_target.read_text() == "user-data",
                  "pre-existing artifact is refused without overwrite"),
            check(real_code == 0
                  and real.get("classification")
                  == "within_target_provenance_partial"
                  and real["artifact"]["hash_matches_supervisor"] is True
                  and real["artifact"]["same_inode_guaranteed"] is False
                  and real_target.exists(),
                  "real supervisor is hashed after exit with honest TOCTOU scope"),
            check(benchmark_code != 0
                  and benchmark.get("classification")
                  == "benchmark_proof_unavailable"
                  and benchmark["supervisor"]["eligibility"]
                  == "benchmark_proof_unavailable"
                  and not benchmark_target.exists(),
                  "benchmark proof refusal remains explicit after process exit"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
