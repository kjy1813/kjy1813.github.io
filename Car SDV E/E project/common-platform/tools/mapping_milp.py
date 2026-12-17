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

from dataclasses import dataclass
import json
from math import isfinite
from pathlib import Path
import subprocess
import sys
from typing import TypeAlias

from mapping_milp_model import JsonValue, ModelParseError, parse_model
from mapping_milp_solver import (
    SolveSettings,
    SolverUnavailableError,
    build_milp,
    classify_result as _classify_result,
    solve,
)


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class CliInputError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class ProviderError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class Options:
    provider: Path
    fixture: str
    objective: str
    time_limit_seconds: float | None
    relative_gap: float | None
    compare_oracle: bool


def usage() -> str:
    return (
        "mapping_milp.py --provider PATH --fixture NAME "
        "--objective nominal|robust [--time-limit SECONDS] "
        "[--mip-rel-gap FRACTION] [--compare-oracle]"
    )


def _number(text: str, option: str, *, allow_zero: bool) -> float:
    try:
        value = float(text)
    except ValueError as error:
        raise CliInputError(detail=f"{option} requires a number") from error
    if not isfinite(value) or value < 0 or (not allow_zero and value == 0):
        raise CliInputError(detail=f"{option} is outside its supported range")
    return value


def parse(argv: list[str]) -> Options:
    provider: Path | None = None
    fixture: str | None = None
    objective: str | None = None
    time_limit: float | None = None
    relative_gap: float | None = None
    compare_oracle = False
    index = 0
    while index < len(argv):
        option = argv[index]
        if option == "--compare-oracle":
            compare_oracle = True
            index += 1
            continue
        if option == "--help":
            print(usage())
            raise SystemExit(0)
        if index + 1 >= len(argv):
            raise CliInputError(detail=f"{option} requires a value")
        value = argv[index + 1]
        if option == "--provider":
            provider = Path(value)
        elif option == "--fixture":
            fixture = value
        elif option == "--objective" and value in {"nominal", "robust"}:
            objective = value
        elif option == "--objective":
            raise CliInputError(detail="unknown objective")
        elif option == "--time-limit":
            time_limit = _number(value, option, allow_zero=True)
        elif option == "--mip-rel-gap":
            relative_gap = _number(value, option, allow_zero=True)
        else:
            raise CliInputError(detail=f"unknown option: {option}")
        index += 2
    if provider is None or fixture is None or objective is None:
        raise CliInputError(detail="provider, fixture, and objective are required")
    return Options(provider, fixture, objective, time_limit, relative_gap,
                   compare_oracle)


def _provider_record(command: list[str], *, successful: bool) -> ProviderRecord:
    try:
        completed = subprocess.run(command, check=False, capture_output=True,
                                   text=True)
    except OSError as error:
        raise ProviderError(detail=str(error)) from error
    try:
        decoded: JsonValue = json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        raise ProviderError(detail="provider did not return one JSON record") from error
    if not isinstance(decoded, dict):
        raise ProviderError(detail="provider record must be an object")
    if successful and completed.returncode != 0:
        raise ProviderError(detail=f"provider exited {completed.returncode}")
    decoded["provider_return_code"] = completed.returncode
    return decoded


def _base_command(options: Options) -> list[str]:
    return [str(options.provider), "--fixture", options.fixture,
            "--objective", options.objective]


def _integer_field(record: ProviderRecord, field: str) -> int | None:
    value = record.get(field)
    return value if isinstance(value, int) and not isinstance(value, bool) else None


def _solver_objective_matches_cpp(solver_objective: float | None,
                                  objective_divisor: int,
                                  record: ProviderRecord) -> bool:
    numerator = _integer_field(record, "objective_numerator")
    denominator = _integer_field(record, "objective_denominator")
    if (solver_objective is None or not isfinite(solver_objective)
            or not solver_objective.is_integer() or solver_objective < 0
            or objective_divisor <= 0 or numerator is None or numerator < 0
            or denominator is None or denominator <= 0
            or numerator % objective_divisor != 0):
        return False
    return int(solver_objective) == numerator // objective_divisor


