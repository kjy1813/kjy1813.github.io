from __future__ import annotations

from pathlib import Path
import re
import sys
from typing import assert_never, TypeAlias

from mapping_comparator_cli import ComparatorOptions, Method
from mapping_comparator_process import ComparatorProcessError, Record
from mapping_frozen_candidate import FrozenSearchPolicy
from mapping_milp_model import JsonValue


Indices: TypeAlias = tuple[int, ...]
CLEAN_REVISION = re.compile(r"[0-9a-f]{40}").fullmatch


def configured_method(options: ComparatorOptions) -> bool:
    if options.algorithm_command is not None:
        return False
    if options.method != "scipy":
        return True
    default_runner = Path(__file__).with_name("mapping_milp.py")
    return options.python_executable.resolve() == Path(sys.executable).resolve() \
        and options.scipy_runner.resolve() == default_runner.resolve()


def algorithm_command(options: ComparatorOptions) -> list[str]:
    if options.algorithm_command is not None:
        return list(options.algorithm_command)
    base = options.base_command()
    common_limits = [
        "--max-candidate-evaluations", "1000000",
        "--max-local-search-iterations", "1000",
        "--max-wall-time-ms", str(options.budget_ms),
        "--max-end-to-end-time-ms", str(options.budget_ms),
    ]
    match options.method:
        case "greedy":
            return [*base, "--greedy", "--max-path-exploration-steps",
                    "1000000", "--max-end-to-end-time-ms",
                    str(options.budget_ms)]
        case "local":
            return [*base, "--local-search", *common_limits]
        case "multi":
            return [*base, "--local-search", "--deterministic-multi-start",
                    *common_limits]
        case "balanced":
            return [*base, "--local-search",
                    "--balanced-deterministic-multi-start", *common_limits]
        case "adaptive":
            return [*base, "--local-search",
                    "--adaptive-balanced-deterministic-multi-start",
                    *common_limits]
        case "incremental":
            return [*base, "--local-search", "--incremental-objective",
                    *common_limits]
        case "cycle":
            return [*base, "--local-search", "--incremental-objective",
                    "--max-three-function-move-combinations", "10000",
                    *common_limits]
        case "four":
            return [*base, "--local-search",
                    "--max-four-function-move-combinations", "10000",
                    *common_limits]
        case "four_incremental":
            return [*base, "--local-search", "--incremental-objective",
                    "--max-four-function-move-combinations", "10000",
                    *common_limits]
        case "scipy":
            return [str(options.python_executable), str(options.scipy_runner),
                    "--provider", str(options.provider),
                    *base[1:], "--max-end-to-end-time-ms",
                    str(options.budget_ms)]
        case unreachable:
            assert_never(unreachable)


def indices(record: Record | None, field: str) -> Indices | None:
    if record is None:
        return None
    value = record.get(field)
    if not isinstance(value, list):
        return None
    parsed: list[int] = []
    for item in value:
        if isinstance(item, bool) or not isinstance(item, int) or item < 0:
            return None
        parsed.append(item)
    return tuple(parsed)


def validate_command(options: ComparatorOptions, assignments: Indices,
                     routes: Indices) -> list[str]:
    command = [*options.base_command(), "--validate-candidate"]
    for assignment in assignments:
        command.extend(("--assignment-node", str(assignment)))
    for route in routes:
        command.extend(("--route-candidate", str(route)))
    return command


def revision_valid(options: ComparatorOptions, revision: JsonValue) -> bool:
    if not isinstance(revision, str):
        return False
    expected_matches = (
        options.expected_revision is None or revision == options.expected_revision)
    return expected_matches and (
        not options.benchmark_mode or CLEAN_REVISION(revision) is not None)


def search_policy(method: Method, budget_ms: int) -> FrozenSearchPolicy | None:
    match method:
        case "scipy" | "greedy":
            return None
        case "local":
            return FrozenSearchPolicy(False, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 0, "single")
        case "multi":
            return FrozenSearchPolicy(False, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 0, "greedy_share")
        case "balanced":
            return FrozenSearchPolicy(False, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 0, "balanced")
        case "adaptive":
            return FrozenSearchPolicy(False, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 0, "adaptive_balanced")
        case "incremental":
            return FrozenSearchPolicy(True, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 0, "single")
        case "cycle":
            return FrozenSearchPolicy(True, 1000000, 1000, budget_ms,
                                       budget_ms, 10000, 0, "single")
        case "four":
            return FrozenSearchPolicy(False, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 10000, "single")
        case "four_incremental":
            return FrozenSearchPolicy(True, 1000000, 1000, budget_ms,
                                       budget_ms, 0, 10000, "single")
        case unreachable:
            assert_never(unreachable)


def emitted_search_policy(method: Method) -> str | None:
    match method:
        case "multi":
            return "deterministic_two_start"
        case "balanced":
            return "deterministic_two_start_balanced"
        case "adaptive":
            return "deterministic_two_start_adaptive_balanced"
        case "greedy" | "local" | "incremental" | "cycle" | "four" | \
                "four_incremental" | "scipy":
            return None
        case unreachable:
            assert_never(unreachable)
