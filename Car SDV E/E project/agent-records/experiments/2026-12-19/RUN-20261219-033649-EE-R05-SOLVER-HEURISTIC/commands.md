# Reproduction commands

Run from `Car SDV E/E project/common-platform/`. Raw BusyBox time files retain every fully expanded command, timing, RSS and exit status.

```sh
WORKSPACE_TOOLS=<workspace-local-tools-root>
LD_LIBRARY_PATH="$WORKSPACE_TOOLS/usr/lib/aarch64-linux-gnu" \
  "$WORKSPACE_TOOLS/usr/bin/cmake" \
  -S . -B /tmp/zonal-sdv-r05-compare-build -G Ninja \
  -DCMAKE_MAKE_PROGRAM="$WORKSPACE_TOOLS/usr/bin/ninja" \
  -DCMAKE_BUILD_TYPE=Release -DZONALSDV_ENABLE_SCIPY_MILP_TESTS=ON
LD_LIBRARY_PATH="$WORKSPACE_TOOLS/usr/lib/aarch64-linux-gnu" \
  "$WORKSPACE_TOOLS/usr/bin/cmake" \
  --build /tmp/zonal-sdv-r05-compare-build --target mapping_solver_bridge
```

For each objective in `nominal robust` and each size in `8 16 32 64`, in the preregistered serial order:

```sh
/usr/bin/busybox time -v -o raw/train-scipy-OBJECTIVE-SIZE.time.txt \
  taskset -c 8-11 python3 tools/mapping_milp.py \
  --provider /tmp/zonal-sdv-r05-compare-build/mapping_solver_bridge \
  --fixture sized --functions SIZE --partition train --seed 101 \
  --scenario-weight 1 --cpu-weight 10 --traffic-weight 1 \
  --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000 \
  --objective OBJECTIVE --time-limit 30 --mip-rel-gap 0 \
  --freeze-candidate candidates/scipy-OBJECTIVE-SIZE.json \
  [--compare-oracle only at SIZE=8]

/usr/bin/busybox time -v -o raw/train-heuristic-OBJECTIVE-SIZE.time.txt \
  taskset -c 8-11 python3 tools/mapping_local_search.py \
  --provider /tmp/zonal-sdv-r05-compare-build/mapping_solver_bridge \
  --fixture sized --functions SIZE --partition train --seed 101 \
  --scenario-weight 1 --cpu-weight 10 --traffic-weight 1 \
  --cpu-scale-ppm 1000000 --traffic-scale-bytes-per-second 1000000 \
  --objective OBJECTIVE --max-candidate-evaluations 1000000000 \
  --max-local-search-iterations 1000000 --max-wall-time-ms 30000 \
  --freeze-candidate candidates/heuristic-OBJECTIVE-SIZE.json \
  [--compare-oracle only at SIZE=8]
```

After `candidate-commitment.txt`, the holdout seed was generated with:

```sh
od -An -N8 -tu8 /dev/urandom
```

Each committed artifact was then evaluated once, serially:

```sh
/usr/bin/busybox time -v -o raw/holdout-NAME.time.txt \
  taskset -c 8-11 python3 tools/mapping_holdout.py \
  --provider /tmp/zonal-sdv-r05-compare-build/mapping_solver_bridge \
  --artifact candidates/NAME.json --holdout-seed 6364487958382037538
```

Verification commands are listed in the session record and summary. No install, commit, push or global change was performed.
