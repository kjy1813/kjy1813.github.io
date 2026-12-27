#!/usr/bin/env python3

# noqa: SIZE_OK - one end-to-end artifact lifecycle remains a single narrative.

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import TypeAlias


TOOLS = Path(__file__).parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

from mapping_frozen_candidate import (  # noqa: E402
    canonical_sha256,
    load_artifact,
    write_artifact,
)
LOCAL_SEARCH = TOOLS / "mapping_local_search.py"
HOLDOUT = TOOLS / "mapping_holdout.py"
SOURCE_SEED = 910_000_001
HOLDOUT_SEED = 910_000_007
JsonValue: TypeAlias = (
    None | bool | int | float | str | list["JsonValue"] | dict[str, "JsonValue"]
)
Record: TypeAlias = dict[str, JsonValue]


def command(provider: Path, artifact: Path) -> list[str]:
    return [
        sys.executable, str(LOCAL_SEARCH), "--provider", str(provider),
        "--fixture", "diversified", "--objective", "nominal",
        "--functions", "4", "--ecus", "3", "--options-per-function", "2",
        "--scenario-count", "2", "--max-fan-out", "1",
        "--colocate-pairs", "0", "--separate-node-pairs", "0",
        "--separate-domain-pairs", "0",
        "--node-cpu-capacity-microcores", "1000000",
        "--node-memory-capacity-bytes", "256",
        "--link-capacity-bytes-per-second", "1000000",
        "--partition", "train", "--seed", str(SOURCE_SEED),
        "--scenario-weight", "1", "--cpu-weight", "10",
        "--traffic-weight", "1", "--cpu-scale-ppm", "1000000",
        "--traffic-scale-bytes-per-second", "1000000",
        "--adaptive-balanced-deterministic-multi-start",
        "--incremental-objective",
        "--max-three-function-move-combinations", "8",
        "--max-four-function-move-combinations", "2",
        "--max-candidate-evaluations", "1000",
        "--max-local-search-iterations", "100",
        "--max-wall-time-ms", "30000",
        "--freeze-candidate", str(artifact),
    ]


def run(arguments: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        arguments, check=False, capture_output=True, text=True)


def record(text: str) -> Record:
    decoded: JsonValue = json.loads(text)
    assert isinstance(decoded, dict)
    return decoded


def wrapper(root: Path, provider: Path, log: Path) -> Path:
    path = root / "provider-wrapper.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import subprocess\n"
        "import sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"log = {str(log)!r}\n"
        "with open(log, 'a', encoding='utf-8') as output:\n"
        "    output.write(' '.join(sys.argv[1:]) + '\\n')\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], check=False)\n"
        "raise SystemExit(completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


