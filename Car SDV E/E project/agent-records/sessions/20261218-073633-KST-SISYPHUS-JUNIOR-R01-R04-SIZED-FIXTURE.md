# Session 20261218-073633-KST-SISYPHUS-JUNIOR-R01-R04-SIZED-FIXTURE — deterministic partitioned mapping fixture

- Start / end (KST, UTC+09:00): 2026-12-18 07:36:33–07:53:44 KST
- Agent / platform / environment ID: Sisyphus-Junior (OpenCode) / host; no new environment ID
- Task IDs / track: R-01 / R-04 / EE-03 / P1
- Status: REVIEW
- Base commit / branch: `8ae0cad1b8e0a2c53cf95f539e9a1427736fffcc` / `sdv/EE-02-mapping-validator`
- Source changes (files, commit, PR): local NOT_SYNCED; no commit, push, merge or PR requested
- Objective / requirement / hypothesis: add deterministic 4/8/16/32/64 finite-route MappingSolverInput generation with explicit independent train/validation/holdout seeds, fixed cross-partition topology, identical workload and hard constraints across nominal/robust objectives, frozen-map holdout evaluation, and bounded 4/8 oracle checks before any performance work.

## Actual work and observations

| Time KST | Action or command (sanitized) | Exit code / outcome | Observed result / evidence |
|---|---|---|---|
| 07:36 | Verified worktree state and source revision | 0 | Clean `8ae0cad`; branch `sdv/EE-02-mapping-validator` |
| 07:36–07:39 | Read project rules, status, backlog, research/solver contracts and existing fixture/provider/oracle sources | 0 | Existing validator caps periods and execution costs at `maximum_model_time_ns`; finite oracle filters routes by assignment and preserves cap/no-global-proof semantics |
| 07:40 | Failing-first `mapping_solver_fixture_tests` build | nonzero as intended | Missing `SizeControlledFixtureConfig` and `make_size_controlled_input` established the absent API |
| 07:42 | Targeted strict fixture build/test | 0 | 12 checks passed: five supported sizes, determinism, fixed cross-partition topology, distinct partition data, objective equivalence, complete 4/8 oracle, multi-node placement and invalid config |
| 07:45 | Failing-first installed-SciPy integration driver | nonzero as intended | Sized CLI arguments were not accepted before Python/provider integration |
| 07:47 | Focused Python and installed-SciPy integration drivers | 0 | Existing 10 status checks plus 9 integration checks passed, including actual 4/8 SciPy/C++ oracle equivalence and frozen holdout validation |
| 07:50 | Fresh normal build and complete CTest | 0 | 24/24 passed in 26.94 s |
| 07:50 | Fresh optional SciPy build and complete CTest | 0 | 27/27 passed in 32.36 s; installed NumPy 1.26.4/SciPy 1.11.4 path exercised |
| 07:52 | Manual 64-function holdout generation | 0 | `ready`; 64 functions, 4 nodes, 63 edges/route sets, 12 links and 252 candidates; selected seed 303; no solver search |
| 07:52 | Manual 4-function train solve/oracle/frozen holdout | 0 | SciPy status 0, gap 0.0, complete 16-assignment oracle match; source `1333744000000/3000000000000`; same indices feasible on holdout at `1345924000000/3000000000000` |
| 07:53 | Manual 8-function robust solve/oracle | 0 | SciPy status 0, gap 0.0, validator feasible; complete 256 assignment/route combinations and objective `2808606000000/3000000000000` matched |
| 07:53 | Holdout oracle guard | 2 as intended | Rejected holdout optimization as evaluation-only |

## Technical decisions and alternatives

The provider uses four logical nodes and a complete 12-link directed graph. Each function has two allowed nodes and each chain edge has four endpoint candidates, exactly one compatible with any assignment. This makes complete 4/8 enumeration affordable while keeping larger generation linear. Train/validation/holdout vary only generated CPU/rate data from three pairwise-distinct explicit seeds; topology and candidate order are fixed. Nominal/robust differ only by objective kind and share all workload, hard constraints, scenario weights and scales.

Holdout evaluation does not solve a regenerated holdout problem. `--evaluate-holdout` freezes the source incumbent's node and candidate indices and submits those same vectors through the actual C++ validator/objective under the holdout seed. The output names both partitions and marks tuning false. Provider oracle and Python source-solve paths reject holdout.

## Problems and failed attempts

- The failing-first C++ and Python steps failed on the intended missing API/CLI behavior and turned green after implementation.
- Post-write size audit found `mapping_milp.py` at 302 pure LOC. CLI parsing moved to `mapping_milp_cli.py`; resulting modules are 201 and 106 pure LOC with behavior preserved.
- `clangd` and `basedpyright` diagnostics remain unavailable because the servers are not installed and prior installation was declined. Strict GCC warnings, Python byte compilation, the no-excuse audit and executable tests are the available gates.

## Verification

- Fresh normal strict CMake/Ninja build and CTest: 24/24 passed.
- Fresh optional installed-SciPy build and CTest: 27/27 passed.
- Targeted post-format rerun: fixture/provider/integration 3/3 passed.
- Python byte compilation passed; no-excuse audit found zero violations in three changed Python/test files.
- Manual CLI help, 64-function generation, 4-function frozen holdout evaluation, 8-function robust oracle equivalence and invalid holdout-oracle paths behaved as documented.
- `git diff --check` passed before record closeout.

## Results and limitations

`sized-v1` supports exactly 4/8/16/32/64 functions with stable metadata for all seeds, selected partition, RNG adapter, dimensions, candidates and explicit oracle limits. The generated maximum execution cost is 480,000 ns/job, below the existing one-hour `maximum_model_time_ns`; `execution_ns_per_job * 1,000,000` is at most 480,000,000,000, below `uint64_t` and the exact-double coefficient gate. No cap or generic validator arithmetic changed.

This is synthetic host correctness only. No performance/hardware benchmark, calibrated AGX workload, scalable 16/32/64 solve claim, physical network result, global route-space proof or architecture conclusion was produced.

## Handoff and sync

Local work is NOT_SYNCED at base `8ae0cad`. No commit, push, merge, dependency installation, global setting or hardware benchmark occurred. Lead reviews the fixture/config/holdout contract before deciding any later sequential AGX benchmarking.

## Post-review correction — 2026-12-18 08:20 KST continuation

Independent review rejected the one-process holdout design because training required and emitted the holdout seed, the claimed frozen vectors were absent from output, and duplicate scalar options could mislabel the partition. The earlier implementation and observations above remain historical evidence, but its protocol claims are superseded by the two-phase freeze/replay correction recorded in the next session. Pairwise-distinct seeds did not establish statistical independence, and `tuning_permitted=false` was metadata rather than a technical enforcement boundary.
