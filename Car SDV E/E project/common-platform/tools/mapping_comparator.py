#!/usr/bin/env python3

# noqa: SIZE_OK - one staged publication state machine must remain auditable.

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import sys
from time import perf_counter_ns
from typing import assert_never

PROCESS_STARTED_NS = perf_counter_ns()

from mapping_comparator_cli import (
    ComparatorInputError,
    ComparatorOptions,
    parse,
    usage,
)
from mapping_comparator_modes import (
    algorithm_command,
    configured_method,
    emitted_search_policy,
    indices,
    revision_valid,
    search_policy,
    validate_command,
)
from mapping_comparator_process import (
    ComparatorProcessError,
    FileIdentity,
    Invocation,
    Record,
    Stage,
    atomic_write,
    hash_file,
    invoke,
    serialize,
    stage_path,
    timed,
)
from mapping_comparator_provenance import (
    DependencyProof,
    MANIFEST_SCOPE,
    capture_manifest,
    dependency_proof,
    project_modules,
)
from mapping_frozen_candidate import ArtifactError, create_artifact
from mapping_milp_model import JsonValue, ModelParseError, parse_model


@dataclass(frozen=True, slots=True)
class ResultContext:
    options: ComparatorOptions
    dependency_proof: DependencyProof
    stages: tuple[Stage, ...]
    algorithm: Invocation | None
    validation: Invocation | None
    eligibility: str
    artifact: Record
    identities: tuple[FileIdentity, ...]
    source_revision: JsonValue
    finished_ns: int


def _method_status(invocation: Invocation | None) -> JsonValue:
    if invocation is None or invocation.record is None:
        return None
    return invocation.record.get(
        "result_status", invocation.record.get("status"))


def _record(context: ResultContext) -> Record:
    child = None if context.algorithm is None else context.algorithm.record
    child_timing = None if child is None else child.get("timing")
    trusted_method = configured_method(context.options)
    return {
        "schema_version": 2,
        "record_type": "mapping_comparator_worker_result",
        "method": context.options.method,
        "method_identity": (
            "configured_builtin" if trusted_method else "caller_override"
        ),
        "trusted_method_claim": trusted_method,
        "eligibility": context.eligibility,
        "method_status": _method_status(context.algorithm),
        "validation_status": None if context.validation is None
            or context.validation.record is None
            else context.validation.record.get("validation_status"),
        "child_return_code": None if context.algorithm is None
            else context.algorithm.return_code,
        "child_command": None if context.algorithm is None
            else list(context.algorithm.command),
        "child": child,
        "child_timing": child_timing,
        "artifact": context.artifact,
        "provenance": {
            "source_revision": context.source_revision,
            "manifest_scope": MANIFEST_SCOPE,
            "dependency_proof_status": context.dependency_proof.status,
            "dependency_proof": context.dependency_proof.record(),
            "project_modules": list(project_modules(context.options)),
            "files": [identity.record() for identity in context.identities],
        },
        "timing": {
            "clock": "perf_counter_ns",
            "scope": "worker_after_process_entry_through_staging_and_final_manifest",
            "requested_budget_ms": context.options.budget_ms,
            "elapsed_ns": context.finished_ns - PROCESS_STARTED_NS,
            "stages": [stage.record(PROCESS_STARTED_NS)
                       for stage in context.stages],
            "hard_deadline_interrupt": False,
            "excluded_scope": {
                "operations": [
                    "worker_result_record_construction",
                    "worker_result_serialization",
                    "stdout_flush",
                    "worker_process_exit",
                ],
                "standalone_artifact_timing_claim": False,
            },
        },
    }


def _result(context: ResultContext, code: int) -> tuple[int, Record]:
    return code, _record(context)


def _method_failure_status(invocation: Invocation) -> str:
    status = _method_status(invocation)
    candidate_claims = {
        "candidate_found", "optimal_within_candidate_routes",
        "gap_qualified_feasible", "feasible_unproven",
    }
    return ("ineligible_invalid_candidate" if status in candidate_claims
            else "ineligible_method_status")


def _objective_matches(left: Record | None, right: Record | None) -> bool:
    if left is None or right is None:
        return False
    fields = ("objective_numerator", "objective_denominator")
    return all(type(left.get(field)) is int and
               type(right.get(field)) is int and
               left.get(field) == right.get(field) for field in fields) and \
        left.get("objective_denominator", 0) > 0


