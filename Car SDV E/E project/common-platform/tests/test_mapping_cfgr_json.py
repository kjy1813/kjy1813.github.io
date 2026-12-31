import json
import subprocess
import sys


def main() -> int:
    executable = sys.argv[1]
    chained_command = [
        executable,
        "--fixture",
        "chained",
        "--objective",
        "nominal",
        "--cfgr-multi",
        "--max-cfgr-function-groups",
        "64",
        "--max-cfgr-assignment-candidates",
        "64",
        "--max-cfgr-route-candidate-evaluations",
        "64",
        "--max-cfgr-group-size",
        "1",
    ]
    chained = subprocess.run(chained_command, capture_output=True, text=True, check=False)
    if chained.returncode != 0:
        raise AssertionError(f"expected chained candidate exit 0, got {chained.returncode}")
    chained_record = json.loads(chained.stdout)
    if chained_record["selected_function_group"] != []:
        raise AssertionError("final no-improvement pass did not emit an empty selected group")
    if chained_record["winning_selected_function_group"] != [3]:
        raise AssertionError("winning selected group was not retained")
    if not isinstance(chained_record["final_conflict_graph"], list) or not isinstance(
        chained_record["winning_conflict_graph"], list
    ):
        raise AssertionError("final and winning conflict graphs did not round-trip")

    expired = subprocess.run(
        chained_command + ["--max-end-to-end-time-ms", "0"],
        capture_output=True,
        text=True,
        check=False,
    )
    expired_record = json.loads(expired.stdout)
    if not (
        expired.returncode == 1
        and expired_record["status"] == "search_limit_reached"
        and expired_record["candidate_availability"] == "no_candidate"
        and expired_record["candidate_status"] is None
        and expired_record["wall_time_limit_reached"] is True
        and expired_record["route_candidate_evaluations"] == 0
        and expired_record["pre_search_elapsed_ns"] is None
        and expired_record["total_elapsed_ns"] is None
        and expired_record["total_time_limit_reached"] is None
        and expired_record["final_incumbent_validation_calls"] == 0
        and expired_record["final_incumbent_validation_report"] is None
        and expired_record["timing"]["budget_exhausted_before_algorithm"] is True
        and expired_record["timing"]["budget_exhausted_at_record"] is True
        and expired_record["timing"]["phase_offsets_ns"]["algorithm_start"] is None
        and expired_record["timing"]["phase_offsets_ns"]["algorithm_end"] is None
    ):
        raise AssertionError("pre-algorithm E2E expiry reported inconsistent availability or timing")

    command = [
        executable,
        "--fixture",
        "control-ids",
        "--objective",
        "nominal",
        "--cfgr-multi",
        "--max-cfgr-function-groups",
        "128",
        "--max-cfgr-assignment-candidates",
        "256",
        "--max-cfgr-route-candidate-evaluations",
        "256",
        "--max-cfgr-group-size",
        "2",
        "--cfgr-conflict-guidance",
        "validation-and-structural",
    ]
    completed = subprocess.run(command, capture_output=True, text=True, check=False)
    if completed.returncode != 1:
        raise AssertionError(f"expected bounded no-candidate exit 1, got {completed.returncode}")
    record = json.loads(completed.stdout)
    expected_resource = 'fusion\n\t"\\'
    matching_edges = [
        edge
        for edge in record["final_conflict_graph"]
        if edge["issue_code"] == "separation_violation"
        and edge["resource_id"] == expected_resource
    ]
    if not matching_edges:
        raise AssertionError("typed control-character resource edge did not round-trip")
    if record["winning_conflict_graph"] is not None:
        raise AssertionError("no-improvement fixture unexpectedly retained winning telemetry")
    if "\\n" not in completed.stdout or "\\t" not in completed.stdout:
        raise AssertionError("control characters were not escaped in emitted JSON")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