def lying_wrapper(root: Path, provider: Path, mode: str = "limit") -> Path:
    path = root / f"lying-provider-{mode}.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import subprocess\n"
        "import sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"mode = {mode!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--local-search' in sys.argv and mode == 'limit':\n"
        "    record['limits']['maximum_candidate_evaluations'] += 1\n"
        "if '--local-search' in sys.argv and mode == 'boolean':\n"
        "    record['objective_numerator'] = True\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


def check(condition: bool, description: str) -> int:
    if condition:
        print(f"PASS: {description}")
        return 0
    print(f"FAIL: {description}", file=sys.stderr)
    return 1


def main() -> int:
    if len(sys.argv) != 2:
        print("test_mapping_adaptive_freeze.py PROVIDER", file=sys.stderr)
        return 2
    provider = Path(sys.argv[1])
    with TemporaryDirectory(prefix="mapping-adaptive-freeze-") as directory:
        root = Path(directory)
        artifact = root / "adaptive.json"
        produced = run(command(provider, artifact))
        produced_record = record(produced.stdout)
        frozen = record(artifact.read_text())

        lied_artifact = root / "lied.json"
        lied = run(command(lying_wrapper(root, provider), lied_artifact))
        boolean_artifact = root / "boolean.json"
        boolean_lied = run(command(
            lying_wrapper(root, provider, "boolean"), boolean_artifact))

        tampered = dict(frozen)
        tampered_policy = dict(tampered["search_policy_controls"])
        tampered_policy["multi_start_allocation"] = "balanced"
        tampered["search_policy_controls"] = tampered_policy
        tampered_path = root / "tampered.json"
        tampered_path.write_text(json.dumps(tampered))
        tampered_replay = run([
            sys.executable, str(HOLDOUT), "--provider",
            str(root / "provider-must-not-run"), "--artifact",
            str(tampered_path), "--holdout-seed", str(HOLDOUT_SEED),
        ])

        recomputed = dict(tampered)
        recomputed["search_contract_integrity"] = {
            "sha256": canonical_sha256(recomputed["search_policy_controls"]),
        }
        recomputed_path = root / "recomputed.json"
        recomputed_path.write_text(json.dumps(recomputed))
        recomputed_artifact = load_artifact(recomputed_path)

        missing_revision = dict(frozen)
        missing_revision.pop("source_revision")
        missing_revision_path = root / "missing-revision.json"
        missing_revision_path.write_text(json.dumps(missing_revision))
        missing_revision_result = run([
            sys.executable, str(HOLDOUT), "--provider", str(provider),
            "--artifact", str(missing_revision_path), "--holdout-seed",
            str(HOLDOUT_SEED),
        ])

        changed_revision = dict(frozen)
        changed_revision["source_revision"] = "different-revision"
        changed_revision_path = root / "changed-revision.json"
        changed_revision_path.write_text(json.dumps(changed_revision))
        changed_revision_result = run([
            sys.executable, str(HOLDOUT), "--provider", str(provider),
            "--artifact", str(changed_revision_path), "--holdout-seed",
            str(HOLDOUT_SEED),
        ])

        legacy = dict(frozen)
        legacy["schema_version"] = 1
        legacy.pop("search_contract_integrity", None)
        legacy_policy = dict(legacy["search_policy_controls"])
        legacy_policy.pop("maximum_four_function_move_combinations", None)
        for key in (
                "maximum_candidate_evaluations",
                "maximum_local_search_iterations", "maximum_wall_time_ms",
                "maximum_end_to_end_time_ms"):
            legacy_policy.pop(key, None)
        legacy["search_policy_controls"] = legacy_policy
        legacy_path = root / "legacy.json"
        legacy_path.write_text(json.dumps(legacy))
        legacy_roundtrip_path = root / "legacy-roundtrip.json"
        write_artifact(legacy_roundtrip_path, load_artifact(legacy_path))
        legacy_roundtrip = load_artifact(legacy_roundtrip_path)
        legacy_roundtrip_record = record(legacy_roundtrip_path.read_text())

        legacy_v3 = dict(frozen)
        legacy_v3["schema_version"] = 3
        legacy_v3_policy = dict(legacy_v3["search_policy_controls"])
        legacy_v3_policy.pop("maximum_four_function_move_combinations")
        legacy_v3["search_policy_controls"] = legacy_v3_policy
        legacy_v3["search_contract_integrity"] = {
            "sha256": canonical_sha256(legacy_v3_policy),
        }
        legacy_v3_path = root / "legacy-v3.json"
        legacy_v3_path.write_text(json.dumps(legacy_v3))
        legacy_v3_artifact = load_artifact(legacy_v3_path)

        missing_four = dict(frozen)
        missing_four_policy = dict(missing_four["search_policy_controls"])
        missing_four_policy.pop("maximum_four_function_move_combinations")
        missing_four["search_policy_controls"] = missing_four_policy
        missing_four["search_contract_integrity"] = {
            "sha256": canonical_sha256(missing_four_policy),
        }
        missing_four_path = root / "missing-four.json"
        missing_four_path.write_text(json.dumps(missing_four))
        missing_four_result = run([
            sys.executable, str(HOLDOUT), "--provider",
            str(root / "provider-must-not-run"), "--artifact",
            str(missing_four_path), "--holdout-seed", str(HOLDOUT_SEED),
        ])

        duplicate = run([
            *command(provider, root / "duplicate.json"),
            "--adaptive-balanced-deterministic-multi-start",
        ])
        conflict = run([
            *command(provider, root / "conflict.json"),
            "--balanced-deterministic-multi-start",
        ])

        invocation_log = root / "provider.log"
        replayed = run([
            sys.executable, str(HOLDOUT), "--provider",
            str(wrapper(root, provider, invocation_log)),
            "--artifact", str(artifact), "--holdout-seed", str(HOLDOUT_SEED),
        ])
        replay = record(replayed.stdout)
        invocations = invocation_log.read_text().splitlines()
        expected_policy = {
            "incremental_objective_enabled": True,
            "maximum_candidate_evaluations": 1000,
            "maximum_end_to_end_time_ms": None,
            "maximum_four_function_move_combinations": 2,
            "maximum_local_search_iterations": 100,
            "maximum_three_function_move_combinations": 8,
            "maximum_wall_time_ms": 30000,
            "multi_start_allocation": "adaptive_balanced",
        }
        legacy_replay = run([
            sys.executable, str(HOLDOUT), "--provider", str(provider),
            "--artifact", str(legacy_path), "--holdout-seed",
            str(HOLDOUT_SEED),
        ])
        legacy_record = record(legacy_replay.stdout)
        checks = [
            check(
                produced.returncode in (0, 1)
                and produced_record["local_search"]["search_policy"]
                == "deterministic_two_start_adaptive_balanced"
                and produced_record["search_policy_controls"] == expected_policy
                and frozen["search_policy_controls"] == expected_policy,
                "adaptive diversified fixture freezes canonical policy",
            ),
            check(
                duplicate.returncode == 2 and "duplicate option" in duplicate.stderr
                and conflict.returncode == 2 and "cannot combine" in conflict.stderr,
                "adaptive parser rejects duplicate and conflicting modes",
            ),
            check(
                lied.returncode == 2 and not lied_artifact.exists()
                and record(lied.stdout)["result_status"] == "adapter_error",
                "standalone freeze rejects provider-emitted limit lies",
            ),
            check(
                boolean_lied.returncode == 2 and not boolean_artifact.exists(),
                "standalone freeze rejects boolean objective claims",
            ),
            check(
                tampered_replay.returncode == 2
                and record(tampered_replay.stdout)["result_status"]
                == "artifact_error",
                "valid allocation tamper fails before provider execution",
            ),
            check(
                recomputed_artifact.search_contract_integrity
                == "self_consistent_unverified"
                and recomputed_artifact.search_policy is not None
                and recomputed_artifact.search_policy.multi_start_allocation
                == "balanced",
                "recomputed self-hash proves consistency but not authenticity",
            ),
            check(
                missing_revision_result.returncode == 2
                and changed_revision_result.returncode == 2,
                "schema v2 rejects missing or provider-mismatched revision",
            ),
            check(
                legacy_replay.returncode == 0
                and legacy_record.get("source_search_contract_integrity")
                == "legacy_unverifiable",
                "legacy artifact remains readable without integrity claim",
            ),
            check(
                legacy_roundtrip.search_contract_integrity
                == "legacy_unverifiable"
                and legacy_roundtrip_record["schema_version"] == 1
                and "search_contract_integrity" not in legacy_roundtrip_record,
                "legacy load and reserialize preserves unverifiable schema",
            ),
            check(
                legacy_v3_artifact.search_policy is not None
                and legacy_v3_artifact.search_policy
                    .maximum_four_function_move_combinations == 0,
                "pre-four schema interprets the missing four-function cap as zero",
            ),
            check(
                missing_four_result.returncode == 2,
                "current schema requires an explicit bound for the four-function neighborhood",
            ),
            check(
                replayed.returncode == 0
                and replay["result_status"] == "evaluated"
                and replay["source_search_policy_controls"] == expected_policy
                and replay["source_search_contract_integrity"]
                == "self_consistent_unverified"
                and len(invocations) == 4
                and all("--emit-model" in value
                        or "--validate-candidate" in value
                        for value in invocations)
                and all("--local-search" not in value and "--oracle" not in value
                        and "--greedy" not in value for value in invocations),
                "adaptive artifact replays test-only without optimization",
            ),
        ]
    return 1 if any(checks) else 0


if __name__ == "__main__":
    raise SystemExit(main())