def _method_record_matches(options: ComparatorOptions, record: Record | None,
                           revision: JsonValue, return_code: int) -> bool:
    if record is None or record.get("source_revision") != revision:
        return False
    status = record.get("result_status", record.get("status"))
    timing = record.get("timing")
    assignments = indices(record, "assignment_node_indices")
    routes = indices(record, "route_candidate_indices")
    has_candidate = assignments is not None and routes is not None and bool(assignments)
    has_empty_vectors = assignments == () and routes == ()
    has_no_vectors = assignments is None and routes is None
    has_no_objective = (
        record.get("objective_numerator") is None
        and record.get("objective_denominator") is None
    )
    budget_matches = isinstance(timing, dict) and \
        timing.get("requested_end_to_end_budget_ms") == options.budget_ms
    match options.method:
        case "greedy":
            contract_matches = record.get("record_type") == "greedy" and \
                record.get("limits") == {
                    "maximum_path_exploration_steps": 1000000} and budget_matches
            candidate_matches = status == "candidate_found" and \
                return_code == 0
            no_candidate_matches = status in {
                "invalid_problem", "invalid_manual_candidate",
                "heuristic_no_candidate_found", "search_limit_reached",
                "exhaustive_no_feasible_mapping",
            } and return_code == 1 and has_empty_vectors and \
                has_no_objective and record.get("candidate_status") is None and \
                record.get("validation_status") is None
            return contract_matches and (candidate_matches or no_candidate_matches)
        case "scipy":
            candidate_matches = record.get("record_type") == \
                "mapping_milp_result" and has_candidate and \
                record.get("feasible_incumbent") is True and (
                    (status == "optimal_within_candidate_routes"
                     and return_code == 0) or
                    (status in {
                        "gap_qualified_feasible", "feasible_unproven", "limit"}
                     and return_code == 1)
                )
            no_candidate_matches = has_no_vectors and (
                (status == "solver_unavailable" and return_code == 77) or
                (status == "end_to_end_time_limit_reached" and return_code == 1)
                or (
                    record.get("record_type") == "mapping_milp_result"
                    and status in {
                        "limit", "infeasible", "unbounded", "unknown",
                        "inconsistent_solver_result", "invalid_candidate",
                    }
                    and return_code == 1
                    and record.get("feasible_incumbent") is False
                )
            )
            return budget_matches and (candidate_matches or no_candidate_matches)
        case "local" | "multi" | "balanced" | "adaptive" | \
                "incremental" | "cycle" | "four" | "four_incremental":
            candidate_matches = status == "candidate_found" and \
                return_code == 0 and has_candidate and \
                record.get("wall_time_limit_reached") is False
            limit_matches = status in {
                "search_limit_reached", "wall_time_limit_reached",
            } and return_code == 1 and (has_candidate or
                                        has_empty_vectors and has_no_objective) \
                and record.get("locally_optimal") is False and \
                record.get("wall_time_limit_reached") is (
                    status == "wall_time_limit_reached")
            no_candidate_matches = status in {
                "heuristic_no_feasible_candidate", "heuristic_no_route_candidate",
                "invalid_input", "unsupported_numeric_range",
            } and return_code == 1 and has_empty_vectors and has_no_objective and \
                record.get("locally_optimal") is False and \
                record.get("wall_time_limit_reached") is False
            return record.get("record_type") == "local_search" and (
                candidate_matches or limit_matches or no_candidate_matches)
        case unreachable:
            assert_never(unreachable)


