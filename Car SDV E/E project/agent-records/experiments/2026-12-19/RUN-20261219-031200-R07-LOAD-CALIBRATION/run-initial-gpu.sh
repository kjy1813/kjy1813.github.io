#!/usr/bin/env bash
set -u

if [[ $# -ne 3 ]]; then
  printf 'usage: %s GPU_BINARY TELEMETRY_SCRIPT RUN_DIR\n' "$0" >&2
  exit 64
fi

gpu_binary=$1
telemetry_script=$2
run_dir=$3
raw_dir="$run_dir/raw"

safety_check() {
  local available_kib=0
  while read -r key value _; do
    if [[ $key == "MemAvailable:" ]]; then
      available_kib=$value
      break
    fi
  done < /proc/meminfo
  if (( available_kib * 1024 < 8589934592 )); then
    printf 'SAFETY_STOP available_memory_bytes=%s\n' "$((available_kib * 1024))" >&2
    return 70
  fi

  local sample token
  sample=$(timeout 1s /usr/bin/tegrastats --interval 500 2>/dev/null || true)
  printf '%s\n' "$sample" >> "$raw_dir/safety-point-samples.log"
  for token in $sample; do
    if [[ $token =~ @([0-9]+)(\.[0-9]+)?C ]]; then
      if (( BASH_REMATCH[1] >= 80 )); then
        printf 'SAFETY_STOP temperature_token=%s\n' "$token" >&2
        return 71
      fi
    fi
  done
}

run_condition() {
  local label=$1
  local mode=$2
  local work=$3
  local start_ns end_ns workload_exit telemetry_exit telemetry_pid

  safety_check || return $?
  python3 "$telemetry_script" "$raw_dir/$label-telemetry.csv" \
    "$raw_dir/$label-telemetry.stderr.log" &
  telemetry_pid=$!
  sleep 0.1
  start_ns=$(date +%s%N)
  timeout --signal=TERM --kill-after=2s 10s "$gpu_binary" "$mode" 12 20000 1 16 "$work" \
    > "$raw_dir/$label-gpu.csv" 2> "$raw_dir/$label-gpu.stderr.log"
  workload_exit=$?
  end_ns=$(date +%s%N)
  kill -TERM "$telemetry_pid" 2>/dev/null || true
  wait "$telemetry_pid"
  telemetry_exit=$?
  {
    printf 'label=%s\n' "$label"
    printf 'mode=%s\n' "$mode"
    printf 'work_parameter=%s\n' "$work"
    printf 'operations=12\nperiod_us=20000\nin_flight=1\ndata_mib=16\n'
    printf 'start_epoch_ns=%s\nend_epoch_ns=%s\nelapsed_ns=%s\n' "$start_ns" "$end_ns" "$((end_ns - start_ns))"
    printf 'workload_exit=%s\ntelemetry_exit=%s\n' "$workload_exit" "$telemetry_exit"
  } > "$raw_dir/$label-meta.txt"
  if (( workload_exit != 0 || telemetry_exit != 0 )); then
    printf 'CONDITION_FAILURE label=%s workload_exit=%s telemetry_exit=%s\n' \
      "$label" "$workload_exit" "$telemetry_exit" >&2
    return 72
  fi
  sleep 1
}

run_condition host-control host-control 1 || exit $?
run_condition gpu-compute-10-initial gpu-compute 14336 || exit $?
run_condition gpu-memory-10-initial gpu-memory 4 || exit $?
run_condition gpu-compute-30-initial gpu-compute 43008 || exit $?
run_condition gpu-memory-30-initial gpu-memory 12 || exit $?
run_condition gpu-compute-60-initial gpu-compute 86016 || exit $?
run_condition gpu-memory-60-initial gpu-memory 24 || exit $?
run_condition gpu-compute-90-initial gpu-compute 129024 || exit $?
run_condition gpu-memory-90-initial gpu-memory 36 || exit $?
safety_check
