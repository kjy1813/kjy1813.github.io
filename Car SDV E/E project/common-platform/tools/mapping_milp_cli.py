from __future__ import annotations

from dataclasses import dataclass
from math import isfinite
from pathlib import Path
from typing import Final


GENERATED_VALUE_OPTIONS: Final = frozenset({
    "--functions",
    "--partition",
    "--seed",
    "--scenario-weight",
    "--cpu-weight",
    "--traffic-weight",
    "--cpu-scale-ppm",
    "--traffic-scale-bytes-per-second",
    "--ecus",
    "--options-per-function",
    "--scenario-count",
    "--max-fan-out",
    "--colocate-pairs",
    "--separate-node-pairs",
    "--separate-domain-pairs",
    "--node-cpu-capacity-microcores",
    "--node-memory-capacity-bytes",
    "--link-capacity-bytes-per-second",
})


@dataclass(frozen=True, slots=True)
class CliInputError(Exception):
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
    fixture_arguments: tuple[str, ...]
    partition: str | None
    freeze_candidate: Path | None
    maximum_end_to_end_time_seconds: float | None


def usage() -> str:
    return (
        "mapping_milp.py --provider PATH --fixture NAME "
        "--objective nominal|robust [--time-limit SECONDS] "
        "[--max-end-to-end-time-ms MILLISECONDS] "
        "[--mip-rel-gap FRACTION] [--compare-oracle] "
        "[--freeze-candidate PATH] "
        "[generated fixture options passed to mapping_solver_bridge]"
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
    fixture_arguments: list[str] = []
    partition: str | None = None
    freeze_candidate: Path | None = None
    maximum_end_to_end_time_seconds: float | None = None
    seen: set[str] = set()
    index = 0
    while index < len(argv):
        option = argv[index]
        if option != "--help":
            if option in seen:
                raise CliInputError(detail=f"duplicate option: {option}")
            seen.add(option)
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
        elif option == "--max-end-to-end-time-ms":
            maximum_end_to_end_time_seconds = (
                _number(value, option, allow_zero=True) / 1_000
            )
        elif option == "--freeze-candidate":
            freeze_candidate = Path(value)
        elif option in GENERATED_VALUE_OPTIONS:
            fixture_arguments.extend((option, value))
            if option == "--partition":
                partition = value
        else:
            raise CliInputError(detail=f"unknown option: {option}")
        index += 2
    if provider is None or fixture is None or objective is None:
        raise CliInputError(detail="provider, fixture, and objective are required")
    if fixture not in {"sized", "diversified"} and fixture_arguments:
        raise CliInputError(
            detail="generated fixture options require sized or diversified fixture")
    if fixture in {"sized", "diversified"} and partition == "holdout":
        raise CliInputError(
            detail="holdout is evaluation-only; solve train or validation instead")
    if freeze_candidate is not None and (
            fixture not in {"sized", "diversified"} or partition is None):
        raise CliInputError(
            detail="candidate freezing requires a generated train or validation fixture")
    return Options(provider, fixture, objective, time_limit, relative_gap,
                    compare_oracle, tuple(fixture_arguments), partition,
                    freeze_candidate, maximum_end_to_end_time_seconds)
