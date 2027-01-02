#!/usr/bin/env bash
set -u

if [[ $# -ne 5 ]]; then
  printf 'usage: %s NSYS GPU_BINARY TELEMETRY_SCRIPT RUN_DIR LOCAL_PROFILE_DIR\n' "$0" >&2
  exit 64
fi

nsys=$1
gpu_binary=$2
telemetry_script=$3
run_dir=$4
profile_dir=$5
raw_dir="$run_dir/raw"

run_profile() {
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
  python3 "$telemetry_script" "$raw_dir/$label-profiled-telemetry.csv" \
    "$raw_dir/$label-profiled-telemetry.stderr.log" &
  telemetry_pid=$!
  sleep 0.1
  start_ns=$(date +%s%N)
  timeout --signal=TERM --kill-after=2s 10s "$nsys" profile --trace=cuda --sample=none \
    --cpuctxsw=none --export=sqlite --force-overwrite=true \
    --output="$profile_dir/$label" "$gpu_binary" "$mode" 12 20000 1 16 "$work" \
    > "$raw_dir/$label-profiled-gpu.csv" 2> "$raw_dir/$label-profiled-nsys.stderr.log"
  workload_exit=$?
  end_ns=$(date +%s%N)
  kill -TERM "$telemetry_pid" 2>/dev/null || true
  wait "$telemetry_pid"
  telemetry_exit=$?
  {
    printf 'label=%s\nmode=%s\nwork_parameter=%s\n' "$label" "$mode" "$work"
    printf 'operations=12\nperiod_us=20000\nin_flight=1\ndata_mib=16\n'
    printf 'profiler=on\nstart_epoch_ns=%s\nend_epoch_ns=%s\nelapsed_ns=%s\n' "$start_ns" "$end_ns" "$((end_ns - start_ns))"
    printf 'workload_exit=%s\ntelemetry_exit=%s\n' "$workload_exit" "$telemetry_exit"
  } > "$raw_dir/$label-profiled-meta.txt"
  if (( workload_exit != 0 || telemetry_exit != 0 )); then return 72; fi
  sleep 1
}

run_profile gpu-compute-10 gpu-compute 14336 || exit $?
run_profile gpu-memory-10 gpu-memory 4 || exit $?
run_profile gpu-compute-30 gpu-compute 43008 || exit $?
run_profile gpu-memory-30 gpu-memory 12 || exit $?
run_profile gpu-compute-60 gpu-compute 86016 || exit $?
run_profile gpu-memory-60 gpu-memory 24 || exit $?
run_profile gpu-compute-90 gpu-compute 250836 || exit $?
run_profile gpu-memory-90 gpu-memory 69 || exit $?
