from __future__ import annotations

from dataclasses import dataclass

from mapping_search_contract import SearchContract
from mapping_milp_cli import CliInputError, Options, parse as parse_base


LOCAL_LIMIT_OPTIONS = frozenset({
    "--max-candidate-evaluations",
    "--max-local-search-iterations",
    "--max-wall-time-ms",
    "--max-three-function-move-combinations",
    "--max-four-function-move-combinations",
})
REQUIRED_LOCAL_LIMIT_OPTIONS = frozenset({
    "--max-candidate-evaluations",
    "--max-local-search-iterations",
    "--max-wall-time-ms",
})
DETERMINISTIC_MULTI_START = "--deterministic-multi-start"
BALANCED_DETERMINISTIC_MULTI_START = "--balanced-deterministic-multi-start"
ADAPTIVE_BALANCED_DETERMINISTIC_MULTI_START = (
    "--adaptive-balanced-deterministic-multi-start")
INCREMENTAL_OBJECTIVE = "--incremental-objective"


@dataclass(frozen=True, slots=True)
class LocalOptions:
    base: Options
    maximum_candidate_evaluations: int
    maximum_local_search_iterations: int
    maximum_wall_time_ms: int
    maximum_three_function_move_combinations: int
    maximum_four_function_move_combinations: int
    incremental_objective_enabled: bool
    deterministic_multi_start: bool
    balanced_deterministic_multi_start: bool
    adaptive_balanced_deterministic_multi_start: bool

    def search_policy(self) -> SearchContract:
        allocation = (
            "adaptive_balanced"
            if self.adaptive_balanced_deterministic_multi_start else
            "balanced" if self.balanced_deterministic_multi_start else
            "greedy_share" if self.deterministic_multi_start else "single")
        end_to_end_seconds = self.base.maximum_end_to_end_time_seconds
        return SearchContract(
            self.incremental_objective_enabled,
            self.maximum_candidate_evaluations,
            self.maximum_local_search_iterations,
            self.maximum_wall_time_ms,
            None if end_to_end_seconds is None else
            round(end_to_end_seconds * 1_000),
            self.maximum_three_function_move_combinations,
            self.maximum_four_function_move_combinations,
            allocation,
        )


def usage() -> str:
    return (
        "mapping_local_search.py --provider PATH --fixture sized|diversified "
        "--objective nominal|robust [generated fixture options] "
        "--max-candidate-evaluations N --max-local-search-iterations N "
        "--max-wall-time-ms N [--max-three-function-move-combinations N] "
        "[--max-four-function-move-combinations N] "
        "[--incremental-objective] [--deterministic-multi-start | "
        "--balanced-deterministic-multi-start | "
        "--adaptive-balanced-deterministic-multi-start] "
        "--freeze-candidate PATH [--compare-oracle]"
    )


def _unsigned(text: str, option: str) -> int:
    try:
        value = int(text)
    except ValueError as error:
        raise CliInputError(detail=f"{option} requires an integer") from error
    if not 0 <= value <= 2**64 - 1:
        raise CliInputError(detail=f"{option} is outside uint64 range")
    return value


def parse(argv: list[str]) -> LocalOptions:
    if "--help" in argv:
        print(usage())
        raise SystemExit(0)
    base_arguments: list[str] = []
    limits: dict[str, int] = {}
    deterministic_multi_start = False
    balanced_deterministic_multi_start = False
    adaptive_balanced_deterministic_multi_start = False
    incremental_objective_enabled = False
    index = 0
    while index < len(argv):
        option = argv[index]
        if option == DETERMINISTIC_MULTI_START:
            if deterministic_multi_start:
                raise CliInputError(detail=f"duplicate option: {option}")
            deterministic_multi_start = True
            index += 1
            continue
        if option == BALANCED_DETERMINISTIC_MULTI_START:
            if balanced_deterministic_multi_start:
                raise CliInputError(detail=f"duplicate option: {option}")
            balanced_deterministic_multi_start = True
            index += 1
            continue
        if option == ADAPTIVE_BALANCED_DETERMINISTIC_MULTI_START:
            if adaptive_balanced_deterministic_multi_start:
                raise CliInputError(detail=f"duplicate option: {option}")
            adaptive_balanced_deterministic_multi_start = True
            index += 1
            continue
        if option == INCREMENTAL_OBJECTIVE:
            if incremental_objective_enabled:
                raise CliInputError(detail=f"duplicate option: {option}")
            incremental_objective_enabled = True
            index += 1
            continue
        if option not in LOCAL_LIMIT_OPTIONS:
            base_arguments.append(option)
            if option not in {"--compare-oracle", "--help"}:
                if index + 1 >= len(argv):
                    raise CliInputError(detail=f"{option} requires a value")
                base_arguments.append(argv[index + 1])
                index += 2
            else:
                index += 1
            continue
        if option in limits:
            raise CliInputError(detail=f"duplicate option: {option}")
        if index + 1 >= len(argv):
            raise CliInputError(detail=f"{option} requires a value")
        limits[option] = _unsigned(argv[index + 1], option)
        index += 2
    if not REQUIRED_LOCAL_LIMIT_OPTIONS.issubset(limits):
        raise CliInputError(detail="all local-search limits are required")
    base = parse_base(base_arguments)
    if base.time_limit_seconds is not None or base.relative_gap is not None:
        raise CliInputError(detail="MILP-only limit options are not supported")
    if base.freeze_candidate is None:
        raise CliInputError(detail="local-search candidate artifact is required")
    if sum((deterministic_multi_start, balanced_deterministic_multi_start,
            adaptive_balanced_deterministic_multi_start)) > 1:
        raise CliInputError(detail="cannot combine deterministic multi-start modes")
    return LocalOptions(
        base,
        limits["--max-candidate-evaluations"],
        limits["--max-local-search-iterations"],
        limits["--max-wall-time-ms"],
        limits.get("--max-three-function-move-combinations", 0),
        limits.get("--max-four-function-move-combinations", 0),
        incremental_objective_enabled,
        deterministic_multi_start,
        balanced_deterministic_multi_start,
        adaptive_balanced_deterministic_multi_start,
    )
