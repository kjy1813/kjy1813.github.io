#!/usr/bin/env python3

from __future__ import annotations

import importlib.util
import json
from pathlib import Path
import subprocess
import sys


SCRIPT = Path(__file__).with_name("mapping_objective_milp.py")
SPEC = importlib.util.spec_from_file_location("mapping_objective_milp", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


def main() -> int:
    unavailable = subprocess.run(
        [sys.executable, "-S", str(SCRIPT), "--objective", "nominal",
         "--cpp-validator", "/unused"],
        check=False,
        capture_output=True,
        text=True,
    )
    unavailable_record = json.loads(unavailable.stdout)
    checks = [
        (MODULE.classify_scipy_status(0) is MODULE.SolveStatus.OPTIMAL,
         "status 0 is optimal"),
        (MODULE.classify_scipy_status(1) is MODULE.SolveStatus.LIMIT,
         "status 1 is limit, not optimal"),
        (MODULE.classify_scipy_status(2) is MODULE.SolveStatus.INFEASIBLE,
         "status 2 is infeasible"),
        (MODULE.classify_scipy_status(3) is MODULE.SolveStatus.UNBOUNDED,
         "status 3 is unbounded"),
        (MODULE.classify_scipy_status(4) is MODULE.SolveStatus.UNKNOWN,
         "status 4 is unknown, not infeasible"),
        (MODULE.classify_scipy_status(99) is MODULE.SolveStatus.UNKNOWN,
         "unrecognized status is unknown"),
        (MODULE.exit_code(MODULE.SolveStatus.OPTIMAL) == 0,
         "only validated optimal comparison exits zero"),
        (MODULE.exit_code(MODULE.SolveStatus.SOLVER_UNAVAILABLE) == 77,
         "unavailable solver has dedicated skip code"),
        (MODULE.exit_code(MODULE.SolveStatus.LIMIT) != 0 and
         MODULE.exit_code(MODULE.SolveStatus.INFEASIBLE) != 0 and
         MODULE.exit_code(MODULE.SolveStatus.UNKNOWN) != 0,
         "limit, infeasible, and unknown never invent optimality"),
        (unavailable.returncode == 77 and
         unavailable_record["solve_status"] == "solver_unavailable",
         "missing SciPy reports solver unavailable with skip code 77"),
    ]
    failures = 0
    for passed, description in checks:
        if passed:
            print(f"PASS: {description}")
        else:
            print(f"FAIL: {description}", file=sys.stderr)
            failures += 1
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
