#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==1.26.4", "scipy==1.11.4"]
# ///

# --- How to run ---
# 1. Use the already installed optional NumPy/SciPy environment.
# 2. Run: python3 tools/mapping_milp.py --provider BUILD/mapping_solver_bridge \
#      --fixture tradeoff --objective nominal --compare-oracle
# 3. This command never installs packages or changes global settings.
# ------------------

from __future__ import annotations

from time import perf_counter_ns

PROCESS_STARTED_NS = perf_counter_ns()

import json
from pathlib import Path
import sys

from mapping_frozen_candidate import ArtifactError, create_artifact, write_artifact
from mapping_milp_cli import CliInputError, Options, parse, usage
from mapping_milp_model import JsonValue, ModelParseError, parse_model
from mapping_milp_provider import (
    ProviderError,
    ProviderRecord,
    _base_command,
    _objective_match,
    _provider_record,
    _source_revisions_match,
    _solver_objective_matches_cpp,
    _validate_command,
)
from mapping_milp_solver import (
    DecodedIncumbent,
    SolveSettings,
    SolverUnavailableError,
    build_milp,
    classify_result as _classify_result,
    solve,
)
from mapping_milp_timing import (
    PhaseTiming,
    process_timing_record,
    remaining_solver_time_limit as _remaining_solver_time_limit,
)


def _unavailable_record(options: Options, error: SolverUnavailableError,
                        phases: list[PhaseTiming],
                        process_started_ns: int,
                        source_revision: JsonValue) -> None:
    record_ready_ns = perf_counter_ns()
    print(json.dumps({
        "schema_version": 1,
        "result_status": "solver_unavailable",
        "candidate_scope": "finite_endpoint_route_candidates",
        "global_claim": False,
        "missing_module": error.module_name,
        "time_limit_seconds": options.time_limit_seconds,
        "requested_mip_relative_gap": options.relative_gap,
        "source_revision": source_revision,
        "timing": process_timing_record(
            phases, process_started_ns, record_ready_ns,
            options.maximum_end_to_end_time_seconds),
    }, separators=(",", ":")))


def _freeze_record(path: Path | None, incumbent: DecodedIncumbent | None,
                   source_valid: bool) -> ProviderRecord | None:
    if path is None:
        return None
    if incumbent is None:
        return {"status": "not_run", "reason": "no_incumbent"}
    if not source_valid:
        return {"status": "not_run", "reason": "source_candidate_rejected"}
    return {"status": "ready"}


def _end_to_end_expired(options: Options, process_started_ns: int,
                        now_ns: int) -> bool:
    return (options.maximum_end_to_end_time_seconds is not None
            and now_ns - process_started_ns >=
            options.maximum_end_to_end_time_seconds * 1_000_000_000)


