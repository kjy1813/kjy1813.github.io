#!/usr/bin/env python3

# --- How to run ---
# python3 tools/mapping_local_search.py --provider BUILD/mapping_solver_bridge \
#   --fixture sized --objective robust --functions 8 --partition train \
#   --seed 101 --scenario-weight 1 --cpu-weight 10 --traffic-weight 1 \
#   --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000 \
#   --max-candidate-evaluations 1000000 \
#   --max-local-search-iterations 1000 --max-wall-time-ms 30000 \
#   --freeze-candidate frozen.json
# ------------------

from __future__ import annotations

from dataclasses import dataclass
import json
import subprocess
import sys
from typing import TypeAlias

from mapping_frozen_candidate import (
    ArtifactError,
    create_artifact,
    write_artifact,
)
from mapping_local_search_cli import (
    ADAPTIVE_BALANCED_DETERMINISTIC_MULTI_START,
    BALANCED_DETERMINISTIC_MULTI_START,
    DETERMINISTIC_MULTI_START,
    INCREMENTAL_OBJECTIVE,
    LocalOptions,
    parse,
)
from mapping_milp_cli import CliInputError
from mapping_milp_model import JsonValue, ModelParseError, parse_model


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class ProviderError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


def _provider_record(command: list[str]) -> ProviderRecord:
    try:
        completed = subprocess.run(
            command, check=False, capture_output=True, text=True)
    except OSError as error:
        raise ProviderError(detail=str(error)) from error
    try:
        decoded: JsonValue = json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        raise ProviderError(
            detail="provider did not return one JSON record") from error
    if not isinstance(decoded, dict):
        raise ProviderError(detail="provider record must be an object")
    decoded["provider_return_code"] = completed.returncode
    return decoded


def _base_command(options: LocalOptions) -> list[str]:
    base = options.base
    return [str(base.provider), "--fixture", base.fixture,
            "--objective", base.objective, *base.fixture_arguments]


def _indices(record: ProviderRecord, field: str) -> tuple[int, ...]:
    value = record.get(field)
    if not isinstance(value, list):
        raise ProviderError(detail=f"{field} must be an array")
    indices: list[int] = []
    for item in value:
        if isinstance(item, bool) or not isinstance(item, int) or item < 0:
            raise ProviderError(detail=f"{field} must contain indices")
        indices.append(item)
    return tuple(indices)


def _validate_command(options: LocalOptions, assignments: tuple[int, ...],
                      routes: tuple[int, ...]) -> list[str]:
    command = [*_base_command(options), "--validate-candidate"]
    for node in assignments:
        command.extend(("--assignment-node", str(node)))
    for route in routes:
        command.extend(("--route-candidate", str(route)))
    return command


def _objective_match(left: ProviderRecord, right: ProviderRecord) -> bool:
    fields = ("objective_numerator", "objective_denominator")
    return all(type(left.get(field)) is int and type(right.get(field)) is int
               for field in fields) and left.get("objective_denominator", 0) > 0 \
        and right.get("objective_denominator", 0) > 0 and all(
            left.get(field) == right.get(field) for field in fields)


