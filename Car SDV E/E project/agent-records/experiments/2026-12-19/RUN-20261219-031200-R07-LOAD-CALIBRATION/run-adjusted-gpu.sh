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

run_condition() {
  local label=$1 mode=$2 work=$3
  local available_kib=0 token sample telemetry_pid start_ns end_ns workload_exit telemetry_exit
  while read -r key value _; do
    if [[ $key == "MemAvailable:" ]]; then available_kib=$value; break; fi
  done < /proc/meminfo
  if (( available_kib * 1024 < 8589934592 )); then return 70; fi
  sample=$(timeout 1s /usr/bin/tegrastats --interval 500 2>/dev/null || true)
  printf '%s\n' "$sample" >> "$raw_dir/safety-point-samples.log"
  for token in $sample; do
    if [[ $token =~ @([0-9]+)(\.[0-9]+)?C ]] && (( BASH_REMATCH[1] >= 80 )); then
      return 71
    fi
  done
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
    printf 'label=%s\nmode=%s\nwork_parameter=%s\n' "$label" "$mode" "$work"
    printf 'operations=12\nperiod_us=20000\nin_flight=1\ndata_mib=16\n'
    printf 'start_epoch_ns=%s\nend_epoch_ns=%s\nelapsed_ns=%s\n' "$start_ns" "$end_ns" "$((end_ns - start_ns))"
    printf 'workload_exit=%s\ntelemetry_exit=%s\n' "$workload_exit" "$telemetry_exit"
  } > "$raw_dir/$label-meta.txt"
  if (( workload_exit != 0 || telemetry_exit != 0 )); then return 72; fi
  sleep 1
}

run_condition gpu-compute-90-adjusted gpu-compute 250836 || exit $?
run_condition gpu-memory-90-adjusted gpu-memory 69 || exit $?
