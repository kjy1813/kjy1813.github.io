from __future__ import annotations

from dataclasses import dataclass
from typing import TypeAlias

from mapping_milp_model import JsonValue


Record: TypeAlias = dict[str, JsonValue]


@dataclass(frozen=True, slots=True)
class SearchContract:
    incremental_objective_enabled: bool
    maximum_candidate_evaluations: int | None
    maximum_local_search_iterations: int | None
    maximum_wall_time_ms: int | None
    maximum_end_to_end_time_ms: int | None
    maximum_three_function_move_combinations: int
    maximum_four_function_move_combinations: int
    multi_start_allocation: str

    def record(self) -> Record:
        return {
            "incremental_objective_enabled": self.incremental_objective_enabled,
            "maximum_candidate_evaluations": self.maximum_candidate_evaluations,
            "maximum_end_to_end_time_ms": self.maximum_end_to_end_time_ms,
            "maximum_local_search_iterations":
                self.maximum_local_search_iterations,
            "maximum_three_function_move_combinations":
                self.maximum_three_function_move_combinations,
            "maximum_four_function_move_combinations":
                self.maximum_four_function_move_combinations,
            "maximum_wall_time_ms": self.maximum_wall_time_ms,
            "multi_start_allocation": self.multi_start_allocation,
        }

    def emitted_policy(self) -> str | None:
        policies = {
            "greedy_share": "deterministic_two_start",
            "balanced": "deterministic_two_start_balanced",
            "adaptive_balanced":
                "deterministic_two_start_adaptive_balanced",
        }
        return policies.get(self.multi_start_allocation)

    def provider_matches(self, record: Record | None) -> bool:
        if record is None or record.get("search_policy") != self.emitted_policy():
            return False
        expected_limits: Record = {
            "incremental_objective_enabled": self.incremental_objective_enabled,
            "maximum_candidate_evaluations": self.maximum_candidate_evaluations,
            "maximum_local_search_iterations":
                self.maximum_local_search_iterations,
            "maximum_three_function_move_combinations":
                self.maximum_three_function_move_combinations,
            "maximum_four_function_move_combinations":
                self.maximum_four_function_move_combinations,
            "maximum_wall_time_ms": self.maximum_wall_time_ms,
        }
        timing = record.get("timing")
        return record.get("limits") == expected_limits and isinstance(timing, dict) \
            and timing.get("requested_end_to_end_budget_ms") == \
            self.maximum_end_to_end_time_ms
