from __future__ import annotations

from dataclasses import dataclass
import json
from math import isfinite
import subprocess
from time import perf_counter_ns
from typing import TypeAlias

from mapping_milp_cli import Options
from mapping_milp_model import JsonValue
from mapping_milp_timing import PhaseTiming


ProviderRecord: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class ProviderError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class ProviderInvocation:
    record: ProviderRecord
    timing: PhaseTiming


def _provider_record(command: list[str], *, successful: bool,
                     phase_name: str) -> ProviderInvocation:
    started_ns = perf_counter_ns()
    try:
        completed = subprocess.run(
            command, check=False, capture_output=True, text=True)
    except OSError as error:
        raise ProviderError(detail=str(error)) from error
    finished_ns = perf_counter_ns()
    try:
        decoded: JsonValue = json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        raise ProviderError(
            detail="provider did not return one JSON record") from error
    if not isinstance(decoded, dict):
        raise ProviderError(detail="provider record must be an object")
    if successful and completed.returncode != 0:
        raise ProviderError(detail=f"provider exited {completed.returncode}")
    decoded["provider_return_code"] = completed.returncode
    return ProviderInvocation(
        decoded, PhaseTiming(phase_name, started_ns, finished_ns))


def _base_command(options: Options) -> list[str]:
    return [str(options.provider), "--fixture", options.fixture,
            "--objective", options.objective, *options.fixture_arguments]


def _integer_field(record: ProviderRecord, field: str) -> int | None:
    value = record.get(field)
    return value if isinstance(value, int) and not isinstance(value, bool) else None


def _source_revisions_match(model_record: ProviderRecord,
                            validation: ProviderRecord) -> bool:
    model_revision = model_record.get("source_revision")
    return (isinstance(model_revision, str) and bool(model_revision.strip())
            and validation.get("source_revision") == model_revision)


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
