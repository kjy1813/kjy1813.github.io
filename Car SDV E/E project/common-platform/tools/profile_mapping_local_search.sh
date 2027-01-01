#!/usr/bin/env bash

set -euo pipefail

if [[ $# -ne 2 ]]; then
  printf 'Usage: %s PROVIDER NEW_OUTPUT_DIRECTORY\n' "$0" >&2
  exit 2
fi

provider=$1
output_directory=$2
source_directory=$(realpath "$(dirname "$0")/..")
repository_directory=$(git -C "$source_directory" rev-parse --show-toplevel)

if [[ ! -x "$provider" ]]; then
  printf 'provider is not executable: %s\n' "$provider" >&2
  exit 2
fi
if [[ -e "$output_directory" ]]; then
  printf 'output directory already exists: %s\n' "$output_directory" >&2
  exit 2
fi
if pgrep -x mapping_solver_ >/dev/null; then
  printf 'another mapping_solver_bridge process is active\n' >&2
  exit 3
fi

mkdir -p "$output_directory/raw"
trap 'status=$?; if [[ $status -ne 0 ]]; then printf "{\"schema_version\":1,\"record_type\":\"local_search_profile_failure\",\"status\":\"FAILED\",\"exit_code\":%s,\"failed_kst\":\"%s\"}\n" "$status" "$(TZ=Asia/Seoul date "+%Y-%m-%d %H:%M:%S KST")" >"$output_directory/failure.json"; fi' EXIT
started_kst=$(TZ=Asia/Seoul date '+%Y-%m-%d %H:%M:%S KST')
source_commit=$(git -C "$repository_directory" rev-parse HEAD)
source_diff_sha256=$(git -C "$repository_directory" diff --binary -- \
  "Car SDV E/E project/common-platform" | sha256sum | cut -d' ' -f1)

cat >"$output_directory/preregistration.json" <<EOF
{"schema_version":1,"record_type":"local_search_profile_preregistration","status":"PREDECLARED","started_kst":"$started_kst","source_commit":"$source_commit","source_diff_sha256":"$source_diff_sha256","serial_execution":true,"holdout_used":false,"partitions":["train"],"sizes":[8,16,32,64],"seeds":[101,202],"objectives":["nominal","robust"],"starts":["constructive","second_allowed_node"],"maximum_candidate_evaluations":1000000000,"maximum_local_search_iterations":1000000,"maximum_wall_time_ms":30000,"timing_perturbation":"profiled runs add steady_clock reads around validator and objective; unprofiled matching baselines do not","repetitions":1}
EOF

(
  cd "$repository_directory"
  sha256sum \
    "Car SDV E/E project/common-platform/include/ee/mapping_solver.hpp" \
    "Car SDV E/E project/common-platform/src/mapping_solver_candidate.cpp" \
    "Car SDV E/E project/common-platform/src/mapping_solver_constructive.cpp" \
    "Car SDV E/E project/common-platform/src/mapping_solver_local_search.cpp" \
    "Car SDV E/E project/common-platform/src/mapping_solver_search_evaluation.cpp" \
    "Car SDV E/E project/common-platform/tools/mapping_size_fixture.cpp" \
    "Car SDV E/E project/common-platform/tools/mapping_solver_bridge.cpp" \
    "Car SDV E/E project/common-platform/tools/mapping_solver_bridge_options.cpp" \
    "Car SDV E/E project/common-platform/tools/profile_mapping_local_search.sh"
) >"$output_directory/source-hashes.txt"

run_one() {
  local name=$1
  shift
  if pgrep -x mapping_solver_ >/dev/null; then
    printf 'another mapping_solver_bridge process became active\n' >&2
    exit 3
  fi
  printf '%q ' "$provider" "$@" >"$output_directory/raw/$name.command.txt"
  printf '\n' >>"$output_directory/raw/$name.command.txt"
  set +e
  "$provider" "$@" >"$output_directory/raw/$name.stdout.json" \
    2>"$output_directory/raw/$name.stderr.txt"
  local status=$?
  set -e
  printf '%s\n' "$status" >"$output_directory/raw/$name.exit.txt"
  if [[ $status -ne 0 ]]; then
    printf 'profile condition failed: %s (exit %s)\n' "$name" "$status" >&2
    exit "$status"
  fi
}

for objective in nominal robust; do
  for size in 8 16 32 64; do
    second_start=()
    for ((index = 0; index < size; ++index)); do
      second_start+=(--search-start-node "$(((index + 1) % 4))")
    done
    for seed in 101 202; do
      common=(
        --fixture sized --objective "$objective" --functions "$size"
        --partition train --seed "$seed" --scenario-weight 1
        --cpu-weight 10 --traffic-weight 1 --cpu-scale-ppm 1000000
        --traffic-scale-bytes-per-second 1000000 --local-search
        --max-candidate-evaluations 1000000000
        --max-local-search-iterations 1000000 --max-wall-time-ms 30000
      )
      prefix="${objective}-f${size}-seed${seed}"
      run_one "$prefix-baseline" "${common[@]}"
      run_one "$prefix-constructive-profile" "${common[@]}" \
        --profile-local-search
      run_one "$prefix-second-start-profile" "${common[@]}" \
        --profile-local-search "${second_start[@]}"
    done
  done
done

completed_kst=$(TZ=Asia/Seoul date '+%Y-%m-%d %H:%M:%S KST')
cat >"$output_directory/completion.json" <<EOF
{"schema_version":1,"record_type":"local_search_profile_completion","status":"COMPLETED","completed_kst":"$completed_kst","raw_condition_count":48}
EOF

(
  cd "$output_directory"
  find . -type f ! -name sha256sums.txt -print0 | sort -z | \
    xargs -0 sha256sum
) >"$output_directory/sha256sums.txt"