def run(options: ComparatorOptions, cli_finished_ns: int) -> tuple[int, Record]:
    stages = [Stage("worker_cli_and_imports", PROCESS_STARTED_NS, cli_finished_ns)]
    producer_command = algorithm_command(options)
    commands = [options.base_command(), producer_command]
    proof = dependency_proof(options)
    identities = timed(
        stages, "provenance_manifest_capture",
        lambda: capture_manifest(options, commands, proof))
    model = timed(
        stages, "provider_model_process",
        lambda: invoke([*options.base_command(), "--emit-model"]))
    if model.return_code != 0 or model.record is None:
        raise ComparatorProcessError(detail="model generation failed")
    parse_model(json.dumps(model.record, separators=(",", ":")))
    revision = model.record.get("source_revision")
    if not revision_valid(options, revision):
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), None, None, "ineligible_provenance",
            {"status": "not_created"}, identities, revision, finished_ns), 2)
    if options.benchmark_mode:
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), None, None,
            "benchmark_proof_unavailable", {"status": "not_created"},
            identities, revision, finished_ns), 2)

    algorithm = timed(
        stages, "method_process", lambda: invoke(producer_command))
    if not _method_record_matches(
            options, algorithm.record, revision, algorithm.return_code):
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, None,
            "ineligible_method_record_mismatch", {"status": "not_created"},
            identities, revision, finished_ns), 1)
    expected_policy = emitted_search_policy(options.method)
    observed_policy = (None if algorithm.record is None else
                       algorithm.record.get("search_policy"))
    if observed_policy != expected_policy:
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, None,
            "ineligible_method_policy_mismatch", {"status": "not_created"},
            identities, revision, finished_ns), 1)
    expected_contract = search_policy(options.method, options.budget_ms)
    if expected_contract is not None and not expected_contract.provider_matches(
            algorithm.record):
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, None,
            "ineligible_method_limits_mismatch", {"status": "not_created"},
            identities, revision, finished_ns), 1)
    assignments = indices(algorithm.record, "assignment_node_indices")
    routes = indices(algorithm.record, "route_candidate_indices")
    validation = None
    if assignments is not None and routes is not None and assignments:
        validation = timed(
            stages, "cpp_validation_process",
            lambda: invoke(validate_command(options, assignments, routes)))
    else:
        now_ns = perf_counter_ns()
        stages.append(Stage("cpp_validation_process", now_ns, now_ns))
    validation_feasible = bool(
        validation is not None and validation.return_code == 0
        and validation.record is not None
        and validation.record.get("candidate_status") == "feasible"
        and validation.record.get("validation_status") == "feasible"
        and validation.record.get("source_revision") == revision)
    if (validation is not None and validation.record is not None
            and validation.record.get("source_revision") != revision):
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, validation,
            "ineligible_provenance", {"status": "not_created"},
            identities, revision, finished_ns), 1)
    if validation_feasible and not _objective_matches(
            algorithm.record, validation.record):
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, validation,
            "ineligible_method_objective_mismatch",
            {"status": "not_created"}, identities, revision, finished_ns), 1)
    feasible = validation_feasible

    budget_ns = options.budget_ms * 1_000_000
    elapsed_ns = perf_counter_ns() - PROCESS_STARTED_NS
    if elapsed_ns >= budget_ns and not feasible:
        finished_ns = perf_counter_ns()
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, validation,
            "ineligible_budget_exceeded", {"status": "not_created"},
            identities, revision, finished_ns), 1)
    if not feasible:
        finished_ns = perf_counter_ns()
        eligibility = _method_failure_status(algorithm)
        code = algorithm.return_code if algorithm.return_code != 0 else 1
        return _result(ResultContext(
            options, proof, tuple(stages), algorithm, validation, eligibility,
            {"status": "not_created"}, identities, revision, finished_ns), code)

    assert validation is not None and validation.record is not None
    assert assignments is not None and routes is not None
    artifact = timed(
        stages, "candidate_record_construction",
        lambda: create_artifact(
            model.record, validation.record, assignments, routes,
            expected_contract))
    artifact_content = artifact.record()
    artifact_content["comparator_observation"] = {
        "standalone_timing_claim": False,
        "timing_classification": "requires_digest_bound_outer_result",
    }
    content = timed(
        stages, "candidate_serialization",
        lambda: serialize(artifact_content))
    staged_path = stage_path(options.artifact)
    timed(stages, "candidate_immutable_stage_write",
           lambda: atomic_write(staged_path, content))
    digest = timed(
        stages, "candidate_file_hash", lambda: hash_file(staged_path).sha256)
    final_identities = timed(
        stages, "worker_final_provenance_recheck",
        lambda: capture_manifest(options, commands, proof))
    provenance_valid = final_identities == identities
    finished_ns = perf_counter_ns()
    elapsed_ns = finished_ns - PROCESS_STARTED_NS
    if not provenance_valid:
        eligibility = "ineligible_provenance"
    elif elapsed_ns >= budget_ns:
        eligibility = "ineligible_budget_exceeded"
    else:
        eligibility = "candidate_staged"
    artifact_record: Record = {
        "status": "staged",
        "sha256": digest,
        "path": None,
        "staged_path": str(staged_path),
    }
    code = 0 if eligibility == "candidate_staged" else 1
    return _result(ResultContext(
        options, proof, tuple(stages), algorithm, validation, eligibility,
        artifact_record, identities, revision, finished_ns), code)


def main() -> int:
    try:
        options = parse(
            sys.argv[1:], Path(__file__).with_name("mapping_milp.py"))
        code, record = run(options, perf_counter_ns())
        print(json.dumps(record, separators=(",", ":")), flush=True)
        return code
    except ComparatorInputError as error:
        if str(error) == usage():
            print(error)
            return 0
        print(f"mapping_comparator: {error}\n{usage()}", file=sys.stderr)
        return 2
    except (ArtifactError, ComparatorProcessError, ModelParseError) as error:
        print(json.dumps({
            "schema_version": 2,
            "record_type": "mapping_comparator_worker_error",
            "eligibility": "ineligible_runner_error",
            "detail": str(error),
        }, separators=(",", ":")), flush=True)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