def run(options: Options, process_started_ns: int | None = None) -> int:
    started_ns = perf_counter_ns() if process_started_ns is None else process_started_ns
    phases = [PhaseTiming("cli_and_startup", started_ns, perf_counter_ns())]
    model_invocation = _provider_record(
        [*_base_command(options), "--emit-model"], successful=True,
        phase_name="provider_model_process")
    phases.append(model_invocation.timing)
    model_record = model_invocation.record
    phase_started_ns = perf_counter_ns()
    model = parse_model(json.dumps(model_record, separators=(",", ":")))
    phases.append(PhaseTiming(
        "model_parse", phase_started_ns, perf_counter_ns()))
    phase_started_ns = perf_counter_ns()
    built = build_milp(model)
    phases.append(PhaseTiming(
        "model_build", phase_started_ns, perf_counter_ns()))
    solver_limit = _remaining_solver_time_limit(
        options, (perf_counter_ns() - started_ns) / 1_000_000_000)
    if options.maximum_end_to_end_time_seconds is not None and solver_limit == 0:
        record: ProviderRecord = {
            "schema_version": 1,
            "result_status": "end_to_end_time_limit_reached",
            "candidate_scope": "finite_endpoint_route_candidates",
            "global_claim": False,
            "feasible_incumbent": False,
            "time_limit_seconds": options.time_limit_seconds,
            "solver_time_limit_seconds": 0.0,
            "requested_mip_relative_gap": options.relative_gap,
            "fixture_config": model_record.get("fixture_config"),
            "source_revision": model_record.get("source_revision"),
            "cpp_candidate": None,
            "oracle": None,
            "frozen_candidate": _freeze_record(
                options.freeze_candidate, None, False),
            "timing": process_timing_record(
                phases, started_ns, perf_counter_ns(),
                options.maximum_end_to_end_time_seconds),
        }
        print(json.dumps(record, separators=(",", ":")))
        return 1
    try:
        phase_started_ns = perf_counter_ns()
        end_to_end_deadline_ns = (
            None if options.maximum_end_to_end_time_seconds is None else
            started_ns + int(
                options.maximum_end_to_end_time_seconds * 1_000_000_000)
        )
        outcome, scipy_version, numpy_version = solve(
            built, SolveSettings(
                solver_limit, options.relative_gap, end_to_end_deadline_ns))
        phases.append(PhaseTiming(
            "solver", phase_started_ns, perf_counter_ns()))
    except SolverUnavailableError as error:
        phases.append(PhaseTiming(
            "solver_import", phase_started_ns, perf_counter_ns()))
        _unavailable_record(
            options, error, phases, started_ns,
            model_record.get("source_revision"))
        return 77

    validation: ProviderRecord | None = None
    if outcome.incumbent is not None:
        validation_invocation = _provider_record(
            _validate_command(
                options,
                outcome.incumbent.assignment_node_indices,
                outcome.incumbent.route_candidate_indices,
            ),
            successful=False,
            phase_name="candidate_validation_process",
        )
        phases.append(validation_invocation.timing)
        validation = validation_invocation.record
    feasible_incumbent = bool(
        validation is not None
        and validation.get("provider_return_code") == 0
        and validation.get("candidate_status") == "feasible"
        and validation.get("validation_status") == "feasible"
        and _source_revisions_match(model_record, validation)
    )
    objective_matches = bool(
        feasible_incumbent and validation is not None
        and _solver_objective_matches_cpp(
            outcome.raw.objective, built.objective_divisor, validation)
    )
    classification = _classify_result(
        outcome, feasible_incumbent, objective_matches)

    oracle: ProviderRecord | None = None
    oracle_match: bool | None = None
    if options.compare_oracle:
        if _end_to_end_expired(options, started_ns, perf_counter_ns()):
            oracle = {"status": "not_run",
                      "reason": "end_to_end_budget_exhausted"}
        else:
            oracle_invocation = _provider_record(
                [*_base_command(options), "--oracle"], successful=False,
                phase_name="oracle_process")
            phases.append(oracle_invocation.timing)
            oracle = oracle_invocation.record
            if (feasible_incumbent
                    and oracle.get("status") == "optimal_within_candidates"):
                oracle_match = _objective_match(validation, oracle)

    frozen_candidate = _freeze_record(
        options.freeze_candidate, outcome.incumbent, feasible_incumbent)
    if (options.freeze_candidate is not None and outcome.incumbent is not None
            and feasible_incumbent and validation is not None):
        phase_started_ns = perf_counter_ns()
        artifact = create_artifact(
            model_record, validation,
            outcome.incumbent.assignment_node_indices,
            outcome.incumbent.route_candidate_indices,
        )
        write_artifact(options.freeze_candidate, artifact)
        phases.append(PhaseTiming(
            "artifact_write", phase_started_ns, perf_counter_ns()))
        frozen_candidate = {
            "status": "written",
            "candidate_sha256": artifact.hashes.candidate_sha256,
            "source_model_sha256": artifact.hashes.source_model_sha256,
        }

    record: ProviderRecord = {
        "schema_version": 1, "record_type": "mapping_milp_result",
        "result_status": classification.result_status,
        "scipy_status": outcome.raw.status,
        "scipy_reported_status": outcome.status.value,
        "scipy_message": outcome.raw.message,
        "candidate_scope": "finite_endpoint_route_candidates",
        "global_claim": False,
        "optimal_within_candidate_routes":
            classification.exact_optimality_proven,
        "exact_optimality_proven": classification.exact_optimality_proven,
        "gap_qualified_within_candidate_routes":
            classification.gap_qualified,
        "candidate_scope_infeasible":
            classification.candidate_scope_infeasible,
        "feasible_incumbent": feasible_incumbent,
        "solver_objective": outcome.raw.objective,
        "solver_objective_scale_divisor": built.objective_divisor,
        "mip_dual_bound": outcome.raw.lower_bound,
        "mip_gap": outcome.raw.gap,
        "time_limit_seconds": options.time_limit_seconds,
        "solver_time_limit_seconds": solver_limit,
        "requested_mip_relative_gap": options.relative_gap,
        "scipy_version": scipy_version,
        "numpy_version": numpy_version,
        "fixture_config": model_record.get("fixture_config"),
        "source_revision": model_record.get("source_revision"),
        "cpp_candidate": validation,
        "oracle": oracle,
        "oracle_objective_match": oracle_match,
        "frozen_candidate": frozen_candidate,
        "rounding": "integer ceil CPU microcores, payload bytes/s, and peak ppm",
    }
    if (feasible_incumbent and outcome.incumbent is not None
            and validation is not None):
        record.update({
            "incumbent_provenance": "scipy_decoded_cpp_revalidated",
            "assignment_node_indices": list(
                outcome.incumbent.assignment_node_indices),
            "route_candidate_indices": list(
                outcome.incumbent.route_candidate_indices),
            "objective_numerator": validation["objective_numerator"],
            "objective_denominator": validation["objective_denominator"],
        })
    record["timing"] = process_timing_record(
        phases, started_ns, perf_counter_ns(),
        options.maximum_end_to_end_time_seconds)
    print(json.dumps(record, separators=(",", ":")))
    return 0 if classification.exact_optimality_proven else 1


def main() -> int:
    try:
        return run(parse(sys.argv[1:]), PROCESS_STARTED_NS)
    except CliInputError as error:
        print(f"mapping_milp: {error}\n{usage()}", file=sys.stderr)
        return 2
    except ArtifactError as error:
        print(json.dumps({"schema_version": 1,
                          "result_status": "artifact_error",
                          "detail": str(error)}, separators=(",", ":")))
        return 2
    except (ProviderError, ModelParseError) as error:
        print(json.dumps({"schema_version": 1,
                          "result_status": "provider_error",
                          "detail": str(error)}, separators=(",", ":")))
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