def run(options: LocalOptions) -> int:
    model_record = _provider_record([*_base_command(options), "--emit-model"])
    if model_record["provider_return_code"] != 0:
        raise ProviderError(detail="provider rejected model emission")
    parse_model(json.dumps(model_record, separators=(",", ":")))
    search_command = [
        *_base_command(options), "--local-search",
        "--max-candidate-evaluations",
        str(options.maximum_candidate_evaluations),
        "--max-local-search-iterations",
        str(options.maximum_local_search_iterations),
        "--max-wall-time-ms", str(options.maximum_wall_time_ms),
        "--max-three-function-move-combinations",
        str(options.maximum_three_function_move_combinations),
        "--max-four-function-move-combinations",
        str(options.maximum_four_function_move_combinations),
    ]
    if options.incremental_objective_enabled:
        search_command.append(INCREMENTAL_OBJECTIVE)
    if options.deterministic_multi_start:
        search_command.append(DETERMINISTIC_MULTI_START)
    if options.balanced_deterministic_multi_start:
        search_command.append(BALANCED_DETERMINISTIC_MULTI_START)
    if options.adaptive_balanced_deterministic_multi_start:
        search_command.append(ADAPTIVE_BALANCED_DETERMINISTIC_MULTI_START)
    if options.base.maximum_end_to_end_time_seconds is not None:
        search_command.extend((
            "--max-end-to-end-time-ms",
            str(round(options.base.maximum_end_to_end_time_seconds * 1_000)),
        ))
    search = _provider_record(search_command)
    revision = model_record.get("source_revision")
    if not isinstance(revision, str) or not revision or \
            search.get("source_revision") != revision:
        raise ProviderError(detail="provider search revision mismatch")
    if not options.search_policy().provider_matches(search):
        raise ProviderError(detail="provider emitted mismatched search contract")
    assignments = _indices(search, "assignment_node_indices")
    routes = _indices(search, "route_candidate_indices")
    if search.get("record_type") != "local_search":
        raise ProviderError(detail="provider emitted invalid local-search record")
    search_status = search.get("status")
    search_return_code = search.get("provider_return_code")
    candidate_result = (
        search_status == "candidate_found" and search_return_code == 0
    ) or (
        search_status in {"search_limit_reached", "wall_time_limit_reached"}
        and search_return_code == 1
    )
    no_candidate_result = (
        search_status in {
            "search_limit_reached", "wall_time_limit_reached",
            "heuristic_no_feasible_candidate", "heuristic_no_route_candidate",
            "invalid_input", "unsupported_numeric_range",
        }
        and search_return_code == 1
    )
    if assignments and not candidate_result:
        raise ProviderError(detail="provider emitted invalid candidate result")
    if not assignments and not no_candidate_result:
        raise ProviderError(detail="provider emitted invalid no-candidate result")
    if search_status in {"search_limit_reached", "wall_time_limit_reached"} \
            and (search.get("locally_optimal") is not False
                 or search.get("wall_time_limit_reached") is not (
                     search_status == "wall_time_limit_reached")):
        raise ProviderError(detail="provider emitted contradictory limit telemetry")
    validation: ProviderRecord | None = None
    feasible = False
    artifact_record: ProviderRecord = {"status": "not_run", "reason": "no_incumbent"}
    if assignments:
        validation = _provider_record(
            _validate_command(options, assignments, routes))
        if validation.get("source_revision") != revision:
            raise ProviderError(detail="provider validation revision mismatch")
        if not _objective_match(search, validation):
            raise ProviderError(detail="provider objective fraction mismatch")
        feasible = (
            validation.get("provider_return_code") == 0
            and validation.get("candidate_status") == "feasible"
            and validation.get("validation_status") == "feasible"
        )
        if not feasible:
            artifact_record = {
                "status": "not_run", "reason": "source_candidate_rejected"}
    oracle: ProviderRecord | None = None
    oracle_match: bool | None = None
    if options.base.compare_oracle:
        oracle = _provider_record([*_base_command(options), "--oracle"])
        if oracle.get("source_revision") != revision:
            raise ProviderError(detail="provider oracle revision mismatch")
        if validation is not None:
            oracle_match = _objective_match(validation, oracle)
    if feasible and validation is not None:
        artifact = create_artifact(
            model_record, validation, assignments, routes,
            options.search_policy())
        write_artifact(options.base.freeze_candidate, artifact)
        artifact_record = {
            "status": "written",
            "candidate_sha256": artifact.hashes.candidate_sha256,
            "source_model_sha256": artifact.hashes.source_model_sha256,
        }
    candidate: ProviderRecord | None = None
    if assignments:
        candidate = {
            "assignment_node_indices": list(assignments),
            "route_candidate_indices": list(routes),
        }
    print(json.dumps({
        "schema_version": 1,
        "record_type": "local_search_freeze",
        "result_status": search.get("status"),
        "candidate_scope": "finite_endpoint_route_candidates",
        "global_claim": False,
        "source_revision": model_record.get("source_revision"),
        "source_candidate_status": None if validation is None else
            validation.get("candidate_status"),
        "candidate": candidate,
        "local_search": search,
        "source_validation": validation,
        "oracle": oracle,
        "oracle_objective_match": oracle_match,
        "search_policy_controls": options.search_policy().record(),
        "frozen_candidate": artifact_record,
    }, separators=(",", ":")))
    return 0 if search.get("status") == "candidate_found" else 1


def main() -> int:
    try:
        return run(parse(sys.argv[1:]))
    except CliInputError as error:
        print(f"mapping_local_search: {error}", file=sys.stderr)
        return 2
    except ArtifactError as error:
        print(json.dumps({"schema_version": 1,
                          "result_status": "adapter_error",
                          **error.record()}, separators=(",", ":")))
        return 2
    except (ProviderError, ModelParseError) as error:
        print(json.dumps({"schema_version": 1,
                          "result_status": "adapter_error",
                          "detail": str(error)}, separators=(",", ":")))
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
