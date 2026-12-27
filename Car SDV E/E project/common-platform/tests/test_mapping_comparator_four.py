#!/usr/bin/env python3

from __future__ import annotations

from pathlib import Path
import sys
from tempfile import TemporaryDirectory

TOOLS = Path(__file__).parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from mapping_comparator_contract import (
    ComparisonContractError,
    FOUR_COMPARABILITY,
    LEGACY_COMPARABILITY,
    build_comparison_contract,
    validated_comparison_contract,
)
from mapping_comparator_test_support import Record, base_command, check, run
from test_mapping_comparator_policies import (
    artifact_policy,
    producer_command,
    with_custom,
)


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_comparator_four.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory(prefix="mapping-comparator-four-") as directory:
        root = Path(directory)
        artifact = root / "four.json"
        code, record = run(base_command(provider, "four", artifact))
        policy = artifact_policy(artifact) if artifact.exists() else {}

        incremental_artifact = root / "four-incremental.json"
        incremental_code, incremental_record = run(
            base_command(provider, "four_incremental", incremental_artifact))
        incremental_policy = artifact_policy(incremental_artifact) \
            if incremental_artifact.exists() else {}

        mismatch_results: list[tuple[int, Record, Path]] = []
        incremental_command = producer_command(
            provider, "--incremental-objective")
        incremental_command.extend(
            ("--max-four-function-move-combinations", "10000"))
        cap_command = producer_command(provider, "--incremental-objective")
        cap_command.remove("--incremental-objective")
        cap_command.extend(("--max-four-function-move-combinations", "7"))
        for name, command in (
                ("incremental", incremental_command),
                ("cap", cap_command)):
            mismatch_artifact = root / f"four-{name}-mismatch.json"
            mismatch_code, mismatch_record = run(with_custom(
                base_command(provider, "four", mismatch_artifact), command))
            mismatch_results.append(
                (mismatch_code, mismatch_record, mismatch_artifact))

        full_command = producer_command(provider, "--incremental-objective")
        full_command.remove("--incremental-objective")
        full_command.extend(
            ("--max-four-function-move-combinations", "10000"))
        incremental_mismatch_artifact = root / "four-incremental-full.json"
        incremental_mismatch_code, incremental_mismatch_record = run(
            with_custom(base_command(
                provider, "four_incremental", incremental_mismatch_artifact),
                full_command))

        legacy_cycle = build_comparison_contract(
            "cycle", "sized", "nominal", (), 5_000)
        legacy_cycle["candidate_evaluation_budget_comparability"] = \
            LEGACY_COMPARABILITY
        legacy_four = build_comparison_contract(
            "four", "sized", "nominal", (), 5_000)
        legacy_four["candidate_evaluation_budget_comparability"] = \
            LEGACY_COMPARABILITY
        legacy_four_incremental = build_comparison_contract(
            "four_incremental", "sized", "nominal", (), 5_000)
        legacy_four_incremental[
            "candidate_evaluation_budget_comparability"] = LEGACY_COMPARABILITY
        prior_four = build_comparison_contract(
            "four", "sized", "nominal", (), 5_000)
        prior_four["candidate_evaluation_budget_comparability"] = \
            FOUR_COMPARABILITY
        prior_four_incremental = build_comparison_contract(
            "four_incremental", "sized", "nominal", (), 5_000)
        prior_four_incremental[
            "candidate_evaluation_budget_comparability"] = FOUR_COMPARABILITY
        cycle_legacy_valid = True
        four_legacy_rejected = False
        four_incremental_legacy_rejected = False
        prior_four_valid = True
        prior_four_incremental_rejected = False
        try:
            validated_comparison_contract(legacy_cycle, 5_000, "cycle")
        except ComparisonContractError:
            cycle_legacy_valid = False
        try:
            validated_comparison_contract(legacy_four, 5_000, "four")
        except ComparisonContractError:
            four_legacy_rejected = True
        try:
            validated_comparison_contract(
                legacy_four_incremental, 5_000, "four_incremental")
        except ComparisonContractError:
            four_incremental_legacy_rejected = True
        try:
            validated_comparison_contract(prior_four, 5_000, "four")
        except ComparisonContractError:
            prior_four_valid = False
        try:
            validated_comparison_contract(
                prior_four_incremental, 5_000, "four_incremental")
        except ComparisonContractError:
            prior_four_incremental_rejected = True

        checks = [
            check(code == 0
                  and record["eligibility"] == "approval_within_budget"
                  and record["method"] == "four"
                  and policy.get("incremental_objective_enabled") is False
                  and policy.get(
                      "maximum_three_function_move_combinations") == 0
                  and policy.get(
                      "maximum_four_function_move_combinations") == 10_000,
                  "four is a distinct bounded exact-four comparator method"),
            check(all(code != 0
                      and record["eligibility"]
                      == "ineligible_method_limits_mismatch"
                      and not path.exists()
                      for code, record, path in mismatch_results),
                  "four rejects incremental evaluation and exact-four cap mismatches"),
            check(incremental_code == 0
                  and incremental_record["eligibility"]
                  == "approval_within_budget"
                  and incremental_record["method"] == "four_incremental"
                  and incremental_policy.get(
                      "incremental_objective_enabled") is True
                  and incremental_policy.get(
                      "maximum_three_function_move_combinations") == 0
                  and incremental_policy.get(
                      "maximum_four_function_move_combinations") == 10_000,
                  "four_incremental is a distinct equal-budget ablation"),
            check(incremental_mismatch_code != 0
                  and incremental_mismatch_record["eligibility"]
                  == "ineligible_method_limits_mismatch"
                  and not incremental_mismatch_artifact.exists(),
                  "four_incremental rejects a full-objective override"),
            check(cycle_legacy_valid and four_legacy_rejected
                  and four_incremental_legacy_rejected
                  and prior_four_valid and prior_four_incremental_rejected,
                  "persisted comparability matrices admit only historical methods"),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
