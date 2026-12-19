#!/usr/bin/env bash
set -u

if [[ $# -ne 4 ]]; then
  printf 'usage: %s CPU_BINARY TELEMETRY_SCRIPT RUN_DIR CPU_ID\n' "$0" >&2
  exit 64
fi

cpu_binary=$1
telemetry_script=$2
run_dir=$3
cpu_id=$4
raw_dir="$run_dir/raw"

run_condition() {
  local label=$1 telemetry_pid start_ns end_ns workload_exit telemetry_exit
  local available_kib=0 token sample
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
  taskset -c "$cpu_id" timeout --signal=TERM --kill-after=2s 10s \
    "$cpu_binary" "$label" 12 20000 16 12000 \
    > "$raw_dir/$label.csv" 2> "$raw_dir/$label.stderr.log"
  workload_exit=$?
  end_ns=$(date +%s%N)
  kill -TERM "$telemetry_pid" 2>/dev/null || true
  wait "$telemetry_pid"
  telemetry_exit=$?
  {
    printf 'label=%s\ncpu_id=%s\noperations=12\nperiod_us=20000\ndata_mib=16\nwork_us=12000\n' "$label" "$cpu_id"
    printf 'start_epoch_ns=%s\nend_epoch_ns=%s\nelapsed_ns=%s\n' "$start_ns" "$end_ns" "$((end_ns - start_ns))"
    printf 'workload_exit=%s\ntelemetry_exit=%s\n' "$workload_exit" "$telemetry_exit"
  } > "$raw_dir/$label-meta.txt"
  if (( workload_exit != 0 || telemetry_exit != 0 )); then return 72; fi
  sleep 1
}

run_condition matched-host-control || exit $?
run_condition cpu-compute || exit $?
run_condition cpu-memory || exit $?
