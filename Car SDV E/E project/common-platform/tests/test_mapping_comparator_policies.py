#!/usr/bin/env python3

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from mapping_comparator_forgery_support import (
    contradictory_provider,
    objective_forging_provider,
    provider_with_private_validation,
    result_forging_provider,
    status_forging_provider,
)
from mapping_comparator_test_support import (
    FIXTURE_ARGUMENTS,
    Record,
    base_command,
    check,
    run,
)


def producer_command(provider: Path, flag: str) -> list[str]:
    return [
        str(provider), "--fixture", "sized", "--objective", "nominal",
        *FIXTURE_ARGUMENTS, "--local-search", flag,
        "--max-candidate-evaluations", "1000000",
        "--max-local-search-iterations", "1000",
        "--max-wall-time-ms", "5000",
        "--max-end-to-end-time-ms", "5000",
    ]


def with_custom(command: list[str], producer: list[str]) -> list[str]:
    return [*command, "--algorithm-command-json", json.dumps(producer)]


def artifact_policy(path: Path) -> Record:
    decoded = json.loads(path.read_text())
    assert isinstance(decoded, dict)
    policy = decoded["search_policy_controls"]
    assert isinstance(policy, dict)
    return policy


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_policies.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory(prefix="mapping-comparator-policy-") as directory:
        root = Path(directory)
        explicit: list[tuple[int, Record, Path, str]] = []
        for method, allocation in (
                ("balanced", "balanced"),
                ("adaptive", "adaptive_balanced")):
            artifact = root / f"{method}.json"
            code, record = run(base_command(provider, method, artifact))
            explicit.append((code, record, artifact, allocation))

        matching_artifact = root / "custom-adaptive-match.json"
        matching_code, matching = run(with_custom(
            base_command(provider, "adaptive", matching_artifact),
            producer_command(
                provider, "--adaptive-balanced-deterministic-multi-start"),
        ))
        matching_content = json.loads(matching_artifact.read_text())

        private_artifact = root / "private-validation.json"
        private_code, _private_record = run(base_command(
            provider_with_private_validation(root, provider),
            "greedy", private_artifact))
        private_content = json.loads(private_artifact.read_text())
        private_validation = private_content["source_validation"]

        mismatch_cases: list[tuple[int, Record, Path]] = []
        for name, requested, emitted_flag in (
                ("multi-as-adaptive", "multi",
                 "--adaptive-balanced-deterministic-multi-start"),
                ("adaptive-as-balanced", "adaptive",
                 "--balanced-deterministic-multi-start")):
            artifact = root / f"{name}.json"
            code, record = run(with_custom(
                base_command(provider, requested, artifact),
                producer_command(provider, emitted_flag),
            ))
            mismatch_cases.append((code, record, artifact))

        contract_mismatch_cases: list[tuple[int, Record, Path]] = []
        adaptive_command = producer_command(
            provider, "--adaptive-balanced-deterministic-multi-start")
        capped_command = list(adaptive_command)
        capped_command[
            capped_command.index("--max-candidate-evaluations") + 1] = "1"
        for name, producer in (
                ("adaptive-incremental", [*adaptive_command,
                                          "--incremental-objective"]),
                ("adaptive-cycle", [*adaptive_command,
                                    "--max-three-function-move-combinations",
                                    "7"]),
                ("adaptive-evaluation-cap", capped_command)):
            artifact = root / f"{name}.json"
            code, record = run(with_custom(
                base_command(provider, "adaptive", artifact), producer))
            contract_mismatch_cases.append((code, record, artifact))

        outer_help = subprocess.run([
            sys.executable,
            str(Path(__file__).parents[1] / "tools" /
                "mapping_comparator_outer_harness.py"),
            "--help",
        ], check=False, capture_output=True, text=True)

        forged_objectives: list[tuple[int, Record, Path]] = []
        for mode in ("incorrect", "missing", "boolean"):
            artifact = root / f"forged-{mode}.json"
            child = objective_forging_provider(root, provider, mode)
            code, record = run(with_custom(
                base_command(provider, "adaptive", artifact),
                producer_command(
                    child, "--adaptive-balanced-deterministic-multi-start"),
            ))
            forged_objectives.append((code, record, artifact))
        fabricated_artifact = root / "fabricated-status.json"
        fabricated_code, fabricated = run(with_custom(
            base_command(provider, "adaptive", fabricated_artifact),
            producer_command(
                status_forging_provider(root, provider),
                "--adaptive-balanced-deterministic-multi-start"),
        ))
        invalid_result_cases: list[tuple[int, Record, Path]] = []
        for name, status, return_code in (
                ("no-feasible-with-vectors", "no_feasible_mapping", 0),
                ("candidate-with-error-exit", "candidate_found", 2)):
            artifact = root / f"{name}.json"
            child = result_forging_provider(
                root, provider, name, status, return_code)
            code, record = run(with_custom(
                base_command(provider, "adaptive", artifact),
                producer_command(
                    child, "--adaptive-balanced-deterministic-multi-start"),
            ))
            invalid_result_cases.append((code, record, artifact))

        contradictory_cases: list[tuple[int, Record, Path]] = []
        for mode in ("foreign-failure", "false-wall-limit"):
            artifact = root / f"{mode}.json"
            child = contradictory_provider(root, provider, mode)
            code, record = run(with_custom(
                base_command(provider, "adaptive", artifact),
                producer_command(
                    child, "--adaptive-balanced-deterministic-multi-start"),
            ))
            contradictory_cases.append((code, record, artifact))

        checks = [
            check(
                all(code == 0
                    and record["eligibility"] == "approval_within_budget"
                    and record["method"] in {"balanced", "adaptive"}
                    and artifact_policy(path)["multi_start_allocation"]
                    == allocation
                    for code, record, path, allocation in explicit),
                "explicit balanced and adaptive methods publish exact policy labels",
            ),
            check(
                matching_code == 0
                and matching["eligibility"] == "approval_within_budget"
                and matching["trusted_method_claim"] is False
                and matching["method_identity"] == "caller_override"
                and matching_content["comparator_observation"] == {
                    "standalone_timing_claim": False,
                    "timing_classification":
                    "requires_digest_bound_outer_result",
                }
                and artifact_policy(matching_artifact)["multi_start_allocation"]
                == "adaptive_balanced",
                "custom adaptive command remains an explicit untrusted override",
            ),
            check(
                private_code == 0
                and set(private_validation) == {
                    "schema_version", "record_type", "candidate_status",
                    "validation_status", "objective_numerator",
                    "objective_denominator",
                }
                and "/private/provider/path" not in json.dumps(private_content)
                and "provider_payload" not in private_content,
                "frozen source validation retains only checked contract fields",
            ),
            check(
                all(code != 0
                    and record["eligibility"]
                    == "ineligible_method_policy_mismatch"
                    and record["artifact"]["status"] == "not_created"
                    and not artifact.exists()
                    for code, record, artifact in mismatch_cases),
                "custom commands cannot mislabel emitted multi-start policy",
            ),
            check(
                all(code != 0
                    and record["eligibility"]
                    == "ineligible_method_limits_mismatch"
                    and record["artifact"]["status"] == "not_created"
                    and not artifact.exists()
                    for code, record, artifact in contract_mismatch_cases),
                "custom policy flags and numeric caps must match requested method",
            ),
            check(
                outer_help.returncode == 0
                and "multi|balanced|adaptive|incremental|cycle|four"
                in outer_help.stdout
                and "--algorithm-command-json" in outer_help.stdout,
                "outer comparator help exposes current methods and controls",
            ),
            check(
                all(code != 0
                    and record["eligibility"]
                    == "ineligible_method_objective_mismatch"
                    and record["artifact"]["status"] == "not_created"
                    and not artifact.exists()
                    for code, record, artifact in forged_objectives),
                "forged, missing, and boolean objective claims fail closed",
            ),
            check(
                fabricated_code != 0
                and fabricated["eligibility"]
                == "ineligible_method_record_mismatch"
                and not fabricated_artifact.exists(),
                "fabricated candidate-bearing method status fails closed",
            ),
            check(
                all(code != 0
                    and record["eligibility"]
                    == "ineligible_method_record_mismatch"
                    and record["artifact"]["status"] == "not_created"
                    and not artifact.exists()
                    for code, record, artifact in invalid_result_cases),
                "candidate vectors require an approved status and process exit pair",
            ),
            check(
                all(code != 0
                    and record["eligibility"]
                    == "ineligible_method_record_mismatch"
                    and record["artifact"]["status"] == "not_created"
                    and not artifact.exists()
                    for code, record, artifact in contradictory_cases),
                "foreign statuses and contradictory limit details fail closed",
            ),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
