#!/usr/bin/env python3

from __future__ import annotations

from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from mapping_comparator_test_support import (
    EXPECTED_STAGES,
    EXPECTED_WORKER_STAGES,
    SCIPY_MODULES,
    Record,
    base_command,
    check,
    manifest_names,
    manifest_paths,
    run,
    stage_names,
    worker_stage_names,
    write_missing_child,
    write_revision_proxy,
    write_slow_child,
)


def main() -> int:
    if len(sys.argv) not in (2, 3):
        print("test_mapping_comparator.py PROVIDER [--scipy]", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    scipy_enabled = len(sys.argv) == 3 and sys.argv[2] == "--scipy"
    if len(sys.argv) == 3 and not scipy_enabled:
        print("unknown test mode", file=sys.stderr)
        return 2

    with TemporaryDirectory() as temporary_directory:
        root = Path(temporary_directory)

        # Given real finite-fixture producers, when each completes under budget,
        # then every result is independently validated and frozen by one runner.
        methods = ["greedy", "local", "multi", "incremental", "cycle"]
        if scipy_enabled:
            methods.append("scipy")
        successful: list[tuple[int, Record, Path]] = []
        for method in methods:
            artifact = root / f"{method}.json"
            budget_ms = 20_000 if method == "scipy" else 5_000
            code, record = run(base_command(
                provider, method, artifact, budget_ms))
            successful.append((code, record, artifact))

        # Given a child that flushes valid vectors and only then sleeps, when the
        # parent observes process completion, then the late result is ineligible.
        late_artifact = root / "late.json"
        revision = successful[0][1]["child"]["source_revision"]
        assert isinstance(revision, str)
        slow_child = write_slow_child(root, revision, 100)
        late_command = base_command(provider, "greedy", late_artifact, 100)
        late_command.extend((
            "--algorithm-command-json",
            json.dumps([sys.executable, str(slow_child)]),
        ))
        late_code, late = run(late_command)

        # Given dirty build provenance, when benchmark mode is requested, then
        # execution fails closed before any candidate can become authoritative.
        rejected_artifact = root / "rejected.json"
        dirty_provider = write_revision_proxy(
            root, provider, "dirty", "76ddbad-dirty")
        rejected_command = base_command(
            dirty_provider, "greedy", rejected_artifact)
        rejected_command.append("--benchmark-mode")
        rejected_code, rejected = run(rejected_command)

        unknown_artifact = root / "unknown.json"
        unknown_provider = write_revision_proxy(
            root, provider, "unknown", "unknown")
        unknown_command = base_command(
            unknown_provider, "greedy", unknown_artifact)
        unknown_command.append("--benchmark-mode")
        unknown_code, unknown = run(unknown_command)

        mismatch_artifact = root / "mismatch.json"
        clean_provider = write_revision_proxy(
            root, provider, "clean", "a" * 40)
        mismatch_command = base_command(
            clean_provider, "greedy", mismatch_artifact)
        mismatch_command.extend(("--benchmark-mode", "--expected-revision", "b" * 40))
        mismatch_code, mismatch = run(mismatch_command)

        proof_artifact = root / "proof-unavailable.json"
        proof_provider = write_revision_proxy(
            root, provider, "proof", "a" * 40)
        proof_command = base_command(
            proof_provider, "greedy", proof_artifact)
        proof_command.append("--benchmark-mode")
        proof_code, proof = run(proof_command)

        missing_artifact = root / "missing.json"
        missing_command = base_command(provider, "greedy", missing_artifact)
        missing_command.extend((
            "--algorithm-command-json",
            json.dumps([sys.executable,
                        str(write_missing_child(root, revision, 5_000))]),
        ))
        missing_code, missing = run(missing_command)

        checks = [
            check(
                all(code == 0
                    and record["eligibility"] == "approval_within_budget"
                    and record["validation_status"] == "feasible"
                    and stage_names(record) == EXPECTED_STAGES
                    and worker_stage_names(record) == EXPECTED_WORKER_STAGES
                    and artifact.exists()
                    for code, record, artifact in successful),
                "Greedy, local variants, and optional SciPy share all timed stages",
            ),
            check(
                all(record["artifact"]["sha256"]
                    == sha256(artifact.read_bytes()).hexdigest()
                    for _, record, artifact in successful),
                "every approved publication binds the exact written bytes",
            ),
            check(
                not scipy_enabled or any(
                    record["method"] == "scipy"
                    and SCIPY_MODULES.issubset(manifest_names(record))
                    and any("/numpy/" in path for path in manifest_paths(record))
                    and any("/scipy/" in path for path in manifest_paths(record))
                    and any(path.endswith(".so")
                            for path in manifest_paths(record))
                    and record["provenance"]["dependency_proof_status"]
                    in ("partial", "unavailable")
                    for _, record, _ in successful),
                "SciPy provenance hashes package and bundled native files while "
                "classifying unresolved closure without claiming completeness",
            ),
            check(
                late_code == 1
                and late["eligibility"] == "ineligible_budget_exceeded"
                and late["method_status"] == "candidate_found"
                and late["validation_status"] == "feasible"
                and late["timing"]["elapsed_ns"] >= 150_000_000
                and stage_names(late) == EXPECTED_STAGES
                and not late_artifact.exists()
                and Path(late["artifact"]["staged_path"]).exists(),
                "post-output child delay cannot publish a canonical artifact",
            ),
            check(
                all(code != 0
                    and record["eligibility"] == "ineligible_provenance"
                    and record["artifact"]["status"] == "not_created"
                    and not artifact.exists()
                    for code, record, artifact in (
                        (rejected_code, rejected, rejected_artifact),
                        (unknown_code, unknown, unknown_artifact),
                        (mismatch_code, mismatch, mismatch_artifact),
                    )),
                "benchmark mode rejects dirty, unknown, and mismatched revisions",
            ),
            check(
                proof_code != 0
                and proof["eligibility"] == "benchmark_proof_unavailable"
                and proof["artifact"]["status"] == "not_created"
                and not proof_artifact.exists(),
                "clean-revision benchmark mode refuses unavailable proof",
            ),
            check(
                missing_code == 1
                and missing["eligibility"] == "ineligible_invalid_candidate"
                and missing["artifact"]["status"] == "not_created"
                and not missing_artifact.exists()
                and stage_names(missing) == EXPECTED_STAGES,
                "missing candidate vectors record completed stages without artifact claim",
            ),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
