#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///

# How to run:
#   uv run --offline runtime_contention_telemetry.py OUTPUT_CSV STDERR_LOG

from __future__ import annotations

import csv
import signal
import subprocess
import sys
import time
from pathlib import Path
from types import FrameType


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} OUTPUT_CSV STDERR_LOG", file=sys.stderr)
        return 64
    output_path = Path(sys.argv[1])
    stderr_path = Path(sys.argv[2])
    stopping = False
    process: subprocess.Popen[str] | None = None

    def stop(_signum: int, _frame: FrameType | None) -> None:
        nonlocal stopping
        stopping = True
        if process is not None and process.poll() is None:
            process.terminate()

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    with output_path.open("w", encoding="utf-8", newline="") as output, stderr_path.open("w", encoding="utf-8") as stderr:
        writer = csv.writer(output)
        writer.writerow(("capture_monotonic_ns", "raw_line"))
        output.flush()
        process = subprocess.Popen(
            ("/usr/bin/tegrastats", "--interval", "50"),
            stdout=subprocess.PIPE,
            stderr=stderr,
            text=True,
        )
        if process.stdout is None:
            return 1
        for line in process.stdout:
            if line.strip():
                writer.writerow((time.monotonic_ns(), line.rstrip("\n")))
                output.flush()
        exit_code = process.wait(timeout=5)
    return 0 if stopping and exit_code == -signal.SIGTERM else exit_code


if __name__ == "__main__":
    raise SystemExit(main())
