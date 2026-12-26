#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
SCRIPT = TOOLS / "mapping_milp.py"
sys.path.insert(0, str(TOOLS))

from mapping_milp_model import JsonValue  # noqa: E402


ProviderRecord: TypeAlias = dict[str, JsonValue]


def write_provider_proxy(directory: Path, provider: Path, mutation: str) -> Path:
    proxy = directory / f"provider-{mutation}.py"
    proxy.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import subprocess\n"
        "import sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"mutation = {mutation!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if mutation == 'missing-model' and '--emit-model' in sys.argv:\n"
        "    record.pop('source_revision', None)\n"
        "elif '--validate-candidate' in sys.argv:\n"
        "    if mutation == 'mismatch':\n"
        "        record['source_revision'] = 'different-build-revision'\n"
        "    elif mutation == 'missing-validator':\n"
        "        record.pop('source_revision', None)\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n",
    )
    proxy.chmod(0o755)
    return proxy


def run_milp(provider: Path, artifact: Path) -> tuple[int, ProviderRecord]:
    completed = subprocess.run(
        [sys.executable, str(SCRIPT), "--provider", str(provider),
         "--fixture", "sized", "--objective", "nominal",
         "--functions", "4", "--partition", "train", "--seed", "101",
         "--scenario-weight", "1", "--cpu-weight", "10",
         "--traffic-weight", "1", "--cpu-scale-ppm", "1000000",
         "--traffic-scale-bytes-per-second", "1000000",
         "--freeze-candidate", str(artifact)],
        check=False, capture_output=True, text=True,
    )
    if not completed.stdout:
        print(completed.stderr, file=sys.stderr)
    record = json.loads(completed.stdout)
    assert isinstance(record, dict)
    return completed.returncode, record


def rejected(record: ProviderRecord, artifact: Path) -> bool:
    authoritative_fields = (
        "incumbent_provenance",
        "assignment_node_indices",
        "route_candidate_indices",
        "objective_numerator",
        "objective_denominator",
    )
    return (
        record["feasible_incumbent"] is False
        and record["result_status"] == "inconsistent_solver_result"
        and record["exact_optimality_proven"] is False
        and record["frozen_candidate"] == {
            "status": "not_run", "reason": "source_candidate_rejected"}
        and all(field not in record for field in authoritative_fields)
        and not artifact.exists()
    )


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_milp_provenance.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory() as temporary_directory:
        directory = Path(temporary_directory)
        mismatch_artifact = directory / "mismatch-candidate.json"
        missing_artifact = directory / "missing-candidate.json"
        missing_model_artifact = directory / "missing-model-candidate.json"
        mismatch_code, mismatch = run_milp(
            write_provider_proxy(directory, provider, "mismatch"),
            mismatch_artifact,
        )
        if mismatch_code == 77:
            print("SKIP: real Python MILP solver is unavailable")
            return 77
        missing_code, missing = run_milp(
            write_provider_proxy(directory, provider, "missing-validator"),
            missing_artifact,
        )
        missing_model_code, missing_model = run_milp(
            write_provider_proxy(directory, provider, "missing-model"),
            missing_model_artifact,
        )
        passed = (
            mismatch_code != 0
            and missing_code != 0
            and missing_model_code != 0
            and rejected(mismatch, mismatch_artifact)
            and rejected(missing, missing_artifact)
            and rejected(missing_model, missing_model_artifact)
        )
    if passed:
        print("PASS: mismatched or missing source revisions fail closed")
        return 0
    print("FAIL: source revisions did not gate candidate authority",
          file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