def _objective_match(left: ProviderRecord,
                     right: ProviderRecord) -> bool | None:
    left_numerator = _integer_field(left, "objective_numerator")
    left_denominator = _integer_field(left, "objective_denominator")
    right_numerator = _integer_field(right, "objective_numerator")
    right_denominator = _integer_field(right, "objective_denominator")
    if (left_numerator is None or left_denominator is None
            or right_numerator is None or right_denominator is None):
        return None
    return left_numerator * right_denominator == right_numerator * left_denominator


def _validate_command(options: Options, assignments: tuple[int, ...],
                      routes: tuple[int, ...]) -> list[str]:
    command = [*_base_command(options), "--validate-candidate"]
    for node in assignments:
        command.extend(("--assignment-node", str(node)))
    for route in routes:
        command.extend(("--route-candidate", str(route)))
    return command


def _unavailable_record(options: Options, error: SolverUnavailableError) -> None:
    print(json.dumps({
        "schema_version": 1,
        "result_status": "solver_unavailable",
        "candidate_scope": "finite_endpoint_route_candidates",
        "global_claim": False,
        "missing_module": error.module_name,
        "time_limit_seconds": options.time_limit_seconds,
        "requested_mip_relative_gap": options.relative_gap,
    }, separators=(",", ":")))


def run(options: Options) -> int:
    model_record = _provider_record([*_base_command(options), "--emit-model"],
                                    successful=True)
    model = parse_model(json.dumps(model_record, separators=(",", ":")))
    built = build_milp(model)
    try:
        outcome, scipy_version, numpy_version = solve(
            built, SolveSettings(options.time_limit_seconds,
                                 options.relative_gap))
    except SolverUnavailableError as error:
        _unavailable_record(options, error)
        return 77

    validation: ProviderRecord | None = None
    if outcome.incumbent is not None:
        validation = _provider_record(
            _validate_command(
                options,
                outcome.incumbent.assignment_node_indices,
                outcome.incumbent.route_candidate_indices,
            ),
            successful=False,
        )
    feasible_incumbent = bool(
        validation is not None
        and validation.get("provider_return_code") == 0
        and validation.get("candidate_status") == "feasible"
        and validation.get("validation_status") == "feasible"
    )
    objective_matches = bool(
        validation is not None
        and _solver_objective_matches_cpp(
            outcome.raw.objective, built.objective_divisor, validation)
    )
    classification = _classify_result(
        outcome, feasible_incumbent, objective_matches)

    oracle: ProviderRecord | None = None
    oracle_match: bool | None = None
    if options.compare_oracle:
        oracle = _provider_record([*_base_command(options), "--oracle"],
                                  successful=False)
        if feasible_incumbent and oracle.get("status") == "optimal_within_candidates":
            oracle_match = _objective_match(validation, oracle)

    record: ProviderRecord = {
        "schema_version": 1,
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
        "requested_mip_relative_gap": options.relative_gap,
        "scipy_version": scipy_version,
        "numpy_version": numpy_version,
        "cpp_candidate": validation,
        "oracle": oracle,
        "oracle_objective_match": oracle_match,
        "rounding": "integer ceil CPU microcores, payload bytes/s, and peak ppm",
    }
    print(json.dumps(record, separators=(",", ":")))
    return 0 if classification.exact_optimality_proven else 1


def main() -> int:
    try:
        return run(parse(sys.argv[1:]))
    except CliInputError as error:
        print(f"mapping_milp: {error}\n{usage()}", file=sys.stderr)
        return 2
    except (ProviderError, ModelParseError) as error:
        print(json.dumps({"schema_version": 1,
                          "result_status": "provider_error",
                          "detail": str(error)}, separators=(",", ":")))
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
