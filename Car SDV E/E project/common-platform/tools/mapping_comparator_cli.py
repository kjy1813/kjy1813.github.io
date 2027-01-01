from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import sys
from typing import Literal, TypeAlias

from mapping_milp_model import JsonValue


ValueOptions: TypeAlias = dict[str, str]
Method: TypeAlias = Literal[
    "greedy", "local", "multi", "balanced", "adaptive", "incremental",
    "cycle", "four", "four_incremental", "scipy"]
METHOD_BY_NAME: dict[str, Method] = {
    "greedy": "greedy",
    "local": "local",
    "multi": "multi",
    "balanced": "balanced",
    "adaptive": "adaptive",
    "incremental": "incremental",
    "cycle": "cycle",
    "four": "four",
    "four_incremental": "four_incremental",
    "scipy": "scipy",
}


@dataclass(frozen=True, slots=True)
class ComparatorInputError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


@dataclass(frozen=True, slots=True)
class ComparatorOptions:
    provider: Path
    method: Method
    budget_ms: int
    artifact: Path
    fixture: str
    objective: str
    fixture_arguments: tuple[str, ...]
    benchmark_mode: bool
    expected_revision: str | None
    python_executable: Path
    scipy_runner: Path
    algorithm_command: tuple[str, ...] | None

    def base_command(self) -> list[str]:
        return [str(self.provider), "--fixture", self.fixture,
                "--objective", self.objective, *self.fixture_arguments]


def usage() -> str:
    return (
        "mapping_comparator_supervisor.py --provider PATH --method "
        "greedy|local|multi|balanced|adaptive|incremental|cycle|four|"
        "four_incremental|scipy "
        "--budget-ms N "
        "--artifact PATH --fixture NAME --objective nominal|robust "
        "[--fixture-arguments-json JSON_ARRAY] [--benchmark-mode] "
        "[--expected-revision FULL_SHA] [--python-executable PATH] "
        "[--scipy-runner PATH] [--algorithm-command-json JSON_ARRAY]"
    )


def _json_arguments(raw: str, option: str) -> tuple[str, ...]:
    try:
        decoded: JsonValue = json.loads(raw)
    except json.JSONDecodeError as error:
        raise ComparatorInputError(
            detail=f"{option} must be a JSON string array") from error
    if not isinstance(decoded, list) or not decoded or not all(
            isinstance(item, str) and item for item in decoded):
        raise ComparatorInputError(
            detail=f"{option} must be a nonempty JSON string array")
    return tuple(decoded)


def _take_values(arguments: list[str]) -> tuple[ValueOptions, bool]:
    value_names = {
        "--provider", "--method", "--budget-ms", "--artifact", "--fixture",
        "--objective", "--fixture-arguments-json", "--expected-revision",
        "--python-executable", "--scipy-runner", "--algorithm-command-json",
    }
    values: ValueOptions = {}
    benchmark_mode = False
    index = 0
    while index < len(arguments):
        option = arguments[index]
        if option == "--benchmark-mode":
            if benchmark_mode:
                raise ComparatorInputError(detail="duplicate --benchmark-mode")
            benchmark_mode = True
            index += 1
            continue
        if option not in value_names:
            raise ComparatorInputError(detail=f"unknown option: {option}")
        if option in values:
            raise ComparatorInputError(detail=f"duplicate option: {option}")
        if index + 1 >= len(arguments):
            raise ComparatorInputError(detail=f"missing value for {option}")
        values[option] = arguments[index + 1]
        index += 2
    return values, benchmark_mode


def _required(values: ValueOptions, option: str) -> str:
    value = values.get(option)
    if value is None or not value:
        raise ComparatorInputError(detail=f"{option} is required")
    return value


def _method(raw: str) -> Method:
    method = METHOD_BY_NAME.get(raw)
    if method is None:
        raise ComparatorInputError(detail="unknown comparator method")
    return method


def parse(arguments: list[str], default_scipy_runner: Path) -> ComparatorOptions:
    if arguments == ["--help"]:
        raise ComparatorInputError(detail=usage())
    values, benchmark_mode = _take_values(arguments)
    method = _method(_required(values, "--method"))
    try:
        budget_ms = int(_required(values, "--budget-ms"))
    except ValueError as error:
        raise ComparatorInputError(detail="--budget-ms must be an integer") from error
    if budget_ms < 0:
        raise ComparatorInputError(detail="--budget-ms must be nonnegative")
    fixture_raw = values.get("--fixture-arguments-json")
    command_raw = values.get("--algorithm-command-json")
    return ComparatorOptions(
        Path(_required(values, "--provider")), method, budget_ms,
        Path(_required(values, "--artifact")),
        _required(values, "--fixture"), _required(values, "--objective"),
        () if fixture_raw is None else _json_arguments(
            fixture_raw, "--fixture-arguments-json"),
        benchmark_mode, values.get("--expected-revision"),
        Path(values.get("--python-executable", sys.executable)),
        Path(values.get("--scipy-runner", str(default_scipy_runner))),
        None if command_raw is None else _json_arguments(
            command_raw, "--algorithm-command-json"),
    )
